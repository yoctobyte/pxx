{ SPDX-License-Identifier: MPL-2.0 }
{ asmenc.inc — rudimentary x86-64 inline-assembler encoder (Intel syntax).

  Encodes a small but real subset of x86-64 into the AsmBytes buffer at
  parse time. Named identifiers resolve to the symbol's frame slot
  ([rbp+disp32]) so inline asm can read/write Pascal locals and params.

  Scope (grows per need):
    - operands: registers (8/16/32/64-bit), immediates, bare var names (mem)
    - ALU: mov add sub and or xor cmp test xchg lea imul
    - shifts: sar shl sal shr (rm,imm8 or rm,cl)
    - unary: inc dec neg not push pop
    - setcc / cmovcc family
    - 0-operand: nop ret leave syscall cdq cqo cdqe ; int imm8
    - raw data: db dw dd dq

  Not yet supported (clear errors): global-var operands (need relocation),
  explicit [reg] memory, labels/branches, AT&T syntax. }

procedure AsmB(b: Integer);
begin
  if AsmBytesCount >= 65536 then Error('asm: out of instruction byte capacity');
  AsmBytes[AsmBytesCount] := Byte(b and $FF);
  Inc(AsmBytesCount);
end;

procedure AsmI16(v: Int64);
begin
  AsmB(Integer(v and $FF));
  AsmB(Integer((v shr 8) and $FF));
end;

procedure AsmI32(v: Int64);
begin
  AsmB(Integer(v and $FF));
  AsmB(Integer((v shr 8) and $FF));
  AsmB(Integer((v shr 16) and $FF));
  AsmB(Integer((v shr 24) and $FF));
end;

{ Record a global-var operand's fixup (the real EmitGlobRef can't run here —
  AsmBytesCount isn't the operand's final code position, only the IR_ASM
  codegen-replay loop in ir_codegen.inc knows that). Writes the same 4-byte
  zero placeholder EmitGlobRef itself would. Real body for the `forward`
  declaration in x64enc.inc — called from EncModRMAbs when EncToAsmBuffer
  is set. }
procedure AsmRecordGlobalFixup(bssOff: Integer);
begin
  if AsmGlobFixCount >= MAX_ASM_GLOBFIX then Error('asm: too many global-var operand references');
  AsmGlobFix[AsmGlobFixCount].AsmOff := AsmBytesCount;
  AsmGlobFix[AsmGlobFixCount].BSSoff := bssOff;
  AsmGlobFix[AsmGlobFixCount].Abs32 := False;
  AsmGlobFixRip[AsmGlobFixCount] := EncAsmRipForm;
  AsmGlobFixBase[AsmGlobFixCount] := AsmGlobPendingBase - 1;
  Inc(AsmGlobFixCount);
  AsmI32(0);
end;

procedure AsmI64(v: Int64);
begin
  AsmI32(v);
  AsmI32(v shr 32);
end;

{$include asmregs.inc}

{ Emit a REX prefix. w/r/x/b are 0/1. force = emit 0x40 even when all clear
  (needed to address spl/bpl/sil/dil). }
procedure AsmREX(w, r, x, b, force: Integer);
var v: Integer;
begin
  if (w = 0) and (r = 0) and (x = 0) and (b = 0) and (force = 0) then Exit;
  v := $40;
  if w <> 0 then v := v or $08;
  if r <> 0 then v := v or $04;
  if x <> 0 then v := v or $02;
  if b <> 0 then v := v or $01;
  AsmB(v);
end;

{ Does this 8-bit register require a REX prefix (spl/bpl/sil/dil, or r8b..)? }
function AsmReg8NeedsREX(num: Integer): Boolean;
begin
  Result := (num >= 4);
end;

{ Emit operand-size prefix + REX for an instruction whose register field is
  regField (an actual register; an opcode-extension digit goes in as 0, since
  it is ModRM only and at byte size 4..7 would read as spl..dil and pull in a
  REX: `andb $imm, %al` was 40 80 E0 ib, an `inc %eax` under .code32.
  bug-asm-a-byte-alu-immediate-gets-a-spurious-rex)
  and whose r/m is the operand in AsmOp[rmSlot]. opSize selects 1/2/4/8.
  AOP_MEMR (explicit [reg+reg*scale+disp]) needs its own path: it's the only
  r/m kind that can need REX.X (an index register >=8), which
  EncPrefixAndREX's signature has no parameter for at all -- so this one
  case bypasses it and calls AsmREX (which does support X) directly. The
  $66 16-bit prefix is handled here too, same as EncPrefixAndREX's own
  rule. }
procedure AsmPrefixAndREX(opSize, regField, regHigh, rmSlot: Integer);
var
  rmReg, wBit, rBit, xBit, bBit: Integer;
begin
  if AsmOpKind[rmSlot] = AOP_MEMR then
  begin
    if opSize = 2 then AsmB($66);
    wBit := 0; if opSize = 8 then wBit := 1;
    rBit := 0; if regHigh <> 0 then rBit := 1;
    bBit := 0; if AsmOpReg[rmSlot] >= 8 then bBit := 1;
    xBit := 0; if AsmOpIndex[rmSlot] >= 8 then xBit := 1;
    { a BYTE register 4..7 in the reg field is spl/bpl/sil/dil only under a
      REX, even an empty one: without it `movb %sil, -28(%rbp)` stores %dh.
      g++ 4.7.4 at -O0 spills a char parameter exactly so, and
      `cout << 'B'` printed a NUL. feature-nodisx-gcc-4-7-4-built-by-pxx }
    if AsmHigh8Operand then
    begin
      { %ah..%bh are the same numbers with NO REX: refused with a REX-only
        base, index or width, as EncPrefixAndREXMem does }
      EncHigh8Check(opSize, (regHigh shl 3) or regField, AsmOpReg[rmSlot]);
      if xBit <> 0 then EncHigh8Check(8, 0, 0);
      Exit;
    end;
    if (opSize = 1) and (regHigh = 0) and (regField >= 4) then
      AsmREX(wBit, rBit, xBit, bBit, 1)
    else
      AsmREX(wBit, rBit, xBit, bBit, 0);
    Exit;
  end;

  rmReg := 0;
  if AsmOpKind[rmSlot] = AOP_REG then rmReg := AsmOpReg[rmSlot]
  else if AsmOpKind[rmSlot] = AOP_MEM then rmReg := rRBP;

  EncToAsmBuffer := True;
  EncPrefixAndREX(opSize, (regHigh shl 3) or regField, rmReg, False);
  EncToAsmBuffer := False;
end;

{ Emit ModRM (+disp) where modrm.reg = regField and r/m = AsmOp[rmSlot]. }
procedure AsmModRM(regField, rmSlot: Integer);
var sibBuf: TAsmByteBuf; sibOp: TAsmOperand; k: Integer;
begin
  EncToAsmBuffer := True;
  if AsmOpKind[rmSlot] = AOP_REG then
  begin
    EncModRMReg(regField, AsmOpReg[rmSlot]);
  end
  else if AsmOpKind[rmSlot] = AOP_MEM then
  begin
    EncModRMMem(regField, rRBP, AsmOpVal[rmSlot], True);
  end
  else if AsmOpKind[rmSlot] = AOP_GLOBAL then
  begin
    { an address INSIDE a named global (`%a` of "i"(&var.field)): the fixup
      keeps the global's own offset, so an imported one relocates against its
      symbol with the rest as addend (ObjDataSymIndexForOff matches starts) }
    if AsmOpGBaseOf[rmSlot] = AsmOpVal[rmSlot] then AsmGlobPendingBase := Integer(AsmOpGBase[rmSlot]) + 1;
    EncModRMAbs(regField, Integer(AsmOpVal[rmSlot]));
    AsmGlobPendingBase := 0;
  end
  else if AsmOpKind[rmSlot] = AOP_RIPLBL then
  begin
    { mod=00 rm=101 is [rip+disp32] in 64-bit mode. The displacement is
      relative to the END of the instruction, which is not known yet (an
      immediate may follow), so it is reserved here and patched by the
      caller. }
    EncToAsmBuffer := False;
    AsmB(((regField and 7) shl 3) or 5);
    AsmRipFixPos := AsmBytesCount;
    AsmB(0); AsmB(0); AsmB(0); AsmB(0);
  end
  else if AsmOpKind[rmSlot] = AOP_MEMR then
  begin
    { Reuse lib/asmcore's SIB-capable EmitModRMMem (exported for exactly
      this) rather than re-deriving SIB encoding a second time here --
      "library work first, dial it into the compiler." Bridges through a
      throwaway TAsmByteBuf since asmcore's buffer type isn't AsmBytes. }
    EncToAsmBuffer := False;
    sibOp := MemOpIndexed(AsmOpReg[rmSlot], AsmOpIndex[rmSlot], AsmOpScale[rmSlot], AsmOpVal[rmSlot]);
    BufInit(sibBuf);
    if not EmitModRMMem(sibBuf, regField, sibOp) then
      Error('asm: ' + AsmCoreLastError);
    for k := 0 to sibBuf.Len - 1 do AsmB(sibBuf.Bytes[k]);
  end
  else
    Error('asm: bad r/m operand');
  EncToAsmBuffer := False;
end;

{ Parse one operand into slot (0 or 1). Reads CurTok. }
{ Parse an explicit memory operand: [reg] | [reg+disp] | [reg-disp] |
  [reg+reg*scale] | [reg+reg*scale+disp] | [reg+reg*scale-disp]. The base
  register is mandatory and always first; an index*scale term and a
  displacement term are each optional, in either order, introduced by + or
  -. No size keyword this slice (TODO #4, devdocs/developer/inline-asm.md)
  -- AsmOpSize is left 0 and AsmOpSizeOf's final dword default applies when
  no register operand in the same instruction disambiguates the width. }
procedure AsmParseMemROperand(slot: Integer);
var baseReg, baseSize, idxReg, idxSize, scale, sign: Integer; disp: Int64;
    sawIndex, sawDisp: Boolean;
begin
  Next;   { consume '[' }
  if CurTok.Kind <> tkIdent then Error('asm: expected a register after [');
  if not AsmRegNum(CurTok.SVal, baseReg, baseSize) then
    Error('asm: [..] base must be a register: ' + CurTok.SVal);
  Next;
  idxReg := -1; scale := 1; disp := 0; sawIndex := False; sawDisp := False;

  while (CurTok.Kind = tkPlus) or (CurTok.Kind = tkMinus) do
  begin
    if CurTok.Kind = tkPlus then sign := 1 else sign := -1;
    Next;
    if CurTok.Kind = tkInteger then
    begin
      if sawDisp then Error('asm: [..] has more than one displacement term');
      disp := Int64(sign) * CurTok.IVal;
      sawDisp := True;
      Next;
    end
    else if CurTok.Kind = tkIdent then
    begin
      if sign < 0 then Error('asm: [..] index register cannot be negated');
      if sawIndex then Error('asm: [..] has more than one index term');
      if not AsmRegNum(CurTok.SVal, idxReg, idxSize) then
        Error('asm: [..] expected a register or integer: ' + CurTok.SVal);
      Next;
      if CurTok.Kind = tkStar then
      begin
        Next;
        if CurTok.Kind <> tkInteger then Error('asm: [..] expected scale 1/2/4/8 after *');
        scale := Integer(CurTok.IVal);
        if (scale <> 1) and (scale <> 2) and (scale <> 4) and (scale <> 8) then
          Error('asm: [..] scale must be 1, 2, 4, or 8');
        Next;
      end;
      sawIndex := True;
    end
    else
      Error('asm: [..] expected a register or integer after + or -');
  end;

  if CurTok.Kind <> tkRBrack then Error('asm: expected ] to close memory operand');
  Next;

  AsmOpKind[slot] := AOP_MEMR;
  AsmOpReg[slot] := baseReg;
  AsmOpIndex[slot] := idxReg;
  AsmOpScale[slot] := scale;
  AsmOpVal[slot] := disp;
  AsmOpSize[slot] := 0;
end;

function AsmBracketedName: Boolean;
{ CurTok is the `[` of `[name]`, name no register: the variable itself, as in fpc
  bug-p-a-variable-in-brackets-is-refused-in-asm }
var num, size: Integer;
begin
  AsmBracketedName := PasSourceNow and (TokPos + 1 < TokCount) and
    (Tokens[TokPos].Kind = tkIdent) and (Tokens[TokPos + 1].Kind = tkRBrack) and
    not AsmRegNum(GetTokenStr(TokPos), num, size);
end;

procedure AsmParseOperand(slot: Integer);
var num, size, idx, sizeKw: Integer;
begin
  if (CurTok.Kind = tkLBrack) and AsmBracketedName then
  begin
    Next;
    AsmParseOperand(slot);
    Next;   { the ] }
    Exit;
  end;
  AsmOpKind[slot] := AOP_NONE;
  AsmOpReg[slot] := 0; AsmOpSize[slot] := 0; AsmOpVal[slot] := 0;
  AsmOpIndex[slot] := -1; AsmOpScale[slot] := 1;

  { Operand-size keyword: byte/word/dword/qword [ptr] [reg...]. Only
    disambiguates an explicit bracketed memory operand (AOP_MEMR) -- a named
    local/param/global (AOP_MEM/AOP_GLOBAL) already has its size from the
    Pascal var's own declared type, no keyword needed or accepted there.
    `byte` lexes as tkInteger_T (shared with `integer`), not tkIdent --
    same keyword-collision class already hit for and/or/div/dec (see
    AsmTokIsWordLike) -- CurTok.SVal still holds the right text regardless
    of Kind, confirmed empirically 2026-07-01; word/dword/qword/ptr are
    plain tkIdent. }
  sizeKw := 0;
  if (CurTok.Kind = tkIdent) or (CurTok.Kind = tkInteger_T) then
  begin
    if CaseEqual(CurTok.SVal, 'byte') then sizeKw := 1
    else if CaseEqual(CurTok.SVal, 'word') then sizeKw := 2
    else if CaseEqual(CurTok.SVal, 'dword') then sizeKw := 4
    else if CaseEqual(CurTok.SVal, 'qword') then sizeKw := 8;
  end;
  if sizeKw <> 0 then
  begin
    Next;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'ptr') then Next;   { 'ptr' is optional }
    if PasSourceNow and ((CurTok.Kind = tkIdent) or ((CurTok.Kind = tkLBrack) and AsmBracketedName)) then
      AsmParseOperand(slot)
    else
    begin
      if CurTok.Kind <> tkLBrack then
        Error('asm: expected [ after the size keyword');
      AsmParseMemROperand(slot);
    end;
    AsmOpSize[slot] := sizeKw;
    Exit;
  end;

  if CurTok.Kind = tkLBrack then
  begin
    AsmParseMemROperand(slot);
    Exit;
  end;

  if CurTok.Kind = tkMinus then
  begin
    Next;
    if CurTok.Kind <> tkInteger then Error('asm: expected integer after -');
    AsmOpKind[slot] := AOP_IMM;
    AsmOpVal[slot] := -CurTok.IVal;
    Next;
    Exit;
  end;

  if CurTok.Kind = tkInteger then
  begin
    AsmOpKind[slot] := AOP_IMM;
    AsmOpVal[slot] := CurTok.IVal;
    Next;
    Exit;
  end;

  if CurTok.Kind = tkIdent then
  begin
    if AsmRegNum(CurTok.SVal, num, size) then
    begin
      AsmOpKind[slot] := AOP_REG;
      AsmOpReg[slot] := num;
      AsmOpSize[slot] := size;
      Next;
      Exit;
    end;
    { Named variable -> memory operand [rbp+off], or an absolute [disp32]
      for a global (Offset is BSS-relative for skGlobal symbols). }
    idx := FindSym(CurTok.SVal);
    if idx < 0 then Error('asm: unknown symbol: ' + CurTok.SVal);
    if Syms[idx].Kind = skGlobal then
    begin
      AsmOpKind[slot] := AOP_GLOBAL;
      AsmOpVal[slot] := Syms[idx].Offset;
      AsmOpSize[slot] := TypeSlotSize(Syms[idx].TypeKind);
      Next;
      Exit;
    end;
    if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
      Error('asm: operand must be a local, param, global, or register: ' + CurTok.SVal);
    AsmOpKind[slot] := AOP_MEM;
    AsmOpVal[slot] := Syms[idx].Offset;
    AsmOpSize[slot] := TypeSlotSize(Syms[idx].TypeKind);
    Next;
    Exit;
  end;

  Error('asm: unexpected operand token');
end;

{ Determine the instruction operand size from parsed operands. A register
  operand fixes the size; otherwise fall back to a memory operand's size,
  else 4 (dword). }
function AsmOpSizeOf(nops: Integer): Integer;
begin
  if (nops >= 1) and (AsmOpKind[0] = AOP_REG) then begin Result := AsmOpSize[0]; Exit; end;
  if (nops >= 2) and (AsmOpKind[1] = AOP_REG) then begin Result := AsmOpSize[1]; Exit; end;
  if (nops >= 1) and ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_GLOBAL)) then begin Result := AsmOpSize[0]; Exit; end;
  if (nops >= 2) and ((AsmOpKind[1] = AOP_MEM) or (AsmOpKind[1] = AOP_GLOBAL)) then begin Result := AsmOpSize[1]; Exit; end;
  { AOP_MEMR only carries a real size when an explicit byte/word/dword/qword
    keyword set it (AsmParseOperand); 0 means "unknown", fall through to the
    dword default below rather than trusting a meaningless 0. }
  if (nops >= 1) and (AsmOpKind[0] = AOP_MEMR) and (AsmOpSize[0] <> 0) then begin Result := AsmOpSize[0]; Exit; end;
  if (nops >= 2) and (AsmOpKind[1] = AOP_MEMR) and (AsmOpSize[1] <> 0) then begin Result := AsmOpSize[1]; Exit; end;
  Result := 4;
end;

{ Map a condition-code suffix to its 4-bit cc number, or -1. }
function AsmCC(const s: AnsiString): Integer;
begin
  Result := -1;
  if CaseEqual(s,'o')  then Result := 0;
  if CaseEqual(s,'no') then Result := 1;
  if CaseEqual(s,'b')  or CaseEqual(s,'c') or CaseEqual(s,'nae') then Result := 2;
  if CaseEqual(s,'ae') or CaseEqual(s,'nb') or CaseEqual(s,'nc') then Result := 3;
  if CaseEqual(s,'e')  or CaseEqual(s,'z') then Result := 4;
  if CaseEqual(s,'ne') or CaseEqual(s,'nz') then Result := 5;
  if CaseEqual(s,'be') or CaseEqual(s,'na') then Result := 6;
  if CaseEqual(s,'a')  or CaseEqual(s,'nbe') then Result := 7;
  if CaseEqual(s,'s')  then Result := 8;
  if CaseEqual(s,'ns') then Result := 9;
  if CaseEqual(s,'p')  or CaseEqual(s,'pe') then Result := 10;
  if CaseEqual(s,'np') or CaseEqual(s,'po') then Result := 11;
  if CaseEqual(s,'l')  or CaseEqual(s,'nge') then Result := 12;
  if CaseEqual(s,'ge') or CaseEqual(s,'nl') then Result := 13;
  if CaseEqual(s,'le') or CaseEqual(s,'ng') then Result := 14;
  if CaseEqual(s,'g')  or CaseEqual(s,'nle') then Result := 15;
end;

{ Returns the tail of s after a known prefix (prefixLen chars), e.g. 'setnz'
  with prefixLen 3 -> 'nz'. }
function AsmTail(const s: AnsiString; prefixLen: Integer): AnsiString;
var i: Integer; r: AnsiString;
begin
  r := '';
  for i := prefixLen + 1 to Length(s) do AppendChar(r, s[i]);
  Result := r;
end;

function AsmStartsWith(const s, pre: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if Length(s) < Length(pre) then Exit;
  for i := 1 to Length(pre) do
    if (s[i] <> pre[i]) and (Chr(Ord(s[i]) or 32) <> Chr(Ord(pre[i]) or 32)) then Exit;
  Result := True;
end;

{ Encode a two-operand ALU instruction sharing the standard /r encoding.
  rmReg = base opcode for "r/m, reg" form (e.g. mov=$89, add=$01);
  regRm = base opcode for "reg, r/m" form (e.g. mov=$8B, add=$03);
  immExt = /digit for the 81 imm form, or -1 if imm form unsupported. }
procedure AsmEncodeALU(rmReg, regRm, immExt: Integer);
var opSize, rf, rh, r2: Integer;
begin
  { dest=reg, src=reg : use rm,reg form (reg field = src, rm = dest) }
  if (AsmOpKind[0] = AOP_REG) and (AsmOpKind[1] = AOP_REG) then
  begin
    opSize := AsmOpSizeOf(2);
    rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 0);
    if opSize = 1 then AsmB(rmReg - 1) else AsmB(rmReg);
    AsmB($C0 or ((rf and 7) * 8) or (AsmOpReg[0] and 7));
    Exit;
  end;
  { dest=reg, src=mem/global/memr : reg,r/m form (reg field = dest reg, rm = mem) }
  if (AsmOpKind[0] = AOP_REG) and ((AsmOpKind[1] = AOP_MEM) or (AsmOpKind[1] = AOP_GLOBAL) or (AsmOpKind[1] = AOP_MEMR)) then
  begin
    opSize := AsmOpSize[0];
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    if opSize = 1 then AsmB(regRm - 1) else AsmB(regRm);
    AsmModRM(rf, 1);
    Exit;
  end;
  { dest=mem/global/memr, src=reg : rm,reg form }
  if ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_MEMR)) and (AsmOpKind[1] = AOP_REG) then
  begin
    opSize := AsmOpSize[1];
    rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 0);
    if opSize = 1 then AsmB(rmReg - 1) else AsmB(rmReg);
    AsmModRM(rf, 0);
    Exit;
  end;
  { dest=reg/mem/global/memr, src=imm : 81 /ext id (or C7 /0 handled by caller for mov) }
  if ((AsmOpKind[0] = AOP_REG) or (AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_MEMR)) and (AsmOpKind[1] = AOP_IMM) then
  begin
    if immExt < 0 then Error('asm: immediate form not supported for this mnemonic');
    opSize := AsmOpSizeOf(1);
    AsmPrefixAndREX(opSize, 0, 0, 0);  { /ext is ModRM only: never REX }
    if opSize = 1 then AsmB($80) else AsmB($81);
    AsmModRM(immExt, 0);
    if opSize = 1 then AsmB(Integer(AsmOpVal[1] and $FF))
    else if opSize = 2 then AsmI16(AsmOpVal[1])
    else AsmI32(AsmOpVal[1]);
    Exit;
  end;
  Error('asm: unsupported operand combination');
end;

{ mov has its own opcodes (88/89 store, 8A/8B load, C7 /0 imm, B8+r imm64). }
procedure AsmEncodeMov;
var opSize, rf, rh: Integer;
begin
  if (AsmOpKind[0] = AOP_REG) and (AsmOpKind[1] = AOP_IMM) then
  begin
    EncToAsmBuffer := True;
    x64_mov_reg_imm(AsmOpSize[0], AsmOpReg[0], AsmOpVal[1]);
    EncToAsmBuffer := False;
    Exit;
  end;
  if (AsmOpKind[0] = AOP_MEM) and (AsmOpKind[1] = AOP_IMM) then
  begin
    EncToAsmBuffer := True;
    x64_mov_mem_imm(AsmOpSizeOf(1), rRBP, AsmOpVal[0], AsmOpVal[1], True);
    EncToAsmBuffer := False;
    Exit;
  end;
  if ((AsmOpKind[0] = AOP_MEMR) or (AsmOpKind[0] = AOP_GLOBAL)) and (AsmOpKind[1] = AOP_IMM) then
  begin
    { C6 /0 imm8 (1-byte) or C7 /0 imm32. Goes through the generic
      AsmModRM/AsmPrefixAndREX (which both now handle AOP_MEMR) instead of
      x64_mov_mem_imm, which hardcodes an [rbp+disp] base. A GLOBAL (a C
      template's `movl $1, sym(%rip)`) takes the same path: AsmModRM records
      its fixup, and EmitGlobRef sees the C6/C7 opcode and counts the
      immediate behind it. Not the word form: 66 C7 carries two bytes where
      EmitGlobRef would count four. feature-c-inline-asm-int3-not-and-rainyday-units }
    opSize := AsmOpSizeOf(1);
    if (AsmOpKind[0] = AOP_GLOBAL) and (opSize = 2) then
      Error('asm: a 16-bit store of an immediate to a global is not supported -- go through a register');
    AsmPrefixAndREX(opSize, 0, 0, 0);
    if opSize = 1 then AsmB($C6) else AsmB($C7);
    AsmModRM(0, 0);
    if opSize = 1 then AsmB(Integer(AsmOpVal[1] and $FF))
    else if opSize = 2 then AsmI16(AsmOpVal[1])
    else AsmI32(AsmOpVal[1]);
    Exit;
  end;
  AsmEncodeALU($89, $8B, -1);
end;

{ Forward decls for the per-instruction dispatcher. }
function AsmEncodeOneNamed(const mn: AnsiString; mnLine: Integer): Boolean; forward;

{ ---- Scalar SSE for INLINE asm ------------------------------------------

  There are three x86 encoders in this compiler and they are not the same table:

    asmfront.inc  standalone `.asm` FILES, encoding through lib/asmcore
    asmenc.inc    Pascal inline `asm ... end`   <- here
    asmtext.inc   compiler-emitted EmitAsmX64

  asmtext has had scalar SSE for months; this one had NONE, which is why
  `asm movsd xmm0, x end` in Pascal answered "unknown instruction" even though
  the register names resolved fine (AsmRegNum has known xmm0..15 at size 16 all
  along). The ticket read that as one gap and it was two.

  The prefix/opcode table below is deliberately the SAME data as asmtext.inc's
  SSE arm -- F2 for *sd, F3 for *ss, 66 for the packed-logical and compare
  forms, none for xorps -- because these are x86 facts, not a policy either
  encoder gets to choose. If one gains an opcode the other should too.
  (feature-inline-asm-xmm-operands, phase 1) }
{ The SSE2 / SSSE3 / SSE4.1 packed-integer ops, all `66 0F [esc] op /r`,
  xmm <- xmm/m128 (pixman's intrinsics, which lib/crtl's <emmintrin.h> and
  <tmmintrin.h> write as inline asm). esc is 0 for the two-byte map, $38 for
  the three-byte one. The shifts here are the by-xmm-count forms; the
  by-immediate ones are AsmSseShiftImm's (the encoder tries those first when
  the source is an immediate). feature-c-x86-simd-intrinsics-for-pixman }
function AsmSseIntOp(const mn: AnsiString; var esc, op: Integer): Boolean;
const
  N2 = ' paddb:FC paddw:FD paddusb:DC paddusw:DD paddsb:EC paddsw:ED' +
       ' psubb:F8 psubw:F9 psubusb:D8 psubusw:D9 psubsb:E8 psubsw:E9' +
       ' pmullw:D5 pmulhw:E5 pmulhuw:E4 pmuludq:F4 pmaddwd:F5 psadbw:F6' +
       ' packsswb:63 packssdw:6B packuswb:67' +
       ' punpcklbw:60 punpcklwd:61 punpckldq:62 punpcklqdq:6C' +
       ' punpckhbw:68 punpckhwd:69 punpckhdq:6A punpckhqdq:6D' +
       ' pcmpeqb:74 pcmpeqw:75 pcmpeqd:76 pcmpgtb:64 pcmpgtw:65 pcmpgtd:66' +
       ' pavgb:E0 pavgw:E3 pminub:DA pmaxub:DE pminsw:EA pmaxsw:EE' +
       ' psrlw:D1 psrld:D2 psrlq:D3 psraw:E1 psrad:E2 psllw:F1 pslld:F2 psllq:F3 ';
  N3 = ' pmaddubsw:04 pmulhrsw:0B phaddw:01 phaddd:02 pabsb:1C pabsw:1D pabsd:1E' +
       ' packusdw:2B pcmpeqq:29 pminsd:39 pminud:3B pmaxsd:3D pmaxud:3F pmulld:40' +
       ' pminuw:3A pmaxuw:3E pminsb:38 pmaxsb:3C' +
       ' phaddsw:03 phsubw:05 phsubd:06 phsubsw:07 psignb:08 psignw:09 psignd:0A' +
       ' pblendvb:10 blendvps:14 blendvpd:15 ptest:17' +
       ' pmovsxbw:20 pmovsxbd:21 pmovsxbq:22 pmovsxwd:23 pmovsxwq:24 pmovsxdq:25' +
       ' pmovzxbw:30 pmovzxbd:31 pmovzxbq:32 pmovzxwd:33 pmovzxwq:34 pmovzxdq:35' +
       ' pmuldq:28 pcmpgtq:37 phminposuw:41' +
       ' aesimc:DB aesenc:DC aesenclast:DD aesdec:DE aesdeclast:DF ';
var k: Integer; key, hx: AnsiString;
  function H(c: Char): Integer;
  begin
    if c <= '9' then H := Ord(c) - Ord('0') else H := Ord(c) - Ord('A') + 10;
  end;
begin
  Result := False; esc := 0; op := 0;
  key := ' ' + LowerCase(mn) + ':';
  k := Pos(key, N2);
  if k > 0 then
  begin
    hx := Copy(N2, k + Length(key), 2); op := H(hx[1]) * 16 + H(hx[2]); Result := True; Exit;
  end;
  k := Pos(key, N3);
  if k > 0 then
  begin
    hx := Copy(N3, k + Length(key), 2); esc := $38; op := H(hx[1]) * 16 + H(hx[2]); Result := True;
  end;
end;

{ The `66 0F 3A op /r ib` forms, xmm <- xmm/m128 with an immediate: SSE4.1's
  rounds, blends and dot products, SSE4.2's string compares, AES-NI's key
  schedule step and the carry-less multiply. -1 for any other name.
  feature-c-float16-complex-in-gccs-immintrin }
function AsmSseImmOp(const mn: AnsiString): Integer;
begin
  Result := -1;
  if      CaseEqual(mn,'palignr')    then Result := $0F
  else if CaseEqual(mn,'roundps')    then Result := $08
  else if CaseEqual(mn,'roundpd')    then Result := $09
  else if CaseEqual(mn,'roundss')    then Result := $0A
  else if CaseEqual(mn,'roundsd')    then Result := $0B
  else if CaseEqual(mn,'blendps')    then Result := $0C
  else if CaseEqual(mn,'blendpd')    then Result := $0D
  else if CaseEqual(mn,'pblendw')    then Result := $0E
  else if CaseEqual(mn,'insertps')   then Result := $21
  else if CaseEqual(mn,'dpps')       then Result := $40
  else if CaseEqual(mn,'dppd')       then Result := $41
  else if CaseEqual(mn,'mpsadbw')    then Result := $42
  else if CaseEqual(mn,'pclmulqdq')  then Result := $44
  else if CaseEqual(mn,'pcmpestrm')  then Result := $60
  else if CaseEqual(mn,'pcmpestri')  then Result := $61
  else if CaseEqual(mn,'pcmpistrm')  then Result := $62
  else if CaseEqual(mn,'pcmpistri')  then Result := $63
  else if CaseEqual(mn,'aeskeygenassist') then Result := $DF;
end;

function AsmSseOpcode(const mn: AnsiString; var pfx, op: Integer): Boolean;
begin
  Result := True;
  pfx := $F2;
  if      CaseEqual(mn,'movsd')    then op := $10
  else if CaseEqual(mn,'movss')    then begin pfx := $F3; op := $10; end
  else if CaseEqual(mn,'addsd')    then op := $58
  else if CaseEqual(mn,'addss')    then begin pfx := $F3; op := $58; end
  else if CaseEqual(mn,'subsd')    then op := $5C
  else if CaseEqual(mn,'subss')    then begin pfx := $F3; op := $5C; end
  else if CaseEqual(mn,'mulsd')    then op := $59
  else if CaseEqual(mn,'mulss')    then begin pfx := $F3; op := $59; end
  else if CaseEqual(mn,'divsd')    then op := $5E
  else if CaseEqual(mn,'divss')    then begin pfx := $F3; op := $5E; end
  else if CaseEqual(mn,'sqrtsd')   then op := $51
  else if CaseEqual(mn,'comisd')   then begin pfx := $66; op := $2F; end
  else if CaseEqual(mn,'ucomisd')  then begin pfx := $66; op := $2E; end
  else if CaseEqual(mn,'cvtsd2ss') then op := $5A
  else if CaseEqual(mn,'cvtss2sd') then begin pfx := $F3; op := $5A; end
  else if CaseEqual(mn,'xorpd')    then begin pfx := $66; op := $57; end
  else if CaseEqual(mn,'xorps')    then begin pfx := 0;   op := $57; end
  else if CaseEqual(mn,'andpd')    then begin pfx := $66; op := $54; end
  else if CaseEqual(mn,'andnpd')   then begin pfx := $66; op := $55; end
  else if CaseEqual(mn,'orpd')     then begin pfx := $66; op := $56; end
  else if CaseEqual(mn,'pxor')     then begin pfx := $66; op := $EF; end
  { PACKED doubles (phase 3). Same encoders as the scalar forms with the $66
    prefix -- that is the whole difference, which is why these are parameter
    values here rather than a second dispatch. movapd/movupd differ from each
    other only in alignment requirement, not encoding shape: both have a
    distinct STORE opcode one above the load ($29 / $11). }
  else if CaseEqual(mn,'addpd')    then begin pfx := $66; op := $58; end
  else if CaseEqual(mn,'subpd')    then begin pfx := $66; op := $5C; end
  else if CaseEqual(mn,'mulpd')    then begin pfx := $66; op := $59; end
  else if CaseEqual(mn,'divpd')    then begin pfx := $66; op := $5E; end
  else if CaseEqual(mn,'sqrtpd')   then begin pfx := $66; op := $51; end
  else if CaseEqual(mn,'maxpd')    then begin pfx := $66; op := $5F; end
  else if CaseEqual(mn,'minpd')    then begin pfx := $66; op := $5D; end
  else if CaseEqual(mn,'unpcklpd') then begin pfx := $66; op := $14; end
  else if CaseEqual(mn,'unpckhpd') then begin pfx := $66; op := $15; end
  else if CaseEqual(mn,'movapd')   then begin pfx := $66; op := $28; end
  else if CaseEqual(mn,'movupd')   then begin pfx := $66; op := $10; end
  { the packed-single moves, no prefix: drm's __memcpy_ntdqa stores with
    movaps. feature-asm-movntdqa-and-movaps }
  else if CaseEqual(mn,'movaps')   then begin pfx := 0; op := $28; end
  else if CaseEqual(mn,'movups')   then begin pfx := 0; op := $10; end
  { SSE2 INTEGER moves and logic (mbedTLS's aesni.c, its inline-asm path:
    feature-c-inline-asm-sse-and-aes-ni). movdqu is F3, movdqa 66, the same
    6F load / 7F store pair; the logic forms are 66-prefixed like pxor. }
  else if CaseEqual(mn,'movdqu')   then begin pfx := $F3; op := $6F; end
  else if CaseEqual(mn,'movdqa')   then begin pfx := $66; op := $6F; end
  else if CaseEqual(mn,'por')      then begin pfx := $66; op := $EB; end
  else if CaseEqual(mn,'pand')     then begin pfx := $66; op := $DB; end
  else if CaseEqual(mn,'pandn')    then begin pfx := $66; op := $DF; end
  { packed integer add/sub (libgcrypt's sha256-intel-shaext.c, GRUB).
    feature-c-inline-asm-ssse3-and-sha-ni }
  else if CaseEqual(mn,'paddd')    then begin pfx := $66; op := $FE; end
  else if CaseEqual(mn,'paddq')    then begin pfx := $66; op := $D4; end
  else if CaseEqual(mn,'psubd')    then begin pfx := $66; op := $FA; end
  else if CaseEqual(mn,'psubq')    then begin pfx := $66; op := $FB; end
  { the rest of the float set gcc writes for float, double and their packed
    forms (gcc 4.7.4's libgcc and its own output). Same xmm <- xmm/mem shape.
    feature-gas-x87-for-gcc-4-7-4 }
  else if CaseEqual(mn,'sqrtss')   then begin pfx := $F3; op := $51; end
  else if CaseEqual(mn,'sqrtps')   then begin pfx := 0;   op := $51; end
  else if CaseEqual(mn,'comiss')   then begin pfx := 0;   op := $2F; end
  else if CaseEqual(mn,'ucomiss')  then begin pfx := 0;   op := $2E; end
  else if CaseEqual(mn,'andps')    then begin pfx := 0;   op := $54; end
  else if CaseEqual(mn,'andnps')   then begin pfx := 0;   op := $55; end
  else if CaseEqual(mn,'orps')     then begin pfx := 0;   op := $56; end
  else if CaseEqual(mn,'maxsd')    then begin pfx := $F2; op := $5F; end
  else if CaseEqual(mn,'maxss')    then begin pfx := $F3; op := $5F; end
  else if CaseEqual(mn,'maxps')    then begin pfx := 0;   op := $5F; end
  else if CaseEqual(mn,'minsd')    then begin pfx := $F2; op := $5D; end
  else if CaseEqual(mn,'minss')    then begin pfx := $F3; op := $5D; end
  else if CaseEqual(mn,'minps')    then begin pfx := 0;   op := $5D; end
  else if CaseEqual(mn,'addps')    then begin pfx := 0;   op := $58; end
  else if CaseEqual(mn,'subps')    then begin pfx := 0;   op := $5C; end
  else if CaseEqual(mn,'mulps')    then begin pfx := 0;   op := $59; end
  else if CaseEqual(mn,'divps')    then begin pfx := 0;   op := $5E; end
  else if CaseEqual(mn,'unpcklps') then begin pfx := 0;   op := $14; end
  else if CaseEqual(mn,'unpckhps') then begin pfx := 0;   op := $15; end
  else if CaseEqual(mn,'cvtps2pd') then begin pfx := 0;   op := $5A; end
  else if CaseEqual(mn,'cvtpd2ps') then begin pfx := $66; op := $5A; end
  else if CaseEqual(mn,'cvtdq2ps') then begin pfx := 0;   op := $5B; end
  else if CaseEqual(mn,'cvtps2dq') then begin pfx := $66; op := $5B; end
  else if CaseEqual(mn,'cvttps2dq') then begin pfx := $F3; op := $5B; end
  else if CaseEqual(mn,'cvtdq2pd') then begin pfx := $F3; op := $E6; end
  else if CaseEqual(mn,'cvttpd2dq') then begin pfx := $66; op := $E6; end
  else if CaseEqual(mn,'cvtpd2dq') then begin pfx := $F2; op := $E6; end
  else if CaseEqual(mn,'movhlps')  then begin pfx := 0;   op := $12; end
  else if CaseEqual(mn,'movlhps')  then begin pfx := 0;   op := $16; end
  { the half-register loads: the same opcodes as movhlps/movlhps with a
    memory operand (the store forms are one above, in AsmSseStoreOp).
    gcc 14's libgcc builds generic-morestack.c through these }
  else if CaseEqual(mn,'movlps')   then begin pfx := 0;   op := $12; end
  else if CaseEqual(mn,'movhps')   then begin pfx := 0;   op := $16; end
  else if CaseEqual(mn,'movlpd')   then begin pfx := $66; op := $12; end
  else if CaseEqual(mn,'movhpd')   then begin pfx := $66; op := $16; end
  { SSE3's, and the reciprocal estimates: crtl's <pmmintrin.h>, <xmmintrin.h> }
  else if CaseEqual(mn,'rcpps') then begin pfx := 0; op := $53; end
  else if CaseEqual(mn,'rcpss') then begin pfx := $F3; op := $53; end
  else if CaseEqual(mn,'rsqrtps') then begin pfx := 0; op := $52; end
  else if CaseEqual(mn,'rsqrtss') then begin pfx := $F3; op := $52; end
  else if CaseEqual(mn,'haddps') then begin pfx := $F2; op := $7C; end
  else if CaseEqual(mn,'haddpd') then begin pfx := $66; op := $7C; end
  else if CaseEqual(mn,'hsubps') then begin pfx := $F2; op := $7D; end
  else if CaseEqual(mn,'hsubpd') then begin pfx := $66; op := $7D; end
  else if CaseEqual(mn,'addsubps') then begin pfx := $F2; op := $D0; end
  else if CaseEqual(mn,'addsubpd') then begin pfx := $66; op := $D0; end
  else if CaseEqual(mn,'movsldup') then begin pfx := $F3; op := $12; end
  else if CaseEqual(mn,'movshdup') then begin pfx := $F3; op := $16; end
  else if CaseEqual(mn,'movddup') then begin pfx := $F2; op := $12; end
  else begin op := 0; Result := False; end;
end;

{ The SSE2 shifts by an immediate: 66 0F 71/72/73 /ext ib, the register
  in ModRM.rm and the operation in ModRM.reg (w = 71, d = 72, q and the
  whole-register dq byte shifts = 73). }
function AsmSseShiftImm(const mn: AnsiString; var op, ext: Integer): Boolean;
begin
  Result := True;
  if      CaseEqual(mn,'psrlw')  then begin op := $71; ext := 2; end
  else if CaseEqual(mn,'psraw')  then begin op := $71; ext := 4; end
  else if CaseEqual(mn,'psllw')  then begin op := $71; ext := 6; end
  else if CaseEqual(mn,'psrld')  then begin op := $72; ext := 2; end
  else if CaseEqual(mn,'psrad')  then begin op := $72; ext := 4; end
  else if CaseEqual(mn,'pslld')  then begin op := $72; ext := 6; end
  else if CaseEqual(mn,'psrlq')  then begin op := $73; ext := 2; end
  else if CaseEqual(mn,'psrldq') then begin op := $73; ext := 3; end
  else if CaseEqual(mn,'psllq')  then begin op := $73; ext := 6; end
  else if CaseEqual(mn,'pslldq') then begin op := $73; ext := 7; end
  else begin op := 0; ext := 0; Result := False; end;
end;

{ The MOVES are the only SSE forms with a store direction, and each has its own
  store opcode rather than reusing the load one with swapped operands. Returning
  False for everything else is what makes `addpd mem, xmm` an error instead of a
  silently wrong encoding. }
function AsmSseStoreOp(const mn: AnsiString; var op: Integer): Boolean;
begin
  Result := True;
  if      CaseEqual(mn,'movsd')  then op := $11
  else if CaseEqual(mn,'movss')  then op := $11
  else if CaseEqual(mn,'movupd') then op := $11
  else if CaseEqual(mn,'movapd') then op := $29
  else if CaseEqual(mn,'movaps') then op := $29
  else if CaseEqual(mn,'movups') then op := $11
  else if CaseEqual(mn,'movdqu') then op := $7F
  else if CaseEqual(mn,'movdqa') then op := $7F
  else if CaseEqual(mn,'movlps') or CaseEqual(mn,'movlpd') then op := $13
  else if CaseEqual(mn,'movhps') or CaseEqual(mn,'movhpd') then op := $17
  else begin op := 0; Result := False; end;
end;

{ Emit `<pfx> <REX> 0F <op> <modrm>` with modrm.reg = xmmReg and r/m = the
  operand in rmSlot. opSize is 8 ONLY for the conversion forms that need REX.W
  (a 64-bit GP side); every pure-xmm form passes 4, which makes AsmPrefixAndREX
  emit no W bit and no $66 -- the $66 an SSE form wants is the PREFIX above,
  emitted before REX, and letting the size logic also produce one would encode a
  different instruction. }
procedure AsmSseEmit(pfx, op, xmmReg, rmSlot, opSize: Integer);
var hi: Integer;
begin
  if pfx <> 0 then AsmB(pfx);
  hi := 0; if xmmReg >= 8 then hi := 1;
  AsmPrefixAndREX(opSize, xmmReg and 7, hi, rmSlot);
  AsmB($0F); AsmB(op);
  AsmModRM(xmmReg and 7, rmSlot);
end;

{ ---- VEX prefix, the AVX encoding form -----------------------------------

  VEX replaces the legacy `<prefix> <REX> 0F <op>` chain with a self-contained
  2- or 3-byte prefix that also carries a SECOND source register, which is what
  makes the AVX forms non-destructive: `vaddpd d, a, b` leaves a and b alone
  where `addpd d, b` overwrites d.

  Field packing, both forms:
      2-byte:  C5  [ R  vvvv  L  pp ]
      3-byte:  C4  [ RXB  mmmmm ]  [ W  vvvv  L  pp ]
  where
      R/X/B  are the REX bits, INVERTED (1 = not extended)
      vvvv   is the extra source register, INVERTED (so "no register" is 1111)
      L      0 = 128-bit (xmm), 1 = 256-bit (ymm)   <- read from operand SIZE
      pp     00 none, 01 = $66, 10 = $F3, 11 = $F2  <- the legacy prefix, folded in
      mmmmm  1 = 0F map, 2 = 0F38, 3 = 0F3A         <- the legacy escape bytes

  The two forms are not a style choice: the 2-byte form can only express
  X=B=1 (unextended), W=0 and the 0F map, so anything using r8-r15/xmm8-15 in
  the r/m or index slot, needing REX.W, or living in the 0F38/0F3A maps MUST
  use 3 bytes. Choosing wrongly does not error -- it encodes a different
  instruction. AsmVex below picks the short form only when all of those hold,
  which is exactly what gas does, so the output is comparable byte for byte. }
procedure AsmVex(pp, mmmmm, w, l, regField, vvvv, rmSlot: Integer);
var r, x, b, byte1, byte2: Integer;
begin
  { R/X/B come from the operands and are stored INVERTED in the prefix. }
  r := 1; if regField >= 8 then r := 0;
  x := 1; b := 1;
  if AsmOpKind[rmSlot] = AOP_MEMR then
  begin
    if AsmOpReg[rmSlot] >= 8 then b := 0;
    if AsmOpIndex[rmSlot] >= 8 then x := 0;
  end
  else if AsmOpKind[rmSlot] = AOP_REG then
  begin
    if AsmOpReg[rmSlot] >= 8 then b := 0;
  end;

  if (x = 1) and (b = 1) and (w = 0) and (mmmmm = 1) then
  begin
    { 2-byte form }
    AsmB($C5);
    byte1 := (r shl 7) or (((not vvvv) and $0F) shl 3) or (l shl 2) or pp;
    AsmB(byte1 and $FF);
  end
  else
  begin
    AsmB($C4);
    byte1 := (r shl 7) or (x shl 6) or (b shl 5) or (mmmmm and $1F);
    AsmB(byte1 and $FF);
    byte2 := (w shl 7) or (((not vvvv) and $0F) shl 3) or (l shl 2) or pp;
    AsmB(byte2 and $FF);
  end;
end;

{ Emit a full VEX instruction: prefix, opcode, ModRM.

  `vvvv` is the extra source REGISTER NUMBER, and for a two-operand form that
  has no extra source it must be **0**, not 15. The prefix stores the field
  INVERTED, so the "unused" all-ones field (1111) is what register 0 encodes
  to; passing 15 inverts to 0000, which names xmm0 as a source and silently
  encodes a different instruction. Caught by the gas diff on vmovapd, where
  c5 fd became c5 85. Use VEX_NO_VVVV rather than a bare 0 so the intent is
  visible at the call site. }
const VEX_NO_VVVV = 0;   { see the note above: 0 inverts to the all-ones "unused" field }

procedure AsmVexEmit(pp, mmmmm, w, l, op, regField, vvvv, rmSlot: Integer);
begin
  AsmVex(pp, mmmmm, w, l, regField, vvvv, rmSlot);
  AsmB(op);
  AsmModRM(regField and 7, rmSlot);
end;

{ L bit from an operand's size: 32 (ymm) = 256-bit, anything else 128-bit. }
function AsmVexL(sz: Integer): Integer;
begin
  if sz = 32 then AsmVexL := 1 else AsmVexL := 0;
end;

{ ---- AVX/AVX2 integer forms, and the AVX-512 ones Linux's blake2s needs ----

  Linux 6.18's sha256-avx-asm.S, sha256-avx2-asm.S and blake2s-core.S
  (feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15). vX for an SSE
  integer op X is X's opcode under VEX: the 66 prefix as pp=1, the same map
  (0F or 0F38), the first source in vvvv, L from the destination. Shapes,
  in Intel order (op0 the destination):
    vpaddd  d, s1, s2         d = ModRM.reg, s1 = vvvv, s2 = r/m
    vpsrld  d, s, imm8        d = vvvv, /n, s = r/m           (71/72/73)
    vpshufd d, s, imm8        d = reg, s = r/m                 (70, pp by name)
    vpalignr d, s1, s2, imm8  as the first, in the 0F3A map, imm8 last
    vextracti128 d, s, imm8   d = r/m, s = ModRM.reg, L = 1
    vpmovzxbd d, s            d = reg, s = r/m, no vvvv
  vmovd/vmovq move between an xmm and a GP register (W says 64) or memory.
  EVEX (vprord, vprold, vpermi2d/q): registers only, xmm0-15/ymm0-15, no
  masking, which is all blake2s_compress_avx512 writes. }
function AsmAvxIntBase(const b: AnsiString; var map, op: Integer): Boolean;
var esc: Integer;
begin
  Result := True; map := 1; op := 0; esc := 0;
  if      b = 'pxor'  then op := $EF
  else if b = 'por'   then op := $EB
  else if b = 'pand'  then op := $DB
  else if b = 'pandn' then op := $DF
  else if b = 'paddd' then op := $FE
  else if b = 'paddq' then op := $D4
  else if b = 'psubd' then op := $FA
  else if b = 'psubq' then op := $FB
  else if b = 'pshufb' then begin map := 2; op := $00; end
  else if AsmSseIntOp(b, esc, op) then begin if esc = $38 then map := 2; end
  else Result := False;
end;

function AsmAvxShiftImm(const b: AnsiString; var op, ext: Integer): Boolean;
begin
  Result := True;
  if      b = 'psrlw'  then begin op := $71; ext := 2; end
  else if b = 'psraw'  then begin op := $71; ext := 4; end
  else if b = 'psllw'  then begin op := $71; ext := 6; end
  else if b = 'psrld'  then begin op := $72; ext := 2; end
  else if b = 'psrad'  then begin op := $72; ext := 4; end
  else if b = 'pslld'  then begin op := $72; ext := 6; end
  else if b = 'psrlq'  then begin op := $73; ext := 2; end
  else if b = 'psllq'  then begin op := $73; ext := 6; end
  else if b = 'psrldq' then begin op := $73; ext := 3; end
  else if b = 'pslldq' then begin op := $73; ext := 7; end
  else Result := False;
end;

function AsmAvx4Imm(const b: AnsiString; var op, lfix: Integer): Boolean;
begin
  Result := True; lfix := -1;
  if      b = 'perm2i128'  then begin op := $46; lfix := 1; end
  else if b = 'perm2f128'  then begin op := $06; lfix := 1; end
  else if b = 'inserti128' then begin op := $38; lfix := 1; end
  else if b = 'insertf128' then begin op := $18; lfix := 1; end
  else if b = 'pblendd'    then op := $02
  else if b = 'palignr'    then op := $0F
  else if b = 'pblendw'    then op := $0E
  else if b = 'blendps'    then op := $0C
  else if b = 'blendpd'    then op := $0D
  else if b = 'mpsadbw'    then op := $42
  else if b = 'pclmulqdq'  then op := $44
  else Result := False;
end;

{ the names AsmAvxInt takes, for the AT&T reader's list }
function AsmAvxIntKnown(const mn: AnsiString): Boolean;
var b: AnsiString; m, o, e: Integer;
begin
  Result := False;
  if CaseEqual(mn, 'rorx') then b := 'rorx'
  else if CaseEqual(mn, 'andn') then b := 'andn'
  else
  begin
    if (Length(mn) < 3) or not ((mn[1] = 'v') or (mn[1] = 'V')) then Exit;
    b := LowerCase(Copy(mn, 2, Length(mn) - 1));
  end;
  Result := (b = 'prord') or (b = 'prold') or (b = 'permi2d') or (b = 'permi2q') or
            (b = 'movd') or (b = 'movq') or (b = 'pshufd') or (b = 'pshufhw') or (b = 'pshuflw') or
            (b = 'extracti128') or (b = 'extractf128') or (b = 'rorx') or (b = 'andn') or
            AsmAvxShiftImm(b, o, e) or AsmAvx4Imm(b, o, e) or AsmAvxIntBase(b, m, o);
end;

{ EVEX, register operands only: 62 [R X B R' 0 mm] [W vvvv 1 pp] [z L'L b V' aaa] op ModRM }
procedure AsmEvexReg(pp, mm, w, l, op, regField, vvvv, rmReg: Integer);
var p0: Integer;
begin
  if (regField > 15) or (vvvv > 15) or (rmReg > 15) then Error('asm: EVEX registers above 15 are not supported');
  AsmB($62);
  p0 := $50 or mm;                           { X and R' set: no index, a register below 16 }
  if regField < 8 then p0 := p0 or $80;
  if rmReg < 8 then p0 := p0 or $20;
  AsmB(p0);
  AsmB((w shl 7) or (((not vvvv) and $0F) shl 3) or 4 or pp);
  AsmB((l shl 5) or 8);
  AsmB(op);
  AsmB($C0 or ((regField and 7) shl 3) or (rmReg and 7));
end;

function AsmAvxInt(const mn: AnsiString; nops: Integer): Boolean;
var b: AnsiString; map, op, ext, l, lfix, pp, w: Integer;
  function Imm(k: Integer): Integer;
  begin
    if AsmOpKind[k] <> AOP_IMM then Error('asm: ' + mn + ': the last operand must be an immediate');
    Imm := Integer(AsmOpVal[k] and $FF);
  end;
  function IsX(k: Integer): Boolean;
  begin
    IsX := (AsmOpKind[k] = AOP_REG) and (AsmOpSize[k] >= 16);
  end;
begin
  Result := False;
  if CaseEqual(mn, 'rorx') then b := 'rorx'
  else if CaseEqual(mn, 'andn') then b := 'andn'
  else
  begin
    if (Length(mn) < 3) or not ((mn[1] = 'v') or (mn[1] = 'V')) then Exit;
    b := LowerCase(Copy(mn, 2, Length(mn) - 1));
  end;
  if not AsmAvxIntKnown(mn) then Exit;
  Result := True;
  l := AsmVexL(AsmOpSize[0]);
  if (b = 'prord') or (b = 'prold') then
  begin
    if (nops <> 3) or not IsX(0) or not IsX(1) then Error('asm: ' + mn + ' takes $imm, a register, a register');
    if b = 'prord' then ext := 0 else ext := 1;
    AsmEvexReg(1, 1, 0, l, $72, ext, AsmOpReg[0], AsmOpReg[1]);
    AsmB(Imm(2));
    Exit;
  end;
  if (b = 'permi2d') or (b = 'permi2q') then
  begin
    if (nops <> 3) or not IsX(0) or not IsX(1) or not IsX(2) then Error('asm: ' + mn + ' takes three registers');
    if b = 'permi2q' then w := 1 else w := 0;
    AsmEvexReg(1, 2, w, l, $76, AsmOpReg[0], AsmOpReg[1], AsmOpReg[2]);
    Exit;
  end;
  if (b = 'movd') or (b = 'movq') then
  begin
    if nops <> 2 then Error('asm: ' + mn + ' needs two operands');
    if b = 'movq' then w := 1 else w := 0;
    if IsX(0) and IsX(1) then
    begin
      if w = 0 then Error('asm: vmovd needs a general register or memory');
      AsmVexEmit(2, 1, 0, 0, $7E, AsmOpReg[0], VEX_NO_VVVV, 1);
    end
    else if IsX(0) and (AsmOpKind[1] = AOP_REG) then AsmVexEmit(1, 1, w, 0, $6E, AsmOpReg[0], VEX_NO_VVVV, 1)
    else if IsX(1) and (AsmOpKind[0] = AOP_REG) then AsmVexEmit(1, 1, w, 0, $7E, AsmOpReg[1], VEX_NO_VVVV, 0)
    else if IsX(0) then
    begin
      if w = 1 then AsmVexEmit(2, 1, 0, 0, $7E, AsmOpReg[0], VEX_NO_VVVV, 1)
      else AsmVexEmit(1, 1, 0, 0, $6E, AsmOpReg[0], VEX_NO_VVVV, 1);
    end
    else if IsX(1) then
    begin
      if w = 1 then AsmVexEmit(1, 1, 0, 0, $D6, AsmOpReg[1], VEX_NO_VVVV, 0)
      else AsmVexEmit(1, 1, 0, 0, $7E, AsmOpReg[1], VEX_NO_VVVV, 0);
    end
    else Error('asm: unsupported ' + mn + ' operand form');
    Exit;
  end;
  if b = 'rorx' then
  begin
    { BMI2: VEX.LZ.F2.0F3A.W0/W1 F0 /r ib, general registers }
    if (nops <> 3) or (AsmOpKind[0] <> AOP_REG) then Error('asm: rorx takes $imm, a source, a register');
    if AsmOpSize[0] = 8 then w := 1 else w := 0;
    AsmVexEmit(3, 3, w, 0, $F0, AsmOpReg[0], VEX_NO_VVVV, 1);
    AsmB(Imm(2));
    Exit;
  end;
  if b = 'andn' then
  begin
    { BMI1: VEX.LZ.0F38.W0/W1 F2 /r, dest = ~src1 & src2: the first
      source in vvvv, the second the r/m. Linux's lib/crypto (sha) code.
      feature-nodisx-linux-recipe }
    if (nops <> 3) or (AsmOpKind[0] <> AOP_REG) or (AsmOpKind[1] <> AOP_REG) then
      Error('asm: andn takes a register or memory, a register, a register');
    if AsmOpSize[0] = 8 then w := 1 else w := 0;
    AsmVexEmit(0, 2, w, 0, $F2, AsmOpReg[0], AsmOpReg[1], 2);
    Exit;
  end;
  if (b = 'extracti128') or (b = 'extractf128') then
  begin
    if (nops <> 3) or not IsX(1) then Error('asm: ' + mn + ' takes $imm, a ymm register, an xmm register or memory');
    if b = 'extracti128' then op := $39 else op := $19;
    AsmVexEmit(1, 3, 0, 1, op, AsmOpReg[1], VEX_NO_VVVV, 0);
    AsmB(Imm(2));
    Exit;
  end;
  if (nops = 3) and (AsmOpKind[2] = AOP_IMM) and AsmAvxShiftImm(b, op, ext) then
  begin
    if not IsX(0) then Error('asm: ' + mn + ' needs a vector destination');
    AsmVexEmit(1, 1, 0, l, op, ext, AsmOpReg[0], 1);
    AsmB(Imm(2));
    Exit;
  end;
  if (b = 'pshufd') or (b = 'pshufhw') or (b = 'pshuflw') then
  begin
    if (nops <> 3) or not IsX(0) then Error('asm: ' + mn + ' takes $imm, a source, a vector register');
    if b = 'pshufd' then pp := 1 else if b = 'pshufhw' then pp := 2 else pp := 3;
    AsmVexEmit(pp, 1, 0, l, $70, AsmOpReg[0], VEX_NO_VVVV, 1);
    AsmB(Imm(2));
    Exit;
  end;
  if AsmAvx4Imm(b, op, lfix) then
  begin
    if (nops <> 4) or not IsX(0) or not IsX(1) then Error('asm: ' + mn + ' takes $imm, a source, a register, a register');
    if lfix >= 0 then l := lfix;
    AsmVexEmit(1, 3, 0, l, op, AsmOpReg[0], AsmOpReg[1], 2);
    AsmB(Imm(3));
    Exit;
  end;
  if AsmAvxIntBase(b, map, op) then
  begin
    if not IsX(0) then Error('asm: ' + mn + ' needs a vector destination');
    if nops = 3 then
    begin
      if not IsX(1) then Error('asm: ' + mn + ': the middle operand must be a register');
      AsmVexEmit(1, map, 0, l, op, AsmOpReg[0], AsmOpReg[1], 2);
    end
    else if nops = 2 then AsmVexEmit(1, map, 0, l, op, AsmOpReg[0], VEX_NO_VVVV, 1)
    else Error('asm: ' + mn + ' needs two or three operands');
    Exit;
  end;
  Result := False;
end;

{ The AVX packed-double set that maps 1:1 onto the SSE opcodes -- same opcode
  byte, same $66 prefix folded into pp, with the extra non-destructive source.
  Kept separate from AsmSseOpcode because the v-forms take THREE operands and
  sharing the table would hide that. }
function AsmAvxOpcode(const mn: AnsiString; var op: Integer): Boolean;
begin
  Result := True;
  if      CaseEqual(mn,'vaddpd')    then op := $58
  else if CaseEqual(mn,'vsubpd')    then op := $5C
  else if CaseEqual(mn,'vmulpd')    then op := $59
  else if CaseEqual(mn,'vdivpd')    then op := $5E
  else if CaseEqual(mn,'vmaxpd')    then op := $5F
  else if CaseEqual(mn,'vminpd')    then op := $5D
  else if CaseEqual(mn,'vandpd')    then op := $54
  else if CaseEqual(mn,'vandnpd')   then op := $55
  else if CaseEqual(mn,'vorpd')     then op := $56
  else if CaseEqual(mn,'vxorpd')    then op := $57
  else if CaseEqual(mn,'vunpcklpd') then op := $14
  else if CaseEqual(mn,'vunpckhpd') then op := $15
  else begin op := 0; Result := False; end;
end;

{ 8 only when the GP side of a conversion is 64-bit; a mem operand with no
  size keyword reports 0, which must not become REX.W. }
function AsmSseGpWidth(sz: Integer): Integer;
begin
  if sz = 8 then AsmSseGpWidth := 8 else AsmSseGpWidth := 4;
end;

{ ---- system instructions, for kernel code ---------------------------------

  What a freestanding x86-64 kernel needs from inline asm (Gibux's io.h, x86.h
  and cpu.c): interrupt flag and halt, port I/O, MSRs, the descriptor-table
  loads, TLB invalidation, the far/interrupt returns, and moves to and from
  the segment and control registers. Byte layouts checked against GNU as
  (binutils 2.46) on this box -- see test/casm_kernel_system_instructions.c.

  x86-64 ONLY. The i386 text sink (AttKnows386) does not list these, so an
  i386 C file using them is refused by name rather than encoded as x86-64
  bytes; nothing 32-bit has asked for them. }
function AsmSystemOp(const mn: AnsiString; nops: Integer): Boolean;
var dataSlot, portSlot, sz, ext, rm, cr, rf, rh: Integer;
begin
  Result := True;
  if nops = 0 then
  begin
    if CaseEqual(mn,'cli')     then begin AsmB($FA); Exit; end;
    if CaseEqual(mn,'sti')     then begin AsmB($FB); Exit; end;
    if CaseEqual(mn,'hlt')     then begin AsmB($F4); Exit; end;
    if CaseEqual(mn,'rdmsr')   then begin AsmB($0F); AsmB($32); Exit; end;
    if CaseEqual(mn,'wrmsr')   then begin AsmB($0F); AsmB($30); Exit; end;
    if CaseEqual(mn,'swapgs')  then begin AsmB($0F); AsmB($01); AsmB($F8); Exit; end;
    { SMAP: stac/clac set and clear EFLAGS.AC around a kernel's user-memory
      access (Rainyday ticket 0024). 0F 01 CB / 0F 01 CA. }
    if CaseEqual(mn,'stac')    then begin AsmB($0F); AsmB($01); AsmB($CB); Exit; end;
    if CaseEqual(mn,'clac')    then begin AsmB($0F); AsmB($01); AsmB($CA); Exit; end;
    if CaseEqual(mn,'iretq')   then begin AsmB($48); AsmB($CF); Exit; end;
    if CaseEqual(mn,'lretq')   then begin AsmB($48); AsmB($CB); Exit; end;
    if CaseEqual(mn,'sysretq') then begin AsmB($48); AsmB($0F); AsmB($07); Exit; end;
    { rdtscp: edx:eax = TSC, ecx = IA32_TSC_AUX (Linux puts the CPU number
      there). 0F 01 F9. }
    if CaseEqual(mn,'rdtscp')  then begin AsmB($0F); AsmB($01); AsmB($F9); Exit; end;
    { protection keys (Linux's read_pkru/write_pkru): eax = PKRU, ecx = edx
      = 0. 0F 01 EE / 0F 01 EF. And CET's landing pads (alternative.c's
      selftests), F3 0F 1E FA / FB. }
    if CaseEqual(mn,'rdpkru')  then begin AsmB($0F); AsmB($01); AsmB($EE); Exit; end;
    if CaseEqual(mn,'wrpkru')  then begin AsmB($0F); AsmB($01); AsmB($EF); Exit; end;
    if CaseEqual(mn,'endbr64') then begin AsmB($F3); AsmB($0F); AsmB($1E); AsmB($FA); Exit; end;
    if CaseEqual(mn,'endbr32') then begin AsmB($F3); AsmB($0F); AsmB($1E); AsmB($FB); Exit; end;
    { NetBSD x86/include/cpufunc.h (rump g26): the x87 control ops, the cache
      and task-switch privileged ops, rdpmc and monitor/mwait. The "f" forms
      without n are the n form behind an fwait (9B), as gas assembles them.
      feature-c-inline-asm-x87-and-system-instructions }
    if CaseEqual(mn,'fnclex')  then begin AsmB($DB); AsmB($E2); Exit; end;
    if CaseEqual(mn,'fclex')   then begin AsmB($9B); AsmB($DB); AsmB($E2); Exit; end;
    if CaseEqual(mn,'finit')   then begin AsmB($9B); AsmB($DB); AsmB($E3); Exit; end;
    if CaseEqual(mn,'fwait') or CaseEqual(mn,'wait') then begin AsmB($9B); Exit; end;
    if CaseEqual(mn,'clts')    then begin AsmB($0F); AsmB($06); Exit; end;
    if CaseEqual(mn,'invd')    then begin AsmB($0F); AsmB($08); Exit; end;
    if CaseEqual(mn,'wbinvd')  then begin AsmB($0F); AsmB($09); Exit; end;
    if CaseEqual(mn,'rdpmc')   then begin AsmB($0F); AsmB($33); Exit; end;
    if CaseEqual(mn,'monitor') then begin AsmB($0F); AsmB($01); AsmB($C8); Exit; end;
    if CaseEqual(mn,'mwait')   then begin AsmB($0F); AsmB($01); AsmB($C9); Exit; end;
    { AMD's monitorx/mwaitx (Linux's arch/x86/lib/delay.c, mwait.h), and the
      other operand-less forms gasfront.inc already takes for a .S
      bug-c-inline-asm-has-no-monitorx-mwaitx }
    if CaseEqual(mn,'monitorx') then begin AsmB($0F); AsmB($01); AsmB($FA); Exit; end;
    if CaseEqual(mn,'mwaitx')   then begin AsmB($0F); AsmB($01); AsmB($FB); Exit; end;
    if CaseEqual(mn,'serialize') then begin AsmB($0F); AsmB($01); AsmB($E8); Exit; end;
    if CaseEqual(mn,'wbnoinvd') then begin AsmB($F3); AsmB($0F); AsmB($09); Exit; end;
    if CaseEqual(mn,'vmcall')   then begin AsmB($0F); AsmB($01); AsmB($C1); Exit; end;
    if CaseEqual(mn,'vmmcall')  then begin AsmB($0F); AsmB($01); AsmB($D9); Exit; end;
    { pushf/popf are 64-bit in long mode with no REX; gas spells them pushfq }
    if CaseEqual(mn,'pushfq') or CaseEqual(mn,'pushf') then begin AsmB($9C); Exit; end;
    if CaseEqual(mn,'popfq') or CaseEqual(mn,'popf') then begin AsmB($9D); Exit; end;
  end;

  { fnstsw %ax: DF E0, the only register form of the status-word store }
  if (CaseEqual(mn,'fnstsw') or CaseEqual(mn,'fstsw')) and (nops = 1) and
     (AsmOpKind[0] = AOP_REG) then
  begin
    if (AsmOpReg[0] <> 0) or (AsmOpSize[0] <> 2) then
      Error('asm: ' + mn + ' stores to %ax or to memory only');
    if CaseEqual(mn,'fstsw') then AsmB($9B);
    AsmB($DF); AsmB($E0);
    Exit;
  end;
  { x87 environment and control-word memory ops: opcode byte + /digit, no REX.W.
    fnstcw D9 /7, fldcw D9 /5, fnstenv D9 /6, fldenv D9 /4, fnstsw DD /7,
    fnsave DD /6, frstor DD /4; the non-n spellings add the fwait. }
  ext := -1; rm := 0;
  if CaseEqual(mn,'fnstcw') or CaseEqual(mn,'fstcw') then begin rm := $D9; ext := 7; end
  else if CaseEqual(mn,'fldcw') then begin rm := $D9; ext := 5; end
  else if CaseEqual(mn,'fnstenv') or CaseEqual(mn,'fstenv') then begin rm := $D9; ext := 6; end
  else if CaseEqual(mn,'fldenv') then begin rm := $D9; ext := 4; end
  else if CaseEqual(mn,'fnstsw') or CaseEqual(mn,'fstsw') then begin rm := $DD; ext := 7; end
  else if CaseEqual(mn,'fnsave') or CaseEqual(mn,'fsave') then begin rm := $DD; ext := 6; end
  else if CaseEqual(mn,'frstor') then begin rm := $DD; ext := 4; end
  { the 80-bit loads and stores: fldt = fld m80 (DB /5), fstpt = fstp m80
    (DB /7). libffi's x86/unix64.S returns and receives long double through
    them. feature-gas-what-libffi-x86-assembly-needs }
  else if CaseEqual(mn,'fldt') then begin rm := $DB; ext := 5; end
  else if CaseEqual(mn,'fstpt') then begin rm := $DB; ext := 7; end;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    if CaseEqual(mn,'fstcw') or CaseEqual(mn,'fstenv') or CaseEqual(mn,'fstsw')
       or CaseEqual(mn,'fsave') then AsmB($9B);
    AsmPrefixAndREX(0, ext, 0, 0);
    AsmB(rm);
    AsmModRM(ext, 0);
    Exit;
  end;

  { rdpid r64: F3 (REX.B) 0F C7 /7, register only. The F3 is a mandatory
    prefix and must come BEFORE the REX byte, so it is emitted first. }
  if CaseEqual(mn,'rdpid') and (nops = 1) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: rdpid takes a register');
    AsmB($F3);
    if AsmOpReg[0] >= 8 then AsmB($41);
    AsmB($0F); AsmB($C7);
    AsmB($C0 or (7 shl 3) or (AsmOpReg[0] and 7));
    Exit;
  end;

  { str / sldt: 0F 00 /1 and /0. A 16-bit register destination takes 66; a
    32- or 64-bit one takes no width prefix at all, because the selector is
    zero-extended into the full register either way -- gas encodes `str %rax`
    as `str %eax` (0F 00 C8, no REX.W), and so does this. A memory destination
    is always 16 bits and takes no prefix.
    sgdt / sidt: 0F 01 /0 and /1, memory only (the 10-byte pseudo-descriptor
    in long mode). Gibux reads its TSS selector with `str` to find the CPU. }
  ext := -1;
  if CaseEqual(mn,'sldt') then ext := 0
  else if CaseEqual(mn,'str') then ext := 1;
  if (ext >= 0) and (nops = 1) then
  begin
    if AsmOpKind[0] = AOP_REG then
    begin
      sz := AsmOpSize[0];
      if sz = 2 then AsmB($66);
      if AsmOpReg[0] >= 8 then AsmB($41);
      AsmB($0F); AsmB($00);
      AsmB($C0 or (ext shl 3) or (AsmOpReg[0] and 7));
    end
    else
    begin
      AsmPrefixAndREX(0, ext, 0, 0);
      AsmB($0F); AsmB($00);
      AsmModRM(ext, 0);
    end;
    Exit;
  end;
  ext := -1;
  if CaseEqual(mn,'sgdt') then ext := 0
  else if CaseEqual(mn,'sidt') then ext := 1;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    AsmPrefixAndREX(0, ext, 0, 0);
    AsmB($0F); AsmB($01);
    AsmModRM(ext, 0);
    Exit;
  end;

  { in/out. Intel order (slot 0 = destination): `in al, dx` / `out dx, al`.
    The data register must be al/ax/eax -- the instruction has no other
    form -- and the port is dx or an 8-bit immediate. }
  if (CaseEqual(mn,'in') or CaseEqual(mn,'out')) and (nops = 2) then
  begin
    if CaseEqual(mn,'in') then begin dataSlot := 0; portSlot := 1; end
    else begin dataSlot := 1; portSlot := 0; end;
    if (AsmOpKind[dataSlot] <> AOP_REG) or (AsmOpReg[dataSlot] <> 0) or
       not ((AsmOpSize[dataSlot] = 1) or (AsmOpSize[dataSlot] = 2) or (AsmOpSize[dataSlot] = 4)) then
      Error('asm: ' + mn + ' moves data through al, ax or eax only');
    sz := AsmOpSize[dataSlot];
    if sz = 2 then AsmB($66);
    if (AsmOpKind[portSlot] = AOP_REG) and (AsmOpReg[portSlot] = 2) and (AsmOpSize[portSlot] = 2) then
    begin
      if CaseEqual(mn,'in') then begin if sz = 1 then AsmB($EC) else AsmB($ED); end
      else begin if sz = 1 then AsmB($EE) else AsmB($EF); end;
    end
    else if AsmOpKind[portSlot] = AOP_IMM then
    begin
      if (AsmOpVal[portSlot] < 0) or (AsmOpVal[portSlot] > 255) then
        Error('asm: ' + mn + ' port immediate must be 0..255 — use dx for a wider port');
      if CaseEqual(mn,'in') then begin if sz = 1 then AsmB($E4) else AsmB($E5); end
      else begin if sz = 1 then AsmB($E6) else AsmB($E7); end;
      AsmB(Integer(AsmOpVal[portSlot]));
    end
    else
      Error('asm: ' + mn + ' port must be dx or an 8-bit immediate');
    Exit;
  end;

  { FPU/SSE state: fxsave64/fxrstor64 = REX.W 0F AE /0 and /1, ldmxcsr m32 =
    0F AE /2, fninit = DB E3. A kernel saves user FP state with these. }
  if CaseEqual(mn,'fninit') and (nops = 0) then begin AsmB($DB); AsmB($E3); Exit; end;
  ext := -1;
  if CaseEqual(mn,'fxsave64') then ext := 0
  else if CaseEqual(mn,'fxrstor64') then ext := 1
  else if CaseEqual(mn,'fxsave') then ext := 8
  else if CaseEqual(mn,'fxrstor') then ext := 9
  else if CaseEqual(mn,'ldmxcsr') then ext := 10
  else if CaseEqual(mn,'stmxcsr') then ext := 11;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    if ext < 2 then AsmPrefixAndREX(8, ext, 0, 0)
    else AsmPrefixAndREX(0, ext and 7, 0, 0);
    AsmB($0F); AsmB($AE);
    if ext < 8 then AsmModRM(ext, 0)
    else if ext < 10 then AsmModRM(ext - 8, 0)
    else AsmModRM(ext - 8, 0);
    Exit;
  end;

  { rdrand /6, rdseed /7: 0F C7 with a REGISTER operand (mod=11); CF=1 means
    the value is valid. Width from the register: 66 for 16-bit, REX.W for
    64-bit. Gibux's kernel entropy source. }
  if (CaseEqual(mn,'rdrand') or CaseEqual(mn,'rdseed')) and (nops = 1) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: ' + mn + ' needs a register operand');
    if not ((AsmOpSize[0] = 2) or (AsmOpSize[0] = 4) or (AsmOpSize[0] = 8)) then
      Error('asm: ' + mn + ' needs a 16-, 32- or 64-bit register');
    if AsmOpSize[0] = 2 then AsmB($66);
    if (AsmOpSize[0] = 8) or (AsmOpReg[0] >= 8) then
      AsmB($40 or (Ord(AsmOpSize[0] = 8) shl 3) or Ord(AsmOpReg[0] >= 8));
    AsmB($0F); AsmB($C7);
    if CaseEqual(mn,'rdrand') then AsmB($C0 or (6 shl 3) or (AsmOpReg[0] and 7))
    else AsmB($C0 or (7 shl 3) or (AsmOpReg[0] and 7));
    Exit;
  end;

  { Cache-line write-back (Gibux VT-d: page-table lines for an IOMMU that does
    not snoop). clflush is 0F AE /7; clflushopt and clwb are the same opcode
    under a 66 prefix, /7 and /6. Memory operand only; the 66 goes before any
    REX the address needs. }
  ext := -1;
  if CaseEqual(mn,'clflush') then ext := 7
  else if CaseEqual(mn,'clflushopt') then ext := 7 + 16
  else if CaseEqual(mn,'clwb') then ext := 6 + 16;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    if (ext and 16) <> 0 then AsmB($66);
    AsmPrefixAndREX(0, ext and 7, 0, 0);
    AsmB($0F); AsmB($AE);
    AsmModRM(ext and 7, 0);
    Exit;
  end;

  { A far jump or call through memory, `ljmpl *%0` (Linux's
    machine_real_restart jumps to the real-mode trampoline through a
    m16:32): FF /5 and FF /3. The suffix is the offset's width: w a 66
    (from the mnemonic, as the operand keeps its C width), l (or none)
    the 32-bit default; gas has no q form without rex64. }
  if (CaseEqual(mn,'ljmp') or CaseEqual(mn,'lcall')) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand (the immediate form is not encoded)');
    if CaseEqual(mn,'ljmp') then ext := 5 else ext := 3;
    AsmPrefixAndREX(0, ext, 0, 0);   { a w suffix's 66 went out in AttParse }
    AsmB($FF);
    AsmModRM(ext, 0);
    Exit;
  end;

  { cmpxchg8b m64 = 0F C7 /1, cmpxchg16b m128 = REX.W 0F C7 /1: compare
    edx:eax (rdx:rax) with the memory, store ecx:ebx (rcx:rbx) if equal.
    Memory operand only; a lock goes in front as its own prefix. Linux's
    this_cpu_cmpxchg128 (kernel/unwind/deferred.c, mm/slub.c).
    feature-nodisx-linux-recipe }
  if (CaseEqual(mn,'cmpxchg8b') or CaseEqual(mn,'cmpxchg16b')) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    if CaseEqual(mn,'cmpxchg16b') then AsmPrefixAndREX(8, 1, 0, 0)
    else AsmPrefixAndREX(0, 1, 0, 0);
    AsmB($0F); AsmB($C7);
    AsmModRM(1, 0);
    Exit;
  end;

  { Prefetch hints (gcc's __builtin_prefetch; gcc 14's libbacktrace elf.c
    compiled by g++ 4.8.5 and assembled here): prefetchnta/t0/t1/t2 are
    0F 18 /0../3, prefetch and prefetchw 0F 0D /0 and /1. Memory operand only. }
  ext := -1;
  if CaseEqual(mn,'prefetchnta') then ext := 0
  else if CaseEqual(mn,'prefetcht0') then ext := 1
  else if CaseEqual(mn,'prefetcht1') then ext := 2
  else if CaseEqual(mn,'prefetcht2') then ext := 3
  else if CaseEqual(mn,'prefetch') then ext := 0 + 16
  else if CaseEqual(mn,'prefetchw') then ext := 1 + 16;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    AsmPrefixAndREX(0, ext and 7, 0, 0);
    AsmB($0F);
    if (ext and 16) <> 0 then AsmB($0D) else AsmB($18);
    AsmModRM(ext and 7, 0);
    Exit;
  end;

  { XSAVE family (Gibux: per-process xsave areas). xsave /4, xrstor /5,
    xsaveopt /6 are 0F AE; xsavec is 0F C7 /4. The 64 spellings add REX.W,
    which only changes the layout of the x87 FIP/FDP words in the legacy area.
    The component bitmap is edx:eax, so the template's only operand is the
    area; the constraints put the mask in eax/edx, as with gcc. }
  ext := -1;
  if CaseEqual(mn,'xsave64') then ext := 4 + 16
  else if CaseEqual(mn,'xrstor64') then ext := 5 + 16
  else if CaseEqual(mn,'xsaveopt64') then ext := 6 + 16
  else if CaseEqual(mn,'xsavec64') then ext := 4 + 16 + 32
  else if CaseEqual(mn,'xsave') then ext := 4
  else if CaseEqual(mn,'xrstor') then ext := 5
  else if CaseEqual(mn,'xsaveopt') then ext := 6
  else if CaseEqual(mn,'xsavec') then ext := 4 + 32
  { the supervisor forms, 0F C7 /5 and /3 (Linux's xstate save/restore) }
  else if CaseEqual(mn,'xsaves64') then ext := 5 + 16 + 32
  else if CaseEqual(mn,'xrstors64') then ext := 3 + 16 + 32
  else if CaseEqual(mn,'xsaves') then ext := 5 + 32
  else if CaseEqual(mn,'xrstors') then ext := 3 + 32;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    if (ext and 16) <> 0 then AsmPrefixAndREX(8, ext and 7, 0, 0)
    else AsmPrefixAndREX(0, ext and 7, 0, 0);
    AsmB($0F);
    if (ext and 32) <> 0 then AsmB($C7) else AsmB($AE);
    AsmModRM(ext and 7, 0);
    Exit;
  end;

  { 0F 01 /2 lgdt, /3 lidt, /7 invlpg: a memory operand only. 0F 00 /3 ltr
    takes r/m16; a register is accepted at any width, as gas does. }
  ext := -1;
  if CaseEqual(mn,'lgdt') then ext := 2
  else if CaseEqual(mn,'lidt') then ext := 3
  else if CaseEqual(mn,'invlpg') then ext := 7;
  if (ext >= 0) and (nops = 1) then
  begin
    if not ((AsmOpKind[0] = AOP_MEM) or (AsmOpKind[0] = AOP_MEMR) or
            (AsmOpKind[0] = AOP_GLOBAL) or (AsmOpKind[0] = AOP_RIPLBL)) then
      Error('asm: ' + mn + ' needs a memory operand');
    AsmPrefixAndREX(0, ext, 0, 0);
    AsmB($0F); AsmB($01);
    AsmModRM(ext, 0);
    Exit;
  end;
  { lldt r/m16: 0F 00 /2, ltr's sibling (NetBSD cpufunc.h) }
  if CaseEqual(mn,'lldt') and (nops = 1) then
  begin
    if AsmOpKind[0] = AOP_REG then
    begin
      if AsmOpReg[0] >= 8 then AsmB($41);
      AsmB($0F); AsmB($00);
      AsmB($C0 or (2 shl 3) or (AsmOpReg[0] and 7));
    end
    else
    begin
      AsmPrefixAndREX(0, 2, 0, 0);
      AsmB($0F); AsmB($00);
      AsmModRM(2, 0);
    end;
    Exit;
  end;
  { rdfsbase /0, rdgsbase /1, wrfsbase /2, wrgsbase /3: F3 (REX.W) 0F AE,
    a general register only. verw /5 and verr /4: 0F 00, r/m16 as ltr.
    lsl and lar r, r/m: 0F 03 and 0F 02, no REX.W (gas writes none).
    feature-nodisx-linux-6-18-built-by-the-ladder-gcc-15 }
  ext := -1;
  if CaseEqual(mn,'rdfsbase') then ext := 0
  else if CaseEqual(mn,'rdgsbase') then ext := 1
  else if CaseEqual(mn,'wrfsbase') then ext := 2
  else if CaseEqual(mn,'wrgsbase') then ext := 3;
  if (ext >= 0) and (nops = 1) then
  begin
    if (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] < 4) then
      Error('asm: ' + mn + ' needs a 32- or 64-bit general register');
    AsmB($F3);
    AsmPrefixAndREX(AsmOpSize[0], ext, 0, 0);
    AsmB($0F); AsmB($AE);
    AsmModRM(ext, 0);
    Exit;
  end;
  ext := -1;
  if CaseEqual(mn,'verw') then ext := 5
  else if CaseEqual(mn,'verr') then ext := 4;
  if (ext >= 0) and (nops = 1) then
  begin
    if AsmOpKind[0] = AOP_REG then
    begin
      if AsmOpReg[0] >= 8 then AsmB($41);
      AsmB($0F); AsmB($00);
      AsmB($C0 or (ext shl 3) or (AsmOpReg[0] and 7));
    end
    else
    begin
      AsmPrefixAndREX(0, ext, 0, 0);
      AsmB($0F); AsmB($00);
      AsmModRM(ext, 0);
    end;
    Exit;
  end;
  if (CaseEqual(mn,'lsl') or CaseEqual(mn,'lar')) and (nops = 2) then
  begin
    if (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] < 2) then
      Error('asm: ' + mn + ' needs a general register destination');
    { gas writes no REX.W even for a 64-bit destination: the limit and
      the access rights are 32 bits, zero-extended }
    sz := AsmOpSize[0];
    if sz = 8 then sz := 4;
    if AsmOpKind[1] = AOP_REG then AsmOpSize[1] := sz;
    AsmPrefixAndREX(sz, AsmOpReg[0] and 7, AsmOpReg[0] shr 3, 1);
    AsmB($0F);
    if CaseEqual(mn,'lsl') then AsmB($03) else AsmB($02);
    AsmModRM(AsmOpReg[0] and 7, 1);
    Exit;
  end;
  { movnti r32/r64 -> m: 0F C3 /r, the non-temporal store (Linux's
    __copy_user_nocache) }
  if (CaseEqual(mn,'movntdq') or CaseEqual(mn,'movntps') or CaseEqual(mn,'movntpd')) and (nops = 2) then
  begin
    if (AsmOpKind[0] = AOP_REG) or (AsmOpKind[1] <> AOP_REG) or (AsmOpSize[1] <> 16) then
      Error('asm: ' + mn + ' needs mem, xmm');
    if CaseEqual(mn,'movntdq') then AsmSseEmit($66, $E7, AsmOpReg[1], 0, 4)
    else if CaseEqual(mn,'movntpd') then AsmSseEmit($66, $2B, AsmOpReg[1], 0, 4)
    else AsmSseEmit(0, $2B, AsmOpReg[1], 0, 4);
    Exit;
  end;
  if CaseEqual(mn,'movnti') and (nops = 2) then
  begin
    if (AsmOpKind[1] <> AOP_REG) or (AsmOpSize[1] < 4) or (AsmOpKind[0] = AOP_REG) then
      Error('asm: movnti stores a 32- or 64-bit register to memory');
    AsmPrefixAndREX(AsmOpSize[1], AsmOpReg[1] and 7, AsmOpReg[1] shr 3, 0);
    AsmB($0F); AsmB($C3);
    AsmModRM(AsmOpReg[1] and 7, 0);
    Exit;
  end;
  if CaseEqual(mn,'ltr') and (nops = 1) then
  begin
    if AsmOpKind[0] = AOP_REG then
    begin
      if AsmOpReg[0] >= 8 then AsmB($41);
      AsmB($0F); AsmB($00);
      AsmB($C0 or (3 shl 3) or (AsmOpReg[0] and 7));
    end
    else
    begin
      AsmPrefixAndREX(0, 3, 0, 0);
      AsmB($0F); AsmB($00);
      AsmModRM(3, 0);
    end;
    Exit;
  end;

  { invpcid r64, m128: 66 0F 38 82 /r. The type is a 64-bit register in long
    mode without REX.W (gas emits none), and the 66 is a mandatory prefix,
    so it goes ahead of any REX -- AsmPrefixAndREX's size-2 arm puts it
    there and sets no W. Kernel TLB code (rump repro g20, NetBSD's
    x86/cpufunc.h). }
  if CaseEqual(mn,'invpcid') and (nops = 2) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: invpcid type must be a register');
    if not ((AsmOpKind[1] = AOP_MEM) or (AsmOpKind[1] = AOP_MEMR) or
            (AsmOpKind[1] = AOP_GLOBAL) or (AsmOpKind[1] = AOP_RIPLBL)) then
      Error('asm: invpcid descriptor must be a memory operand');
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(2, rf and 7, rh, 1);
    AsmB($0F); AsmB($38); AsmB($82);
    AsmModRM(rf and 7, 1);
    Exit;
  end;

  { mov to/from a segment register: 8E /r (load sreg) and 8C /r (store it).
    A general register is taken at any width and encoded without a size
    prefix, which is what gas emits for `movw %ax, %ds` (8e d8). }
  if CaseEqual(mn,'mov') and (nops = 2) and
     ((AsmOpKind[0] = AOP_SREG) or (AsmOpKind[1] = AOP_SREG)) then
  begin
    if AsmOpKind[0] = AOP_SREG then rm := 1 else rm := 0;
    if AsmOpKind[rm] = AOP_SREG then Error('asm: mov between two segment registers');
    if AsmOpKind[rm] = AOP_REG then
    begin
      if AsmOpReg[rm] >= 8 then AsmB($41);
      if rm = 1 then AsmB($8E) else AsmB($8C);
      AsmB($C0 or ((AsmOpReg[1 - rm] and 7) shl 3) or (AsmOpReg[rm] and 7));
    end
    else
    begin
      AsmPrefixAndREX(0, AsmOpReg[1 - rm], 0, rm);
      if rm = 1 then AsmB($8E) else AsmB($8C);
      AsmModRM(AsmOpReg[1 - rm], rm);
    end;
    Exit;
  end;

  { mov to/from a control register: 0F 22 /r (load crN) and 0F 20 /r (read
    it). Always a 64-bit general register in long mode, and no REX.W; REX.R
    names cr8, REX.B r8..r15. }
  if CaseEqual(mn,'mov') and (nops = 2) and
     ((AsmOpKind[0] = AOP_CREG) or (AsmOpKind[1] = AOP_CREG)) then
  begin
    if AsmOpKind[0] = AOP_CREG then begin cr := AsmOpReg[0]; rm := 1; end
    else begin cr := AsmOpReg[1]; rm := 0; end;
    if (AsmOpKind[rm] <> AOP_REG) or (AsmOpSize[rm] <> 8) then
      Error('asm: mov to or from a control register needs a 64-bit general register');
    if cr >= 16 then
    begin
      { a debug register (AttParseRegisterRef numbers drN as 16 + N):
        0F 23 /r loads it, 0F 21 /r reads it }
      cr := cr - 16;
      if AsmOpReg[rm] >= 8 then AsmB($41);
      AsmB($0F);
      if rm = 1 then AsmB($23) else AsmB($21);
      AsmB($C0 or ((cr and 7) shl 3) or (AsmOpReg[rm] and 7));
      Exit;
    end;
    if (cr >= 8) or (AsmOpReg[rm] >= 8) then
      AsmB($40 or (Ord(cr >= 8) shl 2) or Ord(AsmOpReg[rm] >= 8));
    AsmB($0F);
    if rm = 1 then AsmB($22) else AsmB($20);
    AsmB($C0 or ((cr and 7) shl 3) or (AsmOpReg[rm] and 7));
    Exit;
  end;
  Result := False;
end;

{ Encode a single instruction whose mnemonic is in mn and whose operands have
  already been parsed into AsmOp[0..nops-1]. Returns False if mnemonic unknown. }
{ The SSE compares with a predicate, 0F C2 /r ib: cmpss F3, cmpsd F2, cmpps
  (no prefix), cmppd 66, pred = -1 (the predicate is the imm8 operand); and
  gas's pseudo-ops cmp<pred><ss|sd|ps|pd>, the predicate in the name (eq lt
  le unord neq nlt nle ord = 0..7), which g++ 4.7.4 writes for libstdc++.
  feature-nodisx-gcc-4-7-4-built-by-pxx }
function AsmSseCmpForm(const mn: AnsiString; var pfx, pred: Integer): Boolean;
const preds: array[0..7] of AnsiString = ('eq', 'lt', 'le', 'unord', 'neq', 'nlt', 'nle', 'ord');
var m, suf, mid: AnsiString; i: Integer;
begin
  Result := False;
  m := LowerCase(mn);
  if (Length(m) < 5) or (Copy(m, 1, 3) <> 'cmp') then Exit;
  suf := Copy(m, Length(m) - 1, 2);
  if suf = 'ss' then pfx := $F3
  else if suf = 'sd' then pfx := $F2
  else if suf = 'ps' then pfx := 0
  else if suf = 'pd' then pfx := $66
  else Exit;
  mid := Copy(m, 4, Length(m) - 5);
  if mid = '' then begin pred := -1; Result := True; Exit; end;
  for i := 0 to 7 do
    if mid = preds[i] then begin pred := i; Result := True; Exit; end;
end;

function AsmDispatch(const mn: AnsiString; nops: Integer): Boolean;
var opSize, rf, rh, ext, cc, r2, vpp, vld, vst: Integer; ssePfx, sseOp, sseSt, k: Integer; tail: AnsiString;
begin
  Result := True;
  if AsmSystemOp(mn, nops) then Exit;

  { ---- 0-operand ---- }
  if CaseEqual(mn,'nop')     then begin AsmB($90); Exit; end;
  { counted from the start of the block, which has no alignment of its own }
  if CaseEqual(mn,'align') and PasSourceNow and (nops = 1) and (AsmOpKind[0] = AOP_IMM) then
  begin
    if (AsmOpVal[0] > 1) and (AsmOpVal[0] <= 64) then
      while AsmBytesCount mod AsmOpVal[0] <> 0 do AsmB($90);
    Exit;
  end;
  { pause = F3 90, a REP-prefixed nop. Named separately from `nop` because
    the prefix is the entire instruction: it is what tells the core this is
    a spin-wait, and dropping it leaves a correct-looking nop that burns a
    pipeline flush on every loop exit. SDL_atomic.h's own comment says some
    assemblers cannot spell REP NOP and it therefore writes `pause`. }
  if CaseEqual(mn,'pause')   then begin AsmB($F3); AsmB($90); Exit; end;
  if CaseEqual(mn,'ret')     then begin AsmB($C3); Exit; end;
  if CaseEqual(mn,'leave')   then begin AsmB($C9); Exit; end;
  if CaseEqual(mn,'syscall') then begin AsmB($0F); AsmB($05); Exit; end;
  if CaseEqual(mn,'cdq')     then begin AsmB($99); Exit; end;
  if CaseEqual(mn,'cqo')     then begin AsmB($48); AsmB($99); Exit; end;
  if CaseEqual(mn,'cdqe')    then begin AsmB($48); AsmB($98); Exit; end;
  if CaseEqual(mn,'cwde')    then begin AsmB($98); Exit; end;
  { cmc — complement carry. The one carry-flag op a chain actually needs:
    tls_sp_c32.c's sp_256_sub_8_p256_mod adds 1 and flips CF rather than
    subtracting ffffffffffffffff. clc/stc are deliberately NOT added beside it;
    nothing asks for them yet and an unused mnemonic is an untested one. }
  if CaseEqual(mn,'cmc')     then begin AsmB($F5); Exit; end;
  { int3 (CC, the one-byte breakpoint a debugger plants; not `int $3`, CD 03,
    which a tracer sees differently) and ud2 (0F 0B, the defined invalid
    opcode). Rainyday's ptracetest stops its child on an int3.
    feature-c-inline-asm-int3-not-and-rainyday-units }
  if CaseEqual(mn,'int3')    then begin AsmB($CC); Exit; end;
  if CaseEqual(mn,'ud2')     then begin AsmB($0F); AsmB($0B); Exit; end;
  { vzeroupper / vzeroall: VEX C5 F8 77 / C5 FC 77, clearing the upper ymm
    halves (or all of them) after AVX code, before SSE runs again. }
  if CaseEqual(mn,'vzeroupper') then begin AsmB($C5); AsmB($F8); AsmB($77); Exit; end;
  if CaseEqual(mn,'vzeroall')   then begin AsmB($C5); AsmB($FC); AsmB($77); Exit; end;
  { CPU feature discovery — see the twin block in asmtext.inc. cpuid clobbers
    eax/ebx/ecx/edx; xgetbv reads XCR<ecx> into edx:eax, which is how a program
    tells "the CPU has AVX" from "the OS actually saves the YMM state". Both
    encoders carry them, per this ticket's rule that a mnemonic lands in BOTH or
    the reason is written down. }
  if CaseEqual(mn,'cpuid')   then begin AsmB($0F); AsmB($A2); Exit; end;
  if CaseEqual(mn,'xgetbv')  then begin AsmB($0F); AsmB($01); AsmB($D0); Exit; end;
  { xsetbv writes XCR<ecx> := edx:eax (ring 0; a kernel enables AVX state with it). }
  if CaseEqual(mn,'xsetbv')  then begin AsmB($0F); AsmB($01); AsmB($D1); Exit; end;
  if CaseEqual(mn,'rdtsc')   then begin AsmB($0F); AsmB($31); Exit; end;
  { emms empties the x87/MMX tag word (Linux's kernel_fpu_begin_mask). }
  if CaseEqual(mn,'emms')    then begin AsmB($0F); AsmB($77); Exit; end;
  { The fences: 0F AE /5 /6 /7 with mod=11 (E8, F0, F8). }
  if CaseEqual(mn,'lfence')  then begin AsmB($0F); AsmB($AE); AsmB($E8); Exit; end;
  if CaseEqual(mn,'mfence')  then begin AsmB($0F); AsmB($AE); AsmB($F0); Exit; end;
  if CaseEqual(mn,'sfence')  then begin AsmB($0F); AsmB($AE); AsmB($F8); Exit; end;

  if CaseEqual(mn,'int') then
  begin
    if (nops <> 1) or (AsmOpKind[0] <> AOP_IMM) then Error('asm: int needs imm8');
    AsmB($CD); AsmB(Integer(AsmOpVal[0] and $FF)); Exit;
  end;

  { movntdqa xmm, m128: SSE4.1's non-temporal load, 66 0F 38 2A /r -- a
    three-byte opcode, so not AsmSseEmit's 0F <op>. Load only; the operand
    must be memory. drm_cache.c / i915_memcpy.c read write-combined memory
    with it. feature-asm-movntdqa-and-movaps }
  if CaseEqual(mn,'movntdqa') then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) or
       (AsmOpKind[1] = AOP_REG) or (AsmOpKind[1] = AOP_IMM) then
      Error('asm: movntdqa needs an xmm register and a memory operand');
    AsmB($66);
    sseSt := 0; if AsmOpReg[0] >= 8 then sseSt := 1;
    AsmPrefixAndREX(4, AsmOpReg[0] and 7, sseSt, 1);
    AsmB($0F); AsmB($38); AsmB($2A);
    AsmModRM(AsmOpReg[0] and 7, 1);
    Exit;
  end;

  { ---- packed integer SSE (66 0F [38] op /r) ---- }
  if not ((nops = 2) and (AsmOpKind[1] = AOP_IMM)) and AsmSseIntOp(mn, sseSt, sseOp) then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) or
       ((AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] <> 16)) then
      Error('asm: ' + mn + ' needs an xmm destination and an xmm or memory source');
    AsmB($66);
    if AsmOpReg[0] >= 8 then AsmPrefixAndREX(4, AsmOpReg[0] and 7, 1, 1)
    else AsmPrefixAndREX(4, AsmOpReg[0] and 7, 0, 1);
    AsmB($0F);
    if sseSt <> 0 then AsmB(sseSt);
    AsmB(sseOp);
    AsmModRM(AsmOpReg[0] and 7, 1);
    Exit;
  end;

  { pmovmskb r32, xmm (66 0F D7 /r) and pextrw r32, xmm, imm8 (66 0F C5 /r ib):
    the general register is ModRM.reg, the xmm is r/m.
    pinsrw xmm, r32/m16, imm8 (66 0F C4 /r ib): the xmm is ModRM.reg. }
  if CaseEqual(mn,'pmovmskb') or CaseEqual(mn,'pextrw') or CaseEqual(mn,'pinsrw') then
  begin
    if CaseEqual(mn,'pmovmskb') then begin sseOp := $D7; k := 2; end
    else if CaseEqual(mn,'pextrw') then begin sseOp := $C5; k := 3; end
    else begin sseOp := $C4; k := 3; end;
    if (nops <> k) or (AsmOpKind[0] <> AOP_REG) or ((k = 3) and (AsmOpKind[2] <> AOP_IMM)) then
      Error('asm: unsupported ' + mn + ' operand form');
    if sseOp = $C4 then
    begin
      if (AsmOpSize[0] <> 16) or ((AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] = 16)) then
        Error('asm: pinsrw needs an xmm destination and a general register or memory source');
    end
    else if (AsmOpSize[0] = 16) or (AsmOpKind[1] <> AOP_REG) or (AsmOpSize[1] <> 16) then
      Error('asm: ' + mn + ' needs a general register destination and an xmm source');
    AsmB($66);
    if AsmOpReg[0] >= 8 then AsmPrefixAndREX(4, AsmOpReg[0] and 7, 1, 1)
    else AsmPrefixAndREX(4, AsmOpReg[0] and 7, 0, 1);
    AsmB($0F); AsmB(sseOp);
    AsmModRM(AsmOpReg[0] and 7, 1);
    if k = 3 then AsmB(Integer(AsmOpVal[2] and $FF));
    Exit;
  end;

  { SSE4.1 pinsrb/d/q xmm, r/m, imm8 = 66 [REX.W] 0F 3A 20/22 /r ib (the
    xmm is ModRM.reg) and pextrb/d/q r/m, xmm, imm8 = 66 [REX.W] 0F 3A 14/16
    /r ib (the xmm is ModRM.reg, the destination the r/m). Linux's
    arch/x86/crypto. feature-nodisx-linux-recipe }
  if CaseEqual(mn,'pinsrb') or CaseEqual(mn,'pinsrd') or CaseEqual(mn,'pinsrq') or
     CaseEqual(mn,'pextrb') or CaseEqual(mn,'pextrd') or CaseEqual(mn,'pextrq') then
  begin
    if (nops <> 3) or (AsmOpKind[2] <> AOP_IMM) then Error('asm: ' + mn + ' takes $imm, two operands');
    if CaseEqual(Copy(mn, 1, 5), 'pinsr') then begin k := 0; ext := 1; end else begin k := 1; ext := 0; end;
    if (AsmOpKind[k] <> AOP_REG) or (AsmOpSize[k] <> 16) then
      Error('asm: ' + mn + ' needs an xmm register');
    case LowerCase(mn)[6] of
      'b': if k = 0 then sseOp := $20 else sseOp := $14;
      'd': if k = 0 then sseOp := $22 else sseOp := $16;
    else  if k = 0 then sseOp := $22 else sseOp := $16;
    end;
    AsmB($66);
    if CaseEqual(Copy(mn, 6, 1), 'q') then AsmPrefixAndREX(8, AsmOpReg[k] and 7, Ord(AsmOpReg[k] >= 8), ext)
    else AsmPrefixAndREX(4, AsmOpReg[k] and 7, Ord(AsmOpReg[k] >= 8), ext);
    AsmB($0F); AsmB($3A); AsmB(sseOp);
    AsmModRM(AsmOpReg[k] and 7, ext);
    AsmB(Integer(AsmOpVal[2] and $FF));
    Exit;
  end;

  { ---- scalar SSE ---- }
  if AsmSseOpcode(mn, ssePfx, sseOp) then
  begin
    if nops <> 2 then Error('asm: ' + mn + ' needs two operands');
    if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] = 16) then
      { xmm <- xmm/mem, the load-or-arithmetic direction }
      AsmSseEmit(ssePfx, sseOp, AsmOpReg[0], 1, 4)
    else if AsmSseStoreOp(mn, sseSt) and
            (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] = 16) then
      { mem <- xmm. Only the MOVES have a store direction, and it is a
        DIFFERENT OPCODE, not the same one with the operands swapped: $11 for
        movsd/movss/movupd, $29 for movapd. Getting this wrong encodes a load
        into the memory operand, which assembles clean and corrupts. }
      AsmSseEmit(ssePfx, sseSt, AsmOpReg[1], 0, 4)
    else
      Error('asm: unsupported ' + mn + ' operand form');
    Exit;
  end;

  { SSE2 shift by an immediate, `psllq xmm, imm8`: the register is ModRM.rm
    and ModRM.reg is the /ext that names the shift. }
  if AsmSseShiftImm(mn, sseOp, sseSt) then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) or
       (AsmOpKind[1] <> AOP_IMM) then
      Error('asm: ' + mn + ' needs an xmm register and an immediate');
    AsmB($66);
    AsmPrefixAndREX(4, sseSt, 0, 0);
    AsmB($0F); AsmB(sseOp);
    AsmModRM(sseSt, 0);
    AsmB(Integer(AsmOpVal[1] and $FF));
    Exit;
  end;

  { The three-byte-opcode SSE forms, xmm <- xmm/m128 (libgcrypt's
    sha256-intel-shaext.c, which GRUB builds): pshufb 66 0F 38 00, the SHA
    extensions sha256msg1/msg2 0F 38 CC/CD and sha256rnds2 0F 38 CB (its
    third operand is xmm0, implicit, not encoded); with an imm8, palignr
    66 0F 3A 0F and shufps 0F C6 (two-byte, but the same shape).
    feature-c-inline-asm-ssse3-and-sha-ni }
  sseSt := -1;
  if CaseEqual(mn,'pshufb') then begin ssePfx := $66; sseSt := $38; sseOp := $00; end
  else if CaseEqual(mn,'sha256msg1') then begin ssePfx := 0; sseSt := $38; sseOp := $CC; end
  else if CaseEqual(mn,'sha256msg2') then begin ssePfx := 0; sseSt := $38; sseOp := $CD; end
  else if CaseEqual(mn,'sha256rnds2') then begin ssePfx := 0; sseSt := $38; sseOp := $CB; end
  { SHA-1's: sha1nexte/msg1/msg2 0F 38 C8/C9/CA, sha1rnds4 0F 3A CC ib
    (Linux's lib/crypto/x86/sha1-ni-asm.S). feature-nodisx-linux-recipe }
  else if CaseEqual(mn,'sha1nexte') then begin ssePfx := 0; sseSt := $38; sseOp := $C8; end
  else if CaseEqual(mn,'sha1msg1') then begin ssePfx := 0; sseSt := $38; sseOp := $C9; end
  else if CaseEqual(mn,'sha1msg2') then begin ssePfx := 0; sseSt := $38; sseOp := $CA; end
  else if CaseEqual(mn,'sha1rnds4') then begin ssePfx := 0; sseSt := $3A; sseOp := $CC; end
  else if AsmSseImmOp(mn) >= 0 then begin ssePfx := $66; sseSt := $3A; sseOp := AsmSseImmOp(mn); end
  else if CaseEqual(mn,'shufps') then begin ssePfx := 0; sseSt := 0; sseOp := $C6; end
  else if CaseEqual(mn,'shufpd') then begin ssePfx := $66; sseSt := 0; sseOp := $C6; end;
  if sseSt >= 0 then
  begin
    if (nops < 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) or
       ((AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] <> 16)) or (AsmOpKind[1] = AOP_IMM) then
      Error('asm: ' + mn + ' needs an xmm destination and an xmm or memory source');
    if (sseSt = $3A) or (sseSt = 0) then
    begin
      if (nops <> 3) or (AsmOpKind[2] <> AOP_IMM) then
        Error('asm: ' + mn + ' needs an immediate as its last operand');
    end
    else if sseOp = $CB then
    begin
      { gas takes both spellings: with %xmm0 written, and without it }
      if (nops = 3) and ((AsmOpKind[2] <> AOP_REG) or (AsmOpSize[2] <> 16) or
         (AsmOpReg[2] <> 0)) then
        Error('asm: sha256rnds2 takes xmm0 as its implicit third operand');
      if (nops <> 2) and (nops <> 3) then
        Error('asm: sha256rnds2 needs two operands (xmm0 implicit) or three');
    end
    else if nops <> 2 then
      Error('asm: ' + mn + ' needs two operands');
    if ssePfx <> 0 then AsmB(ssePfx);
    if AsmOpReg[0] >= 8 then AsmPrefixAndREX(4, AsmOpReg[0] and 7, 1, 1)
    else AsmPrefixAndREX(4, AsmOpReg[0] and 7, 0, 1);
    AsmB($0F);
    if sseSt <> 0 then AsmB(sseSt);
    AsmB(sseOp);
    AsmModRM(AsmOpReg[0] and 7, 1);
    if (sseSt = $3A) or (sseSt = 0) then AsmB(Integer(AsmOpVal[2] and $FF));
    Exit;
  end;

  { pshufd xmm, xmm/m128, imm8: 66 0F 70 /r ib; pshuflw F2, pshufhw F3. }
  if CaseEqual(mn,'pshufd') or CaseEqual(mn,'pshuflw') or CaseEqual(mn,'pshufhw') then
  begin
    if (nops <> 3) or (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) or
       (AsmOpKind[2] <> AOP_IMM) then
      Error('asm: ' + mn + ' needs an xmm destination, an xmm or memory source and an immediate');
    if CaseEqual(mn,'pshuflw') then ssePfx := $F2
    else if CaseEqual(mn,'pshufhw') then ssePfx := $F3
    else ssePfx := $66;
    AsmSseEmit(ssePfx, $70, AsmOpReg[0], 1, 4);
    AsmB(Integer(AsmOpVal[2] and $FF));
    Exit;
  end;

  { ---- AVX (VEX-encoded) ----
    Three operands and non-destructive: `vaddpd d, a, b` computes a+b into d
    and leaves both sources alone. The middle operand rides in the prefix's
    vvvv field, NOT in ModRM -- that is the whole structural difference from
    the SSE forms above, and it is why these cannot share their dispatch.
    L (128 vs 256) is read from the DESTINATION's size, so `vaddpd ymm...`
    and `vaddpd xmm...` are the same line here. }
  if AsmAvxInt(mn, nops) then Exit;
  if AsmAvxOpcode(mn, sseOp) then
  begin
    if nops <> 3 then Error('asm: ' + mn + ' needs three operands (dest, src1, src2)');
    if AsmOpKind[1] <> AOP_REG then Error('asm: ' + mn + ' second operand must be a register');
    AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[0]), sseOp, AsmOpReg[0], AsmOpReg[1], 2);
    Exit;
  end;

  { vmovapd / vmovupd: two operands, so vvvv is unused and must be the all-ones
    "no register" encoding (15). Same load/store opcode split as the SSE forms. }
  if CaseEqual(mn,'vmovapd') or CaseEqual(mn,'vmovupd') then
  begin
    if nops <> 2 then Error('asm: ' + mn + ' needs two operands');
    if CaseEqual(mn,'vmovapd') then sseOp := $28 else sseOp := $10;
    if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] >= 16) then
      AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[0]), sseOp, AsmOpReg[0], VEX_NO_VVVV, 1)
    else if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] >= 16) then
    begin
      if CaseEqual(mn,'vmovapd') then sseOp := $29 else sseOp := $11;
      AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[1]), sseOp, AsmOpReg[1], VEX_NO_VVVV, 0);
    end
    else Error('asm: unsupported ' + mn + ' operand form');
    Exit;
  end;

  { vmovdqu / vmovdqa / vmovups / vmovaps: the same two-operand load/store
    pair, by prefix and opcode (F3 0F 6F/7F, 66 0F 6F/7F, 0F 10/11, 0F 28/29).
    Rainyday's avxtest moves a ymm register to and from memory to check the
    kernel saves the upper halves. feature-c-inline-asm-int3-not-and-rainyday-units }
  if CaseEqual(mn,'vmovdqu') or CaseEqual(mn,'vmovdqa') or
     CaseEqual(mn,'vmovups') or CaseEqual(mn,'vmovaps') then
  begin
    if nops <> 2 then Error('asm: ' + mn + ' needs two operands');
    if CaseEqual(mn,'vmovdqu') then begin vpp := 2; vld := $6F; vst := $7F; end
    else if CaseEqual(mn,'vmovdqa') then begin vpp := 1; vld := $6F; vst := $7F; end
    else if CaseEqual(mn,'vmovups') then begin vpp := 0; vld := $10; vst := $11; end
    else begin vpp := 0; vld := $28; vst := $29; end;
    if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] >= 16) then
      AsmVexEmit(vpp, 1, 0, AsmVexL(AsmOpSize[0]), vld, AsmOpReg[0], VEX_NO_VVVV, 1)
    else if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] >= 16) then
      AsmVexEmit(vpp, 1, 0, AsmVexL(AsmOpSize[1]), vst, AsmOpReg[1], VEX_NO_VVVV, 0)
    else Error('asm: unsupported ' + mn + ' operand form');
    Exit;
  end;

  { vcmppd is the four-operand shape: dest, src1, src2, imm8 predicate. This is
    what the operand model was widened to 4 slots for. }
  if CaseEqual(mn,'vcmppd') then
  begin
    if nops <> 4 then Error('asm: vcmppd needs four operands (dest, src1, src2, imm8)');
    if AsmOpKind[3] <> AOP_IMM then Error('asm: vcmppd predicate must be an immediate');
    if (AsmOpVal[3] < 0) or (AsmOpVal[3] > 31) then Error('asm: vcmppd predicate must be 0..31');
    AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[0]), $C2, AsmOpReg[0], AsmOpReg[1], 2);
    AsmB(Integer(AsmOpVal[3] and $FF));
    Exit;
  end;

  if CaseEqual(mn,'vshufpd') then
  begin
    if nops <> 4 then Error('asm: vshufpd needs four operands (dest, src1, src2, imm8)');
    if AsmOpKind[3] <> AOP_IMM then Error('asm: vshufpd selector must be an immediate');
    AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[0]), $C6, AsmOpReg[0], AsmOpReg[1], 2);
    AsmB(Integer(AsmOpVal[3] and $FF));
    Exit;
  end;

  { vmovmskpd: GP destination, so vvvv is unused (15) and L follows the SOURCE. }
  if CaseEqual(mn,'vmovmskpd') then
  begin
    if nops <> 2 then Error('asm: vmovmskpd needs two operands');
    AsmVexEmit(1, 1, 0, AsmVexL(AsmOpSize[1]), $50, AsmOpReg[0], VEX_NO_VVVV, 1);
    Exit;
  end;

  { vbroadcastsd lives in the 0F38 map (mmmmm=2), which forces the 3-byte VEX
    form -- a good canary that the map selection is wired, since a 2-byte
    encoding here would silently be a different instruction. 256-bit only. }
  if CaseEqual(mn,'vbroadcastsd') then
  begin
    if nops <> 2 then Error('asm: vbroadcastsd needs two operands');
    AsmVexEmit(1, 2, 0, 1, $19, AsmOpReg[0], VEX_NO_VVVV, 1);
    Exit;
  end;

  { FMA: also 0F38, and W=1 for the packed-DOUBLE forms. vfmadd231pd computes
    dest := src1*src2 + dest, which is why the accumulator is the destination
    and both sources are read-only. }
  if CaseEqual(mn,'vfmadd231pd') or CaseEqual(mn,'vfmadd213pd') or
     CaseEqual(mn,'vfmadd132pd') then
  begin
    if nops <> 3 then Error('asm: ' + mn + ' needs three operands');
    if      CaseEqual(mn,'vfmadd132pd') then sseOp := $98
    else if CaseEqual(mn,'vfmadd213pd') then sseOp := $A8
    else sseOp := $B8;
    AsmVexEmit(1, 2, 1, AsmVexL(AsmOpSize[0]), sseOp, AsmOpReg[0], AsmOpReg[1], 2);
    Exit;
  end;

  { Packed forms whose OPERAND SHAPE differs from the plain reg,rm pair.
    Grouped here rather than in the table above because the table encodes
    "prefix + opcode"; these need an extra byte or a different register file,
    and folding them in would make the table lie about what it covers. }

  { cmppd/cmpsd take a trailing imm8 PREDICATE (0=eq 1=lt 2=le 3=unord 4=neq
    5=nlt 6=nle 7=ord) — this is why the operand model has three slots. }
  if AsmSseCmpForm(mn, ssePfx, k) and ((k >= 0) or (nops = 3) or (ssePfx <> $F2)) then
  begin
    if k < 0 then
    begin
      if nops <> 3 then Error('asm: ' + mn + ' needs three operands (dest, src, imm8 predicate)');
      if AsmOpKind[2] <> AOP_IMM then Error('asm: ' + mn + ' predicate must be an immediate');
      if (AsmOpVal[2] < 0) or (AsmOpVal[2] > 7) then
        Error('asm: ' + mn + ' predicate must be 0..7');
      k := Integer(AsmOpVal[2] and $FF);
    end
    else if nops <> 2 then Error('asm: ' + mn + ' needs two operands');
    if (AsmOpKind[0] <> AOP_REG) or (AsmOpSize[0] <> 16) then
      Error('asm: ' + mn + ' needs an xmm destination');
    AsmSseEmit(ssePfx, $C2, AsmOpReg[0], 1, 4);
    AsmB(k);
    Exit;
  end;

  { shufpd's imm8 selects one source half per destination lane. }
  if CaseEqual(mn,'shufpd') then
  begin
    if nops <> 3 then Error('asm: shufpd needs three operands (dest, src, imm8)');
    if AsmOpKind[2] <> AOP_IMM then Error('asm: shufpd selector must be an immediate');
    AsmSseEmit($66, $C6, AsmOpReg[0], 1, 4);
    AsmB(Integer(AsmOpVal[2] and $FF));
    Exit;
  end;

  { movmskpd: dest is a GENERAL-PURPOSE register, source an xmm. The reg field
    is therefore the GP number and the r/m the xmm — the opposite assignment
    from every other form here, which is exactly the mistake that would encode
    clean and read the wrong register file. }
  if CaseEqual(mn,'movmskpd') then
  begin
    if nops <> 2 then Error('asm: movmskpd needs two operands');
    if AsmOpKind[1] <> AOP_REG then Error('asm: movmskpd source must be an xmm register');
    AsmSseEmit($66, $50, AsmOpReg[0], 1, 4);
    Exit;
  end;

  { movq with an xmm: four forms, four encodings, each the one gas writes.
    With a GP register it is the bridge for a Double into or out of the vector
    file, REX.W $66 0F 6E in and 7E out. With memory or another xmm it is the
    SSE2 64-bit move: F3 0F 7E loads xmm <- xmm/m64 (zeroing the high half),
    66 0F D6 stores m64 <- xmm. Reading a memory or xmm source as the GP form
    would name a GP register number where an xmm was written: the xmm <- xmm
    case encoded `movq rN` before (mbedTLS's aesni.c,
    feature-c-inline-asm-sse-and-aes-ni). }
  if CaseEqual(mn,'movq') then
  begin
    if nops <> 2 then Error('asm: movq needs two operands');
    if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] = 16) then
    begin
      if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] <> 16) then
        AsmSseEmit($66, $6E, AsmOpReg[0], 1, 8)      { xmm <- r64 }
      else
        AsmSseEmit($F3, $7E, AsmOpReg[0], 1, 4);     { xmm <- xmm/m64 }
    end
    else if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] = 16) then
    begin
      if AsmOpKind[0] = AOP_REG then
        AsmSseEmit($66, $7E, AsmOpReg[1], 0, 8)      { r64 <- xmm }
      else
        AsmSseEmit($66, $D6, AsmOpReg[1], 0, 4);     { m64 <- xmm }
    end
    else
      Error('asm: movq needs one xmm operand');
    Exit;
  end;

  { movd: the 32-bit sibling of movq's GP forms -- the same opcodes without
    REX.W. 66 0F 6E loads xmm <- r/m32 (zeroing the rest), 66 0F 7E stores
    r/m32 <- xmm. libffi's x86/unix64.S returns a float struct with
    `movd %xmm0, (%rdi)`. asmtext.inc has carried movd; this is the asmenc
    side of "a mnemonic lands in BOTH encoders".
    feature-gas-what-libffi-x86-assembly-needs }
  if CaseEqual(mn,'movd') then
  begin
    if nops <> 2 then Error('asm: movd needs two operands');
    { A 64-bit GP register makes it movq, REX.W, as gas does: gcc 14
      writes `movd %rbp, %xmm0`. Without the W only the low half moved --
      libstdc++'s stringbuf::_M_sync stored a truncated eback/pbase and
      every ostringstream::str() threw bad_alloc. }
    if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] = 16) then
    begin
      if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] = 8) then
        AsmSseEmit($66, $6E, AsmOpReg[0], 1, 8)      { xmm <- r64 }
      else
        AsmSseEmit($66, $6E, AsmOpReg[0], 1, 4);     { xmm <- r/m32 }
    end
    else if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] = 16) then
    begin
      if (AsmOpKind[0] = AOP_REG) and (AsmOpSize[0] = 8) then
        AsmSseEmit($66, $7E, AsmOpReg[1], 0, 8)      { r64 <- xmm }
      else
        AsmSseEmit($66, $7E, AsmOpReg[1], 0, 4);     { r/m32 <- xmm }
    end
    else
      Error('asm: movd needs one xmm operand');
    Exit;
  end;

  { int <-> double conversions. cvtsi2sd takes a GP SOURCE, so REX.W follows
    operand 1; cvttsd2si/cvtsd2si produce a GP DEST, so it follows operand 0.
    cvtsd2si is the rounding sibling of cvttsd2si ($2D vs $2C) -- truncation is
    not the default anywhere else, so having only the truncating form is a trap. }
  if CaseEqual(mn,'cvtsi2sd') then
  begin
    if nops <> 2 then Error('asm: cvtsi2sd needs two operands');
    AsmSseEmit($F2, $2A, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[1])); Exit;
  end;
  if CaseEqual(mn,'cvttsd2si') then
  begin
    if nops <> 2 then Error('asm: cvttsd2si needs two operands');
    AsmSseEmit($F2, $2C, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[0])); Exit;
  end;
  if CaseEqual(mn,'cvtsd2si') then
  begin
    if nops <> 2 then Error('asm: cvtsd2si needs two operands');
    AsmSseEmit($F2, $2D, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[0])); Exit;
  end;
  { the single-precision siblings, F3 for F2 }
  if CaseEqual(mn,'cvtsi2ss') then
  begin
    if nops <> 2 then Error('asm: cvtsi2ss needs two operands');
    AsmSseEmit($F3, $2A, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[1])); Exit;
  end;
  if CaseEqual(mn,'cvttss2si') then
  begin
    if nops <> 2 then Error('asm: cvttss2si needs two operands');
    AsmSseEmit($F3, $2C, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[0])); Exit;
  end;
  if CaseEqual(mn,'cvtss2si') then
  begin
    if nops <> 2 then Error('asm: cvtss2si needs two operands');
    AsmSseEmit($F3, $2D, AsmOpReg[0], 1, AsmSseGpWidth(AsmOpSize[0])); Exit;
  end;
  { movmskpd / movmskps r32, xmm: the sign bits into a GP register }
  if CaseEqual(mn,'movmskpd') or CaseEqual(mn,'movmskps') then
  begin
    if (nops <> 2) or (AsmOpKind[0] <> AOP_REG) or (AsmOpKind[1] <> AOP_REG) or
       (AsmOpSize[1] <> 16) then
      Error('asm: ' + mn + ' takes a GP register and an xmm register');
    if CaseEqual(mn,'movmskpd') then AsmSseEmit($66, $50, AsmOpReg[0], 1, 4)
    else AsmSseEmit(0, $50, AsmOpReg[0], 1, 4);
    Exit;
  end;

  { ---- two-operand ALU ---- }
  if CaseEqual(mn,'mov') then begin AsmEncodeMov; Exit; end;
  if CaseEqual(mn,'add') then begin AsmEncodeALU($01,$03,0); Exit; end;
  if CaseEqual(mn,'or')  then begin AsmEncodeALU($09,$0B,1); Exit; end;
  { adc/sbb were the two missing rows of this table — the /ext codes below run
    add=0 or=1 adc=2 sbb=3 and=4 sub=5 xor=6 cmp=7 and only 2 and 3 were absent.
    asmtext.inc has carried both since it was written (EncALURegReg $11/$13 and
    $19/$1B, EncALUImm ext 2 and 3), so this is the asmenc side of the
    "a mnemonic lands in BOTH encoders" rule catching up, not new encoding.
    Needed by every carry chain: busybox's tls_sp_c32.c is four of them. }
  if CaseEqual(mn,'adc') then begin AsmEncodeALU($11,$13,2); Exit; end;
  if CaseEqual(mn,'sbb') then begin AsmEncodeALU($19,$1B,3); Exit; end;
  if CaseEqual(mn,'and') then begin AsmEncodeALU($21,$23,4); Exit; end;
  if CaseEqual(mn,'sub') then begin AsmEncodeALU($29,$2B,5); Exit; end;
  if CaseEqual(mn,'xor') then begin AsmEncodeALU($31,$33,6); Exit; end;
  if CaseEqual(mn,'cmp') then begin AsmEncodeALU($39,$3B,7); Exit; end;

  { test r/m, reg (84/85) and test r/m, imm (F6 /0 ib, F7 /0 iw/id).
    test is commutative, so a register in EITHER slot is the reg field: AT&T
    `test (%rax),%dl` arrives with the register in slot 0. The immediate form
    is NetBSD libc's alignment check, `testb $7,%dil` (strlen.S, memset.S).
    feature-gas-netbsd-libc-string-and-atomic-sources }
  if CaseEqual(mn,'test') then
  begin
    if AsmOpKind[1] = AOP_IMM then
    begin
      opSize := AsmOpSizeOf(1);
      { al/ax/eax/rax: the short accumulator form A8 ib / A9 iz, as gas emits }
      if (AsmOpKind[0] = AOP_REG) and (AsmOpReg[0] = 0) and not AsmHigh8Operand then
      begin
        if opSize = 2 then AsmB($66);
        if opSize = 8 then AsmB($48);
        if opSize = 1 then AsmB($A8) else AsmB($A9);
      end
      else
      begin
        AsmPrefixAndREX(opSize, 0, 0, 0);
        if opSize = 1 then AsmB($F6) else AsmB($F7);
        AsmModRM(0, 0);
      end;
      if opSize = 1 then AsmB(Integer(AsmOpVal[1] and $FF))
      else if opSize = 2 then AsmI16(AsmOpVal[1])
      else AsmI32(AsmOpVal[1]);
      Exit;
    end;
    if AsmOpKind[1] = AOP_REG then begin r2 := 1; ext := 0; end
    else if AsmOpKind[0] = AOP_REG then begin r2 := 0; ext := 1; end
    else Error('asm: test needs a register or an immediate operand');
    opSize := AsmOpSize[r2];
    rf := AsmOpReg[r2]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, ext);
    if opSize = 1 then AsmB($84) else AsmB($85);
    AsmModRM(rf, ext);
    Exit;
  end;

  { xchg: 87 r/m,reg (one operand must be a register). }
  if CaseEqual(mn,'xchg') then
  begin
    if (AsmOpKind[0] = AOP_REG) then
    begin
      opSize := AsmOpSize[0];
      rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
      AsmPrefixAndREX(opSize, rf, rh, 1);
      if opSize = 1 then AsmB($86) else AsmB($87);
      AsmModRM(rf, 1);
      Exit;
    end
    else if (AsmOpKind[1] = AOP_REG) then
    begin
      opSize := AsmOpSize[1];
      rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
      AsmPrefixAndREX(opSize, rf, rh, 0);
      if opSize = 1 then AsmB($86) else AsmB($87);
      AsmModRM(rf, 0);
      Exit;
    end;
    Error('asm: xchg needs a register operand');
  end;

  { ---- cmpxchg r/m, r (0F B0/B1) and xadd r/m, r (0F C0/C1) ----
    Intel order: slot 0 is the r/m destination, slot 1 the register source.
    With a `lock` prefix (asmatt.inc emits the F0) these are the atomic
    read-modify-writes a kernel's futex and spinlock code is built from
    (Gibux SMP). The implicit accumulator of cmpxchg is never named. }
  if (CaseEqual(mn,'cmpxchg') or CaseEqual(mn,'xadd')) and (nops = 2) then
  begin
    if AsmOpKind[1] <> AOP_REG then
      Error('asm: ' + mn + ' source must be a register');
    opSize := AsmOpSize[1];
    rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 0);
    AsmB($0F);
    if CaseEqual(mn,'cmpxchg') then
    begin if opSize = 1 then AsmB($B0) else AsmB($B1); end
    else
    begin if opSize = 1 then AsmB($C0) else AsmB($C1); end;
    AsmModRM(rf, 0);
    Exit;
  end;

  { ---- bt / bts / btr / btc r/m, reg (0F A3/AB/B3/BB /r) and r/m, imm8
    (0F BA /4../7 ib). Intel order: slot 0 is the bit base, slot 1 the bit
    number. FreeBSD's atomic_testandset and Linux's bitops write
    `lock; btsl %2, %0` with a "=@ccc" flag output (drm-kmod reaches them
    through LinuxKPI). No 8-bit form exists. feature-c-inline-asm-flag-outputs }
  if (CaseEqual(mn,'bt') or CaseEqual(mn,'bts') or CaseEqual(mn,'btr') or
      CaseEqual(mn,'btc')) and (nops = 2) then
  begin
    if CaseEqual(mn,'bt') then r2 := 4
    else if CaseEqual(mn,'bts') then r2 := 5
    else if CaseEqual(mn,'btr') then r2 := 6
    else r2 := 7;
    if AsmOpKind[1] = AOP_REG then
    begin
      opSize := AsmOpSize[1];
      if opSize = 1 then Error('asm: ' + mn + ' has no 8-bit form');
      rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
      AsmPrefixAndREX(opSize, rf, rh, 0);
      AsmB($0F); AsmB($A3 + (r2 - 4) * 8);   { A3 AB B3 BB }
      AsmModRM(rf, 0);
      Exit;
    end;
    if AsmOpKind[1] = AOP_IMM then
    begin
      opSize := AsmOpSizeOf(1);
      if opSize = 1 then Error('asm: ' + mn + ' has no 8-bit form');
      AsmPrefixAndREX(opSize, r2, 0, 0);
      AsmB($0F); AsmB($BA);
      AsmModRM(r2, 0);
      AsmB(Integer(AsmOpVal[1]) and $FF);
      Exit;
    end;
    Error('asm: ' + mn + ' bit number must be a register or an immediate');
  end;

  { lea reg, mem/global/memr }
  if CaseEqual(mn,'lea') then
  begin
    if (AsmOpKind[0] <> AOP_REG) or ((AsmOpKind[1] <> AOP_MEM) and (AsmOpKind[1] <> AOP_GLOBAL)
       and (AsmOpKind[1] <> AOP_MEMR) and (AsmOpKind[1] <> AOP_RIPLBL)) then
      Error('asm: lea needs reg, mem');
    opSize := AsmOpSize[0];
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    AsmB($8D);
    AsmModRM(rf, 1);
    Exit;
  end;

  { bsf / bsr reg, r/m  (0F BC / 0F BD). sntrup761.c's crypto_int16/32
    bottom-bit helpers: `bsfw %0,%0; cmovew %1,%0`. The destination is
    undefined when the source is zero, which is why that idiom follows it
    with a cmove on ZF. }
  if (CaseEqual(mn,'bsf') or CaseEqual(mn,'bsr')) and (nops = 2) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: ' + mn + ' dest must be register');
    opSize := AsmOpSize[0];
    if opSize = 1 then Error('asm: ' + mn + ' has no 8-bit form');
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    AsmB($0F);
    if CaseEqual(mn,'bsf') then AsmB($BC) else AsmB($BD);
    AsmModRM(rf, 1);
    Exit;
  end;

  { popcnt / tzcnt / lzcnt reg, r/m: F3 0F B8 / BC / BD }
  if (CaseEqual(mn,'popcnt') or CaseEqual(mn,'tzcnt') or CaseEqual(mn,'lzcnt')) and (nops = 2) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: ' + mn + ' dest must be register');
    opSize := AsmOpSize[0];
    if (opSize <> 2) and (opSize <> 4) and (opSize <> 8) then
      Error('asm: ' + mn + ' needs a 16, 32 or 64-bit register');
    if (AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] <> opSize) then
      Error('asm: ' + mn + ' needs operands of one size');
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    if opSize = 2 then begin AsmB($66); opSize := 4; end;   { as gas orders them }
    AsmB($F3);
    AsmPrefixAndREX(opSize, rf and 7, rh, 1);
    AsmB($0F);
    if CaseEqual(mn,'popcnt') then AsmB($B8)
    else if CaseEqual(mn,'tzcnt') then AsmB($BC) else AsmB($BD);
    AsmModRM(rf and 7, 1);
    Exit;
  end;

  { crc32b/w/l/q r32/r64, r/m: F2 0F 38 F0 (a byte) / F1. The suffix is the
    SOURCE's size. }
  if (CaseEqual(mn,'crc32b') or CaseEqual(mn,'crc32w') or CaseEqual(mn,'crc32l') or
      CaseEqual(mn,'crc32q') or CaseEqual(mn,'crc32')) and (nops = 2) then
  begin
    { bare crc32 takes its size from a register source (Linux's
      crc32c-3way.S `crc32 %rax, %rdi`). feature-nodisx-linux-recipe }
    if CaseEqual(mn,'crc32') then
    begin
      if AsmOpKind[1] <> AOP_REG then
        Error('asm: crc32 of memory needs a size suffix (crc32b/w/l/q)');
      opSize := AsmOpSize[1];
    end
    else if CaseEqual(mn,'crc32b') then opSize := 1
    else if CaseEqual(mn,'crc32w') then opSize := 2
    else if CaseEqual(mn,'crc32l') then opSize := 4 else opSize := 8;
    if (AsmOpKind[0] <> AOP_REG) or ((AsmOpSize[0] <> 4) and (AsmOpSize[0] <> 8)) or
       ((opSize = 8) and (AsmOpSize[0] <> 8)) or (AsmOpKind[1] = AOP_IMM) or
       ((AsmOpKind[1] = AOP_REG) and (AsmOpSize[1] <> opSize)) then
      Error('asm: unsupported ' + mn + ' operand form');
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    if opSize = 2 then AsmB($66);
    AsmB($F2);
    if (opSize = 1) and (AsmOpKind[1] = AOP_REG) and (AsmOpReg[1] >= 4) then
      Error('asm: crc32b takes %al..%bl or memory as its source');
    AsmPrefixAndREX(AsmOpSize[0], rf and 7, rh, 1);
    AsmB($0F); AsmB($38);
    if opSize = 1 then AsmB($F0) else AsmB($F1);
    AsmModRM(rf and 7, 1);
    Exit;
  end;

  { imul reg, r/m, imm (6B /r ib, 69 /r iw/id), and the two-operand
    `imul reg, imm` that is the same instruction with r/m = reg. NetBSD's
    memset.S `imul $0x80,%r8,%r9`. }
  if CaseEqual(mn,'imul') and (((nops = 3) and (AsmOpKind[2] = AOP_IMM)) or
                               ((nops = 2) and (AsmOpKind[1] = AOP_IMM))) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: imul dest must be register');
    if nops = 2 then
    begin
      AsmOpKind[2] := AOP_IMM; AsmOpVal[2] := AsmOpVal[1];
      AsmOpKind[1] := AOP_REG; AsmOpReg[1] := AsmOpReg[0]; AsmOpSize[1] := AsmOpSize[0];
    end;
    opSize := AsmOpSize[0];
    if opSize = 1 then Error('asm: imul has no 8-bit immediate form');
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    if (AsmOpVal[2] >= -128) and (AsmOpVal[2] <= 127) then
    begin
      AsmB($6B); AsmModRM(rf, 1); AsmB(Integer(AsmOpVal[2] and $FF));
    end
    else
    begin
      AsmB($69); AsmModRM(rf, 1);
      if opSize = 2 then AsmI16(AsmOpVal[2]) else AsmI32(AsmOpVal[2]);
    end;
    Exit;
  end;

  { movzx / movsx reg, r/m8|16 (0F B6/B7, 0F BE/BF) and movsxd reg64, r/m32
    (REX.W 63): AT&T's movzbl, movzbq, movzwl, movsbq, movslq, ... arrive
    here with the source width on slot 1 (asmatt.inc AttMovxSpelling).
    A register source goes through x64_movx_reg_reg, which owns the
    spl/bpl/sil/dil REX rule; a memory source is the plain reg, r/m shape.
    NetBSD's strchr.S/strrchr.S `movzbq %sil,%rcx`. }
  if (CaseEqual(mn,'movzx') or CaseEqual(mn,'movsx') or CaseEqual(mn,'movsxd')) and (nops = 2) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: ' + mn + ' dest must be a register');
    opSize := AsmOpSize[0];
    r2 := AsmOpSize[1];
    if not ((r2 = 1) or (r2 = 2) or (r2 = 4)) or (r2 >= opSize) then
      Error('asm: ' + mn + ' needs a source narrower than its destination');
    if (r2 = 4) and not CaseEqual(mn,'movsxd') then
      Error('asm: ' + mn + ' of a 32-bit source is movsxd (signed) or a plain mov (unsigned)');
    if AsmOpKind[1] = AOP_REG then
    begin
      EncToAsmBuffer := True;
      x64_movx_reg_reg(opSize, r2, AsmOpReg[0], AsmOpReg[1], not CaseEqual(mn,'movzx'));
      EncToAsmBuffer := False;
      Exit;
    end;
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    if r2 = 4 then AsmB($63)
    else
    begin
      AsmB($0F);
      if CaseEqual(mn,'movzx') then
      begin if r2 = 1 then AsmB($B6) else AsmB($B7); end
      else
      begin if r2 = 1 then AsmB($BE) else AsmB($BF); end;
    end;
    AsmModRM(rf, 1);
    Exit;
  end;

  { shld/shrd r/m, reg, imm8 (0F A4/AC ib) or ..., cl (0F A5/AD). AT&T's
    two-operand `shld %eax,%edx` is the cl form. random.S's Park-Miller step,
    `shld $1,%eax,%edx`. }
  if (CaseEqual(mn,'shld') or CaseEqual(mn,'shrd')) and ((nops = 2) or (nops = 3)) then
  begin
    if AsmOpKind[1] <> AOP_REG then Error('asm: ' + mn + ' source must be a register');
    if (nops = 3) and not ((AsmOpKind[2] = AOP_IMM) or
       ((AsmOpKind[2] = AOP_REG) and (AsmOpReg[2] = 1) and (AsmOpSize[2] = 1))) then
      Error('asm: ' + mn + ' count must be an immediate or %cl');
    opSize := AsmOpSize[1];
    if opSize = 1 then Error('asm: ' + mn + ' has no 8-bit form');
    rf := AsmOpReg[1]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 0);
    AsmB($0F);
    if (nops = 3) and (AsmOpKind[2] = AOP_IMM) then
    begin
      if CaseEqual(mn,'shld') then AsmB($A4) else AsmB($AC);
      AsmModRM(rf, 0);
      AsmB(Integer(AsmOpVal[2] and $FF));
    end
    else
    begin
      if CaseEqual(mn,'shld') then AsmB($A5) else AsmB($AD);
      AsmModRM(rf, 0);
    end;
    Exit;
  end;

  { imul reg, r/m  (0F AF) }
  if CaseEqual(mn,'imul') and (nops = 2) then
  begin
    if AsmOpKind[0] <> AOP_REG then Error('asm: imul dest must be register');
    opSize := AsmOpSize[0];
    rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
    AsmPrefixAndREX(opSize, rf, rh, 1);
    AsmB($0F); AsmB($AF);
    AsmModRM(rf, 1);
    Exit;
  end;

  { ---- shifts: rm, imm8 (C1 /ext) or rm, cl (D3 /ext) ---- }
  ext := -1;
  if CaseEqual(mn,'rol') then ext := 0;
  if CaseEqual(mn,'ror') then ext := 1;
  if CaseEqual(mn,'shl') or CaseEqual(mn,'sal') then ext := 4;
  if CaseEqual(mn,'shr') then ext := 5;
  if CaseEqual(mn,'sar') then ext := 7;
  if (ext >= 0) and (nops = 1) then
  begin
    { `sall %eax`: gas reads a lone operand as a shift by one, D0/D1 /ext
      (GRUB's startup_raw.S). bug-asm-a-segment-override-operand }
    opSize := AsmOpSizeOf(1)   { a COUNT: slot 0 };
    AsmPrefixAndREX(opSize, 0, 0, 0);
    if opSize = 1 then AsmB($D0) else AsmB($D1);
    AsmModRM(ext, 0);
    Exit;
  end;
  if ext >= 0 then
  begin
    opSize := AsmOpSizeOf(1);
    if (AsmOpKind[1] = AOP_REG) and (AsmOpReg[1] = 1) then
    begin
      AsmPrefixAndREX(opSize, 0, 0, 0);  { /ext is ModRM only: never REX }
      if opSize = 1 then AsmB($D2) else AsmB($D3);
      AsmModRM(ext, 0);
    end
    else if AsmOpKind[1] = AOP_IMM then
    begin
      AsmPrefixAndREX(opSize, 0, 0, 0);  { /ext is ModRM only: never REX }
      if opSize = 1 then AsmB($C0) else AsmB($C1);
      AsmModRM(ext, 0);
      AsmB(Integer(AsmOpVal[1] and $FF));
    end
    else
      Error('asm: shift count must be cl or an immediate');
    Exit;
  end;

  { ---- unary: rm ---- }
  ext := -1;
  if CaseEqual(mn,'not') then ext := 2;
  if CaseEqual(mn,'neg') then ext := 3;
  if CaseEqual(mn,'mul') then ext := 4;
  { one-operand imul: rdx:rax = rax * r/m, signed (random.S `imull randseed(%rip)`) }
  if CaseEqual(mn,'imul') and (nops = 1) then ext := 5;
  if CaseEqual(mn,'idiv') then ext := 7;
  if CaseEqual(mn,'div') then ext := 6;
  if ext >= 0 then
  begin
    opSize := AsmOpSizeOf(1);
    AsmPrefixAndREX(opSize, 0, 0, 0);  { /ext is ModRM only: never REX }
    if opSize = 1 then AsmB($F6) else AsmB($F7);
    AsmModRM(ext, 0);
    Exit;
  end;
  { ---- bswap: 0F C8+rd, register only ----
    Not in the F6/F7 unary group above: the register is encoded IN the opcode,
    so there is no ModRM byte and no ext digit. Delegated to x64enc's
    x64_bswap_reg rather than spelled here, which is what puts it behind the
    same REX funnel as everything else and gives it the byte-level paired
    control in test/test_x64enc.pas.
    SDL_endian.h's SDL_Swap32/SDL_Swap64. }
  if CaseEqual(mn,'bswap') then
  begin
    if (nops <> 1) or (AsmOpKind[0] <> AOP_REG) then
      Error('asm: bswap takes exactly one register operand');
    EncToAsmBuffer := True;
    x64_bswap_reg(AsmOpSizeOf(1), AsmOpReg[0]);
    EncToAsmBuffer := False;
    Exit;
  end;
  { ---- int $n ----
    `int $3` is the one that matters (SDL_assert.h's SDL_TriggerBreakpoint) and
    it is spelled CC rather than CD 03. That is not an optimisation copied from
    `as` for tidiness: CD 03 raises the same vector but a debugger single-steps
    it differently on some kernels, and CC is what every debugger and every
    other compiler emits for a breakpoint. Verified against `as`, which
    assembles `int $3` to exactly `cc`. }
  if CaseEqual(mn,'int') then
  begin
    if (nops <> 1) or (AsmOpKind[0] <> AOP_IMM) then
      Error('asm: int takes exactly one immediate operand');
    if AsmOpVal[0] = 3 then AsmB($CC)
    else
    begin
      if (AsmOpVal[0] < 0) or (AsmOpVal[0] > 255) then
        Error('asm: int vector must be 0..255');
      AsmB($CD); AsmB(Integer(AsmOpVal[0] and $FF));
    end;
    Exit;
  end;
  { ---- rdrand / rdseed: 0F C7 /6 and /7, register destination only ----
    Not part of the F6/F7 unary group above: they share a two-byte opcode with
    cmpxchg8b, keyed by the ext digit. Both set CF on SUCCESS and clear it on
    failure, leaving the destination zero — which is why a hardware-entropy
    intrinsic has to report success rather than hand back a value. A silent zero
    from an exhausted RNG would be a catastrophic and invisible failure in the
    one context these instructions exist for.
    feature-a-rdrand-cpuid-compiler-builtins }
  if CaseEqual(mn,'rdrand') or CaseEqual(mn,'rdseed') then
  begin
    ext := 6; if CaseEqual(mn,'rdseed') then ext := 7;
    if (nops <> 1) or (AsmOpKind[0] <> AOP_REG) then
      Error('asm: ' + mn + ' takes exactly one register operand');
    opSize := AsmOpSizeOf(1);
    if opSize = 1 then Error('asm: ' + mn + ' has no 8-bit form');
    AsmPrefixAndREX(opSize, ext, 0, 0);
    AsmB($0F); AsmB($C7);
    AsmModRM(ext, 0);
    Exit;
  end;
  if CaseEqual(mn,'inc') or CaseEqual(mn,'dec') then
  begin
    ext := 0; if CaseEqual(mn,'dec') then ext := 1;
    opSize := AsmOpSizeOf(1);
    AsmPrefixAndREX(opSize, ext, 0, 0);
    if opSize = 1 then AsmB($FE) else AsmB($FF);
    AsmModRM(ext, 0);
    Exit;
  end;

  { ---- push / pop ---- }
  if CaseEqual(mn,'push') then
  begin
    if AsmOpKind[0] = AOP_MEMR then
    begin
      { push r/m64 = FF /6. No REX.W (push/pop default to 64-bit operand
        size already; verified vs host `as` -- 0xFF 0x70 0x10 for
        "push qword [rax+0x10]", no 48 prefix). opSize=0 is an inert
        sentinel here: not 2 (no $66) and not 8 (no REX.W). }
      { pushw m16: 66 FF /6 (Linux's relocate_kernel_64.S builds a
        descriptor-table pointer so); it was the 64-bit push, silently.
        feature-nodisx-linux-recipe }
      if AsmOpSize[0] = 2 then AsmPrefixAndREX(2, 6, 0, 0)
      else AsmPrefixAndREX(0, 6, 0, 0);
      AsmB($FF);
      AsmModRM(6, 0);
      Exit;
    end;
    EncToAsmBuffer := True;
    if AsmOpKind[0] = AOP_REG then
      x64_push_reg(AsmOpReg[0])
    else if AsmOpKind[0] = AOP_IMM then
      x64_push_imm(AsmOpVal[0])
    else if AsmOpKind[0] = AOP_GLOBAL then
      Error('asm: push global not yet supported (x64_push_mem assumes an [rbp+disp] base)')
    else
      x64_push_mem(rRBP, AsmOpVal[0], True);
    EncToAsmBuffer := False;
    Exit;
  end;
  if CaseEqual(mn,'pop') then
  begin
    if AsmOpKind[0] = AOP_MEMR then
    begin
      { pop r/m64 = 8F /0. Same no-REX.W note as push above. }
      if AsmOpSize[0] = 2 then AsmPrefixAndREX(2, 0, 0, 0)   { popw m16 }
      else AsmPrefixAndREX(0, 0, 0, 0);
      AsmB($8F);
      AsmModRM(0, 0);
      Exit;
    end;
    EncToAsmBuffer := True;
    if AsmOpKind[0] = AOP_REG then
      x64_pop_reg(AsmOpReg[0])
    else if AsmOpKind[0] = AOP_GLOBAL then
      Error('asm: pop global not yet supported (x64_pop_mem assumes an [rbp+disp] base)')
    else
      x64_pop_mem(rRBP, AsmOpVal[0], True);
    EncToAsmBuffer := False;
    Exit;
  end;

  { ---- setcc r/m8 ---- }
  if AsmStartsWith(mn, 'set') then
  begin
    tail := AsmTail(mn, 3);
    cc := AsmCC(tail);
    if cc >= 0 then
    begin
      AsmPrefixAndREX(1, 0, 0, 0);  { 8-bit r/m, force REX if spl.. }
      AsmB($0F); AsmB($90 + cc);
      AsmModRM(0, 0);
      Exit;
    end;
  end;

  { ---- cmovcc reg, r/m ---- }
  if AsmStartsWith(mn, 'cmov') then
  begin
    tail := AsmTail(mn, 4);
    cc := AsmCC(tail);
    if (cc >= 0) and (AsmOpKind[0] = AOP_REG) then
    begin
      opSize := AsmOpSize[0];
      rf := AsmOpReg[0]; rh := 0; if rf >= 8 then rh := 1;
      AsmPrefixAndREX(opSize, rf, rh, 1);
      AsmB($0F); AsmB($40 + cc);
      AsmModRM(rf, 1);
      Exit;
    end;
  end;

  Result := False;
end;

{ True for a token that can lead an asm statement (mnemonic or label name).
  Mostly tkIdent, but `and`/`or`/`xor`/`not`/`div`/`mod`/`shl`/`inc`/`dec` are
  valid x86 mnemonics that collide with Pascal keywords and lex to their own
  token kinds (bug-asm-keyword-mnemonic-collision) — CurTok.SVal still holds
  their text, so the fix is just widening this gate, not touching SVal. }
function AsmTokIsWordLike(k: TTokenKind): Boolean;
begin
  Result := (k = tkIdent) or (k = tkAnd) or (k = tkOr) or (k = tkXor)
    or (k = tkNot) or (k = tkDiv) or (k = tkMod) or (k = tkShl)
    or (k = tkInc) or (k = tkDec);
end;

{ True if mn is a control-transfer mnemonic taking a single label target
  (jmp/call/jcc) — built on the existing AsmCC condition-code table, so the
  jcc set never needs to be enumerated twice. }
function AsmIsBranchMnem(const mn: AnsiString): Boolean;
begin
  Result := CaseEqual(mn, 'jmp') or CaseEqual(mn, 'call')
    or (AsmStartsWith(mn, 'j') and (AsmCC(AsmTail(mn, 1)) >= 0));
end;

{ Parse + encode one instruction's operands. mn/mnLine are the already-
  consumed mnemonic (CurTok is sitting on the first operand, or past the
  instruction if it had none). Operand list ends at the next source line or
  at 'end'. Returns False if the mnemonic is unknown (caller reports it). }
function AsmEncodeOneNamed(const mn: AnsiString; mnLine: Integer): Boolean;
var nops: Integer;
begin
  nops := 0;
  { Operands continue while still on the mnemonic's source line. }
  while (CurTok.Kind <> tkEnd) and (CurTok.Line = mnLine) and (CurTok.Kind <> tkEOF) and
        not (PasSourceNow and (nops = 0) and (CurTok.Kind = tkSemicolon)) do   { `sfence;` }
  begin
    if nops >= 4 then Error('asm: more than 4 operands not supported: ' + mn);
    AsmParseOperand(nops);
    Inc(nops);
    if (CurTok.Kind = tkComma) and (CurTok.Line = mnLine) then Next
    else mnLine := -2;  { force loop exit: next token belongs to next instr }
  end;
  Result := AsmDispatch(mn, nops);
end;

{ ---- Cross-target inline asm: text capture (riscv32 first) ----

  The per-target EmitAsmXxx engines (asmtext_rv32.inc ...) emit at CodeLen,
  where label fixups and EmitGlobRef/EmitDataRef relocations are natively
  correct — unlike the x86-64 AsmBytes path above, which must rebase its
  fixups at codegen replay. So for cross targets the parser does NOT encode:
  it captures the block as text lines (one InlineAsmLine[] entry each),
  resolving Pascal identifiers NOW, while the symbol table is scoped:
  locals/params become '<off>(s0)' frame references; `la reg,<globalvar>`
  becomes 'la reg,@glob' plus a hole value carrying the BSS offset. The
  target's IR_ASM codegen case replays the lines through its engine. }

function AsmRv32RegNum(const opIn: AnsiString; var reg: Integer): Boolean; forward;
function AsmXtensaRegNum(const opIn: AnsiString; var reg: Integer): Boolean; forward;
function AsmXtensaIsLoadStore(const mnem: AnsiString): Boolean; forward;
{$ifndef PXX_NO_AARCH64}function AsmA64RegNum(const opIn: AnsiString; var reg: Integer; var is64: Boolean): Boolean; forward;{$endif}
{$ifndef PXX_NO_ARM32}function AsmArm32RegNum(const opIn: AnsiString; var reg: Integer): Boolean; forward;{$endif}
{$ifndef PXX_NO_ARM32}function AsmArm32CondCode(const condStr: AnsiString; var cond: Integer): Boolean; forward;{$endif}
function AsmTextJccCode(const m: AnsiString; var cc: Integer): Boolean; forward;

function AsmEncIntToStr(v: Int64): AnsiString;
var tmp: AnsiString; i: Integer; neg: Boolean;
begin
  Result := '';
  if v = 0 then begin AppendChar(Result, '0'); Exit; end;
  neg := v < 0;
  tmp := '';
  while v <> 0 do
  begin
    i := Integer(v mod 10);
    if i < 0 then i := -i;
    AppendChar(tmp, Chr(Ord('0') + i));
    v := v div 10;
  end;
  if neg then AppendChar(Result, '-');
  for i := Length(tmp) downto 1 do AppendChar(Result, tmp[i]);
end;

procedure AsmAddInlineLine(const line: AnsiString; hole0, holeN: Integer);
begin
  if InlineAsmLineCount >= MAX_INLINE_ASM_LINES then
    Error('asm: too many inline asm lines');
  InlineAsmLine[InlineAsmLineCount] := line;
  InlineAsmLineHole0[InlineAsmLineCount] := hole0;
  InlineAsmLineHoleN[InlineAsmLineCount] := holeN;
  Inc(InlineAsmLineCount);
end;

function AsmAddInlineHole(v: Int64): Integer;
begin
  if InlineAsmHoleCount >= MAX_INLINE_ASM_HOLES then
    Error('asm: too many inline asm hole values');
  InlineAsmHoleVal[InlineAsmHoleCount] := v;
  Result := InlineAsmHoleCount;
  Inc(InlineAsmHoleCount);
end;

function AsmRv32IsBranchOrJump(const mn: AnsiString): Boolean;
begin
  Result := CaseEqual(mn,'j') or CaseEqual(mn,'jal')
    or CaseEqual(mn,'beq') or CaseEqual(mn,'bne')
    or CaseEqual(mn,'blt') or CaseEqual(mn,'bge')
    or CaseEqual(mn,'bltu') or CaseEqual(mn,'bgeu');
end;

{ Append one operand-position identifier for the rv32 text path. Registers
  pass through; on branch/jump lines every other identifier is a label and
  passes through too; otherwise it must resolve in the symbol table:
  local/param -> '<off>(s0)' (the slot, s0-relative — a var/ref param's slot
  holds the ADDRESS, same raw-slot rule as the x86-64 path); a global is
  rejected here (only `la reg,<name>` takes a global — no scratch register
  to materialize its address through in an arbitrary operand position). }
procedure AsmRv32AppendIdent(var line: AnsiString; const nm: AnsiString; branchLine: Boolean);
var rnum, idx: Integer;
begin
  if AsmRv32RegNum(nm, rnum) then begin AppendString(line, nm); Exit; end;
  if branchLine then begin AppendString(line, nm); Exit; end;
  idx := FindSym(nm);
  if idx < 0 then Error('asm: unknown symbol: ' + nm);
  if Syms[idx].Kind = skGlobal then
    Error('asm: global "' + nm + '": load its address into a register first (la <reg>, ' + nm + ')');
  if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
    Error('asm: operand must be a local, param, global, or register: ' + nm);
  AppendString(line, AsmEncIntToStr(Syms[idx].Offset));
  AppendString(line, '(s0)');
end;
{$ifndef PXX_NO_AARCH64}

function AsmA64IsBranchOrJump(const mn: AnsiString): Boolean;
begin
  Result := CaseEqual(mn,'b') or CaseEqual(mn,'bl')
    or CaseEqual(mn,'cbz') or CaseEqual(mn,'cbnz')
    or ((Length(mn) > 2) and (mn[1] = 'b') and (mn[2] = '.'));
end;

{ Append one operand-position identifier for the aarch64 text path.
  Registers and branch-line labels pass through; a local/param becomes
  '[x29,<off>]' (x29 = the aarch64 backend's frame pointer); a global is
  legal only as `ldr <reg>, <name>` — it becomes the engine's
  'ldr reg,@glob,%' address-literal form with a BSS-offset hole. }
procedure AsmA64AppendIdent(var line: AnsiString; const nm, dir: AnsiString; branchLine: Boolean; var holeN: Integer);
var rnum, idx: Integer; is64: Boolean;
begin
  if AsmA64RegNum(nm, rnum, is64) then begin AppendString(line, nm); Exit; end;
  if branchLine then begin AppendString(line, nm); Exit; end;
  idx := FindSym(nm);
  if idx < 0 then Error('asm: unknown symbol: ' + nm);
  if Syms[idx].Kind = skGlobal then
  begin
    if not CaseEqual(dir, 'ldr') then
      Error('asm: global "' + nm + '": load its address into a register first (ldr <reg>, ' + nm + ')');
    AppendString(line, '@glob,%');
    AsmAddInlineHole(Syms[idx].Offset);
    Inc(holeN);
    Exit;
  end;
  if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
    Error('asm: operand must be a local, param, global, or register: ' + nm);
  AppendString(line, '[x29,');
  AppendString(line, AsmEncIntToStr(Syms[idx].Offset));
  AppendChar(line, ']');
end;

procedure AsmParseBodyTextA64(var startOff, len: Integer);
var
  dir, line: AnsiString;
  dirLine, hole0, holeN: Integer;
  branchLine: Boolean;
begin
  startOff := InlineAsmLineCount;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) then
    begin
      Next;  { skip stray punctuation defensively, same as the x64 path }
      Continue;
    end;

    dir := CurTok.SVal;
    dirLine := CurTok.Line;
    Next;

    if CurTok.Kind = tkColon then
    begin
      line := dir; AppendChar(line, ':');
      AsmAddInlineLine(line, 0, 0);
      Next;
      Continue;
    end;

    { dotted condition suffix: b.eq lexes as 'b' '.' 'eq' }
    if (CurTok.Kind = tkDot) and (CurTok.Line = dirLine) then
    begin
      AppendChar(dir, '.');
      Next;
      if not AsmTokIsWordLike(CurTok.Kind) or (CurTok.Line <> dirLine) then
        Error('asm: expected a condition suffix after "."');
      AppendString(dir, CurTok.SVal);
      Next;
    end;

    line := dir;
    AppendChar(line, ' ');
    branchLine := AsmA64IsBranchOrJump(dir);
    hole0 := InlineAsmHoleCount; holeN := 0;
    while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) and (CurTok.Line = dirLine) do
    begin
      if AsmTokIsWordLike(CurTok.Kind) then
        AsmA64AppendIdent(line, CurTok.SVal, dir, branchLine, holeN)
      else if CurTok.Kind = tkInteger then
        AppendString(line, AsmEncIntToStr(CurTok.IVal))
      else if CurTok.Kind = tkComma then AppendChar(line, ',')
      else if CurTok.Kind = tkMinus then AppendChar(line, '-')
      else if CurTok.Kind = tkLBrack then AppendChar(line, '[')
      else if CurTok.Kind = tkRBrack then AppendChar(line, ']')
      else
        Error('asm: unexpected token in instruction: ' + dir + ' (write immediates without #)');
      Next;
    end;
    AsmAddInlineLine(line, hole0, holeN);
  end;

  Expect(tkEnd, 'end');
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := InlineAsmLineCount - startOff;
end;
{$endif}

{$ifndef PXX_NO_ARM32}
function AsmArm32IsBranchOrJump(const mn: AnsiString): Boolean;
var cond, i: Integer; head: AnsiString;
begin
  Result := CaseEqual(mn,'b') or CaseEqual(mn,'bl');
  if Result then Exit;
  if Length(mn) < 3 then Exit;
  { condition-suffixed b/bl: bne, bleq, ... — suffix = last 2 chars }
  if not AsmArm32CondCode(AsmTail(mn, Length(mn) - 2), cond) then Exit;
  head := '';
  for i := 1 to Length(mn) - 2 do AppendChar(head, mn[i]);
  Result := CaseEqual(head, 'b') or CaseEqual(head, 'bl');
end;

{ Append one operand-position identifier for the arm32 text path. Registers
  and branch-line labels pass through; a local/param becomes '[fp,<off>]'
  (fp = r11, the arm32 backend's frame pointer); a global is legal only as
  `ldr <reg>, <name>` — it becomes the engine's 'ldr reg,@glob,%'
  address-literal form with a BSS-offset hole. }
procedure AsmArm32AppendIdent(var line: AnsiString; const nm, dir: AnsiString; branchLine: Boolean; var holeN: Integer);
var rnum, idx: Integer;
begin
  if AsmArm32RegNum(nm, rnum) then begin AppendString(line, nm); Exit; end;
  if branchLine then begin AppendString(line, nm); Exit; end;
  idx := FindSym(nm);
  if idx < 0 then Error('asm: unknown symbol: ' + nm);
  if Syms[idx].Kind = skGlobal then
  begin
    if not CaseEqual(dir, 'ldr') then
      Error('asm: global "' + nm + '": load its address into a register first (ldr <reg>, ' + nm + ')');
    AppendString(line, '@glob,%');
    AsmAddInlineHole(Syms[idx].Offset);
    Inc(holeN);
    Exit;
  end;
  if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
    Error('asm: operand must be a local, param, global, or register: ' + nm);
  AppendString(line, '[fp,');
  AppendString(line, AsmEncIntToStr(Syms[idx].Offset));
  AppendChar(line, ']');
end;

procedure AsmParseBodyTextArm32(var startOff, len: Integer);
var
  dir, line: AnsiString;
  dirLine, hole0, holeN: Integer;
  branchLine: Boolean;
begin
  startOff := InlineAsmLineCount;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) then
    begin
      Next;  { skip stray punctuation defensively, same as the x64 path }
      Continue;
    end;

    dir := CurTok.SVal;
    dirLine := CurTok.Line;
    Next;

    if CurTok.Kind = tkColon then
    begin
      line := dir; AppendChar(line, ':');
      AsmAddInlineLine(line, 0, 0);
      Next;
      Continue;
    end;

    line := dir;
    AppendChar(line, ' ');
    branchLine := AsmArm32IsBranchOrJump(dir);
    hole0 := InlineAsmHoleCount; holeN := 0;
    while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) and (CurTok.Line = dirLine) do
    begin
      if AsmTokIsWordLike(CurTok.Kind) then
        AsmArm32AppendIdent(line, CurTok.SVal, dir, branchLine, holeN)
      else if CurTok.Kind = tkInteger then
        AppendString(line, AsmEncIntToStr(CurTok.IVal))
      else if CurTok.Kind = tkComma then AppendChar(line, ',')
      else if CurTok.Kind = tkMinus then AppendChar(line, '-')
      else if CurTok.Kind = tkLBrack then AppendChar(line, '[')
      else if CurTok.Kind = tkRBrack then AppendChar(line, ']')
      else
        Error('asm: unexpected token in instruction: ' + dir + ' (write immediates without #)');
      Next;
    end;
    AsmAddInlineLine(line, hole0, holeN);
  end;

  Expect(tkEnd, 'end');
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := InlineAsmLineCount - startOff;
end;
{$endif}

{$ifndef PXX_NO_I386}
function Asm386IsBranchOrJump(const mn: AnsiString): Boolean;
var cc: Integer;
begin
  Result := CaseEqual(mn, 'jmp') or AsmTextJccCode(mn, cc);
end;

{ Append one operand-position identifier for the i386 text path. Registers
  (the 32-bit-legal subset of the shared x86 table: no r8+, no 64-bit, no
  xmm) and branch-line labels pass through; a local/param becomes
  '[ebp<±off>]'; a global is legal only as `mov <reg>, <name>` — it becomes
  the engine's 'mov reg,@glob' address-load form with a BSS-offset hole. }
procedure Asm386AppendIdent(var line: AnsiString; const nm, dir: AnsiString; branchLine: Boolean; var holeN: Integer);
var rnum, rsize, idx: Integer;
begin
  if AsmRegNum(nm, rnum, rsize) then
  begin
    if (rnum >= 8) or (rsize = 8) or (rsize = 16) then
      Error('asm: register not available on i386: ' + nm);
    AppendString(line, nm);
    Exit;
  end;
  if branchLine then begin AppendString(line, nm); Exit; end;
  idx := FindSym(nm);
  if idx < 0 then Error('asm: unknown symbol: ' + nm);
  if Syms[idx].Kind = skGlobal then
  begin
    if not CaseEqual(dir, 'mov') then
      Error('asm: global "' + nm + '": load its address into a register first (mov <reg>, ' + nm + ')');
    AppendString(line, '@glob');
    AsmAddInlineHole(Syms[idx].Offset);
    Inc(holeN);
    Exit;
  end;
  if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
    Error('asm: operand must be a local, param, global, or register: ' + nm);
  AppendString(line, '[ebp');
  if Syms[idx].Offset >= 0 then AppendChar(line, '+');
  AppendString(line, AsmEncIntToStr(Syms[idx].Offset));
  AppendChar(line, ']');
end;

procedure AsmParseBodyText386(var startOff, len: Integer);
var
  dir, line: AnsiString;
  dirLine, hole0, holeN: Integer;
  branchLine: Boolean;
begin
  startOff := InlineAsmLineCount;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) then
    begin
      Next;  { skip stray punctuation defensively, same as the x64 path }
      Continue;
    end;

    dir := CurTok.SVal;
    dirLine := CurTok.Line;
    Next;

    if CurTok.Kind = tkColon then
    begin
      line := dir; AppendChar(line, ':');
      AsmAddInlineLine(line, 0, 0);
      Next;
      Continue;
    end;

    line := dir;
    AppendChar(line, ' ');
    branchLine := Asm386IsBranchOrJump(dir);
    hole0 := InlineAsmHoleCount; holeN := 0;
    while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) and (CurTok.Line = dirLine) do
    begin
      if AsmTokIsWordLike(CurTok.Kind) then
        Asm386AppendIdent(line, CurTok.SVal, dir, branchLine, holeN)
      else if CurTok.Kind = tkInteger then
        AppendString(line, AsmEncIntToStr(CurTok.IVal))
      else if CurTok.Kind = tkComma then AppendChar(line, ',')
      else if CurTok.Kind = tkMinus then AppendChar(line, '-')
      else if CurTok.Kind = tkPlus then AppendChar(line, '+')
      else if CurTok.Kind = tkLBrack then AppendChar(line, '[')
      else if CurTok.Kind = tkRBrack then AppendChar(line, ']')
      else
        Error('asm: unexpected token in instruction: ' + dir);
      Next;
    end;
    AsmAddInlineLine(line, hole0, holeN);
  end;

  Expect(tkEnd, 'end');
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := InlineAsmLineCount - startOff;
end;
{$endif}

{ Append one operand-position identifier for the xtensa text path. Registers
  and branch-line labels pass through. A Pascal variable is legal only as the
  MEMORY operand of a load/store (`l32i a2, x`) or after `la` — everywhere else
  it is refused, because xtensa has no operand form to substitute it into: the
  l32i/s32i offset is an UNSIGNED imm8*4 and frame offsets are negative. The
  legal positions become an `@fp` / `@glob` / `@data` marker plus an offset
  hole, and the engine materializes the address at codegen (asmtext_xtensa.inc).
  A var/ref param yields its SLOT, which holds the address — the same raw-slot
  rule the other targets' captures use. }
procedure AsmXtensaAppendIdent(var line: AnsiString; const nm, dir: AnsiString; branchLine: Boolean; var holeN: Integer);
var rnum, idx: Integer;
begin
  if AsmXtensaRegNum(nm, rnum) then begin AppendString(line, nm); Exit; end;
  if branchLine then begin AppendString(line, nm); Exit; end;
  idx := FindSym(nm);
  if idx < 0 then Error('asm: unknown symbol: ' + nm);
  if not (AsmXtensaIsLoadStore(dir) or CaseEqual(dir, 'la')) then
    Error('asm: variable "' + nm + '" can only be a load/store operand or `la <reg>, ' + nm
          + '` on xtensa (no frame-offset operand form)');
  if Syms[idx].Kind = skGlobal then
  begin
    AppendString(line, '@glob');
    AsmAddInlineHole(Syms[idx].Offset);
    Inc(holeN);
    Exit;
  end;
  if (Syms[idx].Kind <> skLocal) and (Syms[idx].Kind <> skParam) then
    Error('asm: operand must be a local, param, global, or register: ' + nm);
  AppendString(line, '@fp');
  AsmAddInlineHole(Syms[idx].Offset);
  Inc(holeN);
end;

function AsmXtensaIsBranchOrJump(const mn: AnsiString): Boolean;
begin
  Result := CaseEqual(mn,'j')
    or CaseEqual(mn,'beq') or CaseEqual(mn,'bne')
    or CaseEqual(mn,'blt') or CaseEqual(mn,'bge')
    or CaseEqual(mn,'bltu') or CaseEqual(mn,'bgeu');
end;

procedure AsmParseBodyTextXtensa(var startOff, len: Integer);
var
  dir, line: AnsiString;
  dirLine, hole0, holeN: Integer;
  branchLine: Boolean;
begin
  startOff := InlineAsmLineCount;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) then
    begin
      Next;  { skip stray punctuation defensively, same as the x64 path }
      Continue;
    end;

    dir := CurTok.SVal;
    dirLine := CurTok.Line;
    Next;

    if CurTok.Kind = tkColon then
    begin
      line := dir; AppendChar(line, ':');
      AsmAddInlineLine(line, 0, 0);
      Next;
      Continue;
    end;

    line := dir;
    AppendChar(line, ' ');
    branchLine := AsmXtensaIsBranchOrJump(dir);
    hole0 := InlineAsmHoleCount; holeN := 0;
    while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) and (CurTok.Line = dirLine) do
    begin
      if AsmTokIsWordLike(CurTok.Kind) then
        AsmXtensaAppendIdent(line, CurTok.SVal, dir, branchLine, holeN)
      else if CurTok.Kind = tkInteger then
        AppendString(line, AsmEncIntToStr(CurTok.IVal))
      else if CurTok.Kind = tkComma then AppendChar(line, ',')
      else if CurTok.Kind = tkMinus then AppendChar(line, '-')
      else
        Error('asm: unexpected token in instruction: ' + dir);
      Next;
    end;
    AsmAddInlineLine(line, hole0, holeN);
  end;

  Expect(tkEnd, 'end');

  { Optional clobber list: ['reg', ...] — parsed and discarded, same as the
    x86-64 path. }
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := InlineAsmLineCount - startOff;
end;

procedure AsmParseBodyTextRv32(var startOff, len: Integer);
var
  dir, line, nm: AnsiString;
  dirLine, idx, rnum, hole0, holeN: Integer;
  branchLine: Boolean;
begin
  startOff := InlineAsmLineCount;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) then
    begin
      Next;  { skip stray punctuation defensively, same as the x64 path }
      Continue;
    end;

    dir := CurTok.SVal;
    dirLine := CurTok.Line;
    Next;

    if CurTok.Kind = tkColon then
    begin
      line := dir; AppendChar(line, ':');
      AsmAddInlineLine(line, 0, 0);
      Next;
      Continue;
    end;

    { la <reg>, <name>: address materialization — the one place a Pascal
      global is legal. Global -> 'la reg,@glob' + BSS-offset hole (the rv32
      engine expands @glob into an auipc/jal/literal EmitGlobRef sequence at
      codegen); local/param -> plain 'addi reg,s0,<off>'. }
    if CaseEqual(dir, 'la') and (CurTok.Kind = tkIdent) and (CurTok.Line = dirLine)
       and AsmRv32RegNum(CurTok.SVal, rnum) then
    begin
      nm := CurTok.SVal;
      Next;
      if CurTok.Kind <> tkComma then Error('asm: la needs <reg>, <name>');
      Next;
      if not AsmTokIsWordLike(CurTok.Kind) then Error('asm: la needs a variable name');
      idx := FindSym(CurTok.SVal);
      if idx < 0 then Error('asm: unknown symbol: ' + CurTok.SVal);
      if Syms[idx].Kind = skGlobal then
      begin
        line := 'la ';
        AppendString(line, nm);
        AppendString(line, ',@glob');
        AsmAddInlineLine(line, AsmAddInlineHole(Syms[idx].Offset), 1);
      end
      else if (Syms[idx].Kind = skLocal) or (Syms[idx].Kind = skParam) then
      begin
        line := 'addi ';
        AppendString(line, nm);
        AppendString(line, ',s0,');
        AppendString(line, AsmEncIntToStr(Syms[idx].Offset));
        AsmAddInlineLine(line, 0, 0);
      end
      else
        Error('asm: la operand must be a local, param, or global: ' + CurTok.SVal);
      Next;
      Continue;
    end;

    line := dir;
    AppendChar(line, ' ');
    branchLine := AsmRv32IsBranchOrJump(dir);
    hole0 := 0; holeN := 0;
    while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) and (CurTok.Line = dirLine) do
    begin
      if AsmTokIsWordLike(CurTok.Kind) then
        AsmRv32AppendIdent(line, CurTok.SVal, branchLine)
      else if CurTok.Kind = tkInteger then
        AppendString(line, AsmEncIntToStr(CurTok.IVal))
      else if CurTok.Kind = tkComma then AppendChar(line, ',')
      else if CurTok.Kind = tkMinus then AppendChar(line, '-')
      else if CurTok.Kind = tkLParen then AppendChar(line, '(')
      else if CurTok.Kind = tkRParen then AppendChar(line, ')')
      else
        Error('asm: unexpected token in instruction: ' + dir);
      Next;
    end;
    AsmAddInlineLine(line, hole0, holeN);
  end;

  Expect(tkEnd, 'end');

  { Optional clobber list: ['reg', ...] — parsed and discarded, same as the
    x86-64 path. }
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := InlineAsmLineCount - startOff;
end;

const
  ASM_MAX_LOCAL_LABELS = 256;
  ASM_MAX_LOCAL_FIXUPS = 512;

{ Parse a full asm block body (after the 'asm' keyword) up to 'end', encoding
  into AsmBytes. Handles raw data directives db/dw/dd/dq, `name:` labels, and
  jmp/call/jcc <label> branches (rel32, forward + backward — see
  devdocs/developer/inline-asm.md TODO #1). Branches are encoded via
  lib/asmcore's AsmEncodeX64 (PatchOp(4)) the same way the standalone `.asm`
  frontend (compiler/asmfront.inc) resolves its own labels: record a fixup at
  the patch site, resolve target-(patch+4) once every label is known.
  startOff is set to the buffer offset where this block's bytes begin; len is
  the byte count. Also consumes the optional clobber list:
  end ['eax', ...] ;  (parsed, ignored — this codegen keeps nothing live in
  registers across statements). }
procedure AsmParseBody(var startOff, len: Integer);
var
  dir, branchTarget: AnsiString;
  v, rel: Int64;
  dirLine, dummyNum, dummySize, baseOff, k, tgt, li: Integer;
  found, numLbl: Boolean;
  instr: TAsmInstr;
  buf: TAsmByteBuf;
  patches: TAsmPatchList;
  lblName: array[0..ASM_MAX_LOCAL_LABELS-1] of AnsiString;
  lblOff:  array[0..ASM_MAX_LOCAL_LABELS-1] of Integer;
  lblCount: Integer;
  fixPos:  array[0..ASM_MAX_LOCAL_FIXUPS-1] of Integer;
  fixName: array[0..ASM_MAX_LOCAL_FIXUPS-1] of AnsiString;
  fixCount: Integer;
begin
  { The encoder below emits x86-64 bytes only. Cross targets take the text-
    capture path instead (replayed through their EmitAsmXxx engine at
    codegen); targets not wired yet get a clear error. }
  if TargetArch = TARGET_RISCV32 then
  begin
    AsmParseBodyTextRv32(startOff, len);
    Exit;
  end;
{$ifndef PXX_NO_AARCH64}
  if TargetArch = TARGET_AARCH64 then
  begin
    AsmParseBodyTextA64(startOff, len);
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_ARM32}
  if TargetArch = TARGET_ARM32 then
  begin
    AsmParseBodyTextArm32(startOff, len);
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_I386}
  if TargetArch = TARGET_I386 then
  begin
    AsmParseBodyText386(startOff, len);
    Exit;
  end;
{$endif}
  if TargetArch = TARGET_XTENSA then
  begin
    AsmParseBodyTextXtensa(startOff, len);
    Exit;
  end;
  if TargetArch <> TARGET_X86_64 then
    Error('inline asm not supported for this target');
  startOff := AsmBytesCount;
  lblCount := 0;
  fixCount := 0;
  numLbl := False;

  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    if not AsmTokIsWordLike(CurTok.Kind) and
       not (numLbl and (CurTok.Kind = tkInteger) and (Tokens[TokPos].Kind = tkColon)) then
    begin
      numLbl := PasSourceNow and (CurTok.Kind = tkAt);   { `@1:` }
      Next;  { skip stray punctuation defensively }
      Continue;
    end;

    if CurTok.Kind = tkInteger then dir := '@' + AIntToStr(CurTok.IVal)
    else dir := CurTok.SVal;
    numLbl := False;
    dirLine := CurTok.Line;
    Next;   { tentatively consume the identifier to check for a trailing ':' }

    if CurTok.Kind = tkColon then
    begin
      if lblCount >= ASM_MAX_LOCAL_LABELS then Error('asm: too many labels');
      lblName[lblCount] := dir;
      lblOff[lblCount] := AsmBytesCount;
      Inc(lblCount);
      Next;   { consume ':' — a label may stand alone or prefix an instruction }
      Continue;
    end;

    if CaseEqual(dir,'db') or CaseEqual(dir,'dw') or CaseEqual(dir,'dd') or CaseEqual(dir,'dq') then
    begin
      repeat
        if CurTok.Kind <> tkInteger then Error('asm: expected integer constant');
        v := CurTok.IVal;
        Next;
        if CaseEqual(dir,'db') then AsmB(Integer(v and $FF))
        else if CaseEqual(dir,'dw') then AsmI16(v)
        else if CaseEqual(dir,'dd') then AsmI32(v)
        else AsmI64(v);
      until not Eat(tkComma);
    end
    else if AsmIsBranchMnem(dir) then
    begin
      { `jnz @l`: the @ of a local label, skipped where it is declared too
        bug-p-a-jump-to-a-local-label-of-asm-is-refused }
      numLbl := False;
      if PasSourceNow then
        while CurTok.Kind = tkAt do begin Next; numLbl := CurTok.Kind = tkInteger; end;
      if (CurTok.Kind <> tkIdent) and not numLbl then Error('asm: "' + dir + '" needs a label target');
      if not numLbl and AsmRegNum(CurTok.SVal, dummyNum, dummySize) then
        Error('asm: "' + dir + '" target must be a label, not a register');
      if numLbl then branchTarget := '@' + AIntToStr(CurTok.IVal) else branchTarget := CurTok.SVal;
      Next;
      instr.Mnemonic := dir;
      instr.OperandCount := 1;
      instr.Operands[0] := PatchOp(4);
      baseOff := AsmBytesCount;
      BufInit(buf);
      PatchListInit(patches);
      if not AsmEncodeX64(instr, buf, patches) then
        Error('asm: ' + AsmCoreLastError);
      for k := 0 to buf.Len - 1 do AsmB(buf.Bytes[k]);
      if patches.Count <> 1 then
        Error('asm: internal: branch "' + dir + '" produced an unexpected number of patch sites');
      if fixCount >= ASM_MAX_LOCAL_FIXUPS then Error('asm: too many branch fixups');
      fixPos[fixCount] := baseOff + patches.Items[0].Offset;
      fixName[fixCount] := branchTarget;
      Inc(fixCount);
    end
    else
    begin
      if not AsmEncodeOneNamed(dir, dirLine) then Error('asm: unknown instruction: ' + dir);
    end;
  end;

  { resolve branch fixups: rel32 = target - (patchPos + 4) }
  for k := 0 to fixCount - 1 do
  begin
    found := False; tgt := 0;
    for li := 0 to lblCount - 1 do
      if CaseEqual(lblName[li], fixName[k]) then begin tgt := lblOff[li]; found := True; end;
    if not found then Error('asm: undefined label "' + fixName[k] + '"');
    rel := tgt - (fixPos[k] + 4);
    AsmBytes[fixPos[k]]   := Byte(rel and $FF);
    AsmBytes[fixPos[k]+1] := Byte((rel shr 8) and $FF);
    AsmBytes[fixPos[k]+2] := Byte((rel shr 16) and $FF);
    AsmBytes[fixPos[k]+3] := Byte((rel shr 24) and $FF);
  end;

  Expect(tkEnd, 'end');

  { Optional clobber list: ['reg', ...] — parsed and discarded. }
  if CurTok.Kind = tkLBrack then
  begin
    Next;
    while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkRBrack, ']');
  end;
  Eat(tkSemicolon);

  len := AsmBytesCount - startOff;
end;
