{ SPDX-License-Identifier: MPL-2.0 }
{ ===== IR -> Xtensa LX6/LX7 (Call0 ABI) machine code (cross target) ===== }
{ Register use: a2 = primary value, a3 = secondary, a4 = branch helper,
  a8/a9 = address/scratch temps, a15 = frame pointer, a1 = sp, a0 = ra. }

procedure XtensaAlignCode4;
{ Pad with 3-byte NOPs until CodeLen is 4-aligned (terminates in <= 3 steps). }
begin
  while (CodeLen mod 4) <> 0 do
    xtensa_nop;
end;

procedure XtensaEmitLitHeader;
{ Emit a jump over a 4-aligned 32-bit literal slot. The caller must emit
  exactly 4 literal bytes next, then `xtensa_l32r(rd, $FFFF)`: L32R offsets
  are one-extended (always negative), so the literal sits right before the
  4-aligned L32R and imm16 = -1 word. }
var jPos, litPos: Integer;
begin
  jPos := CodeLen;
  litPos := ((jPos + 3 + 3) div 4) * 4;
  xtensa_j((litPos + 4) - jPos);
  while CodeLen < litPos do
    EmitB(0);
end;

procedure XtensaAddSp(delta: Integer);
{ sp := sp + delta for a delta the CALLER computed -- an argument block, a
  spill count. addi encodes -128..127 and nothing checked that before emitting
  `addi sp, sp, nArgs*4`: a 32-word call (pyeval's closure bridge, appended to
  every Nil Python program) is 128 bytes, one past the range, so Nil Python
  could not build for Call0 at all. Split into in-range steps rather than
  going through a scratch register: every site runs right after a call, where
  a2/a3 hold the result, so no register is free by construction. Steps are
  multiples of 16, so sp stays 16-aligned between them. }
begin
  while delta > 127 do
  begin
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 112);
    Dec(delta, 112);
  end;
  while delta < -128 do
  begin
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -128);
    Inc(delta, 128);
  end;
  if delta <> 0 then
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, delta);
end;

function XtLitReuse(rd, kind: Integer; v: Int32): Boolean;
{ An L32R back to a literal of the same kind and value already emitted in
  this body, when one is in reach (L32R reaches 256 KiB back from the aligned
  pc). Not inside XtensaWideBegin/End: a reused load is 3 bytes where a fresh
  one is 7..10, and wide code counts bytes. }
var i, base, off: Integer;
begin
  Result := False;
  if (not XtLitOn) or (XtensaWideDepth > 0) then Exit;
  base := (CodeLen + 3) and (not 3);
  for i := XtLitCount - 1 downto 0 do
    if (XtLitKind[i] = kind) and (XtLitVal[i] = v) then
    begin
      off := XtLitPos[i] - base;
      if off < -262144 then Exit;
      xtensa_l32r(rd, (off div 4) and $FFFF);
      Result := True;
      Exit;
    end;
end;

procedure XtLitNote(kind: Integer; v: Int32; litPos: Integer);
begin
  if XtLitOn and (XtLitCount <= High(XtLitPos)) then
  begin
    XtLitKind[XtLitCount] := kind;
    XtLitVal[XtLitCount] := v;
    XtLitPos[XtLitCount] := litPos;
    Inc(XtLitCount);
  end;
end;

procedure EmitLoadConstXtensa(rd: Integer; v: Int32);
var litPos: Integer;
begin
  if (v >= -2048) and (v <= 2047) then
    xtensa_movi(rd, v)
  else if not XtLitReuse(rd, 0, v) then
  begin
    XtensaEmitLitHeader;
    litPos := CodeLen;
    EmitI32(v);
    xtensa_l32r(rd, $FFFF);
    XtLitNote(0, v, litPos);
  end;
end;

procedure EmitLoadDataRefXtensa(rd: Integer; dataOff: Integer);
var litPos: Integer;
begin
  if XtLitReuse(rd, 1, dataOff) then Exit;
  XtensaEmitLitHeader;
  litPos := CodeLen;
  EmitDataRef(dataOff);
  xtensa_l32r(rd, $FFFF);
  XtLitNote(1, dataOff, litPos);
end;

procedure EmitLoadGlobAddrXtensa(rd: Integer; bssOff: Integer);
var litPos: Integer;
begin
  if XtLitReuse(rd, 2, bssOff) then Exit;
  XtensaEmitLitHeader;
  litPos := CodeLen;
  EmitGlobRef(bssOff);
  xtensa_l32r(rd, $FFFF);
  XtLitNote(2, bssOff, litPos);
end;

function EmitXtensaCallByAddr(procIdx: Integer): Boolean;
{ A call CALL8/CALL0 may not reach: its address from a literal, which the
  other calls of that routine in this body load too. Six bytes a call, where
  EmitXtensaLongCallSlot needs some 27 for its pc-relative one: 1.2 of the
  3.3 MB of examples/esp32/nilpy-logger-s3. The site goes in ProcAddrFix, like
  @proc: every image and object writer fills those in, and an address in a body
  is an edge of the call graph to DCE. False where that list cannot say it:
  - pyeval's two hooks, which are aimed at a stand-in when only their address
    is taken (DceCondRoots, LazyDrain);
  - a body that is already there, in C: a later one of the same name takes the
    proc row over, and only CallFixTarget remembers which one was meant;
  - a list nearly full.
  a8 is the hidden result address under Call0, see EmitXtensaLongCallSlot. }
var rd, litPos: Integer;
begin
  Result := False;
  if ProcAddrFixCount >= MAX_CALLFIX - 16384 then Exit;
  if (Procs[procIdx].BodyAddr >= 0) and not IsNilPyFrontend then Exit;
  if IsNilPyFrontend then
    if (Procs[procIdx].Name = 'PyCallKey1') or (Procs[procIdx].Name = 'pyvar_callv0') then Exit;
  rd := reg_xtensa_a8;
  if XtensaABI <> XTENSA_ABI_WINDOWED then rd := reg_xtensa_a9;
  if not XtLitReuse(rd, 3, procIdx) then
  begin
    XtensaEmitLitHeader;
    litPos := CodeLen;
    ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
    ProcAddrFix[ProcAddrFixCount].ProcIdx := procIdx;
    Inc(ProcAddrFixCount);
    EmitI32(0);
    xtensa_l32r(rd, $FFFF);
    XtLitNote(3, procIdx, litPos);
  end;
  if XtensaABI = XTENSA_ABI_WINDOWED then xtensa_callx8(rd) else xtensa_callx0(rd);
  Result := True;
end;

procedure XtLoadVmtSlot(rd, slot: Integer);
{ rd = the code address in slot `slot` of the VMT rd points at. L32I reaches
  1020 bytes, 128 slots: a virtual call on a class with more methods than that
  (Python's Decimal) was refused as "l32i offset displacement 1024". }
var off: Integer;
begin
  off := slot * 8;
  if off > 1020 then
  begin
    xtensa_addmi(rd, rd, (off div 256) * 256);
    off := off mod 256;
  end;
  xtensa_l32i(rd, rd, off);
end;

function XtRegName(r: Integer): AnsiString;
{ 'a<n>' for the text assembler, so a register CHOSEN by ABI can still be
  spelled into an EmitAsmXtensa block. }
begin
  XtRegName := 'a' + AIntToStr(r);
end;

{ ===== FROZEN-STRING LENGTH PREFIX, xtensa =====
  Declared at the TOP of the file, above every use, because PXX prescans headers
  and FPC is single-pass: helpers placed next to their first caller build fine
  here and fail the FPC seed canary. That is not a hypothetical — it happened on
  aarch64, where `make compiler/pascal26` and --tier quick BOTH passed while the
  seed build was broken.

  xtensa is 32-bit, so this follows ARM32's shape and NOT aarch64's: the WIDE
  prefix is TWO stores, the low word plus an explicit zero high word, and since
  xtensa has no zero register the store helper needs a scratch register to hold
  the zero. A copyist working from the 64-bit helper writes ONE store and leaves
  garbage in the high half of the length.

  No hand-assembled hex here, unlike aarch64 and arm32: xtensa has a real
  encoder layer in xtensaenc.inc, so these call xtensa_s8i / xtensa_l8ui /
  xtensa_s32i / xtensa_l32i / xtensa_addi — the same encoders the rest of this
  backend already runs through. The default path's encodings are therefore
  unchanged by CONSTRUCTION rather than by a bit-for-bit re-derivation: at
  FrozenStrPrefixSize = 8 each helper emits the identical encoder calls the
  literal sequence it replaces already made.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

procedure EmitStoreStrLenXtensa(lenReg, bufReg, zeroReg: Integer; dstTk: TTypeKind);
{ [a<bufReg>] := a<lenReg>, at dstTk's prefix width. The 8-byte form writes the
  low word then a zero high word and CLOBBERS a<zeroReg> to do it; the 1-byte
  form writes one byte and leaves the scratch alone. Passing lenReg as zeroReg
  is safe and is what the one-char arm does — the length store has already
  happened by the time the zero is materialised. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    xtensa_s8i(lenReg, bufReg, 0)
  else
  begin
    xtensa_s32i(lenReg, bufReg, 0);
    xtensa_movi(zeroReg, 0);
    xtensa_s32i(zeroReg, bufReg, 4);
  end;
end;

procedure EmitLoadStrLenXtensa(lenReg, bufReg: Integer; srcTk: TTypeKind);
{ a<lenReg> := [a<bufReg>], at srcTk's prefix width. L8UI is the only 8-bit load
  this ISA has and it ZERO-extends, which is what makes the result safe to use
  directly as a byte count; a sign-extending load would give a length in the
  billions for any string longer than 127. The wide form reads only the low
  word, as every existing reader in this file already did. }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    xtensa_l8ui(lenReg, bufReg, 0)
  else
    xtensa_l32i(lenReg, bufReg, 0);
end;

procedure EmitLeaStrDataXtensa(dstReg, srcReg: Integer; tk: TTypeKind);
{ a<dstReg> := a<srcReg> + tk's prefix size — the address of the first
  CHARACTER. The offset and the prefix width are ONE number; a site that adds 8
  after storing a 1-byte length puts the chars seven bytes too far in, which is
  why this shares FrozenStrPrefixSize with the length helpers rather than
  spelling the number itself. dstReg = srcReg steps a pointer in place. }
begin
  xtensa_addi(dstReg, srcReg, FrozenStrPrefixSize(tk));
end;

procedure EmitStoreCharAtStrDataXtensa(charReg, bufReg: Integer; tk: TTypeKind);
{ [a<bufReg> + prefix] := a<charReg> as a byte — the single character of a
  one-char string, written where tk says the chars begin. Shares its width with
  EmitStoreStrLenXtensa by construction, which is the point: these two are the
  pair that has to agree, and spelling both as a literal 8 is what made them
  able to disagree. }
begin
  xtensa_s8i(charReg, bufReg, FrozenStrPrefixSize(tk));
end;

function XtensaMarshalReg4: Integer;
{ The FOURTH register of the string-helper marshalling quad (lenA, srcA, then
  two more that differ per helper).

  a7 ON CALL0, a3 UNDER WINDOWED, AND THE DIFFERENCE IS A BUG THAT TOOK FIVE
  ROUNDS TO FIND. The quad was chosen as a4-a7 because the Xtensa windowed ABI
  says a2-a7 survive a call8 -- which is TRUE OF THE ABI and false of this
  compiler, because EmitFrameAddrXtensa below puts the WINDOWED FRAME POINTER
  in a7. So every managed-string concat and compare overwrote the frame pointer
  and every subsequent local reference (`addi aN, a7, -off`) read from garbage.

  Measured 2026-08-31 on `r := Copy(s,2,3)` under qemu-xtensa: A07=00000001 --
  literally the `movi a7, 1` this arm emits for a Char operand's length -- and
  the fault is the very next frame-relative load, `addi a2, a7, -32; l32i a2,
  a2, 0` at 0xFFFFFFE1. SIGBUS.

  The fault is FAR from the cause and looks nothing like it: rounds 1-5 of the
  ticket killed misaligned word copy, `sp`-movement volume, call depth, the
  prologue's plain-addi ABI violation, and frame size -- all shape properties,
  all matched by a program that passes. This is a CONTENT property (which
  register holds what), which is the class the ticket had concluded it needed.
  bug-a-xtensa-windowed-abi-faults-on-frozen-strings-copy-and-dynarray-setlength

  a3 is free here on both ABIs: the operands have already been pushed to
  expression slots, IREmitNodeXtensa leaves its value in a2, and the quad is
  consumed into a10-a13 (windowed) or a2-a5 (Call0) before anything else runs.
  Returning a7 on Call0 keeps that arm byte-identical. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
    XtensaMarshalReg4 := reg_xtensa_a3
  else
    XtensaMarshalReg4 := reg_xtensa_a7;
end;

{ Note one frame-slot access for XtChooseFpBias (first pass only). }
procedure XtFpNote(off, sz: Integer);
begin
  if not XtFpRec then Exit;
  if XtFpN >= Length(XtFpOff) then
  begin
    if XtFpN >= 65536 then begin XtFpRec := False; XtFpN := -1; Exit; end;
    SetLength(XtFpOff, XtFpN * 2 + 256);
    SetLength(XtFpSz, XtFpN * 2 + 256);
  end;
  XtFpOff[XtFpN] := off;
  XtFpSz[XtFpN] := sz;
  Inc(XtFpN);
end;

procedure EmitFrameAddrXtensa(rd: Integer; off: Integer);
var fp: Integer;
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    fp := reg_xtensa_a7;
    { a fallback after XtFrameDirect said no is the SAME access, already noted }
    if off <> XtFpLastProbe then XtFpNote(off, 0);
    XtFpLastProbe := Low(Integer);
    off := off + XtFpBias;
  end
  else
    fp := reg_xtensa_a15;
  if (off >= -128) and (off <= 127) then
    xtensa_addi(rd, fp, off)
  else
  begin
    EmitLoadConstXtensa(rd, off);
    xtensa_add(rd, fp, rd);
  end;
end;

function XtFrameDirect(off, sz: Integer; var adj: Integer): Boolean;
{ True when a frame slot at symbol offset `off` can be loaded or stored as
  [a7 + adj] in one instruction (windowed only: a7 is biased by XT_FP_BIAS).
  sz = 8 checks both words. The 8- and 16-bit encoders do not range-check,
  so the reach is checked here. }
var lim: Integer;
begin
  Result := False;
  if XtensaABI <> XTENSA_ABI_WINDOWED then Exit;
  XtFpNote(off, sz);
  XtFpLastProbe := off;
  adj := off + XtFpBias;
  if adj < 0 then Exit;
  case sz of
    1: lim := 255;
    2: lim := 510;
    4: lim := 1020;
    8: lim := 1016;
  else
    Exit;
  end;
  if adj > lim then Exit;
  if (sz >= 2) and ((adj mod (sz - (sz div 8) * 4)) <> 0) then Exit;
  Result := True;
end;

function XtFrameFar(off, sz, rd: Integer; var adj: Integer): Boolean;
{ For a windowed frame slot more than 128 bytes below the biased a7, where
  XtFrameDirect says no: emit `addmi rd, a7, H` (H a multiple of 256) and
  return True with adj = the remainder, 0..255, for the access immediate.
  That is 3 bytes plus the access, where the generic path is a movi, an add
  and the access at 0 (7 bytes for a word). Slots from -128 to -1 stay on the
  generic path: there an addi plus an access at 0 is already 5 bytes. Emits
  nothing when it returns False. sz = 8 checks both words. }
var a, h, rem: Integer;
begin
  Result := False;
  if XtensaABI <> XTENSA_ABI_WINDOWED then Exit;
  if not ((sz = 1) or (sz = 2) or (sz = 4) or (sz = 8)) then Exit;
  a := off + XtFpBias;
  if (a >= -128) or (a < -32768) then Exit;
  h := -(((-a) + 255) div 256) * 256;
  rem := a - h;
  if (sz >= 2) and ((rem mod (sz - (sz div 8) * 4)) <> 0) then Exit;
  xtensa_addmi(rd, reg_xtensa_a7, h);
  adj := rem;
  Result := True;
end;

procedure EmitSizedLoadOffXtensa(rd, rs, off: Integer; sz: Integer; sgn: Boolean);
{ rd := [rs + off]; off already checked by XtFrameDirect. rd must not be a9. }
begin
  if sz = 1 then
  begin
    xtensa_l8ui(rd, rs, off);
    if sgn then
    begin
      xtensa_movi(reg_xtensa_a9, 128);
      xtensa_xor(rd, rd, reg_xtensa_a9);
      xtensa_sub(rd, rd, reg_xtensa_a9);
    end;
  end
  else if sz = 2 then
  begin
    if sgn then xtensa_l16si(rd, rs, off) else xtensa_l16ui(rd, rs, off);
  end
  else
    xtensa_l32i(rd, rs, off);
end;

procedure EmitSizedStoreOffXtensa(rt, rs, off: Integer; sz: Integer);
begin
  if sz = 1 then
    xtensa_s8i(rt, rs, off)
  else if sz = 2 then
    xtensa_s16i(rt, rs, off)
  else
    xtensa_s32i(rt, rs, off);
end;

procedure EmitSizedLoadXtensa(rd, rs: Integer; sz: Integer; sgn: Boolean);
{ rd must not be a9 (used as sign-extension scratch). }
begin
  if sz = 1 then
  begin
    xtensa_l8ui(rd, rs, 0);
    if sgn then
    begin
      { No signed 8-bit load: rd := (rd xor 128) - 128. }
      xtensa_movi(reg_xtensa_a9, 128);
      xtensa_xor(rd, rd, reg_xtensa_a9);
      xtensa_sub(rd, rd, reg_xtensa_a9);
    end;
  end
  else if sz = 2 then
  begin
    if sgn then xtensa_l16si(rd, rs, 0) else xtensa_l16ui(rd, rs, 0);
  end
  else
    xtensa_l32i(rd, rs, 0);
end;

procedure EmitSizedStoreXtensa(rt, rs: Integer; sz: Integer);
begin
  if sz = 1 then
    xtensa_s8i(rt, rs, 0)
  else if sz = 2 then
    xtensa_s16i(rt, rs, 0)
  else
    xtensa_s32i(rt, rs, 0);
end;

procedure EmitUnalignedLoadXtensa(rd, rs, off, sz: Integer; sgn: Boolean);
{ Load sz bytes from [rs+off] into rd WITHOUT assuming the address is aligned.

  WHY THIS EXISTS: xtensa's l32i and l16ui/l16si FAULT on a misaligned address
  -- not "absorb it slowly" as on x86-64, and not "emulated by qemu" as on
  arm32/riscv32, but SIGBUS. A `packed record` puts fields at unaligned offsets
  ON PURPOSE (wire formats, file headers), so on this target the ordinary sized
  load is simply not available for them.
  bug-a-xtensa-unaligned-packed-record-field-access-faults

  rd, rs and rt must not be a8 or a9: this builds the value in a8 and uses a9 as
  the byte temp, so that rd MAY EQUAL rs -- which is the common case, since
  IR_LOAD_MEM materialises the address into a2 and wants the value in a2. A
  version that accumulated into rd would destroy the address on its first byte.

  THE SHIFT AMOUNT IS LATCHED ONCE. This ISA has no shift-by-immediate: SSL sets
  SAR from a register and SLL then uses it, so a9 carries 8 into `ssl` and is
  free again immediately -- nothing between here and the last `sll` writes SAR. }
begin
  if sz = 1 then
  begin
    { one byte is aligned by definition; this is the ordinary load }
    xtensa_l8ui(rd, rs, off);
    if sgn then
    begin
      xtensa_movi(reg_xtensa_a9, 128);
      xtensa_xor(rd, rd, reg_xtensa_a9);
      xtensa_sub(rd, rd, reg_xtensa_a9);
    end;
    Exit;
  end;
  xtensa_movi(reg_xtensa_a9, 8);
  xtensa_ssl(reg_xtensa_a9);                   { SAR := left-shift-by-8 }
  if sz = 2 then
  begin
    xtensa_l8ui(reg_xtensa_a8, rs, off + 1);
    xtensa_l8ui(reg_xtensa_a9, rs, off);
    xtensa_sll(reg_xtensa_a8, reg_xtensa_a8);
    xtensa_or(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a9);
    xtensa_mov(rd, reg_xtensa_a8);
    if sgn then
    begin
      { no l16si here, so sign-extend from bit 15 the same way the byte load
        does from bit 7: (v xor 2^15) - 2^15. 32768 is outside movi's range. }
      EmitLoadConstXtensa(reg_xtensa_a9, 32768);
      xtensa_xor(rd, rd, reg_xtensa_a9);
      xtensa_sub(rd, rd, reg_xtensa_a9);
    end;
    Exit;
  end;
  { four bytes, high first, little-endian }
  xtensa_l8ui(reg_xtensa_a8, rs, off + 3);
  xtensa_l8ui(reg_xtensa_a9, rs, off + 2);
  xtensa_sll(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_or(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a9);
  xtensa_l8ui(reg_xtensa_a9, rs, off + 1);
  xtensa_sll(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_or(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a9);
  xtensa_l8ui(reg_xtensa_a9, rs, off);
  xtensa_sll(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_or(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a9);
  xtensa_mov(rd, reg_xtensa_a8);
end;

procedure EmitUnalignedStoreXtensa(rt, rs, off, sz: Integer);
{ Store the low sz bytes of rt to [rs+off] without assuming alignment. rt and rs
  must not be a8/a9; rt is COPIED into a8 before any shifting, so the caller's
  value register survives. See EmitUnalignedLoadXtensa for why this exists and
  why the shift amount is latched once (SSR here, since this shifts right). }
begin
  xtensa_s8i(rt, rs, off);
  if sz = 1 then Exit;
  xtensa_movi(reg_xtensa_a9, 8);
  xtensa_ssr(reg_xtensa_a9);                   { SAR := right-shift-by-8 }
  xtensa_mov(reg_xtensa_a8, rt);
  xtensa_srl(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_s8i(reg_xtensa_a8, rs, off + 1);
  if sz = 2 then Exit;
  xtensa_srl(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_s8i(reg_xtensa_a8, rs, off + 2);
  xtensa_srl(reg_xtensa_a8, reg_xtensa_a8);
  xtensa_s8i(reg_xtensa_a8, rs, off + 3);
end;

function XtensaAddrIsRagged(addrNode: Integer): Boolean;
{ Does this address node reach into a record whose layout is ragged -- i.e. may
  the address be misaligned for the access about to be made? The bit is set at
  the one Pascal field-access door in ir.inc; see IRFieldRaggedBit there and
  RecHasMisalignedField in symtab.inc for why the question is about OFFSETS and
  not about the `packed` keyword.

  Answered from the ADDRESS node rather than from the load/store, because the
  address is what knows: an IR_FIELD reached through an array element or a
  nested record carries the bit just the same, and the memory op itself has no
  type information beyond a width. }
begin
  XtensaAddrIsRagged := (addrNode >= 0) and (IRKind[addrNode] = IR_FIELD) and
                        (IRC[addrNode] = 1);
end;

procedure XtSetWordLoad(rd, rs, off: Integer; ragged: Boolean);
{ rd := word off of the set at [rs]; byte by byte (through a8, a9) when the set
  is a packed record's field that may lie at an odd address.
  bug-p-xtensa-whole-set-operations-on-a-packed-field-fault }
begin
  if ragged then EmitUnalignedLoadXtensa(rd, rs, off, 4, False)
  else xtensa_l32i(rd, rs, off);
end;

function XtFieldOffFits(addrNode, sz: Integer; var off: Integer): Boolean;
{ Is addrNode a constant-offset field access whose offset fits the l8ui/l16*/
  l32i (and s8i/s16i/s32i) immediate for an access of sz bytes, so the offset
  can ride in the load or store instead of being added to the base first
  (riscv32's 0464cc9378)? sz = 8 is the two-word pair, both within l32i reach.
  A RAGGED field is never folded: it takes the unaligned byte path. }
begin
  Result := False;
  if (addrNode < 0) or (IRKind[addrNode] <> IR_FIELD) then Exit;
  if IRC[addrNode] = 1 then Exit;               { ragged: XtensaAddrIsRagged }
  if (IRIVal[addrNode] < 0) or (IRIVal[addrNode] > 1020) then Exit;
  off := Integer(IRIVal[addrNode]);
  case sz of
    1: Result := off <= 255;
    2: Result := (off <= 510) and ((off and 1) = 0);
    4: Result := (off and 3) = 0;
    8: Result := ((off and 3) = 0) and (off + 4 <= 1020);
  end;
end;

procedure EmitLoadVarRegXtensa(rd, idx: Integer);
{ rd := the value of symbol idx (one word or less). Touches rd, a8 and a9
  only, so a held value in any other register survives it (XtLeafOperand). }
var tk: TTypeKind; sz, adj: Integer; sgn: Boolean;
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
    EmitLoadGlobAddrXtensa(reg_xtensa_a8, Syms[idx].Offset);
    EmitSizedLoadXtensa(rd, reg_xtensa_a8, sz, sgn);
  end
  else if (Syms[idx].Kind = skParam) and Syms[idx].IsRef and
          XtFrameDirect(Syms[idx].Offset, 4, adj) then
  begin
    xtensa_l32i(reg_xtensa_a8, reg_xtensa_a7, adj);
    EmitSizedLoadXtensa(rd, reg_xtensa_a8, sz, sgn);
  end
  else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
          XtFrameDirect(Syms[idx].Offset, sz, adj) then
    EmitSizedLoadOffXtensa(rd, reg_xtensa_a7, adj, sz, sgn)
  else if (Syms[idx].Kind = skParam) and Syms[idx].IsRef and
          XtFrameFar(Syms[idx].Offset, 4, reg_xtensa_a8, adj) then
  begin
    xtensa_l32i(reg_xtensa_a8, reg_xtensa_a8, adj);
    EmitSizedLoadXtensa(rd, reg_xtensa_a8, sz, sgn);
  end
  else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
          XtFrameFar(Syms[idx].Offset, sz, reg_xtensa_a8, adj) then
    EmitSizedLoadOffXtensa(rd, reg_xtensa_a8, adj, sz, sgn)
  else
  begin
    EmitFrameAddrXtensa(reg_xtensa_a8, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      xtensa_l32i(reg_xtensa_a8, reg_xtensa_a8, 0);
    EmitSizedLoadXtensa(rd, reg_xtensa_a8, sz, sgn);
  end;
end;

procedure EmitLoadVarOwnXtensa(rd, idx: Integer);
{ rd := symbol idx, a word or less and not a var parameter, with rd itself
  as the address register: touches rd and nothing else, so it can fill any
  register while every other one holds a value -- an inline asm's register
  variables may pin a2, a8 and a9, which EmitLoadVarRegXtensa uses. A signed
  byte is refused: its sign extension takes a9 (CAsmBuildBlockXtensa widens
  its operands to a word first). feature-c-asm-register-variables }
var tk: TTypeKind; sz, adj: Integer; sgn: Boolean;
begin
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  sgn := TypeSigned(tk);
  if ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) or (sgn and (sz = 1)) then
    Error('compiler error: EmitLoadVarOwnXtensa on a var parameter or a signed byte');
  if Syms[idx].Kind = skGlobal then
  begin
    EmitLoadGlobAddrXtensa(rd, Syms[idx].Offset);
    EmitSizedLoadXtensa(rd, rd, sz, sgn);
  end
  else if XtFrameDirect(Syms[idx].Offset, sz, adj) then
    EmitSizedLoadOffXtensa(rd, reg_xtensa_a7, adj, sz, sgn)
  else
  begin
    EmitFrameAddrXtensa(rd, Syms[idx].Offset);
    EmitSizedLoadXtensa(rd, rd, sz, sgn);
  end;
end;

procedure EmitLoadVarXtensa(idx: Integer);
begin
  EmitLoadVarRegXtensa(reg_xtensa_a2, idx);
end;

procedure EmitStoreVarXtensa(idx: Integer);
var tk: TTypeKind; sz, adj: Integer;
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
    EmitLoadGlobAddrXtensa(reg_xtensa_a8, Syms[idx].Offset);
    EmitSizedStoreXtensa(reg_xtensa_a2, reg_xtensa_a8, sz);
  end
  else if (Syms[idx].Kind = skParam) and Syms[idx].IsRef and
          XtFrameDirect(Syms[idx].Offset, 4, adj) then
  begin
    xtensa_l32i(reg_xtensa_a8, reg_xtensa_a7, adj);
    EmitSizedStoreXtensa(reg_xtensa_a2, reg_xtensa_a8, sz);
  end
  else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
          XtFrameDirect(Syms[idx].Offset, sz, adj) then
    EmitSizedStoreOffXtensa(reg_xtensa_a2, reg_xtensa_a7, adj, sz)
  else if (Syms[idx].Kind = skParam) and Syms[idx].IsRef and
          XtFrameFar(Syms[idx].Offset, 4, reg_xtensa_a8, adj) then
  begin
    xtensa_l32i(reg_xtensa_a8, reg_xtensa_a8, adj);
    EmitSizedStoreXtensa(reg_xtensa_a2, reg_xtensa_a8, sz);
  end
  else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
          XtFrameFar(Syms[idx].Offset, sz, reg_xtensa_a8, adj) then
    EmitSizedStoreOffXtensa(reg_xtensa_a2, reg_xtensa_a8, adj, sz)
  else
  begin
    EmitFrameAddrXtensa(reg_xtensa_a8, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      xtensa_l32i(reg_xtensa_a8, reg_xtensa_a8, 0);
    EmitSizedStoreXtensa(reg_xtensa_a2, reg_xtensa_a8, sz);
  end;
end;

function XtSpillLimit: Integer;
{ How deep the windowed expression stack may go in the body being emitted.
  A PROCEDURE's frame is sized after its body to exactly what the stack
  reached (PatchProcPrologue adds XtSpillMax), so its only limit is l32i/s32i's
  reach, 1020 -- the old 256 was a guess about frame size that stopped being
  load-bearing when frames became exact. The MAIN body is different: the entry
  stub reserves a FIXED XT_OUTARG_REGION + XT_EXPR_REGION and is never
  patched, so it keeps that cap -- now sized to the same 1024 (defs.inc
  XT_EXPR_REGION). What needed the room: pyeval's closure bridge
  stages up to 32 Int64 arguments, 64 words, now that the indirect path pushes
  an Int64 as the two words it is. }
begin
  if CurProc < 0 then
    Result := XT_OUTARG_REGION + XT_EXPR_REGION
  else
    Result := 1024;
end;

procedure XtensaSpAddr(rd, off: Integer);
{ rd := sp + off, for any off. ADDI reaches -128..127 and its encoder used to
  wrap anything larger to a different slot; a spill slot sits past that as
  soon as the stack is ~130 bytes deep. }
begin
  if (off >= -128) and (off <= 127) then
    xtensa_addi(rd, reg_xtensa_sp, off)
  else
  begin
    EmitLoadConstXtensa(rd, off);
    xtensa_add(rd, reg_xtensa_sp, rd);
  end;
end;

procedure XtensaPushA2;
{ Spill a2 to the next expression-stack slot. Windowed: sp is constant, so the
  slot is sp-relative at the running XtSpillDepth offset (never move sp, or the
  window spill area at [sp-16] desyncs). Call0: classic moving-sp push. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    if XtSpillDepth + 4 > XtSpillLimit then
      Error('target xtensa: expression/argument stack exceeds reserved frame');
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, XtSpillDepth);
    Inc(XtSpillDepth, 4);
    if XtSpillDepth > XtSpillMax then XtSpillMax := XtSpillDepth;
  end
  else
  begin
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -4);
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, 0);
  end;
end;

function XtensaSlotOff(argBase, idx, nLive: Integer): Integer;
{ Byte offset FROM SP of expression-stack slot `idx` (0 = first pushed of the
  group), given `nLive` slots pushed above argBase and still live.

  THE TWO ABIS INDEX THE EXPRESSION STACK IN OPPOSITE DIRECTIONS, and that is
  the whole reason this is a function. Windowed keeps sp fixed -- moving it
  desyncs the window spill area at [sp-16] -- so slot idx sits at a RISING
  offset from argBase. Call0 moves sp on every push, so the MOST RECENTLY
  pushed slot is at sp+0 and slot idx sits (nLive-1-idx) words above it.

  Written by hand, the windowed spelling `argBase + 4*idx` is correct on
  windowed and SILENTLY WRONG on Call0 -- it reads a neighbouring live slot
  rather than faulting, so the wrong value is always a plausible one. That is
  how ansistring `=` came to return a heap handle on the DEFAULT ABI (nonzero,
  so `if a = b` was simply always true), and how `PXXStrSetLen` got its two
  arguments the wrong way round. Call0 also never maintains XtSpillDepth, so
  `argBase` is a stale counter there, not an offset.
  bug-a-xtensa-has-no-ordered-string-compare-and-sorts-by-heap-handle }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
    XtensaSlotOff := argBase + 4 * idx
  else
    XtensaSlotOff := 4 * (nLive - 1 - idx);
end;

procedure XtensaDropSlots(argBase, nLive: Integer);
{ Release nLive expression-stack slots. Windowed rewinds the offset counter;
  Call0 must actually MOVE SP BACK, which the hand-written `XtSpillDepth :=
  argBase` did not do -- that assignment is a no-op on Call0, so every managed
  string compare leaked 12 bytes of stack and every concat 12 more. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
    XtSpillDepth := argBase
  else if nLive > 0 then
    XtensaAddSp(4 * nLive);
end;

function XtensaArgRegN(n: Integer): Integer;
{ The register holding outgoing argument `n` of a helper call, for the ABI in
  force. Call0 passes arg0..arg5 in a2..a7; windowed `call8` rotates the window
  so the callee sees them as a2.., which means the CALLER writes a10..a15.

  A function rather than two spellings at each site: every hand-written arm in
  this backend that needed more than one argument wrote the windowed pair by
  hand, and the Call0 half is the one that is silently wrong when it is missed —
  a wrong-but-plausible register, never a fault. Same argument as XtensaSlotOff
  one screen up. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
    XtensaArgRegN := reg_xtensa_a10 + n
  else
    XtensaArgRegN := reg_xtensa_a2 + n;
end;

procedure XtensaPopA3;
{ Pop the top expression-stack slot into a3 (windowed: sp constant). }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    Dec(XtSpillDepth, 4);
    xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtSpillDepth);
  end
  else
  begin
    xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, 0);
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 4);
  end;
end;

procedure XtensaPopA2;
{ Pop the top expression-stack slot into a2 (windowed: sp constant). }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    Dec(XtSpillDepth, 4);
    xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtSpillDepth);
  end
  else
  begin
    xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, 0);
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 4);
  end;
end;

procedure XtensaPush64;
{ Spill the 64-bit value in a2:a3 (lo at the lower address) to two expr-stack
  slots, same discipline as XtensaPushA2 (windowed: constant sp + XtSpillDepth;
  Call0: moving sp). }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    if XtSpillDepth + 8 > XtSpillLimit then
      Error('target xtensa: expression/argument stack exceeds reserved frame');
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, XtSpillDepth);
    xtensa_s32i(reg_xtensa_a3, reg_xtensa_sp, XtSpillDepth + 4);
    Inc(XtSpillDepth, 8);
    if XtSpillDepth > XtSpillMax then XtSpillMax := XtSpillDepth;
  end
  else
  begin
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -8);
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, 0);
    xtensa_s32i(reg_xtensa_a3, reg_xtensa_sp, 4);
  end;
end;

procedure XtensaPop64ToA4A5;
{ Pop the top 64-bit expr-stack slot into a4:a5 (lo:hi). }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    Dec(XtSpillDepth, 8);
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_sp, XtSpillDepth);
    xtensa_l32i(reg_xtensa_a5, reg_xtensa_sp, XtSpillDepth + 4);
  end
  else
  begin
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_sp, 0);
    xtensa_l32i(reg_xtensa_a5, reg_xtensa_sp, 4);
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 8);
  end;
end;

procedure XtensaPadTo64Xtensa(procIdx: Integer; var nArgs: Integer);
{ The xtensa C ABI starts a 64-bit argument at an EVEN word index — measured
  from the IDF's own xtensa-esp32s3-elf-gcc, which compiles
  `f(void *p, long long v)` to p in a10 and v in a12:a13, SKIPPING a11 (call0:
  a2 and a4:a5, skipping a3). The padding word's value is irrelevant; only its
  slot matters.

  This rule is now UNCONDITIONAL — it used to apply to EXTERNAL callees only,
  with pxx's own routines keeping a packed no-padding layout. That asymmetry is
  what made a pxx routine called FROM C read its 64-bit parameter one register
  early: gcc placed it at a4:a5, the pxx callee spill read a3:a4
  (bug-a-pxx-callee-uses-internal-abi-for-64bit-params-called-from-c). A calling
  convention is the TARGET's by definition — a `cdecl`/`stdcall` marker in this
  dialect is decoration — so xtensa uses the xtensa C ABI for everyone, and pxx
  and gcc cannot disagree. Internal calls stay correct because the callee spill
  in pasparser_*.inc applies the identical rule; the two must be changed together. }
begin
  if (nArgs and 1) = 1 then
  begin
    XtensaPushA2;
    Inc(nArgs);
  end;
end;

procedure XtL32iFar(rd, rs, off: Integer);
{ l32i at any offset; past 1020 the address is made in rd (<> rs) }
begin
  if off <= 1020 then xtensa_l32i(rd, rs, off)
  else
  begin
    EmitLoadConstXtensa(rd, off);
    xtensa_add(rd, rd, rs);
    xtensa_l32i(rd, rd, 0);
  end;
end;

procedure XtS32iFar(rv, rs, off, tmp: Integer);
begin
  if off <= 1020 then xtensa_s32i(rv, rs, off)
  else
  begin
    EmitLoadConstXtensa(tmp, off);
    xtensa_add(tmp, tmp, rs);
    xtensa_s32i(rv, tmp, 0);
  end;
end;

procedure XtensaLoadArgRegsWindowed(argBase, nArgs: Integer);
{ Windowed: hand nArgs argument words, spilled at sp+argBase.., to the callee.
  Words 0..5 travel in a10..a15; word k >= 6 is copied down to the outgoing
  area at sp+(k-6)*4, which the callee reads back through its own frame pointer
  (biased by its `entry` size). That is the layout xtensa gcc emits, so calls
  in and out of ESP-IDF agree. a8 is scratch: an indirect/virtual site only
  loads the callee address into it afterwards.

  PAST what the body's reserved outgoing area (XtOutargRegion: none in a
  procedure, XT_OUTARG_REGION in the main body) holds, the overflow has no
  home, and reserving one would grow EVERY windowed frame, which the
  3584-byte IDF task stacks cannot afford. So this one call lowers sp by the
  overflow's size (MOVSP -- the only legal way to move a1 here) and writes the
  words at the new sp+0.. . Nothing is spilled between here and the call, so
  the sp-relative expression stack is never addressed while sp is low; the
  staged words are read at their offsets plus the drop, and XtCallSpExtra
  tells the call site to add the same to the one sp-relative load it does
  after this (an indirect callee) and to restore sp once the call returns
  (XtensaCallDoneWindowed). pyeval.pas's closure bridge passes up to 32 Int64
  arguments, 64 words, and was refused by every NilPy program for ESP32-S3. }
var k, extra: Integer;
begin
  XtCallSpExtra := 0;
  if nArgs - 6 > XtCallOverflowMax then
    XtCallOverflowMax := nArgs - 6;
  if nArgs > 6 + XtOutargRegion div 4 then
  begin
    extra := (((nArgs - 6) * 4 + 15) div 16) * 16;
    EmitLoadConstXtensa(reg_xtensa_a8, extra);
    xtensa_sub(reg_xtensa_a8, reg_xtensa_sp, reg_xtensa_a8);
    xtensa_movsp(reg_xtensa_sp, reg_xtensa_a8);
    XtCallSpExtra := extra;
  end;
  for k := 6 to nArgs - 1 do
  begin
    XtL32iFar(reg_xtensa_a8, reg_xtensa_sp, XtCallSpExtra + argBase + k * 4);
    XtS32iFar(reg_xtensa_a8, reg_xtensa_sp, (k - 6) * 4, reg_xtensa_a10);
  end;
  for k := 0 to nArgs - 1 do
    if k < 6 then
      XtL32iFar(reg_xtensa_a10 + k, reg_xtensa_sp, XtCallSpExtra + argBase + k * 4);
end;

procedure XtensaCallDoneWindowed;
{ Undo XtensaLoadArgRegsWindowed's sp drop, if it made one. Only a8 is
  touched: the result is in a10/a11. }
begin
  if XtCallSpExtra = 0 then Exit;
  EmitLoadConstXtensa(reg_xtensa_a8, XtCallSpExtra);
  xtensa_add(reg_xtensa_a8, reg_xtensa_sp, reg_xtensa_a8);
  xtensa_movsp(reg_xtensa_sp, reg_xtensa_a8);
  XtCallSpExtra := 0;
end;

procedure XtensaOrderOverflowArgsCall0(nArgs: Integer);
{ Call0: the words were pushed arg0-deepest, so word k sits at (nArgs-1-k)*4
  and the overflow words 6.. occupy the LOWEST nArgs-6 slots in DESCENDING
  order. The callee reads word 6 at sp+0 ascending (gcc layout), so reverse
  that low block in place. The six register words above it stay allocated
  across the call — 24 bytes — which is why an overflowing Call0 site frees its
  block AFTER the call instead of before. Scratch is a8/a10; a9 is left alone
  because the `interrupt;` prologue does not save it. }
var lo, hi: Integer;
begin
  lo := 0;
  hi := nArgs - 7;
  while lo < hi do
  begin
    XtL32iFar(reg_xtensa_a8, reg_xtensa_sp, lo * 4);
    XtL32iFar(reg_xtensa_a10, reg_xtensa_sp, hi * 4);
    XtS32iFar(reg_xtensa_a10, reg_xtensa_sp, lo * 4, reg_xtensa_a11);
    XtS32iFar(reg_xtensa_a8, reg_xtensa_sp, hi * 4, reg_xtensa_a11);
    Inc(lo);
    Dec(hi);
  end;
end;

procedure XtensaLoadArgRegsCall0(nArgs: Integer);
{ Call0: words 0..5 into a2..a7; the rest are already sitting in the outgoing
  area at sp+0.. thanks to XtensaOrderOverflowArgsCall0. }
var k: Integer;
begin
  XtensaOrderOverflowArgsCall0(nArgs);
  for k := 0 to nArgs - 1 do
    if k < 6 then
      XtL32iFar(reg_xtensa_a2 + k, reg_xtensa_sp, (nArgs - 1 - k) * 4);
end;

procedure EmitSlotAddrXtensa(rd, si: Integer);
{ rd = address of the variable's storage slot (global abs / frame-relative). }
begin
  if Syms[si].Kind = skGlobal then
    EmitLoadGlobAddrXtensa(rd, Syms[si].Offset)
  else
    EmitFrameAddrXtensa(rd, Syms[si].Offset);
end;

procedure XtLoadFrameWord(rd, off: Integer);
{ rd = the word in the frame slot at symbol offset off: one l32i off the
  biased a7 when it is in reach (windowed), else the slot address and a load
  through it. riscv32's Rv32LoadSlotWord (0464cc9378). }
var adj: Integer;
begin
  if XtFrameDirect(off, 4, adj) then
    xtensa_l32i(rd, reg_xtensa_a7, adj)
  else if XtFrameFar(off, 4, rd, adj) then
    xtensa_l32i(rd, rd, adj)
  else
  begin
    EmitFrameAddrXtensa(rd, off);
    xtensa_l32i(rd, rd, 0);
  end;
end;

procedure XtLoadSlotWord(rd, si: Integer);
{ rd = the word in the variable's slot (global or frame). }
begin
  if Syms[si].Kind = skGlobal then
  begin
    EmitLoadGlobAddrXtensa(rd, Syms[si].Offset);
    xtensa_l32i(rd, rd, 0);
  end
  else
    XtLoadFrameWord(rd, Syms[si].Offset);
end;

procedure EmitHeapAllocLockedXtensa;
{ a2 = requested payload bytes -> a2 = payload pointer. Delegates to the Pascal
  PXXAlloc(size, align=8). No threadsafe lock: xtensa is not one of the four
  --threadsafe targets (x86-64, i386, aarch64, arm32) — the gate in
  compiler.pas is the authority. Said "x86-64-only", which stopped being true
  at 07fee0844 (2026-07-06). }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);   { arg0 = size }
    xtensa_movi(reg_xtensa_a11, 8);              { arg1 = align }
    EmitCallProc(procIdx);
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);   { result }
  end
  else
  begin
    xtensa_movi(reg_xtensa_a3, 8);               { a2 = size already; arg1 = align }
    EmitCallProc(procIdx);                            { result in a2 }
  end;
end;

procedure EmitHeapFreeLockedXtensa;
{ a2 = payload pointer -> PXXFree(p). nil ignored inside. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  if XtensaABI = XTENSA_ABI_WINDOWED then
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
  EmitCallProc(procIdx);
end;

procedure EmitStrFromLitXtensa;
{ a2 = len, a3 = src -> a2 = new managed-string handle (PXXStrFromLit). }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);   { arg0 = len }
    xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);   { arg1 = src }
    EmitCallProc(procIdx);
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);   { handle }
  end
  else
    EmitCallProc(procIdx);                            { a2=len, a3=src; result a2 }
end;

procedure EmitStrRefCallXtensa(const name: AnsiString);
{ a2 = handle -> call proc(handle). a2 is NOT preserved (DecRef path). }
var procIdx: Integer;
begin
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: string refcount helper not found');
  if XtensaABI = XTENSA_ABI_WINDOWED then
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
  EmitCallProc(procIdx);
end;

procedure EmitObjRetainXtensa;
{ a2 = class instance pointer. Retain; a2 is NOT preserved, like
  EmitStrRefCallXtensa above — the one caller saves it itself. PXXObjRetain
  no-ops on an instance that carries no refcount header. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXObjRetain');
  if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
  if XtensaABI = XTENSA_ABI_WINDOWED then
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
  EmitCallProc(procIdx);
end;

procedure EmitXtensaSoftDivCall(const name: AnsiString);
{ a2 = dividend (arg0), a3 = divisor (arg1) -> call helper -> result in a2.
  LX6 software div/mod path (--xtensa-cpu=lx6). }
var procIdx: Integer;
begin
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: xtensa soft-divide helper not found');
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
    xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);
    EmitCallProc(procIdx);
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
  end
  else
    EmitCallProc(procIdx);   { a2, a3 already hold arg0, arg1; result in a2 }
end;

procedure EmitDivZeroCheckXtensa(divisorIsA2A3Pair: Boolean);
{ Pre-divide zero check, xtensa leg -- the LAST target to get one. The other
  five landed 2026-08-23; this one was left because xtensa cannot be run under
  the bare profile, its conditional branches carry only an 8-bit displacement,
  the windowed ABI rotates the register window on a call, and the divide has two
  shapes depending on XtensaSoftDivide. Hosted xtensa under qemu is the oracle
  that made it testable.

  The 32-bit form tests a3 (the divisor); the 64-bit form ORs the a2:a3 pair,
  because a4:a5 hold the dividend there and only the pair being zero is a
  division by zero. Branches over a call to PXXDivZero, which never returns.

  Register choice, and it is not arbitrary: a9 holds the zero to compare
  against and a8 is the OR temp. Under the WINDOWED ABI a call8 rotates the
  window so the caller's a8..a15 become the callee's a0..a7 -- a8 receives the
  return address. That is harmless here ONLY because both registers are dead the
  instant the branch is evaluated, which happens BEFORE the call: if the branch
  is not taken there is no call, and if it is taken PXXDivZero never comes back.
  Do not hoist either write past the branch.

  The branch is re-encoded once the call's length is known, exactly as riscv32
  does. If EmitCallProc ever emits more than the 8-bit displacement can span,
  XtensaRelCheck raises rather than silently truncating -- so this cannot
  degrade into a branch to the wrong place.

  Xtensa's hardware quos/rems and the __pxx_divsi3/__pxx_modsi3 soft helpers
  BOTH have undefined-to-us behaviour on a zero divisor, so before this the
  answer was simply whatever fell out.
  bug-a-the-div-by-zero-check-is-still-missing-on-xtensa }
var pSkip, dzProc, testReg: Integer;
begin
  if DivZeroYieldsZero then
  begin
    { ESP: divisor zero -> dividend := 0, divisor := 1, fall into the divide
      (DivZeroYieldsZero). 32-bit: a2 / a3. 64-bit: a4:a5 / a2:a3, checked
      before the signed core takes signs. }
    if divisorIsA2A3Pair then
    begin
      xtensa_or(reg_xtensa_a8, reg_xtensa_a2, reg_xtensa_a3);
      testReg := reg_xtensa_a8;
    end
    else
      testReg := reg_xtensa_a3;
    xtensa_movi(reg_xtensa_a9, 0);
    pSkip := CodeLen;
    xtensa_bne(testReg, reg_xtensa_a9, 0);        { -> .ok, patched below }
    if divisorIsA2A3Pair then
    begin
      xtensa_movi(reg_xtensa_a4, 0);
      xtensa_movi(reg_xtensa_a5, 0);
      xtensa_movi(reg_xtensa_a2, 1);
      xtensa_movi(reg_xtensa_a3, 0);
    end
    else
    begin
      xtensa_movi(reg_xtensa_a2, 0);
      xtensa_movi(reg_xtensa_a3, 1);
    end;
    Patch24(pSkip, EncodeXtensaBranch(9, testReg, reg_xtensa_a9, CodeLen - pSkip));
    Exit;
  end;
  dzProc := DivZeroCheckProc;
  if dzProc < 0 then Exit;          { policy: no PXXDivZero => emit no check }
  if divisorIsA2A3Pair then
  begin
    xtensa_or(reg_xtensa_a8, reg_xtensa_a2, reg_xtensa_a3);  { zero iff both are }
    testReg := reg_xtensa_a8;
  end
  else
    testReg := reg_xtensa_a3;
  xtensa_movi(reg_xtensa_a9, 0);
  pSkip := CodeLen;
  xtensa_bne(testReg, reg_xtensa_a9, 0);        { -> .ok, patched below }
  EmitCallProc(dzProc);
  Patch24(pSkip, EncodeXtensaBranch(9, testReg, reg_xtensa_a9, CodeLen - pSkip));
end;

procedure EmitOvfTrapXtensa(condR, s, t: Integer);
{ {$Q+} overflow trap, xtensa leg. `condR` is the branch condition that SKIPS
  the trap (beq=1, bne=9, blt=2, bltu=3, bge=10, bgeu=11), so the caller states
  the no-overflow case and everything else reaches PXXOverflow.

  Xtensa has no flags and no `slt`, so there is nothing to test after the fact:
  the caller builds the predicate out of the operands. Same branch-patch and
  register-lifetime rules as EmitDivZeroCheckXtensa -- the displacement is only
  8 bits so the branch is re-encoded once the call length is known,
  XtensaRelCheck raises rather than truncating if it will not fit, and the
  scratch registers are dead at the branch because PXXOverflow never returns.
  bug-a-xtensa-has-no-q-plus-overflow-check-emitter-so-it-wraps-silently }
var pSkip, procIdx, val: Integer;
begin
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  pSkip := CodeLen;
  val := EncodeXtensaBranch(condR, s, t, 4);      { placeholder, patched below }
  EmitB(val and $FF); EmitB((val shr 8) and $FF); EmitB((val shr 16) and $FF);
  EmitCallProc(procIdx);
  Patch24(pSkip, EncodeXtensaBranch(condR, s, t, CodeLen - pSkip));
end;

{ INLINE ZERO / COPY of n bytes (n a compile-time constant), for an image with
  no RTL underneath -- a bare boot or a freestanding object (EspBareBoot) has
  no PXXMemZero / PXXMemMove, and a struct assignment, a struct returned by
  value or `struct x = {0}` must not need one (gcc inlines or calls the
  kernel's own memset/memcpy; this inlines). dest in a2, src in a3 (copy).
  Clobbers a2, a3, a8..a11 only -- what the helper call it replaces clobbers
  on both ABIs. Words when n is a multiple of 4 AND the pointers turn out
  4-aligned at run time (a struct of chars may sit anywhere, and an unaligned
  l32i/s32i faults); bytes otherwise. Forward copy: C struct assignment has
  no partial overlap. bug-c-struct-copy-and-zero-in-a-freestanding-xtensa-object }
procedure XtensaInlineMem(n: Integer; isCopy: Boolean);
var pAlign, pSkip, top: Integer;
  procedure Loop(step: Integer);
  begin
    { a10 = end = a2 + n; do { ...; a2 += step } while a2 <> a10 }
    EmitLoadConstXtensa(reg_xtensa_a11, n);
    xtensa_add(reg_xtensa_a10, reg_xtensa_a2, reg_xtensa_a11);
    top := CodeLen;
    if isCopy then
    begin
      if step = 4 then xtensa_l32i(reg_xtensa_a8, reg_xtensa_a3, 0)
      else xtensa_l8ui(reg_xtensa_a8, reg_xtensa_a3, 0);
      xtensa_addi(reg_xtensa_a3, reg_xtensa_a3, step);
      if step = 4 then xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 0)
      else xtensa_s8i(reg_xtensa_a8, reg_xtensa_a2, 0);
    end
    else if step = 4 then xtensa_s32i(reg_xtensa_a9, reg_xtensa_a2, 0)
    else xtensa_s8i(reg_xtensa_a9, reg_xtensa_a2, 0);
    xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, step);
    xtensa_bne(reg_xtensa_a2, reg_xtensa_a10, top - CodeLen);
  end;
begin
  if n <= 0 then Exit;
  xtensa_movi(reg_xtensa_a9, 0);
  if (n and 3) <> 0 then begin Loop(1); Exit; end;
  { a11 = (dest | src) & 3; nonzero -> the byte loop }
  if isCopy then xtensa_or(reg_xtensa_a11, reg_xtensa_a2, reg_xtensa_a3)
  else xtensa_mov(reg_xtensa_a11, reg_xtensa_a2);
  xtensa_movi(reg_xtensa_a10, 3);
  xtensa_and(reg_xtensa_a11, reg_xtensa_a11, reg_xtensa_a10);
  pAlign := CodeLen;
  xtensa_bne(reg_xtensa_a11, reg_xtensa_a9, 0);        { -> bytes, patched }
  Loop(4);
  pSkip := CodeLen;
  xtensa_j(0);                                          { -> done, patched }
  Patch24(pAlign, EncodeXtensaBranch(9, reg_xtensa_a11, reg_xtensa_a9, CodeLen - pAlign));
  Loop(1);
  Patch24(pSkip, EncodeXtensaJ(CodeLen - pSkip));
end;

{ Does a DIRECT call to procIdx pass the hidden aggregate-result destination?
  An external does too: it may be another pxx object (the Gibux kernel, two C
  files of an IDF project), whose body takes the destination like any local
  one (EmitAggregateDestStash). Without it the callee stored its result through
  whatever a10 held: Gibux's mount_ns_root wrote through 0 (StoreProhibited).
  Calls across a gcc boundary that return a struct are still not gcc's ABI.
  bug-esp-a-struct-returning-extern-call-passes-no-result-pointer }
function XtensaCallHasHiddenDest(procIdx: Integer): Boolean;
begin
  Result := (procIdx >= 0) and ABIRetViaHiddenDestProc(procIdx);
end;

procedure IREmitNodeXtensa(node: Integer); forward;

procedure EmitAnsiStringFromNodeXtensa(valNode: Integer);
{ Materialise a MANAGED string handle in a2 from a value that is NOT one — a
  char, or a frozen inline buffer. Needed at a call ARGUMENT: handing a
  `string[N]` straight to a `const s: string` parameter passed the raw BUFFER
  address as if it were a heap handle, and the callee then read the 8 bytes
  BEFORE the buffer as its length. Mirrors riscv32's b345 port. }
var j: Integer;
begin
  j := -1;
  if (IRKind[valNode] = IR_CONST_STR) and (OptLevel >= 2) then
    j := InternStr(GetTokenStrFromRaw(IRA[valNode], IRB[valNode]));
  if (j >= 0) and ((Strs[j].Len > 0) or isNilPy) then
    { A LITERAL is already a managed string (saturated header, no retain) --
      the static handle, as EmitStrHandleForStoreXtensa below already uses.
      The copy is an owned +1 that nothing releases after the call, so every
      literal handed to an AnsiString parameter leaked one block: NilPy
      `int("12")` lost 44 bytes per iteration on the ESP32-S3.
      bug-a-a-failed-int-conversion-leaks-per-iteration-on-i386-and-xtensa }
    EmitLoadDataRefXtensa(reg_xtensa_a2, Strs[j].Offset + 8)
  else if j >= 0 then
    EmitLoadConstXtensa(reg_xtensa_a2, 0)       { Pascal '' is nil }
  else if IntToTypeKind(IRTk[valNode]) = tyChar then
  begin
    IREmitNodeXtensa(valNode);                  { a2 = char code }
    XtensaPushA2;                               { spill char to the frame }
    if XtensaABI = XTENSA_ABI_WINDOWED then
      XtensaSpAddr(reg_xtensa_a3, XtSpillDepth - 4)
    else
      xtensa_addi(reg_xtensa_a3, reg_xtensa_sp, 0);
    EmitLoadConstXtensa(reg_xtensa_a2, 1);      { len 1 }
    EmitStrFromLitXtensa;                       { a2 = handle }
    if XtensaABI = XTENSA_ABI_WINDOWED then Dec(XtSpillDepth, 4)
    else xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 4);
  end
  else
  begin
    IREmitNodeXtensa(valNode);                  { a2 = frozen buffer }
    { The length read and the data offset are ONE number — the source's own
      prefix width. IRStrTkOf and not IntToTypeKind(IRTk[..]), because the IR
      tags EVERY frozen string tyString generically, so the node's own kind
      reads 8 for a shortstring and hands the allocator eight bytes of
      [len][chars] as a length. }
    EmitLoadStrLenXtensa(reg_xtensa_a4, reg_xtensa_a2, IRStrTkOf(valNode));
    EmitLeaStrDataXtensa(reg_xtensa_a3, reg_xtensa_a2, IRStrTkOf(valNode));
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);
    EmitStrFromLitXtensa;                       { a2 = handle }
  end;
end;

procedure EmitFrozenCopyXtensa(srcTk, dstTk: TTypeKind; cap: Integer);
{ THE FROZEN COPY ITSELF, destination given as an ADDRESS: a5 = the evaluated
  source, a4 = the destination inline buffer, `cap` = its capacity. Writes
  [len:8][chars] with the length clamped (truncating `string[N]` semantics).
  Mirrors riscv32's b345 port: three source shapes — a char ordinal, a MANAGED
  handle (length at [h-8], chars at h, nil = empty), or another frozen/literal
  buffer (length at [b], chars at b+8).

  Split out of EmitFrozenStoreXtensa (which had it inline against a SYMBOL SLOT)
  so IR_STORE_MEM can reach it: a `string[N]` RECORD FIELD is reached through an
  address expression, not a slot index, and that path had no frozen store at all
  — the generic sized store dropped the source ADDRESS into the field.
  bug-a-xtensa-cannot-read-a-managed-string-out-of-a-record-field-or-array-element

  TWO KINDS, NOT ONE, and that is the whole of the byte-prefix change here: once
  a second prefix width exists a frozen->frozen copy stops being a copy and
  becomes a CONVERSION, so the source width and the destination width are
  independent facts. srcTk must be resolved through IRStrTkOf /
  IRFrozenKindOfAddr by the caller — `IntToTypeKind(IRTk[node])` answers
  tyString for every frozen string and so reads 8 for a shortstring, which is a
  length in the billions clamped down to a capacity of blanks.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;

  if srcTk = tyChar then
  begin
    xtensa_movi(reg_xtensa_a8, 1);
    EmitStoreStrLenXtensa(reg_xtensa_a8, reg_xtensa_a4, reg_xtensa_a8, dstTk);
    EmitStoreCharAtStrDataXtensa(reg_xtensa_a5, reg_xtensa_a4, dstTk);
    Exit;
  end;

  if srcTk = tyAnsiString then
    { nil handle -> empty, else len := [src-8] and chars start AT src. }
    EmitAsmXtensa(['movi a6, 0', 'movi a8, 0', 'beq a5, a8, .fs',
                   'addi a8, a5, -8', 'l32i a6, a8, 0', '.fs:'])
  else
  begin
    { frozen/literal source, read at ITS OWN width — which may differ from the
      destination's. The managed arm above stays at 8 deliberately: that is a
      heap header, not a frozen prefix, and it does not follow this flag. }
    EmitLoadStrLenXtensa(reg_xtensa_a6, reg_xtensa_a5, srcTk);
    EmitLeaStrDataXtensa(reg_xtensa_a5, reg_xtensa_a5, srcTk);
  end;

  { Truncating `string[N]` assignment: clamp the length to the slot capacity
    before publishing/copying — without this the copy overruns the buffer
    (bug-pascal-shortstring-no-truncation-buffer-overrun). }
  xtensa_movi(reg_xtensa_a8, cap);
  EmitAsmXtensa(['bge a8, a6, .tk', 'mov a6, a8', '.tk:']);

  { Publish the clamped length and step to the chars, both at the DESTINATION's
    width — a8 is dead after the clamp above, so it is free as the zero scratch. }
  EmitStoreStrLenXtensa(reg_xtensa_a6, reg_xtensa_a4, reg_xtensa_a8, dstTk);
  EmitLeaStrDataXtensa(reg_xtensa_a4, reg_xtensa_a4, dstTk);   { dst chars }
  { byte-copy loop: a4=dst, a5=src, a6=cnt, a8 scratch }
  EmitAsmXtensa(['.fc:', 'movi a8, 0', 'beq a6, a8, .fd',
                 'l8ui a8, a5, 0', 's8i a8, a4, 0',
                 'addi a5, a5, 1', 'addi a4, a4, 1', 'addi a6, a6, -1',
                 'j .fc', '.fd:']);
end;

procedure EmitFrozenStoreXtensa(si, valNode: Integer);
{ `f := 'hello'` where f is a `string[N]` SYMBOL. Xtensa had no frozen store at
  all, so the buffer was never written and every later read saw length 0
  (bug-frozen-string-unsupported-riscv32-xtensa). Now just the slot-addressed
  front end of EmitFrozenCopyXtensa. }
begin
  IREmitNodeXtensa(valNode);                    { a2 = source }
  xtensa_mov(reg_xtensa_a5, reg_xtensa_a2);     { a5 = src }
  EmitSlotAddrXtensa(reg_xtensa_a4, si);        { a4 = dst buffer }
  { a `var` parameter's slot holds the address of the caller's string: the
    store went over that pointer (riscv32 had the same).
    bug-a-xtensa-a-short-string-store-to-a-var-parameter-misses-the-caller
    A by-value one holds the address of the caller's copy just the same.
    bug-a-a-store-to-a-by-value-short-string-parameter-crashes-on-riscv32 }
  if ABIParamSlotHoldsValueAddr(si) then
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_a4, 0);
  { IRStrTkOf for the source (see EmitFrozenCopyXtensa's header); the symbol's
    own kind for the destination, which is the only thing that knows its width. }
  EmitFrozenCopyXtensa(IRStrTkOf(valNode), Syms[si].TypeKind, SymStrCap[si]);
end;

procedure EmitStrHandleForStoreXtensa(valNode: Integer);
{ Materialise in a2 the MANAGED HANDLE to publish into an ansistring
  destination, carrying the +1 reference that destination is about to own.
  Four source shapes, and only the LAST of them is already a handle:

    IR_CONST_STR  a literal      -> PXXStrFromLit(len, rodata chars)
    tyChar        a character    -> PXXStrFromLit(1, &spilled char)
    frozen        a string[N]    -> PXXStrFromLit([buf], buf+8)
    otherwise     a handle       -> IncRef, unless the value is a FRESH result
                                    (a concat or a function return) which
                                    already carries its own +1.

  Lifted out of IR_STORE_SYM so IR_STORE_MEM can use the same four rows. It had
  them inline and IR_STORE_MEM had NONE of them: a store through an address just
  wrote the raw source word into the slot, so `r.f := 'lit'` put the address of
  the rodata literal into a managed field. `r.f := s` and `r.f := s + 'x'`
  happened to be right — the raw word IS a handle in those two shapes — which is
  exactly what hid it.
  bug-a-xtensa-cannot-read-a-managed-string-out-of-a-record-field-or-array-element }
var sVal: AnsiString; j: Integer;
begin
  if IRKind[valNode] = IR_CONST_STR then
  begin
    sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
    j := InternStr(sVal);
    { The twin of EmitStaticLitHandle in ir_codegen.inc — read THAT for why a
      literal needs no allocation and, load-bearingly, why it needs NO RETAIN.
      emit.inc writes a full saturated header for every literal on every target,
      and this backend calls PXXStrDecRef, which has always refused to write an
      MSTR_STATIC_RC block. Not repeated here: four more copies of that argument
      would go stale one at a time.
      perf-a-every-string-literal-assignment-heap-copies-on-i386-arm32-riscv32-and-xtensa }
    if (OptLevel >= 2) and ((Strs[j].Len > 0) or isNilPy) then
      EmitLoadDataRefXtensa(reg_xtensa_a2, Strs[j].Offset + 8) { a2 = the handle }
    else if (OptLevel >= 2) and (Strs[j].Len = 0) then
      EmitLoadConstXtensa(reg_xtensa_a2, 0)                    { Pascal '' is nil }
    else
    begin
      EmitLoadConstXtensa(reg_xtensa_a2, Strs[j].Len);          { len }
      EmitLoadDataRefXtensa(reg_xtensa_a3, Strs[j].Offset + 8); { src }
      EmitStrFromLitXtensa;                                     { a2 = handle }
    end;
  end
  else if IntToTypeKind(IRTk[valNode]) = tyChar then
  begin
    IREmitNodeXtensa(valNode);                  { a2 = char code }
    XtensaPushA2;                               { spill char to the frame }
    { a3 = address of the spilled char slot. }
    if XtensaABI = XTENSA_ABI_WINDOWED then
      XtensaSpAddr(reg_xtensa_a3, XtSpillDepth - 4)
    else
      xtensa_addi(reg_xtensa_a3, reg_xtensa_sp, 0);
    EmitLoadConstXtensa(reg_xtensa_a2, 1);      { len 1 }
    EmitStrFromLitXtensa;                       { a2 = handle }
    { drop the char slot }
    if XtensaABI = XTENSA_ABI_WINDOWED then Dec(XtSpillDepth, 4)
    else xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 4);
  end
  else if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) then
  begin
    IREmitNodeXtensa(valNode);                  { a2 = inline buffer addr }
    { Width-aware for the same reason as EmitAnsiStringFromNodeXtensa's arm
      above — this is the frozen -> MANAGED conversion, where a prefix read at
      the wrong width reaches the allocator as a length. }
    EmitLoadStrLenXtensa(reg_xtensa_a4, reg_xtensa_a2, IRStrTkOf(valNode));
    EmitLeaStrDataXtensa(reg_xtensa_a3, reg_xtensa_a2, IRStrTkOf(valNode));
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);     { len }
    EmitStrFromLitXtensa;
  end
  else
  begin
    IREmitNodeXtensa(valNode);                  { a2 = source handle }
    if not IRNodeOwnsManagedStr(valNode) then
    begin
      XtensaPushA2;                             { save handle }
      EmitStrRefCallXtensa('PXXStrIncRef');
      XtensaPopA2;                              { restore handle }
    end;
  end;
end;

{ ===== 64-bit (Int64/UInt64) value model: a2:a3 = lo:hi register pair =====
  True 8-byte values live in a2(low):a3(high) in flight, are loaded/stored as two
  words, and have their own arithmetic/shift/compare sequences. Xtensa has no
  condition flags (like riscv/arm), so carries/borrows are computed via the
  unsigned branches bgeu/bltu. Mirrors the riscv32 a0:a1 / arm32 r0:r1 models. A
  32-bit source widens into a3 (sign/zero-ext). Scratch: a4:a5 = popped left
  operand, a6/a8..a14 = temporaries (a7 is the windowed frame pointer, a15 the
  Call0 frame pointer — both avoided). The MSB of a word is extracted with `srl`
  after presetting SAR=31 (no EXTUI needed). }

function Is64BitXtensa(tk: TTypeKind): Boolean;
begin
  { Double occupies an a2:a3 pair / 8-byte slot, same shape as Int64 — the
    value-model paths (const/load/store) treat it as 64-bit. Float arithmetic is
    dispatched separately (IsFloatXtensa, checked first). }
  Result := (tk = tyInt64) or (tk = tyUInt64) or (tk = tyDouble);
end;

function IsFloatXtensa(tk: TTypeKind): Boolean;
begin
  Result := (tk = tySingle) or (tk = tyDouble);
end;

{ DENSITY, step 1 (feature-xtensa-codegen-density-before-register-allocation):
  a binop's right operand that is a LEAF -- an integer constant, or a scalar
  variable the IR_LOAD_SYM arm reads with EmitLoadVarXtensa -- is loaded
  straight into a3, with the left operand left in a2. Its load touches only
  a3, a8 and a9, so the left needs no s32i/l32i round trip through the
  expression stack. Exactly the loads IREmitNodeXtensa would emit, into
  another register. }
function XtLeafOperand(n: Integer): Boolean;
var si: Integer; tk: TTypeKind;
begin
  Result := False;
  if n < 0 then Exit;
  if IRKind[n] = IR_CONST_INT then
    Result := not IsFloatXtensa(IntToTypeKind(IRTk[n])) and not IsFloatXtensa(IRValueKind(n))
  else if IRKind[n] = IR_LOAD_SYM then
  begin
    si := IRA[n];
    tk := Syms[si].TypeKind;
    Result := (tk <> tyVariant) and not Is64BitXtensa(tk) and
              not ((tk = tyRecord) and not Syms[si].IsArray and
                   (RecSize(SymTR[si].RecId) > 4) and (RecSize(SymTR[si].RecId) <= 8));
  end;
end;

function XtNoEffects(n, depth: Integer): Boolean;
{ Evaluating n writes nothing and calls nothing a variable read could see:
  an allowlist (constant, variable read, memory read, integer binop of such),
  so an IR kind nobody considered answers False. Lets a commutative binop
  evaluate its non-leaf right side BEFORE reading its leaf left. }
var tk: TTypeKind;
begin
  Result := False;
  if (depth <= 0) or (n < 0) or (n >= IRCount) then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_LOAD_SYM: Result := True;
    IR_LOAD_MEM: Result := XtNoEffects(IRA[n], depth - 1);
    IR_BINOP:
      begin
        tk := IntToTypeKind(IRTk[n]);
        if not (TypeIsMachineInt(tk) or (tk = tyPointer) or (tk = tyBoolean)) then Exit;
        if IsFloatXtensa(IRValueKind(IRA[n])) or IsFloatXtensa(IRValueKind(IRB[n])) then Exit;
        Result := XtNoEffects(IRA[n], depth - 1) and XtNoEffects(IRB[n], depth - 1);
      end;
  end;
end;

procedure EmitLeafXtensa(rd, n: Integer);
{ rd := leaf n (XtLeafOperand). A 64-bit constant gives its low word: the
  32-bit arms that take a leaf use only that word (XtNarrowBinop). }
begin
  if IRKind[n] = IR_CONST_INT then
    EmitLoadConstXtensa(rd, Low32(IRIVal[n]))
  else
    EmitLoadVarRegXtensa(rd, IRA[n]);
end;


{ --- Low-32 demand (the riscv32 design, ir_codegen_riscv32.inc) --------------
  Pascal integer arithmetic is typed at 64 bits (Integer + Integer is an Int64
  node; decide-shift-operator-promotion-width), so a plain `z := z + 1` over
  Integers ran the a2:a3 pair path, and `i * j` was four multiplies (mull,
  muluh and two cross products) whose high word the store then dropped. The
  language rule stays. A consumer that keeps only the LOW 32 bits -- a store
  to a 4-byte-or-narrower integer -- says so, and the binop under it takes the
  32-bit arm when that gives the same low word:
    + - * and or xor  always (the low word of the result depends only on the
                      low words of the operands), and the demand passes down
                      to their operands for the same reason;
    div mod           only when both operands are 32-bit by TYPE and agree on
                      signedness (XtExact32).
  Never under {$Q+} (IRIVal = 1): its check reads the high word, and the
  store-side range test is gated on that same flag -- if that gate ever goes,
  this one must go with it.
  XtLow32Demand is read and cleared at the top of IREmitNodeXtensa, so it
  reaches exactly the node emitted next and nothing below it.
  bug-o-every-integer-multiply-emits-four-multiplies-on-the-32-bit-backends-and-one-is-enough }
var
  XtLow32Demand: Boolean;

function XtExact32(n: Integer; uns: Boolean): Boolean;
{ Node n's value is reproduced by sign- (uns = False) or zero- (uns = True)
  extending its 32-bit register: a constant in range, or a value whose type is
  an integer of at most 4 bytes. }
var tk: TTypeKind; v: Int64;
begin
  Result := False;
  if n < 0 then Exit;
  tk := IRValueKind(n);
  if IRKind[n] = IR_CONST_INT then
  begin
    if IsFloatXtensa(tk) or IsFloatXtensa(IntToTypeKind(IRTk[n])) then Exit;
    v := IRIVal[n];
    { an unsigned 64-bit constant holds its bit pattern (see Rv32Exact32):
      bug-r-a-uint64-constant-above-2-63-narrows-to-a-negative-32-bit-compare }
    if (v < 0) and (TypeSlotSize(IntToTypeKind(IRTk[n])) = 8) and
       not TypeSigned(IntToTypeKind(IRTk[n])) then Exit;
    if uns then Result := (v >= 0) and (v <= $FFFFFFFF)
    else Result := (v >= -2147483648) and (v <= 2147483647);
    Exit;
  end;
  if not TypeIsMachineInt(tk) then Exit;
  if TypeSlotSize(tk) > 4 then Exit;
  if uns then Result := not TypeSigned(tk)
  else Result := TypeSigned(tk) or (TypeSlotSize(tk) < 4);
end;

{ Emit a node whose consumer keeps only a2: an address (load/store target,
  field or index base), an array index, or a value stored through memory into
  at most 4 bytes. Pointer arithmetic written through Int64 --
  `PByte(Int64(p) + k)^`, all over the RTL's heap and string code -- is then
  one add instead of the pair add. riscv32's EmitLow32RISCV32, f09ac07a51. }
function XtSameLow32(n: Integer): Integer;
{ A node whose low 32 bits already ARE n's value, or -1: n is
  `(x xor 2^31) - 2^31` (a sign-extension from 32 bits, which is how a cast to
  a 32-bit signed type arrives -- NativeInt(...) in PXXBlockCopy's loop) or
  `x and $FFFFFFFF`, over any number of either. On a 32-bit register both are
  the value itself. riscv32's Rv32SameLow32, 7ec40c30f6. }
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

procedure EmitLow32Xtensa(node: Integer);
begin
  XtLow32Demand := True;
  IREmitNodeXtensa(node);
end;

function XtWordOperand(n: Integer; k: TTypeKind): Boolean;
{ n's low word is computed by the 32-bit arm: an integer, a pointer or class
  reference, or a constant. }
begin
  Result := TypeIsMachineInt(k) or (k = tyPointer) or (k = tyClass) or
            (IRKind[n] = IR_CONST_INT);
end;

function XtNarrowBinop(node: Integer): Integer;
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
  if IsFloatXtensa(lk) or IsFloatXtensa(rk) then Exit;
  op := IRC[node];
  if (op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or
     (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor)) then
  begin
    { a pointer or class operand is one word as well: `Int64(p) + k` is how
      the RTL spells pointer arithmetic, and its low word is p's low word plus
      k's, whatever the high words }
    if XtWordOperand(IRA[node], lk) and XtWordOperand(IRB[node], rk) then
      Result := 1;
    Exit;
  end;
  if not ((TypeIsMachineInt(lk) or (IRKind[IRA[node]] = IR_CONST_INT)) and
          (TypeIsMachineInt(rk) or (IRKind[IRB[node]] = IR_CONST_INT))) then Exit;
  if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    { an unsigned division of two sign-extended values is not a 32-bit one
      bug-c-riscv32-an-int-against-an-unsigned-64-bit-constant-is-signed }
    if XtExact32(IRA[node], False) and XtExact32(IRB[node], False) and
       not TypeDivideUnsigned(IntToTypeKind(IRTk[IRA[node]]), IntToTypeKind(IRTk[IRB[node]])) then Result := 2
    else if XtExact32(IRA[node], True) and XtExact32(IRB[node], True) then Result := 3;
  end;
end;

procedure EmitLoadConst64Xtensa(v: Int64);
begin
  EmitLoadConstXtensa(reg_xtensa_a2, Integer(v and $FFFFFFFF));
  EmitLoadConstXtensa(reg_xtensa_a3, Integer((v shr 32) and $FFFFFFFF));
end;

procedure EmitSlotAddr64Xtensa(rd, idx: Integer);
{ rd = address of an 8-byte slot (global abs / frame-relative; ref forwarded). }
begin
  if Syms[idx].Kind = skGlobal then
    EmitLoadGlobAddrXtensa(rd, Syms[idx].Offset)
  else
  begin
    EmitFrameAddrXtensa(rd, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      xtensa_l32i(rd, rd, 0);
  end;
end;

procedure EmitLoadVar64Xtensa(idx: Integer);
var adj: Integer;
begin
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
     XtFrameDirect(Syms[idx].Offset, 8, adj) then
  begin
    xtensa_l32i(reg_xtensa_a2, reg_xtensa_a7, adj);       { lo }
    xtensa_l32i(reg_xtensa_a3, reg_xtensa_a7, adj + 4);   { hi }
    Exit;
  end;
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
     XtFrameFar(Syms[idx].Offset, 8, reg_xtensa_a8, adj) then
  begin
    xtensa_l32i(reg_xtensa_a2, reg_xtensa_a8, adj);       { lo }
    xtensa_l32i(reg_xtensa_a3, reg_xtensa_a8, adj + 4);   { hi }
    Exit;
  end;
  EmitSlotAddr64Xtensa(reg_xtensa_a8, idx);
  xtensa_l32i(reg_xtensa_a2, reg_xtensa_a8, 0);   { lo }
  xtensa_l32i(reg_xtensa_a3, reg_xtensa_a8, 4);   { hi }
end;

procedure EmitStoreVar64Xtensa(idx: Integer);
var adj: Integer;
begin
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
     XtFrameDirect(Syms[idx].Offset, 8, adj) then
  begin
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_a7, adj);       { lo }
    xtensa_s32i(reg_xtensa_a3, reg_xtensa_a7, adj + 4);   { hi }
    Exit;
  end;
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
     XtFrameFar(Syms[idx].Offset, 8, reg_xtensa_a8, adj) then
  begin
    xtensa_s32i(reg_xtensa_a2, reg_xtensa_a8, adj);       { lo }
    xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, adj + 4);   { hi }
    Exit;
  end;
  EmitSlotAddr64Xtensa(reg_xtensa_a8, idx);       { value in a2:a3; addr in a8 }
  xtensa_s32i(reg_xtensa_a2, reg_xtensa_a8, 0);   { lo }
  xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, 4);   { hi }
end;

procedure EmitNode64Xtensa(node: Integer);
{ Emit node; guarantee its full 64-bit value sits in a2:a3, widening a 32-bit
  source (sign-extend signed, zero-extend unsigned) into a3. }
var ntk: TTypeKind;
begin
  IREmitNodeXtensa(node);
  ntk := IntToTypeKind(IRTk[node]);
  if not Is64BitXtensa(ntk) then
  begin
    if TypeSigned(ntk) then
      { a3 := (a2 < 0) ? -1 : 0 }
      EmitAsmXtensa(['movi a3, 0', 'bge a2, a3, .pos', 'movi a3, -1', '.pos:'])
    else
      xtensa_movi(reg_xtensa_a3, 0);
  end;
end;

procedure EmitUDivMod64Xtensa(wantMod: Boolean);
{ Unsigned 64-bit divide. Pre: dividend in a4:a5 (lo:hi), divisor in a2:a3.
  Restoring binary long division, 64 iterations MSB-first: the dividend (a4:a5)
  doubles as the quotient register, the remainder builds in a6:a8. SAR is preset
  to 31 so `srl` extracts a word's MSB. Post: result (quotient, or remainder when
  wantMod) in a2:a3. Clobbers a4,a5,a6,a8,a9,a10,a11,a12. }
begin
  EmitAsmXtensa([
    'movi a10, 31',
    'ssr a10',              { SAR = 31, so `srl x, y` = y >> 31 = MSB(y) }
    'movi a6, 0',           { R.lo }
    'movi a8, 0',           { R.hi }
    'movi a9, 64',          { count }
    'movi a11, 0',          { zero (loop test) }
    '.loop:',
    { shift {R.hi:R.lo:NQ.hi:NQ.lo} left by 1, MSB first }
    'srl a10, a4',          { NQ.lo top bit }
    'add a4, a4, a4',       { NQ.lo <<= 1 }
    'srl a12, a5',          { NQ.hi top bit }
    'add a5, a5, a5',       { NQ.hi <<= 1 }
    'or a5, a5, a10',       { NQ.hi |= old NQ.lo top }
    'srl a10, a6',          { R.lo top bit }
    'add a6, a6, a6',       { R.lo <<= 1 }
    'or a6, a6, a12',       { R.lo |= old NQ.hi top }
    'add a8, a8, a8',       { R.hi <<= 1 }
    'or a8, a8, a10',       { R.hi |= old R.lo top }
    { if R (a8:a6) >= divisor (a3:a2) unsigned: subtract, set quotient bit }
    'bltu a8, a3, .nosub',  { R.hi < D.hi }
    'bne a8, a3, .sub',     { R.hi > D.hi }
    'bltu a6, a2, .nosub',  { R.hi == D.hi and R.lo < D.lo }
    '.sub:',
    'movi a12, 0',
    'bgeu a6, a2, .nb',     { borrow }
    'movi a12, 1',
    '.nb:',
    'sub a6, a6, a2',       { R.lo -= D.lo }
    'sub a8, a8, a3',       { R.hi -= D.hi }
    'sub a8, a8, a12',      { R.hi -= borrow }
    'movi a12, 1',
    'or a4, a4, a12',       { quotient bit }
    '.nosub:',
    'addi a9, a9, -1',
    'bne a9, a11, .loop'
  ]);
  if wantMod then
  begin
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a6);
    xtensa_mov(reg_xtensa_a3, reg_xtensa_a8);
  end
  else
  begin
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);
    xtensa_mov(reg_xtensa_a3, reg_xtensa_a5);
  end;
end;

procedure EmitIDivMod64Xtensa(wantMod: Boolean);
{ Signed 64-bit divide/mod. Truncated: quotient sign = dividend xor divisor,
  remainder takes the dividend's sign. Operands (divisor a2:a3, dividend a4:a5)
  are made non-negative in place, the unsigned core runs, then the sign is
  applied. Flags live in a14 (the unsigned core does not touch a14). }
begin
  EmitAsmXtensa([
    'movi a14, 0',          { flags: bit0 negate-quotient, bit1 negate-remainder }
    { divisor sign (a3 = D.hi) }
    'movi a13, 0',
    'bge a3, a13, .dpos',
    'movi a12, 0',          { negate divisor a2:a3 }
    'beq a2, a13, .db0',
    'movi a12, 1',          { borrow if lo <> 0 }
    '.db0:',
    'sub a2, a13, a2',
    'sub a3, a13, a3',
    'sub a3, a3, a12',
    'movi a12, 1',
    'xor a14, a14, a12',
    '.dpos:',
    { dividend sign (a5 = N.hi) }
    'movi a13, 0',
    'bge a5, a13, .npos',
    'movi a12, 0',          { negate dividend a4:a5 }
    'beq a4, a13, .nb0',
    'movi a12, 1',
    '.nb0:',
    'sub a4, a13, a4',
    'sub a5, a13, a5',
    'sub a5, a5, a12',
    'movi a12, 1',
    'xor a14, a14, a12',
    'movi a12, 2',
    'or a14, a14, a12',
    '.npos:'
  ]);
  EmitUDivMod64Xtensa(wantMod);   { result in a2:a3; a14 preserved }
  if wantMod then
    EmitAsmXtensa(['movi a12, 2', 'and a12, a14, a12'])
  else
    EmitAsmXtensa(['movi a12, 1', 'and a12, a14, a12']);
  EmitAsmXtensa([
    'movi a13, 0',
    'beq a12, a13, .done',
    'movi a12, 0',          { negate result a2:a3 (a13 = 0) }
    'beq a2, a13, .rb0',
    'movi a12, 1',
    '.rb0:',
    'sub a2, a13, a2',
    'sub a3, a13, a3',
    'sub a3, a3, a12',
    '.done:'
  ]);
end;

procedure EmitBinop64Xtensa(left, right, op: Integer; signedOp, qchk: Boolean);
{ qchk: under {$Q+}, where + and - that wrapped go to PXXOverflow; a checked *
  is a runtime call before it gets here.
  (left OP right) as a 64-bit op. left spilled to the expr stack, right -> a2:a3,
  left popped into a4:a5. Arithmetic/bit ops leave a2:a3; comparisons leave 0/1
  in a2. }
var hbr: AnsiString;
begin
  EmitNode64Xtensa(left);
  XtensaPush64;
  EmitNode64Xtensa(right);             { right -> a2:a3 }
  XtensaPop64ToA4A5;                    { a4:a5 = left.lo:hi }
  { now a4:a5 = left, a2:a3 = right }

  if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    { dividend in a4:a5, divisor in a2:a3 }
    EmitDivZeroCheckXtensa(True);            { the PAIR is the divisor here }
    if signedOp then EmitIDivMod64Xtensa(op = Ord(tkMod))
    else EmitUDivMod64Xtensa(op = Ord(tkMod));
  end
  else if op = Ord(tkPlus) then
  begin
    if qchk then xtensa_mov(reg_xtensa_a10, reg_xtensa_a3);
    EmitAsmXtensa([
      'add a8, a4, a2',     { lo = left.lo + right.lo }
      'movi a9, 0',
      'bgeu a8, a4, .nc',   { carry if lo <u left.lo }
      'movi a9, 1',
      '.nc:',
      'add a3, a5, a3',     { hi = left.hi + right.hi }
      'add a3, a3, a9',     { hi += carry }
      'mov a2, a8' ]);
    if qchk then
    begin
      if signedOp then
        EmitAsmXtensa([
          'xor a8, a5, a3',     { wrapped: the result has neither operand's sign }
          'xor a9, a10, a3',
          'and a8, a8, a9' ])
      else
        EmitAsmXtensa([
          'movi a8, 0',         { wrapped: result <u left }
          'bltu a5, a3, .ok',
          'movi a9, -1',
          'bltu a3, a5, .bad',
          'bgeu a2, a4, .ok',
          '.bad:',
          'mov a8, a9',
          '.ok:' ]);
      EmitAsmXtensa(['movi a9, 0']);
      EmitOvfTrapXtensa(10, reg_xtensa_a8, reg_xtensa_a9);
    end;
  end
  else if op = Ord(tkMinus) then
  begin
    if qchk then
    begin
      xtensa_mov(reg_xtensa_a10, reg_xtensa_a3);
      xtensa_mov(reg_xtensa_a11, reg_xtensa_a2);
    end;
    EmitAsmXtensa([
      'movi a9, 0',
      'bgeu a4, a2, .nb',   { borrow if left.lo <u right.lo }
      'movi a9, 1',
      '.nb:',
      'sub a8, a4, a2',     { lo }
      'sub a3, a5, a3',     { hi = left.hi - right.hi }
      'sub a3, a3, a9',     { hi -= borrow }
      'mov a2, a8' ]);
    if qchk then
    begin
      if signedOp then
        EmitAsmXtensa([
          'xor a8, a5, a10',    { wrapped: signs differ, and the result's is not left's }
          'xor a9, a5, a3',
          'and a8, a8, a9' ])
      else
        EmitAsmXtensa([
          'movi a8, 0',         { wrapped: left <u right }
          'bltu a10, a5, .ok',
          'movi a9, -1',
          'bltu a5, a10, .bad',
          'bgeu a4, a11, .ok',
          '.bad:',
          'mov a8, a9',
          '.ok:' ]);
      EmitAsmXtensa(['movi a9, 0']);
      EmitOvfTrapXtensa(10, reg_xtensa_a8, reg_xtensa_a9);
    end;
  end
  else if op = Ord(tkStar) then
  begin
    { low 64 of (a5:a4) * (a3:a2) }
    EmitAsmXtensa(['mull a8, a4, a2']);          { lo = low(Llo*Rlo) }
    if XtensaSoftMulHigh then
      { high(Llo*Rlo) without MUL32HIGH. Split both operands at 16 and
        recombine, carrying through the mid products; every intermediate fits
        in 32 bits unsigned (worst case (2^16-1)^2 + (2^16-1) < 2^32), so no
        step can overflow and no step needs a second word.

        No EXTUI encoder is needed: SAR is set to 16 ONCE and every `srl`
        below reads it, which is this file's own idiom — see the 64-bit header
        note above ("the MSB of a word is extracted with `srl` after presetting
        SAR=31"). The mask comes from `movi -1` + that same shift because
        movi's imm12 is too narrow to hold $FFFF.

        Scratch is a9..a13 only: a2..a5 and a8 are live across this, and a7/a15
        are the windowed and Call0 frame pointers. }
      EmitAsmXtensa([
        'movi a12, 16', 'ssr a12',                 { SAR := 16, for every srl below }
        'movi a13, -1', 'srl a13, a13',            { a13 = $0000FFFF }
        'and a10, a4, a13',                        { xl }
        'and a11, a2, a13',                        { yl }
        'mull a9, a10, a11', 'srl a9, a9',         { c0   = high16(xl*yl) }
        'srl a12, a2',                             { yh }
        'mull a10, a10, a12', 'add a9, a9, a10',   { mid  = xl*yh + c0 }
        'srl a10, a4',                             { xh }
        'mull a11, a10, a11',                      { xh*yl }
        'and a13, a9, a13', 'add a11, a11, a13',   { mid2 = xh*yl + low16(mid) }
        'srl a11, a11', 'srl a9, a9', 'add a9, a9, a11',
        'mull a10, a10, a12', 'add a9, a9, a10'])  { += xh*yh -> a9 = high(Llo*Rlo) }
    else
      EmitAsmXtensa(['muluh a9, a4, a2']);         { high(Llo*Rlo) }
    EmitAsmXtensa([
      'mull a10, a4, a3',   { low(Llo*Rhi) }
      'mull a11, a5, a2',   { low(Lhi*Rlo) }
      'add a9, a9, a10',
      'add a3, a9, a11',
      'mov a2, a8' ]);
  end
  else if op = Ord(tkAnd) then
    EmitAsmXtensa(['and a2, a4, a2', 'and a3, a5, a3'])
  else if op = Ord(tkOr) then
    EmitAsmXtensa(['or a2, a4, a2', 'or a3, a5, a3'])
  else if op = Ord(tkXor) then
    EmitAsmXtensa(['xor a2, a4, a2', 'xor a3, a5, a3'])
  else if op = Ord(tkShl) then
    { count = a2 (& 63); value = a4:a5 -> a2:a3 }
    EmitAsmXtensa([
      'movi a8, 63',
      'and a8, a2, a8',     { n }
      'movi a9, 32',
      'bgeu a8, a9, .big',
      'movi a10, 0',
      'beq a8, a10, .zero',
      'movi a12, 32',
      'sub a12, a12, a8',   { 32 - n }
      'ssl a8',             { SAR for << n }
      'sll a10, a4',        { lo << n  (final lo) }
      'sll a11, a5',        { hi << n }
      'ssr a12',            { SAR = 32-n }
      'srl a4, a4',         { lo >> (32-n) }
      'or a3, a11, a4',     { final hi }
      'mov a2, a10',        { final lo }
      'j .end',
      '.big:',
      'sub a8, a8, a9',     { n - 32 }
      'ssl a8',
      'sll a3, a4',         { hi = lo << (n-32) }
      'movi a2, 0',
      'j .end',
      '.zero:',
      'mov a2, a4',
      'mov a3, a5',
      '.end:' ])
  else if op = Ord(tkShrLogical) then   { logical shr on Int64/UInt64 }
    EmitAsmXtensa([
      'movi a8, 63',
      'and a8, a2, a8',     { n }
      'movi a9, 32',
      'bgeu a8, a9, .big',
      'movi a10, 0',
      'beq a8, a10, .zero',
      'movi a12, 32',
      'sub a12, a12, a8',   { 32 - n }
      'ssr a8',             { SAR = n }
      'srl a10, a4',        { lo >> n }
      'srl a3, a5',         { hi >> n  (final hi) }
      'ssl a12',            { SAR for << (32-n) }
      'sll a11, a5',        { hi << (32-n) }
      'or a2, a10, a11',    { final lo }
      'j .end',
      '.big:',
      'sub a8, a8, a9',     { n - 32 }
      'ssr a8',
      'srl a2, a5',         { lo = hi >> (n-32) }
      'movi a3, 0',
      'j .end',
      '.zero:',
      'mov a2, a4',
      'mov a3, a5',
      '.end:' ])
  else if op = Ord(tkShr) then          { ARITHMETIC shr on a signed Int64 }
    { The logical arm above with two differences and no others: the HIGH half
      shifts with `sra` so the sign propagates, and the >= 32 case fills the
      new high word with `hi >> 31` rather than zero -- 0 or -1, which is the
      sign. The low half stays LOGICAL in the n < 32 case because it is being
      refilled from the high word's low bits, not sign-extended.

      Measured before it was written: `long long f(long long a, int n) { return
      a >> n; }` refused with "64-bit binop operator not yet supported" on
      xtensa while the identical `unsigned long long` compiled, which is what
      named the missing operator rather than the missing size.
      bug-cfront-no-entry-stub-for-xtensa }
    EmitAsmXtensa([
      'movi a8, 63',
      'and a8, a2, a8',     { n }
      'movi a9, 32',
      'bgeu a8, a9, .big',
      'movi a10, 0',
      'beq a8, a10, .zero',
      'movi a12, 32',
      'sub a12, a12, a8',   { 32 - n }
      'ssr a8',             { SAR = n }
      'srl a10, a4',        { lo >> n  (logical: refilled from hi below) }
      'sra a3, a5',         { hi >>a n  (final hi) }
      'ssl a12',            { SAR for << (32-n) }
      'sll a11, a5',        { hi << (32-n) }
      'or a2, a10, a11',    { final lo }
      'j .end',
      '.big:',
      'sub a8, a8, a9',     { n - 32 }
      'ssr a8',
      'sra a2, a5',         { lo = hi >>a (n-32) }
      'movi a8, 31',
      'ssr a8',
      'sra a3, a5',         { hi = sign fill (0 or -1) }
      'j .end',
      '.zero:',
      'mov a2, a4',
      'mov a3, a5',
      '.end:' ])
  else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
  begin
    EmitAsmXtensa([
      'movi a8, 0',
      'bne a4, a2, .ne',    { lo differ -> not equal }
      'bne a5, a3, .ne',    { hi differ -> not equal }
      'movi a8, 1',
      '.ne:',
      'mov a2, a8' ]);
    if op = Ord(tkNeq) then
      EmitAsmXtensa(['movi a8, 1', 'xor a2, a2, a8']);
  end
  else if (op = Ord(tkLt)) or (op = Ord(tkGe)) then
  begin
    { a2 = (left < right): hi compare (signed/unsigned) then unsigned lo tiebreak }
    if signedOp then hbr := 'blt' else hbr := 'bltu';
    EmitAsmXtensa([
      'movi a8, 1',
      hbr + ' a5, a3, .lt',  { left.hi < right.hi }
      'bne a5, a3, .lz',     { hi differ but not < -> 0 }
      'bltu a4, a2, .lt',    { hi equal, lo unsigned < }
      '.lz:',
      'movi a8, 0',
      '.lt:',
      'mov a2, a8' ]);
    if op = Ord(tkGe) then
      EmitAsmXtensa(['movi a8, 1', 'xor a2, a2, a8']);   { ge = not lt }
  end
  else if (op = Ord(tkGt)) or (op = Ord(tkLe)) then
  begin
    { a2 = (left > right) = (right < left) }
    if signedOp then hbr := 'blt' else hbr := 'bltu';
    EmitAsmXtensa([
      'movi a8, 1',
      hbr + ' a3, a5, .gt',  { right.hi < left.hi }
      'bne a3, a5, .gz',
      'bltu a2, a4, .gt',    { hi equal, right.lo unsigned < left.lo }
      '.gz:',
      'movi a8, 0',
      '.gt:',
      'mov a2, a8' ]);
    if op = Ord(tkLe) then
      EmitAsmXtensa(['movi a8, 1', 'xor a2, a2, a8']);   { le = not gt }
  end
  else
    Error('target xtensa: 64-bit binop operator not yet supported');
end;

procedure EmitFloatUnaryCallXtensa(const nm: AnsiString; srcDouble, dstDouble: Boolean);
{ Argument already in a2 (single/int) or a2:a3 (double). Call the kernel and
  leave its result in a2 (single/int) or a2:a3 (double). ABI-aware. }
var procIdx: Integer;
begin
  procIdx := FindProc(nm);
  if procIdx < 0 then Error(SoftFloatMissing(nm));
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
    if srcDouble then xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);
    EmitCallProc(procIdx);
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
    if dstDouble then xtensa_mov(reg_xtensa_a3, reg_xtensa_a11);
  end
  else
    EmitCallProc(procIdx);   { Call0: args already a2(:a3); result a2(:a3) }
end;

procedure EmitFloatConvXtensa(srcTk, dstTk: TTypeKind);
{ Repack value (a2 / a2:a3) from one float width to the other, in place. }
begin
  if srcTk = dstTk then Exit;
  if (srcTk = tySingle) and (dstTk = tyDouble) then
    EmitFloatUnaryCallXtensa('__pxx_s2d', False, True)
  else if (srcTk = tyDouble) and (dstTk = tySingle) then
    EmitFloatUnaryCallXtensa('__pxx_d2s', True, False)
  else
    Error('target xtensa: unsupported float-to-float conversion');
end;

procedure EmitFloatOperandXtensa(node: Integer; wantTk: TTypeKind);
{ Emit node and coerce its value to wantTk (a float kind) in a2 / a2:a3. }
var ntk: TTypeKind;
begin
  ntk := IntToTypeKind(IRTk[node]);
  if IsFloatXtensa(ntk) then
  begin
    if ntk = tyDouble then EmitNode64Xtensa(node) else IREmitNodeXtensa(node);
    EmitFloatConvXtensa(ntk, wantTk);
  end
  else
  begin
    if (ntk = tyInt64) or (ntk = tyUInt64) then
    begin
      { 64-bit int -> float. Was refused outright, which made `d := q` with
        q: Int64 a compile error on the one target that could not say why —
        and it is reached by ordinary code, not just an explicit cast: it is
        what every `{$ifndef PXX_ESP}` body in builtinheap hits first once the
        IDF profile stops pretending xtensa is bare metal.
        EmitNode64Xtensa gives the pair in a2:a3 and the kernels take it there,
        so this is the riscv32 arm with xtensa's register names.
        bug-a-xtensa-cannot-lower-an-int64-to-float-conversion }
      EmitNode64Xtensa(node);          { a2:a3 = 64-bit int }
      if ntk = tyUInt64 then EmitFloatUnaryCallXtensa('__pxx_ul2d', True, True)
      else EmitFloatUnaryCallXtensa('__pxx_l2d', True, True);
      EmitFloatConvXtensa(tyDouble, wantTk);
      Exit;
    end;
    if (ntk = tyUInt32) or (ntk = tyNativeUInt) then
    begin
      { UNSIGNED 32-bit: __pxx_i2s/i2d read a2 as SIGNED, so a Cardinal >= 2^31
        converted NEGATIVE — `(double)4294967295u` answered -1. Zero-extend into
        the 64-bit pair and reuse the proven unsigned kernel rather than adding
        a u2d. a3 is cleared AFTER the node emits, because emitting it may
        clobber a3.

        The sibling of the arm above and found with it: riscv32 fixed exactly
        this in bug-c-int64-to-double-cast-truncates-on-32bit and xtensa was
        never given the same treatment, so it was silently wrong here while
        merely refusing above. Silent beats loud to the wrong answer, which is
        why it goes in the same change. }
      IREmitNodeXtensa(node);          { a2 = value }
      xtensa_movi(reg_xtensa_a3, 0);   { a3 = 0 (zero-extend) }
      EmitFloatUnaryCallXtensa('__pxx_ul2d', True, True);
      EmitFloatConvXtensa(tyDouble, wantTk);
      Exit;
    end;
    IREmitNodeXtensa(node);            { a2 = 32-bit int }
    if wantTk = tySingle then EmitFloatUnaryCallXtensa('__pxx_i2s', False, False)
    else EmitFloatUnaryCallXtensa('__pxx_i2d', False, True);
  end;
end;

procedure EmitFloatCmpMapXtensa(op: Integer);
{ Map a soft-float compare code in a2 (-1/0/1, or 2 for NaN/unordered) to a
  Boolean 0/1 in a2. NaN-correct: only Eq/Neq/Lt/Le/Gt/Ge as defined for IEEE
  (unordered makes every relation false except <>). Uses a8/a9/a10 scratch. }
begin
  if op = Ord(tkEq) then
    EmitAsmXtensa(['movi a9, 0', 'movi a8, 0', 'bne a2, a9, .e', 'movi a8, 1', '.e:', 'mov a2, a8'])
  else if op = Ord(tkNeq) then
    EmitAsmXtensa(['movi a9, 0', 'movi a8, 1', 'bne a2, a9, .e', 'movi a8, 0', '.e:', 'mov a2, a8'])
  else if op = Ord(tkLt) then
    EmitAsmXtensa(['movi a9, 0', 'movi a8, 1', 'blt a2, a9, .e', 'movi a8, 0', '.e:', 'mov a2, a8'])
  else if op = Ord(tkLe) then
    EmitAsmXtensa(['movi a10, 1', 'movi a8, 1', 'blt a2, a10, .e', 'movi a8, 0', '.e:', 'mov a2, a8'])
  else if op = Ord(tkGt) then
    EmitAsmXtensa(['movi a10, 1', 'movi a8, 0', 'bne a2, a10, .e', 'movi a8, 1', '.e:', 'mov a2, a8'])
  else if op = Ord(tkGe) then
    EmitAsmXtensa(['movi a9, 0', 'movi a10, 2', 'movi a8, 0', 'blt a2, a9, .e', 'bge a2, a10, .e', 'movi a8, 1', '.e:', 'mov a2, a8'])
  else
    Error('target xtensa: unsupported float comparison');
end;

procedure EmitFloatBinopXtensa(node: Integer);
{ Float arithmetic + comparison via the soft-float kernels (both widths soft;
  HW single FPU is a follow-up). Arithmetic result lands in a2 / a2:a3; a
  comparison lands as a Boolean 0/1 in a2. }
var left, right, op, procIdx, argBase, nArgs, i: Integer; ltk, rtk, opTk: TTypeKind;
    isDouble, isCmp: Boolean; nm: AnsiString;
begin
  left := IRA[node]; right := IRB[node]; op := IRC[node];
  ltk := IntToTypeKind(IRTk[left]); rtk := IntToTypeKind(IRTk[right]);
  { ...and the RESULT type decides when the operands do not: an ordinal/ordinal
    `/` assigned to a Double is computed at double depth, because that is the
    depth the program asked for (user, 2026-08-11,
    decide-esp-single-depth-division-into-a-declared-double). Comparisons are
    unaffected — their result is tyBoolean, so the operand rule still decides. }
  isDouble := (ltk = tyDouble) or (rtk = tyDouble) or
             (IntToTypeKind(IRTk[node]) = tyDouble);
  if isDouble then opTk := tyDouble else opTk := tySingle;
  isCmp := (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
           (op = Ord(tkGt)) or (op = Ord(tkLe)) or (op = Ord(tkGe));

  { Hardware single FPU path (--xtensa-fpu, ESP32/-S3): single +,-,* via
    add.s/sub.s/mul.s. Single / and comparisons stay soft (no HW single divide /
    no FP-compare-to-AR path wired). Double normally stays soft, BUT under
    {$FASTDOUBLES ON} Double +,-,* also takes this path (operands coerced to
    single via d2s, the result repacked to double via s2d) — lossy single
    precision, traded for speed. }
  if XtensaHasFpu and ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar))) and
     ((not isDouble) or XtensaFastDoubles) then
  begin
    EmitFloatOperandXtensa(left, tySingle);      { double operand -> single (d2s) }
    XtensaPushA2;
    EmitFloatOperandXtensa(right, tySingle);      { a2 = right bits }
    XtensaPopA3;                                   { a3 = left bits }
    xtensa_wfr(0, reg_xtensa_a3);                  { f0 = left }
    xtensa_wfr(1, reg_xtensa_a2);                  { f1 = right }
    if op = Ord(tkPlus) then xtensa_add_s(0, 0, 1)
    else if op = Ord(tkMinus) then xtensa_sub_s(0, 0, 1)
    else xtensa_mul_s(0, 0, 1);
    xtensa_rfr(reg_xtensa_a2, 0);                  { a2 = single result }
    if isDouble then EmitFloatConvXtensa(tySingle, tyDouble);  { s2d -> a2:a3 }
    Exit;
  end;

  argBase := XtSpillDepth;
  EmitFloatOperandXtensa(left, opTk);
  XtensaPushA2;
  if isDouble then begin xtensa_mov(reg_xtensa_a2, reg_xtensa_a3); XtensaPushA2; end;
  EmitFloatOperandXtensa(right, opTk);
  XtensaPushA2;
  if isDouble then begin xtensa_mov(reg_xtensa_a2, reg_xtensa_a3); XtensaPushA2; end;
  if isDouble then nArgs := 4 else nArgs := 2;

  { Load outgoing argument registers (mirrors the generic IR_CALL marshalling). }
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    for i := 0 to nArgs - 1 do
      xtensa_l32i(reg_xtensa_a10 + i, reg_xtensa_sp, argBase + i * 4);
    XtSpillDepth := argBase;
  end
  else
  begin
    for i := 0 to nArgs - 1 do
      xtensa_l32i(reg_xtensa_a2 + i, reg_xtensa_sp, (nArgs - 1 - i) * 4);
    XtensaAddSp(nArgs * 4);
  end;

  if isDouble then nm := '__pxx_d' else nm := '__pxx_s';
  if op = Ord(tkPlus) then nm := nm + 'add'
  else if op = Ord(tkMinus) then nm := nm + 'sub'
  else if op = Ord(tkStar) then nm := nm + 'mul'
  else if op = Ord(tkSlash) then nm := nm + 'div'
  else if isCmp then nm := nm + 'cmp'
  else begin Error('target xtensa: unsupported float operator'); Exit; end;

  procIdx := FindProc(nm);
  if procIdx < 0 then Error(SoftFloatMissing(nm));
  EmitCallProc(procIdx);
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
    if isDouble and not isCmp then xtensa_mov(reg_xtensa_a3, reg_xtensa_a11);
  end;

  if isCmp then EmitFloatCmpMapXtensa(op);
end;

{ ---- Variant support (bug-a-xtensa-codegen-has-no-variant-support) ---------
  xtensa was the LAST backend with no IR_VAR_STORE / IR_VAR_BOX / IR_VAR_BINOP
  arm, so `var v: Variant; v := 1;` did not compile at all here.

  Modelled on the riscv32 arms (bug-a-riscv32-codegen-has-no-variant-support,
  2026-08-27) — the 32-bit peer with the same 16-byte layout: tag at +0, a zero
  word at +4, an 8-byte payload at +8.

  THREE things do not carry over from that template, all xtensa-only:

  - riscv32 preserves a register across a helper call by moving sp. That is
    wrong here: under the WINDOWED ABI sp must stay put, or the window spill
    area at [sp-16] desyncs (see XtensaPushA2). Every save below therefore goes
    through XtensaPush*/XtensaPop*, which are already correct on BOTH ABIs.
  - xtensa has no shift-right-arithmetic-IMMEDIATE, so sign-extending a 4-byte
    payload into the high word uses the branch idiom EmitNode64Xtensa already
    uses for the identical question, not an srai.
  - the write dispatch the riscv32 fix also needed has NO counterpart here.
    xtensa's IR_WRITE is `{ Bare-metal: write/writeln does nothing. }`, so there
    is no PXXWriteVariant call site to add: `writeln(v)` compiles and emits
    nothing, exactly as `writeln` of any other type does on this backend. }

function XtensaHelperProc(const name: AnsiString): Integer;
{ FindProc + the "not found" Error, which every helper call site below wants
  and which is worth exactly one copy. }
begin
  Result := FindProc(name);
  if Result < 0 then Error('compiler error: ' + name + ' not found');
end;

procedure EmitXtensaHelperCall(procIdx, nArgs: Integer);
{ Call a runtime helper whose arguments are ALREADY in a2..a(1+nArgs) -- the
  Call0 argument registers, in order. Under the windowed ABI they must be
  copied up to a10.., which is what call8 rotates into the callee's a2..,
  and the result comes back in a10.

  One routine rather than the dance open-coded at each write case below: they
  are all the same decision, and repeating it ten times is how one of them ends
  up windowed-wrong (devdocs/dev/normalise-dont-special-case.md). }
var k: Integer;
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
    for k := 0 to nArgs - 1 do
      xtensa_mov(reg_xtensa_a10 + k, reg_xtensa_a2 + k);
  EmitCallProc(procIdx);
  if XtensaABI = XTENSA_ABI_WINDOWED then
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
end;

procedure EmitVarHelperCallXtensa(const name: AnsiString);
{ a2 = variant slot address (the helper's only argument), and a2 still holds it
  on return — every caller below keeps using the slot afterwards.

  The argument/return ABI dance is EmitStrRefCallXtensa's, reused rather than
  re-spelled so the two cannot drift; the preserve is layered on top. FindProc
  is checked here as well so a missing VARIANT helper names itself — the shared
  path's message says "string refcount helper", which would be a lie here. }
var procIdx: Integer;
begin
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: variant helper ' + name + ' not found');
  XtensaPushA2;
  EmitStrRefCallXtensa(name);
  XtensaPopA2;
end;

procedure EmitVariantPayloadXtensa(valNode: Integer; tk: TTypeKind);
{ Emit the payload for a boxing store and leave it pushed as 8 bytes, lo word
  first. Always 8 wide even for a 4-byte payload, so the fill's shape does not
  depend on the payload size and the expression stack stays 8-aligned. }
begin
  if (tk = tyString) or (tk = tyAnsiString) then
  begin
    if tk = tyString then
      EmitAnsiStringFromNodeXtensa(valNode)      { a2 = new handle (owned) }
    else
    begin
      IREmitNodeXtensa(valNode);                 { a2 = handle }
      { A CALL result / concat BINOP is already OWNED (+1) — retaining again
        leaks one handle per boxed call result. Same test as every other
        backend's; bug-a-runtime-variant-heap-grows-unbounded. }
      if not IRNodeOwnsManagedStr(valNode) then
      begin
        XtensaPushA2;                            { save handle }
        EmitStrRefCallXtensa('PXXStrIncRef');
        XtensaPopA2;                             { restore handle }
      end;
    end;
    xtensa_movi(reg_xtensa_a3, 0);               { high word of a handle payload }
    XtensaPush64;
  end
  else if tk = tyClass then
  begin
    IREmitNodeXtensa(valNode);                   { a2 = instance pointer }
    { The slot takes its own reference — unless the source already OWNS its +1
      (a call result, or a NilPy construction arriving as a load of its conduit
      temp). xtensa had NO object arm at all, so the slot held a pointer it had
      not paid for and its own clear dropped the local's only reference.
      THIS RETAIN AND THE tyClass ARM IN EmitManagedLocalCleanupForTarget MOVE
      TOGETHER — either alone turns a bounded leak into a use-after-free.
      Not reachable from NilPy on this target yet (no mmap arena, so `class`
      refuses to compile — bug-a-nilpy-on-cross-targets-four-remaining-walls);
      landed with its siblings so the three 32-bit backends do not drift again.
      bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
    if not IRNodeOwnsManagedObj(valNode) then
    begin
      XtensaPushA2;                              { save instance }
      EmitObjRetainXtensa;
      XtensaPopA2;                               { restore instance }
    end;
    xtensa_movi(reg_xtensa_a3, 0);               { high word of a pointer payload }
    XtensaPush64;
  end
  else if TypeIsFloat(tk) then
  begin
    { VT_DOUBLE's payload is 8 bytes of IEEE-754 DOUBLE bits whatever the source
      width, and the ESP parts have no usable double FPU — EmitFloatOperandXtensa
      is the one routine that both widens a Single and materialises an integer
      source, and it leaves the bits in a2:a3. }
    EmitFloatOperandXtensa(valNode, tyDouble);
    XtensaPush64;
  end
  else if Is64BitXtensa(tk) then
  begin
    { An Int64 payload must reach the slot WHOLE: EmitNode64Xtensa guarantees
      the full value in a2:a3, widening a narrow source in place. The 32-bit
      twins got this wrong once —
      bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32. }
    EmitNode64Xtensa(valNode);
    XtensaPush64;
  end
  else
  begin
    IREmitNodeXtensa(valNode);                   { a2 = scalar }
    xtensa_movi(reg_xtensa_a3, 0);               { defined, but the fill recomputes it }
    XtensaPush64;
  end;
end;

procedure EmitVariantFillXtensa(tag: Integer; payloadTk: TTypeKind);
{ a2 = variant slot address, payload pushed by EmitVariantPayloadXtensa.
  Clears the old value, stores tag + payload, pops, leaves the slot addr in a2.

  The HIGH word is chosen from the payload's TYPE, not from the tag: a 4-byte
  signed payload sign-extends and an unsigned one zero-fills, because
  tyNativeInt maps to VT_INT64 and a negative NativeInt zero-filled reads as a
  huge unsigned. See EmitVariantFillArm32 for the incident. }
begin
  EmitVarHelperCallXtensa('PXXVarClear');        { a2 preserved across the call }
  EmitLoadConstXtensa(reg_xtensa_a8, tag);
  xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 0);
  xtensa_movi(reg_xtensa_a8, 0);
  xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 4);
  XtensaPop64ToA4A5;                             { a4:a5 = payload lo:hi }
  xtensa_s32i(reg_xtensa_a4, reg_xtensa_a2, 8);
  if TypeIsFloat(payloadTk) or Is64BitXtensa(payloadTk) then
    xtensa_s32i(reg_xtensa_a5, reg_xtensa_a2, 12)
  else
  begin
    if TypeSigned(payloadTk) then
      { a5 := (a4 < 0) ? -1 : 0 — no srai on this ISA, same shape as
        EmitNode64Xtensa's widening. }
      EmitAsmXtensa(['movi a5, 0', 'bge a4, a5, .vpos', 'movi a5, -1', '.vpos:'])
    else
      xtensa_movi(reg_xtensa_a5, 0);
    xtensa_s32i(reg_xtensa_a5, reg_xtensa_a2, 12);
  end;
  { A nil CLASS payload is Python's None: retag VT_EMPTY, as x86-64's inline
    fill does (PXXVarNilObjIsNone). The slot address survives the call. }
  if payloadTk = tyClass then EmitVarHelperCallXtensa('PXXVarNilObjIsNone');
end;

procedure EmitLoadVariantAddrXtensa(node: Integer);
{ a2 = address of a variant slot for a value-position variant node. }
begin
  { A POINTER-typed symbol (a NilPy nonlocal cell pointer) is not itself a
    variant slot: its VALUE is the slot's address. Taking the symbol's own
    address copied 16 bytes of stack out of a 4-byte pointer slot, so an
    untyped parameter held in a cell read back empty on every 32-bit target.
    x86-64's var_store never came here (it asks IREmitNode). Twin in each
    32-bit backend's EmitLoadVariantAddr*; test/test_nilpy_lifted_closure_slots_on_32bit. }
  if (IRKind[node] = IR_LOAD_SYM) and (Syms[IRA[node]].TypeKind = tyPointer) then
    IREmitNodeXtensa(node)
  else if IRKind[node] = IR_LOAD_SYM then
    EmitSlotAddrXtensa(reg_xtensa_a2, IRA[node])
  else if IRKind[node] = IR_LOAD_MEM then
    IREmitNodeXtensa(IRA[node])
  else
    IREmitNodeXtensa(node);
end;

procedure EmitSysBuiltinXtensa(node, sysNr, nArgs, nZeroTail: Integer; atFdCwd, pathIsArg0: Boolean);
{ The SysOpen/SysRead/SysWrite/SysClose/SysFchmod family: evaluate the builtin's
  arguments and issue one raw syscall.

  This is ONE routine rather than five hand-written sequences because the five
  differ only in a number and an argument count. arm32 open-codes all five (its
  `svc` blocks run ~90 lines) and that is the shape this file deliberately does
  not copy: the register map below is the part that is easy to get wrong, and
  five copies of it is five chances (devdocs/dev/normalise-dont-special-case.md).

  The map is NOT "argument registers in order" -- it is the IR_SYSCALL arm's map,
  read from arch/xtensa/kernel/entry.S rather than guessed:

    nr -> a2,  arg0 -> a6, arg1 -> a3, arg2 -> a4, arg3 -> a5, arg4 -> a8,
    arg5 -> a9,  result -> a2

  Args travel via XtensaPushA2/XtensaPopA2 for the same reason IR_SYSCALL does:
  it is the one spelling correct under BOTH ABIs (windowed keeps sp fixed and
  walks XtSpillDepth, Call0 moves sp), so popping in reverse avoids open-coding
  two offset schemes.

  `atFdCwd` prepends AT_FDCWD and `nZeroTail` appends zero words, which is how
  SysOpen reaches openat(2). See the SysOpen arm for why it is openat and not
  open on this target. }
var argNode, i, total, pathSym: Integer;
begin
  total := 0;
  if atFdCwd then
  begin
    EmitLoadConstXtensa(reg_xtensa_a2, -100);        { AT_FDCWD }
    XtensaPushA2; Inc(total);
  end;
  argNode := IRB[node];
  i := 0;
  while (argNode <> -1) and (i < nArgs) do
  begin
    pathSym := -1;
    if pathIsArg0 and (i = 0) then pathSym := SysPathFrozenSym(argNode);
    if pathSym >= 0 then
    begin
      { A LENGTH-PREFIXED path: NUL-terminate at data+len and pass the DATA
        pointer, so the kernel never sees the length byte as the first path
        character. Twin of the riscv32 arm, landed in the same pass and
        deliberately the same shape -- see SysPathFrozenSym for why the
        question is shared and only this sequence is not.

        The buffer address comes from the SYMBOL, not from the generic value
        evaluation: what a generic load leaves in a register for a frozen
        string is a per-backend convention, the slot address is not. }
      EmitSlotAddrXtensa(reg_xtensa_a2, pathSym);
      { a PARAMETER's slot holds the caller's buffer address (value or var
        ShortString), not the buffer: load it. Without this a path passed
        as a parameter opened the slot's bytes and failed (found by the
        i386/aarch64/arm32 arms' variant test, 2026-11-19). }
      if ABIParamSlotHoldsValueAddr(pathSym) then
        xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
      EmitLoadStrLenXtensa(reg_xtensa_a3, reg_xtensa_a2, Syms[pathSym].TypeKind);
      EmitLeaStrDataXtensa(reg_xtensa_a4, reg_xtensa_a2, Syms[pathSym].TypeKind);
      xtensa_add(reg_xtensa_a3, reg_xtensa_a4, reg_xtensa_a3);
      xtensa_movi(reg_xtensa_a5, 0);
      xtensa_s8i(reg_xtensa_a5, reg_xtensa_a3, 0);
      xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);
    end
    else
      IREmitNodeXtensa(IRA[argNode]);
    XtensaPushA2; Inc(total); Inc(i);
    argNode := IRB[argNode];
  end;
  if i < nArgs then
    Error('target xtensa: a syscall builtin was reached with fewer arguments '
          + 'than its arity -- the parser should have rejected this call');
  for i := 1 to nZeroTail do
  begin
    EmitLoadConstXtensa(reg_xtensa_a2, 0);
    XtensaPushA2; Inc(total);
  end;
  if total > 6 then
    Error('target xtensa: a syscall builtin needs more than six argument words');
  { Reverse: the last pushed is the highest-numbered argument. Nothing maps to
    a2, so the running pop register is never also a target. }
  for i := total - 1 downto 0 do
  begin
    XtensaPopA2;
    case i of
      0: xtensa_mov(reg_xtensa_a6, reg_xtensa_a2);
      1: xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
      2: xtensa_mov(reg_xtensa_a4, reg_xtensa_a2);
      3: xtensa_mov(reg_xtensa_a5, reg_xtensa_a2);
      4: xtensa_mov(reg_xtensa_a8, reg_xtensa_a2);
      5: xtensa_mov(reg_xtensa_a9, reg_xtensa_a2);
    end;
  end;
  EmitLoadConstXtensa(reg_xtensa_a2, sysNr);
  xtensa_syscall;
end;

{ `s := s + x` appended into s's own block rather than built fresh from both
  halves. Shared recogniser (IRIsSelfStrAppend, forwarded in compiler.pas); the
  right operand's unpacking is in the runtime, so this is an ordinary 2-argument
  call. The value goes to a3 BEFORE the slot address is computed into a2:
  EmitSlotAddrXtensa writes only its rd, so a3 survives it. }
procedure EmitAnsiStrAppendToSymXtensa(symIdx, rhs: Integer);
var procIdx: Integer;
begin
  IREmitNodeXtensa(rhs);                          { a2 = handle, or char code }
  xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);       { a3 = arg1 }
  EmitSlotAddrXtensa(reg_xtensa_a2, symIdx);      { a2 = arg0 = &slot }
  if IntToTypeKind(IRTk[rhs]) = tyChar then
    procIdx := FindProc('PXXStrAppendChar')
  else
    procIdx := FindProc('PXXStrAppendStr');
  if procIdx < 0 then Error('compiler error: PXXStrAppendStr/Char not found in builtin unit');
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);    { arg0 }
    xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);    { arg1 }
    EmitCallProc(procIdx);
  end
  else
    EmitCallProc(procIdx);                        { call0: a2, a3 already in place }
end;

function XtensaPushCRecArg(procIdx, paramIdx, argNode: Integer; var nArgs: Integer): Boolean;
{ A C struct passed by value, named or in the variadic tail: IRLowerCallArg
  made the copy and stamped its record on the address; push the struct's own
  words behind the skipped ones (XtRecPad). False for every other argument. }
var rec, w: Integer;
begin
  Result := False;
  rec := IRArgRecId[IRA[argNode]];
  if rec <= REC_NONE then Exit;
  if (procIdx >= 0) and (paramIdx < Procs[procIdx].ParamCount) and not ParamIsCRec32(procIdx, paramIdx) then Exit;
  if (XtensaABI = XTENSA_ABI_WINDOWED) and (C32RecWords(rec) > 200) then
    Error('target xtensa: a struct of ' + AIntToStr(RecSize(rec)) +
          ' bytes passed by value is not supported (at most 800); pass a pointer to it');
  for w := 1 to XtRecPad(rec, nArgs) do
  begin
    XtensaPushA2;
    Inc(nArgs);
  end;
  IREmitNodeXtensa(IRA[argNode]);                     { a2 = the copy's address }
  xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
  for w := 0 to C32RecWords(rec) - 1 do
  begin
    XtL32iFar(reg_xtensa_a2, reg_xtensa_a3, w * 4);
    XtensaPushA2;
    Inc(nArgs);
  end;
  Result := True;
end;

procedure XtShiftRight(r, n: Integer);
begin
  xtensa_movi(reg_xtensa_a9, n);
  xtensa_ssr(reg_xtensa_a9);
  xtensa_srl(r, r);
end;

procedure XtensaCRetStore(procIdx, rBase, rSrc: Integer);
{ The words of a struct a C routine returned in registers rSrc.. (C32RecRet)
  go to [rBase], byte for byte: the destination may be a 3-byte struct inside
  another }
var pos, sz, al, r: Integer;
begin
  sz := RecSize(ProcRetRecId[procIdx]);
  al := UClsAlign[ProcRetRecId[procIdx] - REC_UCLASS_BASE];
  pos := 0;
  while pos < sz do
  begin
    r := rSrc + pos div 4;
    if (al >= 4) and (sz - pos >= 4) and ((pos and 3) = 0) then
    begin
      xtensa_s32i(r, rBase, pos);
      Inc(pos, 4);
    end
    else if (al >= 2) and (sz - pos >= 2) then
    begin
      xtensa_s16i(r, rBase, pos);
      Inc(pos, 2);
      if (pos < sz) and ((pos and 3) <> 0) then XtShiftRight(r, 16);
    end
    else
    begin
      xtensa_s8i(r, rBase, pos);
      Inc(pos);
      if (pos < sz) and ((pos and 3) <> 0) then XtShiftRight(r, 8);
    end;
  end;
end;

procedure XtensaCRetFinish(procIdx, destNode: Integer);
{ After a call of a routine whose struct result follows the C ABI: a2 := the
  destination's address, the value of such a call. Windowed: the address is
  computed again (a compiler-made slot, IRBuildHiddenDest) and the result is
  still in a10..a13. Call0: it waited at the top of the stack. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    IREmitNodeXtensa(destNode);
    if C32RecRet(procIdx) > 0 then XtensaCRetStore(procIdx, reg_xtensa_a2, reg_xtensa_a10);
  end
  else
  begin
    xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, 0);
    XtensaAddSp(4);
    if C32RecRet(procIdx) > 0 then XtensaCRetStore(procIdx, reg_xtensa_a8, reg_xtensa_a2);
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a8);
  end;
end;

procedure XtensaPushArgByClass(procIdx, paramIdx, argNode: Integer; var nArgs: Integer);
{ Push one by-value call argument as the words its Arg32Class says it is:
  Double and Int64 as an even-aligned pair (widened from a narrower source),
  Single as one word, an 8-byte record as its two words, a set as its eight,
  everything else as one word. `nArgs` counts WORDS; `paramIdx` is the
  PARAMETER index (Self is 0 for a method).

  ONE copy, used by the constructor, virtual and indirect ladders. There were
  three: the constructor's had all five arms (it learned them in
  bug-a-the-constructor-argument-ladder-is-the-copy-that-never-learned-argument-classes),
  and the virtual and indirect ones pushed one word for everything but a
  record, deliberately, noting that Int64/Double through them was "a separate
  defect on this backend". A NilPy method IS a virtual call and its parameters
  are Int64, so every argument to a Python method arrived as garbage on an
  ESP32-S3: `b.dd(120)` returned 0 and the demo's `dist // self.speed`
  printed its quotient divided by sixteen. The even-word pad is applied on the
  caller side because the callee spill runs one shared 64-bit branch and skips
  an odd word on its side too -- both sides apply the rule or neither does. }
var argCls, w: Integer;
begin
  if XtensaPushCRecArg(procIdx, paramIdx, argNode, nArgs) then Exit;
  argCls := Arg32Class(procIdx, paramIdx, IntToTypeKind(IRTk[IRA[argNode]]));
  if argCls = A32_DOUBLE then
  begin
    XtensaPadTo64Xtensa(procIdx, nArgs);
    EmitFloatOperandXtensa(IRA[argNode], tyDouble);   { a2=lo, a3=hi }
    XtensaPushA2;
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
    XtensaPushA2;
    Inc(nArgs, 2);
  end
  else if argCls = A32_SINGLE then
  begin
    EmitFloatOperandXtensa(IRA[argNode], tySingle);
    XtensaPushA2;
    Inc(nArgs, 1);
  end
  else if argCls = A32_PAIR64 then
  begin
    XtensaPadTo64Xtensa(procIdx, nArgs);
    EmitNode64Xtensa(IRA[argNode]);                   { a2=lo, a3=hi }
    XtensaPushA2;
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
    XtensaPushA2;
    Inc(nArgs, 2);
  end
  else if argCls = A32_RECORD then
  begin
    XtensaPadTo64Xtensa(procIdx, nArgs);
    IREmitNodeXtensa(IRA[argNode]);                   { a2=lo, a3=hi }
    XtensaPushA2;
    xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
    XtensaPushA2;
    Inc(nArgs, 2);
  end
  else if argCls = A32_SET then
  begin
    { The set's VALUE is its address; push all eight words inline, as the
      direct path does, so the callee spill can rebuild it. }
    IREmitNodeXtensa(IRA[argNode]);                   { a2 = set address }
    xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
    for w := 0 to 7 do
    begin
      xtensa_l32i(reg_xtensa_a2, reg_xtensa_a3, w * 4);
      XtensaPushA2;
    end;
    Inc(nArgs, 8);
  end
  else
  begin
    IREmitNodeXtensa(IRA[argNode]);
    XtensaPushA2;
    Inc(nArgs, 1);
  end;
end;

procedure IREmitNodeXtensa(node: Integer);
var
  left, right, op, si, procIdx, nArgs, i, lo, elemSize, sz, argNode, argBase, valNode, j: Integer;
  itemNode, hi: Integer;   { `x in [consts]` — SPECIAL_IN's item walk }
  retAnchor: Integer;   { IR_RETADDR: the call0 anchor's 4-aligned target }
  asmBlk, asmK, asmPass: Integer;   { IR_ASM: the C inline-asm binding block, and a cursor }
  isOrd: Boolean;   { managed-string compare: ordered (PXXStrCmp3) vs equality }
  r4: Integer;      { the string-marshalling quad's FOURTH register -- a7 on
                      Call0, a3 under windowed, because a7 is the windowed
                      frame pointer. See XtensaMarshalReg4. }
  argFree: Integer;   { Call0: bytes of argument block to pop AFTER the call
                        (0 = the block was already freed before it) }
  argCls: Integer;    { Arg32Class of the argument being pushed on the virtual /
                        indirect ladders -- see those arms }
  vaTail: Boolean;    { this argument is past the callee's declared parameters,
                        so there is no Params[i] to classify it by -- the direct
                        ladder's two 64-bit arms both keyed on one and silently
                        pushed a single word. See them. }
  scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
  tk: TTypeKind;
  sgn, savedLVW: Boolean;
  sVal: AnsiString;
  low32Dem: Boolean;   { the consumer keeps only a2 (XtLow32Demand) }
  imm: Integer;        { IR_INDEX: a constant index folded to a byte offset }
  narrow: Integer;     { XtNarrowBinop, when low32Dem }
  xtSwap: Boolean;     { commutative binop: computed right first, leaf left after }
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNodeXtensa(node);
    InLValueWrite := True;
    Exit;
  end;
  low32Dem := XtLow32Demand;
  XtLow32Demand := False;
  narrow := 0;
  { A write to StdErr: point the runtime writers at fd 2 for this ONE node
    (PXXOutFd, builtinheap.pas), let the inline syscalls read CurWriteFd, emit
    the node as usual, then restore both. A stdout write never gets here, so its
    code is unchanged. bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    CurWriteFd := 2;
    if FindProc('PXXOutToStdErr') >= 0 then EmitXtensaHelperCall(XtensaHelperProc('PXXOutToStdErr'), 0);
    IREmitNodeXtensa(node);
    if FindProc('PXXOutToStdOut') >= 0 then EmitXtensaHelperCall(XtensaHelperProc('PXXOutToStdOut'), 0);
    CurWriteFd := STDOUT;
    WriteFdWrapped := False;
    Exit;
  end;
  case IRKind[node] of
    IR_CONST_INT:
      { The riscv32 case, on the target that matters most: a float constant's
        IVal is the DOUBLE bit pattern whatever its tk says (defs.inc,
        AN_FLOAT_LIT), so a tySingle const must be NARROWED, not truncated --
        Low32 of a double pattern is the low mantissa half. Measured before the
        fix, `const S1: Single = 0.5` read back as bits 0 (want 1056964608) and
        `-1.5` as 0 (want -1077936128): EVERY Single constant on xtensa was
        zero, in pure Pascal, silently.

        Same shape and same fix as ir_codegen_riscv32.inc, for the same reason:
        both are soft-float ILP32 and carry a single as its own 32 bits in the
        first argument register. x86-64/aarch64 carry a single as double bits
        and never needed it; arm32 loads the whole pattern into d0 and converts
        on the way out; i386 goes through the shared MovRaxImm, which is a full
        64-bit immediate. Three backends spell this path three ways and exactly
        two of them truncated.
        bug-c-the-f-suffix-on-a-float-literal-is-ignored }
      if IntToTypeKind(IRTk[node]) = tySingle then
        EmitLoadConstXtensa(reg_xtensa_a2, DoubleBitsToSingleBits(IRIVal[node]))
      else if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
        EmitLoadConst64Xtensa(IRIVal[node])
      else
        EmitLoadConstXtensa(reg_xtensa_a2, Low32(IRIVal[node]));

    IR_RETADDR:
      begin
        { a0's low 30 bits, the PC's top two (the window increment rides in
          a0's), the way gcc lowers __builtin_return_address(0). The PC comes
          from a call0 to the next 4-aligned offset, a0 saved in a9 around it,
          the same anchor EmitXtensaLongCallSlot uses. }
        xtensa_mov(reg_xtensa_a9, reg_xtensa_a0);
        retAnchor := ((CodeLen + 3 + 3) div 4) * 4;
        xtensa_call0(retAnchor - CodeLen);
        while CodeLen < retAnchor do EmitB(0);
        xtensa_mov(reg_xtensa_a8, reg_xtensa_a0);     { a8 = PC }
        xtensa_mov(reg_xtensa_a0, reg_xtensa_a9);     { a0 restored }
        EmitLoadConstXtensa(reg_xtensa_a2, $3FFFFFFF);
        xtensa_and(reg_xtensa_a9, reg_xtensa_a9, reg_xtensa_a2);
        EmitLoadConstXtensa(reg_xtensa_a2, Int32($C0000000));
        xtensa_and(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a2);
        xtensa_or(reg_xtensa_a2, reg_xtensa_a8, reg_xtensa_a9);
      end;

    IR_CONST_STR:
      begin
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitLoadDataRefXtensa(reg_xtensa_a2, Strs[si].Offset);
      end;

    IR_CONST_DATA:
      { Absolute data address (sentinel-resolvable), see the x86-64 case. }
      EmitLoadDataRefXtensa(reg_xtensa_a2, Integer(IRIVal[node]));

    IR_VMTADDR:
      { a2 = address of class ci's VMT (the identity stored at [instance+0]).
        Offsets are final at codegen, so the data-ref is direct. }
      EmitLoadDataRefXtensa(reg_xtensa_a2, UClsVMTOffset[IRA[node]]);

    IR_LOAD_SYM:
      { A VARIANT in value position yields its slot ADDRESS, not a load: the
        slot is 16 bytes and every consumer (PXXVarBinOp, a variant-to-variant
        store) takes a pointer. Same rule as riscv32/arm32/i386.
        bug-a-xtensa-codegen-has-no-variant-support }
      if Syms[IRA[node]].TypeKind = tyVariant then
        EmitSlotAddrXtensa(reg_xtensa_a2, IRA[node])
      else if Is64BitXtensa(Syms[IRA[node]].TypeKind) or
              ((Syms[IRA[node]].TypeKind = tyRecord) and not Syms[IRA[node]].IsArray and
               (RecSize(SymTR[IRA[node]].RecId) > 4) and
               (RecSize(SymTR[IRA[node]].RecId) <= 8)) then
        { A 5-8 byte record VALUE needs BOTH words. EmitLoadVar64Xtensa is
          type-agnostic (a raw 8-byte load, already by-ref aware), so it serves a
          record exactly as it serves an Int64. Without this the record fell to
          the 1-word EmitLoadVarXtensa below and silently dropped its high 4
          bytes — one of three spots, all counting 4 bytes where the type is 8.
          arm32 had the identical trio (bug-arm32-record-byvalue-over-4-bytes-abi-gap). }
        EmitLoadVar64Xtensa(IRA[node])
      else
        EmitLoadVarXtensa(IRA[node]);

    IR_STORE_SYM:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Whole DYNAMIC-array assignment (`b := a`). Xtensa was the last
            backend without this arm, so the store fell through to the scalar
            path and published the wrong one of IR_LEA's read/write results;
            `Length(b)` then dereferenced garbage and SEGFAULTED. Same gap
            arm32 and riscv32 each had
            (bug-a-arm32-dynamic-array-assignment-has-no-store-arm).

            It was invisible here rather than absent: test_dynarray_whole_assign
            is the program that asserts it, and it did not COMPILE for xtensa
            until IR_SETLEN_DYN landed in this same commit. A missing op hides
            every bug in the programs it stops from compiling.

            Retain the new handle, publish it, release the old one — element
            aware via the symbol's layout descriptor. Must precede the
            tyAnsiString arm: for `array of string` the symbol's TypeKind names
            the ELEMENT and would wrongly claim the array. }
          IREmitNodeXtensa(IRB[node]);                { a2 = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            for this owner; intrinsics (IRA < 0) keep the conservative retain. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
          begin
            procIdx := FindProc('PXXDynArrayIncRef');
            if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
            XtensaPushA2;
            if XtensaABI = XTENSA_ABI_WINDOWED then
              xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
            EmitCallProc(procIdx);
            XtensaPopA2;                              { a2 = new handle again }
          end;
          argBase := XtSpillDepth;
          XtensaPushA2;                               { slot 0 = new handle }
          EmitSlotAddrXtensa(reg_xtensa_a5, si);
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            xtensa_l32i(reg_xtensa_a5, reg_xtensa_a5, 0);   { a5 = &caller_slot }
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_a5, 0);     { a2 = old handle }
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 1));
          xtensa_s32i(reg_xtensa_a3, reg_xtensa_a5, 0);     { publish new }
          EmitLoadDataRefXtensa(reg_xtensa_a3, GetOrAllocSymRTTI(si));
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
            xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);
          end;
          EmitCallProc(procIdx);                      { release(old, desc) }
          XtensaPopA2;                                { a2 = new handle (value) }
          Exit;
        end;
        if TypeIsFrozenString(Syms[si].TypeKind) and not Syms[si].IsArray then
        begin
          { `f := 'hello'` where f is string[N]: xtensa had NO frozen store, so
            the buffer was never written and every later read saw length 0. }
          EmitFrozenStoreXtensa(si, IRB[node]);
          Exit;
        end;
        if Syms[si].TypeKind = tyAnsiString then
        begin
          { `s := s + x`: append in place; the helper does the whole slot update,
            so none of the publish/DecRef below runs. tyString is recognised too
            but stays on the concat path -- it has no runtime wrapper yet. }
          if IRIsSelfStrAppend(si, IRB[node]) and
             ((IntToTypeKind(IRTk[IRB[IRB[node]]]) = tyAnsiString) or
              (IntToTypeKind(IRTk[IRB[IRB[node]]]) = tyChar)) then
          begin
            EmitAnsiStrAppendToSymXtensa(si, IRB[IRB[node]]);
            Exit;
          end;
          { Managed-string assignment: build the new handle in a2, then publish
            into the slot (DecRef old). Mirrors i386/riscv32. }
          EmitStrHandleForStoreXtensa(IRB[node]);
          { Publish: save new, DecRef the old handle in the slot, then store new.
            The slot address can't be held in a8 across the windowed DecRef call
            (call8 rotates a8-a15 out), so recompute it before the store. }
          XtensaPushA2;                                 { save new handle }
          { a2 = old handle from the slot }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            XtLoadFrameWord(reg_xtensa_a2, Syms[si].Offset);  { caller slot addr }
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);  { old handle }
          end
          else
          begin
            XtLoadSlotWord(reg_xtensa_a2, si);  { old handle }
          end;
          EmitStrRefCallXtensa('PXXStrDecRef');            { DecRef(old) }
          XtensaPopA2;                                     { a2 = new handle }
          { recompute slot addr into a8 (no calls follow) and store }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            XtLoadFrameWord(reg_xtensa_a8, Syms[si].Offset);  { caller slot addr }
          end
          else
            EmitSlotAddrXtensa(reg_xtensa_a8, si);          { slot addr }
          xtensa_s32i(reg_xtensa_a2, reg_xtensa_a8, 0);     { slot := new }
          Exit;
        end;
        { Float destination: coerce the RHS to the slot's float width before the
          store. Must precede the Is64Bit branch (a Double slot is Is64Bit but a
          non-double RHS needs conversion, not a raw 64-bit move). }
        if IsFloatXtensa(Syms[IRA[node]].TypeKind) then
        begin
          EmitFloatOperandXtensa(IRB[node], Syms[IRA[node]].TypeKind);
          if Syms[IRA[node]].TypeKind = tyDouble then
            EmitStoreVar64Xtensa(IRA[node])
          else
            EmitStoreVarXtensa(IRA[node]);
          Exit;
        end;
        { C float->int: a float RHS into an INTEGER slot truncates (C11 6.3.1.4)
          through the softfloat __pxx_d2i64, widening a single first -- the
          conversion the C frontend leaves to the store, as x86-64/i386/aarch64/
          arm32/riscv32 do it. xtensa stored the raw bits: `int x = 99.0` was 0,
          `int w = floatvar` 1120141312, and every double passed to an int
          parameter (the arg goes through a store to an int temp) likewise
          (c-testsuite 00175 on esp32s3). }
        if CProgramMode and (not IsFloatXtensa(Syms[IRA[node]].TypeKind)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitFloatOperandXtensa(IRB[node], tyDouble);         { a2:a3 = double }
          EmitFloatUnaryCallXtensa('__pxx_d2i64', True, True); { a2:a3 = int64 }
          if Is64BitXtensa(Syms[IRA[node]].TypeKind) then
            EmitStoreVar64Xtensa(IRA[node])
          else
            EmitStoreVarXtensa(IRA[node]);
          Exit;
        end;
        if Is64BitXtensa(Syms[IRA[node]].TypeKind) then
        begin
          EmitNode64Xtensa(IRB[node]);
          EmitStoreVar64Xtensa(IRA[node]);
        end
        else
        begin
          { a store to an integer of at most 4 bytes keeps only a2 }
          XtLow32Demand := TypeIsMachineInt(Syms[IRA[node]].TypeKind) and
                           (not Syms[IRA[node]].IsArray) and
                           (TypeSlotSize(Syms[IRA[node]].TypeKind) <= 4);
          IREmitNodeXtensa(IRB[node]);
          { {$Q+}: a Q-tagged binop feeding a NARROWER slot wraps at THIS store,
            which is why there is no checked-add arm in the binop emitter and why
            xtensa wrapped silently before this. Pascal widens Q+ arithmetic to
            Int64 in the frontend, so `Integer + Integer` arrives here as the
            a2(lo):a3(hi) pair and the 4/2/1-byte destination truncates it --
            MEASURED, not assumed: a canary Error() planted in a 32-bit checked
            add was never reached by any {$Q+} program.

            Re-extend to the destination width and trap when it differs from the
            full value. ILP32 leg of the x86-64 narrow-store check, same shape as
            riscv32's. bug-a-xtensa-has-no-q-plus-overflow-check-emitter-so-it-wraps-silently }
          if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
             (IRIVal[IRB[node]] = 1) and
             TypeIsOrdinal(Syms[IRA[node]].TypeKind) and
             (not Syms[IRA[node]].IsArray) and
             (TypeSlotSize(Syms[IRA[node]].TypeKind) < 8) and
             (Is64BitXtensa(IntToTypeKind(IRTk[IRB[node]])) or
              (TypeSlotSize(Syms[IRA[node]].TypeKind) < 4)) then
          begin
            { a4 = the value as the destination width would keep it }
            if TypeSlotSize(Syms[IRA[node]].TypeKind) >= 4 then
              xtensa_mov(reg_xtensa_a4, reg_xtensa_a2)
            else
            begin
              xtensa_movi(reg_xtensa_a9,
                          (4 - TypeSlotSize(Syms[IRA[node]].TypeKind)) * 8);
              xtensa_ssl(reg_xtensa_a9);
              xtensa_sll(reg_xtensa_a4, reg_xtensa_a2);
              xtensa_ssr(reg_xtensa_a9);
              if TypeSigned(Syms[IRA[node]].TypeKind) then
                xtensa_sra(reg_xtensa_a4, reg_xtensa_a4)
              else
                xtensa_srl(reg_xtensa_a4, reg_xtensa_a4);
            end;
            xtensa_xor(reg_xtensa_a4, reg_xtensa_a4, reg_xtensa_a2);   { lo diff }
            if Is64BitXtensa(IntToTypeKind(IRTk[IRB[node]])) then
            begin
              { the high word the destination's sign rule implies }
              if TypeSigned(Syms[IRA[node]].TypeKind) then
              begin
                xtensa_movi(reg_xtensa_a9, 31);
                xtensa_ssr(reg_xtensa_a9);
                xtensa_sra(reg_xtensa_a5, reg_xtensa_a2);    { sign fill of lo }
              end
              else
                xtensa_movi(reg_xtensa_a5, 0);               { must be zero }
              xtensa_xor(reg_xtensa_a5, reg_xtensa_a5, reg_xtensa_a3);
              xtensa_or(reg_xtensa_a4, reg_xtensa_a4, reg_xtensa_a5);
            end;
            xtensa_movi(reg_xtensa_a9, 0);
            EmitOvfTrapXtensa(1, reg_xtensa_a4, reg_xtensa_a9);   { beq => ok }
          end;
          EmitStoreVarXtensa(IRA[node]);
        end;
      end;

    IR_LEA:
      begin
        si := IRA[node];
        { Every arm below that reads the slot's word does it through
          XtLoadSlotWord (one l32i off a7 for a frame slot in reach); the
          address itself is only formed by the final arm, when nothing is
          loaded from it. riscv32's 0464cc9378. }
        { Slot holds a heap data pointer (handle) that must be loaded in a
          read/index position: a local dynamic array, or an open-array value
          param (the caller passed the handle). SetLength keeps the slot address.
          (No COW / by-ref open arrays yet.) }
        if (Syms[si].IsArray and (Syms[si].ArrLen = -1)) or
           ((Syms[si].Kind = skParam) and Syms[si].IsArray and not Syms[si].IsRef) then
        begin
          XtLoadSlotWord(reg_xtensa_a2, si);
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
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
        end
        { Scalar managed string: read position loads the handle; write position
          keeps the slot address for the store to publish a new handle. }
        { abi-divergence: this arm depends on InLValueWrite, and
          ABIParamSlotHoldsValueAddr takes only a symIdx -- the oracle cannot
          see lvalue-write context, so this question is genuinely outside the
          table rather than a ninth copy of it. The oracle IS consulted, as the
          final arm of this same chain. Reviewed 2026-08-31,
          bug-a-the-abi-oracle-invariant-is-enforced-by-a-grep-that-cannot-fire. }
        else if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray and
                not InLValueWrite and
                not ((Syms[si].Kind = skParam) and Syms[si].IsRef) then
          XtLoadSlotWord(reg_xtensa_a2, si)
        { Scalar var/out param: the slot holds the forwarded caller address, so its
          lvalue address is [slot], not &slot. Without this deref, forwarding a
          `var` param into another routine's `var` param (or `@op`) yields the
          local slot and the inner write never reaches the caller
          (feature-riscv32-var-param-forwarding, same defect on xtensa). The 64-bit
          slot-addr emitter + load/store paths already deref; this aligns IR_LEA's
          scalar path. Arrays/strings keep their handling above. }
        { THE SHARED CATCH-ALL: a param whose slot holds the ADDRESS of the
          value rather than the value — by-ref anything, a by-ref fixed array,
          a frozen-string param, a by-value Variant (the slot points at the
          caller's 16-byte temp, bug-pascal-byvalue-variant-param).

          `ABIParamSlotHoldsValueAddr` lives in abi.inc precisely so the six
          backends answer this identically, and it was used by x86-64, i386,
          aarch64, arm32 and riscv32 — FIVE of six. Xtensa open-coded only the
          by-value-Variant row of it, so a by-ref ANSISTRING param was left one
          deref short: `Length(var s)` returned a live heap address rendered as
          a decimal number (`varlen=545267744` against the oracle's `5`), and
          `s[1]` indexed through the parameter slot itself.

          The open-coded row is deleted rather than kept beside the call: the
          predicate subsumes it (tyVariant is one of its clauses), and a
          hand-written copy of one row of a shared predicate is exactly what
          makes the missing rows invisible. }
        else if ABIParamSlotHoldsValueAddr(si) then
          XtLoadSlotWord(reg_xtensa_a2, si)
        else
          EmitSlotAddrXtensa(reg_xtensa_a2, si);
      end;

    IR_SLOTADDR:
      EmitSlotAddrXtensa(reg_xtensa_a2, IRA[node]);   { always the slot address }

    IR_FIELD:
      begin
        EmitLow32Xtensa(IRA[node]);
        if Integer(IRIVal[node]) <> 0 then
        begin
          EmitLoadConstXtensa(reg_xtensa_a3, Integer(IRIVal[node]));
          xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end;
      end;

    IR_INDEX:
      begin
        left := IRA[node];
        right := IRB[node];
        lo := IRC[node];
        elemSize := Integer(IRIVal[node]);

        EmitLow32Xtensa(left);               { base: handle (read) / slot addr (write) }
        { Managed-string index. THREE base shapes reach here and xtensa handled
          only the write half of one of them:

            a SCALAR managed string   (IR_LEA)  — read: IR_LEA already loaded
              the handle, nothing to do; write: the slot address, needs COW.
            a BY-REF managed param    (IR_LEA, skParam+IsRef) — IR_LEA stops at
              the caller's SLOT ADDRESS (ABIParamSlotHoldsValueAddr supplies
              that deref), so a READ index is still one deref short of the
              handle: `d[1]` on a `var d: AnsiString` read the wrong byte
              (32 where the oracle says 65) while Length(d) and WriteLn(d) were
              both correct — which is what made it look like an index bug rather
              than a base bug.
            a FIELD or ELEMENT        (IR_FIELD / IR_INDEX, stride 1 or 2) —
              `r.f[1]`, `a[i][1]`. The base is the field's SLOT ADDRESS. Read
              gave the wrong byte; WRITE was worse: neither the COW call nor the
              deref ran, so the character store landed in the HANDLE SLOT
              itself and the string read back EMPTY.

          riscv32 has all three (bug-a-riscv32-setlength-on-string-array-element-
          loses-length); arm32 has all three; xtensa had the first one's write
          arm alone. Ported verbatim rather than re-derived. }
        if IRIndexNeedsStrCOW(left, elemSize) then
        begin
          if InLValueWrite then
          begin
            { clone-if-shared: PXXStrUnique takes the SLOT ADDRESS and returns a
              writable handle, so it serves the scalar and the field/element
              base identically. }
            procIdx := FindProc('PXXStrUnique');
            if procIdx < 0 then Error('compiler error: PXXStrUnique not found');
            if XtensaABI = XTENSA_ABI_WINDOWED then
            begin
              xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
              EmitCallProc(procIdx);
              xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);   { a2 = unique handle }
            end
            else
              EmitCallProc(procIdx);                       { a2 = unique handle }
          end
          else if (IRKind[left] = IR_LEA) and (Syms[IRA[left]].Kind = skParam) and
                  Syms[IRA[left]].IsRef then
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0)   { &handle -> handle }
          else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);  { slot -> handle }
        end;
        { A constant index is a byte offset known now: add it to the base and
          skip the spill, the index load and the scaling (riscv32's
          af239c24d7). Within Int32 only; anything wider takes the general
          path, which computes the same wrapped address. }
        if (IRKind[right] = IR_CONST_INT) and
           (IRIVal[right] >= -1000000) and (IRIVal[right] <= 1000000) and
           (lo >= -1000000) and (lo <= 1000000) and
           (elemSize >= 0) and (elemSize <= 1000000) and
           ((IRIVal[right] - lo) * elemSize >= -2147483647) and
           ((IRIVal[right] - lo) * elemSize <= 2147483647) then
        begin
          imm := Integer((IRIVal[right] - lo) * elemSize);
          if (imm >= -128) and (imm <= 127) then
          begin
            if imm <> 0 then xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, imm);
          end
          else
          begin
            EmitLoadConstXtensa(reg_xtensa_a3, imm);
            xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end;
          Exit;
        end;
        { A 4-byte frame-local index (windowed, in l32i reach) loads straight
          into a3 after the base: no spill of the base around it (riscv32's
          af239c24d7). }
        if (IRKind[right] = IR_LOAD_SYM) and (Syms[IRA[right]].Kind <> skGlobal) and
           not ((Syms[IRA[right]].Kind = skParam) and Syms[IRA[right]].IsRef) and
           (not Syms[IRA[right]].IsArray) and
           TypeIsMachineInt(Syms[IRA[right]].TypeKind) and
           (TypeSlotSize(Syms[IRA[right]].TypeKind) = 4) and
           XtFrameDirect(Syms[IRA[right]].Offset, 4, imm) and
           (lo >= -2048) and (lo <= 2047) then
        begin
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_a7, imm);
          if lo <> 0 then
          begin
            if (lo >= -127) and (lo <= 128) then
              xtensa_addi(reg_xtensa_a3, reg_xtensa_a3, -lo)
            else
            begin
              xtensa_movi(reg_xtensa_a4, lo);
              xtensa_sub(reg_xtensa_a3, reg_xtensa_a3, reg_xtensa_a4);
            end;
          end;
          if elemSize = 1 then
            xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
          else if (elemSize = 2) or (elemSize = 4) or (elemSize = 8) then
            xtensa_addx(elemSize, reg_xtensa_a2, reg_xtensa_a3, reg_xtensa_a2)
          else
          begin
            EmitLoadConstXtensa(reg_xtensa_a4, elemSize);
            xtensa_mull(reg_xtensa_a3, reg_xtensa_a3, reg_xtensa_a4);
            xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end;
          Exit;
        end;
        XtensaPushA2;

        { The INDEX expression is a READ even when the whole IR_INDEX is a write
          target (`b[Length(b)] := c`): left set, IR_LEA(b) inside the index
          kept the slot address and Length read garbage — the store landed
          wild. Same reset x86-64 has always done (b355). }
        savedLVW := InLValueWrite;
        InLValueWrite := False;
        EmitLow32Xtensa(right);
        InLValueWrite := savedLVW;
        if lo <> 0 then
        begin
          EmitLoadConstXtensa(reg_xtensa_a3, lo);
          xtensa_sub(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end;

        if (elemSize = 2) or (elemSize = 4) or (elemSize = 8) then
        begin
          { scale and add the base in one ADDX2/4/8 }
          XtensaPopA3;
          xtensa_addx(elemSize, reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end
        else
        begin
          if elemSize <> 1 then
          begin
            EmitLoadConstXtensa(reg_xtensa_a3, elemSize);
            xtensa_mull(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end;
          XtensaPopA3;
          xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end;
      end;

    IR_LOAD_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        { a field at a constant offset: the offset rides in the load }
        if (tk <> tyRecord) and
           ((((sz = 1) or (sz = 2) or (sz = 4)) and not ((sz = 8) and Is64BitXtensa(tk))) or
            ((sz = 8) and Is64BitXtensa(tk))) and
           XtFieldOffFits(IRA[node], sz, imm) then
        begin
          EmitLow32Xtensa(IRA[IRA[node]]);            { the field's base }
          if sz = 8 then
          begin
            xtensa_l32i(reg_xtensa_a3, reg_xtensa_a2, imm + 4);   { hi first }
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, imm);
          end
          else
            EmitSizedLoadOffXtensa(reg_xtensa_a2, reg_xtensa_a2, imm, sz, sgn);
          Exit;
        end;
        EmitLow32Xtensa(IRA[node]);
        if (sz = 8) and Is64BitXtensa(tk) then
        begin
          { 64-bit load through memory (Int64/Double field/element): two words
            into a2:a3. Was a single l32i — the HIGH word stayed whatever a3
            last held (typically the index computation's base address), so a
            64-bit `<> 0` test on a null low word took the dereference branch
            and double-faulted (esp32s3 bare-boot total UART silence). Twin of
            the riscv32 IR_LOAD_MEM fix. Hi first: a2 still holds the address. }
          if XtensaAddrIsRagged(IRA[node]) then
          begin
            EmitUnalignedLoadXtensa(reg_xtensa_a3, reg_xtensa_a2, 4, 4, False);
            EmitUnalignedLoadXtensa(reg_xtensa_a2, reg_xtensa_a2, 0, 4, False);
          end
          else
          begin
            xtensa_l32i(reg_xtensa_a3, reg_xtensa_a2, 4);
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
          end;
        end
        else if tk = tyRecord then
        begin
          { A record VALUE loaded through memory only ever means a <=8-byte
            by-value record: IRLowerCallArg wraps a record-RETURNING call (or
            operator result) in IR_LOAD_MEM, and anything over 8 bytes travels
            by pointer. Load both words -- riscv32 carries this identical arm
            with the identical comment, and xtensa was the last backend without
            it (bug-riscv32-byval-record-param-one-word is the same defect one
            target over).

            This is the arm that made `inner(mk)` -- a record-returning function
            called directly as a by-value argument -- print `7 0` on Call0 and
            `7 6` (a stale register) on windowed, while every OTHER shape of the
            same bug was already fixed: a named variable, a 4-byte record, a
            5-byte record, two records in a row, the 5th and 6th parameter
            positions, and forwarding a record parameter onward all passed. The
            producer node is what differs -- the arg reaching the call-arg loop
            is IR_LOAD_MEM, not IR_LOAD_SYM -- which is why widening IR_LOAD_SYM
            did not cover it and why only varying the SHAPE of the repro found
            it (devdocs/dev/root-cause-over-microfix.md). Hi first: a2 still
            holds the address. }
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_a2, 4);
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
        end
        else if XtensaAddrIsRagged(IRA[node]) then
          EmitUnalignedLoadXtensa(reg_xtensa_a2, reg_xtensa_a2, 0, sz, sgn)
        else
          EmitSizedLoadXtensa(reg_xtensa_a2, reg_xtensa_a2, sz, sgn);
      end;

    IR_STORE_DYN:
      begin
        { ARC-correct whole dyn-array store into a slot ADDRESS (record/class
          field or nested sub-array). Ported from riscv32, which ported it from
          x86-64. NOTE ON THIS COMMENT'S OWN HISTORY: for a while it said xtensa
          "was the last backend still taking the bare IR_STORE_MEM handle share
          here" while ir.inc was still refusing to EMIT the op for xtensa -- so
          this arm was dead code and the non-retaining share was what actually
          ran. A comment written beside a change describes the intention; the
          guard that decides whether it is true lived in another file.

          That is not a missing optimisation, it is a use-after-free waiting for
          a second owner to go away:

              var m: array of array of Integer; r: array of Integer;
              SetLength(r, 3); r[0] := 7;
              SetLength(m, 2);
              m[0] := r;              { shares r's block WITHOUT retaining }
              SetLength(m, 3, 5);     { releases row 0 -> frees r's block }

          It is also the arm that gates the dyn-array row of xtensa's scope-exit
          release (EmitManagedLocalCleanupForTarget in ir_codegen.inc): releasing
          a local is only safe once EVERY store that publishes a handle retains.
          bug-a-xtensa-scope-exit-releases-one-of-seven-managed-kinds

          Retain the new handle (unless it is a fresh user-function result
          already carrying the +1), publish it into the slot, then element-aware
          release the old one through the node-derived descriptor. }
        IREmitNodeXtensa(IRB[node]);              { a2 = new handle }
        if not IRNodeOwnsFreshCallResult(IRB[node]) then
        begin
          procIdx := FindProc('PXXDynArrayIncRef');
          if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
          XtensaPushA2;
          if XtensaABI = XTENSA_ABI_WINDOWED then
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
          EmitCallProc(procIdx);
          XtensaPopA2;                            { a2 = new handle again }
        end;
        argBase := XtSpillDepth;
        XtensaPushA2;                             { slot 0 = new handle }
        IREmitNodeXtensa(IRA[node]);              { a2 = slot address }
        xtensa_mov(reg_xtensa_a5, reg_xtensa_a2);         { a5 = slot }
        xtensa_l32i(reg_xtensa_a2, reg_xtensa_a5, 0);     { a2 = old handle }
        xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 1));
        xtensa_s32i(reg_xtensa_a3, reg_xtensa_a5, 0);     { publish new }
        EmitLoadDataRefXtensa(reg_xtensa_a3, GetOrAllocNodeDynDesc(node));
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
          xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);
        end;
        EmitCallProc(procIdx);                    { release(old, desc) — nil-safe }
        XtensaPopA2;                              { a2 = new handle (the value) }
      end;

    IR_STORE_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        sz := TypeSlotSize(tk);
        { THE TYPED STORES. IR_STORE_SYM has dispatched on the destination TYPE
          since managed strings landed; IR_STORE_MEM — the same store reached
          through an ADDRESS (a record field, an array element, a deref) — had
          none of it and fell straight through to a raw sized store. So the
          three type classes that need more than a word copy were all silently
          wrong through an aggregate, and each failed differently:

            r.f := 'lit'   (managed)  the rodata ADDRESS landed in the field;
                                      Length read [addr-8] = 1936482630
            r.g := 'lit'   (frozen)   the source address landed in the buffer
                                      where [len][chars] belongs
            r.d := i       (float)    the integer bits landed in a Double field
                                      — SIGBUS on the next read

          Every other backend has all three. riscv32 has them adjacent in this
          same node, which is how all three were found by one probe.
          bug-a-xtensa-cannot-read-a-managed-string-out-of-a-record-field-or-array-element }
        if tk = tyAnsiString then
        begin
          { Managed store through an address: build the new handle (with its +1),
            publish it into the slot, then DecRef whatever was there.
            Publish-before-DecRef, so `r.f := r.f` cannot free the live value. }
          EmitStrHandleForStoreXtensa(IRB[node]);
          XtensaPushA2;                              { new handle }
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeXtensa(IRA[node]);               { a2 = slot address }
          InLValueWrite := savedLVW;
          XtensaPopA3;                               { a3 = new handle }
          xtensa_l32i(reg_xtensa_a4, reg_xtensa_a2, 0);   { a4 = old handle }
          xtensa_s32i(reg_xtensa_a3, reg_xtensa_a2, 0);   { [slot] := new }
          xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);       { a2 = old }
          EmitStrRefCallXtensa('PXXStrDecRef');
          Exit;
        end;
        if TypeIsFrozenString(tk) then
        begin
          { Frozen `string[N]` store through an address: copy [len][chars] with
            the length clamped to the destination capacity, which the IR carries
            as the node's ival. Same core as the slot-addressed store.

            The GUARD is TypeIsFrozenString and not `tk = tyString`, because a
            tyShortString destination is a frozen string too and would otherwise
            fall past this arm into the scalar store below — which drops the
            source ADDRESS into the slot. Widening it is a no-op for the kinds
            that reached here before, since tyString satisfies it. }
          IREmitNodeXtensa(IRB[node]);               { a2 = source }
          XtensaPushA2;
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeXtensa(IRA[node]);               { a2 = dest buffer }
          InLValueWrite := savedLVW;
          xtensa_mov(reg_xtensa_a4, reg_xtensa_a2);  { a4 = dst }
          XtensaPopA3;
          xtensa_mov(reg_xtensa_a5, reg_xtensa_a3);  { a5 = src }
          { The DESTINATION is reached through an address expression, so its
            width is only knowable by walking that address back to its symbol —
            IRFrozenKindOfAddr, which is exactly the question, and which answers
            the wide tyString when it cannot tell (the recoverable direction). }
          EmitFrozenCopyXtensa(IRStrTkOf(IRB[node]),
                               IRFrozenKindOfAddr(IRA[node]),
                               Integer(IRIVal[node]));
          Exit;
        end;
        if IsFloatXtensa(tk) then
        begin
          { Coerce the RHS to the destination's float width before storing. Must
            precede the Is64Bit branch: a Double destination IS 64-bit, but an
            integer RHS needs int->double conversion, not a raw bit copy. }
          EmitFloatOperandXtensa(IRB[node], tk);
          if tk = tyDouble then
          begin
            XtensaPush64;
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            IREmitNodeXtensa(IRA[node]);             { a2 = dest addr }
            InLValueWrite := savedLVW;
            XtensaPop64ToA4A5;                       { a4:a5 = lo:hi }
            { the same ragged-address test the integer arms make; a Double field
              of a packed record is exactly as misaligned as an Int64 one, and
              this arm runs BEFORE the Is64Bit branch so it does not inherit it }
            if XtensaAddrIsRagged(IRA[node]) then
            begin
              EmitUnalignedStoreXtensa(reg_xtensa_a4, reg_xtensa_a2, 0, 4);
              EmitUnalignedStoreXtensa(reg_xtensa_a5, reg_xtensa_a2, 4, 4);
            end
            else
            begin
              xtensa_s32i(reg_xtensa_a4, reg_xtensa_a2, 0);
              xtensa_s32i(reg_xtensa_a5, reg_xtensa_a2, 4);
            end;
          end
          else
          begin
            XtensaPushA2;
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            IREmitNodeXtensa(IRA[node]);             { a2 = dest addr }
            InLValueWrite := savedLVW;
            XtensaPopA3;
            if XtensaAddrIsRagged(IRA[node]) then
              EmitUnalignedStoreXtensa(reg_xtensa_a3, reg_xtensa_a2, 0, 4)
            else
              xtensa_s32i(reg_xtensa_a3, reg_xtensa_a2, 0);
          end;
          Exit;
        end;
        { C float->int into an integer field/element: the IR_STORE_SYM rule
          above, for the memory form. }
        if CProgramMode and (not IsFloatXtensa(tk)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitFloatOperandXtensa(IRB[node], tyDouble);
          EmitFloatUnaryCallXtensa('__pxx_d2i64', True, True); { a2:a3 = int64 }
          if (sz = 8) and Is64BitXtensa(tk) then
          begin
            XtensaPush64;
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            IREmitNodeXtensa(IRA[node]);
            InLValueWrite := savedLVW;
            XtensaPop64ToA4A5;
            if XtensaAddrIsRagged(IRA[node]) then
            begin
              EmitUnalignedStoreXtensa(reg_xtensa_a4, reg_xtensa_a2, 0, 4);
              EmitUnalignedStoreXtensa(reg_xtensa_a5, reg_xtensa_a2, 4, 4);
            end
            else
            begin
              xtensa_s32i(reg_xtensa_a4, reg_xtensa_a2, 0);
              xtensa_s32i(reg_xtensa_a5, reg_xtensa_a2, 4);
            end;
          end
          else
          begin
            XtensaPushA2;
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            IREmitNodeXtensa(IRA[node]);
            InLValueWrite := savedLVW;
            XtensaPopA3;
            if XtensaAddrIsRagged(IRA[node]) then
              EmitUnalignedStoreXtensa(reg_xtensa_a3, reg_xtensa_a2, 0, sz)
            else
              EmitSizedStoreXtensa(reg_xtensa_a3, reg_xtensa_a2, sz);
          end;
          Exit;
        end;
        if (sz = 8) and Is64BitXtensa(tk) then
        begin
          { 64-bit store through memory: spill both value words across the
            address evaluation, then store the pair. Was single-word — the
            high word of an Int64/Double field/element store was dropped.
            Twin of the riscv32 IR_STORE_MEM fix. }
          EmitNode64Xtensa(IRB[node]);              { a2:a3 = value }
          XtensaPush64;
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          EmitLow32Xtensa(IRA[node]);              { a2 = dest addr }
          InLValueWrite := savedLVW;
          XtensaPop64ToA4A5;                        { a4:a5 = value lo:hi }
          if XtensaAddrIsRagged(IRA[node]) then
          begin
            EmitUnalignedStoreXtensa(reg_xtensa_a4, reg_xtensa_a2, 0, 4);
            EmitUnalignedStoreXtensa(reg_xtensa_a5, reg_xtensa_a2, 4, 4);
          end
          else
          begin
            xtensa_s32i(reg_xtensa_a4, reg_xtensa_a2, 0);
            xtensa_s32i(reg_xtensa_a5, reg_xtensa_a2, 4);
          end;
        end
        else
        begin
          { the value is stored in at most 4 bytes (the 64-bit arm above took
            the rest, floats left earlier), so only its low word is kept }
          { A small integer constant has no side effects, so it can be loaded
            AFTER the address straight into a3: no push and pop of the value
            (riscv32's af239c24d7, constant half -- the frame-local half needs
            a whitelist of addresses that run nothing and is not ported). }
          if (IRKind[IRB[node]] = IR_CONST_INT) and
             (IRIVal[IRB[node]] >= -2048) and (IRIVal[IRB[node]] <= 2047) and
             ((sz = 1) or (sz = 2) or (sz = 4)) and
             not XtensaAddrIsRagged(IRA[node]) then
          begin
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            if XtFieldOffFits(IRA[node], sz, imm) then
              EmitLow32Xtensa(IRA[IRA[node]])
            else
            begin
              EmitLow32Xtensa(IRA[node]);
              imm := 0;
            end;
            InLValueWrite := savedLVW;
            xtensa_movi(reg_xtensa_a3, Integer(IRIVal[IRB[node]]));
            EmitSizedStoreOffXtensa(reg_xtensa_a3, reg_xtensa_a2, imm, sz);
            Exit;
          end;
          EmitLow32Xtensa(IRB[node]);
          XtensaPushA2;
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          if ((sz = 1) or (sz = 2) or (sz = 4)) and XtFieldOffFits(IRA[node], sz, imm) then
          begin
            { a field at a constant offset: the offset rides in the store }
            EmitLow32Xtensa(IRA[IRA[node]]);
            InLValueWrite := savedLVW;
            XtensaPopA3;
            EmitSizedStoreOffXtensa(reg_xtensa_a3, reg_xtensa_a2, imm, sz);
            Exit;
          end;
          EmitLow32Xtensa(IRA[node]);
          InLValueWrite := savedLVW;
          XtensaPopA3;
          if XtensaAddrIsRagged(IRA[node]) then
            EmitUnalignedStoreXtensa(reg_xtensa_a3, reg_xtensa_a2, 0, sz)
          else
            EmitSizedStoreXtensa(reg_xtensa_a3, reg_xtensa_a2, sz);
        end;
      end;

    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IRC[node];

        { a 32-bit result that is its operand's own low word (a cast to a
          32-bit type, a mask with $FFFFFFFF): just the operand }
        if (TypeSlotSize(IntToTypeKind(IRTk[node])) = 4) and
           TypeIsMachineInt(IntToTypeKind(IRTk[node])) and (XtSameLow32(node) >= 0) then
        begin
          EmitLow32Xtensa(XtSameLow32(node));
          Exit;
        end;

        if (IntToTypeKind(IRTk[node]) = tyAnsiString) and (op = Ord(tkPlus)) then
        begin
          { Managed-string concat -> PXXStrConcat(lenA, srcA, srcB, lenB). Operand
            len/src into a4=lenA,a5=srcA,a6=srcB,a7=lenB (a2-a7 survive call8). }
          r4 := XtensaMarshalReg4;
          argBase := XtSpillDepth;
          IREmitNodeXtensa(left);  XtensaPushA2;       { lhs @ argBase }
          IREmitNodeXtensa(right); XtensaPushA2;       { rhs @ argBase+4 }
          { rhs -> srcB(a6)/lenB(a7) }
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
          if IntToTypeKind(IRTk[right]) = tyAnsiString then
          begin
            xtensa_mov(reg_xtensa_a6, reg_xtensa_a8);
            EmitAsmXtensa(['movi ' + XtRegName(r4) + ', 0', 'movi a9, 0',
                           'beq a8, a9, .cb', 'addi a9, a8, -8',
                           'l32i ' + XtRegName(r4) + ', a9, 0', '.cb:']);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[right])) then
          begin
            EmitLoadStrLenXtensa(r4, reg_xtensa_a8, IRStrTkOf(right));
            EmitLeaStrDataXtensa(reg_xtensa_a6, reg_xtensa_a8, IRStrTkOf(right));
          end
          else
          begin
            xtensa_addi(reg_xtensa_a6, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
            EmitLoadConstXtensa(r4, 1);
          end;
          { lhs -> srcA(a5)/lenA(a4) }
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
          if IntToTypeKind(IRTk[left]) = tyAnsiString then
          begin
            xtensa_mov(reg_xtensa_a5, reg_xtensa_a8);
            EmitAsmXtensa(['movi a4, 0', 'movi a9, 0', 'beq a8, a9, .ca',
                           'addi a9, a8, -8', 'l32i a4, a9, 0', '.ca:']);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[left])) then
          begin
            { len and chars at the OPERAND's own prefix width — the guard above
              only says "frozen", and every frozen kind is tagged tyString in
              the IR, so the width has to come from IRStrTkOf. }
            EmitLoadStrLenXtensa(reg_xtensa_a4, reg_xtensa_a8, IRStrTkOf(left));
            EmitLeaStrDataXtensa(reg_xtensa_a5, reg_xtensa_a8, IRStrTkOf(left));
          end
          else
          begin
            xtensa_addi(reg_xtensa_a5, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
            EmitLoadConstXtensa(reg_xtensa_a4, 1);
          end;
          procIdx := FindProc('PXXStrConcat');
          if procIdx < 0 then Error('compiler error: PXXStrConcat not found');
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a4);
            xtensa_mov(reg_xtensa_a11, reg_xtensa_a5);
            xtensa_mov(reg_xtensa_a12, reg_xtensa_a6);
            xtensa_mov(reg_xtensa_a13, r4);
            EmitCallProc(procIdx);
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
          end
          else
          begin
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);   { a2=lenA }
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a5);   { a3=srcA }
            xtensa_mov(reg_xtensa_a4, reg_xtensa_a6);   { a4=srcB }
            xtensa_mov(reg_xtensa_a5, r4);              { a5=lenB }
            EmitCallProc(procIdx);                           { result a2 }
          end;
          { Release fresh tyAnsiString concat operands, asking the ONE predicate
            (IRNodeOwnsManagedStr) exactly as riscv32 does. This tested
            `IRKind = IR_BINOP` alone until 2026-09-01, which is a narrower copy
            missing IR_CALL, IR_VIRTUAL_CALL and IR_CALL_IND -- so `F(i) + F(i)`
            never released either operand and leaked two handles per evaluation.
            MEASURED with -dPXX_ALLOC_CENSUS, 4000 iterations, same binary shape
            on both targets: riscv32 allocs=10975 frees=10973 live=2, xtensa
            allocs=10975 frees=3657 live=7318.

            This is bug-a-a-string-function-result-in-a-concat-leaks-on-every-
            cross-target, which fixed "the four cross backends" and never listed
            xtensa -- the seventh backend that a grep for the common spelling
            does not return. }
          XtensaPushA2;                                 { slot 2 = result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 3));
            EmitStrRefCallXtensa('PXXStrDecRef');
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 3));
            EmitStrRefCallXtensa('PXXStrDecRef');
          end;
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 2, 3));   { result }
          XtensaDropSlots(argBase, 3);
          Exit;
        end;

        if (((op = Ord(tkEq)) or (op = Ord(tkNeq)) or
             (op = Ord(tkLt)) or (op = Ord(tkLe)) or
             (op = Ord(tkGt)) or (op = Ord(tkGe))) and
            ((IntToTypeKind(IRTk[left]) = tyAnsiString) or (IntToTypeKind(IRTk[right]) = tyAnsiString) or
             TypeIsFrozenString(IntToTypeKind(IRTk[left])) or TypeIsFrozenString(IntToTypeKind(IRTk[right])))) then
        begin
          { Managed-string compare. ONE arm for both equality and ordering,
            differing only in callee and result tail -- not two arms, because
            the ordered form was MISSING here and the whole bug is that a
            second path is the one nobody visits. `<` fell through to the
            integer compare below and compared the two heap HANDLES, so
            'zzz' < 'aaa' answered by allocation order. PXXStrCmp3's own header
            said "the FOUR cross backends had no ordered-string arm at all";
            there were five, and that miscount is why xtensa was never visited.
            The count is now gone from that header rather than corrected.

            Operand decompose (mirrors concat): handle -> len [h-8] (0 if nil)
            + src h; frozen tyString -> len [buf] + src buf+8; char -> len 1 +
            src &slot. Builds a4=lenA, a5=srcA, a6=lenB, a7=srcB (a2-a7 survive
            call8).

            ONE guard for all six operators, and the two-guard version it
            replaces is the bug this arm was written to fix, committed a second
            time inside the fix. The ordered guard accepted a FROZEN string on
            either side; the equality guard did not, above a comment asserting
            "frozen equality already works". It does not. Both sides frozen —
            `b: string[4]` against a literal — fell through to the INTEGER
            compare below and compared the two buffer ADDRESSES, so `b =
            'BBBB'` was false while `b` printed BBBB and Length(b) was 4.

            The false claim is not carelessness, it is a measurement that
            passes for the wrong reason: `'BBBB' = 'BBBB'` really does answer
            true, because two identical literals INTERN TO ONE ADDRESS, so
            address equality and string equality agree. Check frozen equality
            with two literals and it works; check it with a variable and it
            never did. Measured both ways here before this was written.

            riscv32 already carried the fix, with the same root cause in its own
            comment: "Was gated on tyAnsiString only, so frozen = frozen (e.g.
            ParamStr(1) = '--selftest') compared ADDRESSES." Sixth backend
            skipped while its siblings were visited, again — the same shape as
            PXXStrCmp3's own miscount three lines above, which is what makes
            merging the two guards, rather than adding the missing terms beside
            them, the actual fix. Char-vs-string reaches this through the
            tyAnsiString on the other side.

            Slot offsets go through XtensaSlotOff: the hand-written
            `argBase + k` spelling is windowed-only and read a neighbouring
            live slot on Call0, which is why `=` returned a heap handle on the
            default ABI. }
          isOrd := (op = Ord(tkLt)) or (op = Ord(tkLe)) or
                   (op = Ord(tkGt)) or (op = Ord(tkGe));
          r4 := XtensaMarshalReg4;
          argBase := XtSpillDepth;
          IREmitNodeXtensa(left);  XtensaPushA2;       { slot 0 = lhs }
          IREmitNodeXtensa(right); XtensaPushA2;       { slot 1 = rhs }
          { rhs -> lenB(a6)/srcB(a7) }
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
          if IntToTypeKind(IRTk[right]) = tyAnsiString then
          begin
            xtensa_mov(r4, reg_xtensa_a8);
            EmitAsmXtensa(['movi a6, 0', 'movi a9, 0', 'beq a8, a9, .cb',
                           'addi a9, a8, -8', 'l32i a6, a9, 0', '.cb:']);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[right])) then
          begin
            EmitLoadStrLenXtensa(reg_xtensa_a6, reg_xtensa_a8, IRStrTkOf(right));
            EmitLeaStrDataXtensa(r4, reg_xtensa_a8, IRStrTkOf(right));
          end
          else
          begin
            xtensa_addi(r4, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
            EmitLoadConstXtensa(reg_xtensa_a6, 1);
          end;
          { lhs -> lenA(a4)/srcA(a5) }
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
          if IntToTypeKind(IRTk[left]) = tyAnsiString then
          begin
            xtensa_mov(reg_xtensa_a5, reg_xtensa_a8);
            EmitAsmXtensa(['movi a4, 0', 'movi a9, 0', 'beq a8, a9, .ca',
                           'addi a9, a8, -8', 'l32i a4, a9, 0', '.ca:']);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[left])) then
          begin
            { len and chars at the OPERAND's own prefix width — the guard above
              only says "frozen", and every frozen kind is tagged tyString in
              the IR, so the width has to come from IRStrTkOf. }
            EmitLoadStrLenXtensa(reg_xtensa_a4, reg_xtensa_a8, IRStrTkOf(left));
            EmitLeaStrDataXtensa(reg_xtensa_a5, reg_xtensa_a8, IRStrTkOf(left));
          end
          else
          begin
            xtensa_addi(reg_xtensa_a5, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
            EmitLoadConstXtensa(reg_xtensa_a4, 1);
          end;
          if isOrd then procIdx := FindProc('PXXStrCmp3')
          else procIdx := FindProc('PXXStrEq');
          if procIdx < 0 then
          begin
            if isOrd then Error('compiler error: PXXStrCmp3 not found')
            else Error('compiler error: PXXStrEq not found');
          end;
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a4);
            xtensa_mov(reg_xtensa_a11, reg_xtensa_a5);
            xtensa_mov(reg_xtensa_a12, reg_xtensa_a6);
            xtensa_mov(reg_xtensa_a13, r4);
            EmitCallProc(procIdx);
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
          end
          else
          begin
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);   { a2=lenA }
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a5);   { a3=srcA }
            xtensa_mov(reg_xtensa_a4, reg_xtensa_a6);   { a4=lenB }
            xtensa_mov(reg_xtensa_a5, r4);              { a5=srcB }
            EmitCallProc(procIdx);                           { result a2 }
          end;
          { Release fresh tyAnsiString operands through the ONE predicate,
            IRNodeOwnsManagedStr, as the concat arm above and riscv32's compare
            do. This tested `IRKind = IR_BINOP` -- the concat arm's old narrow
            copy, fixed there on 2026-09-01 and left here -- so `F(4) <> 'soak'`
            never released F's result: xtensa allocs=921 frees=0 over 1000
            compares, every other backend frees=920 (frankh-95, S3 board: 44
            B/iter). }
          XtensaPushA2;                                 { slot 2 = result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 3));
            EmitStrRefCallXtensa('PXXStrDecRef');
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 3));
            EmitStrRefCallXtensa('PXXStrDecRef');
          end;
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 2, 3));  { result }
          XtensaDropSlots(argBase, 3);
          if op = Ord(tkNeq) then
          begin
            xtensa_movi(reg_xtensa_a8, 1);
            xtensa_xor(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a8);
          end
          else if isOrd then
          begin
            { PXXStrCmp3 -> -1/0/1; map to 0/1 against zero in a3, the same
              branch idiom the integer compare tail below uses. }
            xtensa_movi(reg_xtensa_a3, 0);
            if op = Ord(tkLt) then
              EmitAsmXtensa(['movi a4, 1','blt a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
            else if op = Ord(tkGt) then
              EmitAsmXtensa(['movi a4, 1','blt a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
            else if op = Ord(tkLe) then
              EmitAsmXtensa(['movi a4, 1','bge a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
            else
              EmitAsmXtensa(['movi a4, 1','bge a2, a3, .done','movi a4, 0','.done:','mov a2, a4']);
          end;
          Exit;
        end;

        { Float arithmetic/compare via the soft-float kernels. MUST precede the
          64-bit check — Double is Is64Bit (a2:a3 storage shape) but its
          arithmetic is soft-float, not integer. Key off the operands. }
        { IRValueKind on the OPERANDS, not IRTk: an IR_LEA/IR_FIELD/IR_INDEX
          operand is an ADDRESS whose IRTk names the type AT it, so `@V[0]`
          over an array of Double reported tyDouble and sent a pure address
          computation in here -- arriving with `and`, which no soft-float
          kernel implements. See IRValueKind in ir.inc for the measurement. }
        if IsFloatXtensa(IntToTypeKind(IRTk[node])) or
           IsFloatXtensa(IRValueKind(left)) or
           IsFloatXtensa(IRValueKind(right)) then
        begin
          EmitFloatBinopXtensa(node);
          Exit;
        end;

        { 64-bit (Int64/UInt64) ops use the dedicated a2:a3 path. A comparison
          carries a Boolean result tk, so key off the operands too. }
        { `in` is NOT 64-bit arithmetic: its result is Boolean and its right
          operand is a SET ADDRESS. Routing it here on a 64-bit LEFT operand
          reached the 64-bit emitter, which has no tkIn arm and raised
          "64-bit binop operator not yet supported" -- `q in s` with an Int64 q
          failed to COMPILE on all four 32-bit backends. Handled below instead,
          where the element is narrowed safely first.
          bug-a-set-membership-truncates-the-test-value-on-32-bit-backends }
        if low32Dem then narrow := XtNarrowBinop(node);
        if (narrow = 0) and (op <> Ord(tkIn)) and
           (Is64BitXtensa(IntToTypeKind(IRTk[node])) or
            Is64BitXtensa(IntToTypeKind(IRTk[left])) or
            Is64BitXtensa(IntToTypeKind(IRTk[right]))) then
        begin
          EmitBinop64Xtensa(left, right, op,
            not TypeBinop64Unsigned(op, IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])),
            IRIVal[node] = 1);
          Exit;
        end;

        if (op = Ord(tkPlus)) and TypeIsFrozenString(IntToTypeKind(IRTk[node])) then
          Error('target xtensa: frozen tyString concat unsupported; only literal+literal folds (combine nested string literals)');

        { a COMMUTATIVE op with a leaf on the left and a computed right with no
          effects: the right first, then the leaf straight into a3 -- the left
          never goes through the expression stack (`s += i * b`) }
        xtSwap := ((op = Ord(tkPlus)) or (op = Ord(tkStar)) or (op = Ord(tkAnd)) or
                   (op = Ord(tkOr)) or (op = Ord(tkXor))) and
                  XtLeafOperand(left) and not XtLeafOperand(right) and XtNoEffects(right, 8);
        if xtSwap then
        begin
          XtLow32Demand := narrow = 1;
          IREmitNodeXtensa(right);
          EmitLeafXtensa(reg_xtensa_a3, left);
        end
        else
        begin
        XtLow32Demand := narrow = 1;
        IREmitNodeXtensa(left);
        { 64-bit element into `in`: a set holds only 0..255, so any nonzero high
          word -- $FFFFFFFF for a negative included -- is out of range. Saturate
          to 256 and let the EXISTING `bgeu` range test decide it. Before the
          push: a3 is the high word and the right operand overwrites it. 256 is
          well inside movi's 12-bit field, so no literal pool is needed. }
        if (op = Ord(tkIn)) and Is64BitXtensa(IntToTypeKind(IRTk[left])) then
          EmitAsmXtensa(['movi a9, 0',
                         'beq a3, a9, .inrange',
                         'movi a2, 256',
                         '.inrange:']);
        { a leaf right operand plus or minus: x + k, x - k with k in addi's
          range is one addi on a2 (density step 3: i++ and x += c) }
        if ((op = Ord(tkPlus)) or (op = Ord(tkMinus))) and (IRKind[right] = IR_CONST_INT) and
           XtLeafOperand(right) and (Low32(IRIVal[right]) >= -127) and
           (Low32(IRIVal[right]) <= 127) then
        begin
          if op = Ord(tkPlus) then xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, Low32(IRIVal[right]))
          else xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, -Low32(IRIVal[right]));
          Exit;
        end;
        if XtLeafOperand(right) then
          EmitLeafXtensa(reg_xtensa_a3, right)          { density step 1 }
        else
        begin
        XtensaPushA2;
        XtLow32Demand := narrow = 1;
        IREmitNodeXtensa(right);
        xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
        { pop the saved left operand into a2 }
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          Dec(XtSpillDepth, 4);
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtSpillDepth);
        end
        else
        begin
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, 0);
          xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 4);
        end;
        end;
        end;
        { a2 = left, a3 = right (swapped for a commutative xtSwap, same result) }

        if op = Ord(tkPlus) then xtensa_add(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        else if op = Ord(tkMinus) then xtensa_sub(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        else if op = Ord(tkStar) then xtensa_mull(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        else if op = Ord(tkDiv) then
        begin
          { narrow 2/3 (XtNarrowBinop): both operands are exact 32-bit values
            of one signedness, so the predicate, not the operand types, says
            which divide gives the 64-bit answer's low word. }
          EmitDivZeroCheckXtensa(False);       { divisor in a3 }
          { Unsigned operands divide unsigned (quou / __pxx_udivsi3), as riscv32
            picks divu through the same TypeDivideUnsigned. quou existed in
            xtensaenc.inc and was never called: 0xFFFFFFFFu / 2u answered 0. }
          if ((narrow = 3) or ((narrow = 0) and
              TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])))) then
          begin
            if XtensaSoftDivide then EmitXtensaSoftDivCall('__pxx_udivsi3')
            else xtensa_quou(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end
          else if XtensaSoftDivide then EmitXtensaSoftDivCall('__pxx_divsi3')
          else xtensa_quos(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end
        else if op = Ord(tkMod) then
        begin
          EmitDivZeroCheckXtensa(False);       { divisor in a3 }
          if ((narrow = 3) or ((narrow = 0) and
              TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])))) then
          begin
            if XtensaSoftDivide then EmitXtensaSoftDivCall('__pxx_umodsi3')
            else xtensa_remu(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end
          else if XtensaSoftDivide then EmitXtensaSoftDivCall('__pxx_modsi3')
          else xtensa_rems(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
        end
        else if op = Ord(tkShl) then
        begin
          { a2 := a2 << a3 : SAR from a3, then SLL takes the value in s=a2. }
          xtensa_ssl(reg_xtensa_a3);
          xtensa_sll(reg_xtensa_a2, reg_xtensa_a2);
        end
        else if op = Ord(tkShrLogical) then
        begin
          { Logical right shift (like the riscv path): SAR from a3, then SRL takes
            the value in t=a2. }
          xtensa_ssr(reg_xtensa_a3);
          xtensa_srl(reg_xtensa_a2, reg_xtensa_a2);
        end
        else if op = Ord(tkShr) then
        begin
          { C signed >> (bug-c-signed-arith-shift-right): arithmetic right
            shift, same shape as the logical case but SRA instead of SRL. }
          xtensa_ssr(reg_xtensa_a3);
          xtensa_sra(reg_xtensa_a2, reg_xtensa_a2);
        end
        else if op = Ord(tkAnd) then xtensa_and(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        else if op = Ord(tkOr) then xtensa_or(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        else if op = Ord(tkXor) then xtensa_xor(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3)
        { Comparison: a2 := (a2 rel a3) ? 1 : 0. = and <> subtract then branch on
          zero; the ordered forms branch on the operands. The conditional branch
          skips the `movi a4, 0` to the `.done` label. }
        else if op = Ord(tkEq) then
          EmitAsmXtensa(['sub a2, a2, a3','movi a3, 0','movi a4, 1','beq a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
        else if op = Ord(tkNeq) then
          EmitAsmXtensa(['sub a2, a2, a3','movi a3, 0','movi a4, 1','bne a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
        else if ((op = Ord(tkLt)) or (op = Ord(tkGt)) or (op = Ord(tkLe)) or (op = Ord(tkGe))) and
                TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then
        begin
          { UNSIGNED operands take bltu/bgeu -- the rule riscv32 applies with
            sltu, through the same TypeCompareUnsigned. This arm was signed
            only, so on xtensa a C `size_t` 0xFFFFFFFF compared as -1: crtl's
            sprintf passes cap = (size_t)-1, `o + 1 < cap` was false, and
            sprintf wrote NOTHING while returning the right count (c-testsuite
            00186.c on esp32s3). A Pascal LongWord took the same arm. }
          if op = Ord(tkLt) then
            EmitAsmXtensa(['movi a4, 1','bltu a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
          else if op = Ord(tkGt) then
            EmitAsmXtensa(['movi a4, 1','bltu a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
          else if op = Ord(tkLe) then
            EmitAsmXtensa(['movi a4, 1','bgeu a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
          else
            EmitAsmXtensa(['movi a4, 1','bgeu a2, a3, .done','movi a4, 0','.done:','mov a2, a4']);
        end
        else if op = Ord(tkLt) then
          EmitAsmXtensa(['movi a4, 1','blt a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
        else if op = Ord(tkGt) then
          EmitAsmXtensa(['movi a4, 1','blt a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
        else if op = Ord(tkLe) then
          EmitAsmXtensa(['movi a4, 1','bge a3, a2, .done','movi a4, 0','.done:','mov a2, a4'])
        else if op = Ord(tkGe) then
          EmitAsmXtensa(['movi a4, 1','bge a2, a3, .done','movi a4, 0','.done:','mov a2, a4'])
        else if op = Ord(tkIn) then
        begin
          { Set membership: a2 = element, a3 = set address. Branch on the range
            check rather than riscv32's branch-free mask, because xtensa has no
            sltiu and no zero register — the mask costs more instructions here
            than the branch does. Same semantics: an element outside 0..255
            yields 0 and never dereferences past the 32-byte set, and `bgeu`
            catches a negative element as a huge unsigned in one compare, as
            riscv32's `sltiu` does.

            THE ONLY BINARY OPERATOR XTENSA WAS MISSING, and the six `class of`
            / RTTI programs need it because lib/rtl/typinfo.pas uses `in` —
            which means anything that so much as USES typinfo failed to compile
            for this target, one layer under the rtti_reg arm above. }
          EmitAsmXtensa(['movi a5, 0',
                         'movi a4, 256',
                         'bgeu a2, a4, .done',
                         'movi a6, 3',
                         'ssr a6',
                         'srl a4, a2',          { a4 = elem >> 3 = byte index }
                         'add a4, a3, a4',
                         'l8ui a4, a4, 0',      { a4 = the set byte }
                         'movi a6, 7',
                         'and a6, a2, a6',      { a6 = bit index }
                         'ssr a6',
                         'srl a4, a4',
                         'movi a6, 1',
                         'and a5, a4, a6',
                         '.done:',
                         'mov a2, a5']);
        end
        else
        begin
          { The message used to read "(div/mod/shifts pending)" and name no
            operator. Both halves cost real time: div, mod and every shift have
            been implemented for a while, so the parenthesis sends you to the
            wrong place, and without the operator the only way to learn WHICH
            one is missing is to edit this line and self-compile — which is
            exactly what it cost to find tkIn above. Mirrors riscv32's spelling.

            A diagnostic that names a cause it no longer has is worse than one
            that names none: the first sends you somewhere, and it is wrong. }
          ErrorIdent := 'op ' + MangleSuffix(op);
          Error('target xtensa: unsupported binary operator');
        end;
      end;

    IR_CALL:
      begin
        procIdx := IRA[node];
        if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem / New / class instantiation. For a class: alloc, store the
            VMT pointer at offset 0, run the ctor, return Self in a2 (mirrors
            the riscv32 shape at xtensa conventions, windowed + Call0). }
          j := IRC[node];                       { class idx (or < base) }
          argNode := IRB[node];                 { size arg }
          IREmitNodeXtensa(IRA[argNode]);       { size -> a2 }
          EmitHeapAllocLockedXtensa;            { a2 = payload pointer }
          if j < REC_UCLASS_BASE then
            Exit;                               { plain GetMem }
          EmitLoadDataRefXtensa(reg_xtensa_a3, UClsVMTOffset[j - REC_UCLASS_BASE]);
          xtensa_s32i(reg_xtensa_a3, reg_xtensa_a2, 0);   { [Self] = VMT }
          j := IRResolveCtorProc(node, j);      { overload-resolved ctor PROC }
          if j < 0 then
            Exit;                               { no ctor: instance in a2 }
          argBase := XtSpillDepth;
          XtensaPushA2;                         { Self = word 0 (call0: deepest) }
          nArgs := 1;                           { WORDS }
          i := 1;                               { PARAMETER index; Self is 0 }
          argNode := IRB[node];                 { size arg }
          argNode := IRB[argNode];              { first explicit ctor arg }
          while argNode <> -1 do
          begin
            { One word per ARGUMENT was what this loop did, and the class of the
              argument decides the count. Measured before this ladder existed,
              all three on xtensa alone once arm32 and riscv32 were fixed:
              an Int64 ctor parameter answered 8589938036 for 71234, an 8-byte
              by-value record 702091 for 702039, and a Double 700001 for 702509.
              The DIRECT path in this file has had these four arms for a long
              time; the constructor is the copy that never got them.

              The even-word pad is the same call the direct path makes and for
              the same reason: the callee spill runs one shared 64-bit branch for
              Int64, Double and a 5..8 byte record, so it skips an odd word on
              its side too. Both sides apply the rule or neither does.
              bug-a-the-constructor-argument-ladder-is-the-copy-that-never-learned-argument-classes }
            XtensaPushArgByClass(j, i, argNode, nArgs);
            Inc(i);
            argNode := IRB[argNode];
          end;
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            XtensaLoadArgRegsWindowed(argBase, nArgs);
            EmitCallProc(j);
            XtensaCallDoneWindowed;
            { Self survives in its sp-relative slot (sp is constant). }
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, argBase);
            XtSpillDepth := argBase;
          end
          else
          begin
            { Call0: word i sits at (nArgs-1-i)*4, Self deepest. Keep the block
              across the call so Self can be reloaded, then drop it — which is
              also what the >6-word overflow area needs. (The reversal only
              touches the low nArgs-6 slots, so Self's slot is untouched.) }
            XtensaLoadArgRegsCall0(nArgs);
            EmitCallProc(j);
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, (nArgs - 1) * 4);  { Self }
            XtensaAddSp(nArgs * 4);
          end;
          Exit;
        end;
        if procIdx = -Ord(tkFreeMem) then
        begin
          argNode := IRB[node];                 { pointer arg }
          IREmitNodeXtensa(IRA[argNode]);       { p -> a2 }
          EmitHeapFreeLockedXtensa;
          Exit;
        end;
        if procIdx = -101 then
        begin
          { SetLength(s, n) on a FROZEN inline string: store n into the length
            prefix at [buffer+0], at the string's OWN prefix width. The sibling
            of -102 below, and it was simply never written here -- the call fell
            through to the generic refusal at the bottom of this dispatch and
            came out as "this builtin has no arm in the xtensa backend (builtin
            -101)", which is at least honest about being a missing arm; the
            riscv32 twin said "bare-metal stage 1" for the same gap, on a hosted
            target, and that one read as a platform limit.

            Found by measuring the ticket's claim rather than taking it: it was
            filed as riscv32-only, and xtensa refuses the identical program.
            EmitStoreStrLenXtensa owns the width choice, so this arm is correct
            under both prefix modes without knowing which is on. Its third
            argument is a scratch the WIDE form clobbers to write the zero high
            word; a4 is free here, and the byte form does not touch it.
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
            Error('target xtensa: SetLength expects a string variable');
          argBase := XtSpillDepth;
          IREmitNodeXtensa(left);                    { a2 = buffer addr }
          XtensaPushA2;                              { buffer @ argBase }
          IREmitNodeXtensa(IRA[valNode]);            { a2 = new length }
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 1));
          XtensaDropSlots(argBase, 1);
          if IRLeaOfFrozenVar(left) then
            EmitStoreStrLenXtensa(reg_xtensa_a2, reg_xtensa_a3, reg_xtensa_a4,
                                  Syms[IRA[left]].TypeKind)
          else
            EmitStoreStrLenXtensa(reg_xtensa_a2, reg_xtensa_a3, reg_xtensa_a4,
                                  IRFrozenKindOfAddr(left));
          Exit;
        end;
        if procIdx = -102 then
        begin
          { SetLength(arr, n) -> PXXDynSetLen(slotAddr, n, desc). SetLength on a
            managed AnsiString -> PXXStrSetLen(slotAddr, n). }
          argNode := IRB[node];                 { arg1 = array/string lvalue }
          valNode := IRB[argNode];              { arg2 = new length }
          left := IRA[argNode];
          if (IRKind[left] = IR_LOAD_SYM) and
             (Syms[IRA[left]].TypeKind = tyAnsiString) then
          begin
            si := IRA[left];
            argBase := XtSpillDepth;
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              XtLoadFrameWord(reg_xtensa_a2, Syms[si].Offset); { caller slot addr }
            end
            else
              EmitSlotAddrXtensa(reg_xtensa_a2, si);        { slot address }
            XtensaPushA2;                                    { slot @ argBase }
            IREmitNodeXtensa(IRA[valNode]);                  { a2 = n }
            XtensaPushA2;                                    { n @ argBase+4 }
            procIdx := FindProc('PXXStrSetLen');
            if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
            if XtensaABI = XTENSA_ABI_WINDOWED then
            begin
              xtensa_l32i(reg_xtensa_a10, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
              xtensa_l32i(reg_xtensa_a11, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
              XtensaDropSlots(argBase, 2);
            end
            else
            begin
              xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
              xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
              XtensaDropSlots(argBase, 2);
            end;
            EmitCallProc(procIdx);
            Exit;
          end;
          if IRKind[left] <> IR_LEA then
            Error('target xtensa: SetLength expects an array variable');
          si := IRA[left];
          if not (Syms[si].IsArray and (Syms[si].ArrLen = -1)) then
            Error('target xtensa: SetLength only supports dynamic arrays yet');
          argBase := XtSpillDepth;
          EmitSlotAddrXtensa(reg_xtensa_a2, si); { a2 = slot address (not the handle) }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            { var-array param: the frame slot holds the CALLER's slot address,
              so one more deref gets the slot PXXDynSetLen must write back
              through. This was an outright refusal
              ("SetLength on a var-array parameter not yet supported"), which is
              the honest failure mode — but riscv32 has carried the two-line
              answer for a while and there was nothing to invent. }
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
          XtensaPushA2;
          IREmitNodeXtensa(IRA[valNode]);       { a2 = n }
          XtensaPushA2;
          EmitLoadDataRefXtensa(reg_xtensa_a2, GetOrAllocSymRTTI(si)); { a2 = desc }
          XtensaPushA2;
          procIdx := FindProc('PXXDynSetLen');
          if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
          { The one site that already had the Call0 direction right, by hand
            (sp+8/4/0 and a real sp restore). Routed through the helper anyway:
            it emits the identical offsets, and leaving one correct hand-written
            copy beside three broken ones is what made the broken spelling look
            like the house style. }
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            xtensa_l32i(reg_xtensa_a10, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 3));
            xtensa_l32i(reg_xtensa_a11, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 3));
            xtensa_l32i(reg_xtensa_a12, reg_xtensa_sp, XtensaSlotOff(argBase, 2, 3));
          end
          else
          begin
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 3));
            xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 3));
            xtensa_l32i(reg_xtensa_a4, reg_xtensa_sp, XtensaSlotOff(argBase, 2, 3));
          end;
          XtensaDropSlots(argBase, 3);
          EmitCallProc(procIdx);
          Exit;
        end;
        if procIdx = -Ord(tkLength) then
        begin
          argNode := IRB[node];
          valNode := IRA[argNode];
          { A FROZEN inline string keeps its length in the buffer's own prefix
            ([buf+0]), not in a heap header at [handle-8]. Reading it the
            managed way gave whatever sat 8 bytes before the buffer — in
            practice 0, so Length(f) was always 0. The frozen operand does not
            arrive tagged: `f` lowers to an IR_LEA of its symbol (the buffer
            ADDRESS), `pf^` to a bare pointer load whose value IS the buffer.
            Same structural predicate as aarch64/riscv32 (b345). }
          if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) or
             ((IRKind[valNode] = IR_LEA) and
              TypeIsFrozenString(Syms[IRA[valNode]].TypeKind) and
              not Syms[IRA[valNode]].IsArray) or
             (((IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LOAD_MEM)) and
              (IntToTypeKind(IRTk[valNode]) = tyPointer)) then
          begin
            IREmitNodeXtensa(valNode);          { a2 = frozen buffer addr }
            { IRFrozenKindOfAddr and NOT IRStrTkOf, and this is the site that was
              the LAST thing wrong on aarch64: the guard above deliberately
              accepts a POINTER-typed node (the `ps^` / `rec.pf^` deref shape),
              and IRStrTkOf answers about the node's own kind FIRST — for a
              tyPointer LEA it returns tyPointer, never consults the symbol, and
              reads 8. Length then answered 0x6F6C6C654805 there: the length
              byte followed by the characters of 'hello'. The address walker
              reads the SYMBOL, which is the only thing that knows the width. }
            EmitLoadStrLenXtensa(reg_xtensa_a2, reg_xtensa_a2,
                                 IRFrozenKindOfAddr(valNode));
            Exit;
          end;
          { Length(arr) / Length(managed): a2 = handle; count at [handle-8],
            nil handle -> 0. (l32i has no negative offset, so addi first.) }
          IREmitNodeXtensa(IRA[argNode]);       { a2 = handle (or 0) }
          { A record/class FIELD, an array ELEMENT, or a BY-REF managed string
            param yields the SLOT ADDRESS, not the handle — deref once first,
            else the count is read from [slotaddr-8].

            This step existed on riscv32 and aarch64 and was MISSING here, so
            `Length(var s)` returned the handle itself: `varlen=545267744`, a
            live heap address rendered as a decimal number, against the oracle's
            `varlen=5`. Not a crash and not a zero — a plausible large integer,
            which is the expensive shape. Found by the first differential sweep
            hosted xtensa has ever had (test_cross_var_string_param), whose own
            header documents the identical bug being fixed on arm32.

            Third instance this week of one backend being skipped while its
            siblings were visited (cf. PXXStrCmp3's "four cross backends", and
            HeapMmap's seven arms with no CPU_XTENSA). }
          if (IRKind[valNode] = IR_INDEX) or (IRKind[valNode] = IR_FIELD) or
             ((IRKind[valNode] = IR_LEA) and (Syms[IRA[valNode]].Kind = skParam) and
              Syms[IRA[valNode]].IsRef and (Syms[IRA[valNode]].TypeKind = tyAnsiString) and
              not Syms[IRA[valNode]].IsArray) then
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
          EmitAsmXtensa(['movi a4, 0', 'beq a2, a4, .lzero',
                         'addi a2, a2, -8', 'l32i a2, a2, 0', '.lzero:']);
          Exit;
        end;
        if procIdx = -100 then
        begin
          { LoadFile(path, dst): read the whole file named by `path` into the
            managed-string `dst` through the portable PXXStrLoadFile helper,
            then publish the new handle and release dst's old one. Managed dst
            only. Same shape as arm32/i386/aarch64 -- the FILE I/O is entirely
            in the helper, so what a backend owns here is the refcount dance
            and nothing else, which is why this is a call and not a syscall. }
          argNode := IRB[node];
          left := IRA[argNode];            { arg1 = path }
          valNode := IRB[argNode];
          right := IRA[valNode];           { arg2 = dst }
          if not ((IRKind[right] = IR_LOAD_SYM) and
                  (Syms[IRA[right]].TypeKind = tyAnsiString)) then
            Error('target xtensa: LoadFile expects a managed-string destination');
          si := IRA[right];
          IREmitNodeXtensa(left);          { a2 = path handle (nul-terminated) }
          EmitXtensaHelperCall(XtensaHelperProc('PXXStrLoadFile'), 1);
          XtensaPushA2;                    { save the new handle (refcount 1) }
          EmitLoadVarXtensa(si);           { a2 = dst's OLD handle }
          EmitStrRefCallXtensa('PXXStrDecRef');
          XtensaPopA2;                     { a2 = the new handle }
          EmitStoreVarXtensa(si);
          Exit;
        end;
        if procIdx < 0 then
        begin
          { Type-pun passthroughs: Ord/Chr/Integer()/LongWord() are identity on
            the value already in a2 (char/int share the register model). }
          if (procIdx = -Ord(tkOrd)) or (procIdx = -Ord(tkChr)) or
             (procIdx = -Ord(tkInteger_T)) or (procIdx = -Ord(tkLongWord_T)) or
             (procIdx = -Ord(tkChar_T)) or (procIdx = -Ord(tkBoolean_T)) or
             (procIdx = -Ord(tkString_T)) then
          begin
            argNode := IRB[node];
            { a result of at most one word keeps only the argument's low word:
              `Chr(Ord('0') + d)` adds in 32 bits instead of 64 (riscv32's
              375d0be9b7) }
            if (TypeSlotSize(IntToTypeKind(IRTk[node])) <= 4) and
               (TypeIsMachineInt(IntToTypeKind(IRTk[node])) or
                (IntToTypeKind(IRTk[node]) in [tyChar, tyBoolean, tyBool8, tyWideChar])) then
              EmitLow32Xtensa(IRA[argNode])
            else
              IREmitNodeXtensa(IRA[argNode]);
            Exit;
          end;
          if (procIdx = -203) or (procIdx = -204) then
          begin
            { Trunc (-203, toward zero) / Round (-204, nearest-even) -> Int64.
              Promote the argument to double and use the 64-bit kernel. The
              32-bit __pxx_d2i/__pxx_s2i SATURATE at 2^31, so every Int64 result
              past that came back 2147483647: Trunc(1.0e15) gave 2147483647
              against the oracle's 999999986991104. There is no __pxx_s2i64, and
              promoting is what arm32 already does, so single and double collapse
              onto one arm rather than needing a new kernel. riscv32 had the same
              defect on its SINGLE arm and is fixed in the same commit. }
            argNode := IRB[node];
            tk := IntToTypeKind(IRTk[IRA[argNode]]);
            if TypeIsFloat(tk) then
            begin
              EmitFloatOperandXtensa(IRA[argNode], tyDouble);   { a2:a3 = double }
              { dstDouble=True means "the result occupies the a2:a3 PAIR", not
                "the result is a float" -- it is what moves a11 -> a3 under the
                windowed ABI. False here would drop the Int64's high word. }
              if procIdx = -204 then EmitFloatUnaryCallXtensa('__pxx_d2i64_rne', True, True)
              else EmitFloatUnaryCallXtensa('__pxx_d2i64', True, True);
              Exit;
            end;
            IREmitNodeXtensa(IRA[argNode]);        { Trunc/Round of an integer is identity }
            { sign-extend a2 -> a3 for the Int64 result pair }
            EmitAsmXtensa(['movi a3, 0', 'bge a2, a3, .p', 'movi a3, -1', '.p:']);
            Exit;
          end;
          if (procIdx = -205) or (procIdx = -206) then
          begin
            { Frac (-205) / Int (-206) -> float (node tk tyDouble). Promote the
              arg to double, then call the fractional / integer-part kernel. }
            argNode := IRB[node];
            EmitFloatOperandXtensa(IRA[argNode], tyDouble);    { a2:a3 = double }
            if procIdx = -205 then EmitFloatUnaryCallXtensa('__pxx_dfrac', True, True)
            else EmitFloatUnaryCallXtensa('__pxx_dint', True, True);
            Exit;
          end;
          if procIdx = -210 then
          begin
            { bare `Eof` (stdin) -> PXXStdinEof: Boolean (portable builtin,
              shares the peek byte with PXXReadLine). Hosted only. }
            procIdx := FindProc('PXXStdinEof');
            if procIdx < 0 then Error('compiler error: PXXStdinEof not found');
            EmitCallProc(procIdx);
            { Windowed: the result is in the caller's a10, as at every other
              value-returning call. Without the move the Boolean was whatever
              a2 held before the call, so `while not Eof` stopped early. }
            if XtensaABI = XTENSA_ABI_WINDOWED then
              xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
            Exit;
          end;
          if procIdx = -SPECIAL_IN then
          begin
            { `x in [items]` where EVERY item is constant. This is the SECOND
              shape `in` arrives in and it is the one I missed: a set literal
              with any runtime element routes through ParseSetLiteralAST and
              becomes an ordinary AN_BINOP tkIn (the arm added earlier tonight),
              while an all-constant literal never becomes a set at all — the
              parser emits an AN_CALL with -SPECIAL_IN and the backend compares
              inline. Two shapes for one construct is exactly what
              devdocs/dev/normalise-dont-special-case.md says to grep for before
              closing the first arm, and the parser's own comment records that
              these two paths had already diverged once (`writeln(e in [a,b])`
              printed 1 instead of TRUE, because only the binop arm was typed
              tyBoolean).

              ir_codegen.inc, aarch64, arm32 and i386 carry this; riscv32 and
              xtensa did not. Modelled on arm32, which is the closest 32-bit
              arm — but arm32 accumulates with conditional execution (`moveq
              r4, #1`), which xtensa does not have, so every test becomes a
              branch over a `movi`, the same way the tkIn arm had to become a
              branch for want of `sltiu`.

              Constants go through EmitLoadConstXtensa, never a bare `movi`:
              xtensa_movi masks to 12 bits with no range check, so a set element
              above 2047 would silently encode as something else. The literal-
              pool fallback is why each item is its own EmitAsmXtensa block —
              EmitLoadConstXtensa can emit a jump over a literal, and labels are
              scoped per block, so nothing branches across one.

              Registers avoid a7 (the frame pointer under the windowed ABI) and
              a15 (the frame pointer under Call0): a3 holds the test value, a4
              the accumulator, a5 the item constant, a6 a per-range temp. }
            argNode := IRB[node];             { arg1 = the test value (IR_ARG) }
            IREmitNodeXtensa(IRA[argNode]);   { a2 = test value (a2:a3 if 64-bit) }
            { A 64-bit element against 32-bit constants -- see the i386, arm32
              and riscv32 arms. x86-64 compares with a REX.W `cmp` against a
              sign-extended imm32 and is right for free; every compare below is
              32 bits, so the high word went unread and `q in [1,2,3]` answered
              TRUE for q = 2^32+1. A value that does not FIT in a signed 32-bit
              int cannot equal any of the constants, so compute that flag once
              and AND it in at the end.

              Held in a9 rather than spilled: a3..a6 are all live in the item
              loop, and nothing between here and the end is a CALL, so no window
              rotates under it. The sign-extension is branches, not a shift --
              xtensa has no immediate arithmetic-shift-right emitter here, and
              `bge` is signed. -1 and 0 both fit movi's 12-bit field. }
            if Is64BitXtensa(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitAsmXtensa(['movi a9, 0',
                             'bge a2, a9, .nonneg',   { lo >= 0 -> expect high 0 }
                             'movi a9, -1',           { lo <  0 -> expect high -1 }
                             '.nonneg:',
                             'movi a10, 0',
                             'bne a3, a9, .nofit',
                             'movi a10, 1',           { a10 = representable }
                             '.nofit:']);
            EmitAsmXtensa(['mov a3, a2', 'movi a4, 0']);
            argNode := IRB[argNode];          { first set item }
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                { [lo..hi]: a6 := 1, cleared by either bound that fails. }
                lo := Integer(IRIVal[IRA[itemNode]]);
                hi := Integer(IRIVal[IRB[itemNode]]);
                EmitAsmXtensa(['movi a6, 1']);
                EmitLoadConstXtensa(reg_xtensa_a5, lo);
                EmitAsmXtensa(['bge a3, a5, .ok', 'movi a6, 0', '.ok:']);
                EmitLoadConstXtensa(reg_xtensa_a5, hi);
                EmitAsmXtensa(['bge a5, a3, .ok', 'movi a6, 0', '.ok:']);
                EmitAsmXtensa(['or a4, a4, a6']);
              end
              else
              begin
                if IRKind[itemNode] <> IR_CONST_INT then
                  Error('target xtensa: `in [..]` reached the constant-only path '
                        + 'with a non-constant element; a runtime element must '
                        + 'lower to a set binop (ParseSetMembershipAST)');
                lo := Integer(IRIVal[itemNode]);
                EmitLoadConstXtensa(reg_xtensa_a5, lo);
                EmitAsmXtensa(['bne a3, a5, .skip', 'movi a4, 1', '.skip:']);
              end;
              argNode := IRB[argNode];
            end;
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);
            if Is64BitXtensa(IntToTypeKind(IRTk[IRA[IRB[node]]])) then
              EmitAsmXtensa(['and a2, a2, a10']);
            Exit;
          end;
          if procIdx = -Ord(tkArgCount) then
          begin
            { ParamCount = argc - 1. The initial sp -- saved by the entry stub
              in EmitProgramEntryForTarget, which is the half of this that had
              to land in the same change -- points at argc.

              Under --platform=esp there is no argc and BSS_INITIAL_RSP is a
              zeroed BSS word, so the generic path would load [0] and answer -1:
              a plausible wrong value where the truth is simply that an ESP
              image has no command line. 0 is the honest answer and is what a
              caller can act on. }
            if TargetPlatform = PLATFORM_ESP then
            begin
              EmitLoadConstXtensa(reg_xtensa_a2, 0);
              Exit;
            end;
            EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_INITIAL_RSP);
            xtensa_l32i(reg_xtensa_a8, reg_xtensa_a8, 0);   { a8 = initial sp }
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a8, 0);   { a2 = argc }
            xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, -1);
            Exit;
          end;
          if procIdx = -Ord(tkArgStr) then
          begin
            { ArgStr(index, strVar) -- the 2-arg statement form; a ParamStr(i)
              EXPRESSION desugars to this with a hidden frozen temp, which is
              why ParamCount alone does not make test_arm32_arg_runtime green
              and both arms are in this change. Mirrors riscv32.

              Under --platform=esp there is no argv, so every index is out of
              range and the answer is '' -- which is not a fake: with ParamCount
              answering 0 (the arm below), '' IS the language's answer for
              ParamStr(i), exactly as for ParamStr(3) on a host with no
              arguments. This used to be a codegen Error, on the premise that
              "nothing in the portable RTL calls ArgStr (checked, not assumed)".
              That stopped being true: pylib's pysys_argv calls ParamStr, so the
              refusal took EVERY NilPy program out of the ESP32-S3 whether or not
              it touched sys.argv -- the whole-unit cost the IR_SYSCALL arm's
              -ENOSYS convention exists to avoid (2026-09-19,
              bug-a-nilpy-on-cross-targets-four-remaining-walls). The index is
              still evaluated, for its side effects. riscv32 does the same. }
            argNode := IRB[node];
            if argNode = -1 then Error('target xtensa: ArgStr expects an index');
            IREmitNodeXtensa(IRA[argNode]);            { a2 = index }
            argNode := IRB[argNode];
            if argNode = -1 then
              Error('target xtensa: ArgStr expects a destination string');
            valNode := IRA[argNode];
            { BOUND THE INDEX AGAINST argc, which this used to skip entirely:
              the index was scaled and added to the argv base with no compare,
              so ParamStr(3) with no arguments read past argv's NULL terminator
              into envp and returned 62 characters of an ENVIRONMENT string --
              or segfaulted where that slot was unmapped. `bgeu` is unsigned, so
              it rejects a negative index in the same instruction, exactly as
              x86-64's `jb` does. Out of range yields NIL, and PXXCStrToFrozen
              turns nil into '' for free.
              bug-a-argv-to-frozen-string-is-unchecked-on-four-untested-targets }
            if TargetPlatform = PLATFORM_ESP then
              EmitLoadConstXtensa(reg_xtensa_a2, 0)     { no argv: always nil -> '' }
            else
            begin
              EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_INITIAL_RSP);
              EmitAsmXtensa(['l32i a8, a8, 0',            { initial sp }
                             'l32i a9, a8, 0',            { argc }
                             'bgeu a2, a9, .oor',         { unsigned: catches < 0 too }
                             'add a2, a2, a2', 'add a2, a2, a2',  { index*4, no shift-imm }
                             'addi a8, a8, 4',            { argv base }
                             'add a2, a8, a2',
                             'l32i a2, a2, 0',            { argv[index] }
                             'j .done',
                             '.oor:', 'movi a2, 0',
                             '.done:']);
            end;
            if (IRKind[valNode] = IR_LOAD_SYM) and
               (Syms[IRA[valNode]].TypeKind = tyAnsiString) then
            begin
              { managed dest: strlen, PXXStrFromLit(len, src), publish. }
              xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);    { a3 = src }
              { `beq a3, a6, .done` first: a nil src must not enter the loop,
                whose first l8ui would fault. }
              EmitAsmXtensa(['movi a4, 0', 'movi a6, 0',
                             'beq a3, a6, .done',
                             '.lp:', 'add a5, a3, a4', 'l8ui a5, a5, 0',
                             'beq a5, a6, .done', 'addi a4, a4, 1', 'j .lp',
                             '.done:']);
              xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);    { a2 = len, a3 = src }
              EmitStrFromLitXtensa;                        { a2 = handle }
              xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);    { a3 = handle }
              EmitSlotAddrXtensa(reg_xtensa_a2, IRA[valNode]);
              EmitXtensaHelperCall(XtensaHelperProc('PXXStrPublish'), 2);
            end
            else
            begin
              { frozen dest: buffer address then byte copy. Emitting the dest
                lvalue may clobber a2..a7, so park src on the expression stack
                -- XtensaPush/Pop, the one spelling correct under both ABIs. }
              XtensaPushA2;
              IREmitNodeXtensa(valNode);                   { a2 = dest buffer }
              xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
              XtensaPopA2;                                 { a2 = src }
              xtensa_mov(reg_xtensa_a4, reg_xtensa_a2);
              xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);    { a2 = dest }
              xtensa_mov(reg_xtensa_a3, reg_xtensa_a4);    { a3 = src }
              EmitXtensaHelperCall(XtensaHelperProc('PXXCStrToFrozen'), 2);
            end;
            Exit;
          end;
          { The SysOpen/SysRead/SysWrite/SysClose/SysFchmod family. Numbers are
            xtensa's OWN table (arch/xtensa/include/uapi/asm/unistd.h), which is
            neither x86-64's nor asm-generic's: read=12, write=13, close=9,
            fchmod=52, openat=288. Getting these from the wrong table is not a
            compile error anywhere -- it is a different syscall at runtime.

            SysOpen lowers to openat(AT_FDCWD, path, flags, 0) and NOT to open,
            even though xtensa does still carry a legacy open (8), because
            riscv32 -- landed in the same pass -- is asm-generic and has NO open
            at all. One shape across both backends beats two, and openat is what
            the C library issues on every target here anyway. mode is 0 because
            the public builtin takes no mode argument; the family's own test
            creates with mode 0 and then chmods via SysFchmod, which is exactly
            why SysFchmod is in the family.

            Under --platform=esp there is no kernel. This mirrors the IR_SYSCALL
            arm in this file rather than inventing a second convention: emit the
            arguments (they are arbitrary expressions and may have side effects),
            discard them, and answer -ENOSYS = -38 = PAL_ERR_UNSUPPORTED. Its
            reasoning applies unchanged -- refusing at RUNTIME keeps genuinely
            reachable misuse detectable while letting statically-unreachable
            calls compile away, where a codegen Error takes whole portable units
            out of the target. NOTE this arm is structural, not measured: the
            hosted arms below are verified against the x86-64 oracle under
            qemu-xtensa, the ESP arm is not executed by anything in my loop. }
          if (procIdx = -Ord(tkSysOpen)) or (procIdx = -Ord(tkSysRead)) or
             (procIdx = -Ord(tkSyswrite)) or (procIdx = -Ord(tkSysClose)) or
             (procIdx = -Ord(tkSysFchmod)) then
          begin
            if TargetPlatform = PLATFORM_ESP then
            begin
              argNode := IRB[node];
              while argNode <> -1 do
              begin
                IREmitNodeXtensa(IRA[argNode]);
                argNode := IRB[argNode];
              end;
              EmitLoadConstXtensa(reg_xtensa_a2, -38);
              Exit;
            end;
            if procIdx = -Ord(tkSysOpen) then
              EmitSysBuiltinXtensa(node, 288, 2, 1, True, True)    { openat(AT_FDCWD,path,flags,0) }
            else if procIdx = -Ord(tkSysRead) then
              EmitSysBuiltinXtensa(node, 12, 3, 0, False, False)    { read(fd,buf,count) }
            else if procIdx = -Ord(tkSyswrite) then
              EmitSysBuiltinXtensa(node, 13, 3, 0, False, False)    { write(fd,buf,count) }
            else if procIdx = -Ord(tkSysClose) then
              EmitSysBuiltinXtensa(node, 9, 1, 0, False, False)     { close(fd) }
            else
              EmitSysBuiltinXtensa(node, 52, 2, 0, False, False);   { fchmod(fd,mode) }
            Exit;
          end;
          { Names the builtin. The message used to read "builtin calls not
            supported in bare-metal stage 1" and identify nothing — and it is
            reached under --platform=posix, where there is no bare-metal stage
            at all, so the words send the reader to a profile question that is
            not the problem. Second instance tonight of the same defect class as
            the binop message; the rule is the same: a diagnostic that cannot
            name its own subject makes the reader guess, and the guess is
            usually the message's own stale hint. }
          ErrorIdent := 'builtin ' + AIntToStr(procIdx);
          Error('target xtensa: this builtin has no arm in the xtensa backend');
        end;

        { Word-based argument passing (matches the callee spill in pasparser_*.inc):
          each scalar arg is one word, a by-value Int64/UInt64 is two (lo then
          hi). nArgs counts WORDS; word k loads into the k-th arg register
          (Call0 a2+k / windowed a10+k). }
        { Aggregate (record) result: the caller's hidden destination pointer.
          Call0 pushes it first (deepest) and loads it into a8 just before the
          call — it is NOT an argument word there. Windowed has no register that
          survives the call8 rotation, so it travels as the implicit FIRST
          argument word instead (callee a2), which is also what xtensa gcc does
          for a >16-byte struct return; every real argument shifts up one word
          and the callee's param-copy loop starts at word 1. }
        if XtensaCallHasHiddenDest(procIdx) and (XtensaABI = XTENSA_ABI_CALL0) then
        begin
          IREmitNodeXtensa(IRC[node]);     { a2 = hidden dest addr }
          XtensaPushA2;
        end;
        argNode := IRB[node];
        nArgs := 0;     { word count }
        i := 0;         { argument index }
        argBase := XtSpillDepth;   { windowed: base offset of this call's arg block }
        if XtensaCallHasHiddenDest(procIdx) and (XtensaABI = XTENSA_ABI_WINDOWED) and
           (C32RecRet(procIdx) <= 0) then
        begin
          IREmitNodeXtensa(IRC[node]);     { a2 = hidden dest addr }
          XtensaPushA2;                    { word 0 }
          nArgs := 1;
        end
        else if (C32RecRet(procIdx) < 0) and (XtensaABI = XTENSA_ABI_CALL0) then
        begin
          XtensaPushA2;                    { a C routine: word 0 as well (a2 still holds it) }
          nArgs := 1;
        end;
        while argNode <> -1 do
        begin
          { THE VARIADIC TAIL HAS NO Params[i], AND BOTH 64-BIT ARMS BELOW ASKED
            FOR ONE. `i < Procs[procIdx].ParamCount` is false for every argument
            past the declared parameters, so a `long long` or a `double` in a
            printf tail fell through to the one-word arm: the HIGH word was
            never pushed and every later variadic argument shifted down a slot.
            Measured against gcc on xtensa, with riscv32 as the working control:

              printf("%llx", 0x1122334455667788)  ->  55667788
              printf("%.3f %.3f", 1.5, 2.25)      ->  0.000 0.000
              printf("%d %.3f %d", 7, 1.5, 8)     ->  7 0.000 1   (8 read as 1)

            riscv32 fixed the identical hole with a dedicated tail branch, and
            its comment says the same sentence. Arg32Class already answers this
            question -- its own header says "a paramIdx at or past ParamCount is
            a VARIADIC TAIL argument: there is no declared parameter to consult,
            so it classifies by the argument's own type" -- so the tail asks it
            rather than growing a third private ladder.

            SCOPED TO THE TAIL on purpose. The named arms keep their existing
            conditions untouched: Arg32Class deliberately answers A32_PAIR64 for
            an Int64 open-array-by-ref that these arms exclude with `not
            IsArray`, so routing named parameters through it would change a
            working case in the same commit as a fix, and neither could then be
            attributed.
            bug-cfront-no-entry-stub-for-xtensa }
          vaTail := (procIdx < 0) or (i >= Procs[procIdx].ParamCount);
          if vaTail then
            argCls := Arg32Class(procIdx, i, IntToTypeKind(IRTk[IRA[argNode]]))
          else
            argCls := A32_WORD;
          if XtensaPushCRecArg(procIdx, i, argNode, nArgs) then
          else if vaTail and (argCls = A32_DOUBLE) then
          begin
            { The even-word pad is required on both sides: __pxx_va_arg_cross32
              steps a 64-bit read by 8 from an 8-aligned base, which is what
              riscv32's tail does too (its word dump shows the pad slot). }
            XtensaPadTo64Xtensa(procIdx, nArgs);
            EmitFloatOperandXtensa(IRA[argNode], tyDouble);   { a2=lo, a3=hi }
            XtensaPushA2;                                     { lo }
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
            XtensaPushA2;                                     { hi }
            Inc(nArgs, 2);
          end
          else if vaTail and (argCls = A32_PAIR64) then
          begin
            XtensaPadTo64Xtensa(procIdx, nArgs);
            EmitNode64Xtensa(IRA[argNode]);                   { a2=lo, a3=hi }
            XtensaPushA2;                                     { lo }
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
            XtensaPushA2;                                     { hi }
            Inc(nArgs, 2);
          end
          else if (procIdx >= 0) and
             (i < Procs[procIdx].ParamCount) and
             IsFloatXtensa(Procs[procIdx].Params[i].TypeKind) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { Float param: coerce to the param's float width, push one word
              (single) or two words lo:hi (double). EXTERNAL callees included —
              excluding them handed a C function's `double` a single word. }
            if (Procs[procIdx].Params[i].TypeKind = tyDouble) then
              XtensaPadTo64Xtensa(procIdx, nArgs);
            EmitFloatOperandXtensa(IRA[argNode], Procs[procIdx].Params[i].TypeKind);
            XtensaPushA2;                           { lo / single }
            if Procs[procIdx].Params[i].TypeKind = tyDouble then
            begin
              xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
              XtensaPushA2;                          { hi }
              Inc(nArgs, 2);
            end
            else
              Inc(nArgs, 1);
          end
          else if (procIdx >= 0) and (not ProcExternal[procIdx]) and
             (i < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[i].TypeKind = tySet) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { Set by-value param: the arg VALUE is the 32-byte set's ADDRESS, so
              push all 8 words inline (mirrors i386 and riscv32) and let the
              callee spill rebuild the set in its own 32-byte param slot. One
              address word leaves the callee reading its own uninitialised slot
              as set bytes.

              Xtensa had no arm at all, so `CountIn(s)` counted members of the
              stack: an EMPTY set answered 1 where the oracle said 0, and a
              literal `[]` answered 2. Identical to the riscv32 defect that made
              chess perft count 164 instead of 20
              (bug-riscv32-chess-perft-runtime-corruption) — the test that
              catches it, test_cross_set_param, was written FOR that incident
              and could not run here until IR_SET_COPY landed minutes ago. }
            IREmitNodeXtensa(IRA[argNode]);        { a2 = set address }
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
            { The word count is derived, not written 8, because the CALLEE
              spill (ir_codegen.inc's TARGET_XTENSA arm in
              EmitParamSpillsForTarget) has to use the same one and a literal
              in two files is how the two sides stop agreeing. It had no set
              arm at all until 2026-09-04: it stored word 0 and advanced by
              ONE, so a by-value set lost everything above bit 31 and every
              parameter after it read 0. }
            for j := 0 to (TypeSlotSize(tySet) div 4) - 1 do
            begin
              XtSetWordLoad(reg_xtensa_a2, reg_xtensa_a3, j * 4, XtensaAddrIsRagged(IRA[argNode]));
              XtensaPushA2;
            end;
            Inc(nArgs, TypeSlotSize(tySet) div 4);
          end
          else if (procIdx >= 0) and
             (i < Procs[procIdx].ParamCount) and (i < MAX_PROC_PARAMS) and
             (Procs[procIdx].Params[i].TypeKind = tyRecord) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) and
             (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) > 4) and
             (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) <= 8) then
          begin
            { By-value record over 4 bytes (up to 8): push BOTH words, exactly
              as the Int64 arm below does. IREmitNodeXtensa now yields a2:a3 for
              a 5-8 byte record value (IR_LOAD_SYM widened above to match);
              without this arm the record fell to the generic 1-word case and
              lost its high word on every plain-value record argument.

              The three symptoms in test_arm32_record_byval_wide are one bug
              seen at three distances from the frame pointer, which is why
              nothing but a full-word fix works: a LONE record arg printed
              `1 0` (high word simply absent), a record BETWEEN scalars printed
              `1 1` (the missing word read back the neighbouring slot), and a
              record after four scalars printed `1 134730429` — a live address
              rendered as a decimal number. Same escalation arm32 recorded:
              data loss becomes corruption becomes a leaked pointer as the slot
              that gets read moves further from the one that was written. }
            { The even-word pad is the SAME call the Int64 arm below makes, and
              it is required for the same reason: the callee spill in
              EmitParamSpillsForTarget runs one shared 64-bit branch for Int64,
              Double AND this record, so it skips an odd word here too. Omitting
              it was measured, not assumed -- `mixedMiddle(1, p, 2)` printed
              `1 2 2 1` for `1 1 2 2`: the caller had packed the record at words
              1-2 while the callee read words 2-3 and took word 4 for `y`. Both
              sides apply the rule or neither does. }
            XtensaPadTo64Xtensa(procIdx, nArgs);
            IREmitNodeXtensa(IRA[argNode]);        { a2=lo, a3=hi }
            XtensaPushA2;                           { lo, word nArgs }
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
            XtensaPushA2;                           { hi, word nArgs+1 }
            Inc(nArgs, 2);
          end
          else if (procIdx >= 0) and
             (i < Procs[procIdx].ParamCount) and
             ((Procs[procIdx].Params[i].TypeKind = tyInt64) or
              (Procs[procIdx].Params[i].TypeKind = tyUInt64)) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { EXTERNAL callees included — excluding them gave a C function's
              64-bit parameter only its LOW word, the high one being whatever
              the previous call left in that register
              (bug-esp-timer-callback-never-dispatched). }
            XtensaPadTo64Xtensa(procIdx, nArgs);
            EmitNode64Xtensa(IRA[argNode]);        { a2=lo, a3=hi }
            XtensaPushA2;                           { lo, word nArgs }
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);
            XtensaPushA2;                           { hi, word nArgs+1 }
            Inc(nArgs, 2);
          end
          else
          begin
            { A frozen buffer (or a char) handed to a MANAGED string parameter
              has to be materialised into a real heap handle first — otherwise
              the callee takes the buffer address for a handle and reads its
              "length" from the 8 bytes before it. Args already converted by
              IRLowerCallArg are tagged tyAnsiString, so they do not match here
              and cannot double-convert. Mirrors riscv32/aarch64 (b345). }
            if (procIdx >= 0) and (i < Procs[procIdx].ParamCount) and
               (Procs[procIdx].Params[i].TypeKind = tyAnsiString) and
               (not Procs[procIdx].Params[i].IsRef) and
               ((IntToTypeKind(IRTk[argNode]) = tyChar) or
                TypeIsFrozenString(IntToTypeKind(IRTk[argNode]))) then
              EmitAnsiStringFromNodeXtensa(IRA[argNode])
            else
              IREmitNodeXtensa(IRA[argNode]);
            { External C call: skip the length prefix of a Pascal string literal
              so the callee sees a const char* (as on x86-64/riscv32). The skip
              is the PREFIX WIDTH, not a literal 8 — the width comes off the
              VALUE node (IRA[argNode]), which is the LEA that can be walked
              back to a symbol; the guard's argNode is the IR_ARG wrapper and
              would always answer the generic wide tyString. }
            { ...and only while the VALUE is still the literal. The C frontend
              lowers a literal to const_str+prefix itself (a char*, tk pointer)
              but the IR_ARG wrapper keeps tyString, so keying on the wrapper
              alone skipped the prefix TWICE: esp_rom_printf("ROM %d %d\n")
              received "d\n". }
            if ProcExternal[procIdx] and TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) and
               TypeIsFrozenString(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitLeaStrDataXtensa(reg_xtensa_a2, reg_xtensa_a2,
                                   IRStrTkOf(IRA[argNode]));
            XtensaPushA2;
            Inc(nArgs, 1);
          end;
          Inc(i);
          argNode := IRB[argNode];
        end;

        { Load the outgoing argument registers. Windowed keeps sp constant, so
          the args sit at sp-relative offsets wid..wid+(n-1)*4 (arg0 lowest);
          pop them off the expression stack by resetting XtSpillDepth. Call0
          uses the moving-sp slots (arg0 deepest) and frees them with addi.
          Beyond 6 words both ABIs place the overflow in the outgoing stack
          area the callee reads (see the two helpers). }
        argFree := 0;
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          XtensaLoadArgRegsWindowed(argBase, nArgs);
          XtSpillDepth := argBase;
        end
        else
        begin
          XtensaLoadArgRegsCall0(nArgs);
          if XtensaCallHasHiddenDest(procIdx) and (C32RecRet(procIdx) = 0) then
          begin
            XtL32iFar(reg_xtensa_a8, reg_xtensa_sp, nArgs * 4);   { hidden dest (deepest) }
            argFree := (nArgs + 1) * 4;
          end
          else if nArgs > 0 then
            argFree := nArgs * 4;
          { With no overflow the block is dead the moment the registers are
            loaded, so free it before the call (unchanged codegen). With
            overflow the low words ARE the callee's incoming arguments and the
            block must survive until it returns. }
          if nArgs <= 6 then
          begin
            if argFree > 0 then
              XtensaAddSp(argFree);
            argFree := 0;
          end;
        end;

        EmitCallProc(procIdx);
        if argFree > 0 then
          XtensaAddSp(argFree);
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          XtensaCallDoneWindowed;
          if C32RecRet(procIdx) = 0 then
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
          { 64-bit result returns in the callee's a2:a3, the caller's a10:a11. }
          if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a11);
        end;
        if C32RecRet(procIdx) <> 0 then XtensaCRetFinish(procIdx, IRC[node]);
      end;

    IR_WRITE, IR_WRITELN:
      begin
        if (TargetPlatform = PLATFORM_ESP) and EspBareBoot then
        begin
          { BARE ESP: write/writeln does nothing (UART output is explicit MMIO
            in user code, see test_esp_bare.pas). Under ESP-IDF the hosted
            path below is right, as it is on riscv32: builtinheap's
            PXXSysWrite has a PXX_IDF_STDIO arm that reaches the libc stdout
            stream, and the one inline syscall below goes through it on ESP.
            This arm used to silence IDF too, so a NilPy `print` on an S3
            printed nothing.
            bug-a-the-xtensa-idf-profile-still-silences-write-and-busy-parks-at-exit }
        end
        else if IRKind[node] = IR_WRITELN then
          EmitXtensaHelperCall(XtensaHelperProc('PXXWriteNL'), 0)
        else
        begin
          { HOSTED: route every write argument through the portable
            buffer-based builtin helpers (PXXWrite*W in builtinheap.pas), the
            same way riscv32's hosted arm does -- no inline write codegen.
            feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle }
          valNode := IRA[node];
          j := IRB[node];                    { field width, 0 = none }
          if IRKind[valNode] = IR_CONST_STR then
          begin
            sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
            si := InternStr(sVal);
            if (j > 0) and (j > Strs[si].Len) then
            begin
              EmitLoadConstXtensa(reg_xtensa_a2, j - Strs[si].Len);
              EmitXtensaHelperCall(XtensaHelperProc('PXXWritePad'), 1);
            end;
            if Strs[si].Len > 0 then
            begin
              { write(fd, data+8, len) -- inline syscall, no helper needed.
                13 is __NR_write in XTENSA'S table (measured under
                qemu-xtensa); riscv32's arm uses 64, from the generic table.
                a2 = nr, a6 = arg0, a3 = arg1, a4 = arg2 -- NOT a2..a7 in
                order; see the IR_SYSCALL arm for the whole map. }
              EmitLoadDataRefXtensa(reg_xtensa_a3, Strs[si].Offset + 8);
              EmitLoadConstXtensa(reg_xtensa_a4, Strs[si].Len);
              if TargetPlatform = PLATFORM_ESP then
              begin
                { no kernel under IDF: the same three arguments, in a2..a4,
                  go to PXXSysWrite }
                xtensa_movi(reg_xtensa_a2, CurWriteFd);   { fd }
                EmitXtensaHelperCall(XtensaHelperProc('PXXSysWrite'), 3);
              end
              else
              begin
                xtensa_movi(reg_xtensa_a6, CurWriteFd);   { fd }
                xtensa_movi(reg_xtensa_a2, 13);           { __NR_write }
                xtensa_syscall;
              end;
            end;
          end
          else
          begin
            tk := IntToTypeKind(IRTk[node]);
            if IRC[node] = -3 then
            begin
              { write(PChar): NUL-terminated C string }
              IREmitNodeXtensa(valNode);
              EmitXtensaHelperCall(XtensaHelperProc('PXXWriteCStr'), 1);
            end
            else if tk = tyVariant then
            begin
              { The runtime picks the format from the slot's tag, so a variant
                write is one call with the slot ADDRESS -- no width form.
                This is the call site bug-a-xtensa-codegen-has-no-variant-support
                recorded as having no counterpart on xtensa; the hosted profile
                is what gives it one. }
              EmitLoadVariantAddrXtensa(valNode);
              EmitXtensaHelperCall(XtensaHelperProc(WriteVariantHelperName), 1);
            end
            else if TypeIsFloat(tk) then
            begin
              { a2:a3 = double bits; the portable float writers take their
                stack ADDRESS. Windowed keeps sp fixed, so the slot is at
                sp+XtSpillDepth-8 after the push; Call0 moved sp onto it. }
              EmitFloatOperandXtensa(valNode, tyDouble);
              XtensaPush64;
              if XtensaABI = XTENSA_ABI_WINDOWED then
                XtensaSpAddr(reg_xtensa_a2, XtSpillDepth - 8)
              else
                xtensa_mov(reg_xtensa_a2, reg_xtensa_sp);
              i := IRC[node];                          { decimals }
              if i >= 0 then
              begin
                EmitLoadConstXtensa(reg_xtensa_a3, i);
                EmitLoadConstXtensa(reg_xtensa_a4, j);  { field width }
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteFloatFixed'), 3);
              end
              else if i = -2 then
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteFloatNat'), 1)
              else
              begin
                SciFormatFor(j, Ord(tk), scFrac, scExp);
                EmitLoadConstXtensa(reg_xtensa_a3, scFrac);
                EmitLoadConstXtensa(reg_xtensa_a4, scExp);
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteFloatSci'), 3);
              end;
              XtensaPop64ToA4A5;                       { discard: frees the slot }
            end
            else if tk = tyChar then
            begin
              IREmitNodeXtensa(valNode);
              EmitLoadConstXtensa(reg_xtensa_a3, j);
              EmitXtensaHelperCall(XtensaHelperProc('PXXWriteCharW'), 2);
            end
            else if tk = tyBoolean then
            begin
              IREmitNodeXtensa(valNode);
              EmitLoadConstXtensa(reg_xtensa_a3, j);
              EmitXtensaHelperCall(XtensaHelperProc('PXXWriteBoolW'), 2);
            end
            else if tk = tyAnsiString then
            begin
              IREmitNodeXtensa(valNode);               { a2 = handle }
              EmitLoadConstXtensa(reg_xtensa_a3, j);
              { An OWNED handle (concat, fresh call result) is released by the
                write, or every print of one leaks a block -- see x86-64 IR_WRITE. }
              if IRNodeOwnsManagedStr(valNode) then
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteStrMWOwned'), 2)
              else
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteStrMW'), 2);
            end
            else if TypeIsFrozenString(tk) then
            begin
              { THE PREFIX IS READ IN SHARED RUNTIME HERE, NOT IN THIS FILE, and
                on xtensa that is the ONLY reader for a frozen write: unlike
                arm32 there is no inline `wid = 0` syscall path beside it, so
                this call carries every width including 0. Pick the sibling that
                matches the width — PXXWriteFrozenBW reads PByte(p)^ and writes
                from p+1, PXXWriteFrozenW reads a machine word and writes from
                p+8. Both already exist in builtinheap.pas; a third would be two
                correct functions and one more to keep in step.

                Getting this wrong is not a misformatted field. The pad is
                max(0, wid - len), a RUNTIME quantity, so reading a 1-byte
                prefix as a machine word hands write() a length in the billions.
                It is also the exact hole that certified aarch64 complete while
                `WriteLn(s:9)` was broken, because every test used width 0 and
                width 0 never called the helper — on xtensa it always does. }
              IREmitNodeXtensa(valNode);               { a2 = buffer addr }
              EmitLoadConstXtensa(reg_xtensa_a3, j);
              if FrozenStrPrefixSize(IRStrTkOf(valNode)) = 1 then
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteFrozenBW'), 2)
              else
                EmitXtensaHelperCall(XtensaHelperProc('PXXWriteFrozenW'), 2);
            end
            else if Is64BitXtensa(tk) or TypeIsOrdinal(tk) or (tk = tyUnknown) then
            begin
              { PXXWriteDecW(v: Int64; uns, wid) -- v in a2:a3, so uns/wid land
                in a4/a5 and the call takes four argument words. }
              if Is64BitXtensa(tk) then
                EmitNode64Xtensa(valNode)              { a2:a3 = value }
              else
              begin
                IREmitNodeXtensa(valNode);
                if (tk <> tyUnknown) and not TypeSigned(tk) then
                  xtensa_movi(reg_xtensa_a3, 0)        { zero-extend }
                else
                  { no srai on this ISA -- the EmitNode64Xtensa idiom }
                  EmitAsmXtensa(['movi a3, 0', 'bge a2, a3, .wpos', 'movi a3, -1', '.wpos:']);
              end;
              if (tk <> tyUnknown) and not TypeSigned(tk) then
                xtensa_movi(reg_xtensa_a4, 1)
              else
                xtensa_movi(reg_xtensa_a4, 0);
              EmitLoadConstXtensa(reg_xtensa_a5, j);
              EmitXtensaHelperCall(XtensaHelperProc('PXXWriteDecW'), 4);
            end
            else
              Error('target xtensa: write of this type not supported (hosted)');
          end;
        end;
      end;

    IR_TERMINATE:
      begin
        if IRIVal[node] = AN_HALT then
        begin
          { Halt(n) must EXIT WITH n. This arm emitted EmitExit(0)
            unconditionally, with a comment claiming "bare-metal: park in a
            self-loop" -- true for ESP bare, and simply wrong for hosted xtensa
            Linux, which is the same arch. The argument was evaluated nowhere
            and discarded, so `Halt(5)` returned 0 while every other target and
            FPC returned 5. Character for character the riscv32 bug
            (bug-a-halt-n-exits-zero-on-hosted-riscv32) -- including the
            misleading comment, which is the tell that this is a COPY of the
            pre-fix riscv32 arm rather than an independent oversight.

            It was invisible for a different reason than the rest of tonight's
            finds: test_halt_exit_code is IN the test-xtensa target and PASSES,
            because that row compared stdout only. riscv32's row appends
            `echo "exit=$?"`; xtensa's did not. A green differential row that
            does not assert the thing the program exists to assert.
            bug-a-halt-n-exits-zero-on-hosted-xtensa }
          EmitIdfTaskEndCall;                    { IDF: end the task, not a busy park }
          if (IRA[node] <> -1) and (TargetPlatform <> PLATFORM_ESP) then
          begin
            IREmitNodeXtensa(IRA[node]);         { a2 = the exit code }
            EmitExitReg;
          end
          else
            EmitExit(0);                         { no argument, or ESP: park }
        end
        else if CurProc >= 0 then
          EmitProcEpilog(Procs[CurProc].RetSymIdx) { early Exit: jump out via epilogue }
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
        IREmitNodeXtensa(IRA[node]);             { a2 = dest }
        if EspBareBoot then XtensaInlineMem(Integer(IRIVal[node]), False)
        else
        begin
        procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'xtensa');
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);        { arg0 = dest }
          EmitLoadConstXtensa(reg_xtensa_a11, Integer(IRIVal[node])); { arg1 = count }
        end
        else
          EmitLoadConstXtensa(reg_xtensa_a3, Integer(IRIVal[node])); { a2=dest; arg1=count }
        EmitCallProc(procIdx);
        end;
      end;

    IR_COPY_REC:
      begin
        { Whole-record copy: PXXMemMove(dest, src, count). ESP has no managed
          record fields yet, so the plain byte move is correct (no per-field ARC). }
        IREmitNodeXtensa(IRB[node]);             { a2 = src }
        XtensaPushA2;
        IREmitNodeXtensa(IRA[node]);             { a2 = dest }
        XtensaPopA3;                              { a3 = src }
        if EspBareBoot then XtensaInlineMem(Integer(IRIVal[node]), True)
        else
        begin
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);                   { arg0 = dest }
          xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);                   { arg1 = src }
          EmitLoadConstXtensa(reg_xtensa_a12, Integer(IRIVal[node]));  { arg2 = count }
        end
        else
          EmitLoadConstXtensa(reg_xtensa_a4, Integer(IRIVal[node]));   { a2=dest, a3=src, a4=count }
        EmitCallProc(procIdx);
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
          force lvalue-write mode (mirrors every other backend). Ported from
          riscv32; the three read ops together were the last node-dispatch gap
          keeping `readln` off this target. }
        tk := IntToTypeKind(IRTk[node]);
        if tk = tyAnsiString then
        begin
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeXtensa(IRA[node]);           { a2 = slot address }
          InLValueWrite := savedLVW;
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found');
          if XtensaABI = XTENSA_ABI_WINDOWED then
            xtensa_mov(XtensaArgRegN(0), reg_xtensa_a2);
          EmitCallProc(procIdx);
        end
        else if tk = tyChar then
        begin
          IREmitNodeXtensa(IRA[node]);           { a2 = target address }
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found');
          if XtensaABI = XTENSA_ABI_WINDOWED then
            xtensa_mov(XtensaArgRegN(0), reg_xtensa_a2);
          EmitCallProc(procIdx);
        end
        else if TypeIsOrdinal(tk) then
        begin
          IREmitNodeXtensa(IRA[node]);           { a2 = target address }
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found');
          { arg1 = the target's width. Load it AFTER moving arg0 into place,
            never before: windowed's arg0 is a10 and Call0's is a2, and on
            Call0 a2 already holds the address — so a write to arg1 that
            happened first would still be fine, but the move is what makes the
            two ABIs read identically at this site. }
          if XtensaABI = XTENSA_ABI_WINDOWED then
            xtensa_mov(XtensaArgRegN(0), reg_xtensa_a2);
          EmitLoadConstXtensa(XtensaArgRegN(1), TypeSlotSize(tk));
          EmitCallProc(procIdx);
        end
        else
          Error('target xtensa: read/readln target type not supported');
      end;

    IR_CLASSREF:
      { A metaclass value: a2 = the address of class ci's RTTI blob, through the
        per-class sentinel data-ref the other backends use (patched after
        EmitRTTI). One line, and without it `class of` and every classref
        program stopped at

            unsupported node in IR codegen: unknown

        -- `unknown`, not `classref`, because IROpName had no entry for this
        op. FIXED 2026-08-31: all seven unnamed ops were named and coverage is
        now checked by tools/iropname_lint.py in gate.sh, so the message reads
        `classref` today and an eighth gap cannot open silently
        (bug-a-iropname-has-no-entry-for-seven-ir-ops-so-a-missing-arm-reports-unknown).
        Left here because the ORIGINAL diagnostic is why this arm exists, and
        deleting it would lose that. }
      EmitLoadDataRefXtensa(reg_xtensa_a2, -(CLASSREF_DATAREF_BASE + IRA[node]));

    IR_SET_LIT:
      { a2 = the 32-byte set blob's address. }
      EmitLoadDataRefXtensa(reg_xtensa_a2, Integer(IRIVal[node]));

    IR_SET_COPY:
      begin
        { Copy the 32-byte set from src (IRB) to dest (IRA), 8 words. }
        IREmitNodeXtensa(IRB[node]);              { a2 = source addr }
        XtensaPushA2;
        IREmitNodeXtensa(IRA[node]);              { a2 = dest addr }
        XtensaPopA3;                              { a3 = src }
        for i := 0 to 7 do
        begin
          XtSetWordLoad(reg_xtensa_a4, reg_xtensa_a3, i * 4, XtensaAddrIsRagged(IRB[node]));
          if XtensaAddrIsRagged(IRA[node]) then
            EmitUnalignedStoreXtensa(reg_xtensa_a4, reg_xtensa_a2, i * 4, 4)
          else
            xtensa_s32i(reg_xtensa_a4, reg_xtensa_a2, i * 4);
        end;
      end;

    IR_SET_BINOP:
      begin
        { Set +/-/*/>< over 8 words into the BSS scratch (IRIVal). }
        IREmitNodeXtensa(IRA[node]);              { a2 = lhs addr }
        XtensaPushA2;
        IREmitNodeXtensa(IRB[node]);              { a2 = rhs addr }
        xtensa_mov(reg_xtensa_a3, reg_xtensa_a2); { a3 = rhs }
        XtensaPopA2;                              { a2 = lhs }
        EmitLoadGlobAddrXtensa(reg_xtensa_a4, Integer(IRIVal[node]));  { a4 = scratch }
        { `-` is `and not`, and xtensa has no xori — hoist the -1 mask out of
          the loop rather than materialising it eight times. In a10: a8 and
          a9 are the unaligned load's. }
        if IntToTokenKind(IRC[node]) = tkMinus then
          xtensa_movi(reg_xtensa_a10, -1);
        for i := 0 to 7 do
        begin
          XtSetWordLoad(reg_xtensa_a5, reg_xtensa_a2, i * 4, XtensaAddrIsRagged(IRA[node]));
          XtSetWordLoad(reg_xtensa_a6, reg_xtensa_a3, i * 4, XtensaAddrIsRagged(IRB[node]));
          if IntToTokenKind(IRC[node]) = tkPlus then
            xtensa_or(reg_xtensa_a5, reg_xtensa_a5, reg_xtensa_a6)
          else if IntToTokenKind(IRC[node]) = tkStar then
            xtensa_and(reg_xtensa_a5, reg_xtensa_a5, reg_xtensa_a6)
          else if IntToTokenKind(IRC[node]) = tkMinus then
          begin
            xtensa_xor(reg_xtensa_a6, reg_xtensa_a6, reg_xtensa_a10);  { not rhs }
            xtensa_and(reg_xtensa_a5, reg_xtensa_a5, reg_xtensa_a6);
          end
          else if IntToTokenKind(IRC[node]) = tkSymDiff then
            xtensa_xor(reg_xtensa_a5, reg_xtensa_a5, reg_xtensa_a6);   { `><` }
          xtensa_s32i(reg_xtensa_a5, reg_xtensa_a4, i * 4);
        end;
        xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);  { result addr }
      end;

    IR_SET_CMP:
      begin
        { Compare two 32-byte sets. a10 = accumulated differences, a11 =
          subset-direction violations; a8 and a9 are the unaligned load's (mirrors riscv32 and aarch64, 8 words).
          The final 0/1 materialisation uses the branch idiom the comparison
          arms above use, because xtensa has neither sltiu nor a zero register. }
        IREmitNodeXtensa(IRA[node]);              { a2 = lhs addr }
        XtensaPushA2;
        IREmitNodeXtensa(IRB[node]);              { a2 = rhs addr }
        xtensa_mov(reg_xtensa_a3, reg_xtensa_a2); { a3 = rhs }
        XtensaPopA2;                              { a2 = lhs }
        xtensa_movi(reg_xtensa_a10, 0);            { differences }
        xtensa_movi(reg_xtensa_a11, 0);            { violations }
        for i := 0 to 7 do
        begin
          XtSetWordLoad(reg_xtensa_a4, reg_xtensa_a2, i * 4, XtensaAddrIsRagged(IRA[node]));   { lhs word }
          XtSetWordLoad(reg_xtensa_a5, reg_xtensa_a3, i * 4, XtensaAddrIsRagged(IRB[node]));   { rhs word }
          xtensa_xor(reg_xtensa_a6, reg_xtensa_a4, reg_xtensa_a5);
          xtensa_or(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a6);
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            xtensa_and(reg_xtensa_a6, reg_xtensa_a4, reg_xtensa_a5);
            xtensa_xor(reg_xtensa_a6, reg_xtensa_a6, reg_xtensa_a4);   { lhs and not rhs }
            xtensa_or(reg_xtensa_a11, reg_xtensa_a11, reg_xtensa_a6);
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            xtensa_and(reg_xtensa_a6, reg_xtensa_a4, reg_xtensa_a5);
            xtensa_xor(reg_xtensa_a6, reg_xtensa_a6, reg_xtensa_a5);   { rhs and not lhs }
            xtensa_or(reg_xtensa_a11, reg_xtensa_a11, reg_xtensa_a6);
          end;
        end;
        if IRC[node] = Ord(tkEq) then
          EmitAsmXtensa(['movi a4, 1','movi a6, 0','beq a10, a6, .done',
                         'movi a4, 0','.done:','mov a2, a4'])
        else if IRC[node] = Ord(tkNeq) then
          EmitAsmXtensa(['movi a4, 1','movi a6, 0','bne a10, a6, .done',
                         'movi a4, 0','.done:','mov a2, a4'])
        else if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkGe)) then
          EmitAsmXtensa(['movi a4, 1','movi a6, 0','beq a11, a6, .done',
                         'movi a4, 0','.done:','mov a2, a4'])
        else
        begin
          { tkLt / tkGt: proper = subset AND unequal. Two single-label blocks
            rather than one block with two branches to the same label — labels
            are scoped per EmitAsmXtensa call, and one shape per block is the
            shape every other arm in this file already uses. }
          EmitAsmXtensa(['movi a4, 1','movi a6, 0','beq a11, a6, .done',
                         'movi a4, 0','.done:']);
          EmitAsmXtensa(['movi a5, 1','movi a6, 0','bne a10, a6, .done',
                         'movi a5, 0','.done:']);
          xtensa_and(reg_xtensa_a2, reg_xtensa_a4, reg_xtensa_a5);
        end;
      end;

    IR_RTTI_REG:
      { a2 = the RTTI-registry address, through the -100 data-ref sentinel the
        linker fills in. One line, and it is the entire reason six `class of` /
        RTTI / LFM programs would not compile for xtensa — including
        lib/rtl/typinfo.pas itself, so anything that so much as USES typinfo
        failed here. Mirrors aarch64; x86-64 emits the same sentinel by hand.

        RISCV32 HAS THE SAME GAP and is not fixed here — it is not my lane's
        file. Filed as bug-a-rtti-reg-and-resources-are-missing-on-riscv32.
        Found by the sibling rule: this arm was ported from aarch64 rather than
        riscv32 precisely because riscv32 turned out not to have one, which is
        only visible if you check the arm you are copying FROM exists.
        devdocs/dev/normalise-dont-special-case }
      EmitLoadDataRefXtensa(reg_xtensa_a2, -100);

    IR_RESOURCES:
      { a2 = the resource-table address (-101 sentinel). Same arm, same gap,
        same two backends missing it. }
      EmitLoadDataRefXtensa(reg_xtensa_a2, -101);

    IR_SETLEN_DYN:
      begin
        { Nested / record-or-class-field SetLength via the portable
          PXXDynSetLen(slotAddr, n, desc). IRA = slot-address node, IRB =
          length; descriptor from the node metadata. Ported from riscv32; was an
          "unsupported node" error on xtensa, the single largest cause in the 66
          programs that would not compile for this target.

          A plain dyn-array SYMBOL target has to bypass IR_LEA, which
          dereferences a dynamic array's slot in every position — that would
          hand PXXDynSetLen the CURRENT handle instead of the slot address, and
          for a fresh (nil) array the helper's `arrSlot = nil` early exit makes
          `SetLength(a, 2)` silently do nothing.
          bug-a-riscv32-nested-dynamic-array-element-write-segfaults }
        savedLVW := InLValueWrite;
        InLValueWrite := True;
        if (IRKind[IRA[node]] = IR_LEA) and Syms[IRA[IRA[node]]].IsArray and
           (Syms[IRA[IRA[node]]].ArrLen = -1) then
        begin
          si := IRA[IRA[node]];
          EmitSlotAddrXtensa(reg_xtensa_a2, si);
          { var-array param: the frame slot holds the CALLER's slot address }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);
        end
        else
          IREmitNodeXtensa(IRA[node]);            { a2 = slot addr }
        InLValueWrite := savedLVW;
        argBase := XtSpillDepth;
        XtensaPushA2;                             { slot 0 = slotAddr }
        IREmitNodeXtensa(IRB[node]);              { a2 = n }
        XtensaPushA2;                             { slot 1 = n }
        EmitLoadDataRefXtensa(reg_xtensa_a2, GetOrAllocNodeDynDesc(node));
        XtensaPushA2;                             { slot 2 = desc }
        procIdx := FindProc('PXXDynSetLen');
        if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
        xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 0, 3));
        xtensa_l32i(XtensaArgRegN(1), reg_xtensa_sp, XtensaSlotOff(argBase, 1, 3));
        xtensa_l32i(XtensaArgRegN(2), reg_xtensa_sp, XtensaSlotOff(argBase, 2, 3));
        XtensaDropSlots(argBase, 3);
        EmitCallProc(procIdx);
      end;

    IR_DYNUNIQUE:
      begin
        { Load this level's data pointer. IRA = slot-address node, so one deref,
          in read AND write mode alike — a dynamic array is an FPC reference type
          at every depth, so there is no nested copy-on-write. Full note in
          ir_codegen.inc's IR_DYNUNIQUE
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).
          Ported from riscv32; was an "unsupported node" error on xtensa. }
        IREmitNodeXtensa(IRA[node]);              { a2 = slot addr }
        xtensa_l32i(reg_xtensa_a2, reg_xtensa_a2, 0);   { a2 = data pointer }
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC record copy: retain src's managed fields, release dest's, then
          move the bytes. Ported from riscv32; was an "unsupported node" error
          on xtensa, which is what blocks any record with a managed field from
          being copied by value on this target. }
        argBase := XtSpillDepth;
        IREmitNodeXtensa(IRB[node]);              { a2 = src }
        XtensaPushA2;                             { slot 0 = src }
        IREmitNodeXtensa(IRA[node]);              { a2 = dest }
        XtensaPushA2;                             { slot 1 = dest }
        { COM interface members: their own pass, source retained before the
          destination is released so `a := a` nets zero (see the x86-64 arm).
          Absent on the ESP profile, where FindProc simply answers -1.
          bug-a-a-record-copy-does-not-retain-an-interface-field }
        if RecordHasComIntfFields(IRC[node]) then
        begin
          procIdx := FindProc('PXXRecordRetainIntf');
          if procIdx >= 0 then
          begin
            xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
            EmitLoadDataRefXtensa(XtensaArgRegN(1),
              -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
          procIdx := FindProc('PXXRecordReleaseIntf');
          if procIdx >= 0 then
          begin
            xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
            EmitLoadDataRefXtensa(XtensaArgRegN(1),
              -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
        end;
        procIdx := FindProc('PXXRecordRetain');
        if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');
        xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
        EmitLoadDataRefXtensa(XtensaArgRegN(1),
          -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXRecordRelease');
        if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
        xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
        EmitLoadDataRefXtensa(XtensaArgRegN(1),
          -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        xtensa_l32i(XtensaArgRegN(0), reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
        xtensa_l32i(XtensaArgRegN(1), reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
        EmitLoadConstXtensa(XtensaArgRegN(2), Integer(IRIVal[node]));
        XtensaDropSlots(argBase, 2);
        EmitCallProc(procIdx);
      end;

    IR_NEG:
      if IsFloatXtensa(IntToTypeKind(IRTk[node])) then
      begin
        { Float negate = flip the IEEE sign bit (bit 63 of a Double = bit 31 of
          the hi word a3; bit 31 of a Single in a2), NOT an integer negate. Must
          precede the Is64Bit branch (Double is Is64Bit). }
        if IntToTypeKind(IRTk[node]) = tyDouble then
        begin
          EmitNode64Xtensa(IRA[node]);           { a2:a3 = double bits }
          EmitLoadConstXtensa(reg_xtensa_a8, Integer($80000000));
          xtensa_xor(reg_xtensa_a3, reg_xtensa_a3, reg_xtensa_a8);
        end
        else
        begin
          IREmitNodeXtensa(IRA[node]);           { a2 = single bits }
          EmitLoadConstXtensa(reg_xtensa_a8, Integer($80000000));
          xtensa_xor(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a8);
        end;
      end
      else if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
      begin
        EmitNode64Xtensa(IRA[node]);             { value -> a2:a3 }
        { negate: lo = 0-lo (borrow if lo<>0), hi = 0-hi-borrow }
        EmitAsmXtensa([
          'movi a8, 0',
          'movi a9, 0',
          'beq a2, a8, .nb',
          'movi a9, 1',
          '.nb:',
          'sub a2, a8, a2',
          'sub a3, a8, a3',
          'sub a3, a3, a9' ]);
      end
      else
      begin
        IREmitNodeXtensa(IRA[node]);
        xtensa_movi(reg_xtensa_a8, 0);
        xtensa_sub(reg_xtensa_a2, reg_xtensa_a8, reg_xtensa_a2);
      end;

    IR_NOT:
      if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
      begin
        EmitNode64Xtensa(IRA[node]);             { value -> a2:a3 }
        EmitAsmXtensa(['movi a8, -1', 'xor a2, a2, a8', 'xor a3, a3, a8']);
      end
      else if TypeIsOrdinal(IntToTypeKind(IRTk[node])) and
              (IntToTypeKind(IRTk[node]) <> tyBoolean) then
      begin
        { 32-bit integer/ordinal: bitwise complement (mirror i386/aarch64), not a
          boolean flip. }
        IREmitNodeXtensa(IRA[node]);
        xtensa_movi(reg_xtensa_a8, -1);
        xtensa_xor(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a8);
      end
      else
      begin
        IREmitNodeXtensa(IRA[node]);
        xtensa_movi(reg_xtensa_a8, 1);
        xtensa_xor(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a8);
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          slot-address node, IRB = new length. Address-based, so a record/var-
          param field needs no symbol reconstruction. Spill both args, then load
          into the ABI arg registers. }
        argBase := XtSpillDepth;
        IREmitNodeXtensa(IRA[node]);          { a2 = slot address }
        XtensaPushA2;                         { slot @ argBase }
        IREmitNodeXtensa(IRB[node]);          { a2 = n }
        XtensaPushA2;                         { n @ argBase+4 }
        procIdx := FindProc('PXXStrSetLen');
        if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_l32i(reg_xtensa_a10, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
          xtensa_l32i(reg_xtensa_a11, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
          XtensaDropSlots(argBase, 2);
        end
        else
        begin
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, XtensaSlotOff(argBase, 0, 2));
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, XtensaSlotOff(argBase, 1, 2));
          XtensaDropSlots(argBase, 2);
        end;
        EmitCallProc(procIdx);
      end;

    IR_SYSCALL:
      begin
        { A raw Linux syscall cannot be serviced on ANY xtensa configuration.
          Two arms, chosen by PROFILE -- exactly the dual-role shape riscv32
          already has. Under --platform=esp (bare or IDF/FreeRTOS) there is no
          kernel, so the op cannot succeed and answers -ENOSYS. Under a hosted
          posix profile there IS one (qemu-xtensa user mode), and the op is a
          real trap.

          The ESP arm came first (cf72dd641) and was written when xtensa had no
          hosted role at all; the header then said no xtensa spelling of this op
          could ever succeed. Adding the hosted profile falsified that, which is
          why it is a profile test now and not an architecture fact.

          So answer the way a kernel answers a syscall number it does not
          implement: -ENOSYS. That is PAL_ERR_UNSUPPORTED (-38, lib/rtl/
          platform.pas: "Linux ENOSYS, used as the portable 'not here'"), the
          same value the ESP PAL returns from its 33 refused entry points -- so
          this follows the PAL's precedent rather than inventing a convention,
          and -38 is independently the right answer because it IS the errno for
          "no such syscall".

          Erroring at codegen instead took a whole portable unit out of the
          target over a call that is statically unreachable there (lib/rtl/
          random.pas guards its tier 2 on SysGetRandom returning -1, so the
          call is dead on xtensa). Refusing at RUNTIME keeps genuinely
          reachable misuse detectable while letting unreachable calls compile
          away.

          This is NOT the IR_FRAME precedent (defs.inc:816), where xtensa Errors
          at lowering rather than lie with a plausible-looking pointer: there is
          no honest frame pointer to hand back on a windowed-register machine,
          whereas -ENOSYS is the honest answer here.

          The args are emitted and their values discarded -- they are arbitrary
          expressions and may have side effects.

          bug-a-xtensa-refuses-to-lower-an-unreachable-syscall }
        if TargetPlatform = PLATFORM_ESP then
        begin
          { ESP profile: no kernel under it, so answer -ENOSYS. Args are still
            emitted -- they are arbitrary expressions and may have side effects
            -- and their values discarded. }
          argNode := IRA[node];
          while argNode <> -1 do
          begin
            IREmitNodeXtensa(IRA[argNode]);
            argNode := IRB[argNode];
          end;
          if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
            EmitLoadConst64Xtensa(-38)
          else
            EmitLoadConstXtensa(reg_xtensa_a2, -38);
        end
        else
        begin
          { HOSTED (qemu-xtensa user mode): a real Linux syscall.

            The register map is NOT "the argument registers in order", and this
            is the one detail worth reading arch/xtensa/kernel/entry.S for
            rather than guessing:

              nr -> a2,  arg0 -> a6, arg1 -> a3, arg2 -> a4,
                         arg3 -> a5, arg4 -> a8, arg5 -> a9,   result -> a2

            a6 leading, then a3..a5, then a8/a9. Guessing a2..a7 in order puts
            arg0 in a3 and every syscall takes the wrong first argument -- which
            for write(2) is the fd, so it would look like it nearly worked.

            Args reach the registers via the expression stack rather than being
            loaded at computed offsets: XtensaPushA2/XtensaPopA2 are the one
            spelling correct under BOTH ABIs (windowed keeps sp fixed and walks
            XtSpillDepth; Call0 moves sp), so popping in reverse avoids
            open-coding two different offset schemes. }
          argNode := IRA[node]; nArgs := 0;
          while argNode <> -1 do
          begin
            IREmitNodeXtensa(IRA[argNode]);
            XtensaPushA2;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { Popped in reverse: last pushed is the highest-numbered argument.
            Nothing maps to a2, so the running pop register is never a target. }
          for i := nArgs - 2 downto 0 do
          begin
            XtensaPopA2;
            case i of
              0: xtensa_mov(reg_xtensa_a6, reg_xtensa_a2);
              1: xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
              2: xtensa_mov(reg_xtensa_a4, reg_xtensa_a2);
              3: xtensa_mov(reg_xtensa_a5, reg_xtensa_a2);
              4: xtensa_mov(reg_xtensa_a8, reg_xtensa_a2);
              5: xtensa_mov(reg_xtensa_a9, reg_xtensa_a2);
            end;
          end;
          XtensaPopA2;                                 { a2 = syscall number }
          xtensa_syscall;
          { the intrinsic is typed Int64 (a2:a3) -- sign-extend the 32-bit
            result, the same shape EmitNode64Xtensa uses. }
          EmitAsmXtensa(['movi a3, 0', 'bge a2, a3, .scp', 'movi a3, -1', '.scp:']);
        end;
      end;

    IR_ATOMIC:
      begin
        { Atomic read-modify-write on addr^, answering the OLD value.

          S32C1I is the whole ISA here: it stores only if the word still equals
          SCOMPARE1, and hands back the word it FOUND. So ADD and XCHG retry
          until what they read is what they replaced, and CAS is a single
          attempt by definition — a miss is a legal outcome, not a retry.

          Two things make this work that are not in the sequence:

          - ATOMCTL. Its reset value is 0, which means "raise an exception" for
            every memory class, so the first S32C1I traps into the ROM vector
            loop with no output at all. The bare entry now programs it (0x2A,
            internal operation for all three classes) beside CPENABLE — see
            pasparser_*.inc. This is what made the instruction look unimplemented:
            an assembler-built two-instruction .S faults identically, and one
            `wsr.atomctl` makes both run.
          - The branch offset. `xtensa_bne(s, t, off)` measures off from the
            BRANCH itself (EncodeXtensaBranch subtracts the 4 the ISA adds), so
            a retry over four 3-byte instructions is -12; -15 walks back into
            the pop sequence and spins forever.

          bug-s-xtensa-atomics-s32c1i-faults-on-esp32s3 }
        if (IRIVal[node] = ATOMIC_XCHG64) or (IRIVal[node] = ATOMIC_CAS64) or
           (IRIVal[node] = ATOMIC_ADD64) then
          Error('target xtensa: __pxxatomic_*64 not supported (32-bit target)');
        if not SocHasAtomicISA(TargetSoc) then
          Error('target xtensa: ' + SocName(TargetSoc) + ' has no atomic '
                + 'instruction (S32C1I is absent from its core config), so an '
                + 'atomic -- which the coroutine scheduler also uses -- cannot be '
                + 'emitted. It is single-core, so masking interrupts would be a '
                + 'correct atomic there, as on the esp32c3; that arm is not written '
                + 'yet: feature-a-esp32s2-atomics-by-interrupt-masking');
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeXtensa(IRA[argNode]);
          XtensaPushA2;
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        xtensa_memw;
        if IRIVal[node] = ATOMIC_CAS then
        begin
          XtensaPopA3; xtensa_mov(reg_xtensa_a4, reg_xtensa_a3);   { newval }
          XtensaPopA3; xtensa_mov(reg_xtensa_a6, reg_xtensa_a3);   { expected }
          XtensaPopA3; xtensa_mov(reg_xtensa_a5, reg_xtensa_a3);   { addr }
          xtensa_wsr_scompare1(reg_xtensa_a6);
          xtensa_s32c1i(reg_xtensa_a4, reg_xtensa_a5, 0);
          xtensa_mov(reg_xtensa_a2, reg_xtensa_a4);                { the word found }
        end
        else
        begin
          XtensaPopA3; xtensa_mov(reg_xtensa_a6, reg_xtensa_a3);   { val / delta }
          XtensaPopA3; xtensa_mov(reg_xtensa_a5, reg_xtensa_a3);   { addr }
          { retry: }
          XtensaWideBegin;   { the bne below counts four 3-byte instructions }
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_a5, 0);            { old }
          xtensa_wsr_scompare1(reg_xtensa_a2);
          if IRIVal[node] = ATOMIC_ADD then
            xtensa_add(reg_xtensa_a4, reg_xtensa_a2, reg_xtensa_a6)
          else
            xtensa_mov(reg_xtensa_a4, reg_xtensa_a6);
          xtensa_s32c1i(reg_xtensa_a4, reg_xtensa_a5, 0);
          xtensa_bne(reg_xtensa_a4, reg_xtensa_a2, -12);           { lost the race }
          XtensaWideEnd;
        end;
        xtensa_memw;
        { the intrinsic is typed Int64 (a2:a3) — sign-extend the 32-bit old
          value into the high word, the same way Trunc/Round do }
        EmitAsmXtensa(['movi a3, 0', 'bge a2, a3, .p', 'movi a3, -1', '.p:']);
      end;

    IR_ALLOCA:
      begin
        { Dynamic stack allocation: C VLAs and alloca(). The model is x86-64's
          (the block comment above EmitSaveCallerRspX64 in ir_codegen.inc), and
          the two ABIs need it in two different shapes.

          CALL0 moves sp for every expression push, exactly like riscv32, so it
          is riscv32's arm: a frame word holds where the expression stack
          starts; lower sp by the 16-rounded size, relocate everything between
          sp and that base down by the same amount, return the gap under it.

          WINDOWED keeps sp CONSTANT and addresses its spills and outgoing
          argument words at fixed offsets from sp, in a region the prologue
          reserves at [sp, sp + XtSpillMax) below the locals. So the live words
          [sp, sp + XtSpillDepth) are copied down with sp, and every offset the
          body already computed stays valid. The block cannot go at
          new sp + XtSpillDepth, because later pushes land there; it goes just
          above the WHOLE reserved region, at new sp + XtSpillMax. That number is
          final only after the body, so it is a literal PatchProcPrologue fills
          in (XtAllocaLit). XtSpillMax is not 16-aligned, so 16 bytes of slack
          are taken and the block is rounded up inside them.

          sp moves with MOVSP, not ADD. The caller's a0-a3 may already be
          spilled into the 16 bytes under the OLD sp; MOVSP raises the alloca
          exception in exactly that case and the handler reloads them, so the
          next spill lands under the new sp. sp moves BEFORE the copy because
          IDF's interrupt entry saves context below sp, which makes anything
          under sp scratch at every instruction.
          feature-a-port-alloca-to-xtensa }
        IREmitNodeXtensa(IRA[node]);                       { a2 = size }
        xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, 15);
        xtensa_movi(reg_xtensa_a3, -16);
        xtensa_and(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);  { rounded }
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, 16);   { alignment slack }
          xtensa_mov(reg_xtensa_a4, reg_xtensa_sp);        { a4 = old sp }
          xtensa_sub(reg_xtensa_a3, reg_xtensa_sp, reg_xtensa_a2);
          xtensa_movsp(reg_xtensa_sp, reg_xtensa_a3);
          for i := 0 to XtSpillDepth div 4 - 1 do
          begin
            xtensa_l32i(reg_xtensa_a5, reg_xtensa_a4, 4 * i);
            xtensa_s32i(reg_xtensa_a5, reg_xtensa_sp, 4 * i);
          end;
          if CurProc < 0 then
            EmitLoadConstXtensa(reg_xtensa_a3, XtSpillLimit)  { main: fixed reserve }
          else
          begin
            if XtAllocaLitCount > High(XtAllocaLit) then
              Error('target xtensa: more than 64 alloca sites in one routine');
            XtensaEmitLitHeader;
            XtAllocaLit[XtAllocaLitCount] := CodeLen;
            Inc(XtAllocaLitCount);
            EmitI32(0);                                    { XtSpillMax, patched }
            xtensa_l32r(reg_xtensa_a3, $FFFF);
          end;
          xtensa_add(reg_xtensa_a2, reg_xtensa_sp, reg_xtensa_a3);
          xtensa_addi(reg_xtensa_a2, reg_xtensa_a2, 15);
          xtensa_movi(reg_xtensa_a3, -16);
          xtensa_and(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);  { a2 = block }
        end
        else
        begin
          if XtAllocaBaseOff = 0 then
            Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
                + 'IREmitMachineCodeXtensa''s body-entry scan did not see this node');
          xtensa_sub(reg_xtensa_sp, reg_xtensa_sp, reg_xtensa_a2);  { sp -= size }
          if CurProc < 0 then
            EmitLoadGlobAddrXtensa(reg_xtensa_a8, XtAllocaBaseOff)
          else
            EmitFrameAddrXtensa(reg_xtensa_a8, XtAllocaBaseOff);
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_a8, 0);     { old base }
          xtensa_sub(reg_xtensa_a3, reg_xtensa_a3, reg_xtensa_a2);  { new base }
          xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, 0);
          xtensa_mov(reg_xtensa_a4, reg_xtensa_sp);         { dst cursor }
          xtensa_add(reg_xtensa_a5, reg_xtensa_sp, reg_xtensa_a2);  { src = old sp }
          { Whole words only (every push is 4 bytes), so dst lands exactly on the
            new base and BEQ terminates; tested first, so an empty region copies
            nothing. }
          i := CodeLen;
          xtensa_beq(reg_xtensa_a4, reg_xtensa_a3, 4);     { patched below }
          xtensa_l32i(reg_xtensa_a6, reg_xtensa_a5, 0);
          xtensa_s32i(reg_xtensa_a6, reg_xtensa_a4, 0);
          xtensa_addi(reg_xtensa_a4, reg_xtensa_a4, 4);
          xtensa_addi(reg_xtensa_a5, reg_xtensa_a5, 4);
          xtensa_j(i - CodeLen);
          Patch24(i, EncodeXtensaBranch(1, reg_xtensa_a4, reg_xtensa_a3, CodeLen - i));
          xtensa_mov(reg_xtensa_a2, reg_xtensa_a3);         { a2 = the block }
        end;
      end;

    IR_ASM:
      begin
        { GNU C inline asm (CAsmBuildBlockXtensa, cparser.inc): IRIVal is its
          binding block + 1. Each input is loaded from its temporary through
          a2 into its pinned register (a3..a6, a10, a11 -- the load helper
          touches only a2, a8, a9), the lines replay below, and each output
          is stored back through a2. }
        if IRIVal[node] > 0 then
        begin
          asmBlk := Integer(IRIVal[node]) - 1;
          { straight into each register, by a load that touches nothing
            else: register variables may pin a2, a8 and a9 too }
          for asmK := CAsmA64BlkFirst[asmBlk] to CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] - 1 do
            EmitLoadVarOwnXtensa(CAsmA64BindReg[asmK], CAsmA64BindSym[asmK]);
        end;
        { Inline asm block: replay the parse-time-captured text lines
          (AsmParseBodyTextXtensa, asmenc.inc) through the xtensa text engine.
          Emitting here, at final code positions, makes label fixups, the L32R
          literal pool and @glob/@data relocations natively correct — no
          AsmBytes-offset rebase like the x86-64 path needs. Labels are scoped
          to the block. }
        AsmXtensaBlockBegin;
        for i := IRA[node] to IRA[node] + IRB[node] - 1 do
          AsmXtensaProcessInlineLine(i);
        AsmXtensaBlockResolve;
        if IRIVal[node] > 0 then
        begin
          asmBlk := Integer(IRIVal[node]) - 1;
          { an output in a2 (a register variable) is stored first, before
            a2 carries the others }
          for asmPass := 0 to 1 do
            for asmK := CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] to
                        CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] + CAsmA64BlkOut[asmBlk] - 1 do
              if Ord(CAsmA64BindReg[asmK] <> reg_xtensa_a2) = asmPass then
              begin
                if CAsmA64BindReg[asmK] <> reg_xtensa_a2 then
                  xtensa_mov(reg_xtensa_a2, CAsmA64BindReg[asmK]);
                EmitStoreVarXtensa(CAsmA64BindSym[asmK]);
              end;
        end;
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): pfrom -> a2, pto -> a3, call0 the stub that
          coroutine_emit.inc emits. riscv32's arm is the model; the register
          pair and the spill window are xtensa's, taken from IR_SET_SIGNAL
          below, which has the same two-argument shape.

          THIS ARM AND THE STUB ARM LAND TOGETHER, AND THE ORDER IS NOT A
          PREFERENCE. A lowering without a stub calls CoSwitchAddr = 0, which on
          this backend is offset 0 of .text — the program entry — reached from
          inside user code, so the failure is a hang or a re-entered program
          rather than a diagnostic. Until today the ONLY thing preventing that
          was this node being unsupported here, which is what
          coroutine_emit.inc's tail comment predicted would stop being true the
          moment a backend gained a lowering. It has. The guard that replaced it
          is the windowed refusal in that file: this arm is reached only when a
          stub was emitted, because EmitCoroutineRuntime errors on every xtensa
          configuration it does not implement.

          NO RUNTIME GUARD IS NEEDED HERE -- compare IR_SET_SIGNAL below,
          which has to ask TargetHasSignalRuntime because its stub is emitted
          on some xtensa builds and not others. EmitCoroutineRuntime emits a
          stub for BOTH ABIs (windowed since 2026-09-24), so any build that
          reaches this node has one; the ABI decides only how it is called.
          feature-a-coswitch-for-xtensa-and-riscv32-the-scheduler-has-no-context-switch-there }
        argNode := IRA[node];                           { IR_ARG pfrom }
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          { WINDOWED: CALL8, arguments in a10/a11 (the stub's a2/a3), and the
            spill through the expression stack, which keeps sp constant --
            moving a1 here would make a window overflow read a stale caller-sp
            out of [a1-12]. The stub is coroutine_emit.inc's windowed arm. }
          IREmitNodeXtensa(IRA[argNode]);               { a2 = pfrom }
          XtensaPushA2;
          argNode := IRB[argNode];                      { IR_ARG pto }
          IREmitNodeXtensa(IRA[argNode]);               { a2 = pto }
          XtensaPopA3;                                  { a3 = pfrom }
          xtensa_mov(reg_xtensa_a10, reg_xtensa_a3);
          xtensa_mov(reg_xtensa_a11, reg_xtensa_a2);
          EmitXtensaCall8ToCode(CoSwitchAddr);
          Exit;
        end;
        IREmitNodeXtensa(IRA[argNode]);                 { a2 = pfrom }
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -16);
        xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, 0);   { spill pfrom }
        argNode := IRB[argNode];                        { IR_ARG pto }
        IREmitNodeXtensa(IRA[argNode]);                 { a2 = pto }
        xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);       { a3 = pto }
        xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, 0);   { a2 = pfrom }
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 16);
        EmitXtensaCallToCode(CoSwitchAddr);
      end;

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): a2 = sig, a3 = handler -> the sethook
          stub (stores the hook slot, falls through into the installer).
          riscv32's arm is the model; the register pair is xtensa's.

          THE GUARD IS NOT DECORATION. Reaching here with no runtime emitted
          would call SigSetHookAddr, which is 0 -- a jump to offset 0 of .text,
          i.e. the program entry, from inside user code. That is a hang or a
          re-entered program, not a diagnostic, and it is reachable two ways:
          the WINDOWED ABI (EmitSignalRuntimeXtensa is Call0-only) and any ESP
          platform build. Both are exactly what TargetHasSignalRuntime answers. }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        if not TargetHasSignalRuntime then
          Error('SetSignalHandler needs a signal runtime, which this build has none of'
                + ' (xtensa installs one only on --platform=posix with the Call0 ABI)');
        IREmitNodeXtensa(IRB[node]);                 { a2 = handler address }
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -16);
        xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, 0);
        IREmitNodeXtensa(IRA[node]);                 { a2 = signal number }
        xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, 0);   { a3 = handler }
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 16);
        EmitXtensaCallToCode(SigSetHookAddr);
      end;

    IR_PROCADDR:
      begin
        { @proc -> a2 = the routine's absolute code address, via an inline
          L32R literal patched to entry+BodyAddr by the ELF writer (same
          fixup as riscv32's auipc+literal shape). }
        { An EXTERNAL has no BodyAddr to patch, so it takes the shared
          external-address path instead -- the same literal the external CALL
          uses, relocated against the UND symbol.
          bug-a-the-address-of-an-external-routine-is-refused-on-i386-and-xtensa }
        if ProcExternal[IRA[node]] then
        begin
          EmitExternalProcAddr(IRA[node]);
          Exit;
        end;
        XtensaEmitLitHeader;
        if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
        ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
        ProcAddrFix[ProcAddrFixCount].ProcIdx := IRA[node];
        Inc(ProcAddrFixCount);
        EmitI32(0);                       { literal: absolute proc addr (patched) }
        xtensa_l32r(reg_xtensa_a2, $FFFF);
      end;

    IR_CALL_IND:
      begin
        { The signature's proc index, or -1 when the callee's shape is unknown.
          This arm did not read it until the argument classifier below needed it,
          so `procIdx` here held whatever the PREVIOUS case arm had left in it --
          a shared local across a 3000-line case statement. Reading it segfaulted
          the compiler the first time anything asked (Procs[garbage].ParamCount),
          which is the good failure; the same stale read guarded by a plausible
          bound would have miscompiled quietly. }
        procIdx := Integer(IRIVal[node]);
        { AGGREGATE / FROZEN-STRING RESULT. THE TWO ABIS DISAGREE ABOUT WHAT THE
          HIDDEN DESTINATION IS, and this is the whole difficulty: on Call0 it
          is NOT an argument -- it rides in a8 and the callee prologue stashes
          it from there -- while windowed has no register that survives the
          call8 rotation, so it travels as the implicit FIRST argument word and
          every real argument shifts up one. Both are the direct path's
          convention (see EmitAggregateDestStash in symtab.inc); an indirect
          call must not invent a third.

          ON CALL0 THE CALLEE ADDRESS MOVES FROM a8 TO a9, in BOTH arms rather
          than only the aggregate one. a8 is the hidden-destination register
          here, so an indirect call returning an aggregate would have loaded the
          callee over the destination pointer. Fixing that only in the arm that
          needs it would leave one spelling of the collision live, which is the
          arm that stays broken; a9 is caller-saved and free at this point.
          bug-a-riscv32-and-xtensa-still-refuse-aggregate-results-via-virtual-and-indirect-calls-under-a-done-ticket }
        if (IRCallDest[node] >= 0) and (XtensaABI = XTENSA_ABI_CALL0) then
        begin
          IREmitNodeXtensa(IRCallDest[node]);   { a2 = hidden dest addr }
          XtensaPushA2;                         { deepest, BELOW the callee word }
        end;
        { Indirect call through a proc-typed value (e.g. the PXXDivZeroHook
          runtime hook). v1 mirrors arm32: scalar word args only (no by-value
          Int64/float marshalling through a proc pointer yet). Spill the callee
          first, then the arg words, load the ABI arg registers from the slots,
          load the callee into a9 (Call0) or a8 (windowed), and callx8/callx0
          through it.

          argBase is taken HERE, after any Call0 destination push, so it still
          names the callee word: windowed reads its argument block from
          argBase + 4 and never takes the push above. }
        argBase := XtSpillDepth;
        IREmitNodeXtensa(IRA[node]);          { a2 = callee address }
        XtensaPushA2;                         { callee @ argBase (call0: deepest) }
        nArgs := 0;
        if (C32RecRet(procIdx) <> 0) and (IRCallDest[node] < 0) then
          Error('compiler error: an xtensa call through a pointer returns a struct without a destination');
        if (IRCallDest[node] >= 0) and (XtensaABI = XTENSA_ABI_WINDOWED) and (C32RecRet(procIdx) <= 0) then
        begin
          IREmitNodeXtensa(IRCallDest[node]);   { a2 = hidden dest addr }
          XtensaPushA2;                         { argument word 0 -> callee a2 }
          nArgs := 1;
        end
        else if (C32RecRet(procIdx) < 0) and (XtensaABI = XTENSA_ABI_CALL0) then
        begin
          xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, 4);   { the destination, under the callee }
          XtensaPushA2;                         { a C routine: argument word 0 }
          nArgs := 1;
        end;
        argNode := IRB[node];
        i := -Integer(IRC[node]);   { PARAMETER index (-1 = a method pointer's
                    Self) -- nArgs counts WORDS and the two diverge
                    the moment one argument occupies two of them }
        while argNode <> -1 do
        begin
          XtensaPushArgByClass(procIdx, i, argNode, nArgs);   { every class; see the routine }
          Inc(i);
          argNode := IRB[argNode];
        end;
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          XtensaLoadArgRegsWindowed(argBase + 4, nArgs);
          XtL32iFar(reg_xtensa_a8, reg_xtensa_sp, XtCallSpExtra + argBase);  { callee }
          XtSpillDepth := argBase;
          xtensa_callx8(reg_xtensa_a8);
          XtensaCallDoneWindowed;
          if C32RecRet(procIdx) = 0 then
            xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
          if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a11);
        end
        else
        begin
          { Call0: moving-sp pushes — arg i sits at (nArgs-1-i)*4, the callee
            deepest at nArgs*4. Overflow words stay allocated across the call
            (they are the callee's incoming stack args) and are freed after. }
          XtensaLoadArgRegsCall0(nArgs);
          XtL32iFar(reg_xtensa_a9, reg_xtensa_sp, nArgs * 4);    { callee }
          { The destination is loaded BEFORE the sp adjustment below, because in
            the <= 6 arm that adjustment happens before the call. }
          if (IRCallDest[node] >= 0) and (C32RecRet(procIdx) = 0) then
            XtL32iFar(reg_xtensa_a8, reg_xtensa_sp, (nArgs + 1) * 4);  { dest }
          { (a C struct result's destination stays: XtensaCRetFinish pops it) }
          if nArgs > 6 then
          begin
            xtensa_callx0(reg_xtensa_a9);
            if (IRCallDest[node] >= 0) and (C32RecRet(procIdx) = 0) then
              XtensaAddSp((nArgs + 2) * 4)
            else
              XtensaAddSp((nArgs + 1) * 4);
          end
          else
          begin
            if (IRCallDest[node] >= 0) and (C32RecRet(procIdx) = 0) then
              XtensaAddSp((nArgs + 2) * 4)
            else
              XtensaAddSp((nArgs + 1) * 4);
            xtensa_callx0(reg_xtensa_a9);
          end;
        end;
        if C32RecRet(procIdx) <> 0 then XtensaCRetFinish(procIdx, IRCallDest[node]);
      end;

    IR_VIRTUAL_CALL:
      begin
        { AGGREGATE / FROZEN-STRING RESULT, same split as IR_CALL_IND above: on
          Call0 the destination is not an argument and rides in a8; on windowed
          it IS argument word 0, so SELF SHIFTS FROM a10 TO a11 and the VMT read
          has to follow it. That shift is the part worth stating -- the VMT
          pointer is read from [Self], and reading it from a10 when Self is in
          a11 dispatches through the hidden destination pointer instead, which
          is a wild call rather than a wrong answer.

          On Call0 the dispatch target moves from a8 to a9 for the same reason
          the callee did in IR_CALL_IND: a8 is the destination register here.
          bug-a-riscv32-and-xtensa-still-refuse-aggregate-results-via-virtual-and-indirect-calls-under-a-done-ticket }
        if (IRCallDest[node] >= 0) and (XtensaABI = XTENSA_ABI_CALL0) then
        begin
          IREmitNodeXtensa(IRCallDest[node]);   { a2 = hidden dest addr }
          XtensaPushA2;                         { deepest, BELOW Self }
        end;
        { VMT dispatch. IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot.
          Word-push args (Self = word 0, deepest on Call0), load the arg
          registers, read the VMT pointer from [Self], call through
          [VMT + slot*8] (8-byte data slots, address in the low word — mirrors
          riscv32/arm32). }
        argBase := XtSpillDepth;
        nArgs := 0;
        if (IRCallDest[node] >= 0) and (XtensaABI = XTENSA_ABI_WINDOWED) then
        begin
          IREmitNodeXtensa(IRCallDest[node]);   { a2 = hidden dest addr }
          XtensaPushA2;                         { argument word 0; Self becomes word 1 }
          nArgs := 1;
        end;
        procIdx := IRC[node];
        argNode := IRA[node];
        i := 0;   { PARAMETER index; Self is parameter 0, so the counter starts
                    there exactly as the direct path's does. nArgs counts WORDS
                    and additionally carries the windowed hidden-dest word, which
                    is why the two cannot be one variable. }
        while argNode <> -1 do
        begin
          XtensaPushArgByClass(procIdx, i, argNode, nArgs);   { every class; see the routine }
          Inc(i);
          argNode := IRB[argNode];
        end;
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          XtensaLoadArgRegsWindowed(argBase, nArgs);
          XtSpillDepth := argBase;
          { Self is word 0 normally, word 1 when the destination took word 0. }
          if IRCallDest[node] >= 0 then
            xtensa_l32i(reg_xtensa_a8, reg_xtensa_a11, 0)             { VMT ptr from [Self] }
          else
            xtensa_l32i(reg_xtensa_a8, reg_xtensa_a10, 0);            { VMT ptr from [Self] }
          XtLoadVmtSlot(reg_xtensa_a8, Integer(IRIVal[node]));
          xtensa_callx8(reg_xtensa_a8);
          XtensaCallDoneWindowed;
          xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);
          if Is64BitXtensa(IntToTypeKind(IRTk[node])) then
            xtensa_mov(reg_xtensa_a3, reg_xtensa_a11);
        end
        else
        begin
          XtensaLoadArgRegsCall0(nArgs);
          { Destination loaded before the sp adjustment, which in the <= 6 arm
            happens before the call. }
          if IRCallDest[node] >= 0 then
            xtensa_l32i(reg_xtensa_a8, reg_xtensa_sp, nArgs * 4);     { dest, deepest }
          if nArgs <= 6 then
          begin
            if IRCallDest[node] >= 0 then
              XtensaAddSp((nArgs + 1) * 4)
            else
              XtensaAddSp(nArgs * 4);
          end;
          xtensa_l32i(reg_xtensa_a9, reg_xtensa_a2, 0);               { VMT ptr from [Self] }
          XtLoadVmtSlot(reg_xtensa_a9, Integer(IRIVal[node]));
          xtensa_callx0(reg_xtensa_a9);
          { Overflow words are the callee's incoming stack args: free after. }
          if nArgs > 6 then
          begin
            if IRCallDest[node] >= 0 then
              XtensaAddSp((nArgs + 1) * 4)
            else
              XtensaAddSp(nArgs * 4);
          end;
        end;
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
          EmitLoadVariantAddrXtensa(IRB[node]);          { a2 = src addr }
          EmitVarHelperCallXtensa('PXXVarRetain');
          XtensaPushA2;                                  { save src }
          IREmitNodeXtensa(IRA[node]);                   { a2 = dest addr }
          { ReleasePayload, not Clear: Clear zeroes the 16 slot bytes, and when
            src and dest alias that wipes what the copy below is about to read —
            `v := v` came back Empty.
            bug-a-a-variant-assigned-to-itself-becomes-empty }
          EmitVarHelperCallXtensa('PXXVarReleasePayload');
          { src is popped AFTER the call, not held in a register across it:
            Call0 treats a3 as caller-saved and the windowed call rotates
            a8-a15 out, so nothing but the expression stack survives. }
          XtensaPopA3;                                   { a3 = src }
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_a3, 0);  xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 0);
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_a3, 4);  xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 4);
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_a3, 8);  xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 8);
          xtensa_l32i(reg_xtensa_a8, reg_xtensa_a3, 12); xtensa_s32i(reg_xtensa_a8, reg_xtensa_a2, 12);
        end
        else
        begin
          j := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer — defs.inc's
            VT_CALLABLE_TAG; the x86-64 arm carries the full note. }
          if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
          EmitVariantPayloadXtensa(IRB[node], tk);
          IREmitNodeXtensa(IRA[node]);                   { a2 = dest addr }
          EmitVariantFillXtensa(j, tk);
        end;
      end;

    IR_VAR_BOX:
      begin
        { Box a scalar into a temp variant (IRA = temp addr); addr -> a2. }
        tk := IntToTypeKind(IRC[node]);
        j := VariantTagForTk(tk, 'Variant operand');
        if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
        EmitVariantPayloadXtensa(IRB[node], tk);
        IREmitNodeXtensa(IRA[node]);                     { a2 = temp addr }
        EmitVariantFillXtensa(j, tk);                    { leaves addr in a2 }
      end;

    IR_VAR_BINOP:
      begin
        { PXXVarBinOp(dest, left, right, opTk, isCompare) — five words. Built in
          a2-a6 (the Call0 argument registers, in order) and copied up to
          a10-a14 for the windowed ABI, which is what call8 rotates into the
          callee's a2-a7. Five is inside both ABIs' register-argument range, so
          nothing spills to the outgoing-argument area. }
        sgn := IntToTypeKind(IRTk[node]) = tyBoolean;
        IREmitNodeXtensa(IRA[node]);                     { a2 = left addr }
        XtensaPushA2;
        IREmitNodeXtensa(IRB[node]);                     { a2 = right addr }
        xtensa_mov(reg_xtensa_a4, reg_xtensa_a2);        { a4 = right }
        XtensaPopA3;                                     { a3 = left }
        if sgn then
          xtensa_movi(reg_xtensa_a2, 0)                  { compare: dest unused }
        else
          EmitLoadGlobAddrXtensa(reg_xtensa_a2, Integer(IRIVal[node]));  { dest temp }
        EmitLoadConstXtensa(reg_xtensa_a5, IRC[node]);   { a5 = opTk }
        if sgn then xtensa_movi(reg_xtensa_a6, 1)
        else xtensa_movi(reg_xtensa_a6, 0);              { a6 = isCompare }
        if XtensaABI = XTENSA_ABI_WINDOWED then
        begin
          xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
          xtensa_mov(reg_xtensa_a11, reg_xtensa_a3);
          xtensa_mov(reg_xtensa_a12, reg_xtensa_a4);
          xtensa_mov(reg_xtensa_a13, reg_xtensa_a5);
          xtensa_mov(reg_xtensa_a14, reg_xtensa_a6);
        end;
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
        if XtensaABI = XTENSA_ABI_WINDOWED then
          xtensa_mov(reg_xtensa_a2, reg_xtensa_a10);     { result }
      end;

    else
      Error('target xtensa: unsupported node in IR codegen: ' + IROpName(IRKind[node]));
  end;
end;

procedure EmitSignalRuntimeXtensa;
{ Libc-free signal support, hosted xtensa Linux, Call0 only (feature-signal-handlers;
  x86-64 = b336, aarch64 = b370, riscv32 = the model this is ported from).

  EVERY NUMBER AND EVERY ABI FACT BELOW WAS MEASURED under qemu-xtensa, because
  none of them are in the tree and xtensa carries its OWN syscall table -- write
  is 13, not the generic 64. Recalling them would have compiled, linked, run, and
  done something else. See addenda 4-6 of
  ruling-the-xtensa-signal-exclusion-is-keyed-on-arch-and-the-premise-expired.

    rt_sigaction  226   pinned by a WORKING install, not by an errno signature
    sigaltstack   224   installed a real altstack and read it back
    kill          123   the only candidate accepting a non-positive pid
    getpid        120   see the caveat at its use -- one of three, indistinguishable here

  Contract, measured, and it is riscv32's rather than i386/arm32's:

  - **No SA_RESTORER.** struct sigaction is { handler(0), flags(4), mask(8,12) },
    16 bytes on ILP32, sigsetsize 8. The kernel supplies the return path itself.
  - **Returning from the handler works.** `ret` out of a Call0 handler unwinds.
    (The first probe of this said otherwise and was confounded: SIGSEGV is blocked
    inside its own handler, so a re-fault force-kills whether the return path works
    or not. With SA_NODEFER: three entries, exit 0.)
  - **The kernel enters a plain Call0 proc.** xtensa userland is conventionally
    windowed and setup_frame is written for it, so this was the risk that decided
    whether this ticket was a session or a campaign. It holds.
  - Handler entry: a2 = sig, a3 = siginfo_t*, a4 = ucontext_t*, a0 = return address.
  - Syscall map (NOT "argument registers in order" -- see the IR_SYSCALL arm):
    nr -> a2, arg0 -> a6, arg1 -> a3, arg2 -> a4, arg3 -> a5, result -> a2.

  WINDOWED IS DELIBERATELY EXCLUDED and the caller gates it. **THE REASON THIS
  COMMENT USED TO GIVE IS RETIRED -- do not cite it.** It said "a windowed
  unwind needs the register windows spilled first, which is the same reason
  TargetHasProcCleanupFrame is Call0-only", and on 2026-09-04 the windowed
  unwind got its spill and that predicate stopped being Call0-only.

  What actually remains is narrower and is UNMEASURED: this stub is Call0 code.
  It ends in RET, treats a0 as a plain return address, and was written against
  a Call0 frame -- so whether it works when the enclosing program is windowed
  is a question nobody has run, not a known no. Its own entry handling is
  already ABI-independent (the kernel enters a handler with the call4
  convention whatever the handler was compiled with, which the note below
  measured), so the remaining work may be small.

  Owner for that question:
  feature-a-a-signal-runtime-for-HOSTED-xtensa-the-exclusion-predates-the-profile.
  Call0 is the DEFAULT ABI (compiler.pas:862), so this serves the default path,
  not a corner.

  Two layout constraints, both enforced by the encoders rather than by care:

  1. Conditional branches encode an EIGHT-BIT displacement (-128..127,
     XtensaRelCheck). Every short branch below is paired with a long `j` where the
     span could grow. If a future edit pushes one past the range the encoder
     RAISES -- it does not truncate, since
     bug-a-xtensa-pc-relative-encoders-silently-truncate-an-out-of-range-offset.
  2. Each EmitLoadGlobAddrXtensa injects ~12 bytes of literal header INTO those
     spans. Adding one inside a branch span is how the range gets exceeded.

  The sig is parked in the FRAME rather than a callee-saved register across the
  hook call: a12-a15 are callee-saved by convention, but the hook is arbitrary
  compiled Pascal and the frame slot costs one load to be independent of it. }
var
  jmpOver, dispatchAt, bNoSi, jSt, bLo, bHi, bHook, jDfl, jDflOut, outAt,
  c0At, padTo, delta: Integer;
begin
  jmpOver := CodeLen; xtensa_j(0);            { skip the blob; patched at the end }

  { ---------------- dispatch ---------------- }
  XtensaAlignCode4;
  SigDispatchAddr := CodeLen;
  dispatchAt := CodeLen;

  { THE KERNEL ENTERS A SIGNAL HANDLER WITH THE CALL4 CONVENTION, NOT CALL0, and
    it does so whatever ABI the handler was compiled with -- setup_frame is
    written for windowed userland and there is no flag that turns it off. This
    stub's first version assumed a plain Call0 entry (a0 = return address,
    a2/a3/a4 = sig/siginfo/ucontext) and it was WRONG on every one of the four:

      MEASURED at handler entry under qemu-xtensa (`qemu-xtensa -d cpu`, the
      register dump at the fault, whose a4/a6/a7 the stub had not yet touched):

        a0 = 00000000    NOT a return address -- `ret` jumped to 0
        a4 = 60801000    return address, with the CALL4 WINDOW-INCREMENT BITS
                         in the top two: ra = a4 and $3FFFFFFF = 20801000, the
                         kernel's rt_sigreturn trampoline
        a6 = 0000000f    the signal (SIGTERM), where a2 was assumed
        a7 = 080ab600    siginfo*, where a3 was assumed (and a3 was 0, so the
                         defensive nil check silently took the no-siginfo arm)
        a8 =             ucontext*, where a4 was assumed

    Every one of those reads a plausible wrong value rather than faulting at the
    mistake: sig 0 fell out of the 1..64 bounds check, siginfo nil zeroed
    si_code/si_addr, and the only visible symptom was a SIGSEGV one instruction
    after the stub was already finished. The dead-code note this runtime landed
    with said its Call0-entry claim was "the risk that decided whether this
    ticket was a session or a campaign"; it was measured with a hand-written
    probe rather than through this stub, and it did not hold.

    Masking a4 with $3FFFFFFF discards the two window bits the kernel packed in
    (`areg[4] = (ra & 0x3fffffff) | 0x40000000`), which is exactly what RETW
    reconstructs from the PC. It loses ra's own top two bits -- correct for a
    hosted Linux image, where text, vdso and stack all live in the low 1 GiB. }
  xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -16);
  EmitLoadConstXtensa(reg_xtensa_a10, $3FFFFFFF);
  xtensa_and(reg_xtensa_a10, reg_xtensa_a4, reg_xtensa_a10);
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_sp, 0);     { kernel return address }
  xtensa_s32i(reg_xtensa_a6, reg_xtensa_sp, 8);      { sig, in the frame }
  xtensa_mov(reg_xtensa_a3, reg_xtensa_a7);          { siginfo*, in a3 from here }
  xtensa_mov(reg_xtensa_a11, reg_xtensa_a8);         { ucontext*, before a8 becomes
                                                       EmitLoadGlobAddr's scratch }

  { THE SIGNAL NUMBER FOR __pxxSigNum, AND XTENSA WAS THE ONE BACKEND THAT NEVER
    STORED IT. defs.inc's own declaration says "all five hosted targets park it
    as of 2026-08-31" -- x86-64, i386, arm32, aarch64, riscv32 -- and posix
    xtensa is a SIXTH that arrived afterwards and was never added to that sweep.
    What used to cover it was the intrinsic REFUSING on any target that did not
    park the slot; that refusal is alive but asks TargetHasSignalRuntime, which
    asks the PLATFORM, so `--platform=posix` passes the gate and the store was
    simply absent. The failure is the one that declaration predicts in its own
    words -- __pxxSigNum answers 0, "which would have sent every signal to
    handler 0" -- and it is SILENT rather than wrong: 0 fails the trampoline's
    `n >= 1` bounds check, so signals.pas drops every delivery and the handler
    never runs. Measured: lib_signals_fpc reports
    `per-signal-number=FAIL usr1=0 usr2=0 other=0` on xtensa and OK on the other
    five, and the process SURVIVES a SIGUSR1 whose default action is terminate,
    so the install and the stub were both working and only the number was lost.
    That row does not run here -- the tier's cross loop is i386/arm32/aarch64/
    riscv32 and xtensa is not in it.
    a6 still holds the kernel's sig argument (it was parked at sp+8 above and
    nothing since has touched it), and a11 has already captured ucontext*, so
    a8 is free to be EmitLoadGlobAddr's scratch. Stored before BSS_SIG_CTX, the
    same order riscv32 and aarch64 use. }
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_NUM);
  xtensa_s32i(reg_xtensa_a6, reg_xtensa_a8, 0);

  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_CTX);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 0);     { ucontext* for __pxxSigContext }
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_INFO);
  xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, 0);      { siginfo*, for SA_SIGINFO C handlers }

  { siginfo_t is { si_signo(0), si_errno(4), si_code(8), union }. The union is
    pointer-aligned, so on ILP32 the preamble is NOT padded and si_addr sits at
    12 -- riscv32's offsets, not the 64-bit targets'. a3 nil is defensive. }
  xtensa_movi(reg_xtensa_a10, 0);
  bNoSi := CodeLen; xtensa_beq(reg_xtensa_a3, reg_xtensa_a10, 0);
  xtensa_l32i(reg_xtensa_a10, reg_xtensa_a3, 8);     { si_code }
  xtensa_l32i(reg_xtensa_a11, reg_xtensa_a3, 12);    { si_addr }
  jSt := CodeLen; xtensa_j(0);
  { .nosi -- a10 is already 0 from the compare }
  Patch24(bNoSi, EncodeXtensaBranch(1, reg_xtensa_a3, reg_xtensa_a10, CodeLen - bNoSi));
  xtensa_movi(reg_xtensa_a11, 0);
  { .st }
  Patch24(jSt, EncodeXtensaJ(CodeLen - jSt));
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_CODE);
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 0);
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_ADDR);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 0);

  { bounds 1 <= sig <= 64, as two SIGNED compares: xtensa has no bgeu/bltu
    encoder in-tree and adding one is a shared-file change this lane does not
    hold. Signed is exact here because sig arrives from the kernel. }
  xtensa_l32i(reg_xtensa_a2, reg_xtensa_sp, 8);
  xtensa_movi(reg_xtensa_a11, 1);
  bLo := CodeLen; xtensa_blt(reg_xtensa_a2, reg_xtensa_a11, 0);
  xtensa_movi(reg_xtensa_a11, 65);
  bHi := CodeLen; xtensa_bge(reg_xtensa_a2, reg_xtensa_a11, 0);

  { hook = BSS_SIG_HOOKS[(sig-1)*8]. The table is 64 * 8 on every target; the
    stride is 8 even on ILP32, and only the low word is a pointer here.
    *8 as three adds: no constant-shift encoder in-tree, same reason as above. }
  xtensa_addi(reg_xtensa_a10, reg_xtensa_a2, -1);
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_HOOKS);
  xtensa_add(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a10);
  xtensa_l32i(reg_xtensa_a10, reg_xtensa_a8, 0);
  xtensa_movi(reg_xtensa_a11, 0);
  bHook := CodeLen; xtensa_bne(reg_xtensa_a10, reg_xtensa_a11, 0);   { -> .call }
  jDfl := CodeLen; xtensa_j(0);                { no hook -> .dfl, long hop }
  { .call }
  Patch24(bHook, EncodeXtensaBranch(9, reg_xtensa_a10, reg_xtensa_a11, CodeLen - bHook));
  xtensa_callx0(reg_xtensa_a10);               { the Pascal hook; returning resumes }

  { .out -- shared epilogue }
  outAt := CodeLen;
  Patch24(bLo, EncodeXtensaBranch(2,  reg_xtensa_a2, reg_xtensa_a11, outAt - bLo));
  Patch24(bHi, EncodeXtensaBranch(10, reg_xtensa_a2, reg_xtensa_a11, outAt - bHi));
  xtensa_l32i(reg_xtensa_a0, reg_xtensa_sp, 0);
  xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 16);
  xtensa_ret;                                  { -> kernel return path }

  { .dfl: no hook -- revert to SIG_DFL and re-raise, so an unhandled signal still
    terminates with proper killed-by-signal status. Returning instead would be
    wrong for SIGINT/SIGTERM, which are exactly what the default install covers:
    the fault is not re-executed, so the signal would simply be lost. }
  Patch24(jDfl, EncodeXtensaJ(CodeLen - jDfl));
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_SCRATCH);
  xtensa_movi(reg_xtensa_a10, 0);
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 0);    { handler = SIG_DFL }
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 4);    { flags }
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 8);    { mask lo -- NO restorer slot }
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 12);   { mask hi }
  xtensa_l32i(reg_xtensa_a6, reg_xtensa_sp, 8);     { arg0 = sig }
  xtensa_mov(reg_xtensa_a3, reg_xtensa_a8);         { arg1 = act }
  xtensa_movi(reg_xtensa_a4, 0);                    { arg2 = oldact }
  xtensa_movi(reg_xtensa_a5, 8);                    { arg3 = sigsetsize }
  xtensa_movi(reg_xtensa_a2, 226);                  { rt_sigaction }
  xtensa_syscall;
  { getpid -- SETTLED 2026-09-05, and the line was already right.

    The set was 120/126/127: all three answer the process's own id and are
    indistinguishable in a single-threaded process by construction. The note
    here asked for a THREADED measurement to collapse it, which turns out to be
    unbuildable on this target -- `{$threadsafe on}` is x86-64/i386/aarch64/
    arm32 only, so xtensa cannot create a second thread to ask from.

    Settled with a different instrument instead, one that fails differently
    from both a threaded probe and a header read: `qemu-xtensa -strace` names
    each call from the emulator's OWN xtensa syscall table, and it is the thing
    actually executing them. CALIBRATED FIRST against the one row this comment
    already considered settled -- 150 came back `getppid`, returning the parent
    pid -- so the instrument reproduced a known-good answer before being trusted
    on an unknown one.

      120 = getpid            <- this line, correct as written
      126 = set_tid_address
      127 = gettid
      150 = getppid           (calibration)
      224 = sigaltstack       <- NOT gettid. See below.

    224 IS THE TRAP WORTH LEAVING WRITTEN DOWN. test_signal_siginfo.pas and
    test_signal_num.pas define SYS_gettid = 224 for CPUARM and CPUI386, and
    copying either arm to xtensa would call sigaltstack instead -- a wrong
    syscall that returns plausibly rather than failing. The xtensa arm for those
    two tests still does not exist; gettid is 127 here, and SYS_tkill has not
    been located (see bug-a-xtensa-tkill-syscall-number-is-unlocated). }
  xtensa_movi(reg_xtensa_a2, 120);
  xtensa_syscall;                                   { a2 = pid }
  xtensa_mov(reg_xtensa_a6, reg_xtensa_a2);         { arg0 = pid }
  xtensa_l32i(reg_xtensa_a3, reg_xtensa_sp, 8);     { arg1 = sig }
  xtensa_movi(reg_xtensa_a2, 123);                  { kill }
  xtensa_syscall;
  jDflOut := CodeLen; xtensa_j(0);
  Patch24(jDflOut, EncodeXtensaJ(outAt - jDflOut));

  { ---------------- sethook (a2 = sig, a3 = handler) ---------------- }
  XtensaAlignCode4;                            { CALL0 targets must be 4-aligned }
  SigSetHookAddr := CodeLen;
  xtensa_addi(reg_xtensa_a10, reg_xtensa_a2, -1);
  xtensa_movi(reg_xtensa_a11, 63);
  xtensa_and(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a11);   { keep in-table }
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  xtensa_add(reg_xtensa_a10, reg_xtensa_a10, reg_xtensa_a10);
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_HOOKS);
  xtensa_add(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a10);
  xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, 0);
  { falls through into install. The alignment pad below is 3-byte NOPs, which
    EXECUTE harmlessly -- that is why the fallthrough is safe here and why this
    does not need riscv32's explicit jump. }

  { ---------------- install (a2 = sig) ---------------- }
  XtensaAlignCode4;
  SigInstallAddr := CodeLen;
  xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -16);
  xtensa_s32i(reg_xtensa_a0, reg_xtensa_sp, 0);   { our OWN return address: the
                                                    call0 below clobbers a0 }
  xtensa_s32i(reg_xtensa_a2, reg_xtensa_sp, 8);   { sig }

  { sigaltstack(2) FIRST, then SA_ONSTACK in the flags -- neither works alone.
    Without both, a stack-overflow SIGSEGV is unhandleable: the fault happens
    BECAUSE there is no stack left, so the kernel cannot push a signal frame onto
    the faulting stack and kills outright
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).
    stack_t on ILP32 is { ss_sp(0), ss_flags(4), ss_size(8) } -- riscv32's
    offsets; defs.inc's 0/8/16 describes the 64-bit shape. }
  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_ALTSS);
  EmitLoadGlobAddrXtensa(reg_xtensa_a10, BSS_SIG_ALTSTK);
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 0);
  xtensa_movi(reg_xtensa_a11, 0);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 4);
  EmitLoadConstXtensa(reg_xtensa_a11, SIG_ALTSTACK_SIZE);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 8);
  xtensa_mov(reg_xtensa_a6, reg_xtensa_a8);       { arg0 = new }
  xtensa_movi(reg_xtensa_a3, 0);                  { arg1 = old = nil }
  xtensa_movi(reg_xtensa_a2, 224);                { sigaltstack }
  xtensa_syscall;

  { a10 := absolute address of the dispatch stub.

    THE ONE PIECE WITH NO IN-TREE MODEL -- xtensa has no auipc, aarch64's adr and
    x86-64's call/pop do not transfer, EmitGlobRef/EmitDataRef relocate DATA
    addresses, and ProcAddrFix is keyed by PROC INDEX while this is a raw code
    offset inside the runtime blob. Addendum 6 of the ruling.

    CALL0 sets a0 to the address of the instruction AFTER it (PC+3) and jumps to
    a 4-ALIGNED target, so the two differ by the pad and the delta must be taken
    from PC+3 -- not from where control resumes. Getting that backwards installs a
    handler pointing mid-instruction: a fault at delivery time, far from the
    cause, on the one path a signal actually arrives on. }
  c0At := CodeLen;
  padTo := ((c0At + 3 + 3) div 4) * 4;
  xtensa_call0(padTo - c0At);
  while CodeLen < padTo do EmitB(0);              { jumped over, never executed }
  delta := dispatchAt - (c0At + 3);               { a0 = c0At + 3 }
  EmitLoadConstXtensa(reg_xtensa_a10, delta);     { addi's imm is only -128..127 }
  xtensa_add(reg_xtensa_a10, reg_xtensa_a0, reg_xtensa_a10);

  EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_SIG_SCRATCH);
  xtensa_s32i(reg_xtensa_a10, reg_xtensa_a8, 0);  { handler = dispatch }
  { SA_RESTART|SA_ONSTACK|SA_SIGINFO. SA_SIGINFO ($04) is what makes the kernel
    pass siginfo_t*/ucontext_t* in a3/a4 -- without it the fault CAUSE is
    unknowable, si_code being its only carrier. No SA_RESTORER to flip alongside,
    measured: the install works without one. }
  EmitLoadConstXtensa(reg_xtensa_a11, $18000004);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 4);
  xtensa_movi(reg_xtensa_a11, 0);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 8);
  xtensa_s32i(reg_xtensa_a11, reg_xtensa_a8, 12);
  xtensa_l32i(reg_xtensa_a6, reg_xtensa_sp, 8);   { arg0 = sig }
  xtensa_mov(reg_xtensa_a3, reg_xtensa_a8);       { arg1 = act }
  xtensa_movi(reg_xtensa_a4, 0);                  { arg2 = oldact }
  xtensa_movi(reg_xtensa_a5, 8);                  { arg3 = sigsetsize }
  xtensa_movi(reg_xtensa_a2, 226);                { rt_sigaction }
  xtensa_syscall;
  xtensa_l32i(reg_xtensa_a0, reg_xtensa_sp, 0);
  xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 16);
  xtensa_ret;

  Patch24(jmpOver, EncodeXtensaJ(CodeLen - jmpOver));
end;

procedure EmitXtensaExcFramePushW;
{ Allocate one exception frame at sp -- CALL0 ONLY. Call0 moves sp for every
  push, so its expression stack and outgoing arguments follow the frame down.
  Windowed frames no longer come through here: they used MOVSP (a plain ADDI
  would leave the caller's a0-a3 block at [sp-16] behind), and moving sp at all
  is what broke them -- see XtensaExcFrameAddrW. }
begin
  xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -EXC_FRAME_SIZE_XT);
end;

procedure XtensaExcFrameAddrW(rd, slot: Integer);
{ rd := the address of this body's windowed exception-frame slot `slot`,
  allocating it on first use.

  WHY WINDOWED FRAMES DO NOT LIVE AT SP. They did: EmitXtensaExcFramePushW
  moved sp down 64 bytes per frame. But the windowed body addresses its
  expression stack at FIXED sp-relative offsets (XtSpillDepth, starting at
  XT_OUTARG_REGION) and writes outgoing argument words 6.. at sp+0 -- both
  computed as if sp never moved. With one frame pushed the spills landed in the
  body's own outgoing area and nothing broke; with TWO (a try inside a proc
  that has a cleanup frame, or any nested try) sp+64 IS the outer frame, and
  the first spill overwrote its saved EXC_TOP link. The next raise that had to
  reach an outer handler walked into the spilled value: LoadProhibited on an
  ESP32-S3, from a three-word call inside the inner try, while a one- or
  two-word call (no spill) passed. And a call with argument words past six
  would have written the innermost frame's head directly.

  So each lexical `try` depth owns one fixed slot in its own body's frame --
  a hidden local block, addressed through the frame pointer like every other
  local -- and sp stays constant, which is what this ABI's codegen assumes
  everywhere else. Depths reuse slots safely because a region is always
  LEAVEd before code at its depth runs again (its handler label, its finally
  body, and IRLowerCleanupToDepth all leave first). Cost: 64 bytes per depth
  REACHED, exactly what the moving push cost, and no MOVSP/alloca exception.

  The MAIN body has no frame patch to back late growth (see
  FloatPoolBoundaryAssign), so its slots are BSS: main is the root of the call
  stack and is never re-entered.
  bug-a-nilpy-on-cross-targets-four-remaining-walls (the S3 cell) }
var i: Integer;
begin
  if XtExcSlotOwner <> CurProc then
  begin
    for i := 0 to XT_EXC_MAX_SLOTS - 1 do XtExcSlotSet[i] := False;
    XtExcSlotOwner := CurProc;
  end;
  if (slot < 0) or (slot >= XT_EXC_MAX_SLOTS) then
    Error('target xtensa windowed: try blocks nested more than '
          + AIntToStr(XT_EXC_MAX_SLOTS - 1) + ' deep in one routine');
  if not XtExcSlotSet[slot] then
  begin
    if CurProc < 0 then
    begin
      BSSSize := AlignTo(BSSSize, 8);
      XtExcSlotOff[slot] := BSSSize;
      Inc(BSSSize, EXC_FRAME_SIZE_XTW);
    end
    else
    begin
      FrameSize := AlignTo(FrameSize + EXC_FRAME_SIZE_XTW, 8);
      XtExcSlotOff[slot] := -FrameSize;
    end;
    XtExcSlotSet[slot] := True;
  end;
  if CurProc < 0 then
    EmitLoadGlobAddrXtensa(rd, XtExcSlotOff[slot])
  else
    EmitFrameAddrXtensa(rd, XtExcSlotOff[slot]);
end;

procedure EmitXtensaExcFrameEnterW(slot: Integer);
{ Allocate and chain one exception frame: [frame+0] := EXC_TOP; EXC_TOP :=
  frame. Windowed: the frame is `slot`'s fixed block (XtensaExcFrameAddrW) and
  its address is left in a5 for the setjmp argument. Call0: pushed at sp, as
  before -- Call0 moves sp for every push, so its offsets follow. }
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    XtensaExcFrameAddrW(reg_xtensa_a5, slot);
    EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_TOP);
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_a3, 0);
    xtensa_s32i(reg_xtensa_a4, reg_xtensa_a5, 0);
    xtensa_s32i(reg_xtensa_a5, reg_xtensa_a3, 0);
  end
  else
  begin
    EmitXtensaExcFramePushW;
    EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_TOP);
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_a3, 0);
    xtensa_s32i(reg_xtensa_a4, reg_xtensa_sp, 0);
    xtensa_s32i(reg_xtensa_sp, reg_xtensa_a3, 0);
  end;
end;

procedure IREmitLeaveExceptionFramesXtensa(count: Integer);
{ Pop `count` exception frames: restore the saved prev EXC_TOP from each
  frame head. Call0 frees each frame by moving sp back. Windowed frames are
  fixed slots (XtensaExcFrameAddrW), so there is nothing to free and the head
  is found through EXC_TOP itself -- the innermost live frame is always this
  body's, and the chain gives the rest. }
var i: Integer;
begin
  if XtensaABI = XTENSA_ABI_WINDOWED then
  begin
    EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_TOP);
    for i := 1 to count do
    begin
      xtensa_l32i(reg_xtensa_a4, reg_xtensa_a3, 0);   { top frame }
      xtensa_l32i(reg_xtensa_a4, reg_xtensa_a4, 0);   { its prev EXC_TOP }
      xtensa_s32i(reg_xtensa_a4, reg_xtensa_a3, 0);
    end;
    Exit;
  end;
  for i := 1 to count do
  begin
    xtensa_l32i(reg_xtensa_a4, reg_xtensa_sp, 0);   { prev EXC_TOP }
    EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_TOP);
    xtensa_s32i(reg_xtensa_a4, reg_xtensa_a3, 0);
    xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, EXC_FRAME_SIZE_XT);   { Call0 }
  end;
end;

{ --- one place that decides how a body jumps to its own label ---------------
  Five sites used to spell out `if the label is known then xtensa_j(delta) else
  record a fixup and reserve three bytes`, and four of them then had to know how
  many bytes that came to, because a conditional branch skips OVER it. A backward
  jump can now widen to ~20 bytes (EmitXtensaJumpToCode), so the size is no longer
  a constant and open-coding it five times would be five chances to leave a skip
  distance behind.

  So the skip branch is emitted with a placeholder and PATCHED once the jump has
  been emitted and CodeLen says how long it actually was -- which is exact, and
  does not require anyone to predict the long form's two alignment pads.
  bug-a-xtensa-frame-larger-than-32kb-needs-more-than-one-addmi (the wall behind) }
procedure EmitXtensaJumpToLabel(lblId: Integer; var fixCount: Integer);
begin
  if LabelPositions[lblId] <> -1 then
  begin
    EmitXtensaJumpToCode(LabelPositions[lblId]);
    Exit;
  end;
  { Forward: the slot is sized before the label exists, so its width is a GUESS.
    XtWideLabel carries the guess in from the previous attempt -- three bytes
    the first time round, the long form once a J has been seen not to reach.
    Either way the fixup loop below patches it and never has to widen anything
    in place, which is the thing that cannot be done. }
  if fixCount >= MAX_IR then Error('label fixup overflow');
  LabelFixupTarget[fixCount] := lblId;
  if XtWideLabel[lblId] then
    EmitXtensaLongJumpSlot(LabelFixupPos[fixCount], LabelFixupAnchor[fixCount])
  else
  begin
    LabelFixupPos[fixCount] := CodeLen;
    LabelFixupAnchor[fixCount] := -1;
    xtensa_j(4);
  end;
  Inc(fixCount);
end;

{ Bytes one noted frame access costs with a7 = base - b (the emitter's own
  forms: l32i.n/s32i.n reach 0..60, the 3-byte loads 0..1020 / 255 / 510,
  addi+access within -128, addmi+access below, a literal add beyond). }
function XtFpAccessCost(off, sz, b: Integer): Integer;
var a, lim: Integer;
begin
  a := off + b;
  if sz = 0 then
  begin
    if (a >= -128) and (a <= 127) then Result := 3 else Result := 6;
    Exit;
  end;
  if sz = 8 then
  begin
    Result := XtFpAccessCost(off, 4, b) + XtFpAccessCost(off + 4, 4, b);
    Exit;
  end;
  if sz = 4 then lim := 1020 else if sz = 2 then lim := 510 else lim := 255;
  if (a >= 0) and (a <= lim) then
  begin
    if (sz = 4) and (a <= 60) then Result := 2 else Result := 3;
  end
  else if (a < 0) and (a >= -128) then
  begin
    if sz = 4 then Result := 5 else Result := 6;
  end
  else if (a < -128) and (a >= -32768) then
    Result := 6
  else
    Result := 7;
end;

{ The a7 bias that makes this body's noted frame accesses cheapest, or
  XT_FP_BIAS when no other pays for the 3-byte `addi a7, a7, ..` at body
  start. Only biases one addi (or one addmi) away are considered. A deep
  frame's slots sit below base - 64, where every access was an addi plus the
  access (5 bytes for 2 or 3); moving a7 down to them is the whole win. }
function XtChooseFpBias: Integer;
var b, d, i, cost, best, bestB: Integer;
begin
  Result := XT_FP_BIAS;
  if XtFpN <= 0 then Exit;
  best := 0;
  for i := 0 to XtFpN - 1 do
    best := best + XtFpAccessCost(XtFpOff[i], XtFpSz[i], XT_FP_BIAS);
  bestB := XT_FP_BIAS;
  d := -64;
  while d <= 956 do
  begin
    b := XT_FP_BIAS + d;
    if (d <> 0) and ((d <= 124) or ((d mod 256) = 0)) then
    begin
      cost := 3;
      for i := 0 to XtFpN - 1 do
        cost := cost + XtFpAccessCost(XtFpOff[i], XtFpSz[i], b);
      if cost < best then begin best := cost; bestB := b; end;
    end;
    if d < 124 then Inc(d, 4) else d := ((d div 256) + 1) * 256;
  end;
  Result := bestB;
end;

{ DENSITY, step 2 (feature-xtensa-codegen-density-before-register-allocation):
  a comparison that only decides a branch is ONE bxx on its operands. The
  value form builds 0/1 (movi, bxx, movi, mov) and IR_JUMP_IF_FALSE then
  compared that against 0 (movi, bne). XtBranchCompare says whether node n is
  a comparison the generic 32-bit integer arm of IR_BINOP would compute, and
  so the operands it would take: not a string, float or 64-bit compare (each
  has its own arm above that one) and not `in`. }
function XtBranchCompare(n: Integer): Boolean;
var op: Integer; lk, rk: TTypeKind;
begin
  Result := False;
  if (n < 0) or (IRKind[n] <> IR_BINOP) then Exit;
  op := IRC[n];
  if not ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
          (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) then Exit;
  lk := IntToTypeKind(IRTk[IRA[n]]);
  rk := IntToTypeKind(IRTk[IRB[n]]);
  if (lk = tyAnsiString) or (rk = tyAnsiString) or TypeIsFrozenString(lk) or
     TypeIsFrozenString(rk) then Exit;
  if IsFloatXtensa(IntToTypeKind(IRTk[n])) or IsFloatXtensa(IRValueKind(IRA[n])) or
     IsFloatXtensa(IRValueKind(IRB[n])) then Exit;
  if Is64BitXtensa(IntToTypeKind(IRTk[n])) or Is64BitXtensa(lk) or Is64BitXtensa(rk) then Exit;
  Result := True;
end;

{ A pending branch is (br, bs, bt): br < 100 an RRI8 bxx with that r field
  on bs, bt; br >= 100 the BRI12 compare-with-zero form m = br - 100
  (EncodeXtensaBZ) on bs. Each has its negation one bit away. }
{ br >= 200: the BRI8 immediate form, kind (br - 200) of EncodeXtensaBI, with
  bt holding the b4const index. }
function XtNegBr(br: Integer): Integer;
begin
  if br >= 200 then Result := 200 + ((br - 200) xor 1)
  else if br >= 100 then Result := 100 + ((br - 100) xor 1)
  else Result := br xor 8;
end;

function XtEncodeBr(br, bs, bt, offset: Integer): Integer;
begin
  if br >= 200 then Result := EncodeXtensaBI(br - 200, bs, bt, offset)
  else if br >= 100 then Result := EncodeXtensaBZ(br - 100, bs, offset)
  else Result := EncodeXtensaBranch(br, bs, bt, offset);
end;

procedure XtPatchBr(pos, br, bs, bt: Integer);
{ the pending branch at pos skips everything emitted since }
begin
  Patch24(pos, XtEncodeBr(br, bs, bt, CodeLen - pos));
end;

procedure XtEmitBr(br, bs, bt: Integer; var pos: Integer);
var v: Integer;
begin
  pos := CodeLen;
  v := XtEncodeBr(br, bs, bt, 6);                       { patched by the caller }
  EmitB(v and $FF);
  EmitB((v shr 8) and $FF);
  EmitB((v shr 16) and $FF);
end;

procedure XtEmitBranchIfTrue(n: Integer; var pos, br, bs, bt: Integer);
{ Emit n's operands (a2 = left, a3 = right) and a branch, taken when the
  comparison n holds, to a target not yet known: its position in pos, its r
  field (BEQ 1, BLT 2, BLTU 3, BNE 9, BGE 10, BGEU 11) and operand order in
  br/bs/bt, for XtensaPatchSkipOver. }
var left, right, op, v, ki, kk: Integer; uns: Boolean; kv: Int64;
begin
  left := IRA[n]; right := IRB[n]; op := IRC[n];
  { `c == 0` / `c != 0` of a comparison c -- how the C front end spells every
    condition -- is c's own branch, the opposite one for `== 0`: each
    condition has its negation in the r field's bit 3 (BEQ/BNE, BLT/BGE,
    BLTU/BGEU) }
  if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and (IRKind[right] = IR_CONST_INT) and
     (IRIVal[right] = 0) and XtBranchCompare(left) then
  begin
    XtEmitBranchIfTrue(left, pos, br, bs, bt);
    if op = Ord(tkEq) then
    begin
      br := XtNegBr(br);
      Patch24(pos, XtEncodeBr(br, bs, bt, 6));
    end;
    Exit;
  end;
  IREmitNodeXtensa(left);
  uns := TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right]));
  { against the constant 0, signed (or = / <>): beqz / bnez / bltz / bgez on
    a2, no right operand at all }
  if (IRKind[right] = IR_CONST_INT) and XtLeafOperand(right) and (Low32(IRIVal[right]) = 0) and
     ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or
      (not uns and ((op = Ord(tkLt)) or (op = Ord(tkGe))))) then
  begin
    bs := reg_xtensa_a2; bt := 0;
    if op = Ord(tkEq) then br := 100
    else if op = Ord(tkNeq) then br := 101
    else if op = Ord(tkLt) then br := 102
    else br := 103;
    XtEmitBr(br, bs, bt, pos);
    Exit;
  end;
  { against a small constant in the b4const / b4constu table: beqi, bnei,
    blti, bgei, bltui, bgeui on a2 and the table index. a > k is a >= k+1
    and a <= k is a < k+1, so those take the next constant. }
  if (IRKind[right] = IR_CONST_INT) and XtLeafOperand(right) then
  begin
    kv := Low32(IRIVal[right]);
    if uns then kv := kv and $FFFFFFFF;
    kk := -1;
    if (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
    begin
      ki := XtensaB4ConstIndex(Low32(IRIVal[right]), False);
      if op = Ord(tkEq) then kk := 0 else kk := 1;
    end
    else
    begin
      if (op = Ord(tkGt)) or (op = Ord(tkLe)) then kv := kv + 1;
      ki := XtensaB4ConstIndex(kv, uns);
      if (op = Ord(tkLt)) or (op = Ord(tkLe)) then kk := 2 else kk := 3;
      if uns then kk := kk + 2;
    end;
    if ki >= 0 then
    begin
      bs := reg_xtensa_a2; bt := ki; br := 200 + kk;
      XtEmitBr(br, bs, bt, pos);
      Exit;
    end;
  end;
  if XtLeafOperand(right) then
    EmitLeafXtensa(reg_xtensa_a3, right)
  else
  begin
    XtensaPushA2;
    IREmitNodeXtensa(right);
    xtensa_mov(reg_xtensa_a3, reg_xtensa_a2);
    XtensaPopA2;
  end;
  bs := reg_xtensa_a2; bt := reg_xtensa_a3;
  if op = Ord(tkEq) then br := 1
  else if op = Ord(tkNeq) then br := 9
  else
  begin
    { a > b is b < a; a <= b is b >= a }
    if (op = Ord(tkGt)) or (op = Ord(tkLe)) then
    begin
      bs := reg_xtensa_a3; bt := reg_xtensa_a2;
    end;
    if (op = Ord(tkLt)) or (op = Ord(tkGt)) then br := 2 else br := 10;
    if uns then Inc(br);
  end;
  XtEmitBr(br, bs, bt, pos);
end;

function XtLabelFollows(j, lblId: Integer): Boolean;
{ Label lblId comes right after node j, across nodes that emit nothing at
  statement level: a jump at j to it is a jump to the next instruction. }
var k: Integer;
begin
  { other labels in between emit nothing either: they mark the same address }
  Result := False;
  k := j + 1;
  while k < IRCount do
  begin
    if IRKind[k] = IR_LABEL then
    begin
      if Integer(IRIVal[k]) = lblId then begin Result := True; Exit; end;
    end
    else if not (((IRKind[k] = IR_NOP) or (IRKind[k] = IR_CONST_INT) or
                  (IRKind[k] = IR_LOAD_SYM) or (IRKind[k] = IR_BLOCK)) and
                 not IRKindIsStatement(IRKind[k])) then
      Exit;
    Inc(k);
  end;
end;

function XtJumpThenLabel(i, lblId: Integer): Integer;
{ The shape every C loop and `if` takes: `jump_if_false L` at i, then
  `jump M`, then -- across nodes that emit nothing at statement level --
  `L:`. Returns the jump's index, or -1. The caller branches on the INVERTED
  condition over one `j M` and the jump is not emitted again: two
  instructions where there were three, and one taken branch fewer.
  feature-xtensa-codegen-density-before-register-allocation }
var j: Integer;
begin
  Result := -1;
  j := i + 1;
  if (j >= IRCount) or (IRKind[j] <> IR_JUMP) then Exit;
  if XtLabelFollows(j, lblId) then Result := j;
end;

function XtDirectBranch(irIdx, lblId, br, bs, bt, pos: Integer): Boolean;
{ The pending branch at pos (XtEmitBr) taken straight to lblId, when that
  is forward and was not found out of reach on an earlier pass: recorded
  for the check after the pass (XtBrFix*). False: the caller keeps its
  skip-over-a-J form. }
begin
  Result := False;
  if (LabelPositions[lblId] <> -1) or XtBrFar[irIdx] then Exit;
  if XtBrFixCount >= MAX_IR then Exit;
  Patch24(pos, XtEncodeBr(br, bs, bt, 6));
  XtBrFixPos[XtBrFixCount] := pos;
  XtBrFixLbl[XtBrFixCount] := lblId;
  XtBrFixEnc[XtBrFixCount] := br * 256 + bs * 16 + bt;
  XtBrFixIR[XtBrFixCount] := irIdx;
  Inc(XtBrFixCount);
  Result := True;
end;

function XtBrReaches(br, offset: Integer): Boolean;
{ offset = target - branch position; each form's own field width }
begin
  if (br >= 100) and (br < 200) then Result := (offset - 4 >= -2048) and (offset - 4 <= 2047)
  else Result := (offset - 4 >= -128) and (offset - 4 <= 127);
end;

procedure XtensaPatchSkipOver(pos, r, s, t: Integer);
{ Rewrite the branch at `pos` to skip everything emitted since. r is the branch
  flavour's own field: 9 = BNE, 1 = BEQ, matching xtensa_bne/xtensa_beq. }
begin
  Patch24(pos, EncodeXtensaBranch(r, s, t, CodeLen - pos));
end;

procedure IREmitMachineCodeXtensa;
{ RELAXATION. A forward jump reserves its slot before the label exists, so the
  width is a guess; when the guess is wrong the slot CANNOT be widened in place,
  because everything after it would move. So the body is emitted AGAIN, with the
  labels that overflowed marked wide. Two passes settle it in every case that
  can occur -- the long form reaches +-2 GB, so the only thing a third pass
  could fix is a jump pushed out of range BY the widening, which the loop
  handles anyway.

  This costs nothing on any body that fits: the retry fires only when a J was
  measured not to reach, i.e. only in a body over 128 KiB of code, which is
  generated or machine-expanded source. `hello` and the compiler's own ordinary
  procedures emit exactly the bytes they did before.

  RE-EMITTING IS ONLY SAFE BECAUSE OF WHAT THE BODY APPENDS TO, and that was
  enumerated rather than assumed. Every table an Xtensa body writes -- CodeRef,
  Fixups, GlobFix, CallFix, DynCall, IramCallFix, ProcAddrFix -- is a pure `T[Count] := x;
  Inc(Count)` append, so restoring the count makes the second pass overwrite the
  first's entries in place. RegisterExternal is idempotent (it looks the proc up
  in ExternalProc and returns the existing index), the Xtensa emitter never
  touches the data section at all, and LibcSyscallCallCount is x86-64 only.
  Anything added to this backend that appends to a NEW table must be saved here
  too, or the discarded pass leaves relocations pointing into overwritten code. }
var i, lblId, pos, f, procIdx, skipPos, si, sz, br, bs, bt, skipJumpAt: Integer;
    LabelFixupCount: Integer;
    jWidened: Boolean;
    fpChosen: Integer;
    saveCodeLen, saveCodeRef, saveFix, saveGlobFix: Integer;
    saveCallFix, saveDynCall, saveIramFix, saveProcAddrFix: Integer;
    saveSpillDepth, saveSpillMax, attempt: Integer;
    needRetry: Boolean;
begin
  saveCodeLen := CodeLen;
  saveCodeRef := CodeRefCount;
  saveFix := FixCount;
  saveGlobFix := GlobFixCount;
  saveCallFix := CallFixCount;
  saveDynCall := DynCallCount;
  saveIramFix := IramCallFixCount;
  saveProcAddrFix := ProcAddrFixCount;
  saveSpillDepth := XtSpillDepth;
  saveSpillMax := XtSpillMax;
  for i := 0 to IRLabelCount - 1 do
    XtWideLabel[i] := False;
  for i := 0 to IRCount - 1 do
    XtBrFar[i] := False;
  { Call0 alloca base: carved ONCE, outside the relaxation retry, because a
    second pass must address the same slot rather than grow the frame again.
    Main has no patched frame, so its base is a BSS word. }
  XtAllocaBaseOff := 0;
  if XtensaABI <> XTENSA_ABI_WINDOWED then
    for i := 0 to IRCount - 1 do
      if (IRKind[i] = IR_ALLOCA) and (XtAllocaBaseOff = 0) then
        if CurProc < 0 then
        begin
          BSSSize := AlignTo(BSSSize, 4);
          XtAllocaBaseOff := BSSSize;
          Inc(BSSSize, 4);
        end
        else
        begin
          FrameSize := AlignTo(FrameSize + 4, 4);
          XtAllocaBaseOff := -FrameSize;
        end;
  attempt := 0;
  jWidened := False;
  fpChosen := XT_FP_BIAS;

  repeat
  Inc(attempt);
  CodeLen := saveCodeLen;
  { The out-of-line return sweep is emitted at the first return of a pass
    and called from the rest: an address from the previous pass lies inside
    this body's range still, so ProcSweepThunkUsable would take it and every
    later return would call into the middle of other code. Forgotten with the
    rest of the pass. }
  if CurProc >= 0 then ProcSweepThunkAddr[CurProc] := 0;
  CodeRefCount := saveCodeRef;
  FixCount := saveFix;
  GlobFixCount := saveGlobFix;
  CallFixCount := saveCallFix;
  DynCallCount := saveDynCall;
  IramCallFixCount := saveIramFix;
  { ProcAddrFix too (IR_PROC_ADDR, a closure's code address): it was missing
    from this list, which held only while a retry re-emitted the SAME bytes
    (a forward-jump relaxation of a >128 KiB body that took no proc address).
    The per-body a7 bias moves code on its second pass, and the stale pass-1
    entry then patched an address into the middle of an instruction. }
  ProcAddrFixCount := saveProcAddrFix;
  XtSpillDepth := saveSpillDepth;
  XtSpillMax := saveSpillMax;
  XtCallOverflowMax := 0;
  XtLitCount := 0;
  XtLitOn := OptLevel >= 2;
  { The frame-pointer bias (see XtChooseFpBias): pass 1 notes the slots at
    the prologue's bias; a later pass that found a cheaper one moves a7 first
    thing, and every slot helper after it reads XtFpBias. The epilogue and
    anything else emitted after the body run with the moved a7 too. The
    exception path restores the try frame's own saved a4..a7, so a landing
    pad sees the moved value it saved. Not the MAIN body: its frame is the
    fixed region its own prologue documents. }
  XtFpBias := XT_FP_BIAS;
  XtFpLastProbe := Low(Integer);
  XtFpRec := (attempt = 1) and (XtensaABI = XTENSA_ABI_WINDOWED) and (CurProc >= 0);
  XtFpN := 0;
  if fpChosen <> XT_FP_BIAS then
  begin
    if (fpChosen - XT_FP_BIAS >= -128) and (fpChosen - XT_FP_BIAS <= 127) then
      xtensa_addi(reg_xtensa_a7, reg_xtensa_a7, XT_FP_BIAS - fpChosen)
    else
      xtensa_addmi(reg_xtensa_a7, reg_xtensa_a7, XT_FP_BIAS - fpChosen);
    XtFpBias := fpChosen;
  end;

  { Nil-init hidden owning locals synthesised during IR lowering (see the
    riscv32/x86-64 walkers) — the epilogue's scope-exit DecRef would otherwise
    release stale stack bytes when the temp's own path never ran. }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          EmitSlotAddrXtensa(reg_xtensa_a2, i);
          if EspBareBoot then XtensaInlineMem(RecSize(SymTR[i].RecId), False)
          else begin
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'xtensa');
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
            EmitLoadConstXtensa(reg_xtensa_a11, RecSize(SymTR[i].RecId));
          end
          else
            EmitLoadConstXtensa(reg_xtensa_a3, RecSize(SymTR[i].RecId));
          EmitCallProc(procIdx);
          end;
        end
        else
        begin
          { Exactly the slot's width, both directions -- see the riscv32
            walker (a one-byte Boolean temp, a 16-byte promo temp). }
          if Syms[i].IsArray or
             (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 16) then
          begin
            EmitSlotAddrXtensa(reg_xtensa_a8, i);
            xtensa_movi(reg_xtensa_a9, 0);
            xtensa_s32i(reg_xtensa_a9, reg_xtensa_a8, 0);
          end
          else
            EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId));
        end;
      end;
  { Clear only this body's labels ([0, IRLabelCount) — see IREmitMachineCode). }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  LabelFixupCount := 0;
  XtBrFixCount := 0;
  XtAllocaLitCount := 0;
  { Call0: record where the expression stack starts, for IR_ALLOCA's relocation. }
  if XtAllocaBaseOff <> 0 then
  begin
    if CurProc < 0 then
      EmitLoadGlobAddrXtensa(reg_xtensa_a8, XtAllocaBaseOff)
    else
      EmitFrameAddrXtensa(reg_xtensa_a8, XtAllocaBaseOff);
    xtensa_s32i(reg_xtensa_sp, reg_xtensa_a8, 0);
  end;

  skipJumpAt := -1;
  for i := 0 to IRCount - 1 do
  begin
    case IRKind[i] of
      IR_LABEL:
        begin
          lblId := Integer(IRIVal[i]);
          if (lblId >= 0) and (lblId < MAX_IR) then
            LabelPositions[lblId] := CodeLen;
        end;

      IR_JUMP:
        { not the jump a fused branch already took, and not a jump to the
          very next instruction (an `if` without `else` ends in one) }
        if (i <> skipJumpAt) and not XtLabelFollows(i, IRA[i]) then
          EmitXtensaJumpToLabel(IRA[i], LabelFixupCount);

      IR_JUMP_IF_FALSE:
        begin
          lblId := IRA[i];
          { A 64-bit condition is a2:a3; branching on a2 alone tested only the
            LOW word, so `if (x)` / `while (x)` on 0xabcd00000000 was FALSE and
            crtl's %llx printed nothing (c-testsuite 00204 on esp32s3).
            bug-32bit-truthiness-high-half -- riscv32, arm32, i386 and wasm32
            carry this fix; xtensa was the backend nobody visited. }
          if XtBranchCompare(IRB[i]) and not Is64BitXtensa(IntToTypeKind(IRTk[IRB[i]])) then
          begin
            { density step 2: the comparison's own bxx skips the J }
            XtEmitBranchIfTrue(IRB[i], skipPos, br, bs, bt);
            skipJumpAt := XtJumpThenLabel(i, lblId);
            if skipJumpAt >= 0 then
            begin
              { false falls through to L; true goes to M -- straight there
                when it reaches, else over one J }
              if not XtDirectBranch(i, IRA[skipJumpAt], br, bs, bt, skipPos) then
              begin
                EmitXtensaJumpToLabel(IRA[skipJumpAt], LabelFixupCount);
                XtPatchBr(skipPos, XtNegBr(br), bs, bt);
              end;
            end
            else if not XtDirectBranch(i, lblId, XtNegBr(br), bs, bt, skipPos) then
            begin
              { false goes to the label: straight there when it reaches }
              EmitXtensaJumpToLabel(lblId, LabelFixupCount);
              XtPatchBr(skipPos, br, bs, bt);
            end;
          end
          else
          begin
          if Is64BitXtensa(IntToTypeKind(IRTk[IRB[i]])) then
          begin
            EmitNode64Xtensa(IRB[i]);
            xtensa_or(reg_xtensa_a2, reg_xtensa_a2, reg_xtensa_a3);
          end
          else
            IREmitNodeXtensa(IRB[i]);
          { Conditional branch range is only +-127 bytes, so branch over an
            18-bit J: if cond <> 0 skip the J, else J label. }
          XtEmitBr(101, reg_xtensa_a2, 0, skipPos);         { bnez, patched below }
          { false: beqz straight to the label when it reaches }
          if not XtDirectBranch(i, lblId, 100, reg_xtensa_a2, 0, skipPos) then
          begin
            EmitXtensaJumpToLabel(lblId, LabelFixupCount);
            XtPatchBr(skipPos, 101, reg_xtensa_a2, 0);
          end;
          end;
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then
            IREmitNodeXtensa(i);
        end;

      IR_CALL_IND:
        begin
          if IRStmtRoot[i] then
            IREmitNodeXtensa(i);
        end;

      { The SAME shape as IR_CALL_IND above and as the IR_ATOMIC note below,
        and it was the one call kind with no arm at all -- so it fell into this
        case's `else`, which emits unconditionally. A virtual call whose result
        is USED was therefore emitted TWICE: once here at statement level, then
        again by the parent that consumes the value.

        MEASURED, not inferred: a counter incremented inside the callee reads
        200 for 100 iterations of `k := o.F(i)` on xtensa and 100 on x86-64,
        arm32 and riscv32 -- and 100 on xtensa for `o.P(i)` alone, because a
        discarded result has only the one emission. So EVERY SIDE EFFECT of a
        virtual function ran twice: the doubled allocation count that
        bug-a-xtensa-allocates-twice-per-virtual-call-returning-a-string-and-
        leaks-one reports is this, one layer down, and it is not confined to
        strings -- an Integer-returning virtual call doubles identically.

        riscv32 (:4305) and arm32 (:4662) both carry this arm already, worded
        the same way, and IRMarkStatementNode (ir.inc:889) sets IRStmtRoot for
        exactly IR_VIRTUAL_CALL and IR_CALL_IND. Xtensa was the only backend
        without the reader. }
      IR_VIRTUAL_CALL:
        begin
          if IRStmtRoot[i] then
            IREmitNodeXtensa(i);
        end;

      IR_ZERO_SYM:
        begin
          { Nil-init a managed local so an early exit or the epilogue's
            scope-exit DecRef never releases stale stack bytes. A scalar (and a
            dyn-array handle) is one pointer; an array of AnsiString or a
            record with managed fields zeroes its whole span through PXXMemZero.
            The other FIVE backends carry this arm -- x86-64, i386, riscv32,
            arm32, aarch64 -- and xtensa raised `unsupported node in IR codegen:
            zero_sym` instead. Found 2026-09-19 by a NilPy program with a `def`
            returning a local, not by a test: the same wall took 34 of 52 NilPy
            tests on arm32 before riscv32 and arm32 got their arms, and xtensa
            was left behind in that sweep.
            bug-a-nilpy-on-cross-targets-four-remaining-walls }
          si := IRA[i];
          if (Syms[si].Kind = skLocal) and SymNeedsZeroing(si, sz) then
          begin
            if sz = TARGET_PTR_SIZE then
            begin
              EmitSlotAddrXtensa(reg_xtensa_a8, si);
              xtensa_movi(reg_xtensa_a9, 0);
              xtensa_s32i(reg_xtensa_a9, reg_xtensa_a8, 0);
            end
            else if sz > 0 then
            begin
              EmitSlotAddrXtensa(reg_xtensa_a2, si);
              EmitLoadConstXtensa(reg_xtensa_a3, sz);
              if EspBareBoot then XtensaInlineMem(sz, False)
              else EmitXtensaHelperCall(XtensaHelperProc('PXXMemZero'), 2);
            end;
          end;
        end;

      IR_STORE_SYM, IR_WRITE, IR_WRITELN:
        IREmitNodeXtensa(i);

      { try/except (feature-esp-bare-exceptions). BOTH ABIs since 2026-09-04 --
        this comment said "Call0 only: the windowed ABI would need the register
        windows spilled before a longjmp-style sp rewind" and the spill is now
        what the windowed unwind does (exception_emit.inc's call8 chain). The
        clause about bare metal having no handlers is still true and still the
        reason `--esp-profile=bare` refuses windowed outright at
        compiler.pas -- the chain spill needs the overflow/underflow handlers
        that bare metal does not install. Two different exclusions that shared
        one sentence; only one of them is left. }
      IR_EXC_ENTER:
        begin
          { try: push a frame ([0]=prev EXC_TOP, jmpbuf at +8), chain it,
            setjmp; a raise longjmps back here with 1 in the result register ->
            jump to the handler label (beq-skip + j, so the handler can be far). }
          lblId := IRA[i];
          { slot 0 is the proc cleanup frame; a try at lexical depth d (the
            IR records it in IRIVal) owns slot d+1 }
          EmitXtensaExcFrameEnterW(Integer(IRIVal[i]) + 1);
          if XtensaABI = XTENSA_ABI_WINDOWED then
          begin
            { CALL8, so the argument goes in a10 and the result comes back in
              a10 -- the callee's a2 IS the caller's a10. Both halves matter:
              the stub reads a2 and the compare below must read a10. }
            xtensa_addi(reg_xtensa_a10, reg_xtensa_a5, EXC_JMP_OFFSET_XTW);
            EmitXtensaCall8ToCode(ExcSetJmpAddr);
            xtensa_movi(reg_xtensa_a4, 0);
            skipPos := CodeLen;
            xtensa_beq(reg_xtensa_a10, reg_xtensa_a4, 6);  { 0 = normal: skip }
            EmitXtensaJumpToLabel(lblId, LabelFixupCount);
            XtensaPatchSkipOver(skipPos, 1, reg_xtensa_a10, reg_xtensa_a4);
          end
          else
          begin
            xtensa_addi(reg_xtensa_a2, reg_xtensa_sp, EXC_JMP_OFFSET_XT);
            EmitXtensaCallToCode(ExcSetJmpAddr);
            xtensa_movi(reg_xtensa_a4, 0);
            skipPos := CodeLen;
            xtensa_beq(reg_xtensa_a2, reg_xtensa_a4, 6);   { 0 = normal: skip }
            EmitXtensaJumpToLabel(lblId, LabelFixupCount);
            XtensaPatchSkipOver(skipPos, 1, reg_xtensa_a2, reg_xtensa_a4);
          end;
        end;

      IR_EXC_LEAVE:
        IREmitLeaveExceptionFramesXtensa(IRA[i]);

      IR_RAISE:
        begin
          if IRA[i] <> -1 then
          begin
            IREmitNodeXtensa(IRA[i]);                    { a2 = exception object }
            EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_OBJ);
            xtensa_s32i(reg_xtensa_a2, reg_xtensa_a3, 0);
            EmitLoadConstXtensa(reg_xtensa_a2, Integer(IRIVal[i]));   { class idx }
            EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_CLS);
            xtensa_s32i(reg_xtensa_a2, reg_xtensa_a3, 0);
          end;
          if XtensaABI = XTENSA_ABI_WINDOWED then
            EmitXtensaCall8ToCode(ExcRaiseAddr)
          else
            EmitXtensaCallToCode(ExcRaiseAddr);
        end;

      IR_EXC_STORE:
        begin
          { `on E: EFoo do`: store the raised object into E's slot. }
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, IRExcStoreSlot(i));
          xtensa_l32i(reg_xtensa_a4, reg_xtensa_a3, 0);
          EmitSlotAddrXtensa(reg_xtensa_a8, IRA[i]);
          xtensa_s32i(reg_xtensa_a4, reg_xtensa_a8, 0);
        end;

      IR_EXC_MATCH:
        begin
          { jump to the label when the raised class <> this clause's class }
          lblId := IRA[i];
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_CLS);
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_a3, 0);
          EmitLoadConstXtensa(reg_xtensa_a4, Integer(IRIVal[i]));
          skipPos := CodeLen;
          xtensa_beq(reg_xtensa_a3, reg_xtensa_a4, 6);   { equal: skip the jump }
          EmitXtensaJumpToLabel(lblId, LabelFixupCount);
          XtensaPatchSkipOver(skipPos, 1, reg_xtensa_a3, reg_xtensa_a4);
        end;

      IR_EXC_MATCH_HIT:
        begin
          { jump to the label when the raised class = this clause's class }
          lblId := IRA[i];
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_CLS);
          xtensa_l32i(reg_xtensa_a3, reg_xtensa_a3, 0);
          EmitLoadConstXtensa(reg_xtensa_a4, Integer(IRIVal[i]));
          skipPos := CodeLen;
          xtensa_bne(reg_xtensa_a3, reg_xtensa_a4, 6);   { not equal: skip it }
          EmitXtensaJumpToLabel(lblId, LabelFixupCount);
          XtensaPatchSkipOver(skipPos, 9, reg_xtensa_a3, reg_xtensa_a4);
        end;

      IR_EXC_PARK:
        begin
          IREmitNodeXtensa(IRA[i]);
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, IRExcStoreSlot(i));
          xtensa_s32i(reg_xtensa_a2, reg_xtensa_a3, 0);
        end;

      IR_EXC_CLEAR:
        begin
          xtensa_movi(reg_xtensa_a4, 0);
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_OBJ);
          xtensa_s32i(reg_xtensa_a4, reg_xtensa_a3, 0);
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_CLS);
          xtensa_s32i(reg_xtensa_a4, reg_xtensa_a3, 0);
          EmitLoadGlobAddrXtensa(reg_xtensa_a3, BSS_EXC_ADDR);
          xtensa_s32i(reg_xtensa_a4, reg_xtensa_a3, 0);
        end;

      else
        { A value node does nothing at statement level -- the parent that
          consumes it emits it, and emitting it here too runs its whole subtree
          TWICE. The list of value kinds used to be enumerated per backend, in
          five copies that drifted apart (8 of 24 kinds disagreed); it is now
          IRKindIsStatement in ir.inc, which is the x86-64 allowlist hoisted.
          x86-64 has no catch-all here and so never had this class of bug. }
        if IRKindIsStatement(IRKind[i]) then
          IREmitNodeXtensa(i);
    end;
  end;

  { Did every three-byte guess hold? A slot that did not reach is not an error
    any more -- it is the input to the next pass. }
  needRetry := False;
  { direct conditional branches: patch the ones that reach; one that does
    not is emitted over a J on the next pass }
  for f := 0 to XtBrFixCount - 1 do
  begin
    lblId := XtBrFixLbl[f];
    if LabelPositions[lblId] = -1 then
      Error('Unresolved forward branch in Xtensa IR codegen');
    pos := XtBrFixPos[f];
    if XtBrReaches(XtBrFixEnc[f] div 256, LabelPositions[lblId] - pos) then
      Patch24(pos, XtEncodeBr(XtBrFixEnc[f] div 256, (XtBrFixEnc[f] div 16) and 15,
                              XtBrFixEnc[f] and 15, LabelPositions[lblId] - pos))
    else
    begin
      XtBrFar[XtBrFixIR[f]] := True;
      needRetry := True;
    end;
  end;
  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    if LabelPositions[lblId] = -1 then
      Error('Unresolved forward jump in Xtensa IR codegen');
    if (LabelFixupAnchor[f] = -1) and
       not XtensaJReaches(LabelFixupPos[f], LabelPositions[lblId]) then
    begin
      XtWideLabel[lblId] := True;
      jWidened := True;
      needRetry := True;
    end;
  end;
  if needRetry and (attempt >= XT_MAX_RELAX_PASSES) then
    Error('target xtensa: forward-jump relaxation did not settle in ' +
          AIntToStr(XT_MAX_RELAX_PASSES) + ' passes. A forward jump still '
          + 'cannot reach its label with the long form reserved, which should '
          + 'not be possible -- the long form reaches +-2 GB');
  { A windowed procedure whose widest call overflows the outgoing area it
    reserved emits again with an area that holds it, so sp stays constant
    (see XtOutargRegion for why the sp-drop path is not good enough). Only
    when nothing sits on the expression stack at body start, so no earlier
    slot can shift. One extra pass at most: the IR, and so the widest call,
    is the same every pass. }
  if (XtensaABI = XTENSA_ABI_WINDOWED) and (CurProc >= 0) and
     (XtCallOverflowMax * 4 > XtOutargRegion) and
     (saveSpillDepth = XtOutargRegion) then
  begin
    XtOutargRegion := XtCallOverflowMax * 4;
    saveSpillDepth := XtOutargRegion;
    if saveSpillMax < XtOutargRegion then saveSpillMax := XtOutargRegion;
    needRetry := True;
  end;
  if XtFpRec then
  begin
    XtFpRec := False;
    if (OptLevel >= 1) and not XtensaNoFpRebias then
    begin
      fpChosen := XtChooseFpBias;
      if fpChosen <> XT_FP_BIAS then needRetry := True;
    end;
  end;
  until not needRetry;
  XtLitOn := False;
  XtLitCount := 0;

  { CurProc is -1 for the program's MAIN body, which is exactly the body a
    generated far-forward-jump repro puts everything in -- so a `CurProc >= 0`
    guard here would have made this instrument unable to fire in the one case it
    exists to report, and it would have printed nothing and read as "it did not
    fire". Caught by asking it about a program that provably relaxes.
    The one instrument that answers "did the relaxation fire, and how wide did
    it end up" without counting instructions in the artifact -- a mnemonic count
    off a disassembly is NOT an enumeration here, because this backend embeds
    4-byte literals in .text and objdump resyncs across them. Measured: for the
    same program a byte-pattern count and an objdump mnemonic count disagreed,
    and each was right for one ABI. `PXXDBG=a.xtrelax:*` asks the emitter --
    note the `:*`, without which PxxDbgWants reads the topic as empty and this
    can never print, which is not distinguishable from "it did not fire".
    A body whose frame-pointer bias moved takes exactly one extra pass for
    that alone (chosen once, after pass 1), which is not a relaxation, so it
    is not counted here. }
  { jWidened: a body re-emitted only because a direct conditional branch
    fell back to its skip-over form (XtBrFar) widened no jump, and is not
    what this instrument counts. }
  if jWidened and (attempt > 1 + Ord(fpChosen <> XT_FP_BIAS)) and
     PxxDbgWants('a.xtrelax', XtRelaxBodyName) then
  begin
    pos := 0;
    for f := 0 to LabelFixupCount - 1 do
      if LabelFixupAnchor[f] <> -1 then Inc(pos);
    writeln('a.xtrelax: ', XtRelaxBodyName, ': ', AIntToStr(attempt),
            ' passes, ', AIntToStr(pos), ' of ', AIntToStr(LabelFixupCount),
            ' forward jumps widened, body ', AIntToStr(CodeLen - saveCodeLen),
            ' bytes');
  end;

  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    pos := LabelFixupPos[f];
    if LabelFixupAnchor[f] = -1 then
      Patch24(pos, EncodeXtensaJ(LabelPositions[lblId] - pos))
    else
      Patch32(pos, LabelPositions[lblId] - LabelFixupAnchor[f]);
  end;
end;
