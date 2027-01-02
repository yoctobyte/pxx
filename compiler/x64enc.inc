{ SPDX-License-Identifier: MPL-2.0 }
{ x64enc.inc — typed instruction encoders for x86-64 codegen }

const
  rRAX = 0; rRCX = 1; rRDX = 2; rRBX = 3;
  rRSP = 4; rRBP = 5; rRSI = 6; rRDI = 7;
  rR8  = 8; rR9  = 9; rR10 = 10; rR11 = 11;
  rR12 = 12; rR13 = 13; rR14 = 14; rR15 = 15;

{ EncToAsmBuffer moved to defs.inc: emit.inc is included BEFORE this file and
  EmitGlobRef must know whether the ModRM/SIB bytes it is about to rewrite went
  into Code or into AsmBytes. }

{ Defined in asmenc.inc (included later); forward-declared here so
  EncModRMAbs can defer a global-var operand fixup to IR_ASM codegen-replay
  time instead of erroring. }
procedure AsmRecordGlobalFixup(bssOff: Integer); forward;

procedure EncB(b: Byte);
begin
  if EncToAsmBuffer then AsmB(b) else EmitB(b);
end;

procedure EncI16(v: Int64);
begin
  if EncToAsmBuffer then
    AsmI16(v)
  else
  begin
    EmitB(Byte(v and $FF));
    EmitB(Byte((v shr 8) and $FF));
  end;
end;

procedure EncI32(v: Int64);
begin
  if EncToAsmBuffer then AsmI32(v) else EmitI32(v);
end;

procedure EncI64(v: Int64);
begin
  if EncToAsmBuffer then AsmI64(v) else EmitI64(v);
end;

{ A HIGH-byte operand (%ah/%ch/%dh/%bh) must be encoded with NO REX prefix, and
  the rule below cannot express that: at size 1 it FORCES one for register
  numbers 4..7, correctly, because in this encoder's vocabulary those four are
  spl/bpl/sil/dil — the same numbers at the same width, told apart from the
  high-byte forms by the presence of the prefix and by nothing else.

  THE GUARD IS HERE, AT THE ONE PLACE EVERY PATH FUNNELS THROUGH, AND THAT IS
  THE POINT. It was first written one layer up in AsmPrefixAndREX, which is
  where the AT&T template parser's own instructions go — and `movb $0x7F,%h0`
  reached x64_mov_reg_imm instead, which calls this directly. 58 of the 60 call
  sites bypass that layer. The bug it produced is the one this whole ticket is
  about, in its worst form: `40 b5 7f` is `mov $0x7f,%bpl`, the low byte of the
  FRAME POINTER, so the program did not return a wrong number, it segfaulted.

  AsmHigh8Operand is False for every caller that is not the AT&T template
  parser, and it is cleared per instruction, so no codegen path can reach this.
  bug-a-the-x86-64-encoder-cannot-name-a-high-byte-register }
procedure EncHigh8Check(size, regField, rmReg: Integer);
begin
  if (size = 8) or (regField >= 8) or (rmReg >= 8) then
    Error('asm: a high-byte register (%ah/%ch/%dh/%bh) cannot share an'
          + ' instruction with a REX-only register or 64-bit width — the'
          + ' prefix that encodes one makes the other unspellable');
end;

{ An INDEX register for the next memory operand, set only by the text
  assembler (asmtext.inc) while it encodes one `[base+index*scale+disp]` line,
  and reset to -1 straight after. Typed codegen never sets it, so for every
  other caller EncModRMMem and the two REX builders behave exactly as before.
  Module state rather than a parameter because 23 encoders sit between the
  operand parser and EncModRMMem, and only this one path needs it. }
var
  EncMemIndex: Integer = -1;
  EncMemScale: Integer = 0;     { the SIB scale field: 0..3 for *1 *2 *4 *8 }

procedure EncPrefixAndREX(size: Integer; regField, rmReg: Integer; force: Boolean);
var
  w, r, x, b, rex: Integer;
begin
  if AsmHigh8Operand then
  begin
    EncHigh8Check(size, regField, rmReg);
    if size = 2 then EncB($66);
    Exit;
  end;
  if size = 2 then EncB($66);
  w := 0; if size = 8 then w := 1;
  r := 0; if regField >= 8 then r := 1;
  x := 0; if EncMemIndex >= 8 then x := 1;
  b := 0; if (rmReg >= 8) then b := 1;
  
  if (w <> 0) or (r <> 0) or (x <> 0) or (b <> 0) or force or 
     ((size = 1) and (((regField >= 4) and (regField <= 7)) or ((rmReg >= 4) and (rmReg <= 7)))) then
  begin
    rex := $40 or (w shl 3) or (r shl 2) or (x shl 1) or b;
    EncB(rex);
  end;
end;

{ Prefix/REX for a MEMORY-operand instruction. Differs from EncPrefixAndREX in
  the byte-size case: the "force REX for spl/bpl/sil/dil" rule applies only to an
  8-bit *register operand* (regField when regIsByteOperand), never to the memory
  base register — a base in 4..7 (rsp/rbp/rsi/rdi) must NOT pull in a REX. }
procedure EncPrefixAndREXMem(size, regField, baseReg: Integer; regIsByteOperand: Boolean);
var w, r, x, b, rex: Integer;
begin
  { the memory-operand twin of the rule above — `movb %ah,(%rbx)` reaches here
    rather than EncPrefixAndREX, and needs REX suppressed for the same reason.
    The base register is checked too: a base >= 8 needs REX.B, which a
    high-byte register makes unspellable. }
  if AsmHigh8Operand then
  begin
    EncHigh8Check(size, regField, baseReg);
    if size = 2 then EncB($66);
    Exit;
  end;
  if size = 2 then EncB($66);
  w := 0; if size = 8 then w := 1;
  r := 0; if regField >= 8 then r := 1;
  x := 0; if EncMemIndex >= 8 then x := 1;
  b := 0; if baseReg >= 8 then b := 1;
  if (w <> 0) or (r <> 0) or (x <> 0) or (b <> 0) or
     (regIsByteOperand and (regField >= 4) and (regField <= 7)) then
  begin
    rex := $40 or (w shl 3) or (r shl 2) or (x shl 1) or b;
    EncB(rex);
  end;
end;

procedure EncModRMReg(regField, rmReg: Integer);
begin
  EncB($C0 or ((regField and 7) shl 3) or (rmReg and 7));
end;

procedure EncModRMMem(regField: Integer; baseReg: Integer; disp: Integer; force32: Boolean);
var
  modVal, rmVal, sibVal: Integer;
  needsSIB: Boolean;
begin
  needsSIB := (baseReg and 7) = 4; { RSP or R12 }
  
  if EncMemIndex >= 0 then
  begin
    { [base + index*scale]: rm=100 names the SIB byte, which carries both }
    needsSIB := True;
    rmVal := 4;
    sibVal := (EncMemScale shl 6) or ((EncMemIndex and 7) shl 3) or (baseReg and 7);
  end
  else if needsSIB then
  begin
    rmVal := 4;
    sibVal := $24; { scale=0, index=4 (none), base=4 }
  end
  else
  begin
    rmVal := baseReg and 7;
    sibVal := -1;
  end;

  if force32 then
  begin
    modVal := 2;
    EncB((modVal shl 6) or ((regField and 7) shl 3) or rmVal);
    if needsSIB then EncB(sibVal);
    EncI32(disp);
  end
  else
  begin
    { RBP (5) or R13 (13) cannot use mod=00 without displacement }
    if (disp = 0) and ((baseReg and 7) <> 5) then
    begin
      modVal := 0;
      EncB((modVal shl 6) or ((regField and 7) shl 3) or rmVal);
      if needsSIB then EncB(sibVal);
    end
    else if (disp >= -128) and (disp <= 127) then
    begin
      modVal := 1;
      EncB((modVal shl 6) or ((regField and 7) shl 3) or rmVal);
      if needsSIB then EncB(sibVal);
      EncB(disp and $FF);
    end
    else
    begin
      modVal := 2;
      EncB((modVal shl 6) or ((regField and 7) shl 3) or rmVal);
      if needsSIB then EncB(sibVal);
      EncI32(disp);
    end;
  end;
end;

var
  { Set by the compiler while it encodes an x86-64 AT&T inline asm template
    (AttEncodeTemplate): a global operand goes into the buffer in the form the
    code will have, mod=00 rm=101 and no SIB (rip-relative; the absolute
    [disp32] in .code32), so the template's own label arithmetic (`.skip`
    padding, the lengths in .altinstructions) measures the real length.
    The buffered SIB form was rewritten one byte shorter only when the bytes
    were copied out, after those constants were fixed: Linux's paravirt
    `call *%[op]` alternative recorded 7 bytes for a 6-byte call, and objtool
    overran its alt_group and crashed. bug-c-an-asm-alternative-around-a-global-operand-records-the-wrong-length }
  EncAsmRipForm: Boolean = False;

procedure EncModRMAbs(regField: Integer; bssOff: Integer);
begin
  if EncAsmRipForm and EncToAsmBuffer then
  begin
    EncB(((regField and 7) shl 3) or 5); { mod=00, rm=5 }
    AsmRecordGlobalFixup(bssOff);
    Exit;
  end;
  EncB(((regField and 7) shl 3) or 4); { mod=00, rm=4 }
  EncB($25); { SIB: scale=0, index=4 (none), base=5 }
  if EncToAsmBuffer then
    AsmRecordGlobalFixup(bssOff)
  else
    EmitGlobRef(bssOff);
end;

{ --- 0-operand instructions --- }

procedure x64_nop;
begin
  EncB($90);
end;

procedure x64_ret;
begin
  EncB($C3);
end;

procedure x64_leave;
begin
  EncB($C9);
end;

{ Set by the COMPILER to its own EmitSyscall; left nil by every other consumer.

  x64enc.inc is a pure byte encoder and has three consumers: the compiler, and
  the standalone harnesses test_asm_emit_x64 / test_x64enc, which mock the byte
  sink and include the real encoder. Calling EmitSyscall directly from here made
  the encoder depend on compiler POLICY (RtlOverLibc, OptLevel, the call-site
  table) and broke both harnesses with `undefined variable (EmitSyscall)` --
  five test-asm reds from one line. A hook keeps the dependency pointing the
  right way: the encoder knows only "somebody may want to lower this
  differently", and the harnesses need no mock at all, because nil means raw. }
var X64SyscallHook: procedure = nil;

procedure x64_syscall;
{ Every COMPILER-GENERATED kernel entry on x86-64 funnels here: `EmitAsmX64`
  spells it as the mnemonic 'syscall' (asmtext.inc), and there are 17 such sites
  in ir_codegen.inc alone -- the TLS install, the signal/fault runtime, fork,
  exec, the lot. They are invisible to a grep for the `EmitB($0F); EmitB($05)`
  byte pair, which is how an earlier pass of --rtl-libc missed them and reported
  a residual count as if it were the emitter population.

  Only the DIRECT encoding path may be rerouted. In staging mode EncB defers to
  AsmB and CodeLen is not this instruction's address, so a recorded call site
  would be patched somewhere else entirely -- the silent-wrong-address failure
  this feature already produced once. That the staged path is also the one a
  user's inline `syscall` would arrive on is a second, independent reason to
  leave it raw. (Today user asm reaches lib/asmcore's AsmEncodeX64 instead of
  this encoder, so that half is belt-and-braces rather than load-bearing.)

  The hook holds the -O3 refusal and the site-count check on the compiler side;
  routing there rather than duplicating them is the point -- one lowering, one
  place it can be wrong. With the hook nil, or in staging mode, this is exactly
  the two bytes it always was, so emitted code is unchanged byte for byte. }
begin
  if (not EncToAsmBuffer) and Assigned(X64SyscallHook) then
    X64SyscallHook
  else
  begin
    EncB($0F);
    EncB($05);
  end;
end;

{ --- Register/Register & Register/Immediate Mov --- }

procedure x64_mov_reg_reg(size, destReg, srcReg: Integer);
begin
  EncPrefixAndREX(size, srcReg, destReg, False);
  if size = 1 then EncB($88) else EncB($89);
  EncModRMReg(srcReg, destReg);
end;

procedure x64_mov_reg_imm(size, destReg: Integer; immVal: Int64);
begin
  if size = 8 then
  begin
    { mov r/m64, imm32 (0xC7, sign-extended) when the value round-trips through
      a 32-bit sign extension -- same resulting register value, 3 bytes
      shorter than the movabs (0xB8+r, full imm64) form below. }
    if Int64(Integer(immVal)) = immVal then
    begin
      EncPrefixAndREX(8, 0, destReg, False);
      EncB($C7);
      EncModRMReg(0, destReg);
      EncI32(immVal);
    end
    else
    begin
      EncPrefixAndREX(8, 0, destReg, False);
      EncB($B8 + (destReg and 7));
      EncI64(immVal);
    end;
  end
  else
  begin
    EncPrefixAndREX(size, 0, destReg, False);
    if size = 1 then
    begin
      EncB($B0 + (destReg and 7));
      EncB(immVal and $FF);
    end
    else if size = 2 then
    begin
      EncB($B8 + (destReg and 7));
      EncI16(immVal);
    end
    else
    begin
      EncB($B8 + (destReg and 7));
      EncI32(immVal);
    end;
  end;
end;

{ --- Register/Memory Mov --- }

procedure x64_mov_reg_mem(size, destReg, baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, destReg, baseReg, size = 1);
  if size = 1 then EncB($8A) else EncB($8B);
  EncModRMMem(destReg, baseReg, disp, force32);
end;

procedure x64_mov_mem_reg(size, baseReg, disp, srcReg: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, srcReg, baseReg, size = 1);
  if size = 1 then EncB($88) else EncB($89);
  EncModRMMem(srcReg, baseReg, disp, force32);
end;

procedure x64_mov_mem_imm(size, baseReg, disp: Integer; immVal: Int64; force32: Boolean);
begin
  EncPrefixAndREXMem(size, 0, baseReg, False);
  if size = 1 then EncB($C6) else EncB($C7);
  EncModRMMem(0, baseReg, disp, force32);
  if size = 1 then EncB(immVal and $FF)
  else if size = 2 then EncI16(immVal)
  else EncI32(immVal);
end;

{ --- Absolute Global/BSS Mov --- }

procedure x64_mov_glob_reg(size, bssOff, srcReg: Integer);
begin
  EncPrefixAndREX(size, srcReg, 0, False);
  if size = 1 then EncB($88) else EncB($89);
  EncModRMAbs(srcReg, bssOff);
end;

procedure x64_mov_reg_glob(size, destReg, bssOff: Integer);
begin
  EncPrefixAndREX(size, destReg, 0, False);
  if size = 1 then EncB($8A) else EncB($8B);
  EncModRMAbs(destReg, bssOff);
end;

procedure x64_mov_glob_imm(size, bssOff: Integer; immVal: Int64);
begin
  EncPrefixAndREX(size, 0, 0, False);
  if size = 1 then EncB($C6) else EncB($C7);
  EncModRMAbs(0, bssOff);
  if size = 1 then EncB(immVal and $FF)
  else if size = 2 then EncI16(immVal)
  else EncI32(immVal);
end;

{ --- LEA --- }

procedure x64_lea_reg_mem(size, destReg, baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, destReg, baseReg, False);
  EncB($8D);
  EncModRMMem(destReg, baseReg, disp, force32);
end;

procedure x64_lea_reg_glob(size, destReg, bssOff: Integer);
begin
  EncPrefixAndREX(size, destReg, 0, False);
  EncB($8D);
  EncModRMAbs(destReg, bssOff);
end;

{ --- Push/Pop --- }

procedure x64_push_reg(reg: Integer);
begin
  EncPrefixAndREX(0, 0, reg, False);
  EncB($50 + (reg and 7));
end;

procedure x64_pop_reg(reg: Integer);
begin
  EncPrefixAndREX(0, 0, reg, False);
  EncB($58 + (reg and 7));
end;

procedure x64_bswap_reg(size, reg: Integer);
{ bswap = 0F C8+rd -- the register rides in the OPCODE's low three bits, like
  push/pop above and unlike the F6/F7 unary group, which uses a ModRM ext.

  32 and 64 bit ONLY, and the refusal is not pedantry. `bswap %ax` is not an
  encoding error -- it assembles, and Intel's own manual documents the 16-bit
  form as UNDEFINED. So the one width a caller might reach for by analogy is
  the one that silently produces a wrong answer at runtime rather than a
  diagnostic, which is why it is refused here at the only place that can see
  the width. SDL_endian.h asks for bswapl and bswapq and never for a word;
  the word swap it wants is spelled `rorw $8` and is a different instruction.

  REX.B for a register >= 8 and REX.W for 64-bit both come from the shared
  funnel rather than being spelled here -- 58 of its 60 call sites reach
  EncPrefixAndREX directly, and putting a second prefix decision beside it is
  precisely the wrong-layer mistake that shipped `mov $0x7f,%bpl` for %h0. }
begin
  if (size <> 4) and (size <> 8) then
    { Deliberately no width in the message. AIntToStr lives in util.inc, which
      x64enc.inc does not get to depend on: this file is included STANDALONE by
      test/test_x64enc.pas and test/test_asm_emit_x64.pas, which mock defs.inc
      rather than including it, and a new cross-file reference here breaks both
      harnesses while the compiler builds clean. That is the exact drift
      tools/standalone_inc_harnesses.sh exists to catch -- and it caught this
      one on the first run, which is the cheapest that check has ever been. }
    Error('asm: bswap has only 32- and 64-bit forms. The 16-bit encoding'
          + ' assembles and is documented UNDEFINED, so it is refused here'
          + ' rather than emitted; a 16-bit byte swap is `rorw $8`');
  EncPrefixAndREX(size, 0, reg, False);
  EncB($0F);
  EncB($C8 + (reg and 7));
end;

procedure x64_push_imm(immVal: Integer);
begin
  EncB($68);
  EncI32(immVal);
end;

procedure x64_push_mem(baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(0, 6, baseReg, False);
  EncB($FF);
  EncModRMMem(6, baseReg, disp, force32);
end;

procedure x64_pop_mem(baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(0, 0, baseReg, False);
  EncB($8F);
  EncModRMMem(0, baseReg, disp, force32);
end;

{ --- ALU Helpers --- }

procedure EncALUImm(size, destReg: Integer; immVal: Int64; ext: Integer);
begin
  { ext is the /digit, not a register: passing it as regField made the
    byte-size "spl..dil need a REX" rule fire for and/sub/xor/cmp (ext 4..7),
    so `cmp al, 0x30` came out 40 80 F8 30 -- a byte longer than 80 F8 30 and
    meaning the same. Only destReg can need REX here. }
  EncPrefixAndREX(size, 0, destReg, False);
  { al/ax/eax/rax have a ModRM-less accumulator form (04/05 + 8*ext): one
    byte shorter than 80 /ext ib, and than 81 /ext imm32 when the value needs
    32 bits. GNU as picks it too. For an 8-bit value 83 /ext ib stays shorter. }
  if (destReg = 0) and ((size = 1) or (immVal < -128) or (immVal > 127)) then
  begin
    if size = 1 then
    begin
      EncB((ext shl 3) or 4); EncB(immVal and $FF);
    end
    else
    begin
      EncB((ext shl 3) or 5);
      if size = 2 then EncI16(immVal) else EncI32(immVal);
    end;
  end
  else if size = 1 then
  begin
    EncB($80);
    EncModRMReg(ext, destReg);
    EncB(immVal and $FF);
  end
  else if (immVal >= -128) and (immVal <= 127) then
  begin
    EncB($83);
    EncModRMReg(ext, destReg);
    EncB(immVal and $FF);
  end
  else
  begin
    EncB($81);
    EncModRMReg(ext, destReg);
    if size = 2 then EncI16(immVal) else EncI32(immVal);
  end;
end;

procedure EncALURegReg(rmReg, regRm: Integer; size, destReg, srcReg: Integer);
begin
  EncPrefixAndREX(size, srcReg, destReg, False);
  if size = 1 then EncB(rmReg - 1) else EncB(rmReg);
  EncModRMReg(srcReg, destReg);
end;

procedure x64_add_reg_imm(size, destReg: Integer; immVal: Int64); begin EncALUImm(size, destReg, immVal, 0); end;
procedure x64_or_reg_imm(size, destReg: Integer; immVal: Int64);  begin EncALUImm(size, destReg, immVal, 1); end;
procedure x64_and_reg_imm(size, destReg: Integer; immVal: Int64); begin EncALUImm(size, destReg, immVal, 4); end;
procedure x64_sub_reg_imm(size, destReg: Integer; immVal: Int64); begin EncALUImm(size, destReg, immVal, 5); end;
procedure x64_xor_reg_imm(size, destReg: Integer; immVal: Int64); begin EncALUImm(size, destReg, immVal, 6); end;
procedure x64_cmp_reg_imm(size, destReg: Integer; immVal: Int64); begin EncALUImm(size, destReg, immVal, 7); end;

procedure x64_add_reg_reg(size, destReg, srcReg: Integer); begin EncALURegReg($01, $03, size, destReg, srcReg); end;
procedure x64_or_reg_reg(size, destReg, srcReg: Integer);  begin EncALURegReg($09, $0B, size, destReg, srcReg); end;
procedure x64_and_reg_reg(size, destReg, srcReg: Integer); begin EncALURegReg($21, $23, size, destReg, srcReg); end;
procedure x64_sub_reg_reg(size, destReg, srcReg: Integer); begin EncALURegReg($29, $2B, size, destReg, srcReg); end;
procedure x64_xor_reg_reg(size, destReg, srcReg: Integer); begin EncALURegReg($31, $33, size, destReg, srcReg); end;
procedure x64_cmp_reg_reg(size, destReg, srcReg: Integer); begin EncALURegReg($39, $3B, size, destReg, srcReg); end;

procedure x64_test_reg_reg(size, reg1, reg2: Integer);
begin
  EncPrefixAndREX(size, reg2, reg1, False);
  if size = 1 then EncB($84) else EncB($85);
  EncModRMReg(reg2, reg1);
end;

procedure x64_test_reg_imm(size, destReg: Integer; immVal: Int64);
begin
  EncPrefixAndREX(size, 0, destReg, False);
  if size = 1 then
  begin
    EncB($F6);
    EncModRMReg(0, destReg);
    EncB(immVal and $FF);
  end
  else
  begin
    EncB($F7);
    EncModRMReg(0, destReg);
    if size = 2 then EncI16(immVal) else EncI32(immVal);
  end;
end;

{ --- Inc/Dec --- }

procedure x64_inc_mem(size: Integer; baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, 0, baseReg, False);
  if size = 1 then EncB($FE) else EncB($FF);
  EncModRMMem(0, baseReg, disp, force32);
end;

procedure x64_dec_mem(size: Integer; baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, 1, baseReg, False);
  if size = 1 then EncB($FE) else EncB($FF);
  EncModRMMem(1, baseReg, disp, force32);
end;

procedure x64_inc_reg(size: Integer; reg: Integer);
begin
  EncPrefixAndREX(size, 0, reg, False);
  if size = 1 then EncB($FE) else EncB($FF);
  EncModRMReg(0, reg);
end;

procedure x64_dec_reg(size: Integer; reg: Integer);
begin
  EncPrefixAndREX(size, 1, reg, False);
  if size = 1 then EncB($FE) else EncB($FF);
  EncModRMReg(1, reg);
end;

{ --- Jump / Call --- }

procedure x64_jmp_rel32(disp: Integer);
begin
  EncB($E9);
  EncI32(disp);
end;

procedure x64_jmp_rel8(disp: Integer);
begin
  EncB($EB);
  EncB(disp and $FF);
end;

procedure x64_jcc_rel32(cc: Integer; disp: Integer);
begin
  EncB($0F);
  EncB($80 + (cc and 15));
  EncI32(disp);
end;

procedure x64_jcc_rel8(cc: Integer; disp: Integer);
begin
  EncB($70 + (cc and 15));
  EncB(disp and $FF);
end;

procedure x64_call_rel32(disp: Integer);
begin
  EncB($E8);
  EncI32(disp);
end;

{ --- Call / jump indirect (FF /2 = call, /4 = jmp; default 64-bit oper) --- }
procedure x64_call_reg(reg: Integer);
begin
  if reg >= 8 then EncB($41);   { REX.B; no REX.W (call r/m64 is 64-bit by default) }
  EncB($FF);
  EncModRMReg(2, reg);
end;

procedure x64_jmp_reg(reg: Integer);
begin
  if reg >= 8 then EncB($41);
  EncB($FF);
  EncModRMReg(4, reg);
end;

{ --- Unary F6/F7 group on a register.
  ext: 2=not 3=neg 4=mul 5=imul 6=div 7=idiv. --- }
procedure x64_unary_reg(size, ext, reg: Integer);
begin
  EncPrefixAndREX(size, ext, reg, False);
  if size = 1 then EncB($F6) else EncB($F7);
  EncModRMReg(ext, reg);
end;

{ --- imul reg, reg (two-operand signed multiply, 0F AF /r) --- }
procedure x64_imul_reg_reg(size, destReg, srcReg: Integer);
begin
  EncPrefixAndREX(size, destReg, srcReg, False);
  EncB($0F); EncB($AF);
  EncModRMReg(destReg, srcReg);
end;

{ --- Shifts: ext 4=shl/sal 5=shr 7=sar. reg by imm (or by 1) --- }
procedure x64_shift_reg_imm(size, ext, reg, imm: Integer);
begin
  EncPrefixAndREX(size, ext, reg, False);
  if imm = 1 then
  begin
    if size = 1 then EncB($D0) else EncB($D1);
    EncModRMReg(ext, reg);
  end
  else
  begin
    if size = 1 then EncB($C0) else EncB($C1);
    EncModRMReg(ext, reg);
    EncB(imm and $FF);
  end;
end;

{ --- Shifts by CL (D2/D3) --- }
procedure x64_shift_reg_cl(size, ext, reg: Integer);
begin
  EncPrefixAndREX(size, ext, reg, False);
  if size = 1 then EncB($D2) else EncB($D3);
  EncModRMReg(ext, reg);
end;

{ --- movzx / movsx reg, reg. srcSize 1 or 2; destSize sets 66/REX.W.
  signed=False → movzx (0F B6/B7); True → movsx (0F BE/BF). --- }
procedure x64_movx_reg_reg(destSize, srcSize, destReg, srcReg: Integer; signed: Boolean);
var force: Boolean;
begin
  { 32-bit signed source is MOVSXD (one-byte 0x63), not the 0F-prefixed form;
    32-bit unsigned source is just a plain `mov r32,r32` (zero-extends) — caller
    should use mov for that, so reject it here. }
  if srcSize = 4 then
  begin
    if not signed then Error('x64_movx: use mov for 32-bit zero-extend');
    EncPrefixAndREX(destSize, destReg, srcReg, False);
    EncB($63);
    EncModRMReg(destReg, srcReg);
    Exit;
  end;
  { an 8-bit src in 4..7 (spl/bpl/sil/dil) needs a REX to escape ah/ch/dh/bh }
  force := (srcSize = 1) and (srcReg >= 4) and (srcReg <= 7);
  EncPrefixAndREX(destSize, destReg, srcReg, force);
  EncB($0F);
  if signed then begin if srcSize = 1 then EncB($BE) else EncB($BF); end
  else begin if srcSize = 1 then EncB($B6) else EncB($B7); end;
  EncModRMReg(destReg, srcReg);
end;

{ --- movzx / movsx reg, [mem]. srcSize from explicit byte/word keyword. --- }
procedure x64_movx_reg_mem(destSize, srcSize, destReg, baseReg, disp: Integer;
  signed: Boolean; force32: Boolean);
begin
  EncPrefixAndREXMem(destSize, destReg, baseReg, False);
  EncB($0F);
  if signed then begin if srcSize = 1 then EncB($BE) else EncB($BF); end
  else begin if srcSize = 1 then EncB($B6) else EncB($B7); end;
  EncModRMMem(destReg, baseReg, disp, force32);
end;

{ --- setcc reg8 (0F 90+cc, /0) --- }
procedure x64_setcc_reg(cc, reg: Integer);
begin
  EncPrefixAndREX(1, 0, reg, False);   { size=1 forces REX for spl/bpl/sil/dil }
  EncB($0F); EncB($90 + (cc and 15));
  EncModRMReg(0, reg);
end;

{ --- String ops (operate on [rdi]/[rsi]); F3 = rep prefix --- }
procedure x64_movsb; begin EncB($A4); end;
procedure x64_stosb; begin EncB($AA); end;
procedure x64_rep_movsb; begin EncB($F3); EncB($A4); end;
procedure x64_rep_stosb; begin EncB($F3); EncB($AA); end;

{ --- ALU reg, [mem] and [mem], reg.
  opRM = the r,m opcode (03/0B/23/2B/33/3B; cmp=3B). opMR = the m,r opcode
  (01/09/21/29/31/39; cmp=39). --- }
procedure x64_alu_reg_mem(opRM, size, destReg, baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, destReg, baseReg, size = 1);
  EncB(opRM and $FF);
  EncModRMMem(destReg, baseReg, disp, force32);
end;

procedure x64_alu_mem_reg(opMR, size, baseReg, disp, srcReg: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, srcReg, baseReg, size = 1);
  EncB(opMR and $FF);
  EncModRMMem(srcReg, baseReg, disp, force32);
end;

{ --- test reg, [mem] (85 /r) --- }
procedure x64_test_reg_mem(size, reg, baseReg, disp: Integer; force32: Boolean);
begin
  EncPrefixAndREXMem(size, reg, baseReg, size = 1);
  if size = 1 then EncB($84) else EncB($85);
  EncModRMMem(reg, baseReg, disp, force32);
end;

{ --- SSE scalar (xmm) ops: [prefix] [REX] 0F opcode ModRM.
  prefix: 0 = none, else the mandatory byte (F2 for *sd, 66 for comisd...).
  rexW forces REX.W (cvtsi2sd from r64 / cvttsd2si to r64). regField/rmReg are
  the encoded register numbers (xmm or GP); R/B come from >=8. --- }
procedure x64_sse_rr(prefix, opcode, regField, rmReg: Integer; rexW: Boolean);
begin
  if prefix <> 0 then EncB(prefix);
  if rexW then EncPrefixAndREX(8, regField, rmReg, False)
  else EncPrefixAndREX(4, regField, rmReg, False);
  EncB($0F); EncB(opcode and $FF);
  EncModRMReg(regField, rmReg);
end;

procedure x64_sse_rm(prefix, opcode, regField, baseReg, disp: Integer;
  rexW: Boolean; force32: Boolean);
begin
  if prefix <> 0 then EncB(prefix);
  if rexW then EncPrefixAndREXMem(8, regField, baseReg, False)
  else EncPrefixAndREXMem(4, regField, baseReg, False);
  EncB($0F); EncB(opcode and $FF);
  EncModRMMem(regField, baseReg, disp, force32);
end;

{ --- test [mem], imm (F6/F7 /0) --- }
procedure x64_test_mem_imm(size, baseReg, disp: Integer; imm: Int64; force32: Boolean);
begin
  EncPrefixAndREXMem(size, 0, baseReg, False);
  if size = 1 then
  begin
    EncB($F6); EncModRMMem(0, baseReg, disp, force32); EncB(Integer(imm) and $FF);
  end
  else
  begin
    EncB($F7); EncModRMMem(0, baseReg, disp, force32);
    if size = 2 then EncI16(imm) else EncI32(imm);
  end;
end;
