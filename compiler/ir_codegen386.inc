{ SPDX-License-Identifier: MPL-2.0 }
{ ===== IR -> i386 machine code (cross target, minimal and growing) =====

  Vertical slices of the target-parameterized backend
  (feature-target-i386). Deliberately NOT a fork of the 4k-line x86-64
  emitter: ops are added one by one as they are needed, and any IR
  construct this walker does not know is a hard compile error — a cross
  target must refuse, never mis-compile. The x86-64 path is untouched;
  IREmitMachineCode dispatches here when TargetArch = TARGET_I386.

  i386 conventions used: int 0x80 syscalls (eax=nr, ebx/ecx/edx args),
  absolute 4-byte data refs (EmitDataRef emits 4 bytes under this target,
  patched by writeELF32). Value model mirrors x86-64: expression results
  in eax; binop = eval left, push, eval right, mov ecx,eax, pop eax.
  Jump and setcc encodings are REX-free and identical to x86-64, so label
  handling and EmitSetcc are shared. }

procedure EmitSetcc(opTk: Integer; signed: Boolean); forward;
procedure EmitSetccFloat(opTk: Integer); forward;
{ EmitVariantFill386 needs the 64-bit predicate and it is defined further down,
  next to the pair emitters that use it most. pxx resolves the call anyway; the
  FPC SEED does not, and that seed builds this include from the top of
  compiler.pas. See bug-a-fpc-seed-drift-emitasmx64-forward. }
function Is64Bit386(tk: TTypeKind): Boolean; forward;

procedure IREmitNode386(node: Integer); forward;

{ -freg-struct-return: the callee left a struct of sz (1, 2, 4, 8) bytes in
  eax / edx:eax; store it at the destination node's address and leave that
  address in eax, as a call through a hidden pointer leaves it.
  feature-c-i386-regparm-and-rtd }
procedure I386StoreRegStructRet(destNode, sz: Integer);
begin
  EmitB($52); EmitB($50);                            { push edx; push eax }
  IREmitNode386(destNode);                           { eax = destination }
  EmitB($59);                                        { pop ecx }
  case sz of
    1: begin EmitB($88); EmitB($08); end;            { mov [eax], cl }
    2: begin EmitB($66); EmitB($89); EmitB($08); end; { mov [eax], cx }
  else
    begin EmitB($89); EmitB($08); end;               { mov [eax], ecx }
  end;
  EmitB($59);                                        { pop ecx }
  if sz = 8 then begin EmitB($89); EmitB($48); EmitB($04); end;   { mov [eax+4], ecx }
end;

procedure EmitLoadArgvPtr386;
{ On entry eax = argv index. Returns eax = argv[index] C-string pointer, or nil
  when the index is outside 0..argc-1. }
var inRange, outDone: Integer;
begin
  { BOUND THE INDEX AGAINST argc, which this used to skip entirely: the index
    was scaled and added to the argv base with no compare, so ParamStr(3) with
    no arguments read past argv's NULL terminator into envp and returned 62
    characters of an ENVIRONMENT string -- or segfaulted where that slot was
    unmapped. `jb` is the UNSIGNED test, so a negative index is rejected by the
    same instruction; this is the shape x86-64's EmitArgvToString has had since
    its own fix, and five backends did not.

    Branched rather than CMOV: this is the i386 target and CMOV is Pentium Pro
    and later, which is a floor this backend does not otherwise impose. This is
    the ONE loader both the managed and the frozen path call, so both are fixed
    here; out of range yields nil and each loop below tests for it.
    bug-a-argv-to-frozen-string-is-unchecked-on-four-untested-targets }
  EmitB($8B); EmitB($0D); EmitGlobRef(BSS_INITIAL_RSP); { mov ecx, [initial_sp] }
  EmitAsm386('cmp eax, [ecx]');  { argc }
  EmitB($72); inRange := CodeLen; EmitB(0);  { jb in_range }
  EmitAsm386('xor eax, eax');  { nil }
  EmitB($EB); outDone := CodeLen; EmitB(0);  { jmp done }
  PatchRel8(inRange);
  EmitAsm386([
    'shl eax, 2',
    'add ecx, 4',                      { argv base }
    'add eax, ecx',
    'mov eax, [eax]'
  ]);
  PatchRel8(outDone);
end;

procedure EmitArgvToAnsiString386;
{ On entry eax = argv index. Returns eax = managed string handle. }
var loopStart, donePos, procIdx, nilPos: Integer;
begin
  EmitLoadArgvPtr386;                        { eax = src, nil when out of range }
  EmitAsm386([
    'mov esi, eax',                    { src }
    'xor ecx, ecx'                     { len }
  ]);
  { a nil src must not enter the loop -- the compare below would fault }
  EmitAsm386('test esi, esi');
  EmitB($0F); EmitB($84); nilPos := CodeLen; EmitI32(0);   { jz done }
  loopStart := CodeLen;
  EmitAsm386('cmp byte [esi+ecx], 0');
  EmitB($0F); EmitB($84); donePos := CodeLen; EmitI32(0);
  EmitAsm386('inc ecx');
  EmitB($E9); EmitI32(loopStart - (CodeLen + 4));
  Patch32(donePos, CodeLen - (donePos + 4));
  Patch32(nilPos, CodeLen - (nilPos + 4));
  EmitAsm386([
    'push ecx',                        { push len }
    'push esi'                         { push src }
  ]);
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
  EmitCallProc(procIdx);
  EmitB($81); EmitB($C4); EmitI32(8);
end;

{ A string literal is ALREADY a managed string in .data — the pool writes a
  full header (meta at handle-24, MSTR_STATIC_RC at handle-16, an 8-byte length
  at handle-8, bytes at handle) for every literal, on every target, in
  emit.inc's one shared emitter. So handing back its address is the whole job:
  no PXXStrFromLit, no allocation, no copy of bytes that are already there.

  x86-64 has had this as EmitStaticLitHandle since the uforth profile put
  PXXStrFromLit at 9.28%, and aarch64 as EmitStaticLitHandleA64. i386, arm32,
  riscv32 and xtensa had NO such function at all and fell through to
  allocate-and-copy, so `s := 'yy'` in a 2000-iteration loop allocated 1871
  times here against ZERO on x86-64 — every string literal in every program on
  four of the six runnable targets
  (perf-a-every-string-literal-assignment-heap-copies-on-i386-arm32-riscv32-and-xtensa).

  NO RETAIN, and that is the load-bearing half. It is safe here for the reason
  it is safe on x86-64 since 2026-08-31: the block is born saturated and the
  release path refuses to write a saturated block. This backend CALLS
  PXXStrDecRef rather than inlining a blob, and that routine has always carried
  the MSTR_STATIC_RC guard — which is why the port needs no runtime change and
  must not grow one. If that guard is ever removed, this returns a block whose
  refcount walks down one per store/overwrite cycle.

  The empty string splits: a Pascal AnsiString collapses '' to nil (PXXStrFromLit's
  `len <= 0` arm) and a NilPy str does not, so the same split the runtime makes
  is made here. Gated at -O2 like both existing twins; the REPRESENTATION is
  emitted unconditionally, only its use is gated.

  Decides AND emits, deliberately: a caller that re-tests the predicate itself
  can disagree with the emitter, and the way that fails is eax never loaded — a
  wrong value rather than a crash. }
function EmitStaticLitHandle386(node: Integer): Boolean;
var si: Integer;
begin
  EmitStaticLitHandle386 := False;
  if OptLevel < 2 then Exit;
  if node < 0 then Exit;
  if IRKind[node] <> IR_CONST_STR then Exit;
  si := InternStr(GetTokenStrFromRaw(IRA[node], IRB[node]));
  if (Strs[si].Len = 0) and (not isNilPy) then
  begin
    EmitAsm386('xor eax, eax');  { Pascal '' is nil }
  end
  else
  begin
    EmitB($B8); EmitDataRef(Strs[si].Offset + 8); { mov eax, handle }
  end;
  EmitStaticLitHandle386 := True;
end;

{ ===== FROZEN-STRING LENGTH PREFIX, i386 =====
  The width-aware set, so a prefix size is decided by a KIND rather than spelled
  as a literal 8 at each site. i386 is 32-bit, so THE WIDE PREFIX IS TWO STORES:
  the low dword and an explicit zero high dword. A reader takes only the low
  dword -- lengths are < 4GB and every existing reader here already did that.

  That asymmetry is the whole reason these are procedures. A 64-bit backend
  writes the wide prefix with one instruction and the byte prefix with one, so
  its store helper is a two-line if; here the wide arm is two instructions and
  the byte arm is one, and the pair that must agree (the length write and the
  character offset) is spread across both. Anyone porting a 64-bit helper to
  i386 writes one store and leaves garbage in the high half -- arm32 hit exactly
  this and needed a scratch register for the zero, which x86 does not because it
  can store an immediate straight to memory.

  ALL SEVEN WIDE FORMS REPRODUCE THE LITERAL THEY REPLACE BIT FOR BIT, checked
  against GNU as: 89 0F / C7 47 04 .. / C7 07 .. / 8B 0E / 83 C6 08 / 8D 70 08 /
  88 47 08. That makes the default i386 path a PROVEN no-op rather than an
  asserted one. The six byte forms were derived the same way and assembled
  independently.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

procedure EmitStrModRM386(regField, baseReg: Integer);
{ ModRM for [baseReg] with no displacement, mod=00. ESP (4) means a SIB byte
  follows and EBP (5) means disp32-no-base, so neither can be spelled this way
  and no frozen-string site uses them -- this is a guard that CAN fire rather
  than a comment saying it cannot. }
begin
  if (baseReg = 4) or (baseReg = 5) then
    Error('compiler error: i386 frozen-string helper cannot address [esp]/[ebp] with mod=00');
  EmitB((regField shl 3) or baseReg);
end;

procedure EmitStrModRMDisp8_386(regField, baseReg, disp: Integer);
{ ModRM for [baseReg + disp8], mod=01. ESP still needs a SIB byte. }
begin
  if baseReg = 4 then
    Error('compiler error: i386 frozen-string helper cannot address [esp+d] without a SIB');
  EmitB($40 or (regField shl 3) or baseReg);
  EmitB(disp);
end;

procedure EmitStoreStrLen386(lenReg, bufReg: Integer; dstTk: TTypeKind);
{ [bufReg] := lenReg, at dstTk's prefix width. The wide form also zeroes the
  high dword; the byte form must not, because those bytes are the STRING. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
  begin
    if lenReg > 3 then
      Error('compiler error: i386 byte length store needs a byte-addressable register (eax..ebx)');
    EmitB($88); EmitStrModRM386(lenReg, bufReg);              { mov byte [buf], lenReg8 }
  end
  else
  begin
    EmitB($89); EmitStrModRM386(lenReg, bufReg);              { mov [buf], lenReg }
    EmitB($C7); EmitStrModRMDisp8_386(0, bufReg, 4); EmitI32(0); { mov dword [buf+4], 0 }
  end;
end;

procedure EmitStoreStrLenImm386(imm, bufReg: Integer; dstTk: TTypeKind);
{ [bufReg] := a constant length. Used by the one-char and empty-string arms. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
  begin
    EmitB($C6); EmitStrModRM386(0, bufReg); EmitB(imm and 255); { mov byte [buf], imm8 }
  end
  else
  begin
    EmitB($C7); EmitStrModRM386(0, bufReg); EmitI32(imm);        { mov dword [buf], imm32 }
    EmitB($C7); EmitStrModRMDisp8_386(0, bufReg, 4); EmitI32(0); { mov dword [buf+4], 0 }
  end;
end;

procedure EmitLoadStrLen386(lenReg, bufReg: Integer; srcTk: TTypeKind);
{ lenReg := [bufReg], at srcTk's prefix width. MOVZX zero-extends, which is what
  makes the byte result safe to use directly as a count; a sign-extending load
  would give a negative length for anything past 127. }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
  begin
    EmitB($0F); EmitB($B6); EmitStrModRM386(lenReg, bufReg);   { movzx lenReg, byte [buf] }
  end
  else
  begin
    EmitB($8B); EmitStrModRM386(lenReg, bufReg);               { mov lenReg, [buf] (low dword) }
  end;
end;

procedure EmitLeaStrData386(reg: Integer; tk: TTypeKind);
{ Step reg from the buffer base to the first CHARACTER, in place. }
begin
  EmitB($83); EmitB($C0 or reg); EmitB(FrozenStrPrefixSize(tk));  { add reg, prefix }
end;

procedure EmitLeaStrDataTo386(dstReg, srcReg: Integer; tk: TTypeKind);
{ dstReg := srcReg + prefix, leaving srcReg alone. }
begin
  EmitB($8D); EmitStrModRMDisp8_386(dstReg, srcReg, FrozenStrPrefixSize(tk));
end;

procedure EmitStoreCharAtStrData386(charReg, bufReg: Integer; tk: TTypeKind);
{ [bufReg + prefix] := charReg as a byte. Shares its offset with the length
  helpers by construction: a site that writes a 1-byte length and then puts the
  character at +8 is the bug this pairing exists to make unspellable. }
begin
  if charReg > 3 then
    Error('compiler error: i386 char store needs a byte-addressable register (eax..ebx)');
  EmitB($88); EmitStrModRMDisp8_386(charReg, bufReg, FrozenStrPrefixSize(tk));
end;

procedure EmitCmpStrLenImm386(bufReg, imm: Integer; tk: TTypeKind);
{ cmp [bufReg], imm at tk's prefix width -- the `is this a one-character
  string` test in the equality arms. The byte form must compare a BYTE: a dword
  compare against a 1-byte prefix reads three characters of the string as part
  of the length. }
begin
  if FrozenStrPrefixSize(tk) = 1 then
  begin
    EmitB($80); EmitStrModRM386(7, bufReg); EmitB(imm and 255);  { cmp byte [buf], imm8 }
  end
  else
  begin
    EmitB($83); EmitStrModRM386(7, bufReg); EmitB(imm);          { cmp dword [buf], imm8 }
  end;
end;

procedure EmitLoadCharAtStrData386(dstReg, bufReg: Integer; tk: TTypeKind);
{ dstReg := the first character, zero-extended -- the `s = c` / `c = s` arms. }
begin
  EmitB($0F); EmitB($B6); EmitStrModRMDisp8_386(dstReg, bufReg, FrozenStrPrefixSize(tk));
end;

procedure EmitArgvToFixedString386(dstIdx: Integer);
{ On entry eax = argv index. Copy argv[index] into fixed string dstIdx. }
var loopStart, donePos, capDone, copyLoop, copyDone, nilPos: Integer;
begin
  EmitLoadArgvPtr386;                        { eax = src, nil when out of range }
  EmitAsm386([
    'mov esi, eax',
    'xor ecx, ecx'                     { len }
  ]);
  { a nil src must not enter the loop -- the compare below would fault }
  EmitAsm386('test esi, esi');
  EmitB($0F); EmitB($84); nilPos := CodeLen; EmitI32(0);   { jz done }
  loopStart := CodeLen;
  EmitAsm386('cmp byte [esi+ecx], 0');
  EmitB($0F); EmitB($84); donePos := CodeLen; EmitI32(0);
  EmitAsm386('inc ecx');
  EmitB($E9); EmitI32(loopStart - (CodeLen + 4));
  Patch32(donePos, CodeLen - (donePos + 4));
  Patch32(nilPos, CodeLen - (nilPos + 4));
  { 255, not 256. FPC answers 255 for this program (ParamStr returns a
    ShortString) and so do x86-64, riscv32 and xtensa via FROZEN_CSTR_CAP;
    i386, arm32 and aarch64 each capped at 256 and were the only three that
    disagreed. Measured: Length(ParamStr(1)) with a 300-byte argument printed
    256 here, 255 on the other three. }
  EmitB($81); EmitB($F9); EmitI32(FROZEN_CSTR_CAP);  { cmp ecx, cap }
  EmitB($0F); EmitB($8E); capDone := CodeLen; EmitI32(0); { jle cap_done }
  EmitAsm386(['mov ecx, %', FROZEN_CSTR_CAP]);  { mov ecx, cap }
  Patch32(capDone, CodeLen - (capDone + 4));
  if Syms[dstIdx].Kind = skGlobal then
    begin EmitB($BF); EmitGlobRef(Syms[dstIdx].Offset); end
  else
    begin EmitB($8D); EmitFrameDisp386($BD, Syms[dstIdx].Offset); end;
  EmitStoreStrLen386(1, 7, Syms[dstIdx].TypeKind);  { [edi] := ecx at the dest's width }
  EmitLeaStrData386(7, Syms[dstIdx].TypeKind);      { edi = chars }
  copyLoop := CodeLen;
  EmitAsm386('test ecx, ecx');
  EmitB($0F); EmitB($84); copyDone := CodeLen; EmitI32(0);
  EmitAsm386([
    'mov al, [esi]',
    'mov [edi], al',
    'inc esi',
    'inc edi',
    'dec ecx'
  ]);
  EmitB($E9); EmitI32(copyLoop - (CodeLen + 4));
  Patch32(copyDone, CodeLen - (copyDone + 4));
end;

procedure IREmitLeaveExceptionFrames386(count: Integer);
var i: Integer;
begin
  for i := 1 to count do
  begin
    EmitAsm386('mov eax, [esp]');
    EmitMovGlobAcc($A3, BSS_EXC_TOP);                { mov [BSS_EXC_TOP], eax }
    EmitB($83); EmitB($C4); EmitB(EXC_FRAME_SIZE_386);   { add esp, 32 }
  end;
end;

procedure EmitAcquireHeapLock386;
begin
  { i386 threadsafe heap locking lives in Pascal (builtinheap's PXXHeapSpin
    under PXX_TS_SOFTLOCK), taken inside PXXAlloc/PXXFree — so the codegen-side
    acquire is a no-op on this target. Kept as the structural mirror of
    x86-64's EmitAcquireHeapLock call sites. }
end;

procedure EmitReleaseHeapLock386;
begin
end;

procedure EmitCodeAbsToEax386(targetOff: Integer);
{ eax := absolute runtime address of code offset targetOff, via the call/pop
  trick (position-independent). The i386 twin of EmitCodeAbsToRdx, and it
  records its delta as a CodeRef for the same reason and in the same shape --
  `target - anchor`, anchor = the address the call pushed. See that routine's
  header for the two correctness regressions the missing record produced on
  x86-64; this twin was never measured (no i386 `--fpc-*-errors` row exists to
  break) and is fixed here because it is the same emitter, not because it was
  caught. }
var popPos: Integer;
begin
  EmitB($E8); EmitI32(0);                  { call +0  (pushes the next insn's addr) }
  popPos := CodeLen;
  EmitAsm386('pop eax');  { eax = popPos's runtime addr }
  EmitB($05);                              { add eax, imm32 }
  RecordCodeRefFull(CodeLen, targetOff, 0, popPos);
  EmitI32(targetOff - popPos);
end;

procedure EmitSignalRuntime386;
{ Libc-free signal support, i386 Linux. Shares arm32's two traps and adds one
  of its own:

  - **sigreturn (119), NOT rt_sigreturn (173).** Like arm32, i386 has TWO
    signal-frame shapes and the kernel picks by SA_SIGINFO, not by which
    sigaction syscall installed the handler. No SA_SIGINFO -> setup_frame() ->
    a plain `struct sigframe` -> the restorer must call sys_sigreturn, or the
    kernel restores a garbage context. (If SA_SIGINFO is ever set here, this
    MUST become 173.)
  - **sa_restorer exists**: struct sigaction = { handler(4), flags(4),
    restorer(4), mask(8) } -> restorer at +8, mask at +12 (same as arm32;
    aarch64/riscv32 have no restorer field at all).
  - **The signal number arrives ON THE STACK**, not in a register: with
    SA_RESTORER the kernel's frame puts the return address (the restorer) at
    [esp] and the signal number at [esp+4], i.e. a plain cdecl `void h(int)`.

  Syscalls (int $0x80): rt_sigaction=174, sigreturn=119, getpid=20, kill=37.
  Hex verified against GNU as --32. }
var jmpOver, dispatchAt, restorerAt, jOut1, jOut2, jDfl, outAt, jEnd,
    jNoSi, jSt: Integer;
begin
  EmitB($E9); jmpOver := CodeLen; EmitI32(0);     { jmp .end (patched below) }

  { --- restorer (SA_RESTORER target): rt_sigreturn --- }
  restorerAt := CodeLen;
  SigRestorerAddr := restorerAt;
  { TWO changes ride together with the SA_SIGINFO flag set in install below, and
    getting one without the other restores a garbage context:

    - **173 (rt_sigreturn), not 119.** i386 has two signal-frame shapes and the
      kernel picks by SA_SIGINFO, not by which sigaction syscall installed the
      handler. SA_SIGINFO -> setup_rt_frame() -> only sys_rt_sigreturn unwinds it.
    - **NO leading `pop eax`.** That pop existed for the PLAIN frame only:
      setup_frame() wedges the signal number between the return address and the
      context ([frame+0]=pretcode, +4=sig, +8=context), the handler's `ret`
      leaves esp = frame+4, and sys_sigreturn recovers the frame at (sp - 8) —
      so the pop supplied the missing 4. The rt frame + sys_rt_sigreturn have no
      such skew. glibc's two i386 restorers differ in exactly this way: the
      non-rt one opens with `popl %eax`, the rt one is the bare syscall. }
  EmitAsm386([
    'mov eax, 173',                    { rt_sigreturn }
    'int 128'
  ]);

  { --- dispatch (SA_SIGINFO rt frame, args ON THE STACK: after the frame
        pointer is set, [ebp+8] = sig, [ebp+12] = siginfo_t*, [ebp+16] =
        ucontext_t* — i386 passes them as a cdecl `void h(int, siginfo_t*,
        void*)` rather than in registers) --- }
  SigDispatchAddr := CodeLen;
  dispatchAt := CodeLen;
  EmitAsm386([
    'push ebp',
    'mov ebp, esp'
  ]);

  { Park si_code / si_addr / ucontext* before anything else — the hook is a
    parameterless Pascal proc (unchanged ABI), so the slots are how it learns
    anything about the fault. siginfo_t is { si_signo(0), si_errno(4),
    si_code(8), union }; the union is pointer-aligned, so on ILP32 the preamble
    is NOT padded and si_addr is at **12**, not 16 as on the 64-bit targets.
    __pxxSigCode is typed Integer (the field's true width), so one dword is the
    whole value. The siginfo pointer being nil is defensive only. }
  EmitAsm386('mov eax, [ebp+8]');  { sig }
  EmitMovGlobAcc($A3, BSS_SIG_NUM);           { mov [num], eax }
  EmitAsm386('mov eax, [ebp+16]');  { ucontext* }
  EmitMovGlobAcc($A3, BSS_SIG_CTX);           { mov [ctx], eax }
  EmitAsm386('mov eax, [ebp+12]');  { siginfo*, for SA_SIGINFO C handlers }
  EmitMovGlobAcc($A3, BSS_SIG_INFO);          { mov [info], eax }
  EmitAsm386([
    'mov eax, [ebp+12]',               { siginfo* }
    'test eax, eax'
  ]);
  EmitB($0F); EmitB($84); jNoSi := CodeLen; EmitI32(0);   { jz .nosi }
  EmitAsm386([
    'mov edx, [eax+8]',                { si_code }
    'mov ecx, [eax+12]'                { si_addr }
  ]);
  EmitB($E9); jSt := CodeLen; EmitI32(0);         { jmp .st }
  { .nosi }
  Patch32(jNoSi, CodeLen - (jNoSi + 4));
  EmitAsm386([
    'xor edx, edx',
    'xor ecx, ecx'
  ]);
  { .st }
  Patch32(jSt, CodeLen - (jSt + 4));
  EmitB($89); EmitB($15); EmitGlobRef(BSS_SIG_CODE);  { mov [code], edx }
  EmitB($89); EmitB($0D); EmitGlobRef(BSS_SIG_ADDR);  { mov [addr], ecx }

  EmitAsm386([
    'mov ecx, [ebp+8]',                { sig }
    'cmp ecx, 1'
  ]);
  EmitB($0F); EmitB($8C); jOut1 := CodeLen; EmitI32(0);   { jl .out }
  EmitAsm386('cmp ecx, 64');
  EmitB($0F); EmitB($8F); jOut2 := CodeLen; EmitI32(0);   { jg .out }
  EmitAsm386('lea edx, [ecx-1]');
  EmitB($8B); EmitB($04); EmitB($D5); EmitGlobRef(BSS_SIG_HOOKS);  { mov eax, [hooks + edx*8] }
  EmitAsm386('test eax, eax');
  EmitB($0F); EmitB($84); jDfl := CodeLen; EmitI32(0);    { jz .dfl }
  EmitB($FF); EmitB($D0);                         { call eax  (Pascal hook; returning resumes) }
  { .out }
  outAt := CodeLen;
  EmitAsm386([
    'mov esp, ebp',
    'pop ebp',
    'ret'                              { ret -> restorer -> sigreturn }
  ]);
  Patch32(jOut1, outAt - (jOut1 + 4));
  Patch32(jOut2, outAt - (jOut2 + 4));
  { .dfl: no hook — revert to SIG_DFL and re-raise. }
  Patch32(jDfl, CodeLen - (jDfl + 4));
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 0, 0);  { handler  = SIG_DFL }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 4, 0);  { flags    = 0 }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 8, 0);  { restorer = 0 }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 12, 0);  { mask lo  (i386: mask at +12) }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 16, 0);  { mask hi }
  EmitAsm386('mov ebx, [ebp+8]');  { sig }
  EmitB($B9); EmitGlobRef(BSS_SIG_SCRATCH);       { mov ecx, &scratch  act }
  EmitAsm386([
    'xor edx, edx',                    { oldact }
    'mov esi, 8',                      { sigsetsize }
    'mov eax, 174',                    { rt_sigaction }
    'int 128',
    'mov eax, 20',                     { getpid }
    'int 128',                         { -> eax = pid }
    'mov ebx, eax',                    { pid }
    'mov ecx, [ebp+8]',                { sig }
    'mov eax, 37',                     { kill }
    'int 128'
  ]);
  EmitB($E9); jEnd := CodeLen; EmitI32(0);
  Patch32(jEnd, outAt - (jEnd + 4));              { -> shared epilogue }

  { --- sethook (cdecl-ish: eax = sig, edx = handler), falls into install --- }
  SigSetHookAddr := CodeLen;
  EmitAsm386([
    'push eax',                        { keep sig for install }
    'dec eax',
    'and eax, 63',                     { keep the store in-table }
    'xchg edx, eax'                    { xchg eax, edx  (edx = slot, eax = handler) }
  ]);
  EmitB($89); EmitB($04); EmitB($D5); EmitGlobRef(BSS_SIG_HOOKS);  { mov [hooks + edx*8], eax }
  EmitAsm386('pop eax');  { sig back }

  { --- install (eax = sig) --- }
  SigInstallAddr := CodeLen;
  EmitAsm386([
    'push ebx',
    'mov ebx, eax'                     { sig }
  ]);
  { sigaltstack(2) FIRST, then SA_ONSTACK in the flags below — neither works
    alone. Without both, a stack-overflow SIGSEGV is unhandleable: the fault
    happens BECAUSE there is no stack left, so the kernel cannot push a signal
    frame onto the faulting stack and kills the process outright. Measured
    before this: exit 139 with the hook never entered
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).

    stack_t on i386 is { ss_sp(4), ss_flags(4), ss_size(4) }, and int 0x80
    sigaltstack is 186 with ebx = new, ecx = old. ebx is BOTH the first syscall
    argument and where the signal number is parked, so it has to go on the
    stack across this call — the one place this differs from the other three
    ports. }
  { QUERY FIRST, as x86-64: register pxx's stack only when the thread has
    none (ss_flags SS_DISABLE), so a C program's own sigaltstack survives a
    later sigaction(). bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets }
  EmitAsm386(['push ebx', 'push edx']);
  EmitB($BB); EmitGlobRef(BSS_SIG_ALTSS);         { mov ebx, &ss }
  EmitB($B8); EmitGlobRef(BSS_SIG_ALTSTK);        { mov eax, base of the buffer }
  EmitAsm386([
    'mov edx, eax',                    { buffer base }
    'mov ecx, ebx',                    { old = &ss }
    'xor ebx, ebx',                    { new = nil }
    'mov eax, 186',                    { sigaltstack (query) }
    'int 128',
    'test eax, eax',
    'jnz .sigaltreg',                  { query failed: register anyway }
    'test byte [ecx+4], 2',            { SS_DISABLE? }
    'jz .sigaltkeep',                  { a stack is set: keep it }
    '.sigaltreg:',
    'mov [ecx], edx',                  { ss_sp }
    'mov dword [ecx+4], 0',            { ss_flags }
    'mov dword [ecx+8], ' + AIntToStr(SIG_ALTSTACK_SIZE),
    'mov ebx, ecx',                    { new = &ss }
    'xor ecx, ecx',                    { old = nil }
    'mov eax, 186',                    { sigaltstack }
    'int 128',
    '.sigaltkeep:',
    'pop edx',
    'pop ebx'                          { sig back }
  ]);
  EmitCodeAbsToEax386(dispatchAt);                { eax = &dispatch (absolute) }
  EmitMovGlobAcc($A3, BSS_SIG_SCRATCH + 0);   { mov [scratch+0], eax   handler }
  { SA_SIGINFO ($04) is what makes the kernel pass siginfo_t*/ucontext_t* — the
    fault CAUSE is unknowable without si_code (see BSS_SIG_CODE). It is ALSO
    what selects the rt signal frame, so it is inseparable from the restorer
    above: this constant, the 173, and the absent `pop eax` are one change. }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 4, $1C000004); { flags = SA_RESTORER|SA_RESTART|SA_SIGINFO|SA_ONSTACK }
  EmitCodeAbsToEax386(restorerAt);                { eax = &restorer (absolute) }
  EmitMovGlobAcc($A3, BSS_SIG_SCRATCH + 8);   { mov [scratch+8], eax   restorer }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 12, 0);  { mask lo }
  EmitMovGlobImm32(BSS_SIG_SCRATCH + 16, 0);  { mask hi }
  EmitB($B9); EmitGlobRef(BSS_SIG_SCRATCH);       { mov ecx, &scratch   act }
  EmitAsm386([
    'xor edx, edx',                    { oldact }
    'mov esi, 8',                      { sigsetsize }
    'mov eax, 174',                    { rt_sigaction }
    'int 128',
    'pop ebx',
    'ret'
  ]);

  Patch32(jmpOver, CodeLen - (jmpOver + 4));
end;

procedure EmitIoLockStubs386;
{ --threadsafe statement-atomic console I/O, the i386 port of EmitIoLockStubs:
  a reentrant owner-tid spinlock (BSS_IO_OWNER = owning tid or 0, BSS_IO_DEPTH
  = owner's nesting depth) so a write argument calling a writing function
  cannot self-deadlock. gettid (224) via int 0x80 once per I/O statement.
  Clobbers eax/ecx/esi + flags — called only at statement boundaries, where the
  386 backend keeps no live evaluation registers. }
var spinStart, pOurs, pGot, pNested: Integer;
begin
  IOLockAddr := CodeLen;
  EmitAsm386([
    'mov eax, 224',                    { gettid }
    'int 128',
    'mov esi, eax'
  ]);
  EmitB($39); EmitB($35); EmitGlobRef(BSS_IO_OWNER); { cmp [IO_OWNER], esi }
  { PATCHED, NOT COUNTED. Every one of the three jumps in these two stubs used
    to carry a hand-counted literal displacement over a span containing an
    EmitGlobRef -- and under --emit-obj a global reference is no longer a fixed
    number of bytes: TryI386PcRelStore wraps a store in `push`/anchor/`pop`, and
    the load family rewrites in place. The release path below was MEASURED wrong
    in a `--threadsafe --emit-obj --target=i386` object: `jnz +8` landed on the
    `pop eax` INSIDE the store's wrapper, so the still-nested path popped the
    caller's return address into eax, stored through it (`mov [eax+0x92bb], ecx`
    -- a wild write into whatever that address plus 37563 happens to be) and
    then returned to garbage. The object built clean; no relocation count and no
    symbol table could show it.

    A hand-counted rel8 over an emitter that can grow is the defect
    bug-a-a-rel8-jump-patch-truncates-silently-when-its-span-grows exists for,
    and rel8.inc's PatchRel8 is the fix for all three: it measures the span
    after the span is emitted, and REFUSES what does not fit rather than
    truncating. The `je +16`'s 16-byte assert went with it -- it existed only to
    pin the literal, and a patched jump has nothing to pin.
    bug-a-an-i386-object-carries-text-relocations-as-soon-as-it-uses-sysutils }
  EmitB($74); pOurs := CodeLen; EmitB(0);            { je (already ours -> depth bump, over the spin block) }
  spinStart := CodeLen;
  EmitAsm386([
    'xor eax, eax',                    { expect free }
    'mov ecx, esi'                     { take with our tid }
  ]);
  EmitB($F0); EmitB($0F); EmitB($B1); EmitB($0D); EmitGlobRef(BSS_IO_OWNER); { lock cmpxchg [IO_OWNER], ecx }
  EmitB($74); pGot := CodeLen; EmitB(0);             { je (got it -> depth bump) }
  EmitB($EB); EmitRel8(spinStart);                   { jmp back to the spin retry }
  PatchRel8(pOurs); PatchRel8(pGot);
  EmitB($FF); EmitB($05); EmitGlobRef(BSS_IO_DEPTH); { inc dword [IO_DEPTH] }
  EmitAsm386('ret');

  IOUnlockAddr := CodeLen;
  EmitB($FF); EmitB($0D); EmitGlobRef(BSS_IO_DEPTH); { dec dword [IO_DEPTH] }
  EmitB($75); pNested := CodeLen; EmitB(0);          { jnz (still nested: keep ownership, over the clear) }
  EmitAsm386('xor ecx, ecx');
  EmitB($89); EmitB($0D); EmitGlobRef(BSS_IO_OWNER); { mov [IO_OWNER], ecx (release) }
  PatchRel8(pNested);
  EmitAsm386('ret');
end;

procedure EmitHeapAllocLocked386;
{ eax = requested payload bytes. Returns payload pointer in eax. Mirrors
  EmitHeapAllocLocked: delegate to the Pascal PXXAlloc(size, align=8). i386
  internal ABI: push args left-to-right (arg0 deepest), caller pops. }
var procIdx: Integer;
begin
  EmitAsm386([
    'push ecx',                        { caller-saved }
    'push edx',
    'push eax',                        { push eax = arg0 (size) }
    'push 8'                           { = arg1 (align) }
  ]);
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  EmitCallProc(procIdx);                   { eax = pointer }
  EmitB($81); EmitB($C4); EmitI32(8); { add esp, 8 (pop args) }
  EmitAsm386([
    'pop edx',
    'pop ecx'
  ]);
end;

procedure EmitHeapFreeLocked386;
{ eax = payload pointer. Delegate to Pascal PXXFree(p). nil is ignored inside. }
var procIdx: Integer;
begin
  EmitAsm386([
    'push ecx',
    'push edx',
    'push eax'                         { push eax = arg0 (p) }
  ]);
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  EmitCallProc(procIdx);
  EmitB($81); EmitB($C4); EmitI32(4); { add esp, 4 }
  EmitAsm386([
    'pop edx',
    'pop ecx'
  ]);
end;

procedure EmitStrIncRef386;
{ eax = managed-string handle. Retain (calls Pascal PXXStrIncRef). eax clobbered. }
var procIdx: Integer;
begin
  EmitAsm386('push eax');  { arg0 = p }
  procIdx := FindProc('PXXStrIncRef');
  if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
  EmitCallProc(procIdx);
  EmitB($81); EmitB($C4); EmitI32(4); { add esp, 4 }
end;

procedure EmitStrDecRef386;
{ eax = managed-string handle. Release (calls Pascal PXXStrDecRef). eax clobbered. }
var procIdx: Integer;
begin
  EmitAsm386('push eax');  { arg0 = p }
  procIdx := FindProc('PXXStrDecRef');
  if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
  EmitCallProc(procIdx);
  EmitB($81); EmitB($C4); EmitI32(4); { add esp, 4 }
end;

procedure EmitwriteInt386;
{ eax = signed 32-bit value -> decimal on stdout. Transcription of
  symtab.inc EmitwriteInt to 32-bit registers and the int 0x80 write. }
var jnsOff, loopStart: Integer;
begin
  EmitAsm386('test eax, eax');
  EmitB($79); jnsOff := CodeLen; EmitB(0);         { jns .positive }
  EmitAsm386([
    'neg eax',
    'push eax'
  ]);
  EmitwriteSyscall(MINUS_OFFSET, 1);               { clobbers eax..edx }
  EmitAsm386('pop eax');
  PatchRel8(jnsOff);
  EmitAsm386([
    'xor ecx, ecx',                    { digit count }
    'mov ebx, 10'
  ]);
  EmitB($BF); EmitDataRef(INTBUF_OFFSET + INTBUF_SIZE); { mov edi, buf end }
  loopStart := CodeLen;
  EmitAsm386([
    'xor edx, edx',
    'div ebx',
    'add dl, 48',                      { add dl, '0' }
    'dec edi',
    'mov [edi], dl',
    'inc ecx',
    'test eax, eax'
  ]);
  EmitB($75); EmitRel8(loopStart); { jnz .loop }
  { write(1, edi, ecx): eax=4, ebx=1, ecx=buf, edx=len }
  EmitAsm386([
    'mov edx, ecx',
    'mov ecx, edi',
    'mov ebx, %', CurWriteFd,          { mov ebx, fd }
    'mov eax, 4',
    'int 128'
  ]);
end;

procedure EmitwriteChar386;
{ eax = char byte value -> write 1 byte to stdout }
begin
  EmitB($BF); EmitDataRef(INTBUF_OFFSET);            { mov edi, INTBUF_OFFSET }
  EmitAsm386([
    'mov [edi], al',
    'mov eax, 4',                      { write }
    'mov ebx, %', CurWriteFd           { mov ebx, fd }
  ]);
  EmitB($B9); EmitDataRef(INTBUF_OFFSET);            { mov ecx, INTBUF_OFFSET }
  EmitAsm386([
    'mov edx, 1',
    'int 128'
  ]);
end;

procedure EmitWriteCStr386;
{ eax = PChar (NUL-terminated) -> strlen + write to stdout. Mirrors the x86-64
  EmitWriteCStr so write(PChar) prints the string, not the pointer value. }
begin
  EmitAsm386([
    'mov esi, eax',                    { buffer }
    'xor ecx, ecx'                     { length }
  ]);
  EmitAsm386([
    '.scan:',
    'cmp byte [eax], 0',
    'jz short .done',
    'inc eax',
    'inc ecx',
    'jmp short .scan',
    '.done:',
    'mov edx, ecx',                    { count }
    'mov ecx, esi',                    { buf }
    'mov ebx, %', CurWriteFd,          { mov ebx, fd }
    'mov eax, 4',                      { write }
    'int 128'
  ]);
end;

procedure EmitwriteUInt386;
{ eax = unsigned 32-bit int -> decimal on stdout }
var loopStart: Integer;
begin
  EmitAsm386([
    'xor ecx, ecx',
    'mov ebx, 10'
  ]);
  EmitB($BF); EmitDataRef(INTBUF_OFFSET + INTBUF_SIZE);  { mov edi, INTBUF_OFFSET + INTBUF_SIZE }
  loopStart := CodeLen;
  EmitAsm386([
    'xor edx, edx',
    'div ebx',
    'add dl, 48',                      { add dl, '0' }
    'dec edi',
    'mov [edi], dl',
    'inc ecx',
    'test eax, eax'
  ]);
  EmitB($75); EmitRel8(loopStart);    { jnz loop }
  EmitAsm386([
    'mov edx, ecx',
    'mov ecx, edi',
    'mov ebx, %', CurWriteFd,          { mov ebx, fd }
    'mov eax, 4',
    'int 128'
  ]);
end;

procedure EmitwriteIntW386(width: Integer);
{ eax = signed 32-bit int -> right-aligned in field of min width chars }
var jnsOff, jleOff, jzOff, loopStart: Integer;
begin
  EmitAsm386([
    'xor esi, esi',
    'test eax, eax'
  ]);
  EmitB($79); jnsOff := CodeLen; EmitB(0);               { jns .positive }
  EmitAsm386([
    'neg eax',
    'inc esi'
  ]);
  PatchRel8(jnsOff);
  EmitAsm386([
    'xor ecx, ecx',
    'mov ebx, 10'
  ]);
  EmitB($BF); EmitDataRef(INTBUF_OFFSET + INTBUF_SIZE);  { mov edi, INTBUF_OFFSET + INTBUF_SIZE }
  loopStart := CodeLen;
  EmitAsm386([
    'xor edx, edx',
    'div ebx',
    'add dl, 48',                      { add dl, '0' }
    'dec edi',
    'mov [edi], dl',
    'inc ecx',
    'test eax, eax'
  ]);
  EmitB($75); EmitRel8(loopStart);    { jnz loop }
  EmitAsm386([
    'push edi',
    'push ecx',
    'mov eax, %', width,               { mov eax, width }
    'sub eax, ecx',
    'sub eax, esi'
  ]);
  EmitB($7E); jleOff := CodeLen; EmitB(0);               { jle .no_pad }
  EnsureSpaces;
  EmitAsm386([
    'push eax',
    'mov eax, 4',
    'mov ebx, %', CurWriteFd           { mov ebx, fd }
  ]);
  EmitB($B9); EmitDataRef(SpacesOffset);                 { mov ecx, spaces }
  EmitAsm386([
    'pop edx',
    'int 128'
  ]);
  PatchRel8(jleOff);
  EmitAsm386('test esi, esi');
  EmitB($74); jzOff := CodeLen; EmitB(0);                { jz .no_sign }
  EmitwriteSyscall(MINUS_OFFSET, 1);
  PatchRel8(jzOff);
  EmitAsm386([
    'pop edx',
    'pop ecx',
    'mov ebx, %', CurWriteFd,          { mov ebx, fd }
    'mov eax, 4',
    'int 128'
  ]);
end;

procedure EmitwriteUIntW386(width: Integer);
{ eax = unsigned 32-bit int -> right-aligned in field of min width chars }
var jleOff, loopStart: Integer;
begin
  EmitAsm386([
    'xor ecx, ecx',
    'mov ebx, 10'
  ]);
  EmitB($BF); EmitDataRef(INTBUF_OFFSET + INTBUF_SIZE);  { mov edi, INTBUF_OFFSET + INTBUF_SIZE }
  loopStart := CodeLen;
  EmitAsm386([
    'xor edx, edx',
    'div ebx',
    'add dl, 48',                      { add dl, '0' }
    'dec edi',
    'mov [edi], dl',
    'inc ecx',
    'test eax, eax'
  ]);
  EmitB($75); EmitRel8(loopStart);    { jnz loop }
  EmitAsm386([
    'push edi',
    'push ecx',
    'mov eax, %', width,               { mov eax, width }
    'sub eax, ecx'
  ]);
  EmitB($7E); jleOff := CodeLen; EmitB(0);               { jle .no_pad }
  EnsureSpaces;
  EmitAsm386([
    'push eax',
    'mov eax, 4',
    'mov ebx, %', CurWriteFd           { mov ebx, fd }
  ]);
  EmitB($B9); EmitDataRef(SpacesOffset);                 { mov ecx, spaces }
  EmitAsm386([
    'pop edx',
    'int 128'
  ]);
  PatchRel8(jleOff);
  EmitAsm386([
    'pop edx',
    'pop ecx',
    'mov ebx, %', CurWriteFd,          { mov ebx, fd }
    'mov eax, 4',
    'int 128'
  ]);
end;

{ ---- Float support (SSE2). Value model: float-typed IR nodes leave their
  value in xmm0 (a second channel besides eax); spills go through an 8-byte
  stack slot. Float -> text goes through the portable builtinheap helpers
  (PXXWriteFloat*), not per-arch emitters. ---- }

procedure EmitFloatSpill386;
{ sub esp, 8 ; movsd [esp], xmm0 }
begin
  EmitB($83); EmitB($EC); EmitB($08);
  EmitB($F2); EmitB($0F); EmitB($11); EmitB($04); EmitB($24);
end;

procedure EmitFloatUnspill386;
{ movsd xmm0, [esp] ; add esp, 8 }
begin
  EmitB($F2); EmitB($0F); EmitB($10); EmitB($04); EmitB($24);
  EmitB($83); EmitB($C4); EmitB($08);
end;

{ C `long double` on i386 is the x87 80-bit type in a 12-byte, 4-aligned slot
  (gcc -m32). The value model stays a double in xmm0; these convert at the
  memory boundary through st(0), as x86-64 does with rax.
  bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc }
procedure EmitXmm0ToSt0_386;
{ sub esp,8 ; movsd [esp],xmm0 ; fld qword [esp] ; add esp,8 }
begin
  EmitB($83); EmitB($EC); EmitB($08);
  EmitB($F2); EmitB($0F); EmitB($11); EmitB($04); EmitB($24);
  EmitB($DD); EmitB($04); EmitB($24);
  EmitB($83); EmitB($C4); EmitB($08);
end;

procedure EmitSt0ToXmm0_386;
{ sub esp,8 ; fstp qword [esp] ; movsd xmm0,[esp] ; add esp,8 }
begin
  EmitB($83); EmitB($EC); EmitB($08);
  EmitB($DD); EmitB($1C); EmitB($24);
  EmitB($F2); EmitB($0F); EmitB($10); EmitB($04); EmitB($24);
  EmitB($83); EmitB($C4); EmitB($08);
end;

procedure EmitPushExt386;
{ xmm0 (double) -> a 12-byte 80-bit argument slot pushed on the stack }
begin
  EmitXmm0ToSt0_386;
  EmitB($83); EmitB($EC); EmitB($0C);           { sub esp, 12 }
  EmitB($DB); EmitB($3C); EmitB($24);           { fstp tbyte [esp] }
end;

procedure EmitFloatCallWriter386(const name: AnsiString; a1: Integer; a2: Integer; passArgs: Boolean);
{ Value in xmm0. Spill to a stack slot, pass its address (plus decimals and the
  field WIDTH for the fixed writer) to the builtinheap float writer. }
var procIdx: Integer;
begin
  EmitFloatSpill386;
  EmitAsm386([
    'mov eax, esp',                    { slot addr }
    'push eax'                         { push eax = arg0 (p) }
  ]);
  { Fixed takes (p, decimals, width) and Sci now takes (p, fracdigits,
    expdigits); Nat takes p alone. `passArgs` says which, EXPLICITLY — this used
    to be inferred from `decs >= 0`, which happened to work only because Nat and
    Sci were both called with -1. Once Sci carries real arguments that inference
    is wrong, and it is wrong identically in five backends, so the flag is
    named rather than derived. }
  if passArgs then
  begin
    EmitB($68); EmitI32(a1);                    { push arg1 }
    EmitB($68); EmitI32(a2);                    { push arg2 }
  end;
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: float writer helper not found');
  EmitCallProc(procIdx);
  if passArgs then
    begin EmitB($81); EmitB($C4); EmitI32(20); end  { 3 args + slot }
  else
    begin EmitB($81); EmitB($C4); EmitI32(12); end;
end;

procedure EmitVarHelperCall386(const name: AnsiString);
{ eax = variant slot address; call helper(name)(eax), preserve eax. }
var procIdx: Integer;
begin
  EmitAsm386('push eax');  { arg0 = v }
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: variant helper not found');
  EmitCallProc(procIdx);
  EmitAsm386('pop eax');  { restore addr }
end;

procedure EmitLoadVariantAddr386(node: Integer);
{ Address of a variant slot for value-position variant nodes (mirrors
  EmitLoadVariantAddress on x86-64). }
var symIdx: Integer;
begin
  { A POINTER-typed symbol (a NilPy nonlocal cell pointer) is not itself a
    variant slot: its VALUE is the slot's address. Taking the symbol's own
    address copied 16 bytes of stack out of a 4-byte pointer slot, so an
    untyped parameter held in a cell read back empty on every 32-bit target.
    x86-64's var_store never came here (it asks IREmitNode). Twin in each
    32-bit backend's EmitLoadVariantAddr*; test/test_nilpy_lifted_closure_slots_on_32bit. }
  if (IRKind[node] = IR_LOAD_SYM) and (Syms[IRA[node]].TypeKind = tyPointer) then
    IREmitNode386(node)
  else if IRKind[node] = IR_LOAD_SYM then
  begin
    symIdx := IRA[node];
    if Syms[symIdx].Kind = skGlobal then
      begin EmitB($B8); EmitGlobRef(Syms[symIdx].Offset); end          { mov eax, abs }
    else if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
      begin EmitAsm386(['mov eax, [ebp+%]', Syms[symIdx].Offset]); end  { mov eax, [ebp+off] }
    else
      begin EmitAsm386(['lea eax, [ebp+%]', Syms[symIdx].Offset]); end; { lea eax, [ebp+off] }
  end
  else if IRKind[node] = IR_LOAD_MEM then
    IREmitNode386(IRA[node])
  else
    IREmitNode386(node);
end;

{ VariantTagForTk lives in ir.inc — it is target-independent (a TTypeKind ->
  VT_* mapping) and arm32 was already calling this file's copy across the
  backend boundary. See the note at its definition. }

procedure EmitVariantFill386(tag: Integer; payloadTk: TTypeKind);
{ eax = variant slot address; payload pushed on the stack: 8 bytes for a double
  (spilled xmm0) or for an Int64/UInt64 (pushed hi-then-lo, so [esp] is the lo
  dword), else 4 bytes (eax pushed). Clears the old value, stores tag +
  payload, leaves the slot address in eax.

  The high dword is chosen from the payload's TYPE, not from the tag. It used
  to be `sign-extend iff tag = VT_INT, zero otherwise`, which got two cases
  wrong and had no case at all for the third:

    * an Int64 payload never had a high half to store — only four bytes were
      ever pushed — so `v := l` with l: Int64 = 5000000000 stored 705032704,
      and with l = -12 stored 4294967284. Every operator downstream then
      answered correctly for the wrong operand.
    * tyNativeInt maps to VT_INT64, so a NEGATIVE NativeInt was zero-filled and
      came out as its unsigned reading.

  A signed narrow payload sign-extends, an unsigned narrow payload (Boolean,
  Char, Cardinal, a pointer) zero-fills, and a 64-bit payload carries its own
  high dword. bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32 }
begin
  EmitVarHelperCall386('PXXVarClear');
  EmitAsm386([
    'mov dword [eax], %', tag,         { mov dword [eax], tag }
    'mov dword [eax+4], 0'
  ]);
  if TypeIsFloat(payloadTk) then
  begin
    EmitAsm386([
      'movsd xmm0, [esp]',
      'add esp, 8',
      'movsd [eax+8], xmm0'
    ]);
  end
  else if Is64Bit386(payloadTk) then
  begin
    EmitAsm386([
      'pop ecx',                         { payload lo }
      'mov [eax+8], ecx',
      'pop ecx',                         { payload hi }
      'mov [eax+12], ecx'
    ]);
  end
  else
  begin
    EmitAsm386([
      'pop ecx',                         { payload }
      'mov [eax+8], ecx'
    ]);
    if TypeSigned(payloadTk) then
    begin
      { sign-extend the 32-bit payload into the high dword }
      EmitAsm386([
        'push eax',                        { slot addr }
        'mov eax, ecx',
        'cdq',                             { edx = sign }
        'pop eax',
        'mov [eax+12], edx'
      ]);
    end
    else
      begin EmitB($C7); EmitB($40); EmitB($0C); EmitI32(0); end; { mov dword [eax+12], 0 }
  end;
  { A nil CLASS payload is Python's None: retag VT_EMPTY, as x86-64's inline
    fill does (PXXVarNilObjIsNone). The slot address survives the call. }
  if payloadTk = tyClass then EmitVarHelperCall386('PXXVarNilObjIsNone');
end;

procedure IREmit386CheckScalarSym(symIdx: Integer; const what: AnsiString);
var whoSym: AnsiString;
{ "Fat slot" symbol model: the parser still lays out 8-byte slots (BSS and
  frame, 64-bit TypeSlotSize), and i386 code reads/writes only the low 4 bytes.
  Sound because BSS is zeroed and 4-byte stores/loads are paired — the high
  half is never read. Only ordinal scalars fit that model; refuse the rest. }
begin
  if (symIdx < 0) or (symIdx >= SymCount) then
    Error('target i386: bad symbol in ' + what);
  if not (Syms[symIdx].Kind in [skGlobal, skLocal, skParam]) then
  begin
    { NAME IT, for the reason the type branch below already gives: the reported
      line belongs to the UNIT being parsed rather than to the file you invoked,
      so an unnamed refusal leaves nothing to grep for. That branch was fixed
      once and this one -- one `if` above it, same procedure, same message
      shape -- was left saying only "symbol kind". Locating the single
      occurrence in compiler/builtin/pyeval.pas behind
      `examples/tk/uses_tkinter_and_configparser` meant editing this line first,
      which is exactly the note the other branch carries. }
    if Syms[symIdx].Name = '' then
      whoSym := 'a compiler-minted temporary'
    else
      whoSym := 'symbol ''' + Syms[symIdx].Name + '''';
    if Syms[symIdx].Kind = skConst then
      Error('target i386: ' + whoSym + ' is a CONST symbol in ' + what +
            ' position, which this backend does not load yet')
    else
      Error('target i386: ' + whoSym + ' has a symbol kind this backend does ' +
            'not support yet (' + what + ')');
  end;
  if Syms[symIdx].IsArray then
    Error('target i386: arrays not yet supported');
  { Ordinals plus pointer-sized handles (managed-string/pointer/class): the
    handle is a TARGET_PTR_SIZE scalar in the slot. Refcount bookkeeping for
    managed strings happens in the IR_STORE_MEM publish path, not here.
    Floats ride the 8-byte slot via xmm0; variants are addressed in place. }
  if not (TypeIsOrdinal(Syms[symIdx].TypeKind) or
          (Syms[symIdx].TypeKind in [tyString, tyAnsiString, tyPointer, tyClass,
           tySingle, tyDouble, tyExtended, tyVariant, tyRecord])) then
  begin
    { NAME the variable. Without it the message says only "some variable of some
      unsupported type", and the reported line belongs to the UNIT being parsed
      rather than to the file you invoked, so there is nothing to grep for —
      locating a single refusal in examples/net/httpdemo.pas meant editing this
      message first. The type kinds this still rejects are the ones absent from
      the set above: sets, the frozen string kinds, interfaces, and the
      promotable-int family. }
    if Syms[symIdx].Name = '' then
      whoSym := 'a compiler-minted temporary'
    else
      whoSym := 'variable ''' + Syms[symIdx].Name + '''';
    if Syms[symIdx].TypeKind = tySet then
      Error('target i386: ' + whoSym + ' is a SET, which the i386 fat-slot ' +
            'model does not carry yet')
    else if Syms[symIdx].TypeKind = tyShortString then
      Error('target i386: ' + whoSym + ' is a SHORTSTRING, not supported yet')
    else if Syms[symIdx].TypeKind = tyFixedString then
      Error('target i386: ' + whoSym + ' is a string[N], not supported yet')
    else if Syms[symIdx].TypeKind = tyUnknown then
      Error('target i386: ' + whoSym + ' reached codegen with an UNRESOLVED ' +
            'type (tyUnknown) — the type inference, not the backend, is the gap')
    else if Syms[symIdx].TypeKind = tyAuto then
      Error('target i386: ' + whoSym + ' reached codegen still tyAuto — its ' +
            'inferred type was never written back')
    else if TypeIsPromoInt(Syms[symIdx].TypeKind) then
      Error('target i386: ' + whoSym + ' is a PROMOTABLE INT, not supported yet')
    else
      Error('target i386: ' + whoSym + ' has a type the i386 backend does not ' +
            'support yet (only ordinals, pointer-sized handles, floats, ' +
            'variants and records are)');
  end;
end;

{ ---- 64-bit (Int64/UInt64) value model. Unlike the low-dword fat-slot model
  used for ordinary ordinals, true 8-byte values live in edx:eax (edx = high
  dword) while in flight, are stored/loaded as two dwords, and have their own
  arithmetic/shift/compare sequences below. Producers of a 64-bit-typed node
  leave edx:eax; consumers that only need 32 bits keep eax (correct
  truncation). ---- }

{ The i386 twin of EmitF2ISaturateX64 — same defect, different instruction. x87's
  fisttp/fistp write the "integer indefinite" value, INT64_MIN, when the source
  does not fit, so Trunc(1e30), Trunc(-1e30) and Trunc(0/0) all came back
  -9223372036854775808. aarch64/arm32/riscv32 already give the IEEE 754-2008
  answer (+overflow -> High, -overflow -> Low, NaN -> 0) and that is the decided
  policy, so x86 is what has to move.
  Result in edx:eax, source still live in xmm0.
  bug-a-trunc-and-round-of-an-out-of-range-double-return-int64-min-silently }
procedure EmitF2ISaturate386;
var pHi, pLo, pNaN, pNeg, pEnd: Integer;
begin
  EmitB($81); EmitB($FA); EmitI32(Int32($80000000));   { cmp edx, INT64_MIN>>32 }
  EmitB($75); pHi := CodeLen; EmitB(0);                { jne .done }
  EmitAsm386('test eax, eax');
  EmitB($75); pLo := CodeLen; EmitB(0);                { jne .done }
  EmitAsm386([
    'xor eax, eax',
    'xor edx, edx',                    { NaN -> 0 }
    'ucomisd xmm0, xmm0'
  ]);
  EmitB($7A); pNaN := CodeLen; EmitB(0);               { jp .done (NaN) }
  EmitAsm386([
    'xorpd xmm1, xmm1',
    'comisd xmm0, xmm1'
  ]);
  EmitB($76); pNeg := CodeLen; EmitB(0);               { jbe .neg }
  EmitAsm386([
    'mov eax, %', Int32(-1),           { mov eax, $FFFFFFFF }
    'mov edx, %', Int32($7FFFFFFF)     { mov edx, $7FFFFFFF (INT64_MAX) }
  ]);
  EmitB($EB); pEnd := CodeLen; EmitB(0);               { jmp .done }
  PatchRel8(pNeg);            { .neg: eax already 0 }
  EmitAsm386(['mov edx, %', Int32($80000000)]);  { mov edx, $80000000 (INT64_MIN) }
  PatchRel8(pHi);
  PatchRel8(pLo);
  PatchRel8(pNaN);
  PatchRel8(pEnd);
end;

procedure EmitTruncToIntegral386;
{ xmm0 (double) -> xmm0 (double), fraction removed, rounding toward zero. This
  is `Int(x)`: a FLOAT-domain operation, so no integer type may appear in it.
  The old lowering was `cvttsd2si eax` + `cvtsi2sd`, which put a 32-bit integer
  in the middle and saturated every |x| >= 2^31 to a plausible wrong value —
  exactly the range Int() exists for (bug-a-int-of-a-large-double-saturates-
  to-32-bit-on-i386-and-arm32).

  x87 `frndint` rounds in the float domain at the current rounding mode, so the
  whole job is to switch RC to truncate (control-word bits 11:10 = 11) around
  it and restore. Infinities and NaN pass through, |x| >= 2^52 is already
  integral and comes back unchanged, and the load/store are exact because an
  x87 register is wider than a double. Clobbers eax; the 16-byte scratch holds
  the double at [esp+0] and the saved/modified control words at [esp+8]/[esp+10]. }
begin
  EmitAsm386([
    'sub esp, 16',
    'movsd [esp], xmm0',
    'fld qword [esp]',
    'fnstcw word [esp+8]',             { fnstcw [esp+8] }
    'mov ax, [esp+8]'
  ]);
  EmitB($66); EmitB($0D); EmitB($00); EmitB($0C);            { or ax, 0x0C00 (RC = truncate) }
  EmitAsm386([
    'mov [esp+10], ax',
    'fldcw word [esp+10]',             { fldcw [esp+10] }
    'frndint',
    'fldcw word [esp+8]',              { fldcw [esp+8] (restore) }
    'fstp qword [esp]',
    'movsd xmm0, [esp]',
    'add esp, 16'
  ]);
end;

function Is64Bit386(tk: TTypeKind): Boolean;
begin
  Result := (tk = tyInt64) or (tk = tyUInt64);
end;

{ Low-32 demand, as riscv32 (d236b0481d), xtensa (a433449a66) and arm32 have
  it. Pascal integer arithmetic is typed Int64, so `q := i * j` over Integers
  ran the edx:eax pair path (cdq twice, two imuls and a mul) and the store
  kept eax only. A store to an integer of at most 4 bytes says so
  (I386Low32Demand, read and cleared at the top of IREmitNode386), and a
  binop under it takes the 32-bit arm for + - * and or xor of word operands.
  Never under {$Q+} (IRIVal = 1).
  bug-o-every-integer-multiply-emits-four-multiplies-on-the-32-bit-backends-and-one-is-enough }
var
  I386Low32Demand: Boolean;

function I386NarrowBinop(node: Integer): Boolean;
{ ...and a binop whose OWN type is 32 bits or less, whatever the demand: it
  reached the pair path only because an operand is 64-bit -- in C, mostly
  the frontend's own unsigned wrap mask, `(x + 3) & 0xffffffff` with a
  64-bit constant. The low word of + - * and or xor depends on the low
  words alone, and a value of a 32-bit type is its low word (a consumer
  that wants 64 bits widens it by type, EmitNode64_386). Each such mask
  was a bare `xor edx, edx`; Linux's 16-bit setup had 520 of them. }
var op: Integer; tk, lk, rk: TTypeKind;
begin
  Result := False;
  if IRIVal[node] = 1 then Exit;
  tk := IntToTypeKind(IRTk[node]);
  if not ((tk = tyInt64) or (tk = tyUInt64) or
          (TypeIsMachineInt(tk) and (TypeSlotSize(tk) <= 4))) then Exit;
  op := IRC[node];
  if not ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or
          (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor))) then Exit;
  lk := IRValueKind(IRA[node]);
  rk := IRValueKind(IRB[node]);
  Result := (TypeIsMachineInt(lk) or (lk = tyPointer) or (lk = tyClass) or
             (IRKind[IRA[node]] = IR_CONST_INT)) and
            (TypeIsMachineInt(rk) or (rk = tyPointer) or (rk = tyClass) or
             (IRKind[IRB[node]] = IR_CONST_INT));
end;

procedure EmitNode64_386(node: Integer);
{ Emit node and guarantee its full 64-bit value sits in edx:eax. A 32-bit
  source is widened in place: sign-extend (cdq) when signed, else zero-extend. }
var ntk: TTypeKind;
begin
  IREmitNode386(node);
  ntk := IntToTypeKind(IRTk[node]);
  if not Is64Bit386(ntk) then
  begin
    if TypeSigned(ntk) then
      EmitB($99)                                  { cdq }
    else
      begin EmitB($31); EmitB($D2); end;          { xor edx, edx }
  end;
end;

procedure EmitwriteUInt64_386;
{ edx:eax = unsigned 64-bit value -> decimal on stdout. Long division by 10:
  divide the high dword, carry the remainder into the low dword. Digit string
  grows downward from the INTBUF tail; the count is bufend - edi. }
begin
  EmitAsm386([
    'mov ebx, eax',
    'mov esi, edx',
    'mov edi, @data', INTBUF_OFFSET + INTBUF_SIZE,
    '.loop:',
    'mov eax, esi',
    'xor edx, edx',
    'mov ecx, 10',
    'div ecx',
    'mov esi, eax',
    'mov eax, ebx',
    'div ecx',
    'mov ebx, eax',
    'add dl, 0x30',
    'dec edi',
    'mov [edi], dl',
    'mov eax, esi',
    'or eax, ebx',
    'jnz .loop',
    'mov edx, @data', INTBUF_OFFSET + INTBUF_SIZE,
    'sub edx, edi',
    'mov ecx, edi',
    'mov ebx, %', CurWriteFd,
    'mov eax, 4',
    'int 0x80'
  ]);
end;

procedure EmitwriteInt64_386;
{ edx:eax = signed 64-bit value -> decimal on stdout. }
var jnsOff: Integer;
begin
  EmitAsm386('test edx, edx');
  EmitB($79); jnsOff := CodeLen; EmitB(0);         { jns .positive }
  EmitAsm386([
    'neg eax',
    'adc edx, 0',
    'neg edx',
    'push edx',                        { save value }
    'push eax'
  ]);
  EmitwriteSyscall(MINUS_OFFSET, 1);               { clobbers eax..edx }
  EmitAsm386([
    'pop eax',
    'pop edx'
  ]);
  PatchRel8(jnsOff);
  EmitwriteUInt64_386;
end;

procedure EmitDivZeroCheck386(divisorInECX: Boolean);
{ Pre-divide zero check. `divisorInECX` selects the 32-bit form (divisor in ecx)
  from the 64-bit one (divisor in edx:eax, the software long-division core's
  entry convention). Calls PXXDivZero, which never returns -- so the branch is
  over the call and nothing after it needs a register preserved.

  i386 had NO check at all: `1 div 0` answered -1, silently, where the same
  program on x86-64 raised. The policy (opt-out, which proc) is
  DivZeroCheckProc's, shared with every other backend; only these few
  instructions are per-target.
  bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only }
var dzProc, jOff: Integer;
begin
  dzProc := DivZeroCheckProc;
  if dzProc < 0 then Exit;
  if divisorInECX then
  begin
    EmitAsm386('test ecx, ecx');
  end
  else
  begin
    EmitAsm386([
      'push ebx',
      'mov ebx, eax',
      'or ebx, edx',                     { zero iff both halves are }
      'pop ebx'                          { flags survive pop }
    ]);
  end;
  EmitB($75); jOff := CodeLen; EmitB(0);           { jnz .ok }
  EmitCallProc(dzProc);                            { never returns }
  PatchRel8(jOff);        { .ok: }
end;

procedure EmitUDivMod64Core_386(wantMod: Boolean);
{ Unsigned 64-bit divide. Precondition: the dividend is on the stack
  ([esp]=lo, [esp+4]=hi) and the divisor is in edx:eax. Restoring binary long
  division, 64 iterations, shifting the dividend's bits MSB-first into a running
  remainder. Postcondition: quotient (or remainder when wantMod) in edx:eax;
  the 8-byte dividend has been popped. Clobbers ebx, ecx, esi, edi. }
var loopOff, skip1, jaOff, skip2: Integer;
begin
  { One guard covers BOTH 64-bit cores: the signed one negates the divisor and
    then calls this, and a zero divisor is still zero after negation. }
  EmitDivZeroCheck386(False);
  EmitAsm386([
    'push edx',                        { D.hi }
    'push eax'                         { D.lo }
  ]);
  { stack: [esp]=D.lo [esp+4]=D.hi [esp+8]=N.lo [esp+12]=N.hi }
  EmitAsm386([
    'mov eax, [esp+8]',                { NQ.lo }
    'mov edx, [esp+12]',               { NQ.hi }
    'xor esi, esi',                    { R.lo }
    'xor edi, edi',                    { R.hi }
    'mov ecx, 64'
  ]);
  loopOff := CodeLen;
  EmitAsm386([
    'shl eax, 1',
    'rcl edx, 1',
    'rcl esi, 1',
    'rcl edi, 1'
  ]);
  EmitB($8B); EmitB($DF);                          { mov ebx, edi (R.hi) }
  EmitAsm386('cmp ebx, [esp+4]');  { D.hi }
  EmitB($72); skip1 := CodeLen; EmitB(0);          { jb .skip }
  EmitB($77); jaOff := CodeLen; EmitB(0);          { ja .sub }
  EmitB($8B); EmitB($DE);                          { mov ebx, esi (R.lo) }
  EmitAsm386('cmp ebx, [esp]');  { D.lo }
  EmitB($72); skip2 := CodeLen; EmitB(0);          { jb .skip }
  PatchRel8(jaOff);       { .sub: }
  EmitAsm386([
    'sub esi, [esp]',
    'sbb edi, [esp+4]',
    'or eax, 1'                        { set quotient bit }
  ]);
  PatchRel8(skip1);       { .skip: }
  PatchRel8(skip2);
  EmitAsm386('dec ecx');
  EmitB($75); EmitRel8(loopOff); { jnz .loop }
  EmitAsm386('add esp, 16');  { pop D + N }
  if wantMod then
  begin
    EmitAsm386([
      'mov eax, esi',                    { rem lo }
      'mov edx, edi'                     { rem hi }
    ]);
  end;
end;

procedure EmitIDivMod64Core_386(wantMod: Boolean);
{ Signed 64-bit divide/mod with the same calling convention as the unsigned
  core. Truncated division: quotient sign = dividend xor divisor; remainder
  takes the dividend's sign. Operands are made non-negative in place, the
  unsigned core runs, then the result sign is applied. The sign flags wait on
  the stack, under the dividend the core pops: a fixed byte was shared by the
  threads, and one's sign went into another's quotient. }
var dpos, npos, doneOff: Integer;
begin
  EmitAsm386([
    'xor ebx, ebx',                    { flags }
    'test edx, edx'                    { divisor sign }
  ]);
  EmitB($79); dpos := CodeLen; EmitB(0);           { jns .dpos }
  EmitAsm386([
    'neg eax',
    'adc edx, 0',
    'neg edx',                         { abs divisor }
    'or ebx, 1'                        { quotient negate }
  ]);
  PatchRel8(dpos);         { .dpos: }
  EmitAsm386([
    'mov esi, [esp]',                  { N.lo }
    'mov edi, [esp+4]',                { N.hi }
    'test edi, edi'                    { dividend sign }
  ]);
  EmitB($79); npos := CodeLen; EmitB(0);           { jns .npos }
  EmitAsm386([
    'neg esi',
    'adc edi, 0',
    'neg edi',                         { abs dividend }
    'or ebx, 2',                       { remainder negate }
    'xor ebx, 1'                       { flip quotient negate }
  ]);
  PatchRel8(npos);         { .npos: }
  EmitAsm386([
    'mov [esp+4], ebx',                { flags, N.hi, N.lo }
    'mov [esp], edi',
    'push esi'
  ]);
  EmitUDivMod64Core_386(wantMod);                  { result in edx:eax }
  EmitAsm386('pop ebx');
  if wantMod then
    begin EmitB($F6); EmitB($C3); EmitB($02); end  { test bl, 2 }
  else
    begin EmitB($F6); EmitB($C3); EmitB($01); end; { test bl, 1 }
  EmitB($74); doneOff := CodeLen; EmitB(0);        { jz .done }
  EmitAsm386([
    'neg eax',
    'adc edx, 0',
    'neg edx'                          { apply sign }
  ]);
  PatchRel8(doneOff);   { .done: }
end;

procedure EmitBinop64_386(left, right, op: Integer; signedOp: Boolean;
  qchk, qchkUns: Boolean);
{ Evaluate (left OP right) as a 64-bit operation. left is spilled to the stack
  ([esp]=lo, [esp+4]=hi); right is materialized into edx:eax. Arithmetic/bit
  ops leave the 64-bit result in edx:eax; comparisons leave 0/1 in eax. }
var skipOff, pMulSkip, pMulProc, k: Integer; c: Int64;
begin
  { a constant operand whose high word is zero: `x & 0xff`, `(u32)x`,
    `x | 4`, `x + 1`, which C code full of int promotions makes 64-bit
    here. The other word is known, so no pair is spilled: `and eax, c;
    xor edx, edx` (nothing but the xor for 0xffffffff), `or`/`xor eax, c`,
    `add eax, c; adc edx, 0`. The spill-and-pair form was 25 bytes; Linux's
    16-bit setup has some 200 of them, against its 32 KB limit. }
  if (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor)) or
     ((op = Ord(tkPlus)) and not qchk) then
  begin
    k := -1;
    if (right >= 0) and (IRKind[right] = IR_CONST_INT) and (IRIVal[right] >= 0) and
       (IRIVal[right] <= $FFFFFFFF) then k := right
    else if (op <> Ord(tkMinus)) and (left >= 0) and (IRKind[left] = IR_CONST_INT) and
       (IRIVal[left] >= 0) and (IRIVal[left] <= $FFFFFFFF) then
    begin
      k := left; left := right;
    end;
    if k >= 0 then
    begin
      c := IRIVal[k];
      if c > $7FFFFFFF then c := c - $100000000;   { the imm32's bits }
      EmitNode64_386(left);
      if op = Ord(tkAnd) then
      begin
        if c <> -1 then EmitAsm386(['and eax, %', c]);
        EmitAsm386('xor edx, edx');
      end
      else if op = Ord(tkOr) then
      begin
        if c <> 0 then EmitAsm386(['or eax, %', c]);
      end
      else if op = Ord(tkXor) then
      begin
        if c <> 0 then EmitAsm386(['xor eax, %', c]);
      end
      else
      begin
        if c <> 0 then EmitAsm386(['add eax, %', c, 'adc edx, 0']);
      end;
      Exit;
    end;
  end;
  EmitNode64_386(left);
  EmitAsm386([
    'push edx',                        { left hi }
    'push eax'                         { left lo }
  ]);
  EmitNode64_386(right);                           { right -> edx:eax }

  if op = Ord(tkPlus) then
  begin
    EmitAsm386([
      'add eax, [esp]',
      'adc edx, [esp+4]'
    ]);
    { {$Q+}: the hi-word adc's flags carry the 64-bit verdict; check BEFORE
      the flag-clobbering add esp (feature-overflow-checks-cross-and-intrinsics). }
    if qchk then EmitOvfCheckX64(qchkUns);
    EmitAsm386('add esp, 8');
  end
  else if op = Ord(tkMinus) then
  begin
    EmitAsm386([
      'mov ecx, [esp]',                  { left lo }
      'mov ebx, [esp+4]',                { left hi }
      'sub ecx, eax',
      'sbb ebx, edx'
    ]);
    { {$Q+}: hi-word sbb flags = 64-bit verdict (movs below preserve flags,
      but check here before anything clobbers). Checked MUL is not ported to
      the 32-bit pairs yet — add/sub only, like the ticket records. }
    if qchk then EmitOvfCheckX64(qchkUns);
    EmitAsm386([
      'mov eax, ecx',
      'mov edx, ebx',
      'add esp, 8'
    ]);
  end
  else if op = Ord(tkAnd) then
  begin
    EmitAsm386([
      'and eax, [esp]',
      'and edx, [esp+4]',
      'add esp, 8'
    ]);
  end
  else if op = Ord(tkOr) then
  begin
    EmitAsm386([
      'or eax, [esp]',
      'or edx, [esp+4]',
      'add esp, 8'
    ]);
  end
  else if op = Ord(tkXor) then
  begin
    EmitAsm386([
      'xor eax, [esp]',
      'xor edx, [esp+4]',
      'add esp, 8'
    ]);
  end
  else if op = Ord(tkStar) then
  begin
    if qchk and qchkUns then
    begin
      { {$Q+} unsigned checked mul: verdict in edi BEFORE the product (B is
        pushed around the mul-clobbering detection, A stays at [esp+8..]).
        Overflow iff both hi words non-zero, either cross product's high
        half non-zero, or the result-hi sum carries out. Signed checked mul
        stays deferred on the 32-bit pairs. }
      EmitAsm386([
        'xor edi, edi',
        'mov ecx, [esp+4]',                { Ahi }
        'test ecx, ecx',
        'jz short .bothhi',                { Ahi = 0: not both hi }
        'test edx, edx',                   { Bhi }
        'jz short .bothhi',
        'or edi, 1',
        '.bothhi:',
        'push eax',                        { Blo }
        'push edx',                        { push edx (Bhi) -- [esp]=Bhi [esp+4]=Blo [esp+8]=Alo [esp+12]=Ahi }
        'mov eax, [esp+8]',                { Alo }
        'mul dword [esp]',                 { Alo*Bhi }
        'test edx, edx',                   { high half }
        'jz short .x1',
        'or edi, 1',
        '.x1:',
        'mov eax, [esp+12]',               { Ahi }
        'mul dword [esp+4]',               { Ahi*Blo }
        'test edx, edx',
        'jz short .x2',
        'or edi, 1',
        '.x2:',
        'mov eax, [esp+8]',                { Alo }
        'mul dword [esp+4]',               { Alo*Blo }
        'mov esi, edx',                    { mulhu(Alo,Blo) }
        'mov eax, [esp+8]',                { Alo }
        'imul eax, [esp]',                 { lo(Alo*Bhi) }
        'add esi, eax',
        'jnc short .c1',
        'or edi, 1',
        '.c1:',
        'mov eax, [esp+12]',               { Ahi }
        'imul eax, [esp+4]',               { lo(Ahi*Blo) }
        'add esi, eax',
        'jnc short .c2',
        'or edi, 1',
        '.c2:',
        'pop edx',                         { Bhi restored }
        'pop eax'                          { Blo restored }
      ]);
    end;
    { A=left ([esp]=Alo,[esp+4]=Ahi), B=right (eax=Blo, edx=Bhi).
      result.lo:hi = Alo*Blo + ((Ahi*Blo + Alo*Bhi) << 32) (low 64). }
    EmitAsm386([
      'mov ecx, edx',                    { Bhi }
      'imul ecx, [esp]',                 { Bhi*Alo }
      'mov ebx, eax',                    { Blo }
      'imul eax, [esp+4]',               { Blo*Ahi }
      'add ecx, eax',                    { cross terms }
      'mov eax, ebx',                    { Blo }
      'mul dword [esp]',                 { Blo*Alo -> edx:eax }
      'add edx, ecx',
      'add esp, 8'
    ]);
    if qchk and qchkUns then
    begin
      EmitAsm386('test edi, edi');
      EmitB($74); pMulSkip := CodeLen; EmitB(0);   { jz skip (no overflow) }
      pMulProc := FindProc('PXXOverflow');
      if pMulProc < 0 then
        Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
      EmitCallProc(pMulProc);
      PatchRel8(pMulSkip);
    end;
  end
  else if (op = Ord(tkShl)) or (op = Ord(tkShrLogical)) or (op = Ord(tkShr)) then
  begin
    { shift count in eax (right.lo) -> cl; value = left from stack. }
    EmitAsm386([
      'mov ecx, eax',                    { count }
      'pop eax',                         { lo }
      'pop edx'                          { hi }
    ]);
    { A <8-byte LEFT operand reaches this pair path SIGN-EXTENDED by the
      64-bit promotion, but Pascal `shr`/`shl` operate at the OPERAND's width:
      `longint($80000000) shr 9` is a 32-bit LOGICAL shift (4194304), not a
      64-bit shift of the sign-extended pair (-4194304). Mirror the x86-64
      fix (bug-shl-signed-integer-width): zero the hi word before a logical
      shr; re-derive the narrow result after a shl. Found by the first
      --wide --cross pasmith run (seed 60). }
    if (op = Ord(tkShrLogical)) and (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) then
    begin
      EmitAsm386('xor edx, edx');  { 32-bit operand: zero-extend }
    end;
    if op = Ord(tkShl) then
    begin
      EmitAsm386([
        'shld edx, eax, cl',
        'shl eax, cl',
        'test cl, 32'
      ]);
      EmitB($74); skipOff := CodeLen; EmitB(0);    { je .done }
      EmitAsm386([
        'mov edx, eax',
        'xor eax, eax'
      ]);
      PatchRel8(skipOff);
      if TypeSlotSize(IntToTypeKind(IRTk[left])) < 8 then
      begin
        { narrow operand: the result is the low 32 bits, sign/zero-extended
          (longint(1) shl 31 = -2147483648, matching FPC and x86-64). }
        if TypeSigned(IntToTypeKind(IRTk[left])) then
        begin
          EmitAsm386([
            'mov edx, eax',
            'sar edx, 31'                      { sign-extend }
          ]);
        end
        else
        begin
          EmitAsm386('xor edx, edx');  { zero-extend }
        end;
      end;
    end
    else if op = Ord(tkShr) then   { not signedOp: an unsigned COUNT is no reason to shift in zeros }
    begin
      { C signed '>>' — arithmetic (sign-propagating) shift right }
      EmitAsm386([
        'shrd eax, edx, cl',
        'sar edx, cl',
        'test cl, 32'
      ]);
      EmitB($74); skipOff := CodeLen; EmitB(0);    { je .done }
      EmitAsm386([
        'mov eax, edx',
        'sar edx, 31'                      { sign-fill }
      ]);
      PatchRel8(skipOff);
    end
    else
    begin
      { Pascal 'shr' (tkIdent) or C unsigned '>>' — logical shift right }
      EmitAsm386([
        'shrd eax, edx, cl',
        'shr edx, cl',
        'test cl, 32'
      ]);
      EmitB($74); skipOff := CodeLen; EmitB(0);    { je .done }
      EmitAsm386([
        'mov eax, edx',
        'xor edx, edx'
      ]);
      PatchRel8(skipOff);
    end;
  end
  else if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    { dividend (left) is already at [esp]/[esp+4]; divisor (right) in edx:eax. }
    if signedOp then EmitIDivMod64Core_386(op = Ord(tkMod))
    else EmitUDivMod64Core_386(op = Ord(tkMod));
  end
  else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
  begin
    EmitAsm386([
      'mov ecx, [esp]',                  { left lo }
      'xor ecx, eax',
      'mov ebx, [esp+4]',                { left hi }
      'xor ebx, edx',
      'add esp, 8',                      { before the flag-setting or }
      'or ecx, ebx'                      { zero iff equal }
    ]);
    if op = Ord(tkEq) then
      begin EmitB($0F); EmitB($94); EmitB($C0); end   { sete al }
    else
      begin EmitB($0F); EmitB($95); EmitB($C0); end;  { setne al }
    EmitAsm386('movzx eax, al');
  end
  else if (op = Ord(tkLt)) or (op = Ord(tkLe)) or
          (op = Ord(tkGt)) or (op = Ord(tkGe)) then
  begin
    { Compute left - right (or right - left) via (sub lo, sbb hi); the flags of
      the final sbb give the full 64-bit ordered comparison. setl/setb yields
      "first operand < second"; <= and >= are derived by negating. }
    EmitAsm386([
      'mov ecx, [esp]',                  { left lo }
      'mov ebx, [esp+4]',                { left hi }
      'add esp, 8'
    ]);
    if (op = Ord(tkGt)) or (op = Ord(tkLe)) then
    begin
      EmitAsm386([
        'sub eax, ecx',                    { right.lo-left.lo }
        'sbb edx, ebx'                     { right.hi-left.hi }
      ]);
    end
    else
    begin
      EmitAsm386([
        'sub ecx, eax',                    { left.lo-right.lo }
        'sbb ebx, edx'                     { left.hi-right.hi }
      ]);
    end;
    if signedOp then
      begin EmitB($0F); EmitB($9C); EmitB($C0); end   { setl al }
    else
      begin EmitB($0F); EmitB($92); EmitB($C0); end;  { setb al }
    if (op = Ord(tkLe)) or (op = Ord(tkGe)) then
      begin EmitB($34); EmitB($01); end;           { xor al, 1 }
    EmitAsm386('movzx eax, al');
  end
  else
    Error('target i386: 64-bit binop operator not yet supported');
end;

procedure EmitOvfCheckNarrow386Trap;
{ {$Q+} narrow-store trap tail: flags hold `cmp ecx, eax` of the re-extended
  low width vs the exact 32-bit value — trap on mismatch
  (bug-qplus-narrow-32bit-backends). }
var pSkip, procIdx: Integer;
begin
  EmitB($74);                            { je skip (in range) }
  pSkip := CodeLen; EmitB(0);
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  PatchRel8(pSkip);
end;

procedure EmitIntToXmm386(dst: Integer; srcTk: TTypeKind);
{ integer value -> xmm<dst> as double, by source type. A 64-BIT source lives in
  the eax(lo):edx(hi) pair; the plain cvtsi2sd consumed only eax, so
  `d := int64var` silently dropped the high word
  (bug-cross-32bit-int64-to-double-low-word). Computed as
  double(hi)*2^32 + double(unsigned lo) — hi signed for Int64, unsigned for
  QWord — with the 2^32 constant materialised on the stack ([esp] while the
  sequence runs). Unsigned 32-bit sources get the +2^32 fixup (cvtsi2sd is
  signed). xmm7 is scratch (unused elsewhere in this backend). }
begin
  if (srcTk = tyInt64) or (srcTk = tyUInt64) then
  begin
    EmitAsm386([
      'push 0x41f00000',                 { 2^32 hi }
      'push 0',                          { 2^32 lo }
      'cvtsi2sd %xmm, eax', dst,         { lo, signed }
      'test eax, eax',
      'jns short .lo',
      'addsd %xmm, [esp]', dst,          { +2^32 }
      '.lo:',
      'cvtsi2sd xmm7, edx'               { hi, signed }
    ]);
    if srcTk = tyUInt64 then
      EmitAsm386([
        'test edx, edx',
        'jns short .hi',
        'addsd xmm7, [esp]',
        '.hi:'
      ]);
    EmitAsm386([
      'mulsd xmm7, [esp]',               { *2^32 }
      'addsd %xmm, xmm7', dst,
      'add esp, 8'
    ]);
  end
  else if (srcTk = tyUInt32) or (srcTk = tyNativeUInt) then
  begin
    { unsigned 32-bit: the signed cvtsi2sd read cardinal >= 2^31 negative. }
    EmitAsm386([
      'push 0x41f00000',                 { 2^32 hi }
      'push 0',                          { 2^32 lo }
      'cvtsi2sd %xmm, eax', dst,
      'test eax, eax',
      'jns short .pos',
      'addsd %xmm, [esp]', dst,          { +2^32 }
      '.pos:',
      'add esp, 8'
    ]);
  end
  else
    EmitAsm386(['cvtsi2sd %xmm, eax', dst]);
end;

procedure EmitClampEcxToStrCap386(cap: Integer);
{ ecx = source string length about to be copied into a frozen inline buffer.
  Clamp to the destination capacity — truncating `string[N]` assignment
  (bug-pascal-shortstring-no-truncation-buffer-overrun). }
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  EmitB($81); EmitB($F9); EmitI32(cap);   { cmp ecx, cap (imm32 even when small) }
  EmitAsm386([
    'jle short .keep',
    'mov ecx, %', cap,
    '.keep:'
  ]);
end;


{ `s := s + x` appended into s's own block instead of built fresh from both
  halves — the difference between an append loop being O(n) and O(n^2). The
  recogniser IRIsSelfStrAppend is shared (forwarded in compiler.pas); the work
  of unpacking the right operand is in the runtime, so this emits nothing but an
  ordinary 2-argument call.

  cdecl, args pushed LEFT TO RIGHT as everywhere else in this backend (see the
  PXXStrConcat call site): arg0 = the address of s's slot, arg1 = the handle or
  the character code. The value is parked in ecx across the slot-address
  computation, which is a lea or a mov-immediate and cannot clobber it. }
procedure EmitAnsiStrAppendToSym386(symIdx, rhs: Integer);
var procIdx: Integer;
begin
  IREmitNode386(rhs);                             { eax = handle, or char code }
  EmitAsm386('mov ecx, eax');
  if Syms[symIdx].Kind = skGlobal then
    begin EmitB($B8); EmitGlobRef(Syms[symIdx].Offset); end        { mov eax, &slot }
  else
    begin EmitB($8D); EmitFrameDisp386($85, Syms[symIdx].Offset); end; { lea eax, [ebp+off] }
  EmitAsm386([
    'push eax',                        { arg0 = strSlot }
    'push ecx'                         { arg1 = srcH/chCode }
  ]);
  if IntToTypeKind(IRTk[rhs]) = tyChar then
    procIdx := FindProc('PXXStrAppendChar')
  else
    procIdx := FindProc('PXXStrAppendStr');
  if procIdx < 0 then Error('compiler error: PXXStrAppendStr/Char not found in builtin unit');
  EmitCallProc(procIdx);
  EmitB($81); EmitB($C4); EmitI32(8);             { add esp, 8 }
end;

procedure EmitFrozenSysPath386(si: Integer);
{ eax := a NUL-terminated path from the frozen string symbol si: its buffer
  address as IR_LEA computes it here (global abs32, a slot holding the caller's
  buffer, or the local's own address), NUL at data+len, then the DATA address.
  bug-a-three-targets-refuse-a-shortstring-sysopen-path-four-implement-it }
begin
  if Syms[si].Kind = skGlobal then
    begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end            { mov eax, abs32 }
  else if ABIParamSlotHoldsValueAddr(si) then
    begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end    { mov eax, [ebp+off] }
  else
    begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end;   { lea eax, [ebp+off] }
  EmitLoadStrLen386(1, 0, Syms[si].TypeKind);                      { ecx = len }
  EmitLeaStrData386(0, Syms[si].TypeKind);                         { eax = data }
  EmitB($C6); EmitB($04); EmitB($08); EmitB($00);                  { mov byte [eax+ecx], 0 }
end;

procedure I386FloatResult(procIdx: Integer);
{ A pxx routine returns a float's bits in eax(:edx); the value model wants them
  in xmm0, a Single widened to a double. Asked behind every kind of call: the
  virtual and the indirect ones left out this step, and `f(2.0, 1.0)` through a
  procedural variable was whatever xmm0 held last.
  bug-p-a-double-result-of-an-indirect-or-virtual-call-is-garbage-on-32-bit }
begin
  if Procs[procIdx].RetType = tySingle then
    EmitAsm386([
      'movd xmm0, eax',
      'cvtss2sd xmm0, xmm0'
    ])
  else if TypeIsFloat(Procs[procIdx].RetType) then
    EmitAsm386([
      'push edx',                        { hi }
      'push eax',                        { lo }
      'movsd xmm0, [esp]',
      'add esp, 8'
    ]);
end;

function I386CmpMemImm(at: Integer; imm: Int64): Boolean;
{ A COMPARE OF ONE LOADED WORD WITH A CONSTANT. The code since at is only
  `mov eax, [ebp+d]` or `mov eax, [sym+k]` (A1), and the compare's setcc
  writes eax next: the load goes and the compare names the memory,
  `cmp dword [ebp+d], imm` (83/81 /7), 3 bytes fewer for an imm8. C at -O1
  and up, not with -g. }
var n, fx, kind, v: Integer;
begin
  Result := False;
  if (not CProgramMode) or (OptLevel < 1) or DebugInfo then Exit;
  if (at < 0) or (imm < -2147483648) or (imm > 2147483647) then Exit;
  n := CodeLen - at;
  kind := -1; fx := -1; v := 0;
  if (n = 3) and (Code[at] = $8B) and (Code[at + 1] = $45) then
    v := Code[at + 2]
  else if (n = 6) and (Code[at] = $8B) and (Code[at + 1] = $85) then
    v := I386SbRead32(at + 2)
  else if (n = 5) and (Code[at] = $A1) then
  begin
    fx := at + 1;
    if (GlobFixCount > 0) and (GlobFix[GlobFixCount - 1].CodePos = fx) and
       (not GlobFixPCRel[GlobFixCount - 1]) and (GlobFixTrail[GlobFixCount - 1] = 0) and
       (GlobFixTls[GlobFixCount - 1] = 0) then kind := 0
    else if (FixCount > 0) and (Fixups[FixCount - 1].CodePos = fx) and (not FixupPCRel[FixCount - 1]) then
      kind := 1
    else Exit;
    v := I386SbRead32(fx);
  end
  else Exit;
  CodeLen := at;
  if (imm >= -128) and (imm <= 127) then EmitB($83) else EmitB($81);
  if n = 3 then begin EmitB($7D); EmitB(Byte(v and $FF)); end           { [ebp+d8] }
  else if n = 6 then begin EmitB($BD); EmitI32(v); end                   { [ebp+d32] }
  else
  begin
    EmitB($3D);                                                          { [sym+k] }
    if kind = 0 then GlobFix[GlobFixCount - 1].CodePos := CodeLen
    else Fixups[FixCount - 1].CodePos := CodeLen;
    EmitI32(v);
  end;
  if (imm >= -128) and (imm <= 127) then EmitB(Byte(imm and $FF)) else EmitI32(Integer(imm));
  X386InstrStart := -1;
  I386ConstEaxEnd := -1;
  I386StoreEnd := -1;
  Result := True;
end;

function I386FrameLeaSince(at: Integer; var off: Integer): Boolean;
{ The code since at is exactly `lea eax, [ebp+off]`: an address in the
  frame, which the load or store through it can name itself. C at -O1+,
  not with -g. }
var n: Integer;
begin
  Result := False;
  if (not CProgramMode) or (OptLevel < 1) or DebugInfo or (at < 0) then Exit;
  n := CodeLen - at;
  if (n = 3) and (Code[at] = $8D) and (Code[at + 1] = $45) then
  begin
    off := Code[at + 2];
    if off > 127 then off := off - 256;
    Result := True;
  end
  else if (n = 6) and (Code[at] = $8D) and (Code[at + 1] = $85) then
  begin
    off := I386SbRead32(at + 2);
    Result := True;
  end;
end;

function I386CmpByteImm(at: Integer; imm: Int64): Boolean;
{ `x == k` / `x != k` WHERE x's CODE ENDS IN ITS BYTE LOAD: since at, no
  branch, and the last instruction movzx or movsx eax, byte [m] (m through
  eax, ebp, or eax/ebp plus a displacement). k within the byte's range
  (0..255 zero-extended, -128..127 sign-extended), so the byte equals k
  exactly when the widened value does: `cmp byte [m], k` (80 /7) replaces
  the load, and the setcc after it writes eax. Equality only. }
var q, last, len, mm, jp, js, mr, md: Integer;
begin
  Result := False;
  if (not CProgramMode) or (OptLevel < 1) or DebugInfo or (at < 0) then Exit;
  q := at; last := -1;
  while q < CodeLen do
  begin
    mm := 0;
    if not I386SbInsn(q, CodeLen, len, mm, jp, js) then Exit;
    if jp >= 0 then Exit;
    last := q;
    q := q + len;
  end;
  if (last < 0) or (q <> CodeLen) or (CodeLen - last < 3) then Exit;
  if Code[last] <> $0F then Exit;
  if Code[last + 1] = $B6 then
  begin
    if (imm < 0) or (imm > 255) then Exit;
  end
  else if Code[last + 1] = $BE then
  begin
    if (imm < -128) or (imm > 127) then Exit;
  end
  else Exit;
  mr := Code[last + 2];
  if ((mr shr 3) and 7) <> 0 then Exit;             { into eax }
  md := mr shr 6;
  if md = 3 then Exit;
  if not (((mr and 7) = 0) or (((mr and 7) = 5) and (md <> 0))) then Exit;   { [eax(+d)] or [ebp+d] }
  if md = 0 then len := 3 else if md = 1 then len := 4 else len := 7;
  if CodeLen - last <> len then Exit;               { no SIB, disp 0/1/4 }
  { opcode 0F xx ModRM disp -> 80 ModRM/7 disp imm8: one byte shorter
    before the immediate; the displacement bytes move down one }
  Code[last] := $80;
  Code[last + 1] := Byte(mr or $38);
  for q := last + 3 to CodeLen - 1 do Code[q - 1] := Code[q];
  CodeLen := CodeLen - 1;
  EmitB(Byte(imm and $FF));
  X386InstrStart := -1;
  I386ConstEaxEnd := -1;
  I386StoreEnd := -1;
  Result := True;
end;

function I386AbsLoadToEcx(pushAt: Integer): Boolean;
{ A BINOP'S RIGHT OPERAND THAT WAS ONE LOAD FROM A FIXED ADDRESS. The code
  since pushAt is `push eax` and then only `mov eax, [sym+k]` (A1) or
  `movzx/movsx eax, [sym+k]` (0F xx 05): the push goes and the load names
  ecx, `mov ecx, [sym+k]`, where the general form went on with
  `mov ecx, eax; pop eax`. The one relocation moves with its field. C at
  -O1 and up, not with -g (no line rows inside). }
var at, fx, kind, v: Integer;
begin
  Result := False;
  if (not CProgramMode) or (OptLevel < 1) or DebugInfo then Exit;
  if (pushAt < 0) or (pushAt >= CodeLen) or (Code[pushAt] <> $50) then Exit;
  at := pushAt + 1;
  if (CodeLen - at = 5) and (Code[at] = $A1) then fx := at + 1
  else if (CodeLen - at = 7) and (Code[at] = $0F) and
          ((Code[at + 1] = $B6) or (Code[at + 1] = $B7) or (Code[at + 1] = $BE) or (Code[at + 1] = $BF)) and
          (Code[at + 2] = $05) then fx := at + 3
  else Exit;
  kind := -1;
  if (GlobFixCount > 0) and (GlobFix[GlobFixCount - 1].CodePos = fx) and
     (not GlobFixPCRel[GlobFixCount - 1]) and (GlobFixTrail[GlobFixCount - 1] = 0) and
     (GlobFixTls[GlobFixCount - 1] = 0) then kind := 0
  else if (FixCount > 0) and (Fixups[FixCount - 1].CodePos = fx) and (not FixupPCRel[FixCount - 1]) then
    kind := 1;
  if kind < 0 then Exit;
  v := I386SbRead32(fx);
  CodeLen := pushAt;
  if Code[at] = $A1 then
  begin
    EmitB($8B); EmitB($0D);                         { mov ecx, [sym+k] }
  end
  else
  begin
    EmitB($0F); EmitB(Code[at + 1]); EmitB($0D);    { movzx/movsx ecx, [sym+k] }
  end;
  if kind = 0 then GlobFix[GlobFixCount - 1].CodePos := CodeLen
  else Fixups[FixCount - 1].CodePos := CodeLen;
  EmitI32(v);
  X386InstrStart := -1;
  Result := True;
end;

function TryEmitLeaPlus386(base: Integer; k: Int64): Boolean;
{ The address of a plain symbol plus a constant -- a field, or an element at
  a constant index -- as ONE instruction: `lea eax, [ebp+off+k]` for a local,
  `mov eax, sym+k` for a global, where it was the symbol's address and then
  `add eax, k` (3 to 5 bytes more). Only what IR_LEA's plain tail emits: not
  a dynamic array, an AnsiString handle, or a slot that holds a pointer. A
  global only strictly inside its own storage (one past its end may be another
  symbol's base), and not in a PIC object, whose data references go through
  the anchor. The fixup keeps the global's own start (GlobFixBase), so an
  import, or an export another object's definition may replace, relocates
  against its symbol with k as the addend (ObjGlobFixDataSym). An import
  only in an object: an executable has no definition for it. }
var si, n: Integer;
begin
  Result := False;
  { a field, or an element at a constant index, of such an address is one
    more constant: `cfg.d[2]` is cfg+10 (C only; the IR_INDEX arm's string
    copy-on-write and dynamic-array cases are refused by name) }
  while (base >= 0) and CProgramMode and
        ((IRKind[base] = IR_FIELD) or
         ((IRKind[base] = IR_INDEX) and (IRB[base] >= 0) and (IRKind[IRB[base]] = IR_CONST_INT) and
          (not TypeIsFloat(IntToTypeKind(IRTk[IRB[base]]))) and
          (not IRIndexNeedsStrCOW(IRA[base], Integer(IRIVal[base]))))) do
  begin
    if IRKind[base] = IR_FIELD then k := k + IRIVal[base]
    else k := k + (IRIVal[IRB[base]] - IRC[base]) * IRIVal[base];
    base := IRA[base];
    if (k < -2147483647) or (k > 2147483647) then Exit;
  end;
  if (base < 0) or (IRKind[base] <> IR_LEA) then Exit;
  if (k < -2147483647) or (k > 2147483647) then Exit;
  si := IRA[base];
  if Syms[si].IsArray and (Syms[si].ArrLen = -1) then Exit;
  if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray then Exit;
  if Syms[si].Kind = skGlobal then
  begin
    if EmitObjMode and not C386NoPic then Exit;
    if (not EmitObjMode) and (si < Length(SymObjDataExternOnly)) and SymObjDataExternOnly[si] then Exit;
    if (k < 0) or (k >= SymAllocSize[si]) then Exit;
    n := GlobFixCount;
    EmitB($B8); EmitGlobRef(Syms[si].Offset + Integer(k));   { mov eax, sym+k }
    if (k <> 0) and (GlobFixCount = n + 1) then GlobFixBase[n] := Syms[si].Offset;
  end
  else if ABIParamSlotHoldsValueAddr(si) then
    Exit
  else
  begin
    EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset + k);  { lea eax, [ebp+off+k] }
  end;
  Result := True;
end;

procedure EmitPushArgEax386(argExpr: Integer);
{ The word-argument push of a call ladder: `push eax`. When the argument is
  a 32-bit constant and its `mov eax, imm32` is the last thing emitted, the
  pair becomes `push imm` (2 bytes for an imm8, 5 for an imm32, where the pair
  was 6): nothing after an argument push reads eax before the next argument
  or the call writes it. Linux's 16-bit setup: some 200 constant arguments
  (port numbers, sizes, flags). }
var v: Int64;
begin
  if (argExpr >= 0) and (IRKind[argExpr] = IR_CONST_INT) and
     (not TypeIsFloat(IntToTypeKind(IRTk[argExpr]))) and
     (not Is64Bit386(IntToTypeKind(IRTk[argExpr]))) and
     (I386ConstEaxEnd >= 2) and (I386ConstEaxEnd = CodeLen) then
  begin
    if (Code[CodeLen - 2] = $31) and (Code[CodeLen - 1] = $C0) then
    begin
      CodeLen := CodeLen - 2;                          { the zero form, `xor eax, eax` }
      I386ConstEaxEnd := -1;
      EmitB($6A); EmitB(0);                            { push 0 }
      Exit;
    end;
    if I386ConstEaxEnd >= 5 then
      if Code[CodeLen - 5] = $B8 then
      begin
        v := IRIVal[argExpr] and $FFFFFFFF;
        if v > $7FFFFFFF then v := v - $100000000;
        CodeLen := CodeLen - 5;
        I386ConstEaxEnd := -1;
        if (v >= -128) and (v <= 127) then
          begin EmitB($6A); EmitB(Byte(v and $FF)); end   { push imm8 }
        else
          begin EmitB($68); EmitI32(v); end;            { push imm32 }
        Exit;
      end;
  end;
  I386ConstEaxEnd := -1;
  EmitAsm386('push eax');
end;

function I386IsFrameWord(n: Integer): Boolean;
{ n reads a 4-byte integer or pointer local or by-value parameter: one
  `mov r, [ebp+off]` loads it into any register. The binop's right-operand
  test, shared. }
begin
  Result := (n >= 0) and (IRKind[n] = IR_LOAD_SYM) and (IRA[n] >= 0) and
    ((Syms[IRA[n]].Kind = skLocal) or
     ((Syms[IRA[n]].Kind = skParam) and not Syms[IRA[n]].IsRef)) and
    (not Syms[IRA[n]].IsArray) and
    (TypeSlotSize(Syms[IRA[n]].TypeKind) = 4) and
    (not TypeIsFloat(Syms[IRA[n]].TypeKind)) and
    (not Is64Bit386(Syms[IRA[n]].TypeKind)) and
    (Syms[IRA[n]].TypeKind <> tyRecord) and
    (Syms[IRA[n]].TypeKind <> tyVariant) and
    (not TypeIsFloat(IntToTypeKind(IRTk[n]))) and
    (not Is64Bit386(IntToTypeKind(IRTk[n])));
end;

function I386PtrDisp(n: Integer; var sym: Integer; var disp: Int64; depth: Integer): Boolean;
{ n is an address `p + disp`: a pointer local or by-value parameter p
  (I386IsFrameWord), under fields and constant indexes. Such an access is
  `mov r, [ebp+p]` and then [r+disp], where the general form computes the
  address in eax with an add or a lea first. C only: no string COW, no
  dynamic-array handle on the way (neither is a frame word). }
var k: Int64;
begin
  Result := False;
  if (n < 0) or (depth > 8) or (not CProgramMode) then Exit;
  if I386IsFrameWord(n) then
  begin
    if IntToTypeKind(IRTk[n]) <> tyPointer then Exit;
    sym := IRA[n]; disp := 0; Result := True;
  end
  else if IRKind[n] = IR_FIELD then
  begin
    if not I386PtrDisp(IRA[n], sym, disp, depth + 1) then Exit;
    disp := disp + IRIVal[n];
    Result := True;
  end
  else if (IRKind[n] = IR_INDEX) and (IRKind[IRB[n]] = IR_CONST_INT) and
          (not TypeIsFloat(IntToTypeKind(IRTk[IRB[n]]))) then
  begin
    if IRIndexNeedsStrCOW(IRA[n], Integer(IRIVal[n])) then Exit;
    if not I386PtrDisp(IRA[n], sym, disp, depth + 1) then Exit;
    k := (IRIVal[IRB[n]] - IRC[n]) * IRIVal[n];
    disp := disp + k;
    Result := True;
  end;
  if Result and ((disp < -$7FFFFFFF) or (disp > $7FFFFFFF)) then Result := False;
end;

procedure I386EmitRegDisp(regField, base: Integer; disp: Int64);
{ the ModRM (and displacement) of [base+disp], base not esp or ebp }
begin
  if disp = 0 then EmitB(Byte((regField shl 3) or base))
  else if (disp >= -128) and (disp <= 127) then
    begin EmitB(Byte($40 or (regField shl 3) or base)); EmitB(Byte(disp and $FF)); end
  else
    begin EmitB(Byte($80 or (regField shl 3) or base)); EmitI32(Integer(disp)); end;
end;

function I386WidenOp(tk: TTypeKind): Byte;
{ the 0F xx of the load that widens a 1- or 2-byte value of kind tk }
begin
  if TypeSlotSize(tk) = 1 then
  begin
    if TypeSigned(tk) then Result := $BE else Result := $B6;
  end
  else if TypeSigned(tk) then Result := $BF else Result := $B7;
end;

function I386NarrowFrameLoad(n: Integer): Boolean;
{ n reads a 1- or 2-byte integer local or by-value parameter }
var si: Integer;
begin
  Result := False;
  if (n < 0) or (IRKind[n] <> IR_LOAD_SYM) or (IRA[n] < 0) then Exit;
  si := IRA[n];
  if not ((Syms[si].Kind = skLocal) or ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Exit;
  if Syms[si].IsArray or TypeIsFloat(Syms[si].TypeKind) or (not TypeIsOrdinal(Syms[si].TypeKind)) then Exit;
  if not ((TypeSlotSize(Syms[si].TypeKind) = 1) or (TypeSlotSize(Syms[si].TypeKind) = 2)) then Exit;
  if TypeIsFloat(IntToTypeKind(IRTk[n])) or Is64Bit386(IntToTypeKind(IRTk[n])) then Exit;
  Result := True;
end;

function I386PtrDispLoad(n: Integer; var sym: Integer; var disp: Int64): Boolean;
{ n is an IR_LOAD_MEM of 1, 2 or 4 integer bytes at I386PtrDisp's p + disp }
var tk: TTypeKind;
    sz: Integer;
begin
  Result := False;
  if (n < 0) or (IRKind[n] <> IR_LOAD_MEM) then Exit;
  tk := IntToTypeKind(IRTk[n]);
  sz := TypeSlotSize(tk);
  if not ((sz = 1) or (sz = 2) or (sz = 4)) then Exit;
  if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or (tk = tyChar)) then Exit;
  if TypeIsFloat(tk) or Is64Bit386(tk) then Exit;
  Result := I386PtrDisp(IRA[n], sym, disp, 0);
end;

function I386RetargetEax(st, reg: Integer): Integer;
{ The code from st to CodeLen is ONE instruction that writes eax and reads
  nothing of it: `mov eax, imm32`, `xor eax, eax`, `mov eax, [ebp+d]`,
  `movzx/movsx eax, [ebp+d]`. Rewrite it to write register reg (1 = ecx,
  2 = edx) instead and return 1; else change nothing and return 0. }
var n: Integer;
begin
  Result := 0;
  n := CodeLen - st;
  if (st < 0) or (n < 2) then Exit;
  if (n = 5) and (Code[st] = $B8) then
  begin
    Code[st] := Byte($B8 + reg);
    Result := 1;
  end
  else if (n = 2) and (Code[st] = $31) and (Code[st + 1] = $C0) then
  begin
    Code[st + 1] := Byte($C0 or (reg shl 3) or reg);
    Result := 1;
  end
  else if ((Code[st] = $8B) or (Code[st] = $8D)) and
          (((n = 3) and (Code[st + 1] = $45)) or ((n = 6) and (Code[st + 1] = $85))) then
  begin
    Code[st + 1] := Byte(Code[st + 1] or (reg shl 3));    { mov/lea reg, [ebp+d] }
    Result := 1;
  end
  else if (Code[st] = $0F) and ((Code[st + 1] = $B6) or (Code[st + 1] = $BE) or (Code[st + 1] = $B7) or (Code[st + 1] = $BF)) and
          (((n = 4) and (Code[st + 2] = $45)) or ((n = 7) and (Code[st + 2] = $85))) then
  begin
    Code[st + 2] := Byte(Code[st + 2] or (reg shl 3));
    Result := 1;
  end;
  if Result = 1 then
  begin
    I386ConstEaxEnd := -1;       { eax no longer holds the constant }
    I386StoreEnd := -1;
  end;
end;

function I386ArgReg(i: Integer): Integer;
{ regparm word i's register: eax, edx, ecx }
begin
  if i = 0 then Result := 0 else if i = 1 then Result := 2 else Result := 1;
end;

function I386AddrOneInsn(n: Integer): Boolean;
{ n is an address IREmitNode386 writes with ONE instruction, `mov eax,
  sym+k` or `lea eax, [ebp+d+k]`: a symbol's address (IR_LEA's plain tail),
  or a field or constant element of one (TryEmitLeaPlus386). The same tests
  those two make, without emitting. C at -O1+, not in a PIC object. }
var si: Integer;
    k: Int64;
    chain: Boolean;
begin
  Result := False;
  if (not CProgramMode) or (OptLevel < 1) or (n < 0) then Exit;
  if EmitObjMode and not C386NoPic then Exit;
  k := 0; chain := False;
  while (n >= 0) and
        ((IRKind[n] = IR_FIELD) or
         ((IRKind[n] = IR_INDEX) and (IRB[n] >= 0) and (IRKind[IRB[n]] = IR_CONST_INT) and
          (not TypeIsFloat(IntToTypeKind(IRTk[IRB[n]]))) and
          (not IRIndexNeedsStrCOW(IRA[n], Integer(IRIVal[n]))))) do
  begin
    if IRKind[n] = IR_FIELD then k := k + IRIVal[n]
    else k := k + (IRIVal[IRB[n]] - IRC[n]) * IRIVal[n];
    n := IRA[n];
    chain := True;
    if (k < -2147483647) or (k > 2147483647) then Exit;
  end;
  if (n < 0) or (IRKind[n] <> IR_LEA) then Exit;
  si := IRA[n];
  if si < 0 then Exit;
  if Syms[si].IsArray and (Syms[si].ArrLen = -1) then Exit;
  if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray then Exit;
  if Syms[si].Kind = skGlobal then
  begin
    if chain then
    begin
      if (not EmitObjMode) and (si < Length(SymObjDataExternOnly)) and SymObjDataExternOnly[si] then Exit;
      if (k < 0) or (k >= SymAllocSize[si]) then Exit;
    end;
    if I386ImportSlotForOff(Syms[si].Offset) <> 0 then Exit;
  end
  else if ABIParamSlotHoldsValueAddr(si) then Exit;
  Result := True;
end;

function I386ArgSmallConst(n: Integer): Boolean;
{ the small non-zero constant I386ArgSimple leaves to a push }
begin
  Result := (n >= 0) and (IRKind[n] = IR_CONST_INT) and
    (not TypeIsFloat(IntToTypeKind(IRTk[n]))) and (not Is64Bit386(IntToTypeKind(IRTk[n]))) and
    ((IRIVal[n] and $FFFFFFFF) <> 0) and (IRIVal[n] >= -128) and (IRIVal[n] <= 127);
end;

function I386ArgSimple(n: Integer): Boolean;
{ A value IREmitNode386 writes with one instruction into eax that reads no
  register except ebp: an integer constant (mov/xor; not a small one, see
  below), a by-value scalar of
  at most 4 bytes in the frame (mov/movzx/movsx [ebp+d]), a string literal's
  address (mov eax, imm32). I386RetargetEax can aim each at another
  register. }
var si: Integer;
    tk: TTypeKind;
begin
  Result := False;
  if n < 0 then Exit;
  if IRKind[n] = IR_CONST_INT then
  begin
    tk := IntToTypeKind(IRTk[n]);
    Result := (not TypeIsFloat(tk)) and (not Is64Bit386(tk));
    { push imm8 + pop is 3 bytes (5 under -m16), mov reg, imm32 is 5 (6):
      a small constant that is not zero is cheaper pushed }
    if ((IRIVal[n] and $FFFFFFFF) <> 0) and (IRIVal[n] >= -128) and (IRIVal[n] <= 127) then Result := False;
  end
  else if IRKind[n] = IR_CONST_STR then Result := True
  else if I386AddrOneInsn(n) then Result := True
  else if IRKind[n] = IR_LOAD_SYM then
  begin
    si := IRA[n];
    if (si < 0) or Syms[si].IsArray then Exit;
    if not ((Syms[si].Kind = skLocal) or ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Exit;
    tk := Syms[si].TypeKind;
    if TypeIsFloat(tk) or Is64Bit386(tk) then Exit;
    if not (TypeIsOrdinal(tk) or (tk = tyPointer)) then Exit;
    if (tk <> tyPointer) and (TypeSlotSize(tk) > 4) then Exit;
    Result := True;
  end;
end;

function I386ResultStoreStart(resSym: Integer): Integer;
{ Where the `mov [ebp+off], eax` that just ended an IR_STORE_SYM to the C
  result slot starts (3 or 6 bytes before CodeLen), or -1: no such store
  ended the code, or this is not a 4-byte result in a frame slot. Only at
  -O1 and up and without -g (a dropped store would move the line rows). }
var off: Integer;
begin
  Result := -1;
  if DebugInfo or (not CProgramMode) or (OptLevel < 1) then Exit;
  if (resSym < 0) or (I386StoreEnd < 0) or (I386StoreEnd <> CodeLen) then Exit;
  if Syms[resSym].Kind <> skLocal then Exit;
  off := Syms[resSym].Offset;
  if I386StoreOff <> off then Exit;
  if (off >= -128) and (off <= 127) then
  begin
    if (CodeLen >= 3) and (Code[CodeLen - 3] = $89) and (Code[CodeLen - 2] = $45) and
       (Code[CodeLen - 1] = Byte(off and $FF)) then Result := CodeLen - 3;
  end
  else if (CodeLen >= 6) and (Code[CodeLen - 6] = $89) and (Code[CodeLen - 5] = $85) and
          (Integer(Code[CodeLen - 4] or (Code[CodeLen - 3] shl 8) or (Code[CodeLen - 2] shl 16) or
                   (Code[CodeLen - 1] shl 24)) = off) then
    Result := CodeLen - 6;
end;

function I386AbsAddrJustEmitted(addr: Integer): Boolean;
{ Did the address just emitted end in `mov eax, sym+k` (an absolute global
  reference, the last fixup, nothing after it)? Only for an address node that
  emits nothing else -- a global, a field of one, an element at a constant
  index -- so no join label can sit behind the mov. The load through it can
  then name the address itself: `mov eax, [sym+k]`. }
var k: Integer;
begin
  Result := False;
  if addr < 0 then Exit;
  k := addr;
  { fields and constant elements, as deep as TryEmitLeaPlus386 folds them }
  while (k >= 0) and ((IRKind[k] = IR_FIELD) or
     ((IRKind[k] = IR_INDEX) and (IRB[k] >= 0))) do
  begin
    if IRKind[k] = IR_INDEX then
      if IRKind[IRB[k]] <> IR_CONST_INT then Exit;
    k := IRA[k];
    if (k >= 0) and (k <> IRA[addr]) and not CProgramMode then Exit;
  end;
  if (k < 0) or (IRKind[k] <> IR_LEA) then Exit;
  if Syms[IRA[k]].Kind <> skGlobal then Exit;
  if (CodeLen < 5) or (GlobFixCount < 1) then Exit;
  if Code[CodeLen - 5] <> $B8 then Exit;
  if GlobFix[GlobFixCount - 1].CodePos <> CodeLen - 4 then Exit;
  if GlobFixPCRel[GlobFixCount - 1] or (GlobFixTrail[GlobFixCount - 1] <> 0) or
     (GlobFixTls[GlobFixCount - 1] <> 0) then Exit;
  Result := True;
end;

procedure I386MovzxAbs(op2: Byte);
{ `mov eax, imm32` just emitted (I386AbsAddrJustEmitted) becomes
  `movzx/movsx eax, [imm32]`: 0F op2 05 disp32, the fixup two bytes on }
var d0, d1, d2, d3: Byte;
begin
  d0 := Code[CodeLen - 4]; d1 := Code[CodeLen - 3]; d2 := Code[CodeLen - 2]; d3 := Code[CodeLen - 1];
  CodeLen := CodeLen - 5;
  EmitB($0F); EmitB(op2); EmitB($05);
  EmitB(d0); EmitB(d1); EmitB(d2); EmitB(d3);
  GlobFix[GlobFixCount - 1].CodePos := CodeLen - 4;
end;

function I386SignExtIdiom(node: Integer; var x, sb: Integer): Boolean;
{ `((x & m) ^ sb) - sb` with sb = 0x80 or 0x8000 and m = 2*sb-1: the C
  frontend's sign extension of a signed char or short (CPromoteChar, the
  narrowing cast). It is movsx of x's low byte or word. }
var xr, ar: Integer;
begin
  Result := False;
  x := -1; sb := 0;
  if (IRKind[node] <> IR_BINOP) or (IRC[node] <> Ord(tkMinus)) then Exit;
  if (IRB[node] < 0) or (IRKind[IRB[node]] <> IR_CONST_INT) then Exit;
  sb := Integer(IRIVal[IRB[node]]);
  if (sb <> $80) and (sb <> $8000) then Exit;
  xr := IRA[node];
  if (xr < 0) or (IRKind[xr] <> IR_BINOP) or (IRC[xr] <> Ord(tkXor)) then Exit;
  if (IRB[xr] < 0) or (IRKind[IRB[xr]] <> IR_CONST_INT) then Exit;
  if IRIVal[IRB[xr]] <> sb then Exit;
  ar := IRA[xr];
  if (ar < 0) or (IRKind[ar] <> IR_BINOP) or (IRC[ar] <> Ord(tkAnd)) then Exit;
  if (IRB[ar] < 0) or (IRKind[IRB[ar]] <> IR_CONST_INT) then Exit;
  if IRIVal[IRB[ar]] <> 2 * sb - 1 then Exit;
  if TypeIsFloat(IntToTypeKind(IRTk[node])) or TypeIsFloat(IntToTypeKind(IRTk[IRA[ar]])) then Exit;
  if not TypeIsMachineInt(IntToTypeKind(IRTk[node])) then Exit;
  x := IRA[ar];
  Result := x >= 0;
end;

procedure IREmitNode386(node: Integer);
var
  valNode, si, left, right, op, procIdx, argNode, nArgs, argBytes, wid, sz, i, j, base: Integer;
  scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
  imm386: Int64;     { a binop's constant right operand, as its imm32 }
  argCls: Integer;   { Arg32Class of the argument being marshalled (A32_*) }
  flat386: Boolean;  { a call site under -mpreferred-stack-boundary=2: sub/add esp, no saved esp }
  sret386: Boolean;  { cdecl struct result: hidden pointer at [esp], callee pops it (I386SretOnStack) }
  classIdx, elemSize, lo, hi, itemNode, p1, p2, pNil386, pDone386: Integer;
  vaNvw, vaK, vaO1, vaO2: Integer;
  k386, recDw386: Integer;   { by-value record argument: dword index and count }
  cvRegs386, cvPop386: Integer;   { I386ConvOf of the callee: regparm words, bytes gone after the call }
  epDrop386, epFix386, epCs386, epQ386, epK386, epS386: Integer;   { IR_TERMINATE: a dead result store dropped }
  ok386: Boolean;
  argIsRec386: Boolean;
  regFast386: Boolean;   { a regparm call whose words all go in registers: no argument block }
  pd386: Int64;          { I386PtrDisp's displacement }
  rw386: Integer;        { the width of a binop's right operand loaded into ecx }
  pd386int, pd386sz: Integer;   { I386SbInsn's branch field, unused here }
  cmpAt386: Integer;            { where a binop's left operand starts }
  cgf386, cgv386, cgk386: Integer;  { an indirect call's `mov eax, [glob]`: its GlobFix or Fixups row, addend word, which table }
  vaTk: TTypeKind;   { holds IntToTypeKind(...) — keep it the enum so FPC's strict
                       enum/int boundary is satisfied (pxx erases it; FPC does not). }
  srcFrozenTk386: TTypeKind;  { frozen kind of a copy's SOURCE — its prefix width may differ from the dest's }
  memFrozenTk386: TTypeKind;  { frozen kind of a store-through-a-pointer DESTINATION }
  vaFwd: Boolean;
  vaOrder: TCallIntArr;   { grown per call: bug-ir-a-call-takes-at-most-128-arguments }
  sVal: AnsiString;
  emsg: AnsiString;
  tk, lhsTk, rhsTk: TTypeKind;
  sgn, savedLValueWrite: Boolean;
  pNilLhs, pLoopLhs, pNilRhs, pLoopRhs, pCap, nextJmp, nextJmp2, falseJmp: Integer;
  low32Dem: Boolean;   { the consumer keeps only eax (I386Low32Demand) }
  nilLenJz: Integer;   { PatchRel8 slot of the string-compare nil-length skip }
  narrow32: Boolean;   { I386NarrowBinop, when low32Dem }
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNode386(node);
    InLValueWrite := True;
    Exit;
  end;
  low32Dem := I386Low32Demand;
  I386Low32Demand := False;
  { A write to StdErr: point the runtime writers at fd 2 for this ONE node
    (PXXOutFd, builtinheap.pas), let the inline syscalls read CurWriteFd, emit
    the node as usual, then restore both. A stdout write never gets here, so its
    code is unchanged. bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    CurWriteFd := 2;
    if FindProc('PXXOutToStdErr') >= 0 then EmitCallProc(FindProc('PXXOutToStdErr'));
    IREmitNode386(node);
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
          (AsmParseBodyText386, asmenc.inc) through the i386 text engine.
          Emitting here, at final code positions, makes label fixups and
          @glob relocations natively correct. Labels are block-scoped. }
        Asm386BlockBegin;
        for i := IRA[node] to IRA[node] + IRB[node] - 1 do
          Asm386ProcessInlineLine(i);
        Asm386BlockResolve;
      end;

    IR_CONST_INT:
      begin
        if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          { Float literal: IRIVal carries the raw double bits -> xmm0. }
          EmitB($68); EmitI32(Integer(IRIVal[node] shr 32));         { push hi }
          EmitB($68); EmitI32(Integer(IRIVal[node] and $FFFFFFFF));  { push lo }
          EmitFloatUnspill386;
          Exit;
        end;
        if Is64Bit386(IntToTypeKind(IRTk[node])) then
        begin
          { Full 64-bit literal -> edx:eax. }
          { a zero word is `xor r, r`, 3 bytes fewer: nothing evaluates a
            constant between setting flags and reading them (every setcc and
            jcc here follows its own cmp) }
          if (IRIVal[node] and $FFFFFFFF) = 0 then begin EmitB($31); EmitB($C0); end   { xor eax, eax }
          else EmitAsm386(['mov eax, %', Integer(IRIVal[node] and $FFFFFFFF)]);       { mov eax, lo }
          if ((IRIVal[node] shr 32) and $FFFFFFFF) = 0 then begin EmitB($31); EmitB($D2); end   { xor edx, edx }
          else EmitAsm386(['mov edx, %', Integer(IRIVal[node] shr 32)]);               { mov edx, hi }
          Exit;
        end;
        { Ordinary ordinals use the low-dword scalar model; keep constants
          consistent with the matching load/store paths. }
        if (IRIVal[node] and $FFFFFFFF) = 0 then
          begin EmitB($31); EmitB($C0); end                  { xor eax, eax }
        else
          EmitAsm386(['mov eax, %', IRIVal[node]]);  { mov eax, imm32 }
        I386ConstEaxEnd := CodeLen;
      end;

    IR_CONST_STR:
      begin
        { Address of the interned [len:8][data] struct (inline tyString value). }
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitB($B8); EmitDataRef(Strs[si].Offset);    { mov eax, str_struct_addr }
      end;

    IR_CONST_DATA:
      begin
        { Absolute data address (sentinel-resolvable), see the x86-64 case. }
        EmitB($B8); EmitDataRef(Integer(IRIVal[node]));
      end;

    IR_TLSBASE:
      { __pxxTlsBase: the block's self-pointer at fs:[0], the convention the
        x86-64 case reads through gs. fs selects the GDT TLS entry
        EmitTlsMainInstall or the clone leg pointed at this thread's block. }
      begin
        if TargetKernel = KERNEL_MINIX then
        begin
          { --os=minix: one thread, and no fs to select its block }
          EmitB($B8); EmitGlobRef(BSS_TLS_MAIN);       { mov eax, block }
        end
        else begin
        if IRIVal[node] = 1 then
        begin
          { __pxxTlsFsReload: refresh fs's cached base first }
          EmitB($8C); EmitB($E0);                      { mov eax, fs }
          EmitB($8E); EmitB($E0);                      { mov fs, eax }
        end;
        EmitB($64); EmitB($A1); EmitI32(0);            { mov eax, fs:[0] }
        end;
      end;

    IR_FRAME:
      { get_frame: ebp is the frame pointer (push ebp; mov ebp, esp). }
      begin
        EmitAsm386('mov eax, ebp');
      end;

    IR_ALLOCA:
      begin
        { Dynamic stack allocation -- the LAST of the five backends, and the only
          one needing the saved-esp delta as well as the relocation. Model in
          full above EmitSaveCallerRspX64 in ir_codegen.inc.

          TWO i386-specific costs, both real rather than stylistic:

          NO RED ZONE. x86-64 parks its three copy registers at [rsp-8..-24],
          which is architecturally safe there and is NOT here -- anything below
          esp on i386 can be overwritten by a signal frame. So the copy
          registers spill to three frame words carved beside the base slot,
          which are above the relocated region and cannot move.

          THE DELTA IS MANDATORY. The cdecl call arm parks an ABSOLUTE esp in
          the outgoing frame and restores from it, with the argument
          sub-expressions emitted in between -- so an alloca inside an argument
          list relocates the parked slot's BYTES while its VALUE goes stale.
          `and esp,-16` means the restore cannot be rewritten as a relative add,
          because the amount subtracted is not a compile-time constant. Hence
          the base-relative conversion at the park and the restore.
          feature-a-port-alloca-to-i386-arm32-and-riscv32 }
        IREmitNode386(IRA[node]);
        EmitAsm386([
          'add eax, 15',
          'and eax, 0xfffffff0'              { and eax, -16 }
        ]);
        if X386AllocaBaseOff = 0 then
          Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
              + 'IREmitMachineCode386''s body-entry scan did not see this node');
        EmitAsm386('sub esp, eax');
        EmitB($89); EmitFrameDisp386($8D, X386AllocaBaseOff + 4);   { mov [ebp+s0], ecx }
        EmitB($89); EmitFrameDisp386($B5, X386AllocaBaseOff + 8);   { mov [ebp+s1], esi }
        EmitB($89); EmitFrameDisp386($BD, X386AllocaBaseOff + 12);  { mov [ebp+s2], edi }
        EmitB($8B); EmitFrameDisp386($8D, X386AllocaBaseOff);       { mov ecx, [ebp+base] }
        EmitAsm386('sub ecx, eax');  { base -= size }
        EmitB($89); EmitFrameDisp386($8D, X386AllocaBaseOff);       { mov [ebp+base], ecx }
        EmitAsm386([
          'mov edi, esp',                    { dst }
          'mov esi, esp',
          'add esi, eax',                    { src = the old esp }
          'sub ecx, edi',                    { byte count }
          'shr ecx, 2',                      { dword count }
          'cld'
        ]);
        EmitB($F3); EmitB($A5);                        { rep movsd }
        EmitB($8B); EmitFrameDisp386($85, X386AllocaBaseOff);       { mov eax, [ebp+base]  (the hole) }
        EmitB($8B); EmitFrameDisp386($BD, X386AllocaBaseOff + 12);  { mov edi, [ebp+s2] }
        EmitB($8B); EmitFrameDisp386($B5, X386AllocaBaseOff + 8);   { mov esi, [ebp+s1] }
        EmitB($8B); EmitFrameDisp386($8D, X386AllocaBaseOff + 4);   { mov ecx, [ebp+s0] }
      end;

    IR_LOAD_SYM:
      begin
        IREmit386CheckScalarSym(IRA[node], 'load');
        si := IRA[node];
        tk := Syms[si].TypeKind;
        if tk = tyExtended then
        begin
          { C long double: fld tbyte from its 12-byte slot, then -> xmm0. }
          if Syms[si].Kind = skGlobal then
            begin EmitB($DB); EmitB($2D); EmitGlobRef(Syms[si].Offset); end   { fld tbyte [abs] }
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);              { mov eax, [ebp+off] }
            EmitB($DB); EmitB($28);                                        { fld tbyte [eax] }
          end
          else
            begin EmitB($DB); EmitFrameDisp386($AD, Syms[si].Offset); end;  { fld tbyte [ebp+off] }
          EmitSt0ToXmm0_386;
          Exit;
        end;
        if TypeIsFloat(tk) then
        begin
          { Float load -> xmm0 (Single widened to double). }
          if Syms[si].Kind = skGlobal then
          begin
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($10); EmitB($05); EmitGlobRef(Syms[si].Offset); end  { movss xmm0,[abs] }
            else
              begin EmitB($F2); EmitB($0F); EmitB($10); EmitB($05); EmitGlobRef(Syms[si].Offset); end; { movsd xmm0,[abs] }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);  { mov eax, [ebp+off] }
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($10); EmitB($00); end  { movss xmm0,[eax] }
            else
              begin EmitB($F2); EmitB($0F); EmitB($10); EmitB($00); end; { movsd xmm0,[eax] }
          end
          else
          begin
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($10); EmitFrameDisp386($85, Syms[si].Offset); end  { movss xmm0,[ebp+off] }
            else
              begin EmitB($F2); EmitB($0F); EmitB($10); EmitFrameDisp386($85, Syms[si].Offset); end; { movsd xmm0,[ebp+off] }
          end;
          if tk = tySingle then
            begin EmitB($F3); EmitB($0F); EmitB($5A); EmitB($C0); end;   { cvtss2sd xmm0, xmm0 }
          Exit;
        end;
        if tk = tyVariant then
        begin
          { Variant in value position = its slot address. }
          EmitLoadVariantAddr386(node);
          Exit;
        end;
        if (tk = tyRecord) and
           (Syms[si].IsArray or (RecSize(SymTR[si].RecId) > 8)) then
        begin
          { A record LARGER than one machine pair in value position = its slot
            address (by-reference value model). The slot holds the storage. }
          if Syms[si].Kind = skGlobal then
            begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end          { mov eax, slot addr }
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end  { mov eax, [ebp+off] = &record }
          else
            begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end; { lea eax, [ebp+off] }
          Exit;
        end;
        { A record of at most 8 bytes loads its VALUE into edx:eax, like every
          other backend. i386 used to return the slot ADDRESS for EVERY record —
          its comment claimed that mirrored x86-64, and it does not: x86-64 has no
          tyRecord arm at all and falls through to the 8-byte value load, arm32
          and riscv32 both added an explicit 5..8-byte value arm
          (bug-arm32-record-byvalue-over-4-bytes-abi-gap,
          bug-riscv32-byval-record-param-one-word). i386 was the only outlier.

          It mattered because a COM INTERFACE is a one-word record: `a as IB`
          lowers to IR_LOAD_SYM of the interface variable, so i386 handed
          PXXIntfAddRef the SLOT ADDRESS where every other target hands it the
          handle. One extra level of indirection, so the RTTI walk read
          [instance-8] as a class-RTTI pointer, got 16, and dereferenced 0x60 —
          SIGSEGV, on four tests, on i386 alone.
          bug-a-i386-segfaults-on-an-interface-as-cast-temporary }
        if Is64Bit386(tk) or (tk = tyRecord) then
        begin
          { Full 8-byte load -> edx:eax (edx = high dword). }
          if Syms[si].Kind = skGlobal then
          begin
            EmitMovGlobAcc($A1, Syms[si].Offset);              { mov eax, [slot] }
            EmitB($8B); EmitB($15); EmitGlobRef(Syms[si].Offset + 4); { mov edx, [slot+4] }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);      { mov eax, [ebp+off] (addr) }
            EmitAsm386([
              'mov edx, [eax+4]',
              'mov eax, [eax]'
            ]);
          end
          else
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);      { mov eax, [ebp+off] }
            EmitB($8B); EmitFrameDisp386($95, Syms[si].Offset + 4);  { mov edx, [ebp+off+4] }
          end;
          Exit;
        end;
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        if Syms[si].Kind = skGlobal then
        begin
          if sz = 1 then
          begin
            if sgn then
              begin EmitB($0F); EmitB($BE); EmitB($05); EmitGlobRef(Syms[si].Offset); end
            else
              begin EmitB($0F); EmitB($B6); EmitB($05); EmitGlobRef(Syms[si].Offset); end;
          end
          else if sz = 2 then
          begin
            if sgn then
              begin EmitB($0F); EmitB($BF); EmitB($05); EmitGlobRef(Syms[si].Offset); end
            else
              begin EmitB($0F); EmitB($B7); EmitB($05); EmitGlobRef(Syms[si].Offset); end;
          end
          else
            begin EmitMovGlobAcc($A1, Syms[si].Offset); end;
        end
        else
        begin
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);  { mov eax, [ebp+off] }
            if sz = 1 then
            begin
              if sgn then
                begin EmitB($0F); EmitB($BE); EmitB($00); end
              else
                begin EmitB($0F); EmitB($B6); EmitB($00); end;
            end
            else if sz = 2 then
            begin
              if sgn then
                begin EmitB($0F); EmitB($BF); EmitB($00); end
              else
                begin EmitB($0F); EmitB($B7); EmitB($00); end;
            end
            else
              begin EmitB($8B); EmitB($00); end;
          end
          else
          begin
            if sz = 1 then
            begin
              if sgn then
                begin EmitB($0F); EmitB($BE); EmitFrameDisp386($85, Syms[si].Offset); end
              else
                begin EmitB($0F); EmitB($B6); EmitFrameDisp386($85, Syms[si].Offset); end;
            end
            else if sz = 2 then
            begin
              if sgn then
                begin EmitB($0F); EmitB($BF); EmitFrameDisp386($85, Syms[si].Offset); end
              else
                begin EmitB($0F); EmitB($B7); EmitFrameDisp386($85, Syms[si].Offset); end;
            end
            else
              begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end;  { mov eax, [ebp+off] }
          end;
        end;
      end;

    IR_STORE_SYM:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Whole DYNAMIC-array assignment (`b := a`). This arm did not exist:
            the store aliased the handle with NO retain, so both names owned one
            reference. While nothing released a dyn array at scope exit that was
            a silent leak; once the epilogue releases, it is a DOUBLE FREE — on
            i386 a double decrement of a freed refcount word, which happens not
            to re-free and so corrupts quietly (aarch64, the same bug, SIGSEGVs
            and is how this was found).
            bug-a-i386-and-aarch64-dynamic-array-assignment-has-no-store-arm

            Mirrors arm32's arm, which mirrors x86-64: retain the new handle,
            publish it, release the old one through PXXDynArrayRelease with the
            symbol's layout descriptor, so a managed-element array releases its
            elements too.

            MUST stay ahead of the tyAnsiString arm below: for an
            `array of string` the symbol's TypeKind IS tyAnsiString (it names
            the ELEMENT), so that arm would otherwise claim the array. }
          IREmitNode386(IRB[node]);                     { eax = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            destined for this owner; retaining again would leak one reference.
            Intrinsic results (IRA < 0) keep the conservative retain. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
          begin
            EmitAsm386('push eax');  { arg0 }
            procIdx := FindProc('PXXDynArrayIncRef');
            if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
            EmitCallProc(procIdx);
            EmitAsm386('pop eax');  { restore + unwind }
          end;
          EmitAsm386('push eax');  { keep new }
          { edx = the slot's own ADDRESS (global / frame local / by-ref param). }
          if Syms[si].Kind = skGlobal then
            begin EmitB($BA); EmitGlobRef(Syms[si].Offset); end       { mov edx, slot addr }
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin EmitB($8B); EmitFrameDisp386($95, Syms[si].Offset); end { mov edx,[ebp+off] = &caller_slot }
          else
            begin EmitB($8D); EmitFrameDisp386($95, Syms[si].Offset); end; { lea edx,[ebp+off] }
          EmitAsm386([
            'mov eax, [edx]',                  { mov eax, [edx] = old handle }
            'mov ecx, [esp]',                  { mov ecx, [esp] = new }
            'mov [edx], ecx',                  { publish new }
            'push eax'                         { push arg0 = old }
          ]);
          EmitPushDataAddr(GetOrAllocSymRTTI(si)); { push arg1 = desc }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          EmitCallProc(procIdx);                        { release(old, desc) — nil-safe }
          EmitB($81); EmitB($C4); EmitI32(8);           { add esp, 8 }
          EmitAsm386('pop eax');  { pop eax = new (stmt value) }
          Exit;
        end;
        if Syms[si].TypeKind = tyAnsiString then
        begin
          { Managed-string assignment to a variable: build the new handle, then
            publish into the slot (release old). }
          valNode := IRB[node];
          { `s := s + x`: append into s's own block. PXXStrAppendStr/Char do the
            whole slot update, so none of the retain/release paths below run.
            tyString is recognised too but stays on the concat path here — its
            unpacking has no runtime wrapper yet, and claiming it without one
            would be the silent-wrong-value half of this fix. }
          if IRIsSelfStrAppend(si, valNode) and
             ((IntToTypeKind(IRTk[IRB[valNode]]) = tyAnsiString) or
              (IntToTypeKind(IRTk[IRB[valNode]]) = tyChar)) then
          begin
            EmitAnsiStrAppendToSym386(si, IRB[valNode]);
            Exit;
          end;
          if (IRKind[valNode] = IR_CALL) and (IRA[valNode] = -Ord(tkArgStr)) then
          begin
            argNode := IRB[valNode];
            IREmitNode386(IRA[argNode]);                { eax = argv index }
            EmitArgvToAnsiString386;                    { eax = new handle }
          end
          else if IRKind[valNode] = IR_CONST_STR then
          begin
            if not EmitStaticLitHandle386(valNode) then
            begin
              sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
              j := InternStr(sVal);
              EmitB($68); EmitI32(Strs[j].Len);           { push len }
              EmitPushDataAddr(Strs[j].Offset + 8); { push src }
              procIdx := FindProc('PXXStrFromLit');
              if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            end;
          end
          else if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            IREmitNode386(valNode);                     { eax = char code }
            EmitAsm386([
              'push eax',                        { char code }
              'push 1',                          { len }
              'lea eax, [esp+4]',                { ptr to char code }
              'push eax'                         { src }
            ]);
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            EmitAsm386('pop ecx');  { restore stack }
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) then
          begin
            IREmitNode386(valNode);                     { eax = inline string buffer address }
            EmitAsm386('push eax');
            EmitLoadStrLen386(1, 0, IRStrTkOf(valNode));   { ecx = len }
            EmitLeaStrData386(0, IRStrTkOf(valNode));      { eax = chars }
            EmitAsm386([
              'push ecx',                        { len }
              'push eax'                         { src }
            ]);
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            EmitAsm386('pop ecx');
          end
          else
          begin
            IREmitNode386(valNode);                     { eax = source handle }
            if not IRNodeOwnsManagedStr(valNode) then
            begin
              EmitAsm386('push eax');  { arg0 }
              procIdx := FindProc('PXXStrIncRef');
              if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
              EmitCallProc(procIdx);
              EmitAsm386('pop eax');
            end;
          end;

          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitAsm386('push eax');  { new handle }
            EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset);    { mov ecx, [ebp+off] (caller slot addr) }
            EmitAsm386([
              'mov eax, [ecx]',                  { old }
              'push eax',                        { old }
              'mov eax, [esp+4]',                { new }
              'mov [ecx], eax',
              'pop eax',                         { old }
              'push eax'                         { arg0 = old }
            ]);
            procIdx := FindProc('PXXStrDecRef');
            if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(4);                   { add esp, 4 }
            EmitAsm386('pop eax');  { new handle, discard }
          end
          else
          begin
            EmitAsm386('push eax');  { push new handle }
            { eax = old handle from slot }
            if Syms[si].Kind = skGlobal then
              begin EmitMovGlobAcc($A1, Syms[si].Offset); end   { mov eax, [slot] }
            else
              begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end; { mov eax, [ebp+off] }
            EmitAsm386('push eax');  { arg0 = old }
            procIdx := FindProc('PXXStrDecRef');
            if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(4);           { add esp, 4 }
            EmitAsm386('pop eax');  { new handle }
            if Syms[si].Kind = skGlobal then
              begin EmitMovGlobAcc($A3, Syms[si].Offset); end   { mov [slot], eax }
            else
              begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end; { mov [ebp+off], eax }
          end;
          Exit;
        end;
        if TypeIsFrozenString(Syms[si].TypeKind) and not Syms[si].IsArray then
        begin
          { Frozen inline-string assignment (s := <string>): copy [len:8][chars]
            from the source into s's buffer. Without this the scalar store below
            dropped the source ADDRESS into s's slot, clobbering [len]. }
          valNode := IRB[node];
          IREmitNode386(valNode);                     { eax = source string addr (or char ordinal) }
          EmitAsm386('push eax');  { push source/char }
          if Syms[si].Kind = skGlobal then
            begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end          { mov eax, globaddr }
          else if Syms[si].Kind = skParam then
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end  { mov eax, [ebp+off] (forwarded ptr) }
          else
            begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end; { lea eax, [ebp+off] }
          EmitAsm386([
            'mov edi, eax',                    { dst }
            'pop esi'                          { src/char }
          ]);
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { esi = char ordinal -> [len=1][char], at the DESTINATION's width }
            EmitStoreStrLenImm386(1, 7, Syms[si].TypeKind);
            EmitAsm386('mov eax, esi');
            EmitStoreCharAtStrData386(0, 7, Syms[si].TypeKind);
            Exit;
          end;
          if IntToTypeKind(IRTk[valNode]) = tyAnsiString then
          begin
            { Managed source -> frozen sym (s := managedStr): esi = handle
              (char pointer), 32-bit length at [esi-8]; nil handle -> empty. }
            EmitAsm386('test esi, esi');
            EmitB($74); pNil386 := CodeLen; EmitB(0); { jz empty }
            { The SOURCE here is the managed header and stays 8 -- [esi-8] is
              an AnsiString's own length word, not a frozen prefix. Only the
              frozen DESTINATION follows its kind. }
            EmitAsm386('mov ecx, [esi-8]');  { len }
            EmitClampEcxToStrCap386(SymStrCap[si]);   { truncate to string[N] capacity }
            EmitStoreStrLen386(1, 7, Syms[si].TypeKind);
            EmitLeaStrData386(7, Syms[si].TypeKind);
            EmitB($F3); EmitB($A4);                   { rep movsb (esi already at chars) }
            EmitB($EB); pDone386 := CodeLen; EmitB(0); { jmp done }
            PatchRel8(pNil386);  { empty: }
            EmitStoreStrLenImm386(0, 7, Syms[si].TypeKind);
            PatchRel8(pDone386); { done: }
            Exit;
          end;
          { FROZEN -> FROZEN, and the two sides can have DIFFERENT prefix widths,
            so this is a conversion and not a copy. The source width must come
            from IRFrozenKindOfAddr and NOT from IRTk[valNode], which the IR tags
            tyString generically for every frozen string. }
          srcFrozenTk386 := IRFrozenKindOfAddr(valNode);
          EmitLoadStrLen386(1, 6, srcFrozenTk386);    { ecx = source length }
          EmitClampEcxToStrCap386(SymStrCap[si]);     { truncate to string[N] capacity }
          EmitStoreStrLen386(1, 7, Syms[si].TypeKind);
          EmitLeaStrData386(6, srcFrozenTk386);       { src chars }
          EmitLeaStrData386(7, Syms[si].TypeKind);    { dst chars }
          EmitB($F3); EmitB($A4);                     { rep movsb }
          Exit;
        end;
        if Syms[IRA[node]].IsArray and (Syms[IRA[node]].ArrLen = -1) then
        begin
          { Whole dynamic-array handle assignment (`b := a`, `b := Copy(...)`).
            i386 dyn arrays are not refcounted here (no x86-64-style scope-exit
            retain/release), so a plain 4-byte handle store is correct: move the
            new data pointer into the slot. }
          si := IRA[node];
          IREmitNode386(IRB[node]);                              { eax = handle }
          if Syms[si].Kind = skGlobal then
            begin EmitMovGlobAcc($A3, Syms[si].Offset); end  { mov [slot], eax }
          else
            begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end; { mov [ebp+off], eax }
          Exit;
        end;
        IREmit386CheckScalarSym(IRA[node], 'store');
        si := IRA[node];
        tk := Syms[si].TypeKind;
        if TypeIsFloat(tk) then
        begin
          IREmitNode386(IRB[node]);
          if not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
            EmitIntToXmm386(0, IntToTypeKind(IRTk[IRB[node]]));   { int -> xmm0 (64-bit/unsigned aware) }
          if tk = tyExtended then
          begin
            { C long double: xmm0 -> st(0) -> fstp tbyte into the 12-byte slot. }
            EmitXmm0ToSt0_386;
            if Syms[si].Kind = skGlobal then
              begin EmitB($DB); EmitB($3D); EmitGlobRef(Syms[si].Offset); end  { fstp tbyte [abs] }
            else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);             { mov eax, [ebp+off] }
              EmitB($DB); EmitB($38);                                       { fstp tbyte [eax] }
            end
            else
              begin EmitB($DB); EmitFrameDisp386($BD, Syms[si].Offset); end; { fstp tbyte [ebp+off] }
            Exit;
          end;
          if tk = tySingle then
            begin EmitB($F2); EmitB($0F); EmitB($5A); EmitB($C0); end;   { cvtsd2ss xmm0, xmm0 }
          if Syms[si].Kind = skGlobal then
          begin
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($11); EmitB($05); EmitGlobRef(Syms[si].Offset); end  { movss [abs],xmm0 }
            else
              begin EmitB($F2); EmitB($0F); EmitB($11); EmitB($05); EmitGlobRef(Syms[si].Offset); end; { movsd [abs],xmm0 }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);            { mov eax, [ebp+off] }
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($11); EmitB($00); end  { movss [eax],xmm0 }
            else
              begin EmitB($F2); EmitB($0F); EmitB($11); EmitB($00); end; { movsd [eax],xmm0 }
          end
          else
          begin
            if tk = tySingle then
              begin EmitB($F3); EmitB($0F); EmitB($11); EmitFrameDisp386($85, Syms[si].Offset); end  { movss [ebp+off],xmm0 }
            else
              begin EmitB($F2); EmitB($0F); EmitB($11); EmitFrameDisp386($85, Syms[si].Offset); end; { movsd [ebp+off],xmm0 }
          end;
          Exit;
        end;
        { A record LARGER than a pair is held in its slot (the load arm hands
          out the slot's ADDRESS), so a store of an aggregate-returning call
          into one copies the bytes the callee filled. The IR does this for the
          temp that holds a call's result while an open-array argument is
          copied back (`y := F(v)` with `var a: array of T`): the store wrote
          the destination's address as one word, the load then handed out the
          slot, and `y` got that pointer's bytes -- F(v).n read 0. A move: the
          call's own destination is not finalized twice, and the copy into the
          real variable that follows retains.
          bug-a-wasm32-drops-a-body-that-passes-a-static-array-to-a-function-returning-a-record }
        if (tk = tyRecord) and (not Syms[si].IsArray) and (IRB[node] >= 0) then
          if RecSize(SymTR[si].RecId) > 8 then
            if (IRKind[IRB[node]] = IR_CALL) and (IRA[IRB[node]] >= 0) and (IRA[IRB[node]] < ProcCount) then
              if ABIRetViaHiddenDestProc(IRA[IRB[node]]) then
              begin
                IREmitNode386(IRB[node]);                        { eax = the filled destination }
                EmitB($89); EmitB($C6);                          { mov esi, eax }
                if Syms[si].Kind = skGlobal then
                  begin EmitB($BF); EmitGlobRef(Syms[si].Offset); end           { mov edi, slot }
                else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
                  begin EmitB($8B); EmitFrameDisp386($BD, Syms[si].Offset); end { mov edi, [ebp+off] }
                else
                  begin EmitB($8D); EmitFrameDisp386($BD, Syms[si].Offset); end; { lea edi, [ebp+off] }
                EmitB($B9); EmitI32(RecSize(SymTR[si].RecId));  { mov ecx, size }
                EmitB($F3); EmitB($A4);                          { rep movsb }
                Exit;
              end;
        if Is64Bit386(tk) then
        begin
          EmitNode64_386(IRB[node]);                  { value -> edx:eax }
          if Syms[si].Kind = skGlobal then
          begin
            EmitMovGlobAcc($A3, Syms[si].Offset);                  { mov [slot], eax }
            EmitB($89); EmitB($15); EmitGlobRef(Syms[si].Offset + 4);  { mov [slot+4], edx }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset);          { mov ecx, [ebp+off] (addr) }
            EmitAsm386([
              'mov [ecx], eax',
              'mov [ecx+4], edx'
            ]);
          end
          else
          begin
            EmitB($89); EmitFrameDisp386($85, Syms[si].Offset);          { mov [ebp+off], eax }
            EmitB($89); EmitFrameDisp386($95, Syms[si].Offset + 4);      { mov [ebp+off+4], edx }
          end;
          Exit;
        end;
        { `x op= k` as a STATEMENT on a 4-byte local or value parameter
          (or `p += k` on a pointer one):
          `op dword [ebp+off], imm` (4 bytes, 7 for an imm32), where the load,
          the op and the store were 9 or more. + - & | ^ only, whose low 32
          bits do not depend on the width the binop was computed in; not an
          overflow-checked one (IRIVal 1). The value is not left in eax, which
          nothing reads: the statement's value is unused. }
        if (node = I386StmtNode) and (Syms[si].Kind <> skGlobal) and
           (not ((Syms[si].Kind = skParam) and Syms[si].IsRef)) and
           (not Syms[si].IsArray) and (TypeIsMachineInt(tk) or (tk = tyPointer)) and (TypeSlotSize(tk) = 4) and
           (not ABIParamSlotHoldsValueAddr(si)) and
           (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and (IRIVal[IRB[node]] <> 1) then
        begin
          valNode := IRB[node];
          op := IRC[valNode];
          j := -1;
          if op = Ord(tkPlus) then j := 0
          else if op = Ord(tkOr) then j := 1
          else if op = Ord(tkAnd) then j := 4
          else if op = Ord(tkMinus) then j := 5
          else if op = Ord(tkXor) then j := 6;
          left := IRA[valNode];
          right := IRB[valNode];
          { a pointer: `p++`, `p -= 2`; the binop's constant is already
            scaled, as its own `add eax, imm` would add it }
          if (tk = tyPointer) and (j <> 0) and (j <> 5) then j := -1;
          if (j >= 0) and (left >= 0) and (right >= 0) then
            if (IRKind[left] = IR_LOAD_SYM) and (IRA[left] = si) and
               (IRKind[right] = IR_CONST_INT) and
               (not TypeIsFloat(IntToTypeKind(IRTk[right]))) and
               (not TypeIsFloat(IntToTypeKind(IRTk[valNode]))) and
               (TypeIsMachineInt(IntToTypeKind(IRTk[left])) or
                ((tk = tyPointer) and (IntToTypeKind(IRTk[left]) = tyPointer))) and
               (TypeSlotSize(IntToTypeKind(IRTk[left])) = 4) then
            begin
              imm386 := IRIVal[right] and $FFFFFFFF;
              if imm386 > $7FFFFFFF then imm386 := imm386 - $100000000;
              if (imm386 >= -128) and (imm386 <= 127) then
              begin
                EmitB($83); EmitFrameDisp386($85 or (j shl 3), Syms[si].Offset);
                EmitB(Byte(imm386 and $FF));
              end
              else
              begin
                EmitB($81); EmitFrameDisp386($85 or (j shl 3), Syms[si].Offset);
                EmitI32(Integer(imm386));
              end;
              Exit;
            end;
        end;
        { a store to an integer of at most 4 bytes keeps only eax }
        I386Low32Demand := TypeIsMachineInt(tk) and (not Syms[si].IsArray) and
                           (TypeSlotSize(tk) <= 4);
        IREmitNode386(IRB[node]);
        { C double->int: a float RHS (in xmm0) stored into an integer slot must
          truncate (cvttsd2si), not reinterpret whatever is in eax. Mirrors the
          x86-64 IR_STORE_SYM fix; C-mode only. }
        if CProgramMode and TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
          begin EmitB($F2); EmitB($0F); EmitB($2C); EmitB($C0); end;   { cvttsd2si eax, xmm0 }
        { {$Q+}: a Q-tagged binop feeding a NARROWER slot wraps at this store —
          Pascal Q+ arithmetic is widened to Int64 by the frontend, so the
          value here is the edx:eax pair and the destination (4/2/1 bytes)
          truncates it. Re-extend the destination width and trap when it
          differs from the full pair (mirrors EmitOvfCheckNarrowX64, ILP32
          leg; bug-qplus-narrow-32bit-backends). A 32-bit-typed checked binop
          (no widening) is exact in eax; only sub-32 destinations need the
          low-width re-check then. }
        if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
           (IRIVal[IRB[node]] = 1) and TypeIsOrdinal(tk) and
           (not Syms[si].IsArray) and (TypeSlotSize(tk) < 8) and
           (Is64Bit386(IntToTypeKind(IRTk[IRB[node]])) or (TypeSlotSize(tk) < 4)) then
        begin
          if TypeSigned(tk) then
          begin
            case TypeSlotSize(tk) of
              1: begin EmitB($0F); EmitB($BE); EmitB($C8); end;  { movsx ecx, al }
              2: begin EmitB($0F); EmitB($BF); EmitB($C8); end  { movsx ecx, ax }
            else begin EmitB($89); EmitB($C1); end;             { mov ecx, eax }
            end;
            EmitAsm386('xor ecx, eax');  { lo diff }
            if Is64Bit386(IntToTypeKind(IRTk[IRB[node]])) then
            begin
              EmitAsm386([
                'mov ebx, eax',
                'sar ebx, 31',                     { expected hi }
                'xor ebx, edx',                    { hi diff }
                'or ecx, ebx'
              ]);
            end;
          end
          else
          begin
            case TypeSlotSize(tk) of
              1: begin EmitB($0F); EmitB($B6); EmitB($C8); end;  { movzx ecx, al }
              2: begin EmitB($0F); EmitB($B7); EmitB($C8); end  { movzx ecx, ax }
            else begin EmitB($89); EmitB($C1); end;             { mov ecx, eax }
            end;
            EmitAsm386('xor ecx, eax');  { lo diff }
            if Is64Bit386(IntToTypeKind(IRTk[IRB[node]])) then
              begin EmitB($09); EmitB($D1); end;                { or ecx, edx (hi must be 0) }
          end;
          EmitAsm386('test ecx, ecx');
          EmitOvfCheckNarrow386Trap;                            { jz skip / trap }
        end;
        sz := TypeSlotSize(tk);
        if Syms[si].Kind = skGlobal then
        begin
          if sz = 1 then
            begin EmitMovGlobAcc($A2, Syms[si].Offset); end
          else if sz = 2 then
            begin EmitMovGlobAx16(Syms[si].Offset); end
          else
            begin EmitMovGlobAcc($A3, Syms[si].Offset); end;
        end
        else
        begin
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitAsm386('push eax');
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);  { mov eax, [ebp+off] }
            EmitAsm386('pop ecx');
            if sz = 1 then
              begin EmitB($88); EmitB($08); end
            else if sz = 2 then
              begin EmitB($66); EmitB($89); EmitB($08); end
            else
              begin EmitB($89); EmitB($08); end;
          end
          else
          begin
            if sz = 1 then
              begin EmitB($88); EmitFrameDisp386($85, Syms[si].Offset); end
            else if sz = 2 then
              begin EmitB($66); EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end
            else
              begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end;
          end;
        end;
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
            symbol's own slot via a plain IR_LEA -- it does NOT bypass IR_LEA,
            despite what this comment used to claim) can publish a new handle
            into it. Previously this always loaded the handle regardless of
            InLValueWrite, so SetLength on the array itself wrote through the
            CURRENT (often nil) handle value instead of the slot, silently
            no-opping (or, one level down inside a nested array, computing a
            bogus small-integer "address" from a nil base plus an index stride
            and crashing on any index > 0) -- bug-nested-dynarray-cross-segfault.
            v1: no copy-on-write in write mode either way (single-owner arrays
            only). }
          if Syms[si].Kind = skGlobal then
          begin
            if InLValueWrite then
              begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end        { mov eax, slot addr }
            else
              begin EmitMovGlobAcc($A1, Syms[si].Offset); end;       { mov eax, [slot] }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            { by-ref (var/out) named-dynarray param: the slot holds &caller_slot;
              load it (needed either way -- SetLength wants to publish through
              it, Length/indexing want to deref it once more). }
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); { mov eax, [ebp+off] = &caller_slot }
            if not InLValueWrite then
              begin EmitB($8B); EmitB($00); end;              { mov eax, [eax] = data ptr }
          end
          else if InLValueWrite then
            begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end  { lea eax, [ebp+off] }
          else
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end; { mov eax, [ebp+off] }
        end
        else if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray then
        begin
          { Scalar managed string: reads need the heap handle; writes need the
            handle slot address so PXXStrUnique can publish a cloned handle.
            A by-ref param always yields the forwarded caller slot address; read
            Length/index paths add the final deref. }
          if Syms[si].Kind = skGlobal then
          begin
            if InLValueWrite then
              begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end        { mov eax, slot addr }
            else
              begin EmitMovGlobAcc($A1, Syms[si].Offset); end;       { mov eax, [slot] }
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end  { caller slot addr }
          else if InLValueWrite then
            begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end  { lea eax, [ebp+off] }
          else
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end; { mov eax, [ebp+off] }
        end
        else if Syms[si].Kind = skGlobal then
        begin
          EmitB($B8); EmitGlobRef(Syms[si].Offset);          { mov eax, abs32 }
        end
        else if ABIParamSlotHoldsValueAddr(si) then
        begin
          { By-ref, open-array, fixed-string, or Variant param: the slot holds a
            pointer the caller passed (the array data / buffer / forwarded slot),
            so load the pointer itself, not the slot address. Mirrors x86-64. }
          EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);  { mov eax, [ebp+off] }
        end
        else
        begin
          EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset);  { lea eax, [ebp+off] }
        end;
      end;

    IR_SLOTADDR:
      begin
        si := IRA[node];
        if Syms[si].Kind = skGlobal then
        begin
          EmitB($B8); EmitGlobRef(Syms[si].Offset);          { mov eax, abs32 }
        end
        else
        begin
          EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset);  { lea eax, [ebp+off] }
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
          string wants its SLOT address, so force lvalue-write mode like the
          x86-64 branch does. }
        tk := IntToTypeKind(IRTk[node]);
        if tk = tyAnsiString then
        begin
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode386(IRA[node]);    { eax = slot address }
          InLValueWrite := savedLValueWrite;
          EmitAsm386('push eax');  { push slot addr }
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(4);   { add esp, 4 }
        end
        else if tk = tyChar then
        begin
          IREmitNode386(IRA[node]);    { eax = target address }
          EmitB($50);
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(4);
        end
        else if TypeIsOrdinal(tk) then
        begin
          IREmitNode386(IRA[node]);    { eax = target address }
          EmitAsm386([
            'push eax',                        { push dst }
            'mov eax, %', TypeSlotSize(tk),    { mov eax, size }
            'push eax'                         { push sz }
          ]);
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(8);
        end
        else
          Error('target i386: read/readln target type not supported');
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          slot-address node, IRB = new length. Address-based, so a record/var-
          param field needs no symbol reconstruction. Same push order as the
          symbol path above. }
        IREmitNode386(IRA[node]);      { eax = slot address }
        EmitAsm386('push eax');  { push slot addr }
        IREmitNode386(IRB[node]);      { eax = new length }
        EmitAsm386('push eax');  { push n }
        procIdx := FindProc('PXXStrSetLen');
        if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
        EmitCallProc(procIdx);
        EmitB($81); EmitB($C4); EmitI32(8); { add esp, 8 }
      end;

    IR_SETLEN_DYN:
      begin
        { Nested / record-or-class-field SetLength via the portable
          PXXDynSetLen(slotAddr, n, desc) helper. IRA = slot-address node,
          IRB = new length; descriptor allocated from the node metadata. }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := True;
        IREmitNode386(IRA[node]);              { eax = slot addr }
        InLValueWrite := savedLValueWrite;
        EmitAsm386('push eax');  { push slot addr }
        IREmitNode386(IRB[node]);              { eax = new length }
        EmitAsm386('push eax');  { push n }
        EmitPushDataAddr(GetOrAllocNodeDynDesc(node)); { push desc }
        procIdx := FindProc('PXXDynSetLen');
        if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
        EmitCallProc(procIdx);
        EmitB($81); EmitB($C4); EmitI32(12);   { add esp, 12 }
      end;

    IR_DYNUNIQUE:
      begin
        { Load this level's data pointer. IRA = slot-address node, so one deref,
          in read AND write mode alike — the nested copy-on-write is gone because
          a dynamic array is an FPC reference type at every depth. Full note in
          ir_codegen.inc's IR_DYNUNIQUE
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).

          i386 was missed on the first pass because this file is named
          ir_codegen386.inc, not ir_codegen_i386.inc, so it did not match the
          grep that found the other backends — and the differential job hid it:
          x86-64 and i386 both COW'd, so `i386 output == x64 output` PASSED while
          both were wrong. Track T caught it the moment x86-64 became right. }
        IREmitNode386(IRA[node]);              { eax = slot addr }
        EmitAsm386('mov eax, [eax]');  { mov eax, [eax] = data pointer }
      end;

    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IRC[node];
        tk := IntToTypeKind(IRTk[node]);

        { a signed char/short promotion: movsx, where the and/xor/sub
          triple was 17 bytes (with its 64-bit zero high word) }
        if I386SignExtIdiom(node, j, wid) then
        begin
          cgf386 := CodeLen;
          IREmitNode386(j);                               { eax's low byte/word = x }
          { x's own last instruction a zero-extending load into eax
            (movzx eax, byte/word [m]), and no branch in x's code: it becomes
            the sign-extending one }
          cgv386 := cgf386; cgk386 := -1;
          while cgv386 < CodeLen do
          begin
            rw386 := 0;
            if not I386SbInsn(cgv386, CodeLen, cgf386, rw386, pd386int, pd386sz) then begin cgk386 := -1; Break; end;
            if pd386int >= 0 then begin cgk386 := -1; Break; end;   { a branch: another way to the end }
            cgk386 := cgv386;
            cgv386 := cgv386 + cgf386;
          end;
          if (cgk386 >= 0) and (cgv386 = CodeLen) and (cgk386 + 2 < CodeLen) and
             (Code[cgk386] = $0F) and (((Code[cgk386 + 2] shr 3) and 7) = 0) and
             (((wid = $80) and (Code[cgk386 + 1] = $B6)) or ((wid = $8000) and (Code[cgk386 + 1] = $B7))) and
             ((Code[cgk386 + 2] shr 6) <> 3) and (not Is64Bit386(tk)) and (OptLevel >= 1) then
          begin
            Code[cgk386 + 1] := Code[cgk386 + 1] + 8;     { B6 -> BE, B7 -> BF }
            Exit;
          end;
          if wid = $80 then
            begin EmitB($0F); EmitB($BE); EmitB($C0); end { movsx eax, al }
          else
            begin EmitB($0F); EmitB($BF); EmitB($C0); end;{ movsx eax, ax }
          if Is64Bit386(tk) then EmitB($99);              { cdq }
          Exit;
        end;

        if (tk = tyAnsiString) and (op = Ord(tkPlus)) then
        begin
          { Managed-string concat: a + b -> PXXStrConcat(lenA, srcA, srcB, lenB).
            Each operand may be a managed handle, an inline tyString, or a char.
            Stack after both pushes: [esp]=rhs value, [esp+4]=lhs value. }
          IREmitNode386(left);  EmitB($50);            { push lhs value }
          IREmitNode386(right); EmitB($50);            { push rhs value }
          { ---- srcB / lenB from rhs at [esp] -> esi/edi ---- }
          EmitAsm386('mov edx, [esp]');  { rhs }
          if IntToTypeKind(IRTk[right]) = tyAnsiString then
          begin
            EmitAsm386([
              'xor ecx, ecx',
              'test edx, edx',
              'jz short .nil',
              'mov ecx, [edx-8]',                { length }
              '.nil:'
            ]);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[right])) then
          begin
            EmitLoadStrLen386(1, 2, IRStrTkOf(right));    { ecx = len }
            EmitLeaStrData386(2, IRStrTkOf(right));       { edx = chars }
          end
          else
          begin
            EmitAsm386([
              'lea edx, [esp]',                  { char byte }
              'mov ecx, 1'
            ]);
          end;
          EmitAsm386([
            'mov esi, edx',                    { srcB }
            'mov edi, ecx'                     { lenB }
          ]);
          { ---- srcA / lenA from lhs at [esp+4] -> edx/ecx ---- }
          EmitAsm386('mov edx, [esp+4]');  { lhs }
          if IntToTypeKind(IRTk[left]) = tyAnsiString then
          begin
            EmitAsm386([
              'xor ecx, ecx',
              'test edx, edx',
              'jz short .nil',
              'mov ecx, [edx-8]',                { length }
              '.nil:'
            ]);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[left])) then
          begin
            EmitLoadStrLen386(1, 2, IRStrTkOf(left));    { ecx = len }
            EmitLeaStrData386(2, IRStrTkOf(left));       { edx = chars }
          end
          else
          begin
            EmitAsm386([
              'lea edx, [esp+4]',
              'mov ecx, 1'
            ]);
          end;
          { push PXXStrConcat(lenA=ecx, srcA=edx, srcB=esi, lenB=edi) }
          EmitAsm386([
            'push ecx',                        { lenA }
            'push edx',                        { srcA }
            'push esi',                        { srcB }
            'push edi'                         { lenB }
          ]);
          procIdx := FindProc('PXXStrConcat');
          if procIdx < 0 then Error('compiler error: PXXStrConcat not found');
          EmitCallProc(procIdx);                            { eax = result }
          EmitB($81); EmitB($C4); EmitI32(16);         { add esp, 16 }
          { release fresh BINOP operand temporaries; [esp]=rhs, [esp+4]=lhs }
          EmitAsm386('push eax');  { save result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitAsm386('mov eax, [esp+8]');  { lhs }
            EmitStrDecRef386;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitAsm386('mov eax, [esp+4]');  { rhs }
            EmitStrDecRef386;
          end;
          EmitAsm386('pop eax');  { result }
          EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 (drop lhs,rhs) }
          Exit;
        end;

        if (tk = tyString) and (op = Ord(tkPlus)) then
        begin
          { IRStrTkOf, not IntToTypeKind: the IR tags every frozen string
            tyString generically, so the node cannot say how wide its prefix is.
            THE TESTS BELOW HAD TO WIDEN TO TypeIsFrozenString AT THE SAME TIME
            -- IRStrTkOf resolves a `string[8]` to tyFixedString even with no
            flag in play, so `lhsTk = tyString` would go FALSE on the DEFAULT
            path and drop a frozen operand into the single-character arm. That
            is a default-path break, not a shortstring one. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);

          IREmitNode386(left);  EmitB($50);            { push lhs value }
          IREmitNode386(right); EmitB($50);            { push rhs value }

          EmitAsm386([
            'sub esp, 272',
            'mov ebx, esp'
          ]);

          if TypeIsFrozenString(lhsTk) then
          begin
            { mov eax, [ebx+276] (lhs) }
            EmitB($8B); EmitB($83); EmitI32(276);
            EmitLoadStrLen386(2, 0, lhsTk);            { edx = lhs length }
            EmitLeaStrDataTo386(6, 0, lhsTk);          { esi = lhs chars }
            { lea edi, [ebx+8] }
            EmitB($8D); EmitB($7B); EmitB($08);
            { mov ecx, edx (len) }
            EmitB($89); EmitB($D1);
            { test ecx, ecx }
            EmitB($85); EmitB($C9);
            { jz done_left }
            EmitB($74); pNilLhs := CodeLen; EmitB(0);
            { loop: }
            pLoopLhs := CodeLen;
            EmitAsm386([
              'mov al, [esi]',
              'mov [edi], al',
              'inc esi',
              'inc edi',
              'dec ecx'
            ]);
            EmitB($75); EmitRel8(pLoopLhs);
            PatchRel8(pNilLhs);
          end
          else
          begin
            { mov edx, 1 (len) }
            EmitB($BA); EmitI32(1);
            { mov al, [ebx+276] (char) }
            EmitB($8A); EmitB($83); EmitI32(276);
            { mov [ebx+8], al }
            EmitB($88); EmitB($43); EmitB($08);
          end;

          if TypeIsFrozenString(rhsTk) then
          begin
            { mov eax, [ebx+272] (rhs) }
            EmitB($8B); EmitB($83); EmitI32(272);
            EmitLoadStrLen386(1, 0, rhsTk);            { ecx = rhs length }
            EmitAsm386('push ecx');
            EmitLeaStrDataTo386(6, 0, rhsTk);          { esi = rhs chars }
            { lea edi, [ebx+8] }
            EmitB($8D); EmitB($7B); EmitB($08);
            { add edi, edx }
            EmitB($01); EmitB($D7);
            { test ecx, ecx }
            EmitB($85); EmitB($C9);
            { jz done_rhs }
            EmitB($74); pNilRhs := CodeLen; EmitB(0);
            { loop: }
            pLoopRhs := CodeLen;
            EmitAsm386([
              'mov al, [esi]',
              'mov [edi], al',
              'inc esi',
              'inc edi',
              'dec ecx'
            ]);
            EmitB($75); EmitRel8(pLoopRhs);
            PatchRel8(pNilRhs);
            EmitAsm386('pop ecx');
          end
          else
          begin
            { mov ecx, 1 (len) }
            EmitB($B9); EmitI32(1);
            { lea edi, [ebx+8] }
            EmitB($8D); EmitB($7B); EmitB($08);
            { add edi, edx }
            EmitB($01); EmitB($D7);
            { mov al, [ebx+272] (char) }
            EmitB($8A); EmitB($83); EmitI32(272);
            { mov [edi], al }
            EmitB($88); EmitB($07);
          end;

          { add edx, ecx (total_len) }
          EmitB($01); EmitB($CA);
          { mov eax, edx }
          EmitB($89); EmitB($D0);
          { cmp eax, 256 }
          EmitB($3D); EmitI32(256);
          { jle .cap }
          EmitB($7E); pCap := CodeLen; EmitB(0);
          { mov eax, 256 }
          EmitB($B8); EmitI32(256);
          { .cap: }
          PatchRel8(pCap);
          { mov [ebx], eax }
          EmitB($89); EmitB($03);
          { mov dword [ebx+4], 0 }
          EmitB($C7); EmitB($43); EmitB($04); EmitI32(0);
          { mov eax, ebx (result address) }
          EmitB($89); EmitB($D8);
          Exit;
        end;

        if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and
           (TypeIsAnyString(IntToTypeKind(IRTk[left])) or
            TypeIsAnyString(IntToTypeKind(IRTk[right]))) then
        begin
          { Resolved kinds, so the two one-character arms below read the length
            and the character at the operand's own prefix width. THE GUARD ABOVE
            ASKS TypeIsAnyString AND USED TO ENUMERATE [tyAnsiString, tyString]
            -- the comment here said that was correct because "the IR's generic
            tyString tag answers that", and it stopped being true the day an
            array element started carrying the kind the ARRAY records. Then
            `arr[0] = arr[1]` fell past this guard into the scalar path and
            compared two ADDRESSES: FALSE for equal strings, while `arr[0] = a`
            against a plain variable stayed correct because the variable's LEA
            is still tagged generically and the OR fired on that side. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNode386(left);  EmitB($50);            { push lhs value }
          IREmitNode386(right); EmitB($50);            { push rhs value }

          if (lhsTk = tyAnsiString) and (rhsTk = tyChar) then
          begin
            { mov ecx, [esp] }
            EmitB($8B); EmitB($0C); EmitB($24);
            { mov eax, [esp+4] }
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04);
            { test eax, eax }
            EmitB($85); EmitB($C0);
            { jz .not_equal }
            EmitB($0F); EmitB($84); nextJmp := CodeLen; EmitI32(0);
            { cmp dword [eax-8], 1 }
            EmitB($83); EmitB($78); EmitB($F8); EmitB($01);
            { jne .not_equal }
            EmitB($0F); EmitB($85); nextJmp2 := CodeLen; EmitI32(0);
            { movzx edx, byte [eax] }
            EmitB($0F); EmitB($B6); EmitB($10);
            { cmp edx, ecx }
            EmitB($39); EmitB($CA);
            { sete/setne al }
            if op = Ord(tkEq) then begin EmitB($0F); EmitB($94); EmitB($C0); end
            else begin EmitB($0F); EmitB($95); EmitB($C0); end;
            { movzx eax, al }
            EmitB($0F); EmitB($B6); EmitB($C0);
            { jmp .done }
            EmitB($E9); falseJmp := CodeLen; EmitI32(0);

            Patch32(nextJmp, CodeLen - (nextJmp + 4));
            Patch32(nextJmp2, CodeLen - (nextJmp2 + 4));
            if op = Ord(tkNeq) then begin EmitB($B8); EmitI32(1); end else begin EmitB($B8); EmitI32(0); end;
            Patch32(falseJmp, CodeLen - (falseJmp + 4));
          end
          else if (lhsTk = tyChar) and (rhsTk = tyAnsiString) then
          begin
            { mov ecx, [esp] }
            EmitB($8B); EmitB($0C); EmitB($24);
            { mov eax, [esp+4] }
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04);
            { test ecx, ecx }
            EmitB($85); EmitB($C9);
            { jz .not_equal }
            EmitB($0F); EmitB($84); nextJmp := CodeLen; EmitI32(0);
            { cmp dword [ecx-8], 1 }
            EmitB($83); EmitB($79); EmitB($F8); EmitB($01);
            { jne .not_equal }
            EmitB($0F); EmitB($85); nextJmp2 := CodeLen; EmitI32(0);
            { movzx edx, byte [ecx] }
            EmitB($0F); EmitB($B6); EmitB($11);
            { cmp edx, eax }
            EmitB($39); EmitB($C2);
            { sete/setne al }
            if op = Ord(tkEq) then begin EmitB($0F); EmitB($94); EmitB($C0); end
            else begin EmitB($0F); EmitB($95); EmitB($C0); end;
            { movzx eax, al }
            EmitB($0F); EmitB($B6); EmitB($C0);
            { jmp .done }
            EmitB($E9); falseJmp := CodeLen; EmitI32(0);

            Patch32(nextJmp, CodeLen - (nextJmp + 4));
            Patch32(nextJmp2, CodeLen - (nextJmp2 + 4));
            if op = Ord(tkNeq) then begin EmitB($B8); EmitI32(1); end else begin EmitB($B8); EmitI32(0); end;
            Patch32(falseJmp, CodeLen - (falseJmp + 4));
          end
          else if TypeIsFrozenString(lhsTk) and (rhsTk = tyChar) then
          begin
            { mov ecx, [esp] }
            EmitB($8B); EmitB($0C); EmitB($24);
            { mov eax, [esp+4] }
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04);
            EmitCmpStrLenImm386(0, 1, lhsTk);          { is it one character? }
            { jne .not_equal }
            EmitB($0F); EmitB($85); nextJmp := CodeLen; EmitI32(0);
            EmitLoadCharAtStrData386(2, 0, lhsTk);     { edx = that character }
            { cmp edx, ecx }
            EmitB($39); EmitB($CA);
            { sete/setne al }
            if op = Ord(tkEq) then begin EmitB($0F); EmitB($94); EmitB($C0); end
            else begin EmitB($0F); EmitB($95); EmitB($C0); end;
            { movzx eax, al }
            EmitB($0F); EmitB($B6); EmitB($C0);
            { jmp .done }
            EmitB($E9); falseJmp := CodeLen; EmitI32(0);

            Patch32(nextJmp, CodeLen - (nextJmp + 4));
            if op = Ord(tkNeq) then begin EmitB($B8); EmitI32(1); end else begin EmitB($B8); EmitI32(0); end;
            Patch32(falseJmp, CodeLen - (falseJmp + 4));
          end
          else if (lhsTk = tyChar) and TypeIsFrozenString(rhsTk) then
          begin
            { mov ecx, [esp] }
            EmitB($8B); EmitB($0C); EmitB($24);
            { mov eax, [esp+4] }
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04);
            { Was hand-written as `EmitB($83); EmitB($09)` -- ModRM reg=1 is OR,
              not CMP ($39). It answered False for every `'a' = s` AND set bit 0
              of the length prefix. Fixed in 4c44ebb79; the helper now picks the
              width, so the encoding cannot be spelled by hand here again. }
            EmitCmpStrLenImm386(1, 1, rhsTk);          { is it one character? }
            { jne .not_equal }
            EmitB($0F); EmitB($85); nextJmp := CodeLen; EmitI32(0);
            EmitLoadCharAtStrData386(2, 1, rhsTk);     { edx = that character }
            { cmp edx, eax }
            EmitB($39); EmitB($C2);
            { sete/setne al }
            if op = Ord(tkEq) then begin EmitB($0F); EmitB($94); EmitB($C0); end
            else begin EmitB($0F); EmitB($95); EmitB($C0); end;
            { movzx eax, al }
            EmitB($0F); EmitB($B6); EmitB($C0);
            { jmp .done }
            EmitB($E9); falseJmp := CodeLen; EmitI32(0);

            Patch32(nextJmp, CodeLen - (nextJmp + 4));
            if op = Ord(tkNeq) then begin EmitB($B8); EmitI32(1); end else begin EmitB($B8); EmitI32(0); end;
            Patch32(falseJmp, CodeLen - (falseJmp + 4));
          end
          else
          begin
            { Standard string equality: decompose each operand into (len, src) and call PXXStrEq }
            { rhs at [esp] -> esi=srcB, edi=lenB }
            EmitAsm386('mov edx, [esp]');
            if IntToTypeKind(IRTk[right]) = tyAnsiString then
            begin
              EmitB($31); EmitB($C9); EmitB($85); EmitB($D2);
              EmitB($74); nilLenJz := CodeLen; EmitB(0);   { jz: a nil string keeps len 0 }
              EmitB($8B); EmitB($4A); EmitB($F8); PatchRel8(nilLenJz);   { mov ecx, [edx-8] }
            end
            else
            begin
              { Frozen operand: length then chars at ITS OWN prefix width. This is
                the decompose `s = 'hello'` takes, where a wide literal (it lives
                in Strs[]) can meet a narrow variable in one comparison. }
              EmitLoadStrLen386(1, 2, IRStrTkOf(right));   { ecx = len }
              EmitLeaStrData386(2, IRStrTkOf(right));      { edx = chars }
            end;
            EmitAsm386([
              'mov esi, edx',
              'mov edi, ecx'
            ]);
            { lhs at [esp+4] -> edx=srcA, ecx=lenA }
            EmitB($8B); EmitB($54); EmitB($24); EmitB($04);
            if IntToTypeKind(IRTk[left]) = tyAnsiString then
            begin
              EmitB($31); EmitB($C9); EmitB($85); EmitB($D2);
              EmitB($74); nilLenJz := CodeLen; EmitB(0);   { jz: a nil string keeps len 0 }
              EmitB($8B); EmitB($4A); EmitB($F8); PatchRel8(nilLenJz);   { mov ecx, [edx-8] }
            end
            else
            begin
              { Frozen operand: length then chars at ITS OWN prefix width. This is
                the decompose `s = 'hello'` takes, where a wide literal (it lives
                in Strs[]) can meet a narrow variable in one comparison. }
              EmitLoadStrLen386(1, 2, IRStrTkOf(left));   { ecx = len }
              EmitLeaStrData386(2, IRStrTkOf(left));      { edx = chars }
            end;
            EmitAsm386([
              'push ecx',                        { lenA }
              'push edx',                        { srcA }
              'push edi',                        { lenB }
              'push esi'                         { srcB }
            ]);
            procIdx := FindProc('PXXStrEq');
            if procIdx < 0 then Error('compiler error: PXXStrEq not found');
            EmitCallProc(procIdx);                            { eax = 1/0 }
            EmitB($81); EmitB($C4); EmitI32(16);         { add esp, 16 }
            if op = Ord(tkNeq) then
              begin EmitB($83); EmitB($F0); EmitB($01); end; { xor eax, 1 }
          end;

          EmitAsm386('push eax');  { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitB($8B); EmitB($44); EmitB($24); EmitB($08); EmitStrDecRef386;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04); EmitStrDecRef386;
          end;
          EmitAsm386('pop eax');  { pop result }
          EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
          Exit;
        end;

        if ((op = Ord(tkLt)) or (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) and
           TypeIsAnyString(IntToTypeKind(IRTk[left])) and
           TypeIsAnyString(IntToTypeKind(IRTk[right])) then
        begin
          { ORDERED string compare -> PXXStrCmp3 -> -1/0/1. This arm did not
            exist on ANY cross backend: only =/<> were special-cased, so `a < b`
            fell through to the integer compare below and compared the two heap
            HANDLES. `'zzz' < 'aaa'` then answered by allocation order — silent,
            wrong, and identically wrong on all four targets.
            bug-a-ordered-string-comparison-of-a-parameter-compares-handles-on-every-cross-target
            Gated exactly as x86-64 gates EmitAnsiStrCmp3Reg (both operands a
            managed or frozen string); a Char operand is wrapped into a string by
            the AN_BINOP lowering before it reaches any backend. The operand
            decomposition below is the equality arm's PXXStrEq branch verbatim. }
          { Resolved, so the decompose arms below read each operand at its own
            prefix width -- see the concat arm for why the tests that consume
            these had to widen to TypeIsFrozenString at the same time. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNode386(left);  EmitB($50);            { push lhs value }
          IREmitNode386(right); EmitB($50);            { push rhs value }
          { rhs at [esp] -> esi=srcB, edi=lenB }
          EmitAsm386('mov edx, [esp]');
          if rhsTk = tyAnsiString then
          begin
            EmitB($31); EmitB($C9); EmitB($85); EmitB($D2);
            EmitB($74); nilLenJz := CodeLen; EmitB(0);   { jz: a nil string keeps len 0 }
              EmitB($8B); EmitB($4A); EmitB($F8); PatchRel8(nilLenJz);   { mov ecx, [edx-8] }
          end
          else
          begin
            { Frozen operand: length then chars at ITS OWN prefix width. This is
              the decompose `s = 'hello'` takes, where a wide literal (it lives
              in Strs[]) can meet a narrow variable in one comparison. }
            EmitLoadStrLen386(1, 2, rhsTk);   { ecx = len }
            EmitLeaStrData386(2, rhsTk);      { edx = chars }
          end;
          EmitAsm386([
            'mov esi, edx',
            'mov edi, ecx'
          ]);
          { lhs at [esp+4] -> edx=srcA, ecx=lenA }
          EmitB($8B); EmitB($54); EmitB($24); EmitB($04);
          if lhsTk = tyAnsiString then
          begin
            EmitB($31); EmitB($C9); EmitB($85); EmitB($D2);
            EmitB($74); nilLenJz := CodeLen; EmitB(0);   { jz: a nil string keeps len 0 }
              EmitB($8B); EmitB($4A); EmitB($F8); PatchRel8(nilLenJz);   { mov ecx, [edx-8] }
          end
          else
          begin
            { Frozen operand: length then chars at ITS OWN prefix width. This is
              the decompose `s = 'hello'` takes, where a wide literal (it lives
              in Strs[]) can meet a narrow variable in one comparison. }
            EmitLoadStrLen386(1, 2, lhsTk);   { ecx = len }
            EmitLeaStrData386(2, lhsTk);      { edx = chars }
          end;
          EmitAsm386([
            'push ecx',                        { lenA }
            'push edx',                        { srcA }
            'push edi',                        { lenB }
            'push esi'                         { srcB }
          ]);
          procIdx := FindProc('PXXStrCmp3');
          if procIdx < 0 then Error('compiler error: PXXStrCmp3 not found');
          EmitCallProc(procIdx);                       { eax = -1/0/1 }
          EmitB($81); EmitB($C4); EmitI32(16);         { add esp, 16 }
          EmitAsm386('cmp eax, 0');
          if op = Ord(tkLt) then begin EmitB($0F); EmitB($9C); EmitB($C0); end       { setl  al }
          else if op = Ord(tkLe) then begin EmitB($0F); EmitB($9E); EmitB($C0); end  { setle al }
          else if op = Ord(tkGt) then begin EmitB($0F); EmitB($9F); EmitB($C0); end  { setg  al }
          else begin EmitB($0F); EmitB($9D); EmitB($C0); end;                        { setge al }
          EmitAsm386('movzx eax, al');

          EmitAsm386('push eax');  { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitB($8B); EmitB($44); EmitB($24); EmitB($08); EmitStrDecRef386;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitB($8B); EmitB($44); EmitB($24); EmitB($04); EmitStrDecRef386;
          end;
          EmitAsm386('pop eax');  { pop result }
          EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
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
          IREmitNode386(left);
          if not TypeIsFloat(lhsTk) then
            EmitIntToXmm386(0, lhsTk);   { int -> xmm0 (64-bit/unsigned aware) }
          EmitFloatSpill386;
          IREmitNode386(right);
          if TypeIsFloat(rhsTk) then
            begin EmitB($F2); EmitB($0F); EmitB($10); EmitB($C8); end    { movsd xmm1, xmm0 }
          else
            EmitIntToXmm386(1, rhsTk);   { int -> xmm1 (64-bit/unsigned aware) }
          EmitFloatUnspill386;                                           { left -> xmm0 }

          if op = Ord(tkPlus) then
            begin EmitB($F2); EmitB($0F); EmitB($58); EmitB($C1); end    { addsd xmm0, xmm1 }
          else if op = Ord(tkMinus) then
            begin EmitB($F2); EmitB($0F); EmitB($5C); EmitB($C1); end    { subsd xmm0, xmm1 }
          else if op = Ord(tkStar) then
            begin EmitB($F2); EmitB($0F); EmitB($59); EmitB($C1); end    { mulsd xmm0, xmm1 }
          else if op = Ord(tkSlash) then
            begin EmitB($F2); EmitB($0F); EmitB($5E); EmitB($C1); end    { divsd xmm0, xmm1 }
          else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                  (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
          begin
            EmitAsm386('ucomisd xmm0, xmm1');
            EmitSetccFloat(op);                                          { NaN-correct (PF) }
          end
          else
            Error('target i386: unsupported float binop');
          Exit;
        end;

        { 64-bit (Int64/UInt64) integer ops use the dedicated edx:eax path.
          A comparison carries a Boolean result tk, so key off the operands. }
        { `in` is NOT 64-bit arithmetic. Its result is Boolean and its right
          operand is a SET ADDRESS, so routing it here on the strength of a
          64-bit LEFT operand reached EmitBinop64_386, which has no tkIn arm and
          raised "64-bit binop operator not yet supported" -- `q in s` with an
          Int64 q failed to COMPILE on all four 32-bit backends. It is handled
          below, where the element is narrowed safely first. }
        narrow32 := I386NarrowBinop(node) and
                    (low32Dem or not Is64Bit386(IntToTypeKind(IRTk[node])));
        if (not narrow32) and (op <> Ord(tkIn)) and
           (Is64Bit386(tk) or Is64Bit386(lhsTk) or Is64Bit386(rhsTk)) then
        begin
          EmitBinop64_386(left, right, op,
            not TypeBinop64Unsigned(op, lhsTk, rhsTk),
            (IRIVal[node] = 1) and ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar))),
            not TypeSigned(IntToTypeKind(IRTk[node])));
          Exit;
        end;

        { tyUnknown: synthesized integer nodes (e.g. the for-loop increment)
          carry tk=0; x86-64 treats them as integers, so do we. }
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
          Error('target i386: non-integer binop not yet supported: ' +
                TypeKindSpelling(tk) + ' (op token ' + AIntToStr(op) + ', operands ' +
                TypeKindSpelling(lhsTk) + ', ' + TypeKindSpelling(rhsTk) + ')' +
                CurProcNoteForError);
        I386Low32Demand := narrow32;
        cmpAt386 := CodeLen;
        IREmitNode386(left);
        { A 64-bit element reaching `in`: the membership test below is 32-bit
          and a set holds only 0..255, so any nonzero high dword -- including
          $FFFFFFFF for a negative value -- puts the element out of range.
          Saturate to 256 so the EXISTING unsigned `cmp eax,255 / ja` decides
          it, rather than adding a second range check that could disagree with
          the first. Must happen HERE, before the push: the high dword lives in
          edx and emitting the right operand clobbers it. }
        if (op = Ord(tkIn)) and Is64Bit386(lhsTk) then
        begin
          EmitAsm386([
            'test edx, edx',
            'jz short .lo',
            'mov eax, 256',
            '.lo:'
          ]);
        end;
        { A 32-bit integer constant on the right goes straight into ecx: the
          general form pushed the left value, loaded the constant into eax,
          moved it to ecx and popped -- four instructions for one. It is the
          commonest right operand there is (`i < n`, `x + 1`, `c == 'a'`).
          Same value: IR_CONST_INT loads the same imm32 into eax. }
        { ...and for the ops with an immediate form, the constant IS the
          operand: `add eax, 1` (3 bytes), not `mov ecx, 1; add eax, ecx` (7).
          Not under {$Q+} (IRIVal[node] = 1), whose check reads the flags of
          the register form the same; a shift count is its low 5 bits, as
          `shl eax, cl` takes it. }
        { A NARROWED binop takes a 64-bit constant too, as its low word: only
          the low word of + - and or xor reaches the result (I386NarrowBinop).
          An identity -- `and -1`, `+ - or xor 0`, the C wrap mask -- emits
          nothing. }
        if (IRKind[right] = IR_CONST_INT) and
           (not TypeIsFloat(IntToTypeKind(IRTk[right]))) and
           ((not Is64Bit386(IntToTypeKind(IRTk[right]))) or
            (narrow32 and ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkAnd)) or
                           (op = Ord(tkOr)) or (op = Ord(tkXor))))) and
           (IRIVal[node] <> 1) and
           ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkAnd)) or
            (op = Ord(tkOr)) or (op = Ord(tkXor)) or (op = Ord(tkShl)) or
            (op = Ord(tkShrLogical)) or (op = Ord(tkShr)) or
            (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
            (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) then
        begin
          imm386 := IRIVal[right];
          if Is64Bit386(IntToTypeKind(IRTk[right])) then imm386 := imm386 and $FFFFFFFF;
          if (imm386 > $7FFFFFFF) and (imm386 <= $FFFFFFFF) then imm386 := imm386 - $100000000;
          if ((op = Ord(tkAnd)) and (imm386 = -1)) or
             (((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkOr)) or
               (op = Ord(tkXor))) and (imm386 = 0)) then
          else if op = Ord(tkPlus) then EmitAsm386(['add eax, %', imm386])
          else if op = Ord(tkMinus) then EmitAsm386(['sub eax, %', imm386])
          else if op = Ord(tkAnd) then EmitAsm386(['and eax, %', imm386])
          else if op = Ord(tkOr) then EmitAsm386(['or eax, %', imm386])
          else if op = Ord(tkXor) then EmitAsm386(['xor eax, %', imm386])
          else if op = Ord(tkShl) then begin EmitB($C1); EmitB($E0); EmitB(Byte(imm386 and 31)); end
          else if op = Ord(tkShrLogical) then begin EmitB($C1); EmitB($E8); EmitB(Byte(imm386 and 31)); end
          else if op = Ord(tkShr) then begin EmitB($C1); EmitB($F8); EmitB(Byte(imm386 and 31)); end
          else
          begin
            if not I386CmpMemImm(cmpAt386, imm386) then
              if not (((op = Ord(tkEq)) or (op = Ord(tkNeq))) and I386CmpByteImm(cmpAt386, imm386)) then
                EmitAsm386(['cmp eax, %', imm386]);
            EmitSetcc(op, not TypeCompareUnsigned(lhsTk, rhsTk));
          end;
          Exit;
        end;
        if (IRKind[right] = IR_CONST_INT) and
           (not TypeIsFloat(IntToTypeKind(IRTk[right]))) and
           (not Is64Bit386(IntToTypeKind(IRTk[right]))) then
          EmitAsm386(['mov ecx, %', IRIVal[right]])
        { a 4-byte local or by-value parameter on the right: loaded straight
          into ecx, `mov ecx, [ebp+off]` (3 bytes), where the general form
          was push eax; mov eax, [ebp+off]; mov ecx, eax; pop eax (7). The
          same load IR_LOAD_SYM makes for such a slot. }
        else if (IRKind[right] = IR_LOAD_SYM) and (IRA[right] >= 0) and
           ((Syms[IRA[right]].Kind = skLocal) or
            ((Syms[IRA[right]].Kind = skParam) and not Syms[IRA[right]].IsRef)) and
           (not Syms[IRA[right]].IsArray) and
           (TypeSlotSize(Syms[IRA[right]].TypeKind) = 4) and
           (not TypeIsFloat(Syms[IRA[right]].TypeKind)) and
           (not Is64Bit386(Syms[IRA[right]].TypeKind)) and
           (Syms[IRA[right]].TypeKind <> tyRecord) and
           (Syms[IRA[right]].TypeKind <> tyVariant) and
           (not TypeIsFloat(IntToTypeKind(IRTk[right]))) and
           (not Is64Bit386(IntToTypeKind(IRTk[right]))) then
        begin
          IREmit386CheckScalarSym(IRA[right], 'load');
          EmitB($8B); EmitFrameDisp386($8D, Syms[IRA[right]].Offset);   { mov ecx, [ebp+off] }
        end
        { ...a 1- or 2-byte one, widened as IR_LOAD_SYM widens it }
        else if I386NarrowFrameLoad(right) then
        begin
          IREmit386CheckScalarSym(IRA[right], 'load');
          EmitB($0F); EmitB(I386WidenOp(Syms[IRA[right]].TypeKind));
          EmitFrameDisp386($8D, Syms[IRA[right]].Offset);                { movzx/movsx ecx, [ebp+off] }
        end
        { ...and a field or constant element through a pointer local:
          `mov ecx, [ebp+p]; mov ecx, [ecx+d]` }
        else if I386PtrDispLoad(right, si, pd386) then
        begin
          IREmit386CheckScalarSym(si, 'load');
          EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset);            { mov ecx, [ebp+p] }
          rw386 := TypeSlotSize(IntToTypeKind(IRTk[right]));
          if rw386 = 4 then EmitB($8B)
          else begin EmitB($0F); EmitB(I386WidenOp(IntToTypeKind(IRTk[right]))); end;
          I386EmitRegDisp(1, 1, pd386);                                  { ecx = [ecx+d] }
        end
        else
        begin
          cgv386 := CodeLen;
          EmitAsm386('push eax');
          I386Low32Demand := narrow32;
          IREmitNode386(right);
          if not I386AbsLoadToEcx(cgv386) then
          EmitAsm386([
            'mov ecx, eax',
            'pop eax'
          ]);
        end;
        if op = Ord(tkPlus) then
        begin
          EmitAsm386('add eax, ecx');
          { {$Q+}: on ILP32 the 32-bit op IS the full width, so its flags carry
            the exact verdict (OF signed / CF unsigned) — the x86-64 backend
            checks at the narrowing store instead, but here the wrap already
            happened in the register (bug-qplus-narrow-32bit-backends).
            Sub-32-bit destinations are exact at 32 bits and range-checked at
            the store below. }
          if IRIVal[node] = 1 then
            EmitOvfCheckX64(not TypeSigned(IntToTypeKind(IRTk[node])));
        end
        else if op = Ord(tkMinus) then
        begin
          EmitAsm386('sub eax, ecx');
          if IRIVal[node] = 1 then
            EmitOvfCheckX64(not TypeSigned(IntToTypeKind(IRTk[node])));
        end
        else if op = Ord(tkStar) then
        begin
          EmitAsm386('imul eax, ecx');
          { imul's OF is the SIGNED 32-bit verdict; unsigned checked mul stays
            deferred here, like the 64-bit pair path records. }
          if (IRIVal[node] = 1) and TypeSigned(IntToTypeKind(IRTk[node])) then
            EmitOvfCheckX64(False);
        end
        else if op = Ord(tkDiv) then
        begin
          EmitDivZeroCheck386(True);
          { unsigned dividend (Cardinal/LongWord, C unsigned int): zero edx + div }
          if TypeDivideUnsigned(lhsTk, rhsTk) then
            begin EmitB($31); EmitB($D2); EmitB($F7); EmitB($F1); end { xor edx,edx; div ecx }
          else
            begin EmitB($99); EmitB($F7); EmitB($F9); end;            { cdq; idiv ecx }
        end
        else if op = Ord(tkMod) then
        begin
          EmitDivZeroCheck386(True);
          if TypeDivideUnsigned(lhsTk, rhsTk) then
            begin EmitB($31); EmitB($D2); EmitB($F7); EmitB($F1); end { xor edx,edx; div ecx }
          else
            begin EmitB($99); EmitB($F7); EmitB($F9); end;            { cdq; idiv ecx }
          EmitAsm386('mov eax, edx');
        end
        else if op = Ord(tkAnd) then begin EmitB($21); EmitB($C8); end   { and eax, ecx }
        else if op = Ord(tkOr) then begin EmitB($09); EmitB($C8); end    { or eax, ecx }
        else if op = Ord(tkXor) then begin EmitB($31); EmitB($C8); end   { xor eax, ecx }
        else if op = Ord(tkShl) then begin EmitB($D3); EmitB($E0); end   { shl eax, cl }
        else if op = Ord(tkShrLogical) then begin EmitB($D3); EmitB($E8); end { logical shr; shr eax, cl }
        else if op = Ord(tkShr) then begin EmitB($D3); EmitB($F8); end   { C signed >> (bug-c-signed-arith-shift-right); sar eax, cl (ModRM /7) }
        else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
        begin
          EmitAsm386('cmp eax, ecx');
          { Unsigned operands (Cardinal/LongWord, C unsigned int) need unsigned
            setcc — mirrors the x86-64 cmpUnsigned path. Was hardcoded signed, so
            an inline `LongWord > 0` / C `(a-10u) > 0` compared signed. }
          EmitSetcc(op, not TypeCompareUnsigned(lhsTk, rhsTk));
        end
        else if op = Ord(tkIn) then
        begin
          { Set membership: eax = element, ecx = set address. Byte = element>>3,
            bit = element and 7. Result (0/1) -> eax. }
          EmitB($3D); EmitI32(255);                  { cmp eax, 255 }
          EmitB($0F); EmitB($87); nextJmp := CodeLen; EmitI32(0); { ja out-of-range }
          EmitAsm386([
            'mov edx, eax',
            'shr edx, 3',                      { byte index }
            'movzx edx, byte [ecx+edx]',
            'and eax, 7',                      { bit index }
            'mov ecx, eax',
            'mov eax, 1',
            'shl eax, cl',
            'test eax, edx',
            'setne al',                        { setnz al }
            'movzx eax, al'
          ]);
          EmitB($E9); falseJmp := CodeLen; EmitI32(0); { jmp done }
          Patch32(nextJmp, CodeLen - (nextJmp + 4));
          EmitAsm386('mov eax, 0');
          Patch32(falseJmp, CodeLen - (falseJmp + 4));
        end
        else
          Error('target i386: binop operator not yet supported');
      end;

    IR_CALL:
      begin
        procIdx := IRA[node];
        if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem / New / class instantiation. Evaluate size -> eax, Alloc.
            For a class: set the VMT pointer at offset 0, then run the ctor and
            return Self in eax (mirrors the x86-64 path; i386 is all-stack cdecl,
            so args are pushed leftmost-deepest and the caller cleans up). }
          classIdx := IRC[node];
          EmitAcquireHeapLock386;
          argNode := IRB[node];          { size arg }
          IREmitNode386(IRA[argNode]);   { size -> eax }
          EmitHeapAllocLocked386;        { eax = payload pointer }
          EmitReleaseHeapLock386;
          if classIdx < REC_UCLASS_BASE then
            Exit;                        { plain GetMem: pointer already in eax }
          { VMT pointer at offset 0 (4 bytes; the 8-byte reserved slot's high
            dword stays zero, matching the data-blob layout). }
          EmitStoreDataAddrToPtr($00, UClsVMTOffset[classIdx - REC_UCLASS_BASE]); { mov dword [eax], VMT_addr }
          p1 := IRResolveCtorProc(node, classIdx);   { overload-resolved ctor }
          if p1 < 0 then
            Exit;                        { no ctor: instance pointer in eax }
          EmitAsm386('push eax');  { Self = param 0, deepest }
          argBytes := 4;
          nArgs := 1;                    { parameter index; Self is 0 }
          argNode := IRB[node];          { size arg }
          argNode := IRB[argNode];       { first explicit ctor arg }
          while argNode <> -1 do
          begin
            { FOUR BYTES PER ARGUMENT was what this loop assumed, and the class
              of the argument decides the width. The direct, virtual and
              indirect ladders in this file all ask Arg32Class; the constructor
              is the copy that never did, so an Int64, a Double or a 5..8 byte
              record constructor parameter was pushed as one dword and every
              parameter after it shifted -- and on i386 that did not merely
              answer wrong, it SEGFAULTED all three times, because the reload of
              Self at [esp+argBytes-4] then read an argument instead of the
              instance and the caller went on to use it as one.
              bug-a-the-constructor-argument-ladder-is-the-copy-that-never-learned-argument-classes }
            argCls := Arg32Class(p1, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
            IREmitNode386(IRA[argNode]); { arg -> eax (edx:eax for a pair) }
            if argCls = A32_SET then
            begin
              { The set's value is its address: push all eight dwords, high
                first, so byte 0 lands at the callee's lowest arg address. }
              for i := 7 downto 0 do
              begin
                EmitB($8B); EmitB($50); EmitB(i * 4);   { mov edx, [eax+i*4] }
                EmitAsm386('push edx');
              end;
            end
            else if argCls = A32_DOUBLE then
            begin
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
              EmitAsm386([
                'sub esp, 8',
                'movsd [esp], xmm0'
              ]);
            end
            else if argCls = A32_SINGLE then
            begin
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
              EmitAsm386([
                'cvtsd2ss xmm0, xmm0',
                'sub esp, 4',
                'movss [esp], xmm0'
              ]);
            end
            else if (argCls = A32_PAIR64) or (argCls = A32_RECORD) then
            begin
              { edx:eax holds the pair. A 32-bit source widened into a 64-bit
                parameter still has to be extended -- the direct ladder does the
                same, and without it the high dword is whatever edx held. }
              if (argCls = A32_PAIR64) and
                 (not Is64Bit386(IntToTypeKind(IRTk[IRA[argNode]]))) then
              begin
                if TypeSigned(IntToTypeKind(IRTk[IRA[argNode]])) then EmitB($99)  { cdq }
                else begin EmitB($31); EmitB($D2); end;                           { xor edx, edx }
              end;
              EmitAsm386([
                'push edx',                        { hi }
                'push eax'                         { lo }
              ]);
            end
            else
              EmitAsm386('push eax');
            Inc(argBytes, Arg32Words(argCls, p1, nArgs) * 4);
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          EmitCallProc(p1);
          { Reload Self (deepest pushed slot) as the constructor result. }
          EmitB($8B); EmitFrameDisp386($84, argBytes - 4); { mov eax, [esp+disp] }
          EmitB($81); EmitB($C4); EmitI32(argBytes);                 { add esp, argBytes }
          Exit;
        end;
        if procIdx = -Ord(tkFreeMem) then
        begin
          EmitAcquireHeapLock386;
          argNode := IRB[node];          { pointer arg }
          IREmitNode386(IRA[argNode]);   { p -> eax }
          EmitHeapFreeLocked386;
          EmitReleaseHeapLock386;
          Exit;
        end;
        if procIdx = -102 then
        begin
          { SetLength(arr, n) for a depth-1 dynamic array via the portable
            PXXDynSetLen(slotAddr, n, desc) helper. SetLength on a managed
            AnsiString routes through PXXStrSetLen(slotAddr, n). }
          argNode := IRB[node];          { arg1 = array/string lvalue }
          valNode := IRB[argNode];       { arg2 = new length }
          left := IRA[argNode];          { IR_LEA or IR_LOAD_SYM node }
          if (IRKind[left] = IR_LOAD_SYM) and
             (Syms[IRA[left]].TypeKind = tyAnsiString) then
          begin
            si := IRA[left];
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); { caller slot addr }
            end
            else if Syms[si].Kind = skGlobal then
              begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end
            else
              begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end;
            EmitAsm386('push eax');  { push slot addr }
            IREmitNode386(IRA[valNode]);   { eax = new length }
            EmitAsm386('push eax');  { push n }
            procIdx := FindProc('PXXStrSetLen');
            if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8); { add esp, 8 }
            Exit;
          end;
          if IRKind[left] <> IR_LEA then
            Error('target i386: SetLength expects an array variable');
          si := IRA[left];
          if not (Syms[si].IsArray and (Syms[si].ArrLen = -1)) then
            Error('target i386: SetLength only supports dynamic arrays yet');
          { arg0 = slot address. For a by-ref (var/out) param the slot holds
            &caller_slot, so load it; PXXDynSetLen resizes and publishes the new
            handle back into the caller's slot. }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end  { mov eax, [ebp+off] = &caller_slot }
          else if Syms[si].Kind = skGlobal then
            begin EmitB($B8); EmitGlobRef(Syms[si].Offset); end          { mov eax, slot addr }
          else
            begin EmitB($8D); EmitFrameDisp386($85, Syms[si].Offset); end; { lea eax, [ebp+off] }
          EmitAsm386('push eax');  { push slot addr }
          IREmitNode386(IRA[valNode]);   { eax = new length }
          EmitAsm386('push eax');  { push n }
          EmitPushDataAddr(GetOrAllocSymRTTI(si)); { push desc }
          procIdx := FindProc('PXXDynSetLen');
          if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(12); { add esp, 12 }
          Exit;
        end;
        if procIdx = -101 then
        begin
          { SetLength(s, n) on a frozen inline string: store n into the 8-byte
            length prefix at [buffer+0] (hi dword = 0, length < 4GB). The buffer
            is the symbol slot itself for a local/global; for a string param the
            slot holds a pointer P to the buffer. Mirrors x86-64 EmitStoreStrLen. }
          argNode := IRB[node];
          valNode := IRB[argNode];
          left := IRA[argNode];
          if not IRLeaOfFrozenVar(left) then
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
            if not IRNodeIsFrozenStrAddr(left) then
              Error('target i386: SetLength expects a string variable');
            IREmitNode386(left);           { eax = buffer address }
            EmitAsm386('push eax');
            IREmitNode386(IRA[valNode]);   { eax = new length }
            EmitAsm386('pop ecx');  { pop ecx = buffer address }
            EmitStoreStrLen386(0, 1, IRFrozenKindOfAddr(left));
            Exit;
          end;
          si := IRA[left];
          IREmitNode386(IRA[valNode]);   { eax = new length }
          { ecx = buffer base address }
          if (Syms[si].Kind = skParam) and TypeIsFrozenString(Syms[si].TypeKind) then
            begin EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset); end  { mov ecx, [ebp+off] = P }
          else if Syms[si].Kind = skGlobal then
            begin EmitB($B9); EmitGlobRef(Syms[si].Offset); end          { mov ecx, buffer addr }
          else
            begin EmitB($8D); EmitFrameDisp386($8D, Syms[si].Offset); end; { lea ecx, [ebp+off] }
          EmitStoreStrLen386(0, 1, Syms[si].TypeKind);     { [ecx] := eax at the string's width }
          Exit;
        end;
        if procIdx = -Ord(tkLength) then
        begin
          { Length(arr): IR_LEA auto-loaded the data pointer (handle); the
            element count lives at [handle-8] (0 when nil). }
          argNode := IRB[node];
          valNode := IRA[argNode];
          if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) or
             ((IRKind[valNode] = IR_LEA) and
              TypeIsFrozenString(Syms[IRA[valNode]].TypeKind) and
              not Syms[IRA[valNode]].IsArray) or
             (((IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LOAD_MEM)) and
              (IntToTypeKind(IRTk[valNode]) = tyPointer)) then
          begin
            { Frozen inline string: length is the 8-byte prefix at [buffer+0]. A
              frozen string reached through a pointer deref (`ps^`, `rec.pf^`)
              lowers to a bare pointer load whose value IS the buffer address;
              read the prefix there, mirroring x86-64's else catch-all. }
            IREmitNode386(valNode);      { eax = frozen buffer addr }
            { IRFrozenKindOfAddr and NOT IRStrTkOf: this arm deliberately accepts
              a POINTER-typed node (the `ps^` / `rec.pf^` deref shape in the
              guard above), and IRStrTkOf answers about the node's own kind
              first -- for a tyPointer LEA it returns tyPointer, never consults
              the symbol, and the width comes back 8. The address walker reads
              the SYMBOL, which is the only thing that knows the width. }
            EmitLoadStrLen386(0, 0, IRFrozenKindOfAddr(valNode));
            Exit;
          end;
          IREmitNode386(valNode);        { eax = handle (data ptr) or 0 }
          if (IRKind[valNode] = IR_INDEX) or (IRKind[valNode] = IR_FIELD) or
             ((IRKind[valNode] = IR_LEA) and (Syms[IRA[valNode]].Kind = skParam) and
              Syms[IRA[valNode]].IsRef and (Syms[IRA[valNode]].TypeKind = tyAnsiString) and
              not Syms[IRA[valNode]].IsArray) then
            EmitAsm386('mov eax, [eax]');  { deref slot/&handle to handle }
          EmitAsm386([
            'test eax, eax',
            'jz short .nil',
            'mov eax, [eax-8]',            { length }
            '.nil:'
          ]);
          Exit;
        end;
        if procIdx = -100 then
        begin
          { LoadFile(path, dst): path is a managed-string C string; dst is a
            managed AnsiString variable. }
          argNode := IRB[node];
          left := IRA[argNode];          { path node }
          valNode := IRB[argNode];       { arg2 }
          right := IRA[valNode];         { dst node }
          if not ((IRKind[right] = IR_LOAD_SYM) and
                  (Syms[IRA[right]].TypeKind = tyAnsiString)) then
            Error('target i386: LoadFile expects a managed-string destination');
          si := IRA[right];
          IREmitNode386(left);           { eax = path handle }
          EmitAsm386('push eax');  { push path }
          procIdx := FindProc('PXXStrLoadFile');
          if procIdx < 0 then Error('compiler error: PXXStrLoadFile not found');
          EmitCallProc(procIdx);              { eax = new handle }
          EmitB($81); EmitB($C4); EmitI32(4);
          EmitAsm386('push eax');  { push new }
          if Syms[si].Kind = skGlobal then
            begin EmitMovGlobAcc($A1, Syms[si].Offset); end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset); { caller slot }
            EmitB($8B); EmitB($01);                           { old }
          end
          else
            begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end;
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitAsm386('push eax');  { push old }
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(4);
          EmitAsm386('pop eax');  { pop new }
          if Syms[si].Kind = skGlobal then
            begin EmitMovGlobAcc($A3, Syms[si].Offset); end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset); { caller slot }
            EmitB($89); EmitB($01);                           { store new }
          end
          else
            begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end;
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
            IREmitNode386(IRA[argNode]);
            Exit;
          end;
          if j = Ord(tkArgCount) then
          begin
            EmitMovGlobAcc($A1, BSS_INITIAL_RSP); { mov eax, [initial_sp] }
            EmitAsm386([
              'mov eax, [eax]',                  { mov eax, [eax] argc }
              'sub eax, 1'
            ]);
            Exit;
          end
          else if j = Ord(tkArgStr) then
          begin
            argNode := IRB[node];
            if argNode = -1 then
              Error('target i386: ArgStr expects an index');
            IREmitNode386(IRA[argNode]);      { eax = argv index }
            argNode := IRB[argNode];
            if argNode = -1 then
              Error('target i386: ParamStr expression must be assigned directly');
            valNode := IRA[argNode];
            { Managed-string dest (scalar `string` is tyAnsiString by default):
              build a heap AnsiString from argv[index] and publish it (release
              dst's old handle), mirroring LoadFile. The fixed-buffer emitter
              below is for a frozen string dest only. }
            if (IRKind[valNode] = IR_LOAD_SYM) and
               (Syms[IRA[valNode]].TypeKind = tyAnsiString) then
            begin
              si := IRA[valNode];
              EmitArgvToAnsiString386;         { eax (index) -> eax = new handle }
              EmitAsm386('push eax');  { push new }
              if Syms[si].Kind = skGlobal then
                begin EmitMovGlobAcc($A1, Syms[si].Offset); end
              else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              begin
                EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset); { caller slot }
                EmitB($8B); EmitB($01);                           { old }
              end
              else
                begin EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset); end;
              procIdx := FindProc('PXXStrDecRef');
              if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
              EmitAsm386('push eax');  { push old }
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(4);
              EmitAsm386('pop eax');  { pop new }
              if Syms[si].Kind = skGlobal then
                begin EmitMovGlobAcc($A3, Syms[si].Offset); end
              else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              begin
                EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset); { caller slot }
                EmitB($89); EmitB($01);                           { store new }
              end
              else
                begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end;
              Exit;
            end;
            if IRKind[valNode] <> IR_LEA then
              Error('target i386: ArgStr expects a string variable');
            EmitArgvToFixedString386(IRA[valNode]);
            Exit;
          end;
          if j = 200 then
          begin
            { int(x): float/Variant -> integer }
            argNode := IRB[node];
            valNode := IRA[argNode];
            if IntToTypeKind(IRTk[valNode]) = tyVariant then
            begin
              EmitLoadVariantAddr386(valNode);            { eax = slot addr }
              EmitAsm386('mov ecx, [eax]');  { tag low }
              EmitB($83); EmitB($F9); EmitB(VT_DOUBLE);   { cmp ecx, VT_DOUBLE }
              EmitB($75); nextJmp := CodeLen; EmitB(0);   { jne .not_double }
              EmitAsm386([
                'movsd xmm0, [eax+8]',
                'cvttsd2si eax, xmm0'
              ]);
              EmitB($EB); nextJmp2 := CodeLen; EmitB(0);  { jmp .done }
              PatchRel8(nextJmp);
              EmitAsm386('mov eax, [eax+8]');  { payload low }
              PatchRel8(nextJmp2);
              Exit;
            end;
            IREmitNode386(valNode);
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
              begin EmitB($F2); EmitB($0F); EmitB($2C); EmitB($C0); end;  { cvttsd2si eax, xmm0 }
            Exit;
          end
          else if (j = 203) or (j = 204) or (j = 205) or (j = 206) then
          begin
            { Float intrinsics: 203 Trunc, 204 Round, 205 Frac, 206 Int }
            argNode := IRB[node];
            valNode := IRA[argNode];
            IREmitNode386(valNode);
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
            begin
              if j = 203 then
              begin
                { Trunc -> Int64. cvttsd2si only yields a 32-bit result on i386
                  (no 64-bit GPR); cdq-extending it overflows any |x|>=2^31 to the
                  0x80000000 sentinel (breaks e.g. sqlite's double->u64 in %f
                  formatting). Do a true 64-bit truncating convert via x87 fisttp. }
                EmitAsm386([
                  'sub esp, 8',
                  'movsd [esp], xmm0',
                  'fld qword [esp]',
                  'fisttp qword [esp]',              { truncate }
                  'mov eax, [esp]',
                  'mov edx, [esp+4]',
                  'add esp, 8'
                ]);
                EmitF2ISaturate386;
              end
              else if j = 204 then
              begin
                { Round -> Int64 via x87 fistp (uses the default round-to-nearest
                  control word), full 64-bit result in edx:eax. }
                EmitAsm386([
                  'sub esp, 8',
                  'movsd [esp], xmm0',
                  'fld qword [esp]',
                  'fistp qword [esp]',               { round }
                  'mov eax, [esp]',
                  'mov edx, [esp+4]',
                  'add esp, 8'
                ]);
                EmitF2ISaturate386;
              end
              else if j = 205 then
              begin
                { Frac = x - Int(x), both in the float domain (see
                  EmitTruncToIntegral386 — the old 32-bit round trip made Frac
                  wrong for every |x| >= 2^31 too). }
                EmitAsm386([
                  'sub esp, 8',
                  'movsd [esp], xmm0'                { keep x }
                ]);
                EmitTruncToIntegral386;                                    { xmm0 = Int(x) }
                EmitAsm386([
                  'movsd xmm1, [esp]',               { x }
                  'subsd xmm1, xmm0',
                  'movsd xmm0, xmm1',
                  'add esp, 8'
                ]);
              end
              else
              begin
                { Int = the integral part, as a float }
                EmitTruncToIntegral386;
              end;
            end
            else
            begin
              { integer argument }
              if j = 205 then
                begin EmitB($66); EmitB($0F); EmitB($EF); EmitB($C0); end  { pxor xmm0, xmm0 = 0.0 }
              else if j = 206 then
                { Int(integer) -> double. MUST go through the typed helper: a
                  bare cvtsi2sd converts eax only, SIGNED, so a 64-bit source
                  lost edx and a Cardinal >= 2^31 came out negative. This is the
                  path a C `(double)` cast takes, so `(double)9007199254740991ULL`
                  was -1 on i386 (bug-c-int64-to-double-cast-truncates-on-32bit).
                  EmitIntToXmm386 already handled all of this for the assignment
                  path — this site just never called it. }
                EmitIntToXmm386(0, IntToTypeKind(IRTk[valNode]))
              else
                EmitB($99);   { 203/204: eax already holds the value; cdq -> Int64 }
            end;
            Exit;
          end
          else if j = SPECIAL_IN then
          begin
            { x in [items]: items are constant single values or [lo..hi] ranges
              (IR_BLOCK, lo in IRA, hi in IRB). Accumulate membership in edx. }
            argNode := IRB[node];          { arg1 = test value }
            IREmitNode386(IRA[argNode]);   { eax = test value (edx:eax if 64-bit) }
            EmitAsm386('mov ecx, eax');
            { A 64-bit element compared against 32-bit constants. x86-64 gets
              this right for free -- its `cmp rcx, imm32` is REX.W and the
              immediate is sign-extended to 64 bits, so 2^32+1 does not equal 1.
              Here every cmp below is 32 bits wide, so the high dword is simply
              not consulted and `q in [1,2,3]` answered TRUE for q = 2^32+1.

              A value that does not FIT in a signed 32-bit int cannot equal any
              of the Integer constants, so compute that once as a flag and AND
              it into the result. Branch-free on purpose: it needs no patch
              site and so cannot desynchronise the item loop's own jumps.
              bug-a-set-membership-truncates-the-test-value-on-32-bit-backends }
            if Is64Bit386(IntToTypeKind(IRTk[IRA[argNode]])) then
            begin
              EmitAsm386([
                'mov eax, ecx',
                'sar eax, 31',                     { sign-extend lo }
                'cmp eax, edx',
                'sete al',                         { 1 = representable }
                'movzx eax, al',
                'push eax'                         { the fits flag }
              ]);
            end;
            EmitAsm386('xor edx, edx');  { result }
            argNode := IRB[argNode];       { first set item }
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                lo := Integer(IRIVal[IRA[itemNode]]);
                hi := Integer(IRIVal[IRB[itemNode]]);
                EmitB($81); EmitB($F9); EmitI32(lo);       { cmp ecx, lo }
                EmitB($0F); EmitB($8C); p1 := CodeLen; EmitI32(0); { jl skip }
                EmitB($81); EmitB($F9); EmitI32(hi);       { cmp ecx, hi }
                EmitB($0F); EmitB($8F); p2 := CodeLen; EmitI32(0); { jg skip }
                EmitAsm386('mov edx, 1');
                Patch32(p1, CodeLen - (p1 + 4));
                Patch32(p2, CodeLen - (p2 + 4));
              end
              else
              begin
                lo := Integer(IRIVal[itemNode]);
                EmitB($81); EmitB($F9); EmitI32(lo);       { cmp ecx, lo }
                EmitAsm386([
                  'sete al',
                  'movzx eax, al',
                  'or edx, eax'
                ]);
              end;
              argNode := IRB[argNode];
            end;
            EmitAsm386('mov eax, edx');
            if Is64Bit386(IntToTypeKind(IRTk[IRA[IRB[node]]])) then
            begin
              EmitAsm386([
                'pop ecx',                         { the fits flag }
                'and eax, ecx'
              ]);
            end;
            Exit;
          end
          else if j = Ord(tkSysOpen) then
          begin
            argNode := IRB[node];
            valNode := IRA[argNode];
            if SysPathFrozenSym(argNode) >= 0 then
              EmitFrozenSysPath386(SysPathFrozenSym(argNode))   { eax = path }
            else
            begin
              if IntToTypeKind(IRTk[valNode]) <> tyAnsiString then
                Error('target i386: SysOpen expects a string path');
              IREmitNode386(valNode);        { eax = path }
            end;
            EmitAsm386('push eax');  { push path }
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { eax = flags }
            EmitAsm386([
              'mov ecx, eax',
              'pop ebx',                         { pop ebx path }
              'xor edx, edx'                     { xor edx, edx mode }
            ]);
            EmitB($B8); EmitI32(5);          { __NR_open }
            EmitInt80;
            Exit;
          end
          else if j = Ord(tkSysRead) then
          begin
            argNode := IRB[node];
            IREmitNode386(IRA[argNode]);     { fd }
            EmitB($50);
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { buf }
            EmitB($50);
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { count }
            EmitAsm386([
              'mov edx, eax',
              'pop ecx',                         { pop ecx buf }
              'pop ebx'                          { pop ebx fd }
            ]);
            EmitB($B8); EmitI32(3);          { __NR_read }
            EmitInt80;
            Exit;
          end
          else if j = Ord(tkSyswrite) then
          begin
            argNode := IRB[node];
            IREmitNode386(IRA[argNode]);     { fd }
            EmitB($50);
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { buf }
            EmitB($50);
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { count }
            EmitAsm386([
              'mov edx, eax',
              'pop ecx',                         { pop ecx buf }
              'pop ebx'                          { pop ebx fd }
            ]);
            EmitB($B8); EmitI32(4);          { __NR_write }
            EmitInt80;
            Exit;
          end
          else if j = Ord(tkSysClose) then
          begin
            argNode := IRB[node];
            IREmitNode386(IRA[argNode]);     { fd }
            EmitAsm386('mov ebx, eax');
            EmitB($B8); EmitI32(6);          { __NR_close }
            EmitInt80;
            Exit;
          end
          else if j = Ord(tkSysFchmod) then
          begin
            argNode := IRB[node];
            IREmitNode386(IRA[argNode]);     { fd }
            EmitB($50);
            argNode := IRB[argNode];
            IREmitNode386(IRA[argNode]);     { mode }
            EmitAsm386([
              'mov ecx, eax',
              'pop ebx'                          { pop ebx fd }
            ]);
            EmitB($B8); EmitI32(94);         { __NR_fchmod }
            EmitInt80;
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
          begin
            ErrorIdent := 'builtin id ' + MangleSuffix(-procIdx);
            Error('target i386: builtin/special call not yet supported');
          end;
        end;
        { A bodied `cdecl` proc joins this path: it now has a genuine cdecl
          prologue (the ProcCdecl arm of EmitParamSpillsForTarget reads args in
          cdecl order), so its direct call sites must push cdecl order too.
          PASCAL MODE ONLY -- every C function is ProcCdecl and a C-DEFINED one
          is not ProcExternal, and cparser's i386 prologue spill is its own; the
          same omission on aarch64/arm32 broke lua and four conformance shards
          (bug-a-a-c-mode-function-took-the-cdecl-call-path-on-aarch64-and-arm32).
          bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets }
        if ProcExternal[procIdx] or CProcUsesCAbi(procIdx) then
        begin
          { External C call (cdecl): args at [esp+0], [esp+4], ... (arg0 lowest);
            caller cleans the stack. Each arg occupies its natural cdecl width:
            8 bytes for double/extended and Int64/UInt64, 4 bytes for single
            (prototyped C `float`), int, char and pointer. Integer/pointer
            returns come back in eax, Int64/UInt64 in edx:eax (matching the
            internal 64-bit pair model), and float/double returns in st0 — which
            we bridge to xmm0 (the i386 float value model). The call site is
            16-byte aligned per SysV i386: save the caller esp, `and esp,-16`,
            reserve a 16-rounded frame holding the arg block plus the saved-esp
            slot, then restore esp from that slot after the call. The call goes
            through the external's GOT slot via the same FF/14/25 indirect-call
            encoding as x86-64; writeELF32 patches the abs32 operand to the slot
            VA and the dynamic linker fills it. }
          { A struct result goes through a hidden FIRST stack argument (i386
            SysV), not ecx: [esp+0], the arguments after it, and the callee
            pops it with `ret 4`. bug-c-i386-a-struct-result-uses-ecx-where-gcc-m32-passes-a-hidden-stack-pointer }
          sret386 := ABIRetViaHiddenDestProc(procIdx) and not I386RegStructRet(procIdx);   { -freg-struct-return: none }
          argNode := IRB[node];
          nArgs := 0;
          if sret386 then argBytes := 4 else argBytes := 0;
          while argNode <> -1 do
          begin
            if nArgs < Procs[procIdx].ParamCount then
            begin
              tk := Procs[procIdx].Params[nArgs].TypeKind;
              { A by-value RECORD is ceil(RecSize/4) slots of its own bytes, and
                it is tested BEFORE the pointer oracle, which answers True for
                every tyRecord and would count 4. This loop and the store loop
                below must agree exactly -- argBytes is both the frame
                reservation and the saved-esp slot offset. }
              if (tk = tyRecord) and
                 (not Procs[procIdx].Params[nArgs].IsRef) and
                 (not Procs[procIdx].Params[nArgs].IsArray) then
                Inc(argBytes, ((RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + nArgs]) + 3) div 4) * 4)
              else
              begin
                { A by-ref float/64-bit param is a pointer: one 4-byte slot — and
                  so is an OPEN ARRAY, whose TypeKind is its element's. The ABI
                  oracle answers both. }
                if ABIParamSlotIsPointer(Procs[procIdx].Params[nArgs].TypeKind,
                                         Procs[procIdx].Params[nArgs].IsRef,
                                         Procs[procIdx].Params[nArgs].IsArray) then
                  tk := tyPointer;
                if tk = tyExtended then
                  Inc(argBytes, 12)   { C long double: 80 bits in gcc's 12-byte slot }
                else if (tk = tyDouble) or Is64Bit386(tk) then
                  Inc(argBytes, 8)
                else
                  Inc(argBytes, 4);
              end;
            end
            else
            begin
              { VARIADIC TAIL. There is no declared param to ask, so the width
                comes from the ACTUAL argument under C's default argument
                promotions: a float widens to double (8), a 64-bit ordinal is 8,
                everything else is one 4-byte slot. Counting it is not optional
                -- argBytes is both the frame reservation and the saved-esp slot
                offset, so an uncounted tail arg overwrites the saved esp. }
              { ...unless the argument is a STRUCT, which no promotion flattens.
                IRLowerCallArg stamped the record identity on the value node
                because this is the one slot with no callee declaration to
                recover it from; without it the aggregate was counted as the
                4 bytes of the temp's ADDRESS and gcc put its own bytes there.
                Same ceil(RecSize/4) as the fixed-param arm above, and it must
                stay the same in both loops.
                bug-a-c-a-struct-through-the-variadic-tail-is-passed-as-a-pointer }
              if IRArgRecId[IRA[argNode]] > REC_NONE then
                Inc(argBytes, ((RecSize(IRArgRecId[IRA[argNode]]) + 3) div 4) * 4)
              else
              begin
                tk := IntToTypeKind(IRTk[IRA[argNode]]);
                if tk = tyExtended then
                  Inc(argBytes, 12)
                else if TypeIsFloat(tk) or Is64Bit386(tk) then
                  Inc(argBytes, 8)
                else
                  Inc(argBytes, 4);
              end;
            end;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { A VARIADIC callee legitimately receives more arguments than it
            declares. i386 cdecl needs nothing else for it: the block is already
            laid out arg0-lowest and ascending, which is exactly where va_arg
            walks from, and the caller already cleans argBytes. Only the strict
            equality blocked it -- and it blocked crtl's own bodied `printf`,
            which is how a standalone C program on i386 stopped compiling the
            moment CProcUsesCAbi stopped excluding C programs.
            bug-c-a-c-function-s-calling-convention-depends-on-the-target }
          if (nArgs < Procs[procIdx].ParamCount) or
             ((nArgs > Procs[procIdx].ParamCount) and not ProcVariadic[procIdx]) then
            Error('target i386: call to ' + Procs[procIdx].Name + ' passes ' + AIntToStr(nArgs)
                  + ' arguments, but it takes ' + AIntToStr(Procs[procIdx].ParamCount));
          { Under -mpreferred-stack-boundary=2 a call needs no realignment:
            the arg block is reserved with `sub esp, n` and given back with
            `add esp, n`, no saved esp. Not with an alloca in the body (the
            parked esp is a delta from its base). The returns-twice slot
            (IRCallRspSlot) is not needed: the restore is relative, and a
            second return comes back with the esp of the first. }
          flat386 := C386StackBound4 and (X386AllocaBaseOff = 0);
          { REGPARM WITHOUT A BLOCK. When every argument is one plain word and
            all of them go in registers, the block exists only to be popped
            into eax/edx/ecx again: `sub esp, 4; mov eax, 13; mov [esp], eax;
            pop eax` where `mov eax, 13` is the whole job. Each argument but
            the last is pushed as it is evaluated (left to right, as before),
            the last moves to its register, and the pushes are popped. The
            pops are the callee's popBytes, so nothing is given back after. }
          regFast386 := False;
          if flat386 and (not sret386) and (nArgs >= 1) and (nArgs <= 3) and
             (argBytes = 4 * nArgs) then
          begin
            I386ConvOf(procIdx, cvRegs386, cvPop386);
            if (cvRegs386 = nArgs) and (cvPop386 = argBytes) then
            begin
              regFast386 := True;
              for i := 0 to nArgs - 1 do
                if (i >= Procs[procIdx].ParamCount) or
                   TypeIsFloat(Procs[procIdx].Params[i].TypeKind) or
                   Is64Bit386(Procs[procIdx].Params[i].TypeKind) or
                   (Procs[procIdx].Params[i].TypeKind = tyRecord) then
                  regFast386 := False;
            end;
          end;
          { Reserve a 16-rounded frame: arg block + 4-byte saved-esp slot. }
          base := ((argBytes + 4 + 15) div 16) * 16;
          if flat386 then
          begin
            if regFast386 then base := 0 else base := argBytes;
            if (base > 0) and (base < 128) then
            begin
              EmitB($83); EmitB($EC); EmitB(base);       { sub esp, imm8 }
            end
            else if base > 0 then
            begin
              EmitB($81); EmitB($EC); EmitI32(base);     { sub esp, imm32 }
            end;
          end
          else
          begin
          EmitAsm386('mov ecx, esp');
          { Park esp as a DELTA from this body's alloca base, not as an absolute.
            The argument sub-expressions below can contain an alloca, which
            relocates this slot's bytes and leaves an absolute value pointing at
            where the expression stack USED to be. `and esp,-16` is why the
            restore cannot instead be a relative add. Bodies with no alloca emit
            exactly the bytes they did before. }
          if X386AllocaBaseOff <> 0 then
          begin
            EmitB($2B); EmitFrameDisp386($8D, X386AllocaBaseOff);  { sub ecx, [ebp+base] }
          end;
          EmitAsm386('and esp, 0xfffffff0');  { and esp, -16 }
          EmitB($81); EmitB($EC); EmitI32(base);         { sub esp, base }
          EmitB($89); EmitFrameDisp386($8C, argBytes); { mov [esp+argBytes], ecx }
          if IRCallRspSlot[node] >= 0 then
          begin
            EmitB($89); EmitFrameDisp386($8D, Syms[IRCallRspSlot[node]].Offset);  { mov [ebp+slot], ecx }
          end;
          end;
          argNode := IRB[node];
          if regFast386 then
          begin
            { Word i goes to eax, edx, ecx. The words up to the last one that
              is not simple (epDrop386; -1 = all simple) are evaluated left to
              right and pushed, except that last one, which moves to its
              register (stays in eax as word 0, pushed then). A simple word
              (I386ArgSimple: a constant, a frame scalar, a string address)
              is one instruction that writes eax and reads no register, so
              after the last complex word it is written straight to its own
              register (I386RetargetEax) and clobbers nothing. C leaves the
              order of argument evaluation unspecified; the simple ones have
              no side effects to order anyway. }
            epDrop386 := -1;
            epS386 := -1;
            k386 := argNode;
            for i := 0 to nArgs - 1 do
            begin
              if not I386ArgSimple(IRA[k386]) then epDrop386 := i;
              if not (I386ArgSimple(IRA[k386]) or I386ArgSmallConst(IRA[k386])) then epS386 := i;
              k386 := IRB[k386];
            end;
            { a small constant is cheaper pushed (I386ArgSimple), but not when
              counting it simple lets a simple word before it skip its push
              and pop: then it is `mov reg, imm32` too }
            if epS386 < epDrop386 then
            begin
              ok386 := False;
              k386 := argNode;
              for i := 0 to epDrop386 - 1 do
              begin
                if (i > epS386) and I386ArgSimple(IRA[k386]) then ok386 := True;
                k386 := IRB[k386];
              end;
              if ok386 then epDrop386 := epS386;
            end;
            for i := 0 to nArgs - 1 do
            begin
              epQ386 := CodeLen;
              IREmitNode386(IRA[argNode]);               { eax = arg }
              epK386 := I386ArgReg(i);
              if (i < epDrop386) or ((i = 0) and (epDrop386 = 0) and (nArgs > 1)) then
                EmitPushArgEax386(IRA[argNode])
              else if (i = epDrop386) and (i > 0) then
              begin
                if I386RetargetEax(epQ386, epK386) = 0 then
                  begin EmitB($89); EmitB($C0 or epK386); end            { mov reg, eax }
              end
              else if i > 0 then
              begin
                if I386RetargetEax(epQ386, epK386) = 0 then
                begin
                  { nothing emitted: eax already held the value (a store
                    just before it); with a word in eax that is still it }
                  if CodeLen <> epQ386 then
                    ErrorNoPos('internal: i386 regparm: a simple argument emitted a form '
                               + 'that cannot write ' + AIntToStr(epK386));
                  if not ((epDrop386 = 0) or (epDrop386 < 0)) then
                    ErrorNoPos('internal: i386 regparm: eax holds no argument here');
                  EmitB($89); EmitB($C0 or epK386);                     { mov reg, eax }
                end;
              end;
              argNode := IRB[argNode];
            end;
            { the pushed words, last first }
            if (epDrop386 = 0) and (nArgs > 1) then EmitB($58)         { pop eax }
            else
              for i := epDrop386 - 1 downto 0 do EmitB($58 + I386ArgReg(i));
            argNode := -1;
          end;
          i := 0;
          if sret386 then sz := 4 else sz := 0;          { running arg offset (past the hidden pointer) }
          while argNode <> -1 do
          begin
            argIsRec386 := False;
            recDw386 := 0;
            if i < Procs[procIdx].ParamCount then
            begin
              tk := Procs[procIdx].Params[i].TypeKind;
              if (tk = tyRecord) and (not Procs[procIdx].Params[i].IsRef) and
                 (not Procs[procIdx].Params[i].IsArray) then
              begin
                argIsRec386 := True;
                recDw386 := (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) + 3) div 4;
              end
              else
              { `var d: Double` on a cdecl external is a `double*`: the address is
                already in eax and goes in one 4-byte slot, exactly as the
                argBytes accounting above now counts it. Same for an open array,
                which is a handle — one oracle, both questions, both loops. }
              if ABIParamSlotIsPointer(Procs[procIdx].Params[i].TypeKind,
                                       Procs[procIdx].Params[i].IsRef,
                                       Procs[procIdx].Params[i].IsArray) then
                tk := tyPointer;
            end
            else
            begin
              { Variadic tail — the same promotion the counting loop applied, and
                it MUST be the same or the widths disagree and every argument
                after the first float lands at the wrong offset. A struct is the
                exception the counting loop states: it takes the by-value
                aggregate arm below, ceil(RecSize/4) dwords of its own bytes. }
              if IRArgRecId[IRA[argNode]] > REC_NONE then
              begin
                argIsRec386 := True;
                recDw386 := (RecSize(IRArgRecId[IRA[argNode]]) + 3) div 4;
              end
              else
              begin
                tk := IntToTypeKind(IRTk[IRA[argNode]]);
                if tk = tyExtended then
                begin
                  { long double is not promoted: its own 12-byte slot }
                end
                else if TypeIsFloat(tk) then tk := tyDouble
                else if not Is64Bit386(tk) then tk := tyInteger;
              end;
            end;
            if argIsRec386 then
            begin
              { By-value record: eax = its address (IRLowerCallArg already made
                the private temp), copied dword by dword into the argument
                block. Evaluated ONCE for the whole aggregate, which on i386 is
                automatic rather than earned -- there is one arm per ARGUMENT
                here, not one per slot, so the x86-64 split does not arise. }
              IREmitNode386(IRA[argNode]);               { eax = record address }
              for k386 := 0 to recDw386 - 1 do
              begin
                EmitB($8B); EmitB($90); EmitI32(k386 * 4);              { mov edx, [eax+k*4] }
                EmitB($89); EmitFrameDisp386($94, sz + k386 * 4); { mov [esp+off], edx }
              end;
              Inc(sz, recDw386 * 4);
            end
            else if tk = tyExtended then
            begin
              { C long double: xmm0 -> st(0) -> fstp tbyte [esp+off], 12 bytes }
              IREmitNode386(IRA[argNode]);
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
              EmitXmm0ToSt0_386;
              EmitB($DB); EmitFrameDisp386($BC, sz);  { fstp tbyte [esp+off] }
              Inc(sz, 12);
            end
            else if tk = tyDouble then
            begin
              IREmitNode386(IRA[argNode]);               { float -> xmm0 (double) }
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]])); { int -> xmm0 (64-bit/unsigned aware) }
              EmitB($F2); EmitB($0F); EmitB($11); EmitFrameDisp386($84, sz); { movsd [esp+off], xmm0 }
              Inc(sz, 8);
            end
            else if tk = tySingle then
            begin
              IREmitNode386(IRA[argNode]);               { -> xmm0 (double) }
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]])); { int -> xmm0 (64-bit/unsigned aware) }
              EmitAsm386('cvtsd2ss xmm0, xmm0');
              EmitB($F3); EmitB($0F); EmitB($11); EmitFrameDisp386($84, sz); { movss [esp+off], xmm0 }
              Inc(sz, 4);
            end
            else if Is64Bit386(tk) then
            begin
              IREmitNode386(IRA[argNode]);               { -> edx:eax }
              if not Is64Bit386(IntToTypeKind(IRTk[IRA[argNode]])) then
              begin
                if TypeSigned(IntToTypeKind(IRTk[IRA[argNode]])) then EmitB($99) { cdq }
                else begin EmitB($31); EmitB($D2); end;  { xor edx, edx }
              end;
              EmitB($89); EmitFrameDisp386($84, sz);       { mov [esp+off], eax }
              EmitB($89); EmitFrameDisp386($94, sz + 4);   { mov [esp+off+4], edx }
              Inc(sz, 8);
            end
            else
            begin
              IREmitNode386(IRA[argNode]);               { eax = arg }
              EmitB($89); EmitFrameDisp386($84, sz);       { mov [esp+off], eax }
              Inc(sz, 4);
            end;
            Inc(i);
            argNode := IRB[argNode];
          end;
          { AGGREGATE RESULT. The callee prologue takes the hidden destination
            from ecx whatever the convention (symtab.inc, "i386 carries the
            hidden destination pointer in ecx"), so a cdecl call has to set it
            exactly as the internal arm does -- and it never did, because until
            the C-ABI gate flipped nothing that returns a struct came down this
            path. crtl's own `sin` is the first thing that does: its kernels
            return a two-double `crtl_dd` by value, so `sin(2)` SEGFAULTED while
            `sqrt(4.0)` was fine. ecx is free here -- it carried the saved esp
            into [esp+argBytes] and is dead after that store.
            bug-c-a-c-function-s-calling-convention-depends-on-the-target }
          if sret386 then
          begin
            IREmitNode386(IRC[node]);                { eax = hidden destination }
            EmitB($89); EmitB($04); EmitB($24);      { mov [esp], eax }
          end;
          { regparm: the leading words go in eax, edx, ecx (I386ConvOf). ecx
            carried the saved esp, which is in its slot by now. }
          I386ConvOf(procIdx, cvRegs386, cvPop386);
          if not regFast386 then
          begin
            if cvRegs386 >= 1 then EmitB($58);            { pop eax }
            if cvRegs386 >= 2 then EmitB($5A);            { pop edx }
            if cvRegs386 >= 3 then EmitB($59);            { pop ecx }
          end;
          if ProcExternal[procIdx] then
          begin
            X386ExtCallViaEbx := cvRegs386 > 0;
            EmitExternalIndirectCall(RegisterExternal(procIdx)); { call dword [GOT slot] }
            X386ExtCallViaEbx := False;
          end
          else
            EmitCallProc(procIdx);   { bodied cdecl proc: no GOT slot }
          { the callee popped a struct result's hidden pointer: the saved-esp
            slot is now 4 bytes nearer }
          if sret386 and (cvPop386 = 0) then Dec(argBytes, 4);
          { ...and the register words and any callee-popped stack words
            (the hidden pointer among them under regparm: I386ConvOf) }
          Dec(argBytes, cvPop386);
          if flat386 then
          begin
            { what is left of the block after the register pops and the
              callee's own pops }
            if (argBytes > 0) and (argBytes < 128) then
            begin
              EmitB($83); EmitB($C4); EmitB(argBytes);   { add esp, imm8 }
            end
            else if argBytes > 0 then
            begin
              EmitB($81); EmitB($C4); EmitI32(argBytes); { add esp, imm32 }
            end;
          end
          else
          if IRCallRspSlot[node] >= 0 then
          begin
            { from the frame: a second return finds it intact. bug-a-i386-a-c-call-that-returns-twice-restores-esp-from-a-reused-slot }
            EmitB($8B); EmitFrameDisp386($8D, Syms[IRCallRspSlot[node]].Offset);   { mov ecx, [ebp+slot] }
            if X386AllocaBaseOff <> 0 then
            begin
              EmitB($03); EmitFrameDisp386($8D, X386AllocaBaseOff);                { add ecx, [ebp+base] }
            end;
            EmitAsm386('mov esp, ecx');
          end
          else
          if X386AllocaBaseOff = 0 then
          begin
            EmitB($8B); EmitFrameDisp386($A4, argBytes); { mov esp, [esp+argBytes] }
          end
          else
          begin
            { The parked value is a delta; add the (possibly moved) base back.
              ecx is caller-saved in cdecl and is not a return register, so it is
              free here whatever the callee returned. }
            EmitB($8B); EmitFrameDisp386($8C, argBytes); { mov ecx, [esp+argBytes] }
            EmitB($03); EmitFrameDisp386($8D, X386AllocaBaseOff);    { add ecx, [ebp+base] }
            EmitAsm386('mov esp, ecx');
          end;
          if I386RegStructRet(procIdx) and (IRC[node] >= 0) then
            I386StoreRegStructRet(IRC[node], RecSize(ProcRetRecId[procIdx]));
          if Procs[procIdx].RetType = tySingle then
          begin
            EmitAsm386('sub esp, 4');
            EmitB($D9); EmitB($5C); EmitB($24); EmitB($00); { fstp dword [esp] }
            EmitAsm386([
              'movss xmm0, [esp]',
              'cvtss2sd xmm0, xmm0',
              'add esp, 4'
            ]);
          end
          else if TypeIsFloat(Procs[procIdx].RetType) then
          begin
            EmitAsm386('sub esp, 8');
            EmitB($DD); EmitB($5C); EmitB($24); EmitB($00); { fstp qword [esp] }
            EmitAsm386([
              'movsd xmm0, [esp]',
              'add esp, 8'
            ]);
          end;
          Exit;
        end;
        { Internal i386 convention: evaluate and push args left to right
          (leftmost ends up deepest, matching the callee's spill formula),
          call, then the caller pops the arg area. Result in eax.
          For a VARIADIC call ALL args are pushed in REVERSE index order so the
          whole block is FORWARD in memory (arg0 at [ebp+8], ascending). The
          callee then reads its named params with the FORWARD spill (ProcVariadic
          branch in pasparser_*.inc) and va_arg walks the tail forward from
          [ebp+8+namedBytes]. A non-variadic call keeps plain index order (the
          reversed spill). }
        vaNvw := 0;
        argNode := IRB[node];
        while argNode <> -1 do
        begin
          if vaNvw >= Length(vaOrder) then SetLength(vaOrder, vaNvw * 2 + 32);
          vaOrder[vaNvw] := argNode; Inc(vaNvw); argNode := IRB[argNode];
        end;
        { A STACKLESS STEP FUNCTION takes the instance pointer and nothing else.
          Its declared parameters live in the instance's slots, and the step
          restores them from there. The `for` desugar still passes one pad per
          declared parameter, because the register targets pop ParamCount
          argument registers. A cursor (a generator stored in a variable, handed
          to list()/next()) calls the same step through a pointer with ONE
          argument. On a register target both agree; on this stack convention
          they did not, because the instance is pushed first and so sits deepest
          -- the callee read `__genself` from a pad or from the caller's frame.
          So only the instance is pushed here, and the callee reads it at
          [ebp+8] (EmitParamSpillsForTarget). The pads are side-effect free (a
          zero literal or the instance variable), so dropping them evaluates
          nothing less.
          bug-a-i386-a-stackless-generator-called-through-a-cursor-reads-its-instance-from-the-wrong-slot }
        if (procIdx >= 0) and ProcIsStackless[procIdx] and (vaNvw > 1) then
          vaNvw := 1;
        vaFwd := (procIdx >= 0) and ProcVariadic[procIdx];
        if vaFwd then
        begin
          vaO1 := 0; vaO2 := vaNvw - 1;
          while vaO1 < vaO2 do
          begin
            i := vaOrder[vaO1]; vaOrder[vaO1] := vaOrder[vaO2]; vaOrder[vaO2] := i;
            Inc(vaO1); Dec(vaO2);
          end;
        end;
        nArgs := 0;
        vaK := 0;
        argBytes := 0;
        if vaNvw > 0 then argNode := vaOrder[0] else argNode := -1;
        while argNode <> -1 do
        begin
          { param index of the current arg (vaOrder is reversed when vaFwd) }
          if vaFwd then nArgs := vaNvw - 1 - vaK else nArgs := vaK;
          IREmitNode386(IRA[argNode]);
          if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[nArgs].TypeKind = tySet) and
             (not Procs[procIdx].Params[nArgs].IsRef) and
             (not Procs[procIdx].Params[nArgs].IsArray) then
          begin
            { Set by-value param: eax is the 32-byte set address. Push high
              dwords first so byte 0 is at the callee's lowest arg address. }
            for i := 7 downto 0 do
            begin
              EmitB($8B); EmitB($50); EmitB(i * 4);    { mov edx, [eax+i*4] }
              EmitAsm386('push edx');
            end;
            Inc(argBytes, TypeSlotSize(tySet));
            Inc(nArgs);
            Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
            Continue;
          end;
          argCls := Arg32Class(procIdx, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
          if argCls = A32_EXT80 then
          begin
            { C long double (named or variadic tail): 12 bytes of x87 80-bit. }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
            EmitPushExt386;
            Inc(argBytes, 12);
            Inc(nArgs);
            Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
            Continue;
          end;
          if argCls = A32_RECORD then
          begin
            { By-value record of 5..8 bytes on the INTERNAL convention: eax:edx
              already holds its VALUE, because IR_LOAD_SYM widens a record of at
              most one machine pair on this backend exactly as it does on arm32
              and riscv32 (the address form above it is the >8-byte arm). Push
              hi then lo, so the low dword lands at the lower address and the
              callee's copy loop -- which walks dwords upward from [ebp+8+sz] --
              reads the record in its own order.

              This is the CALLER HALF the callee refusal was waiting for. The two
              land together on purpose: a callee that accepts these bytes while
              the caller still pushes an address is a silent disagreement about
              what the slot contains, which is worse than the refusal.
              feature-a-i386-refuses-a-by-value-record-parameter-on-the-internal-convention-so-lib-rtl-image-does-not-build }
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
            Inc(argBytes, Arg32Words(argCls, procIdx, nArgs) * 4);
            Inc(nArgs);
            Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
            Continue;
          end;
          if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
             Is64Bit386(Procs[procIdx].Params[nArgs].TypeKind) and
             (not ABIParamSlotIsPointer(Procs[procIdx].Params[nArgs].TypeKind,
                                        Procs[procIdx].Params[nArgs].IsRef,
                                        Procs[procIdx].Params[nArgs].IsArray)) then
          begin
            { 64-bit by-value param: widen the (possibly 32-bit) value to
              edx:eax, then push both dwords (lo at the lower address). }
            tk := IntToTypeKind(IRTk[IRA[argNode]]);
            if not Is64Bit386(tk) then
            begin
              if TypeSigned(tk) then EmitB($99)              { cdq }
              else begin EmitB($31); EmitB($D2); end;        { xor edx, edx }
            end;
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
            Inc(argBytes, 8);
            Inc(nArgs);
            Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
            Continue;
          end;
          if (procIdx >= 0) and (nArgs >= Procs[procIdx].ParamCount) and
             (Is64Bit386(IntToTypeKind(IRTk[IRA[argNode]])) or
              (IntToTypeKind(IRTk[IRA[argNode]]) = tyDouble)) then
          begin
            { Variadic tail 64-bit arg (int64/uint64 in edx:eax, double in xmm0):
              push both dwords, lo at the lower address. }
            vaTk := IntToTypeKind(IRTk[IRA[argNode]]);
            if vaTk = tyDouble then
            begin
              EmitAsm386([
                'sub esp, 8',
                'movsd [esp], xmm0'
              ]);
            end
            else
            begin
              EmitAsm386([
                'push edx',                        { hi }
                'push eax'                         { lo }
              ]);
            end;
            Inc(argBytes, 8);
            Inc(nArgs);
            Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
            Continue;
          end;
          if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) then
          begin
            { A by-reference float param (`var/out r: Double|Single`) is a
              POINTER, not a value: eax already holds the argument's address and
              the 4-byte `push eax` below is the whole marshalling. Without this
              guard the float path ran cvtsi2sd over the address and pushed it
              as an 8-byte double, so the callee dereferenced the low dword of
              a converted pointer and faulted.

              An OPEN ARRAY is excluded for the same reason one step further
              out, and the earlier text here had it backwards: `const a: array
              of Double` records the ELEMENT kind, tyDouble, in the parameter,
              but the argument is a dyn-array HANDLE and the callee's slot is a
              4-byte POINTER — ABIParamSlotIsPointer, which ParamSize and
              AllocParam both read, says so. The two sides did NOT agree on an
              8-byte push: the caller ran cvtsi2sd over the handle and pushed
              the double bits, so the callee read garbage out of the low dword
              and faulted before its first statement. Ask the ABI oracle rather
              than re-deriving the rule, here and in the 64-bit branch above —
              an open array of Int64 was pushing 8 bytes for the same reason and
              only survived because its low dword happened to be the handle.
              bug-a-an-open-array-of-double-segfaults-on-i386 }
            if TypeIsFloat(Procs[procIdx].Params[nArgs].TypeKind) and
               (not ABIParamSlotIsPointer(Procs[procIdx].Params[nArgs].TypeKind,
                                          Procs[procIdx].Params[nArgs].IsRef,
                                          Procs[procIdx].Params[nArgs].IsArray)) then
            begin
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]])); { int -> xmm0 (64-bit/unsigned aware) }
              if Procs[procIdx].Params[nArgs].TypeKind = tySingle then
              begin
                { xmm0 holds the value as DOUBLE bits; narrow to single before
                  pushing 4 bytes (movss alone would store the low dword of the
                  double bits = garbage). }
                EmitAsm386([
                  'cvtsd2ss xmm0, xmm0',
                  'sub esp, 4',
                  'movss [esp], xmm0'
                ]);
                Inc(argBytes, 4);
              end
              else
              begin
                EmitFloatSpill386;                              { push double slot }
                Inc(argBytes, 8);
              end;
              Inc(nArgs);
              Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
              Continue;
            end;
            if Procs[procIdx].Params[nArgs].TypeKind = tyAnsiString then
            begin
              if IntToTypeKind(IRTk[argNode]) = tyChar then
              begin
                EmitAsm386([
                  'push eax',                        { char code }
                  'push 1',                          { len }
                  'lea eax, [esp+4]',                { ptr to char code }
                  'push eax'                         { src }
                ]);
                j := FindProc('PXXStrFromLit');
                if j < 0 then Error('compiler error: PXXStrFromLit not found');
                EmitCallProc(j);
                EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
                EmitAsm386('pop ecx');
              end
              else if TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) and
                      EmitStaticLitHandle386(IRA[argNode]) then
                { A LITERAL needs no copy: its pool entry is already a managed
                  string with a saturated refcount, so eax is simply reloaded
                  with that handle. The copy below is an owned +1 that nothing
                  releases after the call, so a literal passed to an AnsiString
                  parameter leaked one block per call (NilPy `int("12")`: 2,888
                  live after 3,000 iterations). arm32 has always taken this
                  route through EmitAnsiStringFromNodeArm32.
                  bug-a-a-failed-int-conversion-leaks-per-iteration-on-i386-and-xtensa }
              else if TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) then
              begin
                { IRStrTkOf(IRA[argNode]), NOT IRStrTkOf(argNode). An IR_ARG node
                  is tagged tyString generically -- IRFrozenKindOfAddr says so in
                  its own header -- so asking the ARG node walks back to nothing
                  and returns the 8-byte default. The value node is what
                  IREmitNode386 just evaluated into eax and the only node that
                  can name the width. Under -dPXX_SHORTSTRING this read a 1-byte
                  prefix as eight, handed PXXStrFromLit a length in the billions
                  and SIGSEGV'd: `Show(s)` for `const a: AnsiString` and every
                  intrinsic lowered to a helper call (Copy, Pos) with it.
                  In the DEFAULT mode the wrong answer and the right answer are
                  both tyString, so this could not fail there -- the collision
                  CLAUDE.md warns about, and why x86-64's suite showed nothing.
                  xtensa already spelled it IRA[argNode]; riscv32 did not.
                  bug-a-i386-copy-and-pos-segfault-under-the-byte-prefix-mode }
                EmitAsm386('push eax');
                EmitLoadStrLen386(1, 0, IRStrTkOf(IRA[argNode]));   { ecx = len }
                EmitLeaStrData386(0, IRStrTkOf(IRA[argNode]));      { eax = chars }
                EmitAsm386([
                  'push ecx',                        { len }
                  'push eax'                         { src }
                ]);
                j := FindProc('PXXStrFromLit');
                if j < 0 then Error('compiler error: PXXStrFromLit not found');
                EmitCallProc(j);
                EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
                EmitAsm386('pop ecx');
              end;
            end;
          end;
          EmitPushArgEax386(IRA[argNode]);
          Inc(argBytes, 4);
          Inc(nArgs);
          Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
        end;
        { Variadic callee: cdecl pushes all actual args right-to-left and the
          caller cleans `argBytes` (which counts them all), so a variadic call
          with more args than declared params marshals correctly — only strict
          equality blocked it. }
        if (vaNvw <> Procs[procIdx].ParamCount) and not ProcVariadic[procIdx] and
           not ProcIsStackless[procIdx] then
          Error('target i386: call argument count mismatch (defaults not supported yet): ' + Procs[procIdx].Name);
        if ABIRetViaHiddenDestProc(procIdx) then
        begin
          { Aggregate result: pass the caller's hidden destination buffer in ecx
            (args already pushed; computing the address only touches eax). The
            callee copies Result there and returns the pointer in eax. }
          IREmitNode386(IRC[node]);                  { eax = hidden destination }
          EmitAsm386('mov ecx, eax');
        end;
        EmitCallProc(procIdx);                            { E8 rel32 + fixup, same as x86-64 }
        if argBytes > 0 then
        begin
          EmitB($81); EmitB($C4); EmitI32(argBytes); { add esp, argBytes }
        end;
        I386FloatResult(procIdx);
      end;

    IR_CALL_IND:
      begin
        { Indirect call through a proc-typed value. Same caller-cleanup cdecl
          push convention as IR_CALL; the callee address is evaluated last (args
          already on the stack, so a simple proc-var load can't disturb them)
          and reached via `call eax`. Args are marshalled by the SIGNATURE proc's
          param types — critically a 64-bit (int64) or double by-value param is 8
          bytes, not 4; pushing it as 4 shifts every following arg's stack slot
          in the callee (sqlite's VFS xRead/xWrite take an sqlite_int64 offset).
          A VARIADIC signature (fnptr = &fprintf, 00189) needs the same vaFwd
          arg-order reversal + variadic-tail 8-byte widening the direct IR_CALL
          path applies, otherwise the callee reads the format arg from the wrong
          stack slot and segfaults. }
        procIdx := Integer(IRIVal[node]);            { signature proc index }
        vaNvw := 0;
        argNode := IRB[node];
        while argNode <> -1 do
        begin
          if vaNvw >= Length(vaOrder) then SetLength(vaOrder, vaNvw * 2 + 32);
          vaOrder[vaNvw] := argNode; Inc(vaNvw); argNode := IRB[argNode];
        end;
        { A cdecl signature needs the same reversal as a variadic one: C expects
          arg0 at the LOWEST stack address, i.e. pushed LAST. The internal
          convention pushes leftmost-first, which handed a dlsym'd pow(2,10) its
          args swapped (= 100.0, not 1024.0). }
        vaFwd := ((procIdx >= 0) and ProcVariadic[procIdx]) or CProcUsesCAbi(procIdx);
        if vaFwd then
        begin
          vaO1 := 0; vaO2 := vaNvw - 1;
          while vaO1 < vaO2 do
          begin
            i := vaOrder[vaO1]; vaOrder[vaO1] := vaOrder[vaO2]; vaOrder[vaO2] := i;
            Inc(vaO1); Dec(vaO2);
          end;
        end;
        argBytes := 0;
        vaK := 0;
        if vaNvw > 0 then argNode := vaOrder[0] else argNode := -1;
        while argNode <> -1 do
        begin
          if vaFwd then nArgs := vaNvw - 1 - vaK else nArgs := vaK;
          nArgs := nArgs - Integer(IRC[node]);   { PARAM index; -1 = a method pointer's Self }
          IREmitNode386(IRA[argNode]);
          { Same shared decision as the direct and virtual paths (symtab.inc).
            This copy of the ladder was missing the by-value SET case, so
            `pS(1, [eA,eC,eD], 9)` through a proc-var pushed one address word and
            answered 838829819 instead of 139. }
          argCls := Arg32Class(procIdx, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
          { A by-value RECORD through a cdecl signature, which Arg32Class does
            not model: it answers A32_WORD, the right answer for every 32-bit
            target still passing aggregates by reference (arm32, riscv32) and
            for the Pascal convention here. Asked at this site rather than by
            adding an A32_ class, because a new class would silently reach two
            backends with no emit arm for it -- and ProcCdecl-gated for the same
            reason the callee spill is: a small Pascal record is by-value too,
            and its caller half does not exist yet.
            bug-a-c-a-by-value-struct-parameter-is-passed-as-a-pointer-to-every-c-abi-callee }
          argIsRec386 := (procIdx >= 0) and ProcCdecl[procIdx] and
                         (nArgs >= 0) and
                         (nArgs < Procs[procIdx].ParamCount) and
                         (Procs[procIdx].Params[nArgs].TypeKind = tyRecord) and
                         (not Procs[procIdx].Params[nArgs].IsRef) and
                         (not Procs[procIdx].Params[nArgs].IsArray);
          recDw386 := 0;
          if argIsRec386 then
            recDw386 := (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + nArgs]) + 3) div 4
          else if (procIdx >= 0) and ProcVariadic[procIdx] and (nArgs >= Procs[procIdx].ParamCount) and
                  (IRArgRecId[IRA[argNode]] > REC_NONE) then
          begin
            { a struct in the variadic tail: its record is on the value node
              bug-c-a-struct-in-the-variadic-tail-of-an-indirect-call-is-passed-as-a-pointer }
            argIsRec386 := True;
            recDw386 := (RecSize(IRArgRecId[IRA[argNode]]) + 3) div 4;
          end;
          if argIsRec386 then
          begin
            { CDECL record, decided above and taking precedence over A32_RECORD:
              cdecl passes a record of ANY size by value in its own bytes, so it
              needs the general address copy rather than the 5..8-byte register
              pair the class below covers.
              eax = the record's address; push its dwords HIGH FIRST, exactly as
              the set case below does. disp32 rather than that arm's disp8: a
              struct is not bounded by 32 bytes and disp8 would wrap past 127. }
            for i := recDw386 - 1 downto 0 do
            begin
              EmitB($8B); EmitB($90); EmitI32(i * 4);  { mov edx, [eax+i*4] }
              EmitAsm386('push edx');
            end;
            Inc(argBytes, recDw386 * 4);
          end
          else if argCls = A32_RECORD then
          begin
            { By-value record of 5..8 bytes on the INTERNAL convention: the VALUE
              in edx:eax, pushed hi then lo so lo lands lower -- the A32_PAIR64
              emission. NOT the set arm's address copy just below.
              bug-a-an-8-byte-by-value-record-loses-its-second-word-through-virtual-and-indirect-calls-on-every-32-bit-backend }
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
          end
          else if argCls = A32_SET then
          begin
            { eax = the 32-byte set's address; push all 8 dwords, high first. }
            for i := 7 downto 0 do
            begin
              EmitB($8B); EmitB($50); EmitB(i * 4);  { mov edx, [eax+i*4] }
              EmitAsm386('push edx');
            end;
          end
          else if argCls = A32_PAIR64 then
          begin
            { 64-bit by-value param: widen a 32-bit value to edx:eax, push hi then lo. }
            tk := IntToTypeKind(IRTk[IRA[argNode]]);
            if not Is64Bit386(tk) then
            begin
              if TypeSigned(tk) then EmitB($99)              { cdq }
              else begin EmitB($31); EmitB($D2); end;        { xor edx, edx }
            end;
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
          end
          else if argCls = A32_DOUBLE then
          begin
            { double by-value param (or a variadic-tail double): xmm0 -> 8-byte slot. }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));  { int -> xmm0 (64-bit/unsigned aware) }
            EmitFloatSpill386;                       { sub esp,8; movsd [esp],xmm0 }
          end
          else if argCls = A32_EXT80 then
          begin
            { C long double: 12 bytes of x87 80-bit. }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
            EmitPushExt386;
          end
          else if argCls = A32_SINGLE then
          begin
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));  { int -> xmm0 (64-bit/unsigned aware) }
            EmitAsm386([
              'cvtsd2ss xmm0, xmm0',
              'sub esp, 4',
              'movss [esp], xmm0'
            ]);
          end
          else
            EmitPushArgEax386(IRA[argNode]);
          if not argIsRec386 then
            Inc(argBytes, Arg32Words(argCls, procIdx, nArgs) * 4);
          Inc(vaK); if vaK >= vaNvw then argNode := -1 else argNode := vaOrder[vaK];
        end;
        IREmitNode386(IRA[node]);                    { eax = callee addr }
        { A CALLEE LOADED FROM A GLOBAL, the `mov eax, [glob]` just emitted,
          is the call's own operand: `call [glob]`, after the regparm pops.
          The GlobFix row moves with its field. Linux's 16-bit setup calls
          pio_ops.f_inb and friends this way 39 times. }
        cgf386 := -1; cgk386 := 0;
        if ((IRCallDest[node] < 0) or I386RegStructRet(procIdx)) and
           (CodeLen >= 5) and (Code[CodeLen - 5] = $A1) and
           (OptLevel >= 1) and CProgramMode and (not DebugInfo) then
        begin
          if (GlobFixCount > 0) and (X386InstrStart = CodeLen - 5) and
             (GlobFix[GlobFixCount - 1].CodePos = CodeLen - 4) and (not GlobFixPCRel[GlobFixCount - 1]) then
            cgf386 := GlobFixCount - 1
          else if (FixCount > 0) and (Fixups[FixCount - 1].CodePos = CodeLen - 4) and
             (not FixupPCRel[FixCount - 1]) then
            begin cgf386 := FixCount - 1; cgk386 := 1; end;
        end;
        if cgf386 >= 0 then
        begin
          cgv386 := I386SbRead32(CodeLen - 4);
          CodeLen := CodeLen - 5;
        end;
        if (IRCallDest[node] >= 0) and not I386RegStructRet(procIdx) then
        begin
          { Aggregate / frozen-string result: the hidden caller-destination goes
            in ecx (the pxx indirect-result reg, what EmitAggregateDestStash
            reads). The callee address is already in eax and the dest IR_LEA also
            lands in eax, so park the callee on the stack across it. }
          EmitAsm386('push eax');  { callee }
          IREmitNode386(IRCallDest[node]);           { eax = hidden destination }
          EmitAsm386([
            'mov ecx, eax',
            'pop eax'                          { callee }
          ]);
          { A C signature takes it as the hidden first stack argument instead,
            and pops it itself, so argBytes does not count it.
            bug-c-i386-a-struct-result-uses-ecx-where-gcc-m32-passes-a-hidden-stack-pointer }
          if I386SretOnStack(procIdx) then
            EmitAsm386('push ecx');
        end;
        { regparm: eax is the first register argument, so the callee
          address moves to ebx (callee-saved for our caller: every i386
          prologue spills it) and the leading words are popped into eax,
          edx, ecx (I386ConvOf). An aggregate result is refused there. }
        I386ConvOf(procIdx, cvRegs386, cvPop386);
        if cgf386 >= 0 then
        begin
          if cvRegs386 > 0 then EmitB($58);          { pop eax }
          if cvRegs386 >= 2 then EmitB($5A);         { pop edx }
          if cvRegs386 >= 3 then EmitB($59);         { pop ecx }
          EmitB($FF); EmitB($15);                    { call [glob] }
          if cgk386 = 1 then Fixups[cgf386].CodePos := CodeLen
          else GlobFix[cgf386].CodePos := CodeLen;
          EmitI32(cgv386);
        end
        else if cvRegs386 > 0 then
        begin
          EmitB($89); EmitB($C3);                    { mov ebx, eax }
          EmitB($58);                                { pop eax }
          if cvRegs386 >= 2 then EmitB($5A);         { pop edx }
          if cvRegs386 >= 3 then EmitB($59);         { pop ecx }
          EmitB($FF); EmitB($D3);                    { call ebx }
        end
        else
        begin
          EmitB($FF); EmitB($D0);                  { call eax }
        end;
        { the hidden pointer pushed above is not in argBytes (the callee
          pops it), but under regparm it is register word 0 and in cvPop }
        if (cvPop386 > 0) and (IRCallDest[node] >= 0) and I386SretOnStack(procIdx) then
          argBytes := argBytes + 4;
        argBytes := argBytes - cvPop386;
        if argBytes > 0 then
        begin
          EmitB($81); EmitB($C4); EmitI32(argBytes); { add esp, argBytes }
        end;
        if (procIdx >= 0) and not CProcUsesCAbi(procIdx) then I386FloatResult(procIdx);
        if I386RegStructRet(procIdx) and (IRCallDest[node] >= 0) then
          I386StoreRegStructRet(IRCallDest[node], RecSize(ProcRetRecId[procIdx]));
        { cdecl signature (a dlsym'd C function): the arg marshalling above is
          already the C convention on i386 (natural widths on the stack, caller
          cleans up), but a C float/double result comes back in st0 — bridge it
          to xmm0, the i386 float value model, exactly like the external-direct
          path (feature-cdecl-indirect-cross-targets). }
        if CProcUsesCAbi(procIdx) then
        begin
          if Procs[procIdx].RetType = tySingle then
          begin
            EmitAsm386('sub esp, 4');
            EmitB($D9); EmitB($5C); EmitB($24); EmitB($00); { fstp dword [esp] }
            EmitAsm386([
              'movss xmm0, [esp]',
              'cvtss2sd xmm0, xmm0',
              'add esp, 4'
            ]);
          end
          else if TypeIsFloat(Procs[procIdx].RetType) then
          begin
            EmitAsm386('sub esp, 8');
            EmitB($DD); EmitB($5C); EmitB($24); EmitB($00); { fstp qword [esp] }
            EmitAsm386([
              'movsd xmm0, [esp]',
              'add esp, 8'
            ]);
          end;
        end;
      end;

    IR_VIRTUAL_CALL:
      begin
        { VMT dispatch. IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot.
          cdecl: push args leftmost-deepest (Self is param 0, deepest), load the
          VMT pointer from [Self], call through [VMT + slot*8] (the data blob
          keeps 8-byte slots on every target; the 32-bit address sits in the low
          dword, so a 4-byte indirect call reads it). Caller cleans up. }
        procIdx := IRC[node];
        j := Integer(IRIVal[node]);                  { VMT slot }
        argBytes := 0;
        argNode := IRA[node];
        nArgs := 0;                                  { PARAM index }
        while argNode <> -1 do
        begin
          { A by-value 64-bit param is TWO dwords — what the direct call path
            above already does. This loop pushed one dword per arg
            unconditionally, so the high half of an Int64 argument was dropped
            and every later param word shifted. Invisible unless the RESULT was
            also 64-bit: an Integer result truncated the damage away on the way
            back, which is why the bug needed both halves 64-bit before anything
            showed (bug-a-virtual-method-int64-in-and-out-32bit). It reached
            TStream.Position, whose Seek is virtual with exactly this signature —
            on i386 that segfaulted rather than returning a wrong number.

            ORDER: push hi then lo, the same order the direct cdecl path uses
            (`push edx; push eax`), so lo lands at the lower address. Measured,
            not derived — the opposite order was tried first, on the theory that
            this path's leftmost-DEEPEST layout should mirror the pair too, and
            it produced 21474836481 (= 5*2^32 + 1): the halves swapped. Running
            it is cheaper than reasoning about it.

            Params[0] is Self and nArgs counts from there. The class decision is
            now Arg32Class in symtab.inc, shared with the direct and indirect
            paths and with the other two 32-bit backends — the ladder used to be
            copied here and drifted, which is what
            feature-a-unify-32bit-call-argument-marshalling is about. Only the
            emission below is i386-specific. }
          IREmitNode386(IRA[argNode]);   { eax / edx:eax / xmm0 = arg value }
          argCls := Arg32Class(procIdx, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
          if argCls = A32_RECORD then
          begin
            { By-value record of 5..8 bytes: VALUE in edx:eax, hi then lo. See
              the indirect path's identical arm.
              bug-a-an-8-byte-by-value-record-loses-its-second-word-through-virtual-and-indirect-calls-on-every-32-bit-backend }
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
          end
          else if argCls = A32_SET then
          begin
            { By-value set: eax is the 32-byte set's ADDRESS; push all 8 dwords
              inline so the callee's spill can rebuild the set in its own slot.
              One address word left the callee reading its own slot as set
              bytes — `b.CountSet([eA,eC,eD])` answered 1 on i386 and 0 on
              riscv32 where FPC says 3. }
            for i := 7 downto 0 do
            begin
              EmitB($8B); EmitB($50); EmitB(i * 4);  { mov edx, [eax+i*4] }
              EmitAsm386('push edx');
            end;
          end
          else if argCls = A32_PAIR64 then
          begin
            tk := IntToTypeKind(IRTk[IRA[argNode]]);
            if not Is64Bit386(tk) then
            begin
              if TypeSigned(tk) then EmitB($99)              { cdq }
              else begin EmitB($31); EmitB($D2); end;        { xor edx, edx }
            end;
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
          end
          else if argCls = A32_DOUBLE then
          begin
            { The virtual path had NO float case: a Double parameter was pushed
              as ONE word of whatever happened to be in eax, so the value was
              garbage AND every following argument's slot shifted.
              `o.VDbl(1, 6.0, 9)` gave 840500009 instead of 169. }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
            EmitFloatSpill386;                       { sub esp,8; movsd [esp],xmm0 }
          end
          else if argCls = A32_EXT80 then
          begin
            { C long double: 12 bytes of x87 80-bit. }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
            EmitPushExt386;
          end
          else if argCls = A32_SINGLE then
          begin
            { xmm0 holds the value as DOUBLE bits; narrow before storing 4 bytes
              (movss alone would store the low dword of the double = garbage). }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToXmm386(0, IntToTypeKind(IRTk[IRA[argNode]]));
            EmitAsm386([
              'cvtsd2ss xmm0, xmm0',
              'sub esp, 4',
              'movss [esp], xmm0'
            ]);
          end
          else
            EmitPushArgEax386(IRA[argNode]);
          Inc(argBytes, Arg32Words(argCls, procIdx, nArgs) * 4);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        if IRCallDest[node] >= 0 then
        begin
          { Aggregate / frozen-string result: load the hidden caller-destination
            into ecx BEFORE the Self fetch — the dest IR_LEA lands in eax, which
            the VMT dispatch below then reuses for Self. }
          IREmitNode386(IRCallDest[node]);           { eax = hidden destination }
          EmitAsm386('mov ecx, eax');
        end;
        EmitB($8B); EmitFrameDisp386($84, argBytes - 4); { mov eax, [esp+disp] (Self) }
        EmitAsm386('mov eax, [eax]');  { VMT ptr }
        EmitB($FF); EmitB($90); EmitI32(j * 8);      { call dword [eax + slot*8] }
        if argBytes > 0 then
        begin
          EmitB($81); EmitB($C4); EmitI32(argBytes); { add esp, argBytes }
        end;
        if procIdx >= 0 then I386FloatResult(procIdx);
      end;

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): eax = sig, edx = handler -> sethook. }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        IREmitNode386(IRB[node]);                    { eax = handler address }
        EmitAsm386('push eax');
        IREmitNode386(IRA[node]);                    { eax = signal number }
        EmitAsm386('pop edx');  { handler }
        IREmitCodeCall(SigSetHookAddr);                        { call sethook }
      end;

    IR_LABELADDR:
      begin
        { &&label -> eax = the label's runtime address. i386 has no PC-relative
          addressing at all, so the address is BUILT from the program counter:

            A+0  call .+5        ; pushes A+5 -- the only way to read EIP
            A+5  pop  eax        ; eax = A+5
            A+6  add  eax, delta ; patched: target - (A+5)

          A `mov eax, imm32' patched with an absolute address at finalize would
          be shorter and would be POSITION-DEPENDENT, which is the property
          feature-a-x86-64-object-output-is-position-dependent exists to avoid.
          This form needs no relocation and works the same in an executable and
          in an --emit-obj object. }
        EmitB($E8); EmitI32(0);                      { call .+5 }
        EmitAsm386('pop eax');
        EmitB($05);                                  { add eax, imm32 }
        if LabelAddrFixCount >= MAX_IR then Error('label address fixup overflow');
        I386CsKeepProc(CurProc);   { a label's address: I386ShrinkBody leaves the body alone }
        LabelAddrFixPos[LabelAddrFixCount] := CodeLen;
        LabelAddrFixTarget[LabelAddrFixCount] := IRA[node];
        Inc(LabelAddrFixCount);
        EmitI32(0);                                  { delta (patched below) }
      end;

    IR_PROCADDR:
      begin
        { @proc -> mov eax, imm32 (absolute code address, patched at finalize). }
        if ProcExternal[IRA[node]] then
        begin
          { An external has no BodyAddr to patch in, so the imm32 form below has
            nothing to say. It goes through the GOT slot instead -- the same one
            this backend's external CALL already reaches -- which is what the
            x86-64, aarch64, arm32 and riscv32 arms of EmitExternalProcAddr do.
            The refusal this replaces suggested "wrap it in a local routine",
            which a C program receiving the pointer from a table it does not own
            cannot do, and which is not something a compiler can ask of
            hand-written C.
            bug-a-the-address-of-an-external-routine-is-refused-on-i386-and-xtensa }
          EmitExternalProcAddr(IRA[node]);
          Exit;
        end;
        if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
        ProcAddrPCRel[ProcAddrFixCount] := False;
        ProcAddrPicDelta[ProcAddrFixCount] := 0;
        if EmitObjMode and not C386NoPic then
        begin
          { `mov eax, @proc` with the address as a 32-bit IMMEDIATE is the last
            absolute .text relocation a Pascal-frontend i386 object carries. It
            is the B8+r shape EmitDataRef already converts, but it never reaches
            that function -- @proc goes through the ProcAddrFix array instead --
            so the conversion has to be repeated here. Same rewrite: the anchor
            into the destination, which a `mov reg, imm32` makes dead, then a
            `lea` off it. }
          EmitPicAnchorInto(0);                      { anchor -> eax }
          EmitB($8D); EmitB($80);                    { lea eax, [eax+disp32] }
          ProcAddrPCRel[ProcAddrFixCount] := True;
          ProcAddrPicDelta[ProcAddrFixCount] := CodeLen - X386PicAnchor;
        end
        else
          EmitB($B8);                                { mov eax, imm32 }
        ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
        ProcAddrFix[ProcAddrFixCount].ProcIdx := IRA[node];
        Inc(ProcAddrFixCount);
        EmitI32(0);
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): cdecl — push pto then pfrom (pfrom ends at
          [esp+4], pto at [esp+8] as the stub expects), call the CoSwitch stub,
          drop the two args. }
        argNode := IRB[IRA[node]];                   { IR_ARG for pto }
        IREmitNode386(IRA[argNode]);                 { eax = pto }
        EmitAsm386('push eax');  { push pto }
        argNode := IRA[node];                        { IR_ARG for pfrom }
        IREmitNode386(IRA[argNode]);                 { eax = pfrom }
        EmitAsm386('push eax');  { push pfrom }
        IREmitCodeCall(CoSwitchAddr);                      { call CoSwitch }
        EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
      end;

    IR_IO_LOCK:
      IREmitCodeCall(IOLockAddr);                                   { call IO lock }

    IR_IO_UNLOCK:
      IREmitCodeCall(IOUnlockAddr);                                 { call IO unlock }

    IR_CLONE:
      begin
        { __pxxclone(flags, childStack, entry, arg, ctidptr): evaluate the five
          args left-to-right onto the stack (flags deepest — the stub's stack
          contract), call the bare clone+trampoline stub, drop the args, then
          widen the tid to the node's Int64 (cdq: a negative errno stays
          negative). 64-bit args (StackBase+size arithmetic) truncate to their
          low word here, which is exact on a 32-bit address space. }
        EnsureCloneStub;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNode386(IRA[argNode]);
          EmitAsm386('push eax');
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        IREmitCodeCall(CloneStubAddr);                       { call clone stub }
        EmitB($81); EmitB($C4); EmitI32(nArgs * 4);  { add esp, nArgs*4 }
        EmitAsm386('cdq');  { eax -> edx:eax }
      end;

    IR_ATOMIC:
      begin
        { 32-bit atomic read-modify-write on addr^, mirroring the x86-64 shape
          (same opcodes minus REX). Old value in eax, widened to edx:eax for
          the node's Int64. The *64 variants need cmpxchg8b loops — rejected. }
        if (IRIVal[node] = ATOMIC_XCHG64) or (IRIVal[node] = ATOMIC_CAS64) or
           (IRIVal[node] = ATOMIC_ADD64) then
          Error('target i386: __pxxatomic_*64 not supported (32-bit target)');
        argNode := IRA[node];
        while argNode <> -1 do
        begin
          IREmitNode386(IRA[argNode]);
          EmitAsm386('push eax');
          argNode := IRB[argNode];
        end;
        case IRIVal[node] of
          ATOMIC_CAS:
            begin
              { stack (top..bottom): newval, expected, addr }
              EmitAsm386([
                'pop edx',                         { newval }
                'pop eax',                         { expected }
                'pop ecx'                          { addr }
              ]);
              EmitB($F0); EmitB($0F); EmitB($B1); EmitB($11); { lock cmpxchg [ecx], edx }
            end;                                     { eax = old *addr }
          ATOMIC_ADD:
            begin
              EmitAsm386([
                'pop eax',                         { delta }
                'pop ecx'                          { addr }
              ]);
              EmitB($F0); EmitB($0F); EmitB($C1); EmitB($01); { lock xadd [ecx], eax }
            end;                                     { eax = old *addr }
          else { ATOMIC_XCHG }
            begin
              EmitAsm386([
                'pop eax',                         { val }
                'pop ecx',                         { addr }
                'xchg [ecx], eax'                  { implicitly locked }
              ]);
            end;                                     { eax = old *addr }
        end;
        EmitAsm386('cdq');  { eax -> edx:eax }
      end;

    IR_FIELD:
      begin
        j := Integer(IRIVal[node]);                  { field offset }
        if TryEmitLeaPlus386(IRA[node], j) then Exit;
        IREmitNode386(IRA[node]);                    { base address -> eax }
        if (j >= -128) and (j <= 127) then
        begin
          if j <> 0 then
            begin EmitB($83); EmitB($C0); EmitB(Byte(j and $FF)); end   { add eax, imm8 }
        end
        else
          begin EmitB($05); EmitI32(j); end;         { add eax, offset }
      end;

    IR_INDEX:
      begin
        { Static-array / pointer / managed-string indexing. For managed strings
          in write position, clone-if-shared before returning the byte address. }
        left := IRA[node];
        right := IRB[node];
        lo := IRC[node];
        elemSize := Integer(IRIVal[node]);
        if (IRKind[right] = IR_CONST_INT) and
           (not TypeIsFloat(IntToTypeKind(IRTk[right]))) and
           (not IRIndexNeedsStrCOW(left, elemSize)) and
           TryEmitLeaPlus386(left, (IRIVal[right] - lo) * elemSize) then
          Exit;
        IREmitNode386(left);                          { base address -> eax }
        if (InLValueWrite and (IRKind[left] = IR_LEA) and
            Syms[IRA[left]].IsArray and (Syms[IRA[left]].ArrLen = -1)) then
        begin
          { Indexing INTO a dynamic-array symbol during a write (`g[i] := x`,
            or the base level of a nested SetLength(a[i], n)): the write-mode
            IR_LEA branch (added for a SetLength target that IS the array
            symbol itself) leaves eax one deref short of the data pointer --
            correct for THAT caller, but indexing always needs to read the
            array's own handle to use as a base; the real write happens at the
            computed element address further down. Deref once more (v1: no
            COW here either, matching the rest of this backend). }
          EmitAsm386('mov eax, [eax]');  { mov eax, [eax] = data ptr }
        end
        else if IRIndexNeedsStrCOW(left, elemSize) then
        begin
          if InLValueWrite then
          begin
            EmitAsm386('push eax');  { push slot addr }
            procIdx := FindProc('PXXStrUnique');
            if procIdx < 0 then Error('compiler error: PXXStrUnique not found');
            EmitCallProc(procIdx);                         { eax = unique handle }
            EmitB($81); EmitB($C4); EmitI32(4);       { add esp, 4 }
          end
          else if (IRKind[left] = IR_LEA) and (Syms[IRA[left]].Kind = skParam) and
                  Syms[IRA[left]].IsRef then
            begin EmitB($8B); EmitB($00); end         { mov eax, [eax] (&handle -> handle) }
          else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
            begin EmitB($8B); EmitB($00); end;        { mov eax, [slot] = handle }
        end;
        { A CONSTANT index is a constant offset: `add eax, (i - lo) * size`, or
          nothing for the first element -- where the general form pushed the
          base, loaded the index, shifted it and popped the base back (13
          bytes for `a[0]`). Linux's 16-bit setup: some 200 of them. }
        if (IRKind[right] = IR_CONST_INT) and
           (not TypeIsFloat(IntToTypeKind(IRTk[right]))) then
        begin
          imm386 := (IRIVal[right] - lo) * elemSize;
          if (imm386 >= -2147483647) and (imm386 <= 2147483647) then
          begin
            if (imm386 >= -128) and (imm386 <= 127) then
            begin
              if imm386 <> 0 then
                begin EmitB($83); EmitB($C0); EmitB(Byte(imm386 and $FF)); end  { add eax, imm8 }
            end
            else
              begin EmitB($05); EmitI32(Integer(imm386)); end;                 { add eax, imm32 }
            Exit;
          end;
        end;
        { an index in a 4-byte local or parameter: `mov ecx, [ebp+i]` and one
          lea that scales and adds it (6 bytes), where the general form
          pushed the base, loaded, shifted, popped and added (10) }
        if I386IsFrameWord(right) and
           ((elemSize = 1) or (elemSize = 2) or (elemSize = 4) or (elemSize = 8)) then
        begin
          IREmit386CheckScalarSym(IRA[right], 'load');
          EmitB($8B); EmitFrameDisp386($8D, Syms[IRA[right]].Offset);   { mov ecx, [ebp+i] }
          if lo <> 0 then
          begin
            if (lo >= -128) and (lo <= 127) then
              begin EmitB($83); EmitB($E9); EmitB(Byte(lo and $FF)); end   { sub ecx, imm8 }
            else
              begin EmitB($81); EmitB($E9); EmitI32(lo); end;              { sub ecx, imm32 }
          end;
          EmitB($8D); EmitB($04);                                         { lea eax, [eax+ecx*s] }
          case elemSize of
            1: EmitB($08);
            2: EmitB($48);
            4: EmitB($88);
          else EmitB($C8);
          end;
          Exit;
        end;
        EmitAsm386('push eax');
        { The INDEX expression is a READ even when the whole IR_INDEX is a write
          target (`b[Length(b)] := c`): left set, IR_LEA(b) inside the index
          kept the slot address and Length read garbage — the store landed
          wild. Same reset x86-64 has always done (b355). }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := False;
        IREmitNode386(right);                         { index -> eax }
        InLValueWrite := savedLValueWrite;
        if lo <> 0 then
          begin EmitB($2D); EmitI32(lo); end;         { sub eax, lo }
        if elemSize = 8 then
          begin EmitB($C1); EmitB($E0); EmitB($03); end          { shl eax, 3 }
        else if elemSize = 4 then
          begin EmitB($C1); EmitB($E0); EmitB($02); end          { shl eax, 2 }
        else if elemSize = 2 then
          begin EmitB($C1); EmitB($E0); EmitB($01); end          { shl eax, 1 }
        else if elemSize <> 1 then
          begin EmitB($69); EmitB($C0); EmitI32(elemSize); end;  { imul eax, eax, elemSize }
        EmitAsm386([
          'pop ecx',                         { base }
          'add eax, ecx'
        ]);
      end;

    IR_LOAD_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        sz := TypeSlotSize(tk);
        if ((sz = 1) or (sz = 2) or (sz = 4)) and
           (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or (tk = tyChar)) and
           (not TypeIsFloat(tk)) and (not Is64Bit386(tk)) and
           I386PtrDisp(IRA[node], si, pd386, 0) and (pd386 <> 0) then
        begin
          { `mov eax, [ebp+p]` and the load names [eax+disp] }
          IREmit386CheckScalarSym(si, 'load');
          EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);              { mov eax, [ebp+p] }
          if sz = 1 then
            begin EmitB($0F); if TypeSigned(tk) then EmitB($BE) else EmitB($B6); end
          else if sz = 2 then
            begin EmitB($0F); if TypeSigned(tk) then EmitB($BF) else EmitB($B7); end
          else EmitB($8B);
          I386EmitRegDisp(0, 0, pd386);
          Exit;
        end;
        cmpAt386 := CodeLen;
        IREmitNode386(IRA[node]);                    { address -> eax }
        if tk = tyExtended then
        begin
          EmitB($DB); EmitB($28);                    { fld tbyte [eax] }
          EmitSt0ToXmm0_386;
          Exit;
        end;
        if TypeIsFloat(tk) then
        begin
          if tk = tySingle then
          begin
            EmitAsm386([
              'movss xmm0, [eax]',
              'cvtss2sd xmm0, xmm0'
            ]);
          end
          else
            begin EmitB($F2); EmitB($0F); EmitB($10); EmitB($00); end; { movsd xmm0, [eax] }
          Exit;
        end;
        if (tk = tyString) or (tk = tyFixedString) or (tk = tyShortString) then
        begin
          { A frozen/inline-string value IS its buffer address. Deref'ing a
            pointer-to-frozen-string (typinfo NamePtr^) yields that address — a
            pointer-width (4-byte) load, not the TypeSlotSize(tyString)=8 path (which
            classified it 64-bit and loaded edx:eax, diverging from x86-64).
            bug-cross-gate-masked-failures. }
          EmitAsm386('mov eax, [eax]');  { pointer width }
          Exit;
        end;
        if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyUnknown) or
                (tk = tyAnsiString) or (tk = tyClass) or (tk = tyRecord)) then
          Error('target i386: load through pointer of this type not yet supported');
        if Is64Bit386(tk) or (tk = tyRecord) then
        begin
          { Full 8-byte load -> edx:eax (high dword first so the address in eax
            is still valid for the low load). tyRecord: TypeSlotSize=8, so mirror the
            x86-64 8-byte `mov rax,[rax]` (a small by-value struct used as a
            scalar; over-read high bytes are ignored, same as x86-64). }
          EmitAsm386([
            'mov edx, [eax+4]',
            'mov eax, [eax]'
          ]);
          Exit;
        end;
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        { through a fixed address: the load names it (A1 moffs32, or movzx/
          movsx with a disp32), 2 bytes or 1 fewer than address then load }
        if I386AbsAddrJustEmitted(IRA[node]) and ((sz = 1) or (sz = 2) or (sz = 4)) then
        begin
          if sz = 4 then
          begin
            Code[CodeLen - 5] := $A1;                                { mov eax, [moffs32] }
            X386InstrStart := CodeLen - 5;     { an instruction start, as EmitMovGlobAcc records }
          end
          else if sz = 1 then
          begin
            if sgn then I386MovzxAbs($BE) else I386MovzxAbs($B6);
          end
          else
          begin
            if sgn then I386MovzxAbs($BF) else I386MovzxAbs($B7);
          end;
          Exit;
        end;
        { ...through a frame address: `mov/movzx/movsx eax, [ebp+off]`, the
          lea gone }
        if ((sz = 1) or (sz = 2) or (sz = 4)) and I386FrameLeaSince(cmpAt386, j) then
        begin
          CodeLen := cmpAt386;
          if sz = 4 then EmitB($8B)
          else
          begin
            EmitB($0F);
            if sz = 1 then begin if sgn then EmitB($BE) else EmitB($B6); end
            else if sgn then EmitB($BF) else EmitB($B7);
          end;
          EmitFrameDisp386($85, j);
          Exit;
        end;
        if sz = 1 then
        begin
          if sgn then begin EmitB($0F); EmitB($BE); EmitB($00); end { movsx eax, byte [eax] }
          else begin EmitB($0F); EmitB($B6); EmitB($00); end;       { movzx eax, byte [eax] }
        end
        else if sz = 2 then
        begin
          if sgn then begin EmitB($0F); EmitB($BF); EmitB($00); end { movsx eax, word [eax] }
          else begin EmitB($0F); EmitB($B7); EmitB($00); end;       { movzx eax, word [eax] }
        end
        else
        begin
          EmitAsm386('mov eax, [eax]');  { 4-, low dword of 8-byte }
        end;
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
        IREmitNode386(IRB[node]);             { eax = new handle }
        if not IRNodeOwnsFreshCallResult(IRB[node]) then
        begin
          EmitAsm386('push eax');  { arg0 }
          procIdx := FindProc('PXXDynArrayIncRef');
          if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
          EmitCallProc(procIdx);
          EmitAsm386('pop eax');
        end;
        EmitAsm386('push eax');  { keep new }
        IREmitNode386(IRA[node]);             { eax = slot address }
        EmitAsm386([
          'mov edx, eax',                    { slot }
          'mov eax, [edx]',                  { mov eax, [edx] = old handle }
          'mov ecx, [esp]',                  { mov ecx, [esp] = new }
          'mov [edx], ecx',                  { publish new }
          'push eax'                         { push arg0 = old }
        ]);
        EmitPushDataAddr(GetOrAllocNodeDynDesc(node));  { push arg1 = desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);
        EmitB($81); EmitB($C4); EmitI32(8);   { add esp, 8 }
        EmitAsm386('pop eax');  { pop eax = new (statement value) }
      end;

    IR_STORE_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if TypeIsFrozenString(tk) then
        begin
          { Frozen inline-string store through a pointer (e.g. PString(p)^ := s):
            copy the length prefix, then rep movsb the `length` chars.

            The GUARD is TypeIsFrozenString and not `tk = tyString`: a
            tyShortString destination is a frozen string too and would otherwise
            fall past this arm into the scalar store below, which drops the
            source ADDRESS into the slot rather than copying the string. A no-op
            for the kinds that reached here before, since tyString satisfies it. }
          valNode := IRB[node];
          memFrozenTk386 := IRFrozenKindOfAddr(IRA[node]);
          srcFrozenTk386 := IRStrTkOf(valNode);
          IREmitNode386(valNode);                     { eax = source string addr }
          EmitAsm386('push eax');  { source }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode386(IRA[node]);                   { eax = dest addr }
          InLValueWrite := savedLValueWrite;
          EmitAsm386([
            'mov edi, eax',
            'pop esi'
          ]);
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { esi = char ordinal -> [len=1][char]. The same sequence the
              IR_STORE_SYM arm above emits for `s := c`: edi/esi already hold
              dest/char here, so the two paths lower one concept identically.
              `mov eax, esi` is not convention -- 32-bit mode has no `sil`. }
            EmitStoreStrLenImm386(1, 7, memFrozenTk386);
            EmitAsm386('mov eax, esi');
            EmitStoreCharAtStrData386(0, 7, memFrozenTk386);
            Exit;
          end;
          if IntToTypeKind(IRTk[valNode]) = tyAnsiString then
          begin
            { Managed source -> frozen dest (r.s := managedStr): esi = handle
              (char pointer), 32-bit length at [esi-8]; nil handle -> empty. }
            EmitAsm386('test esi, esi');
            EmitB($74); pNil386 := CodeLen; EmitB(0); { jz empty }
            EmitAsm386('mov ecx, [esi-8]');  { len }
            EmitClampEcxToStrCap386(Integer(IRIVal[node]));
            EmitStoreStrLen386(1, 7, memFrozenTk386);
            EmitLeaStrData386(7, memFrozenTk386);
            EmitB($F3); EmitB($A4);                   { rep movsb (esi already at chars) }
            EmitB($EB); pDone386 := CodeLen; EmitB(0); { jmp done }
            PatchRel8(pNil386);  { empty: }
            EmitStoreStrLenImm386(0, 7, memFrozenTk386);
            PatchRel8(pDone386); { done: }
            Exit;
          end;
          EmitLoadStrLen386(1, 6, srcFrozenTk386);    { ecx = source length }
          EmitClampEcxToStrCap386(Integer(IRIVal[node])); { truncate to string[N] capacity }
          EmitStoreStrLen386(1, 7, memFrozenTk386);
          EmitLeaStrData386(6, srcFrozenTk386);       { src chars }
          EmitLeaStrData386(7, memFrozenTk386);       { dst chars }
          EmitB($F3); EmitB($A4);                     { rep movsb }
          Exit;
        end;
        if tk = tyAnsiString then
        begin
          { Managed-string assignment: produce the new handle in eax, then
            publish into the slot (store new, release old). i386 calls the
            Pascal helpers directly, with no codegen-side shim or lock — the
            locking lives INSIDE those helpers (PXX_TS_SOFTLOCK), exactly as
            EmitAcquireHeapLock386 above describes. Corrected 2026-08-30: this
            read "threadsafe is x86-64-only", which has been false since
            07fee0844 (2026-07-06). "The call site does not lock" and "the
            target cannot be threadsafe" are different statements and only the
            first is true here.
            bug-a-threadsafe-is-x86-64-only-is-asserted-in-five-places-and-has-been-false-since-july }
          valNode := IRB[node];
          if IRKind[valNode] = IR_CONST_STR then
          begin
            if not EmitStaticLitHandle386(valNode) then
            begin
              sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
              si := InternStr(sVal);
              { PXXStrFromLit(len, src): push len then src (arg0 deepest). }
              EmitB($68); EmitI32(Strs[si].Len);          { push len }
              EmitPushDataAddr(Strs[si].Offset + 8); { push src }
              procIdx := FindProc('PXXStrFromLit');
              if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            end;
          end
          else if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            IREmitNode386(valNode);                     { eax = char code }
            EmitAsm386([
              'push eax',                        { char code }
              'push 1',                          { len }
              'lea eax, [esp+4]',                { ptr to char code }
              'push eax'                         { src }
            ]);
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            EmitAsm386('pop ecx');  { restore stack }
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) then
          begin
            IREmitNode386(valNode);                     { eax = inline string buffer address }
            EmitAsm386('push eax');
            EmitLoadStrLen386(1, 0, IRStrTkOf(valNode));   { ecx = len }
            EmitLeaStrData386(0, IRStrTkOf(valNode));      { eax = chars }
            EmitAsm386([
              'push ecx',                        { len }
              'push eax'                         { src }
            ]);
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);         { add esp, 8 }
            EmitAsm386('pop ecx');
          end
          else
          begin
            IREmitNode386(valNode);                     { eax = source handle }
            { Retain unless the value is already a fresh refcount-1 owner
              (concat result, or a user-function result). }
            if not IRNodeOwnsManagedStr(valNode) then
            begin
              EmitAsm386('push eax');  { arg0 = p }
              procIdx := FindProc('PXXStrIncRef');
              if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
              EmitCallProc(procIdx);
              EmitAsm386('pop eax');  { restore handle }
            end;
          end;
          EmitAsm386('push eax');  { new handle }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode386(IRA[node]);                     { eax = slot address }
          InLValueWrite := savedLValueWrite;
          EmitAsm386([
            'mov edi, eax',
            'mov esi, [edi]',                  { old }
            'mov eax, [esp]',                  { new }
            'mov [edi], eax',
            'mov eax, esi'                     { old }
          ]);
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitAsm386('push eax');  { arg0 = old }
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(4);           { add esp, 4 }
          EmitAsm386('pop eax');  { new, discard }
          Exit;
        end;
        if TypeIsFloat(tk) then
        begin
          IREmitNode386(IRB[node]);                  { value -> xmm0 }
          if not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
            EmitIntToXmm386(0, IntToTypeKind(IRTk[IRB[node]]));   { int -> xmm0 (64-bit/unsigned aware) }
          EmitFloatSpill386;
          IREmitNode386(IRA[node]);                  { address -> eax }
          EmitFloatUnspill386;
          if tk = tyExtended then
          begin
            EmitXmm0ToSt0_386;
            EmitB($DB); EmitB($38);                  { fstp tbyte [eax] }
            Exit;
          end;
          if tk = tySingle then
          begin
            EmitAsm386([
              'cvtsd2ss xmm0, xmm0',
              'movss [eax], xmm0'
            ]);
          end
          else
            begin EmitB($F2); EmitB($0F); EmitB($11); EmitB($00); end;   { movsd [eax], xmm0 }
          Exit;
        end;
        if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyClass) or (tk = tyUnknown)) then
          Error('target i386: store through pointer of this type not yet supported');
        if Is64Bit386(tk) then
        begin
          EmitNode64_386(IRB[node]);                 { value -> edx:eax }
          EmitAsm386([
            'push edx',                        { value hi }
            'push eax'                         { value lo }
          ]);
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode386(IRA[node]);                  { address -> eax }
          InLValueWrite := savedLValueWrite;
          EmitAsm386([
            'pop ecx',                         { value lo }
            'pop edx',                         { value hi }
            'mov [eax], ecx',
            'mov [eax+4], edx'
          ]);
          Exit;
        end;
        { A CONSTANT integer value is the store's immediate: the address goes
          to eax and `mov [eax], imm` stores it, where the general form pushed
          the value, computed the address and popped it into ecx. }
        sz := TypeSlotSize(tk);
        if (IRKind[IRB[node]] = IR_CONST_INT) and
           (not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]]))) and
           (not TypeIsFloat(tk)) and ((sz = 1) or (sz = 2) or (sz = 4)) then
        begin
          if I386PtrDisp(IRA[node], si, pd386, 0) then
          begin
            IREmit386CheckScalarSym(si, 'load');
            EmitB($8B); EmitFrameDisp386($85, Syms[si].Offset);            { mov eax, [ebp+p] }
          end
          else
          begin
            pd386 := 0;
            savedLValueWrite := InLValueWrite;
            InLValueWrite := True;
            cmpAt386 := CodeLen;
            IREmitNode386(IRA[node]);                  { address -> eax }
            InLValueWrite := savedLValueWrite;
            { a frame address: `mov [ebp+off], imm`, the lea gone }
            if (node = I386StmtNode) and I386FrameLeaSince(cmpAt386, j) then
            begin
              CodeLen := cmpAt386;
              imm386 := IRIVal[IRB[node]];
              if sz = 1 then begin EmitB($C6); EmitFrameDisp386($85, j); EmitB(Byte(imm386 and $FF)); end
              else if sz = 2 then
              begin
                EmitB($66); EmitB($C7); EmitFrameDisp386($85, j);
                EmitB(Byte(imm386 and $FF)); EmitB(Byte((imm386 shr 8) and $FF));
              end
              else begin EmitB($C7); EmitFrameDisp386($85, j); EmitI32(Integer(imm386 and $FFFFFFFF)); end;
              Exit;
            end;
          end;
          imm386 := IRIVal[IRB[node]];
          { ...and to a fixed address, the address is the operand:
            `mov [sym+k], imm` (C6/C7 05), the mov eax gone }
          if (pd386 = 0) and (node = I386StmtNode) and I386AbsAddrJustEmitted(IRA[node]) then
          begin
            cgv386 := I386SbRead32(CodeLen - 4);
            cgf386 := GlobFixCount - 1;
            CodeLen := CodeLen - 5;
            if sz = 2 then EmitB($66);
            if sz = 1 then EmitB($C6) else EmitB($C7);
            EmitB($05);
            GlobFix[cgf386].CodePos := CodeLen;
            EmitI32(cgv386);
            if sz = 1 then EmitB(Byte(imm386 and $FF))
            else if sz = 2 then begin EmitB(Byte(imm386 and $FF)); EmitB(Byte((imm386 shr 8) and $FF)); end
            else EmitI32(Integer(imm386 and $FFFFFFFF));
            Exit;
          end;
          if sz = 1 then
            begin EmitB($C6); I386EmitRegDisp(0, 0, pd386); EmitB(Byte(imm386 and $FF)); end   { mov byte [eax+d], imm8 }
          else if sz = 2 then
            begin EmitB($66); EmitB($C7); I386EmitRegDisp(0, 0, pd386);
                  EmitB(Byte(imm386 and $FF)); EmitB(Byte((imm386 shr 8) and $FF)); end { mov word [eax+d], imm16 }
          else
            begin EmitB($C7); I386EmitRegDisp(0, 0, pd386); EmitI32(Integer(imm386 and $FFFFFFFF)); end; { mov dword [eax+d], imm32 }
          Exit;
        end;
        IREmitNode386(IRB[node]);                    { value -> eax (or xmm0 if float) }
        { C double->int: a float RHS (in xmm0) into an integer field/element
          truncates (cvttsd2si) before the store. Mirrors IR_STORE_SYM. }
        if CProgramMode and TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
          begin EmitB($F2); EmitB($0F); EmitB($2C); EmitB($C0); end;   { cvttsd2si eax, xmm0 }
        { a statement storing through a pointer local or parameter:
          `mov ecx, [ebp+p]; mov [ecx], eax` (5), where the value was pushed,
          the pointer loaded and the value popped (7). Not as a value: eax
          and ecx then hold the other two. }
        sz := TypeSlotSize(tk);
        if (node = I386StmtNode) and ((sz = 1) or (sz = 2) or (sz = 4)) and (not TypeIsFloat(tk)) and
           I386PtrDisp(IRA[node], si, pd386, 0) then
        begin
          { ...and through a field or a constant index of one: [ecx+disp] }
          IREmit386CheckScalarSym(si, 'load');
          EmitB($8B); EmitFrameDisp386($8D, Syms[si].Offset);              { mov ecx, [ebp+p] }
          if sz = 1 then EmitB($88)                                         { mov [ecx+d], al }
          else if sz = 2 then begin EmitB($66); EmitB($89); end             { mov [ecx+d], ax }
          else EmitB($89);                                                  { mov [ecx+d], eax }
          I386EmitRegDisp(0, 1, pd386);
          Exit;
        end;
        EmitAsm386('push eax');
        savedLValueWrite := InLValueWrite;
        InLValueWrite := True;
        cmpAt386 := CodeLen;
        IREmitNode386(IRA[node]);                    { address -> eax }
        InLValueWrite := savedLValueWrite;
        { a statement storing to a frame address: `mov [ebp+off], eax`, the
          push, the lea and the pop gone }
        if (node = I386StmtNode) and ((sz = 1) or (sz = 2) or (sz = 4)) and (not TypeIsFloat(tk)) and
           (cmpAt386 >= 1) and (Code[cmpAt386 - 1] = $50) and I386FrameLeaSince(cmpAt386, j) then
        begin
          CodeLen := cmpAt386 - 1;
          if sz = 1 then EmitB($88)
          else if sz = 2 then begin EmitB($66); EmitB($89); end
          else EmitB($89);
          EmitFrameDisp386($85, j);
          Exit;
        end;
        { a statement storing to a fixed address (a global's field, a
          constant element): `mov [sym+k], eax` (A2/A3), the value still in
          eax, where push, mov eax and pop came before the store }
        if (node = I386StmtNode) and ((sz = 1) or (sz = 2) or (sz = 4)) and (not TypeIsFloat(tk)) and
           (CodeLen >= 6) and (Code[CodeLen - 6] = $50) and I386AbsAddrJustEmitted(IRA[node]) then
        begin
          cgv386 := I386SbRead32(CodeLen - 4);
          cgf386 := GlobFixCount - 1;
          CodeLen := CodeLen - 6;
          if sz = 2 then EmitB($66);
          X386InstrStart := CodeLen;
          if sz = 1 then EmitB($A2) else EmitB($A3);
          GlobFix[cgf386].CodePos := CodeLen;
          EmitI32(cgv386);
          Exit;
        end;
        EmitAsm386('pop ecx');  { value }
        sz := TypeSlotSize(tk);
        if sz = 1 then begin EmitB($88); EmitB($08); end       { mov [eax], cl }
        else if sz = 2 then begin EmitB($66); EmitB($89); EmitB($08); end { mov [eax], cx }
        else begin EmitB($89); EmitB($08); end;                { mov [eax], ecx }
      end;

    IR_COPY_REC:
      begin
        { rep movsb IRIVal bytes from src (IRB) to dest (IRA). }
        IREmitNode386(IRB[node]);                    { eax = source }
        EmitAsm386('push eax');
        IREmitNode386(IRA[node]);                    { eax = dest }
        EmitAsm386([
          'mov edi, eax',
          'pop esi',                         { src }
          'mov ecx, %', IRIVal[node]         { mov ecx, count }
        ]);
        EmitB($F3); EmitB($A4);                      { rep movsb }
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC-correct whole-record copy: retain src's managed fields, release
          dest's old ones (via the layout-RTTI helpers), then bulk-copy.
          Locking is inside the Pascal helpers on i386 (PXX_TS_SOFTLOCK), not
          at this call site — see EmitAcquireHeapLock386. Corrected 2026-08-30:
          this read "Threadsafe locking is x86-64-only; i386 runs
          single-threaded", and the second clause is the dangerous half: it is
          the premise a reader would carry into writing a hand-emitted i386 arm,
          and a hand-emitted arm is precisely where the softlock does NOT reach,
          because the softlock lives in the helpers such an arm would replace.
          bug-a-threadsafe-is-x86-64-only-is-asserted-in-five-places-and-has-been-false-since-july }
        IREmitNode386(IRB[node]);                    { eax = src }
        EmitAsm386('push eax');  { push src  ([esp+4]) }
        IREmitNode386(IRA[node]);                    { eax = dest }
        EmitAsm386('push eax');  { push dest ([esp]) }
        { COM interface members: their own pass, source retained before the
          destination is released so `a := a` nets zero.
          bug-a-a-record-copy-does-not-retain-an-interface-field }
        if RecordHasComIntfFields(IRC[node]) then
        begin
          procIdx := FindProc('PXXRecordRetainIntf');
          if procIdx >= 0 then
          begin
            EmitAsm386('mov eax, [esp+4]');  { src }
            EmitB($50);
            EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
          end;
          procIdx := FindProc('PXXRecordReleaseIntf');
          if procIdx >= 0 then
          begin
            EmitAsm386('mov eax, [esp]');  { dest }
            EmitB($50);
            EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
          end;
        end;
        procIdx := FindProc('PXXRecordRetain');
        if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');
        EmitAsm386([
          'mov eax, [esp+4]',                { src }
          'push eax'                         { arg0 recAddr }
        ]);
        EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE))); { push desc }
        EmitCallProc(procIdx);
        EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
        procIdx := FindProc('PXXRecordRelease');
        if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
        EmitAsm386([
          'mov eax, [esp]',                  { dest }
          'push eax'                         { arg0 recAddr }
        ]);
        EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE))); { push desc }
        EmitCallProc(procIdx);
        EmitB($81); EmitB($C4); EmitI32(8);          { add esp, 8 }
        EmitAsm386([
          'pop edi',                         { dest }
          'pop esi',                         { src }
          'mov ecx, %', IRIVal[node]         { mov ecx, count }
        ]);
        EmitB($F3); EmitB($A4);                      { rep movsb }
      end;

    IR_DEFAULT_MEM:
      begin
        IREmitNode386(IRA[node]);                    { eax = destination }
        if (IRC[node] >= 0) and RecordHasManagedFields(IRC[node]) then
        begin
          EmitAsm386('push eax');  { push dest }
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitAsm386([
            'mov eax, [esp]',                  { dest }
            'push eax'                         { arg0 }
          ]);
          EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE))); { push desc }
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(8);        { add esp, 8 }
          EmitAsm386('pop edi');  { dest }
        end
        else
          begin EmitB($89); EmitB($C7); end;         { mov edi, eax }
        EmitAsm386([
          'xor eax, eax',
          'mov ecx, %', IRIVal[node]         { mov ecx, count }
        ]);
        EmitB($F3); EmitB($AA);                      { rep stosb }
      end;

    IR_CLASSREF:
      begin EmitB($B8); EmitDataRef(-(CLASSREF_DATAREF_BASE + IRA[node])); end; { mov eax, class RTTI blob addr }

    IR_VMTADDR:
      begin EmitB($B8); EmitDataRef(UClsVMTOffset[IRA[node]]); end; { mov eax, class VMT addr (is/as identity) }

    IR_SET_LIT:
      begin EmitB($B8); EmitDataRef(IRIVal[node]); end;   { mov eax, set-literal blob addr }

    IR_SET_COPY:
      begin
        { Copy the full 32-byte set from src (IRB) to dest (IRA). }
        IREmitNode386(IRB[node]);                    { eax = source addr }
        EmitAsm386('push eax');  { push src }
        IREmitNode386(IRA[node]);                    { eax = dest addr }
        EmitAsm386([
          'mov edi, eax',
          'pop esi',
          'mov ecx, 32'
        ]);
        EmitB($F3); EmitB($A4);                      { rep movsb }
      end;

    IR_SET_BINOP:
      begin
        { Set +/-/* over 32 bytes = 8 dwords, into the BSS scratch (IRIVal).
          eax holds [lhs+i], ecx holds [rhs+i]; result -> [scratch+i]. }
        IREmitNode386(IRA[node]);                    { lhs addr }
        EmitAsm386('push eax');  { push lhs }
        IREmitNode386(IRB[node]);                    { eax = rhs addr }
        EmitAsm386([
          'mov esi, eax',                    { rhs }
          'pop edx'                          { lhs }
        ]);
        EmitB($BF); EmitGlobRef(IRIVal[node]);       { mov edi, scratch }
        for i := 0 to 7 do
        begin
          EmitB($8B); EmitB($42); EmitB(i * 4);      { mov eax, [edx+i*4] (lhs) }
          EmitB($8B); EmitB($4E); EmitB(i * 4);      { mov ecx, [esi+i*4] (rhs) }
          if IntToTokenKind(IRC[node]) = tkMinus then
          begin
            EmitAsm386([
              'not ecx',
              'and eax, ecx'
            ]);
          end
          else if IntToTokenKind(IRC[node]) = tkPlus then
            begin EmitB($09); EmitB($C8); end        { or eax, ecx }
          else if IntToTokenKind(IRC[node]) = tkStar then
            begin EmitB($21); EmitB($C8); end        { and eax, ecx }
          else if IntToTokenKind(IRC[node]) = tkSymDiff then
            begin EmitB($31); EmitB($C8); end;       { xor eax, ecx  (`><`) }
          EmitB($89); EmitB($47); EmitB(i * 4);      { mov [edi+i*4], eax }
        end;
        EmitB($B8); EmitGlobRef(IRIVal[node]);       { mov eax, scratch (result addr) }
      end;

    IR_SET_CMP:
      begin
        { Compare two 32-byte sets (8 dwords). ebx accumulates subset
          violations, edx accumulates differences (any set bit => unequal). }
        EmitAsm386('push ebx');
        IREmitNode386(IRA[node]);                    { lhs addr }
        EmitAsm386('push eax');  { push lhs }
        IREmitNode386(IRB[node]);                    { eax = rhs addr }
        EmitAsm386([
          'mov esi, eax',                    { rhs }
          'pop edi',                         { lhs }
          'xor ebx, ebx',                    { violations }
          'xor edx, edx'                     { differences }
        ]);
        for i := 0 to 7 do
        begin
          EmitB($8B); EmitB($47); EmitB(i * 4);      { mov eax, [edi+i*4] (lhs) }
          EmitB($8B); EmitB($4E); EmitB(i * 4);      { mov ecx, [esi+i*4] (rhs) }
          { differences: edx |= (lhs xor rhs) — preserve the lhs dword in eax }
          EmitAsm386([
            'push eax',                        { save lhs dword }
            'xor eax, ecx',
            'or edx, eax',
            'pop eax'                          { lhs dword }
          ]);
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            { lhs subset of rhs: lhs and not rhs must be 0 }
            EmitAsm386([
              'not ecx',
              'and eax, ecx',
              'or ebx, eax'
            ]);
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            { rhs subset of lhs: rhs and not lhs must be 0 }
            EmitAsm386([
              'not eax',
              'and ecx, eax',
              'or ebx, ecx'
            ]);
          end;
        end;
        { Build the Boolean result in eax from edx (differences) / ebx (viol). }
        if IRC[node] = Ord(tkEq) then
        begin
          EmitAsm386([
            'test edx, edx',
            'sete al'
          ]);
        end
        else if IRC[node] = Ord(tkNeq) then
        begin
          EmitAsm386([
            'test edx, edx',
            'setne al'
          ]);
        end
        else if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkGe)) then
        begin
          EmitAsm386([
            'test ebx, ebx',
            'sete al'                          { subset/superset }
          ]);
        end
        else { tkLt / tkGt: proper subset = subset AND unequal }
        begin
          EmitAsm386([
            'test ebx, ebx',
            'sete al',
            'test edx, edx',
            'setne cl',
            'and al, cl'
          ]);
        end;
        EmitAsm386([
          'movzx eax, al',
          'pop ebx'
        ]);
      end;

    IR_RTTI_REG:
      begin EmitB($B8); EmitDataRef(-100); end;   { mov eax, RTTI-registry addr }

    IR_RESOURCES:
      begin EmitB($B8); EmitDataRef(-101); end;   { mov eax, resource-table addr }

    IR_SYSCALL:
      begin
        { Raw syscall (int 0x80): args (nr, a0..a5) pushed left-to-right,
          then loaded into eax, ebx, ecx, edx, esi, edi, ebp from the stack.
          ebp doubles as the frame pointer, so a full 6-arg syscall saves and
          restores it around the trap. Result stays in eax. }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNode386(IRA[argNode]);
          EmitAsm386('push eax');
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        base := 0;
        if nArgs = 7 then
        begin
          EmitAsm386('push ebp');  { save frame ptr }
          base := 4;
        end;
        for i := 0 to nArgs - 1 do
        begin
          j := 0;                                    { eax }
          if i = 1 then j := 3                       { ebx }
          else if i = 2 then j := 1                  { ecx }
          else if i = 3 then j := 2                  { edx }
          else if i = 4 then j := 6                  { esi }
          else if i = 5 then j := 7                  { edi }
          else if i = 6 then j := 5;                 { ebp }
          EmitB($8B); EmitB($44 + (j shl 3)); EmitB($24);
          EmitB(base + (nArgs - 1 - i) * 4);         { mov reg, [esp+disp8] }
        end;
        EmitAsm386('int 128');
        if nArgs = 7 then
          EmitAsm386('pop ebp');  { restore frame ptr }
        if nArgs > 0 then
        begin
          EmitB($81); EmitB($C4); EmitI32(nArgs * 4); { add esp, nArgs*4 }
        end;
        { i386 syscalls return a 32-bit value in eax. When the result is
          consumed as Int64/UInt64 (e.g. __pxxrawsyscall -> Int64), the edx:eax
          pair must be a valid 64-bit value matching x86-64 semantics: kernel
          error returns (-4095..-1, i.e. unsigned > 0xFFFFF000) sign-extend to a
          negative Int64; everything else (including high mmap addresses with
          bit31 set) zero-extends to a positive value. edx is dead after the
          trap, so this is unconditional (harmless for 32-bit consumers). }
        EmitB($3D); EmitI32(Integer($FFFFF000));    { cmp eax, 0xFFFFF000 }
        EmitAsm386([
          'ja short .err',                    { unsigned: error range }
          'xor edx, edx',                     { zero-extend }
          'jmp short .done',
          '.err:',
          'cdq',                              { sign-extend }
          'nop',                              { never executed: the jmp lands past it }
          '.done:'
        ]);
      end;

    IR_NEG:
      begin
        { A 64-bit NEG over a still-32-bit OPERAND must widen first: the node's
          type says Int64 but the operand may be a plain 32-bit load, and the
          `neg eax / adc edx,0 / neg edx` sequence below would fold whatever was
          left in edx into the result. `Abs(e)` on an Integer inlines to exactly
          this (if e < 0 then -e else e, typed Int64).
          bug-a-i386-int64-arg-high-half-uninitialized }
        if Is64Bit386(IntToTypeKind(IRTk[node])) then
          EmitNode64_386(IRA[node])
        else
          IREmitNode386(IRA[node]);
        if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          { flip the sign bit: xmm0 ^= 0x8000000000000000 }
          EmitB($68); EmitI32(Integer($80000000));   { push hi }
          EmitAsm386([
            'push 0',                          { lo }
            'movsd xmm1, [esp]',
            'add esp, 8',
            'xorpd xmm0, xmm1'
          ]);
        end
        else if Is64Bit386(IntToTypeKind(IRTk[node])) then
        begin
          { negate edx:eax: neg eax; adc edx,0; neg edx }
          EmitAsm386([
            'neg eax',
            'adc edx, 0',
            'neg edx'
          ]);
        end
        else
          begin EmitB($F7); EmitB($D8); end;         { neg eax }
      end;

    IR_NOT:
      begin
        { Same widening rule as IR_NEG: `not edx` over a stale edx would invent
          the high half out of leftovers. }
        if Is64Bit386(IntToTypeKind(IRTk[node])) then
          EmitNode64_386(IRA[node])
        else
          IREmitNode386(IRA[node]);
        if Is64Bit386(IntToTypeKind(IRTk[node])) then
        begin
          EmitAsm386([
            'not eax',
            'not edx'
          ]);
        end
        else if TypeIsOrdinal(IntToTypeKind(IRTk[node])) and
           (IntToTypeKind(IRTk[node]) <> tyBoolean) then
        begin
          EmitAsm386('not eax');
        end
        else
        begin
          EmitAsm386('xor eax, 1');
        end;
      end;

    IR_WRITE:
      begin
        valNode := IRA[node];
        wid := IRB[node];
        if IRKind[valNode] = IR_CONST_STR then
        begin
          sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
          si := InternStr(sVal);
          if (wid > 0) and (wid > Strs[si].Len) then
          begin
            EnsureSpaces;
            EmitB($B8); EmitI32(4);
            EmitB($BB); EmitI32(CurWriteFd);
            EmitB($B9); EmitDataRef(SpacesOffset);
            EmitB($BA); EmitI32(wid - Strs[si].Len);
            EmitInt80;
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
            IREmitNode386(valNode);
            EmitWriteCStr386;
          end
          else if tk = tyVariant then
          begin
            EmitLoadVariantAddr386(valNode);             { eax = slot addr }
            EmitAsm386('push eax');  { arg0 = v }
            procIdx := FindProc(WriteVariantHelperName);
            if procIdx < 0 then Error('compiler error: ' + WriteVariantHelperName + ' not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(4);          { add esp, 4 }
          end
          else if TypeIsFloat(tk) then
          begin
            IREmitNode386(valNode);                      { value -> xmm0 }
            j := IRC[node];                              { decimals }
            if j = -2 then EmitFloatCallWriter386('PXXWriteFloatNat', 0, 0, False)
            else if j >= 0 then EmitFloatCallWriter386('PXXWriteFloatFixed', j, wid, True)
            else
            begin
              SciFormatFor(wid, Ord(tk), scFrac, scExp);
              EmitFloatCallWriter386('PXXWriteFloatSci', scFrac, scExp, True);
            end;
          end
          else if tk = tyChar then
          begin
            IREmitNode386(valNode);
            if wid > 1 then
            begin
              EnsureSpaces;
              EmitB($50);
              EmitB($B8); EmitI32(4);
              EmitB($BB); EmitI32(CurWriteFd);
              EmitB($B9); EmitDataRef(SpacesOffset);
              EmitB($BA); EmitI32(wid - 1);
              EmitInt80;
              EmitB($58);
            end;
            EmitwriteChar386;
          end
          else if Is64Bit386(tk) then
          begin
            { 64-bit decimal. Field-width padding for 64-bit values is not yet
              wired; emit the plain form.

              EmitNode64_386, not IREmitNode386: `tk` is the WRITE node's type,
              but the VALUE node may still be 32-bit — `writeln(F64(e))` with an
              Int64-returning F64 inlined down to a bare 32-bit load is exactly
              that shape. IREmitNode386 would leave edx holding whatever the
              previous code left there and print `value | garbage shl 32`,
              silently, with the garbage moving as surrounding code changed.
              EmitNode64_386 widens from the VALUE's own type (cdq / xor edx),
              which is what the call-argument paths already do.
              bug-a-i386-int64-arg-high-half-uninitialized }
            EmitNode64_386(valNode);                 { value -> edx:eax }
            if wid > 0 then
            begin
              { A FIELD WIDTH on a 64-bit value — see the arm32 twin. The
                inline writers take no width, so it was silently dropped and
                `WriteLn(anInt64:12)` printed unpadded, while a 32-bit Integer
                with the same width padded correctly in the same statement.
                builtinheap's PXXWriteDecW does the padding and is INT_MIN-safe;
                riscv32 has routed every width write through it all along.
                Args push left-to-right, a 64-bit one as hi then lo.
                bug-a-32bit-targets-ignore-the-field-width-writing-an-int64 }
              EmitAsm386([
                'push edx',                        { hi }
                'push eax'                         { lo }
              ]);
              if tk = tyUInt64 then begin EmitB($68); EmitI32(1); end
              else begin EmitB($68); EmitI32(0); end;   { push uns }
              EmitB($68); EmitI32(wid);              { push width }
              procIdx := FindProc('PXXWriteDecW');
              if procIdx < 0 then Error('compiler error: PXXWriteDecW not found');
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(16);   { add esp, 16 }
            end
            else if tk = tyUInt64 then EmitwriteUInt64_386
            else EmitwriteInt64_386;
          end
          else if TypeIsOrdinal(tk) or (tk = tyUnknown) then
          begin
            IREmitNode386(valNode);
            if (tk <> tyUnknown) and not TypeSigned(tk) then
            begin
              if wid > 0 then EmitwriteUIntW386(wid) else EmitwriteUInt386;
            end
            else
            begin
              if wid > 0 then EmitwriteIntW386(wid) else EmitwriteInt386;
            end;
          end
          else if tk = tyAnsiString then
          begin
            if wid > 0 then
            begin
              { A field width is a MINIMUM and the pad is max(0, wid - len) --
                RUNTIME, because the length is. PXXWriteStrMW owns that rule,
                is nil-safe, and riscv32 and wasm32 already call it, so this
                arm calls it too rather than growing a second copy of the
                arithmetic. It had NO copy: the width was dropped outright
                while the string-LITERAL arm above honoured it.
                bug-a-three-backends-drop-the-field-width-on-a-string-variable }
              IREmitNode386(valNode);                    { eax = handle }
              EmitAsm386([
                'push eax',                        { preserve }
                'push eax'                         { arg0 = p }
              ]);
              EmitB($68); EmitI32(wid);                  { push wid (arg1) }
              procIdx := FindProc('PXXWriteStrMW');
              if procIdx < 0 then Error('compiler error: PXXWriteStrMW not found');
              EmitCallProc(procIdx);
              EmitAsm386([
                'add esp, 8',
                'pop eax'                          { handle }
              ]);
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
              begin
                EmitAsm386('push eax');  { arg0 }
                procIdx := FindProc('PXXStrDecRef');
                if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
                EmitCallProc(procIdx);
                EmitB($81); EmitB($C4); EmitI32(4);      { add esp, 4 }
              end;
            end
            else
            begin
              { write(1, data, [data-8]); nil handle -> skip. len is the low
                dword of the 8-byte length header. }
              IREmitNode386(valNode);                      { eax = handle }
              EmitAsm386('test eax, eax');
              EmitB($74); j := CodeLen; EmitB(0);          { jz done }
              EmitAsm386([
                'push eax',                        { preserve }
                'mov edx, [eax-8]',                { len }
                'mov ecx, eax',                    { buf }
                'mov ebx, %', CurWriteFd,          { mov ebx, fd }
                'mov eax, 4',                      { write }
                'int 128',
                'pop eax'                          { handle }
              ]);
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
              begin
                EmitAsm386('push eax');  { arg0 }
                procIdx := FindProc('PXXStrDecRef');
                if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
                EmitCallProc(procIdx);
                EmitB($81); EmitB($C4); EmitI32(4);        { add esp, 4 }
              end;
              PatchRel8(j);          { patch jz done }
            end;
          end
          else if TypeIsFrozenString(tk) then
          begin
            { TypeIsFrozenString, not `tk = tyString`: the six other backends
              already spell it this way and i386 was the last `= tyString` in an
              IR_WRITE arm. A frozen operand is tagged tyString only when the
              walker had a symbol to normalise through StrValTk; a RECORD FIELD
              load keeps its storage kind, so `WriteLn(r.f)` for
              `r.f: string[10]` arrived as tyShortString, matched no arm and hit
              the catch-all Error below -- an honest refusal of an operand every
              other target writes. `WriteLn(s)` for a bare `var s: string[10]`
              was correct beside it in the same program, which is why a
              variable-only suite saw nothing.
              bug-a-i386-refuses-a-frozen-record-field-write-under-the-byte-prefix-mode }
            if wid > 0 then
            begin
              { Frozen spelling of the same rule -- see the tyAnsiString arm.
                The runtime helper reads the prefix ITSELF, so the WIDTH picks
                which helper rather than changing the call: PXXWriteFrozenBW is
                the one-byte sibling. Both live in builtinheap.pas and both
                survive phase 4, because bare `string` keeps its machine word.

                THIS IS THE ARM A WIDTH-0 SUITE CANNOT REACH. The pad is
                max(0, wid - len), a RUNTIME quantity, so the helper is what
                reads the prefix -- and i386 only calls it when wid > 0 (the
                `if wid > 0` above), so every field-width-0 test skips it
                entirely. aarch64 was certified complete with this arm broken
                for exactly that reason. The acceptance rows carry a nonzero
                width deliberately. }
              IREmitNode386(valNode);                    { eax = address }
              EmitAsm386('push eax');  { arg0 = p }
              EmitB($68); EmitI32(wid);                  { push wid (arg1) }
              if FrozenStrPrefixSize(IRStrTkOf(valNode)) = 1 then
                procIdx := FindProc('PXXWriteFrozenBW')
              else
                procIdx := FindProc('PXXWriteFrozenW');
              if procIdx < 0 then Error('compiler error: PXXWriteFrozen[B]W not found');
              EmitCallProc(procIdx);
              EmitAsm386('add esp, 8');
            end
            else
            begin
              { String-valued expression (address of a [len][chars] struct in eax).
                THIS is the width-0 write arm -- the one a field-width suite
                never reaches, and the one that was still reading a wide prefix
                after every other site was converted. }
              IREmitNode386(valNode);                      { eax = address }
              EmitAsm386('mov ecx, eax');
              EmitLeaStrData386(1, IRStrTkOf(valNode));    { ecx = chars }
              EmitLoadStrLen386(2, 0, IRStrTkOf(valNode)); { edx = len }
              EmitAsm386([
                'mov ebx, %', CurWriteFd,          { mov ebx, fd }
                'mov eax, 4',                      { write }
                'int 128'
              ]);
            end;
          end
          else
            Error('target i386: write of this operand not yet supported');
        end;
      end;

    IR_WRITELN:
      EmitwriteSyscall(NEWLINE_OFFSET, 1);

    IR_TERMINATE:
      begin
        { Exit / Halt. Mirrors x86-64: Halt(n) = exit syscall with code;
          Exit inside a proc = inline epilogue (target-dispatched). }
        if IRIVal[node] = AN_HALT then
        begin
          if IRA[node] <> -1 then
          begin
            IREmitNode386(IRA[node]);                { eax = the exit code }
            EmitExitReg;
          end
          else
            EmitExit(0);
        end
        else
        begin
          { C, -O1 and up: a second return in the same body jumps back to the
            first one's epilogue instead of writing its own (the callee-saved
            reloads, the result reload, leave, ret: 14 bytes or more, where
            the jump is 2 or 5). The value is already in the Result slot,
            which that epilogue reads, and `leave` drops whatever the stack
            held. I386EpiAt is reset at the start of every
            IREmitMachineCode386, so the target is in this code buffer. }
          if (CurProc >= 0) and CProgramMode and (OptLevel >= 1) and
             (I386EpiProc = CurProc) and (I386EpiAt >= 0) then
          begin
            { the shared epilogue dropped its result load: this return brings
              the result in eax itself, unless it has just stored it }
            if (I386EpiEaxOff <> MaxInt) and
               not ((I386StoreEnd = CodeLen) and (I386StoreOff = I386EpiEaxOff) and (I386StoreW = 4)) then
              begin EmitB($8B); EmitFrameDisp386($85, I386EpiEaxOff); end    { mov eax, [ebp+result] }
            else if I386EpiEaxOff <> MaxInt then
            begin
              { the result just stored, and the epilogue takes it in eax: no
                one reads the slot on this path, which leaves right here }
              epDrop386 := I386ResultStoreStart(Procs[CurProc].RetSymIdx);
              if epDrop386 >= 0 then
              begin
                CodeLen := epDrop386;
                I386StoreEnd := -1;
              end;
            end;
            if I386EpiAt - (CodeLen + 2) >= -128 then
              begin EmitB($EB); EmitB((I386EpiAt - (CodeLen + 1)) and $FF); end   { jmp rel8 }
            else
              begin EmitB($E9); EmitI32(I386EpiAt - (CodeLen + 4)); end;      { jmp rel32 }
          end
          else if CurProc >= 0 then
          begin
            I386EpiProc := CurProc;
            I386EpiAt := CodeLen;
            { The result load that begins the epilogue may be dropped after a
              store of the result (EmitFrameDisp386): later returns jump here,
              so the entry then expects eax = the result, and each of them
              loads it first unless it has just stored it. }
            j := I386FoldHits;
            I386EpiEaxOff := MaxInt;
            if (I386StoreEnd = CodeLen) and (I386StoreW = 4) then hi := I386StoreOff else hi := MaxInt;
            epDrop386 := I386ResultStoreStart(Procs[CurProc].RetSymIdx);
            epFix386 := FixCount + GlobFixCount + CallFixCount + CodeRefCount + DynCallCount +
                      ProcAddrFixCount + LabelAddrFixCount + DataRelFixCount +
                      LibcSyscallCallCount + IramCallFixCount;
            epCs386 := I386CsRecCount;
            EmitProcEpilog(Procs[CurProc].RetSymIdx);
            if (I386FoldHits <> j) and (hi <> MaxInt) then I386EpiEaxOff := hi;
            { The fold took the epilogue's result load, which began at its
              entry: the store in front of it is then read by nobody (later
              returns bring eax, or store and load the slot themselves). The
              epilogue moves down over it -- only when it recorded nothing
              but the callee-saved positions, which move with it. }
            if (epDrop386 >= 0) and (I386EpiEaxOff <> MaxInt) and
               (epFix386 = FixCount + GlobFixCount + CallFixCount + CodeRefCount + DynCallCount +
                         ProcAddrFixCount + LabelAddrFixCount + DataRelFixCount +
                         LibcSyscallCallCount + IramCallFixCount) then
            begin
              epK386 := I386EpiAt - epDrop386;
              for epQ386 := I386EpiAt to CodeLen - 1 do Code[epQ386 - epK386] := Code[epQ386];
              CodeLen := CodeLen - epK386;
              I386EpiAt := epDrop386;
              for epQ386 := epCs386 to I386CsRecCount - 1 do
                if I386CsRecPos[epQ386] >= epDrop386 + epK386 then I386CsRecPos[epQ386] := I386CsRecPos[epQ386] - epK386;
            end;
          end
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
          { ARC-correct 16-byte variant-to-variant copy (retain before
            release makes self-assignment safe). }
          EmitLoadVariantAddr386(IRB[node]);         { eax = src addr }
          EmitVarHelperCall386('PXXVarRetain');
          EmitAsm386('push eax');  { push src addr }
          IREmitNode386(IRA[node]);                  { eax = dest addr }
          { ReleasePayload, not Clear: Clear zeroes the 16 slot bytes, and
            when src and dest alias that wipes what the copy below is about to
            read — `v := v` came back Empty.
            bug-a-a-variant-assigned-to-itself-becomes-empty }
          EmitVarHelperCall386('PXXVarReleasePayload');
          EmitAsm386([
            'mov edi, eax',
            'pop esi',                         { src }
            'mov ecx, 16'
          ]);
          EmitB($F3); EmitB($A4);                    { rep movsb }
        end
        else
        begin
          j := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer — defs.inc's
            VT_CALLABLE_TAG; the x86-64 arm carries the full note. }
          if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
          { A LITERAL boxes as its static handle, as on x86-64
            (EmitStaticLitHandle) and arm32/riscv32 -- this arm was the one
            i386 site still copying it: `v := 'lit'` allocated once per store
            here and never on the other four targets, measured 2026-10-03
            (bug-a-i386-arm32-and-riscv32-leak-more-than-x86-64-in-the-same-
            variant-string-shapes). No retain: see EmitStaticLitHandle386. }
          if (tk = tyString) and EmitStaticLitHandle386(IRB[node]) then
            EmitB($50)                               { push payload }
          else if tk = tyString then
          begin
            IREmitNode386(IRB[node]);                { eax = inline string buffer }
            EmitAsm386('push eax');
            EmitLoadStrLen386(1, 0, IRStrTkOf(IRB[node]));   { ecx = len }
            EmitLeaStrData386(0, IRStrTkOf(IRB[node]));      { eax = chars }
            EmitAsm386([
              'push ecx',                        { len }
              'push eax'                         { src }
            ]);
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);                        { eax = new AnsiString }
            EmitB($81); EmitB($C4); EmitI32(8);      { add esp, 8 }
            EmitAsm386([
              'pop ecx',                         { drop buffer }
              'push eax'                         { push payload }
            ]);
          end
          else if tk = tyAnsiString then
          begin
            IREmitNode386(IRB[node]);                { eax = handle }
            { A CALL result / concat BINOP is already OWNED (+1) — retaining
              again leaked one handle per boxed call result (mirrors the
              x86-64 fix; bug-a-runtime-variant-heap-grows-unbounded). This
              was a hand-rolled copy listing direct IR_CALL only, so a boxed
              VIRTUAL or INDIRECT call result still leaked here after that
              fix; it asks the shared predicate now. }
            if not IRNodeOwnsManagedStr(IRB[node]) then
            begin
              EmitAsm386('push eax');  { arg0 }
              procIdx := FindProc('PXXStrIncRef');
              if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
              EmitCallProc(procIdx);
              EmitAsm386('pop eax');
            end;
            EmitAsm386('push eax');  { push payload }
          end
          else if tk = tyClass then
          begin
            IREmitNode386(IRB[node]);                { eax = instance pointer }
            { the slot takes its own reference; PXXObjRetain no-ops on an
              instance that carries no refcount header. NOT when the source
              already owns its +1 — a call result, or a NilPy construction
              arriving as a load of its conduit temp: this arm retained
              unconditionally and leaked one object per such store. Same
              predicate as x86-64's; see IRNodeOwnsManagedObj. }
            if not IRNodeOwnsManagedObj(IRB[node]) then
            begin
              EmitAsm386('push eax');  { arg0 }
              procIdx := FindProc('PXXObjRetain');
              if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
              EmitCallProc(procIdx);
              EmitAsm386('pop eax');
            end;
            EmitAsm386('push eax');  { push payload }
          end
          else
          begin
            { An Int64 payload must reach the slot WHOLE: EmitNode64_386 is the
              one routine that guarantees the full value in edx:eax (widening a
              narrow source in place), and the pair is pushed hi-then-lo so the
              8 bytes at [esp] are the payload in little-endian order, exactly
              as the float spill leaves them.
              bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32 }
            if TypeIsFloat(tk) then
            begin
              IREmitNode386(IRB[node]);              { double -> xmm0 }
              EmitFloatSpill386;                     { 8-byte payload on the stack }
            end
            else if Is64Bit386(tk) then
            begin
              EmitNode64_386(IRB[node]);             { full value -> edx:eax }
              EmitAsm386([
                'push edx',                        { hi }
                'push eax'                         { lo }
              ]);
            end
            else
            begin
              IREmitNode386(IRB[node]);              { scalar -> eax }
              EmitAsm386('push eax');  { push payload }
            end;
          end;
          IREmitNode386(IRA[node]);                  { eax = dest addr }
          EmitVariantFill386(j, tk);
        end;
      end;

    IR_VAR_BOX:
      begin
        { Box a scalar into a temp variant (IRA = temp addr); addr -> eax. }
        tk := IntToTypeKind(IRC[node]);
        j := VariantTagForTk(tk, 'Variant operand');
        { see the IR_VAR_STORE arm above and defs.inc's VT_CALLABLE_TAG }
        if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
        { the literal's static handle -- see the IR_VAR_STORE arm above;
          `v = 'lit'` boxed a fresh copy per comparison }
        if (tk = tyString) and EmitStaticLitHandle386(IRB[node]) then
          EmitB($50)                                 { push payload }
        else if tk = tyString then
        begin
          IREmitNode386(IRB[node]);                  { eax = inline string buffer }
          EmitB($50);
          EmitLoadStrLen386(1, 0, IRStrTkOf(IRB[node]));   { ecx = len }
          EmitLeaStrData386(0, IRStrTkOf(IRB[node]));      { eax = chars }
          EmitAsm386([
            'push ecx',                        { len }
            'push eax'                         { src }
          ]);
          procIdx := FindProc('PXXStrFromLit');
          if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(8);
          EmitAsm386([
            'pop ecx',                         { drop buffer }
            'push eax'                         { push payload }
          ]);
        end
        else if tk = tyAnsiString then
        begin
          IREmitNode386(IRB[node]);
          EmitB($50);
          procIdx := FindProc('PXXStrIncRef');
          if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
          EmitCallProc(procIdx);
          EmitB($58);
          EmitAsm386('push eax');  { push payload }
        end
        else if tk = tyClass then
        begin
          IREmitNode386(IRB[node]);                  { eax = instance pointer }
          EmitAsm386('push eax');  { arg0 }
          procIdx := FindProc('PXXObjRetain');
          if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
          EmitCallProc(procIdx);
          EmitAsm386([
            'pop eax',
            'push eax'                         { push payload }
          ]);
        end
        else
        begin
          { same 64-bit rule as the IR_VAR_STORE arm above }
          if TypeIsFloat(tk) then
          begin
            IREmitNode386(IRB[node]);
            EmitFloatSpill386;
          end
          else if Is64Bit386(tk) then
          begin
            EmitNode64_386(IRB[node]);               { full value -> edx:eax }
            EmitAsm386([
              'push edx',                        { hi }
              'push eax'                         { lo }
            ]);
          end
          else
          begin
            IREmitNode386(IRB[node]);
            EmitAsm386('push eax');  { push payload }
          end;
        end;
        IREmitNode386(IRA[node]);                    { eax = temp addr }
        EmitVariantFill386(j, tk);                   { leaves addr in eax }
      end;

    IR_VAR_BINOP:
      begin
        { PXXVarBinOp(dest, left, right, opTk, isCompare); compare -> 0/1 in
          eax, arithmetic -> dest addr in eax. }
        sgn := IntToTypeKind(IRTk[node]) = tyBoolean;
        IREmitNode386(IRA[node]); EmitB($50);        { push left addr }
        IREmitNode386(IRB[node]); EmitB($50);        { push right addr }
        if sgn then
          begin EmitB($6A); EmitB($00); end          { push 0 (dest unused) }
        else
          begin EmitPushGlobAddr(Integer(IRIVal[node])); end; { push dest temp }
        EmitAsm386('mov eax, [esp+8]');  { left }
        EmitB($50);
        EmitAsm386('mov eax, [esp+8]');  { right }
        EmitB($50);
        EmitB($68); EmitI32(IRC[node]);              { push opTk }
        if sgn then
          begin EmitB($6A); EmitB($01); end          { push isCompare=1 }
        else
          begin EmitB($6A); EmitB($00); end;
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
        EmitB($81); EmitB($C4); EmitI32(28);         { 5 args + 2 saved evals }
      end;

    else
      begin
        emsg := 'target i386: IR op not yet supported: ';
        emsg := emsg + IROpName(IRKind[node]);
        Error(emsg);
      end;
  end;
end;

procedure EmitPicAnchorSlot386;
{ This body's PC anchor, parked in a frame slot. }
begin
  EmitB($E8); EmitI32(0);        { call .L  (displacement 0 = the next insn) }
  X386PicAnchor := CodeLen;      { .L is HERE: the address `call` pushed }
  EmitAsm386('pop esi');
  { Park it in the frame, and stop relying on esi immediately. Carved the
    same way the alloca base is, so PatchProcPrologue sizes the frame. }
  FrameSize := AlignTo(FrameSize + 4, 4);
  X386PicSlot := -FrameSize;
  EmitB($89); EmitFrameDisp386($B5, X386PicSlot);   { mov [ebp+slot], esi }
end;

procedure I386RlNote;
{ The candidates for a register home in this body: a local (or a by-value
  parameter the prologue spilled below ebp) of an integer or pointer kind up
  to 4 bytes, read or written by name, whose slot no IR_LEA or IR_SLOTADDR
  exposes. A body that mentions `volatile` keeps everything in memory. Only
  the IR side: whether every instruction that touches the slot has a
  register form is DCE's question (I386RlPromote), asked of the bytes. }
var k, j, si, sz: Integer;
    dup: Boolean;
begin
  if (TargetArch <> TARGET_I386) or (not CProgramMode) or (not DceEnabled) or (CurProc < 0) then Exit;
  if OptLevel < 1 then Exit;
  if DebugInfo then Exit;
  if CBodyMentionsVolatile then Exit;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_LOAD_SYM) or (IRKind[k] = IR_STORE_SYM) then
    begin
      si := IRA[k];
      if si < 0 then Continue;
      if Syms[si].IsArray then Continue;
      if not ((Syms[si].Kind = skLocal) or ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Continue;
      if Syms[si].Offset >= 0 then Continue;
      if TypeIsFloat(Syms[si].TypeKind) then Continue;
      if not (TypeIsOrdinal(Syms[si].TypeKind) or (Syms[si].TypeKind = tyPointer)) then Continue;
      if Syms[si].TypeKind = tyPointer then sz := 4 else sz := TypeSlotSize(Syms[si].TypeKind);
      if (sz < 1) or (sz > 4) then Continue;
      dup := False;
      for j := I386RlCount - 1 downto 0 do
      begin
        if I386RlProc[j] <> CurProc then Break;
        if I386RlOff[j] = Syms[si].Offset then begin dup := True; Break; end;
      end;
      if dup then Continue;
      if SymSlotEscapes(si) then Continue;
      if I386RlCount >= Length(I386RlOff) then
      begin
        SetLength(I386RlOff, 2 * I386RlCount + 256);
        SetLength(I386RlProc, 2 * I386RlCount + 256);
        SetLength(I386RlSize, 2 * I386RlCount + 256);
      end;
      I386RlProc[I386RlCount] := CurProc;
      I386RlOff[I386RlCount] := Syms[si].Offset;
      I386RlSize[I386RlCount] := sz;
      Inc(I386RlCount);
    end;
end;

procedure IREmitMachineCode386;
var parked, fused386: Boolean;
    lastNoFallEnd, stmtStart386, j, i, lblId, pos, targetOffset, f, si, classIdx, sz, procIdx: Integer;
    tk: TTypeKind;
    LabelFixupCount: Integer;
begin
  { Clear only this body's labels ([0, IRLabelCount) — see IREmitMachineCode). }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  LabelFixupCount := 0;
  LabelAddrFixCount := 0;
  I386RlNote;

  { --- PC-RELATIVE ANCHOR (i386 --emit-obj only) ---
    `call .L; .L: pop esi` leaves the address of the pop in esi, and every data
    reference in this body can then be `esi + (sym - anchor)` -- a link-time
    constant, recorded as R_386_PC32, which is what lets the object link into a
    PIE. i386 has no [eip+disp32] mode, so the anchor has to be an instruction.

    IT NEEDS NO GOT. Our .data/.bss symbols are section-local and cannot be
    preempted, so there is nothing to indirect through; measured, this form
    links under `gcc -m32 -pie -Wl,-z,text`, which is the exact link that
    refuses today.

    EMITTED BUT NOT YET READ. Nothing converts a data reference to use it, so
    this phase must be INERT: every program behaves identically and the count
    of absolute relocations must not move. That is the assertion this phase is
    verified by -- and it is a real one, because a `call` that did not pop
    would corrupt the stack in every body at once.

    Gated on EmitObjMode: a freestanding image is loaded at a fixed address and
    has no text-relocation problem to solve, so it pays nothing for this.

    AND GATED ON CurProc >= 0, BECAUSE THE SLOT NEEDS A FRAME. The main body is
    emitted with no `push ebp; mov ebp,esp` at all, so `mov [ebp+slot], esi`
    there writes through whatever ebp the loader left -- MEASURED: SIGSEGV at the
    store itself, ebp=0x8073efc, in the body that starts `mov eax,2; call`. The
    references in that body stay absolute, which costs position-independence and
    not correctness.

    This is also the phase where "verified inert" was claimed too widely. The
    anchor was checked against test-c-abi-mixed-link, whose every row IS a
    procedure -- a population with no frameless body in it, so the crash could
    not appear. The claim scoped to what was run, and the sentence did not.
    test-emit-obj is the row that has a main body. }
  { ...unless the body's exception cleanup frame, which reads BSS_EXC_TOP and so
    needs the anchor first, has just parked it (EmitProcCleanupFrameEnterForTarget) }
  parked := X386PicParked;
  X386PicParked := False;
  if not parked then begin X386PicAnchor := -1; X386PicSlot := 0; end;
  X386AddrImmPic := False;   { a flag left set by a refused rewrite must not cross into the next body }
  X386ImpPending := 0; X386ImpUsed := False;
  if EmitObjMode and (CurProc >= 0) and not parked and not C386NoPic then EmitPicAnchorSlot386;

  { Carve this body's alloca base slot plus three scratch words, and record
    where the expression stack starts. Only when the body actually contains an
    IR_ALLOCA, so a body without one is byte-identical to before -- which is
    also what keeps the delta conversions above inert for every existing call. }
  X386AllocaBaseOff := 0;
  for i := 0 to IRCount - 1 do
    if (IRKind[i] = IR_ALLOCA) and (X386AllocaBaseOff = 0) then
    begin
      FrameSize := AlignTo(FrameSize + 16, 4);
      X386AllocaBaseOff := -FrameSize;
      EmitB($89); EmitFrameDisp386($A5, X386AllocaBaseOff);   { mov [ebp+base], esp }
    end;

  { Nil-init hidden owning locals synthesised for materialised managed-string
    arguments. They are created during this body's IR lowering, after the
    parser's prologue zero-init pass, so they would otherwise hold stale stack
    bytes; an early-exit cleanup would then DecRef garbage and segfault.
    Main-program temps are skGlobal (BSS, already zeroed); only skLocal needs
    it. Mirrors the x86-64 path in IREmitMachineCode. }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          { Managed-record temp: zero the full record (PXXMemZero) so every
            managed field starts nil, not just the first pointer-sized slot. }
          EmitB($8D); EmitFrameDisp386($85, Syms[i].Offset);          { lea eax, [ebp+off] }
          EmitAsm386('push eax');  { push dest }
          EmitB($68); EmitI32(RecSize(SymTR[i].RecId));            { push count }
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'i386');
          EmitCallProc(procIdx);
          EmitB($81); EmitB($C4); EmitI32(8);                       { add esp, 8 }
        end
        else
          { Exactly the slot's width, both directions -- see the riscv32
            walker (a one-byte Boolean temp, a 16-byte promo temp). The
            narrow half is latent here, as i386 parameters sit above ebp. }
          if Syms[i].IsArray or
             (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 16) then
            begin EmitB($C7); EmitFrameDisp386($85, Syms[i].Offset); EmitI32(0); end { mov dword [ebp+off], 0 }
          else
            EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId));
      end;

  lastNoFallEnd := -1;
  I386EpiProc := -1; I386EpiAt := -1; I386EpiEaxOff := MaxInt;
  I386StoreEnd := -1; I386StoreCandEnd := -1;
  for i := 0 to IRCount - 1 do
  begin
    DbgRecordRow(i);   { DWARF -g line table }
    stmtStart386 := CodeLen;
    I386StmtNode := i;
    case IRKind[i] of
      IR_LABEL:
        begin
          lblId := Integer(IRIVal[i]);
          if (lblId >= 0) and (lblId < MAX_IR) then
            LabelPositions[lblId] := CodeLen;
        end;

      IR_JUMP_INDIRECT:
        begin
          IREmitNode386(IRA[i]);                     { eax = target address }
          EmitB($FF); EmitB($E0);                    { jmp eax }
        end;

      IR_JUMP:
        begin
          lblId := IRA[i];
          EmitB($E9);
          if LabelPositions[lblId] <> -1 then
            EmitI32(LabelPositions[lblId] - (CodeLen + 4))
          else
          begin
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_JUMP_IF_FALSE:
        begin
          lblId := IRA[i];
          IREmitNode386(IRB[i]);                     { condition -> eax (edx:eax if 64-bit) }
          { a 32-bit integer comparison as the condition: its own
            `setcc al; movzx eax, al` (the last six bytes, just written) is
            taken back and the inverse condition jumps instead: `cmp; jcc`,
            not `cmp; setcc; movzx; test; jz` (8 bytes fewer a branch, ~110
            in Linux's 16-bit setup). Ordinal 32-bit operands only: a 64-bit
            compare jumps into its setcc from the high-word test, and string,
            set and float compares have their own sequences. }
          if (IRKind[IRB[i]] = IR_BINOP) and
             ((IRC[IRB[i]] = Ord(tkEq)) or (IRC[IRB[i]] = Ord(tkNeq)) or
              (IRC[IRB[i]] = Ord(tkLt)) or (IRC[IRB[i]] = Ord(tkLe)) or
              (IRC[IRB[i]] = Ord(tkGt)) or (IRC[IRB[i]] = Ord(tkGe))) and
             (IRA[IRB[i]] >= 0) and (IRB[IRB[i]] >= 0) and
             (not Is64Bit386(IntToTypeKind(IRTk[IRA[IRB[i]]]))) and
             (not Is64Bit386(IntToTypeKind(IRTk[IRB[IRB[i]]]))) and
             TypeIsOrdinal(IntToTypeKind(IRTk[IRA[IRB[i]]])) and
             TypeIsOrdinal(IntToTypeKind(IRTk[IRB[IRB[i]]])) and
             (not Is64Bit386(IntToTypeKind(IRTk[IRB[i]]))) and
             (CodeLen >= 6) and (Code[CodeLen - 6] = $0F) and
             ((Code[CodeLen - 5] and $F0) = $90) and (Code[CodeLen - 4] = $C0) and
             (Code[CodeLen - 3] = $0F) and (Code[CodeLen - 2] = $B6) and (Code[CodeLen - 1] = $C0) then
          begin
            j := (Code[CodeLen - 5] and $0F) xor 1;    { the inverse condition }
            CodeLen := CodeLen - 6;
            EmitB($0F); EmitB($80 + j);                { jcc rel32 }
            if LabelPositions[lblId] <> -1 then
              EmitI32(LabelPositions[lblId] - (CodeLen + 4))
            else
            begin
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32(0);
            end;
            fused386 := True;
          end
          else
            fused386 := False;
          if not fused386 then
          begin
          { A 64-bit condition lives in edx:eax, so `test eax, eax` alone ignores the
            HIGH half: any nonzero value whose low dword happens to be zero (e.g.
            0xabcd00000000) tested as FALSE. `while (v)` / `if (v)` / `(v) ? :` all
            route through here, so this silently mis-branched — and crtl's printf
            hit it, which is how it surfaced (bug-32bit-truthiness-high-half).
            `or eax, edx` sets ZF iff BOTH halves are zero. }
          if Is64Bit386(IntToTypeKind(IRTk[IRB[i]])) then
          begin
            EmitAsm386('or eax, edx');
          end;
          EmitAsm386('test eax, eax');
          EmitB($0F); EmitB($84);                    { jz rel32 }
          if LabelPositions[lblId] <> -1 then
            EmitI32(LabelPositions[lblId] - (CodeLen + 4))
          else
          begin
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
          end;
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then                      { statement-level call }
            IREmitNode386(i);
        end;

      IR_CALL_IND:
        begin
          if IRStmtRoot[i] then                      { statement-level indirect call }
            IREmitNode386(i);
        end;

      IR_VIRTUAL_CALL:
        begin
          if IRStmtRoot[i] then                      { statement-level virtual call }
            IREmitNode386(i);
        end;

      IR_EXC_ENTER:
        begin
          lblId := IRA[i];
          EmitB($83); EmitB($EC); EmitB(EXC_FRAME_SIZE_386); { sub esp, 32 }
          EmitMovGlobAcc($A1, BSS_EXC_TOP);                { mov eax, [BSS_EXC_TOP] }
          EmitAsm386([
            'mov [esp], eax',
            'push eax',              { see the x86-64 arm }
            'pop eax',
            'mov eax, esp'
          ]);
          EmitMovGlobAcc($A3, BSS_EXC_TOP);                { mov [BSS_EXC_TOP], eax }
          EmitB($8D); EmitB($44); EmitB($24); EmitB(EXC_JMP_OFFSET_386); { lea eax, [esp+EXC_JMP_OFFSET_386] }
          IREmitCodeCall(ExcSetJmpAddr);                      { call ExcSetJmpAddr }
          EmitAsm386('test eax, eax');
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($85);                            { jnz rel32 }
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($85);
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_EXC_LEAVE:
        begin
          IREmitLeaveExceptionFrames386(IRA[i]);
        end;

      IR_RAISE:
        begin
          if IRA[i] <> -1 then
          begin
            IREmitNode386(IRA[i]);
            EmitMovGlobAcc($A3, BSS_EXC_OBJ);
            classIdx := Integer(IRIVal[i]);
            EmitB($B8); EmitI32(classIdx);
            EmitMovGlobAcc($A3, BSS_EXC_CLS);
          end;
          IREmitCodeCall(ExcRaiseAddr);
        end;

      IR_EXC_STORE:
        begin
          si := IRA[i];
          tk := Syms[si].TypeKind;
          sz := TypeSlotSize(tk);
          EmitMovGlobAcc($A1, IRExcStoreSlot(i)); { mov eax, [exc slot] }
          if Syms[si].Kind = skGlobal then
          begin
            if sz = 1 then
              begin EmitMovGlobAcc($A2, Syms[si].Offset); end
            else if sz = 2 then
              begin EmitMovGlobAx16(Syms[si].Offset); end
            else
              begin EmitMovGlobAcc($A3, Syms[si].Offset); end;
          end
          else
          begin
            if sz = 1 then
              begin EmitB($88); EmitFrameDisp386($85, Syms[si].Offset); end
            else if sz = 2 then
              begin EmitB($66); EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end
            else
              begin EmitB($89); EmitFrameDisp386($85, Syms[si].Offset); end;
          end;
        end;

      IR_EXC_MATCH:
        begin
          lblId := IRA[i];
          EmitMovGlobAcc($A1, BSS_EXC_CLS); { mov eax, [BSS_EXC_CLS] }
          EmitB($3D); EmitI32(Integer(IRIVal[i])); { cmp eax, imm32 }
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($85);                            { jnz rel32 }
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($85);
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_EXC_MATCH_HIT:
        begin
          lblId := IRA[i];
          EmitMovGlobAcc($A1, BSS_EXC_CLS); { mov eax, [BSS_EXC_CLS] }
          EmitB($3D); EmitI32(Integer(IRIVal[i])); { cmp eax, imm32 }
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($84);                            { jz rel32 }
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($84);
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_EXC_PARK:
        begin
          IREmitNode386(IRA[i]);
          EmitMovGlobAcc($A3, IRExcStoreSlot(i));
        end;

      IR_EXC_CLEAR:
        begin
          EmitAsm386('xor eax, eax');
          EmitMovGlobAcc($A3, BSS_EXC_OBJ);
          EmitMovGlobAcc($A3, BSS_EXC_CLS);
          EmitMovGlobAcc($A3, BSS_EXC_ADDR);
        end;

      IR_STORE_SYM, IR_WRITE, IR_WRITELN:
        IREmitNode386(i);

      IR_ZERO_SYM:
        begin
          { Nil-init a managed local so an early-exit / epilogue cleanup never
            DecRefs stale stack bytes. Scalars (and dyn-array handles) are one
            pointer; arrays of AnsiString / records-with-managed-fields zero the
            whole span. Mirrors the x86-64 IR_ZERO_SYM path. }
          si := IRA[i];
          if (Syms[si].Kind = skLocal) and SymNeedsZeroing(si, sz) then
          begin
            if sz = TARGET_PTR_SIZE then
              begin EmitB($C7); EmitFrameDisp386($85, Syms[si].Offset); EmitI32(0); end { mov dword [ebp+off], 0 }
            else if sz > 0 then
            begin
              EmitB($8D); EmitFrameDisp386($BD, Syms[si].Offset);  { lea edi, [ebp+off] }
              EmitAsm386([
                'xor eax, eax',
                'mov ecx, %', sz                   { mov ecx, sz }
              ]);
              EmitB($F3); EmitB($AA);                            { rep stosb }
            end;
          end;
        end;

      else
        { A value node does nothing at statement level -- the parent that
          consumes it emits it, and emitting it here too runs its whole subtree
          TWICE. The list of value kinds used to be enumerated per backend, in
          five copies that drifted apart (8 of 24 kinds disagreed); it is now
          IRKindIsStatement in ir.inc, which is the x86-64 allowlist hoisted.
          x86-64 has no catch-all here and so never had this class of bug. }
        if IRKindIsStatement(IRKind[i]) then
          IREmitNode386(i);
    end;
    { the end of a statement that never falls through, as x86-64's loop
      marks it: the C body's fall-through epilogue after it is dead }
    if ((IRKind[i] = IR_TERMINATE) and (IRIVal[i] <> AN_HALT)) or (IRKind[i] = IR_JUMP) then
      lastNoFallEnd := CodeLen;
    { an IR_STORE_SYM statement this iteration emitted, ending in its store:
      the next statement may start without reloading it (EmitFrameDisp386) }
    if (IRKind[i] = IR_STORE_SYM) and (CodeLen > stmtStart386) and
       (I386StoreCandEnd = CodeLen) then
    begin
      I386StoreEnd := CodeLen;
      I386StoreOff := I386StoreCandOff;
      I386StoreW := I386StoreCandW;
    end
    else if IRKind[i] = IR_LABEL then
      I386StoreEnd := -1;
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

  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    pos := LabelFixupPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved forward jump in i386 IR codegen');
    Patch32(pos, targetOffset - (pos + 4));
  end;

  { The &&label deltas. Their own loop: the word patched here is an ADD's
    immediate, not a branch displacement, and the loop above would have to
    guess which is which. See LabelAddrFix* in defs.inc.
    pos is the immediate's offset. The call is 5 bytes and pushed the address
    after itself; `pop eax' is that same address, and it sits at pos-2 -- so
    the base already in eax is pos-2, NOT pos, and NOT the usual (pos+4) of a
    branch displacement. Counted from the emitter above: E8+imm32 (5), 58 (1),
    05 (1) puts pos at call+7 and the popped address at call+5. }
  for f := 0 to LabelAddrFixCount - 1 do
  begin
    lblId := LabelAddrFixTarget[f];
    pos := LabelAddrFixPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved &&label in i386 IR codegen');
    Patch32(pos, targetOffset - (pos - 2));
  end;
end;
