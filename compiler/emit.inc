{ SPDX-License-Identifier: MPL-2.0 }
{ ===== Emitter ===== }

procedure EnsureSpaces; forward;
procedure EmitLoadImmArm32(rd: Integer; v: Int32); forward;
procedure EmitLoadImmA64(rd: Integer; v: Int64); forward;
procedure EmitwriteSyscallArm32(dataOff, len: Integer); forward;
procedure xtensa_j(offset: Integer); forward;
procedure xtensa_movi(t, imm12: Integer); forward;
procedure xtensa_mov(dst, src: Integer); forward;
procedure xtensa_syscall; forward;
procedure XtensaEmitLitHeader; forward;
function EmitXtensaCallByAddr(procIdx: Integer): Boolean; forward;

{ Kept out of EmitB so the hot inline path stays a compare and a store. The
  message names the limit because 'code overflow' alone cost a Track T bench
  investigation: it does not say whether the cap is close or wildly exceeded,
  and those want opposite fixes. }
procedure ErrorCodeOverflow;
begin
  { No IntToStr here: emit.inc is included long before sysutils-style helpers
    or the compiler's own AIntToStr are in scope, and MAX_CODE is a constant
    the reader can look up. The value was never the missing information. }
  Error('code overflow: emitted code exceeds MAX_CODE (see compiler/defs.inc). '
        + 'Raise it if this is growth rather than runaway emission; note that '
        + 'LOWER -O levels emit MORE code, so a build that fits at -O2 can '
        + 'still overflow at -O0.');
end;

{ Kept out of EmitB for the same reason ErrorCodeOverflow is: the hot path is a
  compare and a store, and it runs once per emitted BYTE.

  Code[] used to be a fixed 16 MB array -- the single biggest static buffer left
  in the compiler, reserved in full to compile `writeln('hello')`. Doubling from
  64 KB reaches the self-host's 8.8 MB in eight reallocations. MAX_CODE stays the
  hard cap so ErrorCodeOverflow still means what it says.

  The 16 bytes of slack past the capacity are for READERS, not writers: the -S
  disassembler decodes a ModRM/SIB/disp32 tail by reading Code[i+1..i+3] and can
  run a few bytes past the last instruction. Under a fixed 16 MB array that was
  harmless; with an exactly-sized buffer it would be a read off the end.
  feature-dynamic-compiler-tables }
procedure GrowCode;
var n: Integer;
begin
  if CodeLen >= MAX_CODE then ErrorCodeOverflow;
  if CodeCapacity = 0 then n := 65536 else n := CodeCapacity * 2;
  if n > MAX_CODE then n := MAX_CODE;
  SetLength(Code, n + 16);
  CodeCapacity := n;
end;

procedure EmitB(b: Byte); inline;
begin
  if CodeLen >= CodeCapacity then GrowCode;
  Code[CodeLen] := b; Inc(CodeLen);
end;

{ Record a code->code rel32 reference at the CURRENT emission point.

  Call it immediately before writing the 4-byte displacement, so CodeLen is the
  displacement's own offset -- the same convention CallFix uses.

  It exists because a finished rel32 is only correct while nothing moves, and
  dead-code elimination moves things. Every reference NOT recorded somewhere is
  a reference that silently rots the moment a body ahead of it is dropped, which
  is why the recording lives at the emission points rather than in a table
  someone has to remember to extend. feature-emission-size-dce }
procedure RecordCodeRefFull(pos, target, linkReg, anchor: Integer);
{ `linkReg` is the register the slot's branch writes its return address into --
  riscv32 encodes it in rd and a re-patch that guesses gets a jump where a call
  belongs. 0 is x0/reg_zero, i.e. "this slot is a jump". Spelled as the literal
  0 rather than reg_zero because rv32enc.inc is included AFTER this file and
  FPC's seed resolves in source order. }
var n: Integer;
begin
  if CodeRefCount >= CodeRefCapacity then
  begin
    if CodeRefCapacity = 0 then n := CODEREF_BASE else n := CodeRefCapacity * 2;
    SetLength(CodeRefPos, n); SetLength(CodeRefTarget, n);
    SetLength(CodeRefLink, n);
    SetLength(CodeRefAnchor, n);
    CodeRefCapacity := n;
  end;
  CodeRefPos[CodeRefCount] := pos;
  CodeRefTarget[CodeRefCount] := target;
  CodeRefLink[CodeRefCount] := linkReg;
  CodeRefAnchor[CodeRefCount] := anchor;
  Inc(CodeRefCount);
end;

procedure RecordCodeRefAtLink(pos, target, linkReg: Integer);
begin
  RecordCodeRefFull(pos, target, linkReg, -1);
end;

procedure RecordCodeRefAt(pos, target: Integer);
begin
  RecordCodeRefFull(pos, target, 0, -1);
end;

procedure RecordCodeRef(target: Integer);
begin
  RecordCodeRefAt(CodeLen, target);
end;

procedure RecordEntryRoot(procIdx: Integer);
{ "An entry stub calls this proc, and no CallFix says so."

  The counterpart of RecordCodeRefAt for the case where the target IS a proc:
  RecordCodeRefAt keeps a code offset's BYTES alive and re-aims the
  displacement, which is right for a stub nobody owns, and wrong here -- a
  range merely kept is never WALKED, so `main` would survive with every routine
  it calls deleted underneath it. This marks the proc itself, so reachability
  runs from it the way it runs from the program body. }
var n: Integer;
begin
  if procIdx < 0 then Exit;
  if EntryRootCount >= EntryRootCapacity then
  begin
    if EntryRootCapacity = 0 then n := 8 else n := EntryRootCapacity * 2;
    SetLength(EntryRootProc, n);
    EntryRootCapacity := n;
  end;
  EntryRootProc[EntryRootCount] := procIdx;
  Inc(EntryRootCount);
end;

procedure AddDataPtrFix(dataPos, targetOff: Integer);
{ Record a data->data 8-byte pointer relocation: the slot at dataPos is patched
  at link time to (dataBase + targetOff). Used by RTTI and resource emission.
  Grows instead of capping — see the table's note in defs.inc. Lived in
  elfwriter.inc until 2026-08-25; it sits here now next to the other relocation
  recorders, and early enough that every frontend can reach it. }
var n: Integer;
begin
  if DataPtrFixCount >= DataPtrFixCapacity then
  begin
    if DataPtrFixCapacity = 0 then n := DATAPTRFIX_BASE else n := DataPtrFixCapacity * 2;
    SetLength(DataPtrFix, n);
    DataPtrFixCapacity := n;
  end;
  DataPtrFix[DataPtrFixCount].DataPos   := dataPos;
  DataPtrFix[DataPtrFixCount].TargetOff := targetOff;
  Inc(DataPtrFixCount);
end;

{ ===== the one decoder for a negative data-ref sentinel =====

  A backend that needs the address of something EmitRTTI has not produced yet
  emits a negative sentinel instead of an offset, and something later rewrites
  it. There were two rewriters. compiler.pas's fixup loop resolves the eight
  sentinel families for every register target; wasm32 cannot use it at all --
  it has no code->data relocations, so it reaches the same addresses through a
  Data[] cell filled by AddDataPtrFix -- and it had a resolver of its own that
  knew exactly ONE family, the record descriptor.

  Adding the other seven there would have made a second copy of an ordering
  that is delicate for a reason the branches state: the bases are compared with
  `<=`, so a family with a LESS negative base swallows every sentinel of a more
  negative one, and the chain is only correct read top to bottom. A copy of
  that goes stale silently and in one direction -- it keeps compiling, and it
  resolves a PYSIG sentinel as a TypeInfo request.

  So the chain lives here once, and both callers ask it. It reads only globals
  that EmitRTTI / EmitPySignatures / EmitTypeInfoHeaders / EmitResources have
  populated, so the CALLER owns the window: ask before those have run and every
  answer is DATAREF_UNRESOLVED, which is a true statement about a wrong moment.

  `kind` is returned because the two callers have different things to SAY about
  the same failure: for a record descriptor wasm32's message names its two
  customers (a metaclass value and an ARC record copy) and compiler.pas's names
  the relocation. Neither wording is right for the other. }
function ResolveDataRefSentinel(off: Integer; var target: Integer;
                                var kind: Integer; var why: AnsiString): Integer;
var j: Integer;
begin
  target := off; kind := DRK_NONE; why := '';
  if off >= 0 then
  begin
    ResolveDataRefSentinel := DATAREF_NOT_SENTINEL;
    Exit;
  end;
  ResolveDataRefSentinel := DATAREF_UNRESOLVED;

  if off = -100 then
  begin
    kind := DRK_MODTABLE;
    if RTTIRegistryOff >= 0 then
    begin
      target := RTTIRegistryOff;
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      { A sentinel with no table is DROPPED, and the intrinsic then reads
        nil/0. That is a documented answer, not a defect: a module that
        publishes no classes has no registry. }
      ResolveDataRefSentinel := DATAREF_DROP;
    Exit;
  end;
  if off = -101 then
  begin
    kind := DRK_MODTABLE;
    if ResourceTableOff >= 0 then
    begin
      target := ResourceTableOff;
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      ResolveDataRefSentinel := DATAREF_DROP;
    Exit;
  end;

  { FROM HERE THE ORDER IS THE ALGORITHM. Every test is `<=` against a base, so
    a family listed later matches everything an earlier one does; read as a
    chain, most negative base first, it is exact, and reordered it is silently
    wrong. PYSIGD (700000) before PYSIG (600000) before TYPEINFO_REQ (500000)
    before ENUM_RTTI (400000) before RECORD_RTTI (200000) before CLASSREF
    (100000). }
  if off <= -PYSIGD_DATAREF_BASE then
  begin
    kind := DRK_PYSIGD;
    j := -off - PYSIGD_DATAREF_BASE;
    if (j >= 0) and (j < PyDfltPendCount) and (PyDfltPendOff[j] >= 0) then
      target := PyDfltPendOff[j]
    else
      { orphaned by a rolled-back trial parse: write it to the bit bucket. The
        array slot stays PYSIG_DFLT_UNSET and the consumer complains, where the
        param name is known. See PyDfltScratchOff in defs.inc. }
      target := PyDfltScratchOff;
    ResolveDataRefSentinel := DATAREF_RESOLVED;
    Exit;
  end;
  if off <= -PYSIG_DATAREF_BASE then
  begin
    kind := DRK_PYSIG;
    j := -off - PYSIG_DATAREF_BASE;
    if (j >= 0) and (j < ProcCount) and (ProcSigOff[j] >= 0) then
      target := ProcSigOff[j]
    else
      { A callee that got no record -- a synthesized wrapper, or a def
        EmitPySignatures does not recognise. Point it at the ZEROED scratch
        record: TotN = 0, so the bridge fills nothing and behaves exactly as it
        did before signatures existed. This was a hard Error and it FAILED FOUR
        TESTS at once the moment a bound method crossed a module boundary -- a
        missing signature must degrade to the old behaviour, never refuse to
        build. }
      target := PyDfltScratchOff;
    ResolveDataRefSentinel := DATAREF_RESOLVED;
    Exit;
  end;
  if off <= -TYPEINFO_REQ_DATAREF_BASE then
  begin
    kind := DRK_TYPEINFO;
    j := -off - TYPEINFO_REQ_DATAREF_BASE;
    if (j >= 0) and (j < TypeInfoReqCount) and (TypeInfoReqOff[j] >= 0) then
    begin
      target := TypeInfoReqOff[j];
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      why := 'TypeInfo() of a type with no RTTI header';
    Exit;
  end;
  if off <= -ENUM_RTTI_DATAREF_BASE then
  begin
    kind := DRK_ENUMRTTI;
    j := -off - ENUM_RTTI_DATAREF_BASE;
    if (j >= 0) and (j < EnumTypeCount) and (EnumTypeRTTIOff[j] >= 0) then
    begin
      target := EnumTypeRTTIOff[j];
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      why := 'TypeInfo of an enum type with no RTTI';
    Exit;
  end;
  if (off <= -RECORD_RTTI_DATAREF_BASE) and (off > -SYM_RTTI_DATAREF_BASE) then
  begin
    kind := DRK_RECRTTI;
    j := -off - RECORD_RTTI_DATAREF_BASE;
    if (j >= 0) and (j < UClsCount) and (UClsRTTIOff[j] >= 0) then
    begin
      target := UClsRTTIOff[j];
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      why := 'record reference to a record with no RTTI';
    Exit;
  end;
  if off <= -CLASSREF_DATAREF_BASE then
  begin
    kind := DRK_CLASSREF;
    j := -off - CLASSREF_DATAREF_BASE;   { recover class index ci }
    if (j >= 0) and (j < UClsCount) and (UClsRTTIOff[j] >= 0) then
    begin
      target := UClsRTTIOff[j];
      ResolveDataRefSentinel := DATAREF_RESOLVED;
    end
    else
      why := 'class reference to a class with no RTTI (no published members?)';
    Exit;
  end;
  { A negative offset ABOVE every base (-1 .. -99999, minus the two module
    tables). compiler.pas's chain left these completely untouched and the
    extraction keeps that exactly: reporting NOT_SENTINEL means the caller
    passes the value through as it always did, so this refactor cannot change
    what any register target emits.

    It is very likely a defect wherever it appears -- a negative Data[] offset
    is not an address -- but that is a claim this function has no evidence for,
    and turning a silent pass-through into an Error on the strength of it would
    be a behaviour change hidden inside a deduplication. A caller that CANNOT
    use the value (wasm32 cannot: it must produce a real cell) refuses it at
    the point where it knows that, and says so in its own words. }
  ResolveDataRefSentinel := DATAREF_NOT_SENTINEL;
end;

procedure AddMethodFix(dataPos, procIdx, kind: Integer);
{ Record a code-address relocation into Data[]: the 8-byte slot at dataPos is
  patched to the entry address of Procs[procIdx]. Every VMT slot and every RTTI
  method entry goes through here.

  This is the ONE append point. There were nine, each a hand-written
  guard/store/store/Inc quartet -- and two of them (NilPy's VMT emitter) had no
  guard at all, so a class-dense NilPy program wrote past the end of the fixed
  array with nothing to say so. A single chokepoint is what makes that class of
  bug unstateable rather than merely unlikely. }
var n: Integer;
begin
  if MethodFixCount >= MethodFixCapacity then
  begin
    if MethodFixCapacity = 0 then n := METHFIX_BASE else n := MethodFixCapacity * 2;
    SetLength(MethodFixups, n);
    MethodFixCapacity := n;
  end;
  MethodFixups[MethodFixCount].DataPos := dataPos;
  MethodFixups[MethodFixCount].ProcIdx := procIdx;
  {STAGE2}
  Inc(MethodFixCount);
end;

{ Drop every method fixup whose target has NO BODY, leaving the slot at the nil
  it was reserved with. Called once, at the single point where all code is
  emitted and DCE has run, just before the writer dispatch -- so MethodFixCount
  is already correct for the four object writers that size .rela.data from it
  and the six loops that resolve a slot, and none of them needs to know.

  WHAT WAS WRONG. Every writer resolves a slot as `entry + BodyAddr', and a
  routine with no body has BodyAddr = -1. The slot then holds THE ADDRESS ONE
  BYTE BELOW THE ENTRY POINT: in range, plausible, and dereferenced the first
  time anything calls through it. Measured on test/test_emit_obj.pas -- three
  such words in the linked executable, and in an --emit-obj object three
  .rela.data entries reading `.text - 1'.

  WHO HAS NO BODY, both by declaration and both normal:
    - an INTERFACE method (IInterface.QueryInterface and its two siblings were
      the three above). An interface is a signature and nothing else.
    - an ABSTRACT method (TStream.Read). A descendant supplies the body; the
      base class slot has none to name.
  The Procs[] entry exists in both cases and carries a real signature, which is
  why the guard at the recording site -- `if procIdx >= 0' -- passes: it asks
  whether a routine is KNOWN, and the question here is whether it has CODE.

  WHY NIL IS THE ANSWER AND NOT AN ERROR. The @proc sibling (ProcAddrFix, in
  elfwriter.inc) refuses a bodiless routine at link time, and that is right
  there -- taking the address of a routine with no body is a program bug. It is
  not one here: `nil' is precisely what typinfo's GetMethodAddr documents for
  "no address", and it is what the RTTI record already holds. Making this an
  error was tried and refused every program that uses TStream.
  ALSO NOT A RELOCATION AGAINST THE NULL SYMBOL: that spells the same nil, but
  it leaves an entry in .rela.data for a slot with no target, and under
  --function-sections the whole point is that nothing names a section it does
  not mean. Dropping the fixup is the same value with nothing left over. }
{ Collapse two fixups naming the SAME .data slot into the last of them.

  THE DUPLICATE IS NOT A BUG AT THE RECORDING SITE. Several passes legitimately
  fill one VMT slot -- a declaration and then an override sweep, an inherited
  copy and then the class's own -- and for an EXECUTABLE that is harmless: each
  writer patches the slot with PatchDataU64, so the last write wins and two
  identical writes are one.

  IT IS A BUG IN AN OBJECT, AND ONLY ON THE SHT_REL TARGETS, WHICH IS WHY
  NOTHING SAW IT FOR A YEAR. RELA carries its addend explicitly, so applying an
  identical entry twice writes the same value twice and x86-64/riscv32/aarch64
  are unaffected -- they merely carry a redundant row. SHT_REL keeps the addend
  IN THE FIELD, so the second application re-reads the ALREADY RESOLVED word as
  the addend and adds the base again. MEASURED AGAINST GNU ld (2026-09-22,
  i386, test/reloc_resolve_probe.c): .data+0xb0 came out 0x100a00b1 where
  0x8054f51 was meant, and 0x8054f51 + 0x804b160 is exactly that. A doubled
  base in a VMT slot, in an object that links, from a relocation table where
  every single entry is individually correct.

  THE HARNESS COULD NOT SEE IT EITHER, and that is the part worth keeping: it
  resolves and compares .text, and this lives in .data. A per-entry assertion
  cannot express it at all -- the invariant is about a PAIR of entries, like
  the section-bounds one in reloc_resolve_check.py's structural_check.

  Found while writing the arm32 writer, which is the second SHT_REL target;
  fixed here rather than in either writer because MethodFixCount is what sizes
  .rel.data in all four, and a writer that filtered while the count did not
  would truncate its own section.

  KEEPING THE LAST, NOT THE FIRST, because that is what the executable's
  last-write-wins already does: where two fixups name one slot with DIFFERENT
  procs, the object must resolve to the same routine the executable calls.
  Open addressing over a power-of-two table, walked BACKWARD so the first entry
  a slot's key reaches is its last registration. DataPos is 8-aligned, so the
  low three bits carry no information and the key drops them. }
procedure DropDuplicateMethodFixups;
var i, keep, cap, h, dpos: Integer;
    seenPos: array of Integer;
    isDup: array of Boolean;
begin
  if MethodFixCount <= 1 then Exit;
  cap := 64;
  while cap < MethodFixCount * 2 do cap := cap * 2;
  SetLength(seenPos, cap);
  for i := 0 to cap - 1 do seenPos[i] := -1;
  SetLength(isDup, MethodFixCount);
  for i := MethodFixCount - 1 downto 0 do
  begin
    dpos := MethodFixups[i].DataPos;
    h := (dpos shr 3) and (cap - 1);
    while (seenPos[h] >= 0) and (seenPos[h] <> dpos) do
      h := (h + 1) and (cap - 1);
    if seenPos[h] = dpos then
      isDup[i] := True          { a LATER fixup already claimed this slot }
    else
    begin
      isDup[i] := False;
      seenPos[h] := dpos;
    end;
  end;
  keep := 0;
  for i := 0 to MethodFixCount - 1 do
    if not isDup[i] then
    begin
      MethodFixups[keep] := MethodFixups[i];
      Inc(keep);
    end;
  MethodFixCount := keep;
end;

procedure DropBodilessMethodFixups;
var i, keep: Integer;
begin
  keep := 0;
  for i := 0 to MethodFixCount - 1 do
    if Procs[MethodFixups[i].ProcIdx].BodyAddr >= 0 then
    begin
      MethodFixups[keep] := MethodFixups[i];
      Inc(keep);
    end;
  MethodFixDropped := MethodFixCount - keep;
  MethodFixCount := keep;
  DropDuplicateMethodFixups;
end;

procedure EmitI32(v: Int64);
begin
  EmitB(Byte(v and $FF)); EmitB(Byte((v shr 8) and $FF));
  EmitB(Byte((v shr 16) and $FF)); EmitB(Byte((v shr 24) and $FF));
end;

procedure I386CsRecord(kind, pos: Integer);
{ See I386CsRecPos. Only i386 C under --dce: nothing else reads it. }
begin
  if (TargetArch <> TARGET_I386) or (not CProgramMode) or (not DceEnabled) or (CurProc < 0) then Exit;
  if I386CsRecCount >= Length(I386CsRecPos) then
  begin
    SetLength(I386CsRecPos, 2 * I386CsRecCount + 256);
    SetLength(I386CsRecProc, 2 * I386CsRecCount + 256);
    SetLength(I386CsRecKind, 2 * I386CsRecCount + 256);
  end;
  I386CsRecPos[I386CsRecCount] := pos;
  I386CsRecProc[I386CsRecCount] := CurProc;
  I386CsRecKind[I386CsRecCount] := kind;
  Inc(I386CsRecCount);
end;

procedure I386CsKeepProc(p: Integer);
begin
  if p < 0 then Exit;
  if p >= Length(I386CsKeep) then SetLength(I386CsKeep, p + 256);
  I386CsKeep[p] := True;
end;

procedure EmitFrameDisp386(modrm10: Byte; off: Int64);
{ The ModRM and displacement of an i386 [ebp+off] (rm=101) or [esp+off]
  (rm=100, its SIB $24 emitted here too) operand, given the mod=10 ModRM a
  hand-encoded site used to write before a disp32. Short when it fits: mod=01
  and a disp8, 3 bytes fewer; [esp+0] drops the displacement altogether
  (mod=00). [ebp+0] keeps a disp8 -- mod=00 rm=101 means disp32 with no base.
  A frame operand is never patched after it is emitted, and every jump around
  one is measured from CodeLen, so the shorter form is safe at any such site.
  i386 kern/misc.o (GRUB): 1744 [ebp] and 604 [esp] sites, 14.7% of .text. }
var rm, modrm, opAt, op, pre: Integer;
begin
  { STORE THEN RELOAD. `x = ...; ... = x ...`: the statement that stored x
    left it in eax, so the next statement's `mov eax, [ebp+x]` as its very
    first instruction reads back what eax holds. Only a COMMITTED store
    (I386StoreEnd): it ended an IR_STORE_SYM statement, whose jumps all land
    before the store, and nothing has been emitted since but this load's
    opcode -- a label in between, or the shared epilogue's entry, clears it.
    Not a 16-bit form (66): a 66 in front of either keeps both. Linux's
    16-bit setup had 240 of these pairs. }
  opAt := CodeLen - 1;                 { the opcode the caller just wrote }
  pre := -1;
  if opAt >= 1 then pre := Code[opAt - 1];
  op := -1;
  if opAt >= 0 then op := Code[opAt];
  { a byte store and its zero- or sign-extending reload: the byte is al, so
    the reload is `movzx/movsx eax, al`, a byte shorter. (Not dropped: a
    join can reach the store with eax wider than the byte.) }
  if (modrm10 = $85) and (I386StoreEnd >= 0) and (I386StoreEnd = opAt - 1) and
     (off = I386StoreOff) and (I386StoreW = 1) and (pre = $0F) and ((op = $B6) or (op = $BE)) then
  begin
    EmitB($C0);                        { movzx/movsx eax, al }
    I386StoreEnd := -1;
    Exit;
  end;
  if (modrm10 = $85) and (I386StoreEnd >= 0) and (I386StoreEnd = opAt) and
     (off = I386StoreOff) and (op = $8B) and (pre <> $66) and (I386StoreW = 4) then
  begin
    Dec(CodeLen);                      { the 8B: eax already holds [ebp+off] }
    I386StoreEnd := -1;
    Inc(I386FoldHits);
    Exit;
  end;
  I386StoreEnd := -1;
  rm := modrm10 and 7;
  modrm := modrm10 and $3F;            { reg and rm, mod cleared }
  if (rm = 4) and (off = 0) then
  begin
    EmitB(Byte(modrm)); EmitB($24);    { mod=00 [esp] }
  end
  else if (off >= -128) and (off <= 127) then
  begin
    EmitB(Byte(modrm or $40));         { mod=01 }
    if rm = 4 then EmitB($24);
    EmitB(Byte(off and $FF));
  end
  else
  begin
    EmitB(modrm10);
    if rm = 4 then EmitB($24);
    EmitI32(off);
  end;
  { a 32-bit `mov [ebp+off], eax`: a candidate, committed by the statement
    loop when it is what ended an IR_STORE_SYM }
  if (modrm10 = $85) and ((op = $89) or (op = $88)) and (pre <> $66) then
  begin
    I386StoreCandEnd := CodeLen;
    I386StoreCandOff := off;
    if op = $88 then I386StoreCandW := 1 else I386StoreCandW := 4;
  end;
end;

procedure EmitI64(v: Int64);
begin
  EmitI32(v and $FFFFFFFF);
  { 32-bit backends mis-lower `v shr 32` for small Int64 values when this
    compiler self-hosts. Most emitted x86-64 immediates are small; avoid the
    shift there and keep the wide path for native/full-width cases. }
  if (v >= 0) and (v <= 2147483647) then
    EmitI32(0)
  else if (v < 0) and (v >= -2147483648) then
    EmitI32($FFFFFFFF)
  else
    EmitI32((v shr 32) and $FFFFFFFF);
end;

procedure Patch32(pos: Integer; v: Int64);
begin
  Code[pos]   := Byte(v and $FF); Code[pos+1] := Byte((v shr 8) and $FF);
  Code[pos+2] := Byte((v shr 16) and $FF); Code[pos+3] := Byte((v shr 24) and $FF);
end;

procedure Patch24(pos: Integer; v: Integer);
begin
  Code[pos]   := Byte(v and $FF); Code[pos+1] := Byte((v shr 8) and $FF);
  Code[pos+2] := Byte((v shr 16) and $FF);
end;

{ Patch8(pos: Integer; v: Byte) lived here and is DELETED, not deprecated.

  Every one of its 21 call sites passed `CodeLen - (pos + 1)` -- a rel8 jump
  displacement -- and its `v: Byte` parameter truncated that Integer AT THE
  CALL, silently, with no warning from the compiler. It was the third and
  worst-disguised spelling of
  bug-a-a-rel8-jump-patch-truncates-silently-when-its-span-grows, worst because
  it already looked like a checked helper: a fix aimed at the raw `Byte(...)`
  stores would have converted the other two spellings, left all 21 of these
  truncating, and reported the job done.

  The call sites are now PatchRel8 (rel8.inc), which refuses what it cannot
  encode. Nothing else ever called Patch8, so there is no byte-patching need
  left for it to serve -- and leaving an unused truncating helper in a file
  full of emitters is an invitation, not a convenience. `Code[pos] := v` is
  what to write if a raw byte store is ever genuinely wanted. }


{ -O1 pass 3 (constant-load size peephole): the historic form is always the
  10-byte `movabs rax, imm64` (48 B8 + 8 bytes). Under -O1 shrink the common
  small/zero constants — every consumer only cares that rax ends up holding v,
  and these encodings zero/sign-extend to the full register:
    v=0            -> `xor eax, eax`      (31 C0)          2 bytes
    0..2^32-1      -> `mov eax, imm32`    (B8 + 4)         5 bytes (zero-ext)
    -2^31..-1      -> `mov rax, imm32`    (48 C7 C0 + 4)   7 bytes (sign-ext)
  MovRaxImm is x86-64-only (48 B8 is REX.W movabs); the 32-bit/ARM/RISC-V
  backends never call it. Gated on OptLevel so -O0 stays byte-identical. }
procedure MovRaxImm(v: Int64);
begin
  if OptLevel >= 1 then
  begin
    if v = 0 then
      begin EmitAsmX64(['xor eax, eax']); Exit; end
    else if (v >= 0) and (v <= $FFFFFFFF) then
      begin EmitAsmX64(['mov eax, %', v]); Exit; end { (zero-extends) }
    else if (v >= -2147483648) and (v <= 2147483647) then
      begin EmitAsmX64(['mov rax, %', v]); Exit; end; { (sign-extends) }
  end;
  EmitB($48); EmitB($B8); EmitI64(v);                                         { movabs rax, imm64 }
end;
procedure MovRbxImm(v: Int64); begin EmitB($48); EmitB($BB); EmitI64(v); end;
procedure MovRdiImm(v: Int64); begin EmitB($48); EmitB($BF); EmitI64(v); end;
procedure MovRsiImm(v: Int64); begin EmitB($48); EmitB($BE); EmitI64(v); end;
procedure MovRdxImm(v: Int64); begin EmitB($48); EmitB($BA); EmitI64(v); end;

{ `cmp rcx, <const>` for an ARBITRARY Int64. x86-64 has no CMP r/m64, imm64 --
  the `48 81 F9` form takes an imm32 that is SIGN-EXTENDED to 64 bits -- so a
  set element outside int32 silently compared against its sign-extended low 32
  bits: `q in [4294967297]` was TRUE for q = 1. The boundary measured exactly at
  2^31 (2147483647 in, 2147483648 out), which is the immediate's range, not any
  property of sets.

  The wide arm pushes and pops rdx so this needs no liveness argument about the
  surrounding expression -- POP does not modify EFLAGS, so the conditional jump
  that follows the compare still reads the compare's own flags. Two bytes, and
  only on the path that could not be encoded anyway.
  bug-p-set-membership-item-constant-truncated-to-32-bits }
procedure CmpRcxImm(v: Int64);
begin
  if (v >= -2147483648) and (v <= 2147483647) then
    begin EmitAsmX64(['cmp rcx, %', v]); end
  else
  begin
    EmitAsmX64(['push rdx']);
    MovRdxImm(v);                                               { movabs rdx,i64}
    EmitAsmX64([
      'cmp rcx, rdx',
      'pop rdx']);
  end;
end;

{ The ONE place the x86-64 kernel-entry instruction is emitted, which is what
  lets --rtl-libc convert all 43 sites without touching a single caller: every
  caller has already set up the RAW convention (rax = nr, then rdi/rsi/rdx/r10/
  r8/r9), and the thunk converts from that. Emitting a 5-byte call rather than
  the ~140-byte body inline is not a size preference -- inlining it overflows
  rel8 jump patches that span a syscall, silently.
  feature-port-rtl-over-libc }
procedure EmitSyscall;
begin
  if (RtlOverLibc or KernelTranslated) and (TargetArch = TARGET_X86_64) then
  begin
    { REFUSED rather than emitted wrong: at -O3 EmitExternalIndirectCall wraps
      the call in FloatPoolSave/Restore, which address the float-resident pool
      at [rbp + FxSaveBase] -- and FxSaveBase is PER FUNCTION. In a shared
      out-of-line thunk rbp belongs to whichever caller jumped in, so those
      stores would land in that caller's frame at another function's offset and
      silently corrupt it. A loud refusal now beats a wrong value later; lifting
      it means saving the pool at the call site rather than in the thunk. }
    if OptLevel >= 3 then
      Error('--rtl-libc is not supported with -O3 yet: the shared syscall thunk '
            + 'cannot carry -O3''s per-function float-register pool (FxSaveBase '
            + 'is frame-relative). Build the libc-mode program at -O2 or lower.');
    if LibcSyscallCallCount >= MAX_CALLFIX then
      Error('too many --rtl-libc syscall sites');
    EmitB($E8);                                   { call rel32 -> thunk }
    LibcSyscallCallPos[LibcSyscallCallCount] := CodeLen;
    Inc(LibcSyscallCallCount);
    EmitI32(0);                                   { patched by EmitLibcSyscallThunk }
  end
  else begin EmitB($0F); EmitB($05); end;
end;

{ The aarch64 kernel entry, the counterpart of EmitSyscall. Every caller has
  set up Linux's convention (x8 = nr, x0..x5) and expects x1..x30 back
  unchanged, as `svc #0` leaves them. Under --os=freebsd the 4-byte `svc`
  becomes a 4-byte `bl` to the shared thunk (EmitLibcSyscallThunk), so no
  hand-coded branch distance around a site moves. `bl` writes x30, which
  every compiled body has already saved in its prologue; a LEAF routine that
  returns through x30 after the call uses EmitSvcA64Leaf instead.
  feature-port-freebsd-native }
procedure EmitSvcA64;
begin
  if KernelTranslated then
  begin
    if LibcSyscallCallCount >= MAX_CALLFIX then
      Error('too many --os=' + KernelOsName + ' syscall sites');
    LibcSyscallCallPos[LibcSyscallCallCount] := CodeLen;
    Inc(LibcSyscallCallCount);
    EmitI32($94000000);                       { bl thunk (patched) }
  end
  else
    EmitI32($D4000001);                       { svc #0 }
end;

{ EmitSvcA64 for a leaf stub that `ret`s through x30 after the call: x30 is
  parked on the stack around the `bl`. Only under translation; the Linux
  bytes are the bare `svc`. }
procedure EmitSvcA64Leaf;
begin
  if KernelTranslated then
  begin
    EmitI32($F81F0FFE);                       { str x30, [sp, #-16]! }
    EmitSvcA64;
    EmitI32($F84107FE);                       { ldr x30, [sp], #16 }
  end
  else
    EmitI32($D4000001);                       { svc #0 }
end;

{ The i386 kernel entry: `int 0x80`, Linux's convention (eax = nr, ebx ecx
  edx esi edi ebp). ONE emitter so a translated --os can turn every raw site
  into a call to its thunk, as EmitSyscall and EmitSvcA64 do for x86-64 and
  aarch64. The text-assembler sites (`int 128` in EmitAsm386 strings) come
  here too, from that assembler's `int`. Checked 2026-11-13 by making this
  emit `int 0x81` for a build: 29 i386 programs (plain, --threadsafe, -g) then
  had no CD 80 pair left except one inside a call's rel32.
  feature-port-libc-family-openbsd-netbsd-minix }
procedure EmitInt80;
begin
  if KernelTranslated then
  begin
    { --os=minix: a 5-byte call to the shared thunk (EmitLibcSyscallThunk's
      i386 arm) in place of the 2-byte int. Every site was written for int
      $0x80's contract -- eax = nr, ebx..ebp = arguments, everything but eax
      kept -- and the thunk keeps it. }
    if LibcSyscallCallCount >= MAX_CALLFIX then
      Error('too many --os=' + KernelOsName + ' syscall sites');
    EmitB($E8);
    LibcSyscallCallPos[LibcSyscallCallCount] := CodeLen;
    Inc(LibcSyscallCallCount);
    EmitI32(0);                                   { patched by EmitLibcSyscallThunk }
  end
  else begin EmitB($CD); EmitB($80); end;
end;

var
  { Set around EmitGlobRef while an inline template's .code32 global is
    replayed: 32-bit code has no rip-relative form, so the operand must stay
    absolute. feature-c-inline-asm-code32-mode }
  GlobRefForceAbs: Boolean;
  { >= 0: the operand before this displacement is ALREADY rip-relative (an
    inline asm template's, EncAsmRipForm) with this many instruction bytes
    after the disp32; record PC32, rewrite nothing (AsmBlitBuffered) }
  GlobRefRipTrail: Integer = -1;

function PICRefsAreRipRelative: Boolean;
{ Will a global/data reference emitted right now become rip-relative? ONE
  predicate because two readers must agree: EmitGlobRef, which rewrites the
  operand, and the text assembler, which has to choose the `lea` form up front
  for `mov reg, @glob`. If they disagreed, the encoder would emit a lea and the
  writer would patch it absolute -- a wrong address with no diagnostic. }
begin
  Result := (TargetArch = TARGET_X86_64) and (not EncToAsmBuffer) and (not GlobRefForceAbs);
end;

{ Declaration order matters here and FPC is the only thing that checks it.
  TryI386PcRelStore calls GlobRefTrailingImm, so it has to come after it.
  PXX prescans headers and accepts either order; FPC is single-pass and does
  not, and gate.sh quick's FPC seed canary is the only gate that sees the
  difference -- `make compiler/pascal26` and --tier quick both passed with
  this function still below its caller. Measured 2026-09-01. }
function GlobRefTrailingImm(op, prev, modrm: Byte; var trail: Integer): Boolean;
{ How many instruction bytes follow the disp32 of an absolute memory operand?
  A rip-relative displacement is measured from the END of the instruction, so
  this is the correction the writers apply -- and getting it wrong does not
  crash: the access lands a few bytes off, in a NEIGHBOURING variable.

  MEASURED, and the measurement is the whole point. A census over five
  --emit-obj objects said ZERO sites have a trailing immediate, so the first
  version of this rewrite ignored the question. It was wrong for 13 of 191
  sites in a --threadsafe build: EmitReleaseHeapLock emits `mov dword [@glob],
  0` (C7 /0 with imm32), the release wrote four bytes past the lock word, the
  lock was never freed and every worker thread spun forever. The census was not
  false, it was VACUOUS -- none of the five programs used --threadsafe, so the
  population could not contain the shape. Re-measured by instrumenting the
  emitter itself, over a build that does: 8B/89/8D/63/87/FF/39 and the 0F pairs
  carry nothing, C7 carries four.

  Returns FALSE for an opcode not listed, and the caller then leaves the
  operand ABSOLUTE -- which is exactly what it did before any of this, so an
  unrecognised encoding loses position-independence and never correctness. That
  direction is deliberate: the alternative is guessing a width. }
begin
  trail := 0;
  Result := True;
  { inline asm reaches here too (Linux's _static_cpu_has: `testb $1,
    %a[cap_byte]`, F6 /0 ib). Left absolute, the operand was R_X86_64_32S,
    and in arch/x86/boot/startup (run at its physical address before the
    kernel's mapping) the read faulted: a triple fault after decompression.
    gcc writes `sym(%rip)`. F6/F7's reg field picks the form: /0 and /1 are
    test with an immediate (1 or 4 bytes), /2../7 (not, neg, mul, div)
    carry none. 0F BA is bt/bts/btr/btc with an imm8.
    bug-c-inline-asm-test-of-a-global-stays-absolute }
  if (op = $F6) and (prev <> $0F) then
  begin
    if ((modrm shr 3) and 7) <= 1 then trail := 1;
    Exit;
  end;
  if (op = $F7) and (prev <> $0F) then
  begin
    if ((modrm shr 3) and 7) <= 1 then trail := 4;
    Exit;
  end;
  if (prev = $0F) and (op = $BA) then begin trail := 1; Exit; end;
  { (behind 0F these bytes are other instructions: xadd, SSE) }
  if prev <> $0F then
    case op of
      $80, $C0, $C1: begin trail := 1; Exit; end;   { grp1 r/m8 imm8, shifts by imm8 }
      $D0, $D1, $D2, $D3: Exit;                     { shifts by 1 or cl }
    end;
  case op of
    { no immediate: mov r/m<->r, lea, movsxd, xchg, cmp, inc/dec/call/jmp/push,
      and the arithmetic r/m forms }
    $88, $89, $8A, $8B, $8D, $63, $87, $FF,
    $01, $03, $09, $0B, $21, $23, $29, $2B, $31, $33, $39, $3B, $85: trail := 0;
    $C7, $81, $69: trail := 4;   { imm32 forms: mov/grp1/imul }
    $C6, $83, $6B: trail := 1;   { imm8 forms }
  else
    { two-byte opcodes reached as 0F xx: cmpxchg, movzx, movsx, cmov, setcc --
      none of the ones this compiler emits carries an immediate. `prev` is only
      consulted here, AFTER the one-byte table has had its say, because $B1 is
      also a one-byte `mov cl, imm8`. }
    if prev = $0F then trail := 0 else Result := False;
  end;
  if modrm = 0 then ;   { reserved: F6/F7 need the reg field to decide, and are
                          deliberately not in the table above until measured }
end;

procedure EmitPicAnchorInto(reg: Integer);
{ Put a PC anchor -- an address in .text that this instruction's displacement can
  be measured from -- into reg. Callers must have established that reg is dead.

  TWO SOURCES, ONE MECHANISM. A body with a frame parked the anchor once in
  X386PicSlot at entry, so this is a 6-byte load from the frame. A FRAMELESS body
  has nowhere to park it, so the anchor is materialised inline instead: `call .L;
  .L: pop reg`, which is also 6 bytes and needs no ebp, no slot and no prologue.
  The instruction sequence that follows is identical either way.

  Without the second source the frameless body converts NOTHING, and measured on
  the pcrel subject that was every one of the 39 absolute .text relocations left
  after four families had landed -- not one of them an unhandled opcode.

  The inline form pays for itself: a `call` that is not matched by a `ret`
  unbalances the CPU's return-address predictor, so every return in that body
  mispredicts. That is why gcc emits a shared __x86.get_pc_thunk rather than
  inline call/pop in code it expects to be hot. It is confined here to bodies
  with no frame -- in this compiler's output that is the main body, which runs
  once -- and the framed path, which is all of the rest, keeps the cheap load.

  X386PicAnchor is UPDATED per site on the inline path, because the anchor is
  per site there. The framed path never touches it: its anchor is the body's. }
begin
  if X386PicSlot <> 0 then
  begin
    EmitB($8B);
    EmitFrameDisp386(Byte($80 or (reg shl 3) or $05), X386PicSlot);   { mov reg, [ebp+slot] }
  end
  else
  begin
    EmitB($E8); EmitI32(0);        { call .L  (displacement 0 = the next insn) }
    X386PicAnchor := CodeLen;      { .L is HERE: the address `call` pushed }
    EmitB(Byte($58 or reg));       { pop reg }
  end;
  { an imported variable: reg := [reg + (slot - anchor)], the import's
    address from its private .data slot, so the instruction that follows
    addresses it with displacement 0 and carries no relocation of its own }
  if X386ImpPending > 0 then
  begin
    EmitB($8B); EmitB(Byte($80 or (reg shl 3) or reg));   { mov reg, [reg+disp32] }
    FixupEnsure;
    FixupPCRel[FixCount] := True;
    FixupPicDelta[FixCount] := CodeLen - X386PicAnchor;
    FixupHiLo[FixCount] := False;
    Fixups[FixCount].CodePos := CodeLen;
    Fixups[FixCount].DataOff := X386ImpPending - 1;
    Inc(FixCount);
    EmitI32(0);
    X386ImpUsed := True;
  end;
end;

function I386PicBaseUsable(reg: Integer): Boolean;
{ Whether reg can serve as the anchor base in a mod=10 ModRM.

  esp (4) cannot: rm=100 selects a SIB byte rather than a base register, so the
  encoding would mean something else entirely. ebp (5) could be encoded, but
  loading the anchor into it destroys the frame pointer the slot is addressed
  through -- and the slot is read again by every later reference in the body.
  Both refuse, and a refusing site keeps its absolute form. }
begin
  I386PicBaseUsable := (reg <> 4) and (reg <> 5);
end;

function I386PrefixBefore(pos: Integer): Boolean;
{ Is the byte at pos-1 a legacy instruction prefix?

  THIS IS THE GUARD THAT MAKES EVERY REWRITE IN THIS FILE SAFE, and it was
  missing for four families. A rewrite rewinds CodeLen past the opcode and its
  ModRM and emits new instructions in front of the original -- but a prefix the
  caller already emitted sits BEFORE the opcode, so it is not rewound, and it
  binds to whatever is emitted next instead.

  MEASURED, on `mov [glob], ax` (`66 89 05 <d32>`): the store wrapper produced
  `66` + `push ecx`, which the CPU reads as `push cx` -- TWO bytes pushed and
  four popped -- and the original store lost its `66` and wrote four bytes where
  it meant two. The body returned to address 0x1. The load family had the same
  latent defect for `66 8B 05` and had not been caught only because the pcrel
  subject's `short` reads come out as 0F B7/0F BF, which carry no prefix.

  It REFUSES rather than re-emitting the prefix in the right place, because
  scanning backwards for a prefix cannot be made sound: the preceding byte may
  be the last byte of the previous instruction and merely LOOK like one. False
  refusals cost position-independence on a handful of 16-bit accesses; a false
  acceptance costs a wrong-width memory access, which is silent.

  AND THE FALSE REFUSALS ARE NOT A HANDFUL OF 16-BIT ACCESSES. That estimate
  assumed the trigger was a real prefix; the trigger is any byte in the set
  turning up as DATA. Measured 2026-09-06: `Halt(code)` in PXXIoCheck emits
  `8b 45 f0` (`mov -0x10(%ebp),%eax`) and then `a3 <moffs>`, and the `f0` of
  the displacement reads as LOCK -- so `test-emit-obj` carried one absolute
  .text relocation with nothing wrong. WORSE, THE COUNT MOVED WITH UNRELATED
  CODE: one extra local in that routine takes `code` off -0x10 and the count
  goes 1 -> 0, so the row flapped green and red as lib/rtl shifted stack
  offsets, and a green reading meant only that no displacement happened to end
  in a prefix byte that day.

  X386InstrStart IS THE WAY OUT, and it is deliberately not the obvious one.
  Announcing every PREFIX would be sound only if every prefix emission
  announced -- and a missed one flips this to accept, which is the silent
  wrong-width access above. Announcing the instruction's START inverts that: a
  site that does not set it leaves an earlier, SMALLER offset, `pos` does not
  match, and the byte test refuses exactly as before. Adoption is therefore
  incremental and a miss costs only position-independence. }
begin
  I386PrefixBefore := False;
  if pos < 1 then Exit;
  { The call site said this instruction begins HERE, so there is nothing of it
    in front of pos and the byte before belongs to the previous instruction. }
  if pos = X386InstrStart then Exit;
  case Code[pos-1] of
    $66, $67, $F0, $F2, $F3,                { opsize, addrsize, lock, rep }
    $2E, $36, $3E, $26, $64, $65:           { segment overrides }
      I386PrefixBefore := True;
  end;
end;

function TryI386PcRelStore(var popReg: Integer): Boolean;
{ The store half of the i386 PC-relative conversion. A store must KEEP its
  source, so unlike a load it has no dead register to borrow and the anchor
  needs a scratch that is saved and restored:

      push scratch
      mov  scratch, [ebp+picslot]
      mov  [scratch+disp32], src      <- the caller's instruction, ModRM rebased
      pop  scratch                    <- emitted by the CALLER, after the disp32

  The pop is the caller's because the disp32 placeholder is emitted after this
  function returns; popReg carries the register out and -1 means no conversion.
  That is also why this only accepts instructions that END at the disp32:
  GlobRefTrailingImm says C7/81/69 carry four more bytes and C6/83/6B one, and a
  pop emitted before those would sit in the middle of an instruction. Those keep
  the absolute form. (C7 is `mov [glob], imm32` -- 8 sites on the pcrel subject
  and the shape that hung every worker thread once already, so it is refused
  here explicitly rather than by omission.)

  FF AND 8F ARE REFUSED SEPARATELY AND THAT IS NOT PEDANTRY. Both carry no
  trailing immediate, so the trail test alone lets them through, and both touch
  the stack: `FF /6` is `push m32`, which inside this wrapper would push the
  operand and then have the `pop` take that value straight back off instead of
  restoring the scratch -- a wrapper that destroys exactly the thing it exists
  to protect. `8F /0` is `pop m32` and is the mirror. Nothing else in the
  trail-0 set reads or writes esp, which is what makes the wrapper safe for the
  rest of it.

  The arithmetic r/m forms (01/03/09/0B/21/23/29/2B/31/33/39/3B/85/87) are
  accepted although the pcrel subject holds none: the rewrite is the same ModRM
  rebase for every one of them, and the sibling nobody exercised is this file's
  standing failure mode. 8A/8B/0F B6/B7/BE/BF never reach here -- TryI386PcRelLoad
  takes them first and gets them without a scratch. }
var modrm, sib, src, sc, trail: Integer;
    op, prev: Byte;
begin
  TryI386PcRelStore := False;
  if C386NoPic and (X386ImpPending = 0) then Exit;
  popReg := -1;
  if TargetArch <> TARGET_I386 then Exit;
  if not EmitObjMode then Exit;
  if CodeLen < 2 then Exit;

  modrm := Code[CodeLen-1];

  { moffs stores: A2 (mov [moffs],al) and A3 (mov [moffs],eax). No ModRM, and
    the source is architecturally eax, so the scratch is simply not eax. }
  if ((modrm = $A2) or (modrm = $A3)) and not I386PrefixBefore(CodeLen-1) then
  begin
    Dec(CodeLen);
    EmitB($51);                          { push ecx }
    EmitPicAnchorInto(1);
    if modrm = $A2 then EmitB($88) else EmitB($89);
    EmitB($81);                          { mod=10 reg=eax rm=ecx }
    popReg := 1;
    TryI386PcRelStore := True;
    Exit;
  end;

  { The SIB form of the same thing: `mov [edx*8+glob], eax`. The scratch fills
    the SIB's empty base field, so it must differ from the source AND from the
    index register -- the load arm only had to avoid the index because its base
    and destination are the same register. }
  if (CodeLen >= 3) and ((modrm and $07) = $05) and
     ((Code[CodeLen-2] and $C7) = $04) then
  begin
    sib := modrm;
    modrm := Code[CodeLen-2];
    op := Code[CodeLen-3];
    if CodeLen >= 4 then prev := Code[CodeLen-4] else prev := 0;
    if I386PrefixBefore(CodeLen-3) then Exit;
    if (op = $FF) or (op = $8F) then Exit;
    if prev = $0F then Exit;
    if not GlobRefTrailingImm(op, prev, Byte(modrm), trail) then Exit;
    if trail <> 0 then Exit;
    src := (modrm shr 3) and 7;
    if src = 4 then Exit;                 { see the esp note below }
    sc := 0;
    while (sc = src) or (sc = ((sib shr 3) and 7)) do Inc(sc);
    if not I386PicBaseUsable(sc) then Exit;
    CodeLen := CodeLen - 3;               { opcode, ModRM, SIB }
    EmitB(Byte($50 or sc));
    EmitPicAnchorInto(sc);
    EmitB(op);
    EmitB(Byte($80 or (src shl 3) or $04));
    EmitB(Byte((sib and $F8) or sc));
    popReg := sc;
    TryI386PcRelStore := True;
    Exit;
  end;

  if (modrm and $C7) <> $05 then Exit;   { not absolute [disp32] }

  op := Code[CodeLen-2];
  if CodeLen >= 3 then prev := Code[CodeLen-3] else prev := 0;
  if I386PrefixBefore(CodeLen-2) then Exit;           { see I386PrefixBefore }
  if (op = $FF) or (op = $8F) then Exit;              { see the header }
  if prev = $0F then Exit;                            { load-only set; family 1 has these }
  if not GlobRefTrailingImm(op, prev, Byte(modrm), trail) then Exit;
  if trail <> 0 then Exit;

  src := (modrm shr 3) and 7;

  { THE SOURCE MAY NOT BE esp, AND THIS IS NOT A THEORETICAL CASE. The wrapper
    preserves the scratch, but `push` also MOVES esp -- so an instruction whose
    operand IS esp reads a value four bytes off and the wrapper is not
    transparent to it after all. The program's very first instruction is
    `mov [glob], esp`, saving the process entry stack pointer that argc and argv
    are found from; wrapped, it saved entry-esp-4 and the body returned to
    address 0x1. Measured, and it cost a full debug cycle to see, because the
    crash is at a `ret` in a different body from the defect.

    ebp as a source is fine -- the wrapper does not touch it. }
  if src = 4 then Exit;

  sc := 0;
  while (sc = src) do Inc(sc);            { first of eax/ecx/edx/ebx that is not the source }
  if not I386PicBaseUsable(sc) then Exit; { unreachable for sc in 0..3; kept as the assert }

  CodeLen := CodeLen - 2;                 { drop the opcode AND its ModRM }
  EmitB(Byte($50 or sc));                 { push sc }
  EmitPicAnchorInto(sc);
  EmitB(op);
  EmitB(Byte($80 or (src shl 3) or sc));  { mod=10 reg=src rm=sc }
  popReg := sc;
  TryI386PcRelStore := True;
end;

function TryI386PcRelLoad: Boolean;
{ Rewrite an absolute [disp32] LOAD, just emitted by the caller, into a load
  through this body's PC anchor, and report whether it did.

  Absolute is mod=00 rm=101. The anchor's VALUE lives in a frame slot, so the
  form becomes

      mov  dest, [ebp+picslot]      <- inserted
      mov  dest, [dest+disp32]      <- the caller's instruction, ModRM rewritten

  DEST IS ITS OWN BASE, and that is what makes this correct WITHOUT any liveness
  analysis: the instruction is a load INTO dest, so dest is dead at this point by
  construction. Nothing has to be preserved across anything, no sequence needs a
  push/pop wrapper, and no register is pinned. An earlier plan for this ticket
  pinned the anchor in esi and needed an audit of every sequence that clobbers
  it; this needs none.

  LOADS ONLY, AND ONLY THE LISTED OPCODES. A store (`89`/`88`/`C7`) must keep its
  source, a `cmp` (`39`) reads both operands, and the moffs forms (`A1`/`A2`/`A3`)
  have no ModRM to rewrite -- for all of those this returns False and the site
  stays absolute, which loses position-independence and never correctness. That
  is the same refusing posture GlobRefTrailingImm takes on this path.

  0F BE / 0F BF (movsx) are included alongside 0F B6 / 0F B7 (movzx) although the
  census did not observe them: the rewrite is identical for any `0F xx /r` load,
  and this file's own history is that the unobserved sibling is the one that stays
  broken. bug-a-an-i386-object-from-the-c-frontend-carries-text-relocations }
var modrm, sib, opLen, dest, k: Integer;
    saved: array[0..3] of Byte;
begin
  TryI386PcRelLoad := False;
  if TargetArch <> TARGET_I386 then Exit;
  if not EmitObjMode then Exit;
  { -fno-pic: absolute, except an import (its slot is reached PC-relative) }
  if C386NoPic and (X386ImpPending = 0) then Exit;
  if CodeLen < 2 then Exit;

  modrm := Code[CodeLen-1];

  { SHAPES B AND C READ THE LAST BYTE AS AN OPCODE, AND A ModRM CAN LOOK EXACTLY
    LIKE ONE. $A0..$A3 as a ModRM is mod=10 reg=esp rm=eax..ebx, and $B8..$BF is
    mod=10 reg=edi -- so `mov [eax+disp32], esp` and `mov [eax+disp32], edi` are
    indistinguishable here from the moffs and B8+r forms. Today no caller reaches
    this with a mod=10 ModRM: absolute code has no base register, so callers emit
    either mod=00 rm=101 or the SIB form, and the only producers of mod=10 before
    a fixup are the whole-instruction helpers below -- each of which asserts that
    EmitGlobRef did NOT convert what it handed over. Keep those asserts; they are
    the only thing standing between this ambiguity and a silent miscompile, and
    one of them has already fired for real (EmitMovGlobEsp32).

    --- SHAPE B: the moffs LOADS, A0 (mov al,[moffs]) and A1 (mov eax,[moffs]).
    One opcode byte and NO ModRM at all, which is why the first version of this
    function could not see them: it keyed on a ModRM that is not there. The
    destination is architecturally eax, so it is the base, and the ModRM form
    they become is the ordinary one. A2/A3 are the STORES of the same family and
    are not here -- they must keep eax. --- }
  if ((modrm = $A0) or (modrm = $A1)) and not I386PrefixBefore(CodeLen-1) then
  begin
    Dec(CodeLen);
    EmitPicAnchorInto(0);                { eax }
    if modrm = $A0 then EmitB($8A) else EmitB($8B);
    EmitB($80);                          { mod=10 reg=eax rm=eax }
    TryI386PcRelLoad := True;
    Exit;
  end;

  { --- SHAPE C: B8+r, `mov reg, imm32` where the IMMEDIATE is the data address.
    Not a memory reference at all -- it is address-of -- so it becomes a `lea`
    rather than a `mov`: the anchor into reg, then `lea reg,[reg+disp32]`. Same
    dead-destination argument as the loads, since the instruction's whole effect
    is to define reg. This is the i386 twin of what EmitDataRef already does on
    x86-64, where `movabs r64, imm64` becomes `lea r64,[rip+disp32]`. --- }
  if (modrm >= $B8) and (modrm <= $BF) and not I386PrefixBefore(CodeLen-1) then
  begin
    dest := modrm - $B8;
    if not I386PicBaseUsable(dest) then Exit;
    Dec(CodeLen);
    EmitPicAnchorInto(dest);
    EmitB($8D);                          { lea }
    EmitB(Byte($80 or (dest shl 3) or dest));
    TryI386PcRelLoad := True;
    Exit;
  end;

  { --- SHAPE D: the SIB form, `mod=00 rm=100` with a SIB whose base field is
    101 (no base). `mov eax,[edx*8+disp32]` -- an indexed read of a global array,
    which is the one absolute shape that already HAS a SIB byte and so cannot
    simply have its ModRM rebased. It does not need to be: SIB already carries a
    base field, and filling it in with the anchor register is exactly what it is
    for. Scale and index are copied through untouched.

    The anchor register is the destination again, dead by the same argument, so
    the only new refusal is dest = index -- the load would then clobber its own
    index before using it. --- }
  { The byte at CodeLen-1 is the SIB here, not the ModRM -- reading it as the
    ModRM is why the first version of this arm never fired. }
  if (CodeLen >= 3) and ((modrm and $07) = $05) and
     ((Code[CodeLen-2] and $C7) = $04) then
  begin
    sib := modrm;
    modrm := Code[CodeLen-2];
    dest := (modrm shr 3) and 7;
    if not I386PicBaseUsable(dest) then Exit;
    if ((sib shr 3) and 7) = dest then Exit;   { dest is the index register }
    opLen := 0;
    if (Code[CodeLen-3] = $8B) or (Code[CodeLen-3] = $8A) then opLen := 3
    else if (CodeLen >= 4) and (Code[CodeLen-4] = $0F) and
            ((Code[CodeLen-3] = $B6) or (Code[CodeLen-3] = $B7) or
             (Code[CodeLen-3] = $BE) or (Code[CodeLen-3] = $BF)) then opLen := 4;
    if opLen = 0 then Exit;
    if I386PrefixBefore(CodeLen - opLen) then Exit;
    for k := 0 to opLen - 1 do saved[k] := Code[CodeLen - opLen + k];
    CodeLen := CodeLen - opLen;
    EmitPicAnchorInto(dest);
    for k := 0 to opLen - 3 do EmitB(saved[k]);
    EmitB(Byte($80 or (dest shl 3) or $04));      { mod=10 rm=100 (SIB) }
    EmitB(Byte((sib and $F8) or dest));           { same scale+index, base=dest }
    TryI386PcRelLoad := True;
    Exit;
  end;

  if (modrm and $C7) <> $05 then Exit;   { not absolute [disp32] }

  opLen := 0;
  if (Code[CodeLen-2] = $8B) or (Code[CodeLen-2] = $8A) then opLen := 2
  else if (CodeLen >= 3) and (Code[CodeLen-3] = $0F) and
          ((Code[CodeLen-2] = $B6) or (Code[CodeLen-2] = $B7) or
           (Code[CodeLen-2] = $BE) or (Code[CodeLen-2] = $BF)) then opLen := 3;
  if opLen = 0 then Exit;                { unlisted encoding: stay absolute }
  if I386PrefixBefore(CodeLen - opLen) then Exit;   { see I386PrefixBefore }

  dest := (modrm shr 3) and 7;
  if not I386PicBaseUsable(dest) then Exit;

  for k := 0 to opLen - 1 do saved[k] := Code[CodeLen - opLen + k];
  CodeLen := CodeLen - opLen;
  EmitPicAnchorInto(dest);

  { the caller's instruction, with ModRM mod=10 rm=dest }
  for k := 0 to opLen - 2 do EmitB(saved[k]);
  EmitB(Byte($80 or (dest shl 3) or dest));
  TryI386PcRelLoad := True;
end;

procedure DbgI386RelocShape(const site: AnsiString);
{ PXXDBG=a.i386reloc — print the bytes that PRECEDE a 32-bit absolute fixup on
  i386, one line per site, so the set of operand shapes needing conversion for
  bug-a-an-i386-object-from-the-c-frontend-carries-text-relocations can be
  enumerated from the EMITTER rather than sampled from objects.

  Why this exists rather than an objdump census: an object census reports the
  shapes the compiled PROGRAMS happen to contain. Measured 2026-09-01, three
  honestly-taken censuses of the same compiler gave 19, 24 and 23 shapes, and
  `push imm32` read as ZERO in the newest of them while nine source sites still
  emit it (RTTI and dyn-array descriptors, which no test object reached). The
  emitter is the only population that cannot be short. }
const HEXD = '0123456789abcdef';
var k, lo: Integer;
begin
  if not PxxDbgEnabled('a.i386reloc') then Exit;
  if TargetArch <> TARGET_I386 then Exit;
  Write('PXXDBG a.i386reloc ', site, ' bytes=');
  lo := CodeLen - 8;
  if lo < 0 then lo := 0;
  for k := lo to CodeLen - 1 do
  begin
    { +1: a Pascal string literal is 1-based, so nibble 0 is HEXD[1]. Without
      it this printed out-of-bounds bytes that LOOKED like plausible hex. }
    Write(HEXD[((Code[k] shr 4) and $0F) + 1]);
    Write(HEXD[(Code[k] and $0F) + 1]);
    Write(' ');
  end;
  { slot=0 means this body has NO PC anchor -- it is the frameless main body,
    where the anchor cannot be parked because there is no ebp frame to park it
    in. Printed because without it a census reads a refusal as an unhandled
    OPCODE and sends you to write a conversion that already exists: measured, 39
    `mov reg,imm32` sites read as an unconverted family when B8+r had been
    converting for two commits and every one of the 39 was in that one body. }
  WriteLn(' at=', CodeLen, ' slot=', X386PicSlot);
end;

procedure EmitDataRef(dataOff: Integer);
{ Data-address placeholder; width follows the target's pointer size (writeELF
  patches 8 bytes, writeELF32 patches 4) -- EXCEPT for the x86-64 rip-relative
  form below, which is 4 bytes on a 64-bit target.

  The absolute form here is `movabs r64, imm64`: an address as a 64-bit
  IMMEDIATE, which no relocation can make position-independent. It has to
  become a different instruction, `lea r64, [rip+disp32]` -- REX.W 8D ModRM
  disp32, 7 bytes where movabs was 10. The register moves from the opcode's
  low three bits into ModRM.reg, so REX.B becomes REX.R.

  Same refusing shape as GlobRefTrailingImm: anything that is not exactly
  [REX.W][B8+r] keeps the absolute 8-byte form, which is what every target
  did before. }
var drRex, drOp, drReg: Byte;
    drPopReg: Integer;
begin
  FixupEnsure;
  FixupPCRel[FixCount] := False;
  FixupPicDelta[FixCount] := 0;
  FixupHiLo[FixCount] := False;
  if (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) or
     (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) or
     (TargetArch = TARGET_WASM32) then
  begin
    drPopReg := -1;
    { The address-as-IMMEDIATE family, announced by the call site rather than
      sniffed off the end of the buffer -- see X386AddrImmPic. Tested FIRST so
      the byte-shape tests below never see a buffer whose last bytes are the
      `add dword [esp],` this is the immediate of. }
    if X386AddrImmPic then
    begin
      X386AddrImmPic := False;
      FixupPCRel[FixCount] := True;
      FixupPicDelta[FixCount] := CodeLen - X386PicAnchor;
    end
    else if TryI386PcRelLoad or TryI386PcRelStore(drPopReg) then
    begin
      FixupPCRel[FixCount] := True;
      FixupPicDelta[FixCount] := CodeLen - X386PicAnchor;
    end;
    { AFTER the rewrite, deliberately, so the census reads as "what is still
      absolute" rather than "what arrived". Printing it before cost a reading in
      which 58 converted `8a` sites counted as unconverted -- the object said 120
      R_386_PC32 and the census could account for 62. EmitGlobRef prints after
      its rewrite too, for the same reason. }
    DbgI386RelocShape('EmitDataRef');
    Fixups[FixCount].CodePos := CodeLen; Fixups[FixCount].DataOff := dataOff;
    Inc(FixCount);
    EmitI32(0);
    { The store wrapper's `pop`, which has to land after the disp32 -- and the
      disp32 is emitted here, not in the function that opened the wrapper. }
    if drPopReg >= 0 then EmitB(Byte($58 or drPopReg));
    Exit;
  end;
  if PICRefsAreRipRelative and (CodeLen >= 2) then
  begin
    drRex := Code[CodeLen-2];
    drOp  := Code[CodeLen-1];
    if ((drRex and $F8) = $48) and (drOp >= $B8) and (drOp <= $BF) then
    begin
      drReg := Byte(drOp - $B8);
      { REX.B (bit 0) extended the opcode register; as ModRM.reg it is REX.R }
      Code[CodeLen-2] := Byte($48 or ((drRex and $01) shl 2));
      Code[CodeLen-1] := $8D;                        { lea }
      EmitB(Byte((drReg shl 3) or $05));             { mod=00 reg=r rm=101 }
      FixupPCRel[FixCount] := True;
      Fixups[FixCount].CodePos := CodeLen; Fixups[FixCount].DataOff := dataOff;
      Inc(FixCount);
      EmitI32(0);
      Exit;
    end;
  end;
  Fixups[FixCount].CodePos := CodeLen; Fixups[FixCount].DataOff := dataOff;
  Inc(FixCount);
  EmitI64(0);
end;

{ x[rd] := a data address, aarch64: `adrp xD, D` + `add xD, xD, :lo12:D`,
  PC-relative like EmitLoadGlobAddrA64's globals (FixupHiLo marks the pair;
  the executable writer fills both fields, an object carries
  ADR_PREL_PG_HI21 + ADD_ABS_LO12_NC). It was `ldr xD, [pc+8]; b; .quad D`
  with ABS64: an absolute address, which code that runs before it is
  relocated cannot use (Rainyday's EFI stub, at the firmware's address).
  feature-aarch64-kernel-mode-codegen }
procedure EmitLoadDataRefA64(rd, dataOff: Integer);
begin
  FixupEnsure;
  FixupPCRel[FixCount] := False;
  FixupPicDelta[FixCount] := 0;
  FixupHiLo[FixCount] := True;
  Fixups[FixCount].CodePos := CodeLen; Fixups[FixCount].DataOff := dataOff;
  Inc(FixCount);
  EmitI32($90000000 or rd);                        { adrp xD, D }
  EmitI32($91000000 or (rd shl 5) or rd);          { add xD, xD, #lo12(D) }
end;

function SymOffIsData(off: Integer): Boolean;
{ Is this global symbol offset a .data offset rather than a BSS one? See
  DATA_SYM_BIAS. Ask this, never the raw comparison -- the ELF writers, the
  DWARF location emitter and any future consumer must agree on one decoding. }
begin
  Result := off >= DATA_SYM_BIAS;
end;

function SymOffDataPart(off: Integer): Integer;
{ The .data offset inside a biased symbol offset. }
begin
  Result := off - DATA_SYM_BIAS;
end;

function I386ImportSlotForOff(bssOff: Integer): Integer;
{ 1 + the .data offset of the private pointer slot through which an i386
  object reaches the variable at bssOff, or 0 when it is not an import.

  Decided at EMIT time, from what the declarations said so far: every
  declaration extern, not static, not a name our own runtime owns -- the
  writer's ObjDataIsImport without the parts only the end of the unit knows.
  A definition that comes later only makes the slot point at our own copy
  (CDR_SYM resolves to it), which is correct and one load slower. Exact
  offset match, as ObjDataSymIndexForOff: C folds no field or element offset
  into the reference. The slot is 4 bytes, filled by an R_386_32 data
  relocation (a dynamic one in a PIE); the writer drops a slot no live code
  loads, so an import only dead code read is not named.
  bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it }
var k: Integer;
begin
  Result := 0;
  if (TargetArch <> TARGET_I386) or (not EmitObjMode) then Exit;
  { -fno-pic: no slot. The reference names the import's own symbol,
    R_386_32 (ObjDataSymIndexForOff), as gcc -fno-pic does: `mov ext, %eax`
    is 5 bytes where the slot costs an anchor, a load and 4 bytes of .data.
    The text then needs relocating, which a -fno-pic link accepts. }
  if C386NoPic then Exit;
  for k := 0 to SymCount - 1 do
    if (Syms[k].Offset = bssOff) and (Syms[k].Kind = skGlobal) and
       (k < Length(SymObjDataExternOnly)) and SymObjDataExternOnly[k] and
       not ((k < Length(SymCStaticLink)) and SymCStaticLink[k]) and
       not ((k < Length(SymObjRuntimeCopy)) and SymObjRuntimeCopy[k]) then
    begin
      if Length(X386ImpSlotOf) < SymCount then SetLength(X386ImpSlotOf, SymCount + 256);
      if X386ImpSlotOf[k] = 0 then
      begin
        while (DataLen mod 4) <> 0 do
        begin
          DataEnsure(1); Data[DataLen] := 0; Inc(DataLen);
        end;
        X386ImpSlotOf[k] := DataLen + 1;
        if X386ImpSlotCount >= Length(X386ImpSlotPos) then
          SetLength(X386ImpSlotPos, 2 * X386ImpSlotCount + 16);
        X386ImpSlotPos[X386ImpSlotCount] := DataLen;
        Inc(X386ImpSlotCount);
        if CDRCount >= Length(CDRPos) then
        begin
          SetLength(CDRPos, CDRCount * 2 + 64);
          SetLength(CDRKind, CDRCount * 2 + 64);
          SetLength(CDRTarget, CDRCount * 2 + 64);
          SetLength(CDRAddend, CDRCount * 2 + 64);
          SetLength(CDRPc32, CDRCount * 2 + 64);
        end;
        CDRPos[CDRCount] := DataLen;
        CDRKind[CDRCount] := CDR_SYM;
        CDRTarget[CDRCount] := k;
        CDRAddend[CDRCount] := 0;
        CDRPc32[CDRCount] := False;
        Inc(CDRCount);
        DataEnsure(4);
        Data[DataLen] := 0; Data[DataLen + 1] := 0; Data[DataLen + 2] := 0; Data[DataLen + 3] := 0;
        DataLen := DataLen + 4;
      end;
      Result := X386ImpSlotOf[k];
      Exit;
    end;
end;

procedure EmitGlobRef(bssOff: Integer);
{ Emit 4-byte placeholder for a BSS address -- absolute, or rip-relative on
  x86-64 where the operand shape allows it (see GlobRefTrailingImm). }
var gfN, trailN, gfPopReg: Integer;
begin
  gfPopReg := -1;
  { a helper that emitted the anchor itself already set this }
  if X386ImpPending = 0 then X386ImpPending := I386ImportSlotForOff(bssOff);
  { Grows instead of capping. The old fixed table was 2 MB of BSS sized for the
    --threadsafe self-host high-water mark, and the cap it enforced was hit by
    that build 121 entries in (bug-a-threadsafe-self-host-exceeds-max-globfix-by-121)
    -- a capacity limit that read as a mysterious failure in the last unit.
    feature-dynamic-compiler-tables }
  if GlobFixCount >= GlobFixCapacity then
  begin
    if GlobFixCapacity = 0 then gfN := 8192 else gfN := GlobFixCapacity * 2;
    SetLength(GlobFix, gfN);
    SetLength(GlobFixPCRel, gfN);
    SetLength(GlobFixTrail, gfN);
    SetLength(GlobFixBase, gfN);
    SetLength(GlobFixTls, gfN);
    SetLength(GlobFixPicDelta, gfN);
    SetLength(GlobFixHiLo, gfN);
    SetLength(GlobFixLoStore, gfN);
    GlobFixCapacity := gfN;
  end;
  GlobFixPCRel[GlobFixCount] := False;
  GlobFixTrail[GlobFixCount] := 0;
  GlobFixBase[GlobFixCount] := -1;
  GlobFixTls[GlobFixCount] := 0;
  GlobFixPicDelta[GlobFixCount] := 0;
  GlobFixHiLo[GlobFixCount] := False;
  GlobFixLoStore[GlobFixCount] := False;
  { x86-64: rewrite the absolute [disp32] memory operand just emitted into the
    rip-relative form, so .text carries R_X86_64_PC32 and an object can be
    linked into a PIE (feature-a-x86-64-object-output-is-position-dependent).

    Done HERE rather than at ~200 call sites because every one of them emits the
    ModRM (+SIB) immediately before calling us, so the bytes to rewrite are the
    ones at the end of the buffer. Absolute [disp32] is mod=00 rm=100 with
    SIB=$25 (no base, no index); rip-relative is mod=00 rm=101 and NO SIB byte,
    so the rewrite drops one byte.

    THAT CENSUS WAS EMPTY, AND THIS COMMENT USED TO STATE ITS RESULT AS FACT.
    It said: across 1271 relocation sites, none is indexed and none has an
    immediate trailing the displacement, so every addend here is -4. The
    instrument was sound and gcc-validated; the POPULATION could not contain
    what it was counting -- all five objects were built without --threadsafe,
    and the trailing-immediate shape lives almost entirely in lock code. The
    zero was not wrong, it was empty.

    What it cost, before the re-measure: EmitReleaseHeapLock emits
    `mov dword [@glob], 0` -- C7 /0, imm32 TRAILING the disp32 -- so measured
    from rip the release wrote four bytes PAST the lock word. The lock was
    never freed, every worker spun forever, test_multithreading hung at its
    first join, and test_mutex passed. No crash and no diagnostic.

    Re-measured over a population that CAN contain it (instrumenting the
    emitter, building --threadsafe): 13 of 191 converted sites are C7 and trail
    four bytes. So the addend is NOT uniformly -4, which is why GlobRefTrailingImm
    derives it from the opcode -- and returns False for anything unlisted, in
    which case the operand stays absolute. An unrecognised encoding loses
    position-independence, never correctness.

    Do not restore a "no site trails an immediate" claim from a census of
    objects built without --threadsafe.

    The `else` REFUSES. A fourth byte-shape must not be silently emitted as a
    displacement that is now relative to something else -- that is the shape of
    bug this repo pays most for.

    The address-as-immediate shapes (`mov r32, imm32` / `movabs r64, imm64`)
    used to be listed here as the unconverted remainder. They are converted
    now, but NOT by this function: an immediate needs a different INSTRUCTION,
    so EmitDataRef rewrites the `movabs` into `lea r64, [rip+disp32]` and
    asmtext.inc emits the lea directly for `mov reg, @glob`. Both then arrive
    here, or set FixupPCRel themselves, already in rip form -- which is what
    the second branch below is for. .text now carries no absolute relocation
    at all, and that is asserted in the Makefile's test-emit-obj rows. }
  if (GlobRefRipTrail >= 0) and PICRefsAreRipRelative and (CodeLen >= 1) and
     ((Code[CodeLen-1] and $C7) = $05) then
  begin
    GlobFixPCRel[GlobFixCount] := True;
    GlobFixTrail[GlobFixCount] := GlobRefRipTrail;
  end
  else if PICRefsAreRipRelative and (CodeLen >= 4) and
     (Code[CodeLen-1] = $25) and ((Code[CodeLen-2] and $C7) = $04) and
     GlobRefTrailingImm(Code[CodeLen-3], Code[CodeLen-4], Code[CodeLen-2], trailN) then
  begin
    Code[CodeLen-2] := Byte((Code[CodeLen-2] and $38) or $05);  { mod=00 rm=101 }
    Dec(CodeLen);                                               { drop the SIB }
    GlobFixPCRel[GlobFixCount] := True;
    GlobFixTrail[GlobFixCount] := trailN;
  end
  else if PICRefsAreRipRelative and (CodeLen >= 2) and
          (Code[CodeLen-2] = $8D) and ((Code[CodeLen-1] and $C7) = $05) then
    { The caller already emitted `lea r64, [rip+disp32]` and wants the
      displacement recorded, not rewritten. No collision with the branch above:
      that one requires BOTH a $25 SIB and a ModRM with rm=100, and $8D has
      rm=101. }
    GlobFixPCRel[GlobFixCount] := True
  else if X386AddrImmPic then
  begin
    { see EmitDataRef: announced by the call site, not recognised }
    X386AddrImmPic := False;
    GlobFixPCRel[GlobFixCount] := True;
    GlobFixPicDelta[GlobFixCount] := CodeLen - X386PicAnchor;
  end
  else if TryI386PcRelLoad or TryI386PcRelStore(gfPopReg) then
  begin
    GlobFixPCRel[GlobFixCount] := True;
    GlobFixPicDelta[GlobFixCount] := CodeLen - X386PicAnchor;
  end;
  DbgI386RelocShape('EmitGlobRef');
  if X386ImpUsed then
    EmitI32(0)          { the anchor register already holds the import's address }
  else
  begin
    GlobFix[GlobFixCount].CodePos := CodeLen;
    GlobFix[GlobFixCount].BSSoff  := bssOff;
    Inc(GlobFixCount); EmitI32(0);
  end;
  X386ImpPending := 0;
  X386ImpUsed := False;
  { see EmitDataRef: the store wrapper's `pop` belongs after the disp32 }
  if gfPopReg >= 0 then EmitB(Byte($58 or gfPopReg));
end;

function ObjDataIsImport(i: Integer): Boolean; forward;   { elfwriter.inc }

function CWeakDataViaGot(sym: Integer): Boolean;
{ An undefined WEAK variable in an x86-64 object (`extern T x
  __attribute__((weak))`): its address is read from the GOT, as gcc does
  (R_X86_64_REX_GOTPCRELX). A PC32 reference to it is refused by a PIE link
  ("relocation R_X86_64_PC32 against undefined symbol ... can not be used when
  making a PIE object"), because the address may be 0, and 0 is not within
  reach of a rip-relative displacement. IRAppend sends every
  access to such a symbol through IR_LEA, and the x86-64 IR_LEA emits
  EmitWeakDataGotAddr. bug-c-weak-data-references-bind-locally-and-skip-the-got }
begin
  { -mcmodel=large sends EVERY imported variable through this door, weak or
    not: EmitWeakDataGotAddr then reads its address from a private slot
    (X64LargeImportSlot) instead of the GOT. }
  Result := EmitObjMode and (TargetArch = TARGET_X86_64) and
            (sym >= 0) and (sym < SymCount) and (sym < Length(SymObjDataWeak)) and
            (Syms[sym].Kind = skGlobal) and (SymObjDataWeak[sym] or CGccCmodelLarge) and
            ObjDataIsImport(sym);
  { -fPIC: a variable of default visibility, defined here or not, may be
    interposed by the executable (a copy relocation of it), so gcc reaches
    it through the GOT; ld refuses PC32 against it in -shared ("recompile
    with -fPIC"). The user's file-scope variables only: a `static`, a hidden
    one and the runtime's (hidden under -fPIC) stay PC32, and a __thread
    has its own GOT form. feature-c-emit-obj-objects-can-go-into-a-shared-library }
  if (not Result) and CPicMode and EmitObjMode and (TargetArch = TARGET_X86_64) and
     (sym >= 0) and (sym < SymCount) and (Syms[sym].Kind = skGlobal) and
     (sym < Length(SymObjDataScope)) and SymObjDataScope[sym] and
     not ((sym < Length(SymCStaticLink)) and SymCStaticLink[sym]) and
     not ((sym < Length(SymElfTls)) and SymElfTls[sym]) and
     not ((sym < Length(SymCVis)) and (SymCVis[sym] >= 2)) and
     not ((SymCVis[sym] = 0) and CVisHiddenDefault) then
    Result := True;
end;

function X64LargeImportSlot(sym: Integer): Integer;
{ -mcmodel=large: the .data offset of the private 8-byte slot holding the
  address of imported variable sym, made on first use. The slot is a C data
  relocation (CDR_SYM), so the writer fills it with R_X86_64_64 against the
  import, the only relocation GRUB's module verifier accepts against a symbol
  of another module (PC32 and PLT32 only within the module). The code then
  reads it rip-relative, PC32 against our own .data.
  feature-nodisx-grub-built-by-pxx }
var k: Integer;
begin
  if Length(X64ImpSlotOf) < SymCount then SetLength(X64ImpSlotOf, SymCount + 256);
  if X64ImpSlotOf[sym] = 0 then
  begin
    while (DataLen mod 8) <> 0 do
    begin
      DataEnsure(1); Data[DataLen] := 0; Inc(DataLen);
    end;
    X64ImpSlotOf[sym] := DataLen + 1;
    { listed with i386's, so Obj386DropDeadImportSlots drops a slot only dead
      code loads (a header's static inline function nobody calls): its
      R_X86_64_64 would name an import, and GRUB would count a dependency }
    if X386ImpSlotCount >= Length(X386ImpSlotPos) then
      SetLength(X386ImpSlotPos, 2 * X386ImpSlotCount + 16);
    X386ImpSlotPos[X386ImpSlotCount] := DataLen;
    Inc(X386ImpSlotCount);
    if CDRCount >= Length(CDRPos) then
    begin
      SetLength(CDRPos, CDRCount * 2 + 64);
      SetLength(CDRKind, CDRCount * 2 + 64);
      SetLength(CDRTarget, CDRCount * 2 + 64);
      SetLength(CDRAddend, CDRCount * 2 + 64);
      SetLength(CDRPc32, CDRCount * 2 + 64);
    end;
    CDRPos[CDRCount] := DataLen;
    CDRKind[CDRCount] := CDR_SYM;
    CDRTarget[CDRCount] := sym;
    CDRAddend[CDRCount] := 0;
    CDRPc32[CDRCount] := False;
    Inc(CDRCount);
    DataEnsure(8);
    for k := 0 to 7 do Data[DataLen + k] := 0;
    DataLen := DataLen + 8;
  end;
  Result := X64ImpSlotOf[sym] - 1;
end;

function CWeakDataIsNull(sym: Integer): Boolean;
{ An undefined WEAK variable in an EXECUTABLE pxx links itself: nothing can
  define it later, so its address is 0, as ld makes it. IRAppend lowers the
  address as the constant and every load or store through it. The variable
  used to be refused (CheckUndefinedExternData), and letting it through alone
  would have given it its own nonzero private slot. bug-c-weak-data-references-bind-locally-and-skip-the-got }
begin
  Result := (not EmitObjMode) and (not EmitSharedMode) and
            (sym >= 0) and (sym < SymCount) and (sym < Length(SymObjDataWeak)) and
            (Syms[sym].Kind = skGlobal) and SymObjDataWeak[sym] and ObjDataIsImport(sym);
end;

procedure EmitWeakDataGotAddr(sym: Integer);
{ rax := &sym, read from its GOT slot: mov rax, [rip + sym@GOTPCREL]. The
  writer gives GlobFixTls = 3 an R_X86_64_REX_GOTPCRELX against the symbol;
  ld relaxes it to a lea when the symbol turns out to be defined. }
begin
  EmitB($48); EmitB($8B); EmitB($05);
  if CGccCmodelLarge then
  begin
    { mov rax, [rip + slot]: a .data reference, PC32 against our own data }
    FixupEnsure;
    FixupPCRel[FixCount] := True;
    FixupPicDelta[FixCount] := 0;
    FixupHiLo[FixCount] := False;
    Fixups[FixCount].CodePos := CodeLen;
    Fixups[FixCount].DataOff := X64LargeImportSlot(sym);
    Inc(FixCount);
    EmitI32(0);
    Exit;
  end;
  EmitGlobRef(Syms[sym].Offset);
  GlobFixTls[GlobFixCount - 1] := 3;
end;

function TlsVarByLibc: Boolean;
{ Are a C or C++ executable's thread-locals reached through the two-way
  access of EmitTlsVarBase? x86-64 Linux only. An object uses real ELF TLS
  symbols (EmitElfTlsAddr) and a Pascal program keeps its threadvars on gs.
  bug-a-a-c-thread-local-is-shared-by-threads-libc-makes }
begin
  Result := CMainProgram and (TargetArch = TARGET_X86_64) and (TargetKernel = KERNEL_LINUX) and
            (not EmitObjMode) and (not EmitSharedMode) and (not TlsViaTeb) and (not KernelLibc) and
            TlsMainInstalled and (BSS_TLS_IMAGE >= 0);
end;

procedure EmitTlsVarBase;
{ rax = the base that SymTlsOffset counts from, for a thread-local variable:
      mov rax, gs:[0] ; lea rax, [rax + 0]        static: pxx's own block
      mov rax, fs:[0] ; lea rax, [rax - bias]     dynamic: libc's TLS
  Whether the program links libc is known only when the image is written, so
  the writer picks one (GlobFixTls 4, ApplyImageFixups). In the dynamic form
  the variables are the executable's PT_TLS, whose template is the init
  image: ld.so and pthread_create give every thread its own copy, also one
  made inside libstdc++ (std::thread), which only inherits its creator's gs.
  The fixup names the image, so the image stays referenced. }
begin
  EmitB($65); EmitB($48); EmitB($8B); EmitB($04); EmitB($25); EmitI32(0);
  EmitB($48); EmitB($8D); EmitB($80);
  EmitGlobRef(BSS_TLS_IMAGE);
  GlobFixTls[GlobFixCount - 1] := 4;
end;

procedure EmitElfTlsAddr(sym: Integer);
{ rax = the address of C `__thread` variable `sym` in the CALLING thread, as an
  x86-64 object for a gcc/ld link reaches it: through fs, glibc's (or any ELF
  libc's) thread pointer, whose word 0 is the TCB's self-pointer.
  A `static` one is defined in this object, so local-exec:
      mov rax, fs:[0] ; lea rax, [rax + x@tpoff]          (R_X86_64_TPOFF32)
  Anything else may be defined in another object, so initial-exec:
      mov rax, [rip + x@gottpoff] ; add rax, fs:[0]       (R_X86_64_GOTTPOFF)
  which ld relaxes to local-exec when it links an executable. Neither is valid
  in a dlopen()ed shared object (that needs general-dynamic); --shared is not
  routed here. The writer picks the relocation from GlobFixTls.
  With -ftls-model=initial-exec (CTlsInitialExec) a static one takes the
  initial-exec form too, which ld keeps in a shared object loaded at startup.
  feature-c-thread-local-in-x86-64-objects
  In an executable the only such symbol is a library's thread-local
  (CApplyThreadLocalStorage): its slot holds the offset from fs that ld.so
  wrote there (R_X86_64_TPOFF64), so
      mov rax, [x's slot] ; add rax, fs:[0]
  bug-cxx17-async-and-call-once-need-tls-variables-of-libstdcxx }
begin
  if not EmitObjMode then
  begin
    EmitB($48); EmitB($8B); EmitB($04); EmitB($25);
    EmitGlobRef(Syms[sym].Offset);
    EmitB($64); EmitB($48); EmitB($03); EmitB($04); EmitB($25); EmitI32(0);
  end
  else if SymCStaticLink[sym] and not CTlsInitialExec then
  begin
    EmitB($64); EmitB($48); EmitB($8B); EmitB($04); EmitB($25); EmitI32(0);
    EmitB($48); EmitB($8D); EmitB($80);
    EmitGlobRef(Syms[sym].Offset);
    GlobFixTls[GlobFixCount - 1] := 1;
  end
  else
  begin
    EmitB($48); EmitB($8B); EmitB($05);
    EmitGlobRef(Syms[sym].Offset);
    GlobFixTls[GlobFixCount - 1] := 2;
    EmitB($64); EmitB($48); EmitB($03); EmitB($04); EmitB($25); EmitI32(0);
  end;
end;

{ The TLS segment override and disp32 of a hand-encoded `gs:[disp]` operand
  (ModRM rm=100 + SIB $25 already emitted for the disp half). }
procedure EmitTlsSegPrefix;
begin
  EmitB(TlsSegPrefix);
end;

procedure EmitTlsSegDisp(disp: Integer);
begin
  EmitI32(disp + TlsSegDispBias);
end;

{ mov <reg>, [<base> + disp32], or the store the other way round. 64-bit. }
procedure EmitMovRegBaseDisp32(reg, base, disp: Integer; store: Boolean);
var rex: Integer;
begin
  rex := $48;
  if reg >= 8 then rex := rex or 4;
  if base >= 8 then rex := rex or 1;
  EmitB(rex);
  if store then EmitB($89) else EmitB($8B);
  EmitB($80 or ((reg and 7) shl 3) or (base and 7));
  if (base and 7) = 4 then EmitB($24);
  EmitI32(disp);
end;

{ <reg> = this thread's TLS block. Everywhere but --os=windows that is the
  self-pointer in slot 0, `mov reg, gs:[0]` (fs under the BSDs that use it).
  Under --os=windows (TlsViaTeb) it is the executable's PE TLS data:
  `mov reg, gs:[0x58]` (the TEB's ThreadLocalStoragePointer), then
  `mov reg, [reg]` (index 0).

  In a DLL (--os=nt --shared) the index is the loader's choice, written into
  a BSS word the TLS directory names (PeDllTlsIdxBss), so the second load is
  `mov reg, [reg + idx*8]` with idx in a borrowed register: rax (rcx when reg
  is rax), pushed below the red zone the way exception_emit's TEB store does
  it. No flags change (lea, push, mov, pop), so this can still sit between a
  compare and its branch. }
procedure EmitTlsSelfLoad(reg: Integer);
var rex, m, sc: Integer;
begin
  rex := $48;
  if reg >= 8 then rex := $4C;
  m := ((reg and 7) shl 3) or 4;
  if TlsViaTeb and EmitSharedMode then
  begin
    if PeDllTlsIdxBss < 0 then
    begin
      BSSSize := (BSSSize + 7) and (not 7);
      PeDllTlsIdxBss := BSSSize;
      Inc(BSSSize, 8);
    end;
    if reg = 0 then sc := 1 else sc := 0;
    EmitB($65); EmitB(rex); EmitB($8B); EmitB(m); EmitB($25); EmitI32($58);   { mov reg, gs:[0x58] }
    EmitAsmX64(['lea rsp, [rsp-128]']);
    EmitB($50 or sc);                                                         { push rax/rcx }
    EmitB($48); EmitB($8B); EmitB($04 or (sc shl 3)); EmitB($25);             { mov sc, [idx] (rip-relative) }
    EmitGlobRef(PeDllTlsIdxBss);
    if reg >= 8 then EmitB($4D) else EmitB($48);                              { mov reg, [reg + sc*8] }
    EmitB($8B);
    if (reg and 7) = 5 then
    begin
      EmitB($44 or ((reg and 7) shl 3)); EmitB($C0 or (sc shl 3) or (reg and 7)); EmitB(0);
    end
    else
    begin
      EmitB($04 or ((reg and 7) shl 3)); EmitB($C0 or (sc shl 3) or (reg and 7));
    end;
    EmitB($58 or sc);                                                         { pop }
    EmitAsmX64(['lea rsp, [rsp+128]']);
  end
  else if TlsViaTeb then
  begin
    EmitB($65); EmitB(rex); EmitB($8B); EmitB(m); EmitB($25); EmitI32($58);
    if reg >= 8 then EmitB($4D) else EmitB($48);
    EmitB($8B);
    case reg and 7 of
      4: begin EmitB($04 or ((reg and 7) shl 3)); EmitB($24); end;   { [rsp]/[r12] take a SIB }
      5: begin EmitB($45 or ((reg and 7) shl 3)); EmitB(0); end;     { [rbp]/[r13] take a disp8 }
    else
      EmitB(((reg and 7) shl 3) or (reg and 7));
    end;
  end
  else
  begin
    EmitTlsSegPrefix; EmitB(rex); EmitB($8B); EmitB(m); EmitB($25); EmitTlsSegDisp(0);
  end;
end;

procedure EmitI386PicAddrOpen;
{ Open the address-as-IMMEDIATE rewrite: reserve a stack word for the result and
  leave `lea ecx,[ecx+disp32]` waiting for its displacement, which the caller
  registers as the PC-relative fixup. EmitI386PicAddrClose finishes it, and the
  symbol's address is then the top word of the stack.

  THE FAMILY THIS SERVES: an address used as an IMMEDIATE -- `push imm32` and
  `mov [reg], imm32`. Neither reaches TryI386PcRelLoad or TryI386PcRelStore, and
  neither can: those rewrite a MEMORY OPERAND'S displacement, and here the
  relocated field is the immediate while the memory operand, if there is one, is
  a plain register base. Measured: 62 absolute .text relocations survived in an
  object the moment its program said `uses sysutils`, 32 of them `c7 00` and 30
  `50 68`, and nothing else.

  IT TOUCHES NO FLAGS, and that is the reason for this shape rather than the
  three-byte `call .L; add dword [esp], imm32` it replaced. `push imm32` and
  `mov [reg], imm32` write no flags, so making their replacement write flags
  would put a NEW INVARIANT on every emitter: never materialise a data address
  between a `cmp` and its `Jcc`. frankC checked and it holds at all thirteen of
  today's call sites -- the nearest conditional branch re-establishes flags with
  an explicit `test` first -- so the `add` form was correct when written and
  nothing would have enforced it afterwards. A comment saying "this clobbers
  flags" is not a guard; the six bytes buy an emitter with nothing to remember,
  and the failure it prevents is a wrong BRANCH, which no relocation count could
  ever have shown.

  ecx is saved and restored rather than chosen, so this needs no liveness
  argument at a site that is usually in the middle of an argument list.
  EmitPicAnchorInto supplies the anchor from the frame slot or, in a frameless
  body, inline -- so there is no state in which there is nothing to measure from.

  bug-a-an-i386-object-carries-text-relocations-as-soon-as-it-uses-sysutils }
begin
  EmitB($50);                     { push eax -- reserve the result word; its
                                    VALUE is dead, Close overwrites it }
  EmitB($51);                     { push ecx -- the scratch, restored by Close }
  EmitPicAnchorInto(1);           { ecx := this body's PC anchor }
  EmitB($8D); EmitB($89);         { lea ecx,[ecx+disp32] -- disp32 follows }
  X386AddrImmPic := True;
end;

procedure EmitI386PicAddrClose;
{ Store the computed address into the word EmitI386PicAddrOpen reserved, and
  give ecx back. Stack effect of the pair is +4: one word holding the address. }
begin
  EmitB($89); EmitB($4C); EmitB($24); EmitB($04);   { mov [esp+4], ecx }
  EmitB($59);                                       { pop ecx }
end;

function I386AddrImmIsPic: Boolean;
{ Does an address-as-immediate at this point get the PC-relative form? Only
  under --emit-obj on i386: an executable wants the absolute immediate, which is
  shorter and correct, and every other target either has no problem or has no
  object writer. }
begin
  I386AddrImmIsPic := EmitObjMode and (TargetArch = TARGET_I386) and not C386NoPic;
end;

procedure EmitPushDataAddr(dataOff: Integer);
{ `push &data`. }
begin
  if I386AddrImmIsPic then
  begin
    EmitI386PicAddrOpen;
    EmitDataRef(dataOff);
    EmitI386PicAddrClose;
  end
  else
  begin
    EmitB($68); EmitDataRef(dataOff);
  end;
end;

procedure EmitPushGlobAddr(bssOff: Integer);
{ `push &bss`. }
begin
  if I386AddrImmIsPic or (C386NoPic and EmitObjMode and (TargetArch = TARGET_I386) and
                          (I386ImportSlotForOff(bssOff) > 0)) then
  begin
    X386ImpPending := I386ImportSlotForOff(bssOff);
    EmitI386PicAddrOpen;
    EmitGlobRef(bssOff);
    EmitI386PicAddrClose;
  end
  else
  begin
    EmitB($68); EmitGlobRef(bssOff);
  end;
end;

procedure EmitStoreDataAddrToPtr(modrm: Byte; dataOff: Integer);
{ `mov dword [<modrm>], &data`, where modrm is the byte a `C7 /0` store would
  use -- mod and rm only, the reg field already 000.

  The PIC form builds the address on the stack and pops it into the destination:
  `8F /0` is `pop m32`, so the rewrite still leaves every register and every flag
  as it found them. Restricted to mod=00 with rm neither 100 (a SIB byte
  follows) nor 101 (a disp32 follows), because either would put bytes between the
  ModRM and the immediate that this does not carry; anything else keeps the
  absolute form, which is what every target did before. Today exactly one call
  site reaches this, with rm=000. }
begin
  if I386AddrImmIsPic and ((modrm and $C0) = $00) and
     ((modrm and $07) <> $04) and ((modrm and $07) <> $05) then
  begin
    EmitI386PicAddrOpen;
    EmitDataRef(dataOff);
    EmitI386PicAddrClose;
    EmitB($8F); EmitB(modrm);            { pop dword [rm] }
  end
  else
  begin
    EmitB($C7); EmitB(modrm); EmitDataRef(dataOff);
  end;
end;

procedure EmitMovGlobEsp32(bssOff: Integer);
{ `mov [glob], esp` -- the program entry's very first instruction, saving the
  process entry stack pointer.

  TryI386PcRelStore refuses this shape and must keep refusing it: its wrapper
  `push`es, and an instruction whose operand IS esp cannot survive that. This
  emits it without a wrapper instead, which needs a base register that is free
  WITHOUT being saved -- and here there is one for a reason that holds only at
  this site. It is the entry sequence's first instruction: nothing of ours runs
  before it, and however the object is reached (Linux hands a fresh process
  zeroed registers; a gcc-built main reaches it through a thunk) eax is
  caller-saved under cdecl, so nothing live can be in it.

  The anchor's own `call` pushes and its `pop` takes back, so esp is exactly its
  entry value by the time the store reads it. That is the property the whole
  rewrite turns on, and it is why the anchor must come FIRST. }
var gfIdx: Integer;
begin
  if (TargetArch <> TARGET_I386) or (not EmitObjMode) then
  begin
    EmitB($89); EmitB($25); EmitGlobRef(bssOff);
    Exit;
  end;
  { THE ADDRESS IS COMPUTED FIRST AND STORED THROUGH SEPARATELY, and that is not
    style. The direct form `mov [eax+disp32], esp` encodes as 89 A0 <disp32> --
    and $A0 as a ModRM (mod=10, reg=esp, rm=eax) is byte-identical to $A0 as the
    moffs OPCODE `mov al,[moffs]`. EmitGlobRef sees only the last byte before the
    displacement it is about to emit, so it read this ModRM as a moffs opcode and
    rewrote the instruction. Caught by the assert below, which is why the assert
    is here. `lea` puts the fixup behind ModRM $80 instead, which collides with
    nothing, and the store that follows carries no relocation at all. }
  X386ImpPending := I386ImportSlotForOff(bssOff);
  EmitPicAnchorInto(0);
  EmitB($8D); EmitB($80);           { lea eax, [eax+disp32] }
  gfIdx := GlobFixCount;
  EmitGlobRef(bssOff);
  if GlobFixPCRel[gfIdx] then
    Error('EmitMovGlobEsp32: EmitGlobRef converted a shape it was not meant to');
  GlobFixPCRel[gfIdx] := True;
  GlobFixPicDelta[gfIdx] := GlobFix[gfIdx].CodePos - X386PicAnchor;
  EmitB($89); EmitB($20);           { mov [eax], esp }
end;

function StatusSlotTlsIndex(bssSlot: Integer): Integer; forward;

procedure EmitMovGlobAcc(op: Byte; bssOff: Integer);
{ The moffs accumulator family -- A0/A1 (`mov al/eax, [glob]`) and A2/A3
  (`mov [glob], al/eax`) -- emitted as ONE BYTE of opcode followed by the
  moffs, which is the only form any i386 site here uses.

  It exists to record X386InstrStart, not to save typing: this opcode IS the
  first byte of its instruction, so I386PrefixBefore can stop guessing about
  the byte in front of it and TryI386PcRelLoad/Store can do the conversion
  that a displacement ending in $F0, $66 or $F3 was blocking.

  The 16-bit store `66 A3` is NOT in this family and must not be routed here:
  it has a prefix, and in EmitObjMode it never reaches the sniffer at all
  because EmitMovGlobAx16 emits its whole PIC form itself. A site that leaves
  `EmitB($A1); EmitGlobRef(x)` written out longhand still works and still
  refuses -- that is the design, not an oversight.

  An exception slot of a --threadsafe program is this thread's: the same
  instruction with an fs prefix. }
var t: Integer;
begin
  if (op = $A1) or (op = $A3) then
  begin
    t := StatusSlotTlsIndex(bssOff);
    if t >= 0 then
    begin
      EmitB($64); EmitB(op); EmitI32(8 * t);
      Exit;
    end;
  end;
  X386InstrStart := CodeLen;
  EmitB(op);
  EmitGlobRef(bssOff);
end;

procedure EmitMovGlobAx16(bssOff: Integer);
{ `mov word [glob], ax` -- the 16-bit store, `66 A3 <moffs>`.

  Refused by I386PrefixBefore for a sound reason (a byte before an opcode cannot
  be told from the last byte of the previous instruction by looking at it), and
  the answer is the same as for C7: stop guessing backwards and emit the whole
  instruction here, where the `66` is placed by this code and therefore lands in
  front of the store rather than in front of the inserted push.

  The rewritten form is the ModRM store, not the moffs one -- moffs has no base
  register to hang the anchor on. }
var gfIdx: Integer;
begin
  if (TargetArch <> TARGET_I386) or (not EmitObjMode) or
     (C386NoPic and (I386ImportSlotForOff(bssOff) = 0)) then
  begin
    EmitB($66); EmitB($A3); EmitGlobRef(bssOff);
    Exit;
  end;
  X386ImpPending := I386ImportSlotForOff(bssOff);
  EmitB($51);                       { push ecx }
  EmitPicAnchorInto(1);
  EmitB($66); EmitB($89); EmitB($81);   { mov word [ecx+disp32], ax }
  gfIdx := GlobFixCount;
  EmitGlobRef(bssOff);
  if GlobFixPCRel[gfIdx] then
    Error('EmitMovGlobAx16: EmitGlobRef converted a shape it was not meant to');
  GlobFixPCRel[gfIdx] := True;
  GlobFixPicDelta[gfIdx] := GlobFix[gfIdx].CodePos - X386PicAnchor;
  EmitB($59);                       { pop ecx }
end;

procedure EmitMovGlobImm32(bssOff, imm: Integer);
{ `mov dword [glob], imm32` -- C7 /0, the one absolute shape TryI386PcRelStore
  cannot take.

  Its problem is placement, not encoding: the scratch wrapper's `pop` must land
  after the imm32, and the imm32 is emitted by the CALLER, after EmitGlobRef has
  already returned. So the fix is not a cleverer rewrite, it is to stop
  splitting the instruction across the caller and the emitter -- this emits the
  whole thing, imm32 included, and the pop has somewhere to go.

  There is no source register to avoid (the source is the immediate), so the
  scratch is simply eax.

  EmitGlobRef is still what records the fixup, so the growth, the capacity
  doubling and the bookkeeping all stay in one place; it sees a mod=10 ModRM,
  declines to convert it, and records an absolute entry that this retypes. The
  assert is not decoration: if a future family ever did convert this shape, the
  retype would be applied twice and the addend would be silently doubled. }
var gfIdx: Integer;
begin
  if (TargetArch <> TARGET_I386) or (not EmitObjMode) or
     (C386NoPic and (I386ImportSlotForOff(bssOff) = 0)) then
  begin
    EmitB($C7); EmitB($05); EmitGlobRef(bssOff); EmitI32(imm);
    Exit;
  end;
  X386ImpPending := I386ImportSlotForOff(bssOff);
  EmitB($50);                       { push eax }
  EmitPicAnchorInto(0);
  EmitB($C7); EmitB($80);           { mov dword [eax+disp32], imm32 }
  gfIdx := GlobFixCount;
  EmitGlobRef(bssOff);
  if GlobFixPCRel[gfIdx] then
    Error('EmitMovGlobImm32: EmitGlobRef converted a shape it was not meant to');
  GlobFixPCRel[gfIdx] := True;
  GlobFixPicDelta[gfIdx] := GlobFix[gfIdx].CodePos - X386PicAnchor;
  EmitI32(imm);
  EmitB($58);                       { pop eax }
end;

procedure EmitwriteSyscallA64(dataOff, len: Integer);
begin
  EmitI32($D2800808);  { movz x8, #64 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { movz x0, #fd }
  EmitLoadDataRefA64(1, dataOff);   { adrp + add }
  EmitI32($D2800002 + (len shl 5)); { movz x2, #len }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitwriteSyscall(dataOff, len: Integer);
begin
  if TargetArch = TARGET_I386 then
  begin
    { i386 int 0x80 ABI: eax=4 (write), ebx=fd, ecx=buf, edx=len }
    EmitB($B8); EmitI32(4);
    EmitB($BB); EmitI32(CurWriteFd);
    EmitB($B9); EmitDataRef(dataOff);
    EmitB($BA); EmitI32(len);
    EmitInt80;
    Exit;
  end;
  if TargetArch = TARGET_ARM32 then
  begin
    EmitwriteSyscallArm32(dataOff, len);
    Exit;
  end;
  if (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) then
  begin
    { Bare-metal: hosted write syscall not supported. }
    Exit;
  end;
  if TargetArch = TARGET_AARCH64 then
  begin
    EmitwriteSyscallA64(dataOff, len);
    Exit;
  end;
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd);
  EmitAsmX64(['mov rsi, @data', dataOff]);
  MovRdxImm(len); EmitSyscall;
end;

procedure EmitMmapArena(len: Integer);
{ Emit an anonymous mmap of `len` bytes. On return the base address is in the
  target's first return register (rax / eax / r0 / x0 / a0).

  It used to take its length in rsi and Error only for xtensa and riscv32,
  which meant i386, arm32 and aarch64 fell through and were handed the x86-64
  encoding VERBATIM — an ELF with `Machine: ARM` whose entry point was
  `mov %rsp,0x82b5060; movabs $0x10000000,%rsi`. It refused two targets and
  lied to three. The length is now a parameter because every non-x86-64 ABI
  wants it in a different register, and hiding that in the caller is how the
  lie was possible in the first place.
  bug-a-nilpy-on-cross-targets-four-remaining-walls }
begin
  if TargetArch = TARGET_I386 then
  begin
    { mmap2(192): ebx=addr ecx=len edx=prot esi=flags edi=fd ebp=pgoffset.
      ebp is a callee-saved register the entry stub does not own -- save it. }
    EmitAsm386([
      'xor ebx, ebx',                    { addr = NULL }
      'mov ecx, %', len,                 { mov ecx, len }
      'mov edx, 3',                      { PROT_READ|PROT_WRITE }
      'mov esi, 0x22',                   { MAP_PRIVATE|MAP_ANONYMOUS }
      'mov edi, -1',                     { fd }
      'push ebp',
      'xor ebp, ebp',                    { pgoffset = 0 }
      'mov eax, 192',                    { mov eax, __NR_mmap2 }
      'int 128',                         { -> eax = base }
      'pop ebp'
    ]);
    Exit;
  end;
  if TargetArch = TARGET_ARM32 then
  begin
    { mmap2(192), EABI: r0=addr r1=len r2=prot r3=flags r4=fd r5=pgoffset. }
    EmitLoadImmArm32(0, 0);
    EmitLoadImmArm32(1, len);
    EmitLoadImmArm32(2, 3);
    EmitLoadImmArm32(3, $22);
    EmitI32($E3E04000);                    { mvn r4, #0          (fd = -1) }
    EmitLoadImmArm32(5, 0);
    EmitI32($E3A070C0);                    { mov r7, #192 }
    EmitI32($EF000000);                    { svc #0              -> r0 = base }
    Exit;
  end;
  if TargetArch = TARGET_AARCH64 then
  begin
    { mmap(222): x0=addr x1=len x2=prot x3=flags x4=fd x5=offset (BYTES). }
    EmitLoadImmA64(0, 0);
    EmitLoadImmA64(1, len);
    EmitLoadImmA64(2, 3);
    EmitLoadImmA64(3, $22);
    EmitI32($92800004);                    { movn x4, #0         (fd = -1) }
    EmitLoadImmA64(5, 0);
    EmitLoadImmA64(8, 222);
    EmitSvcA64;                    { svc #0              -> x0 = base }
    Exit;
  end;
  if (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) then
    Error('mmap not supported on bare-metal target');
  MovRsiImm(len);                        { length }
  MovRdiImm(0);                          { addr = NULL }
  MovRdxImm(3);                          { PROT_READ | PROT_WRITE }
  EmitAsmX64(['movabs r10, %', Int64($22)]);  { MAP_PRIVATE|MAP_ANONYMOUS }
  EmitAsmX64(['movabs r8, %', Int64(-1)]);   { fd }
  EmitAsmX64(['movabs r9, %', Int64(0)]);    { offset }
  MovRaxImm(SYS_MMAP);
  EmitSyscall;
end;

procedure EmitExitA64(code: Int64);
begin
  EmitI32($D2800BC8);  { movz x8, #94 }
  EmitI32($D2800000 + (code shl 5)); { movz x0, #code }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitExitArm32(code: Integer);
begin
  EmitI32($E3A070F8);  { mov r7, #248  (sys_exit_group) }
  EmitLoadImmArm32(0, code);
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitExit(code: Int64);
{ exit_group, not exit: terminate every thread. A bare exit (60) only ends
  the calling thread, so a program that started worker threads (e.g. via
  gtk_init / GLib) would leave the process alive after main returns. For a
  single-threaded program the two are equivalent. }
begin
  if TargetArch = TARGET_XTENSA then
  begin
    if TargetPlatform = PLATFORM_ESP then
      { Bare metal / IDF: no kernel, so no exit syscall — park in a self-loop. }
      xtensa_j(0)
    else
    begin
      { Hosted linux (qemu-xtensa user mode): exit_group(119).

        119 IS exit_group and 118 is plain exit — VERIFIED, not read off the
        table: qemu-xtensa -strace names them, printing `exit(7)` for 118 and
        `exit_group(7)` for 119. That distinction is load-bearing here, not
        pedantic: this routine wants exit_group ON PURPOSE (see the header
        note and bug-b-concurrent-halt-from-several-threads-exits-0), because
        a plain exit ends only the CALLING thread, so Halt(216) from a worker
        left the process running and the status was silently lost as 0. A
        single-threaded probe cannot tell the two apart, and hosted xtensa has
        no threads yet (--threadsafe is x86-64/i386/aarch64/arm32 only), so
        -strace is what settled it.

        The numbering is XTENSA'S OWN unistd.h, not the generic table riscv32
        uses five lines below: there write is 64, here write is 13 (measured
        against qemu). Do not carry a number across these two arms.

        a2 = syscall number, arg0 = a6 -- NOT a2..a7 in order; see the
        IR_SYSCALL arm in ir_codegen_xtensa.inc for the full register map.
        movi's imm12 covers the 0..255 exit-code range.
        feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle }
      xtensa_movi(2, 119);                        { a2 = __NR_exit_group }
      xtensa_movi(6, Integer(code and $FF));      { a6 = arg0 = exit code }
      xtensa_syscall;
    end;
    Exit;
  end;
  if TargetArch = TARGET_RISCV32 then
  begin
    if TargetPlatform = PLATFORM_ESP then
      { Bare metal / IDF: no kernel, so no exit syscall -- park in a self-loop,
        as xtensa does. This asked `EspBareBoot` until 2026-09-19, the wrong
        question (TargetPlatform is the axis, EspBareBoot one input to it): on
        the IDF profile riscv32 took the hosted arm, and every NilPy program
        on an ESP32-C3 that ran to its end died in an `ecall` Guru Meditation
        on exit_group. The Halt-code sibling below had the same test. }
      EmitI32($0000006F) { jal zero, 0 }
    else
    begin
      { Hosted linux (qemu-user): exit_group(94). Raw encodings — rv32enc.inc
        is included after this file. imm12 covers the 0..255 exit-code range. }
      EmitI32($05E00893);                              { addi a7, x0, 94 }
      EmitI32($00000513 or ((code and $FF) shl 20));   { addi a0, x0, code }
      EmitI32($00000073);                              { ecall }
    end;
    Exit;
  end;
  if TargetArch = TARGET_I386 then
  begin
    { i386 int 0x80 ABI: eax=252 (exit_group), ebx=code }
    EmitB($B8); EmitI32(252);
    EmitB($BB); EmitI32(code);
    EmitInt80;
    Exit;
  end;
  if TargetArch = TARGET_ARM32 then
  begin
    EmitExitArm32(code);
    Exit;
  end;
  if TargetArch = TARGET_AARCH64 then
  begin
    EmitExitA64(code);
    Exit;
  end;
  MovRaxImm(SYS_EXIT_GROUP); MovRdiImm(code); EmitSyscall;
end;

function TargetCodegenCallsHeapRuntime: Boolean;
{ Does this target's CODEGEN call routines that live in builtinheap, for
  constructs whose source says nothing about the heap?

  Asked as the QUESTION and not as a routine name, because the first version of
  this predicate was `TargetWritePathNeedsHeapRuntime` and it was too narrow
  within the hour. Two mechanisms are known and they have DIFFERENT target sets,
  which is exactly why naming it after either one produces a guard that answers
  correctly for the case you had in hand:

    PXXWriteDecW   riscv32 routes EVERY ordinal write through it
                   (ir_codegen_riscv32.inc, the `Is64BitRISCV32(tk) or
                   TypeIsOrdinal(tk)` arm). i386 and arm32 reach it only for a
                   WIDTH on a 64-bit value and have inline writers otherwise;
                   x86-64 and aarch64 never do.
    PXXMemMove     the aggregate-result epilogue lowers onto it on aarch64,
                   arm32 and riscv32 -- measured -- and cparser.inc's hosted
                   branch names xtensa for the same reason.

  So the union is aarch64/arm32/riscv32/xtensa, and a frontend cannot see any of
  it. A driver that never pulls builtinheap produces a working binary on the
  targets whose codegen happens to be inline and an internal-fault-shaped
  `compiler error: <routine> not found` on the rest, for a program whose source
  mentions neither strings nor the heap.

  Measured 2026-09-06: `fn main() { println!("{}", x); }` compiled and ran on
  x86-64/i386/aarch64/arm32 and failed on riscv32, while the SAME print from
  Pascal worked there -- a Pascal program pulls builtinheap ambiently and a
  skeleton driver does not. Then, with only the write mechanism covered,
  test_rust_option.rs (a record return, no printing) failed on aarch64 and
  arm32 and passed on i386 and riscv32: a second mechanism with a set that
  overlaps the first without containing it.

  xtensa is in the list on cparser.inc's authority and NOT on a reading of my
  own -- both frontends that ask this still refuse xtensa, so the entry is
  currently unexercised. Said here rather than left for someone to assume the
  whole list was measured.
  bug-a-a-frontend-cannot-see-that-a-backend-calls-library-routines-it-never-mentions }
begin
  Result := (TargetArch = TARGET_AARCH64) or (TargetArch = TARGET_ARM32) or
            (TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA);
end;

procedure EmitExitReg;
{ EmitExit for a RUNTIME code — `Halt(n)` where n is an expression. The caller
  has already evaluated it into the target's natural result register (rax / eax /
  x0 / r0 / a0); this moves it into place if the ABI needs that and issues the
  same exit_group EmitExit issues, for the same reason: a bare exit ends only the
  CALLING THREAD, so in a threaded program the process status is decided by
  whichever thread exits last — and threads finishing normally exit 0. A fatal
  then reports SUCCESS at random.

  This routine exists because that rule was previously restated by hand in each
  backend's AN_HALT arm, six copies of one concept, and TWO of them drifted:
  x86-64 emitted SYS_EXIT (60) and arm32 `mov r7,#1`, both thread-exit, while
  i386/aarch64/riscv32 were right and three of those even named exit_group in a
  comment. The correct answer was sitting one line below the x86-64 bug, in the
  no-argument branch's call to EmitExit, whose comment above says exactly this.
  bug-b-concurrent-halt-from-several-threads-exits-0

  The riscv32 arm had already noticed the gap — "EmitExit's own encodings only
  cover a constant" — and hand-rolled around it rather than closing it. That note
  is what a missing abstraction looks like from inside the fifth copy.

  Kept deliberately adjacent to EmitExit and NOT merged into it: the constant
  form can materialise the code itself, this one must not touch the register the
  caller just filled. Two behaviours, one rule, and the rule is now written once. }
begin
  if TargetArch = TARGET_XTENSA then
  begin
    if TargetPlatform = PLATFORM_ESP then
      { Bare metal / IDF: no kernel, so no exit syscall and no status to report
        it with -- park in a self-loop. }
      xtensa_j(0)
    else
    begin
      { Hosted linux (qemu-xtensa user mode). This arm used to park
        UNCONDITIONALLY, treating xtensa as bare metal in a routine whose
        sibling EmitExit had already learnt the difference twenty lines up --
        the same shape as the riscv32 bug this whole routine was extracted to
        stop (bug-a-halt-n-exits-zero-on-hosted-riscv32), one target later.

        a2 holds the code (xtensa's natural result register). Move it to a6
        FIRST: the xtensa syscall map is nr->a2 and arg0->a6, so loading the
        number before the move would overwrite the code with 119.
        bug-a-halt-n-exits-zero-on-hosted-xtensa }
      xtensa_mov(6, 2);                              { a6 = arg0 = the code }
      xtensa_movi(2, 119);                           { a2 = __NR_exit_group }
      xtensa_syscall;
    end;
    Exit;
  end;
  if TargetArch = TARGET_RISCV32 then
  begin
    if TargetPlatform = PLATFORM_ESP then            { bare AND IDF: see EmitExit }
      EmitI32($0000006F)                             { jal zero, 0 — park }
    else
    begin
      { a0 already holds the code. Load a7 AFTER it, so computing the code
        cannot clobber the syscall number. }
      EmitI32($05E00893);                            { addi a7, x0, 94 }
      EmitI32($00000073);                            { ecall }
    end;
    Exit;
  end;
  if TargetArch = TARGET_I386 then
  begin
    EmitAsm386([
      'mov ebx, eax',
      'mov eax, 252',                    { exit_group }
      'int 128'
    ]);
    Exit;
  end;
  if TargetArch = TARGET_ARM32 then
  begin
    { r0 already holds the code. }
    EmitI32($E3A070F8);                              { mov r7, #248 (exit_group) }
    EmitI32($EF000000);                              { svc #0 }
    Exit;
  end;
  if TargetArch = TARGET_AARCH64 then
  begin
    { x0 already holds the code. }
    EmitI32($D2800BC8);                              { movz x8, #94 (exit_group) }
    EmitSvcA64;                              { svc #0 }
    Exit;
  end;
  EmitB($48); EmitB($89); EmitB($C7);                { mov rdi, rax }
  MovRaxImm(SYS_EXIT_GROUP);
  EmitSyscall;
end;

{ ===== String table ===== }

function InternKey(const s: AnsiString): Integer;
{ Intern a COMPILE-TIME key: an identity the compiler compares against itself
  and the compiled program never sees. Same contract as InternStr — equal text
  gives an equal index — minus the emission into Data[]. Use this, never
  InternStr, for anything derived from a resolved FILE PATH: those carry ExeDir
  (from ParamStr(0)), and a path in the emitted string pool makes the output
  depend on how the compiler was invoked. See KeyStrs in defs.inc. }
var i: Integer;
begin
  for i := 0 to KeyCount-1 do
    if KeyStrs[i] = s then begin Result := i; Exit; end;
  if KeyCount >= MAX_KEYS then Error('compile-time key table overflow');
  KeyStrs[KeyCount] := s;
  Result := KeyCount;
  Inc(KeyCount);
end;

{ One 8-byte little-endian word into Data[], from a value that fits in 32 bits.
  The high dword is written as four explicit zero bytes and never as `v shr 32`:
  the 32-bit self-hosts shift a 32-bit register there and would store garbage,
  which is the same trap the string-table length prefix below already dodges. }
procedure EmitDataWord32Zx(v: Int64);
var j: Integer;
begin
  for j := 0 to 3 do
  begin
    DataEnsure(1);
    Data[DataLen] := Byte((v shr (j * 8)) and $FF);
    Inc(DataLen);
  end;
  for j := 0 to 3 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
end;

{ djb2, masked to 24 bits INSIDE the loop rather than at the end: h * 33 then
  stays under 2^29, so this never depends on what signed overflow does -- the
  compiler that runs this is also the compiler being built by it. }
function StrHashOf(const s: AnsiString): Integer;
var i, h: Integer;
begin
  h := 5381;
  for i := 1 to Length(s) do
    h := ((h shl 5) + h + Ord(s[i])) and $00FFFFFF;
  StrHashOf := h;
end;

procedure StrHashClear;
var i: Integer;
begin
  StrNoteUnit := -2;
  if Length(StrHashHead) = 0 then
  begin
    SetLength(StrHashHead, 4096);
    StrHashMask := 4095;
  end;
  for i := 0 to StrHashMask do StrHashHead[i] := -1;
end;

{ Rehash into a table twice as wide. Called when the entry count reaches the
  bucket count, i.e. at load factor 1 -- chains stay ~1 long and the whole point
  of the index survives at 200k literals. }
procedure StrHashGrow;
var i, h, n: Integer;
begin
  n := (StrHashMask + 1) * 2;
  SetLength(StrHashHead, n);
  StrHashMask := n - 1;
  for i := 0 to StrHashMask do StrHashHead[i] := -1;
  for i := 0 to StrCount - 1 do
  begin
    h := StrHashOf(Strs[i].Text) and StrHashMask;
    StrHashNext[i] := StrHashHead[h];
    StrHashHead[h] := i;
  end;
end;

procedure CStrClear;
var i: Integer;
begin
  if Length(CStrHead) = 0 then SetLength(CStrHead, 16384);
  for i := 0 to 16383 do CStrHead[i] := -1;
  CStrCount := 0;
end;

{ The data offset of C string literal s: its bytes and a NUL, emitted once per
  distinct text. See CStrText (defs.inc). }
function InternCStr(const s: AnsiString): Integer;
var i, j, h: Integer;
begin
  if Length(CStrHead) = 0 then CStrClear;
  h := StrHashOf(s) and 16383;
  i := CStrHead[h];
  while i >= 0 do
  begin
    if CStrText[i] = s then begin Result := CStrOff[i]; Exit; end;
    i := CStrNext[i];
  end;
  if CStrCount >= Length(CStrText) then
  begin
    if Length(CStrText) = 0 then j := 1024 else j := Length(CStrText) * 2;
    SetLength(CStrText, j); SetLength(CStrOff, j); SetLength(CStrNext, j);
  end;
  { a wide literal's units (CWideLitSpan) end in a NUL: aligned, since
    glibc's wcslen reads aligned words }
  if (Length(s) > 0) and (s[Length(s)] = #0) then
  begin
    DataEnsure(4);
    while (DataLen and 3) <> 0 do begin Data[DataLen] := 0; Inc(DataLen); end;
  end;
  CStrText[CStrCount] := s;
  CStrOff[CStrCount] := DataLen;
  CStrNext[CStrCount] := CStrHead[h];
  CStrHead[h] := CStrCount;
  Inc(CStrCount);
  DataEnsure(Length(s) + 1);
  for j := 1 to Length(s) do
  begin
    Data[DataLen] := Ord(s[j]);
    Inc(DataLen);
  end;
  Data[DataLen] := 0;
  Inc(DataLen);
  { read-only, as gcc's .rodata: a store through a literal is undefined }
  RoRangeAdd(CStrOff[CStrCount - 1], DataLen);
  Result := CStrOff[CStrCount - 1];
end;

{ Is s a string of a NilPy program's own code, or of a library module's --
  anything but its runtime, which has whole lists of method names? }
function StrIsNamed(const s: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if Length(StrHashHead) = 0 then Exit;
  i := StrHashHead[StrHashOf(s) and StrHashMask];
  while (i >= 0) and not Result do
  begin
    Result := (Strs[i].Len = Length(s)) and (Strs[i].Text = s) and StrNamed[i];
    i := StrHashNext[i];
  end;
end;

procedure StrNote(i: Integer);
begin
  if CurrentUnitIdx <> StrNoteUnit then
  begin
    StrNoteUnit := CurrentUnitIdx;
    StrNoteOn := (StrNoteUnit < 0) or
                 (Strs[StrNoteUnit].Text <> 'pylib') and (Strs[StrNoteUnit].Text <> 'pyeval') and
                 (Strs[StrNoteUnit].Text <> 'promocore');
  end;
  if StrNoteOn then StrNamed[i] := True;
end;

function InternStr(const s: AnsiString): Integer;
var i, j, h, entryStart: Integer; len, orAll, meta: Int64; match: Boolean;
begin
  if Length(StrHashHead) = 0 then StrHashClear;
  h := StrHashOf(s) and StrHashMask;
  i := StrHashHead[h];
  while i >= 0 do
  begin
    if Strs[i].Len = Length(s) then
    begin
      match := True;
      j := 1;
      while match and (j <= Length(s)) do
      begin
        if Strs[i].Text[j] <> s[j] then match := False;
        Inc(j);
      end;
      if match then begin if isNilPy then StrNote(i); Result := i; Exit; end;
    end;
    i := StrHashNext[i];
  end;
  if StrCount >= StrCap then
  begin
    if StrCap = 0 then StrCap := 1024 else StrCap := StrCap * 2;
    SetLength(Strs, StrCap);
    SetLength(StrHashNext, StrCap);
    SetLength(StrNamed, StrCap);
  end;
  if StrCount >= StrHashMask + 1 then
  begin
    StrHashGrow;
    h := StrHashOf(s) and StrHashMask;   { the mask moved under us }
  end;
  StrHashNext[StrCount] := StrHashHead[h];
  StrHashHead[h] := StrCount;
  Strs[StrCount].Text   := s;
  StrNamed[StrCount] := False;
  if isNilPy then StrNote(StrCount);

  { ---- the static managed-string header, laid down BEFORE Offset is taken ----
    Three words go in front of the length prefix, so that the char data at
    Offset+8 is simultaneously a frozen inline string's payload (what every
    existing consumer of Offset already reads) and a fully formed managed
    handle: the runtime's [meta][rc][len] sit at handle-24, -16 and -8, and the
    length prefix this table has always written IS the -8 word. Nothing about
    the old layout moves, which is why no call site changes.

    Offset is recorded AFTER the header, still pointing at the length prefix.
    That keeps `Offset` meaning exactly what it meant, and puts the header at
    negative offsets nobody has to know about unless they want the handle.

    The word before the header is the allocator's size word, which
    PXXStrAllocSize reads for spare capacity. It is written as an explicit ZERO
    rather than left to be whatever the previous entry's padding holds: an
    in-place append needs PXX_FLAG_APPENDABLE as well as room, and a static
    block never carries it, so this word is unreachable today — but a garbage
    capacity that only a future flag change could reach is the kind of latent
    wrong value this runtime has already been bitten by, and eight bytes per
    literal is not worth arguing about.

    Alignment first: the header is read a word at a time, and the 32-bit
    targets fault on an unaligned word. The table already ended each entry
    8-aligned, so this loop is a no-op in practice — it is here so that the
    property is stated rather than inherited. }
  while (DataLen mod 8) <> 0 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  entryStart := DataLen;
  EmitDataWord32Zx(0);                       { allocator size word: no capacity }

  { The ASCII answer, computed here because the bytes are right here. The
    runtime pays a per-byte OR inside PXXStrFromLit for exactly this; a literal
    can have it for free and for good. Same encoding as PXXStrMeta: KNOWN is
    set either way, because this loop is authoritative. }
  orAll := 0;
  for j := 1 to Length(s) do orAll := orAll or Ord(s[j]);
  meta := MSTR_KIND_LEGACY or MSTR_FLAG_STATIC or MSTR_FLAG_ASCII_KNOWN;
  if (orAll and $80) = 0 then meta := meta or MSTR_FLAG_ASCII;
  EmitDataWord32Zx(meta);                    { handle - 24 }
  EmitDataWord32Zx(MSTR_STATIC_RC);          { handle - 16 }

  Strs[StrCount].Offset := DataLen;
  Strs[StrCount].Len    := Length(s);
  
  { Write 8-byte length prefix. String table lengths fit in 32 bits; write the
    high dword explicitly so 32-bit self-hosts do not rely on `len shr 32`. }
  len := Length(s);
  for j := 0 to 3 do
  begin
    DataEnsure(1);
    Data[DataLen] := Byte((len shr (j * 8)) and $FF);
    Inc(DataLen);
  end;
  for j := 0 to 3 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  
  for j := 1 to Length(s) do
    begin DataEnsure(1); Data[DataLen] := Ord(s[j]); Inc(DataLen); end;

  { Explicit NUL terminator after the chars so the char data at Offset+8 is a
    valid C string for PChar()/const char* interop. The alignment padding below
    used to supply this only incidentally (and not at all when the char count
    was already 8-aligned). }
  DataEnsure(1);
  Data[DataLen] := 0;
  Inc(DataLen);

  { Align to 8 bytes }
  while (DataLen mod 8) <> 0 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;

  { The whole entry, size word to padding, is never stored to: measured with
    hardware watchpoints, default / --threadsafe / -O3
    (feature-opt-static-literal-blocks-should-never-be-written-to). The
    runtime's retain/release see MSTR_STATIC_RC and leave the block alone. }
  Strs[StrCount].EntryStart := entryStart;
  Strs[StrCount].EntryEnd := DataLen;
  RoRangeAdd(entryStart, DataLen);
  Inc(DataMapLit, DataLen - entryStart);           { a.datamap }

  Result := StrCount; Inc(StrCount);
end;

{ x[rd] := v. movz, or movn where more 16-bit chunks are all ones than
  zero, then a movk for each chunk left: 1 to 4 words, most often 1. Every
  value outside 0..65535 was `ldr xD, [pc+8]; b .+12; .quad v`, four words
  with a load and a taken branch -- every frame slot offset among them
  (they are negative), so each local access in a kernel cost five words
  where clang's costs one. Variable length; nothing patches the result. }
procedure EmitLoadImmA64(rd: Integer; v: Int64);
var i, nz, nf, first: Integer; c: LongWord; useN: Boolean;
begin
  if (v >= 0) and (v <= 65535) then
  begin
    EmitI32($D2800000 + (v shl 5) + rd);
    Exit;
  end;
  if (rd < 0) or (rd > 30) then
    Error('target aarch64: unsupported constant destination register');
  nz := 0; nf := 0;
  for i := 0 to 3 do
  begin
    c := LongWord((v shr (16 * i)) and $FFFF);
    if c <> 0 then Inc(nz);
    if c <> $FFFF then Inc(nf);
  end;
  useN := nf < nz;
  first := -1;
  for i := 0 to 3 do
  begin
    c := LongWord((v shr (16 * i)) and $FFFF);
    if useN and (c = $FFFF) then Continue;
    if (not useN) and (c = 0) then Continue;
    if first < 0 then
    begin
      first := i;
      if useN then
        EmitI32($92800000 or (LongWord(i) shl 21) or ((c xor $FFFF) shl 5) or LongWord(rd))  { movn }
      else
        EmitI32($D2800000 or (LongWord(i) shl 21) or (c shl 5) or LongWord(rd));          { movz }
    end
    else
      EmitI32($F2800000 or (LongWord(i) shl 21) or (c shl 5) or LongWord(rd));            { movk }
  end;
  if first < 0 then   { all ones: movn xD, #0 }
    EmitI32($92800000 or LongWord(rd));
end;

{ x8 := x29 + off, for a parameter's frame slot in the prologue: one
  sub/add immediate where `mov x9, #off; add x8, x29, x9` took two or
  three. Only the far form uses x9; nothing reads x9 after either.
  feature-aarch64-kernel-mode-codegen }
procedure A64FrameAddr8(off: Integer);
begin
  if (off < 0) and (off >= -4095) then
    EmitI32($D10003A8 or (LongWord(-off) shl 10))      { sub x8, x29, #-off }
  else if (off >= 0) and (off <= 4095) then
    EmitI32($910003A8 or (LongWord(off) shl 10))       { add x8, x29, #off }
  else
  begin
    EmitLoadImmA64(9, off);
    EmitI32($8B0903A8);                                { add x8, x29, x9 }
  end;
end;

procedure EmitwriteCharA64;
begin
  { Load BSS_INTBUF address into w1 }
  EmitI32($18000041);  { ldr w1, [pc+8] }
  EmitI32($14000002);  { b [pc+8] }
  EmitGlobRef(BSS_INTBUF);
  { strb w0, [x1] }
  EmitI32($39000020);
  { Make syscall: write(1, x1, 1) }
  EmitI32($D2800808);  { movz x8, #64 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { movz x0, #fd }
  EmitI32($D2800022);  { movz x2, #1 }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitwriteIntA64;
var jnsOff, loopStart: Integer;
begin
  { Test if x0 is positive }
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ge positive }
  jnsOff := CodeLen;
  EmitI32($5400000A);
  
  { Negative: print minus, then negate }
  EmitI32($CB0003E0);  { neg x0, x0 }
  
  { Save x0 on stack because we need to preserve it during write syscall }
  EmitI32($F81F0FE0);  { str x0, [sp, #-16]! }
  EmitwriteSyscallA64(MINUS_OFFSET, 1);
  EmitI32($F84107E0);  { ldr x0, [sp], #16 }
  
  { Patch the b.ge positive jump }
  Patch32(jnsOff, $5400000A or (((CodeLen - jnsOff) div 4) and $7ffff) shl 5);
  
  { EmitwriteUIntA64 logic starts here }
  EmitI32($D2800001);  { mov x1, #0  (digit count) }
  EmitI32($D2800142);  { mov x2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into w3 }
  EmitI32($18000043);  { ldr w3, [pc+8] }
  EmitI32($14000002);  { b [pc+8] }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  { udiv, NOT sdiv: x0 is the NON-NEGATIVE MAGNITUDE by now — the negative
    case already emitted the minus and ran `neg x0, x0` above. Signed division
    here was wrong for exactly one value: neg of Low(Int64) is Low(Int64)
    again (its magnitude does not fit a signed 64-bit register), so x0 stayed
    negative, every msub remainder came out negative, and `add x5, x5, #48`
    produced Ord('0') - d for all nineteen digits. WriteLn(Low(Int64)) printed
    -'..--).0-*(+,))+(0( on aarch64 and correctly everywhere else.

    Unsigned division is right for every OTHER value too, since the operand is
    a magnitude — which is why arm32's sibling loop has said `udiv` ("divides
    the non-negative magnitude") all along. aarch64 was the outlier.
    bug-a-aarch64-writeln-of-low-int64-prints-negated-digit-bytes }
  EmitI32($9AC20804);  { udiv x4, x0, x2 }
  EmitI32($9B028085);  { msub x5, x4, x2, x0 }
  EmitI32($AA0403E0);  { mov x0, x4 }
  EmitI32($9100C0A5);  { add x5, x5, #48 }
  EmitI32($D1000463);  { sub x3, x3, #1 }
  EmitI32($39000065);  { strb w5, [x3] }
  EmitI32($91000421);  { add x1, x1, #1 }
  
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ne loopStart }
  EmitI32($54000001 or (((loopStart - CodeLen) div 4) and $7ffff) shl 5);
  
  { Write syscall: write(1, x3, x1) }
  EmitI32($AA0103E2);  { mov x2, x1 }
  EmitI32($AA0303E1);  { mov x1, x3 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitwriteUIntA64;
var loopStart: Integer;
begin
  EmitI32($D2800001);  { mov x1, #0  (digit count) }
  EmitI32($D2800142);  { mov x2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into w3 }
  EmitI32($18000043);  { ldr w3, [pc+8] }
  EmitI32($14000002);  { b [pc+8] }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($9AC20804);  { udiv x4, x0, x2 }
  EmitI32($9B028085);  { msub x5, x4, x2, x0 }
  EmitI32($AA0403E0);  { mov x0, x4 }
  EmitI32($9100C0A5);  { add x5, x5, #48 }
  EmitI32($D1000463);  { sub x3, x3, #1 }
  EmitI32($39000065);  { strb w5, [x3] }
  EmitI32($91000421);  { add x1, x1, #1 }
  
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ne loopStart }
  EmitI32($54000001 or (((loopStart - CodeLen) div 4) and $7ffff) shl 5);
  
  { Write syscall: write(1, x3, x1) }
  EmitI32($AA0103E2);  { mov x2, x1 }
  EmitI32($AA0303E1);  { mov x1, x3 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitwriteIntWA64(width: Integer);
var jnsOff, loopStart, jleOff, jzOff: Integer;
begin
  { Test if x0 is positive }
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ge positive (forward jump) }
  jnsOff := CodeLen;
  EmitI32($5400000A);
  
  { Negative: print minus, then negate }
  EmitI32($CB0003E0);  { neg x0, x0 }
  EmitI32($D2800029);  { movz x9, #1 }
  jzOff := CodeLen;
  EmitI32($14000000);  { b positive }
  
  { Patch jnsOff }
  Patch32(jnsOff, $5400000A or (((CodeLen - jnsOff) div 4) and $7ffff) shl 5);
  EmitI32($D2800009);  { movz x9, #0 }
  
  { Patch jzOff }
  Patch32(jzOff, $14000000 or (((CodeLen - jzOff) div 4) and $03ffffff));

  { Digit conversion starts here }
  EmitI32($D2800001);  { mov x1, #0  (digit count) }
  EmitI32($D2800142);  { mov x2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into w3 }
  EmitI32($18000043);  { ldr w3, [pc+8] }
  EmitI32($14000002);  { b [pc+8] }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  { udiv, NOT sdiv: x0 is the NON-NEGATIVE MAGNITUDE by now — the negative
    case already emitted the minus and ran `neg x0, x0` above. Signed division
    here was wrong for exactly one value: neg of Low(Int64) is Low(Int64)
    again (its magnitude does not fit a signed 64-bit register), so x0 stayed
    negative, every msub remainder came out negative, and `add x5, x5, #48`
    produced Ord('0') - d for all nineteen digits. WriteLn(Low(Int64)) printed
    -'..--).0-*(+,))+(0( on aarch64 and correctly everywhere else.

    Unsigned division is right for every OTHER value too, since the operand is
    a magnitude — which is why arm32's sibling loop has said `udiv` ("divides
    the non-negative magnitude") all along. aarch64 was the outlier.
    bug-a-aarch64-writeln-of-low-int64-prints-negated-digit-bytes }
  EmitI32($9AC20804);  { udiv x4, x0, x2 }
  EmitI32($9B028085);  { msub x5, x4, x2, x0 }
  EmitI32($AA0403E0);  { mov x0, x4 }
  EmitI32($9100C0A5);  { add x5, x5, #48 }
  EmitI32($D1000463);  { sub x3, x3, #1 }
  EmitI32($39000065);  { strb w5, [x3] }
  EmitI32($91000421);  { add x1, x1, #1 }
  
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ne loopStart }
  EmitI32($54000001 or (((loopStart - CodeLen) div 4) and $7ffff) shl 5);

  { Save digit start/count; compute padding = width - digits - sign }
  { stp x1, x3, [sp, #-32]! }
  EmitI32($A9BE0FE1);
  { str x9, [sp, #16] }
  EmitI32($F9000BE9);
  
  { Compute padding in x4: x4 = width - x1 - x9 }
  EmitLoadImmA64(4, width);
  EmitI32($CB010084);  { sub x4, x4, x1 }
  EmitI32($CB090084);  { sub x4, x4, x9 }
  EmitI32($F100009F);  { cmp x4, #0 }
  
  jleOff := CodeLen;
  EmitI32($5400000D);  { b.le no_pad }
  
  { Print padding: write(1, SpacesOffset, x4) }
  EnsureSpaces;
  EmitI32($AA0403E2);  { mov x2, x4 (len) }
  EmitLoadDataRefA64(1, SpacesOffset);   { adrp + add }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
  
  { Patch jleOff }
  Patch32(jleOff, $5400000D or (((CodeLen - jleOff) div 4) and $7ffff) shl 5);
  
  { Restore x9 }
  { ldr x9, [sp, #16] }
  EmitI32($F9400BE9);
  EmitI32($F100053F);  { cmp x9, #1 }
  
  jzOff := CodeLen;
  EmitI32($54000001);  { b.ne no_sign }
  
  { Write minus sign: write(1, MINUS_OFFSET, 1) }
  EmitI32($D2800022);  { mov x2, #1 }
  EmitLoadDataRefA64(1, MINUS_OFFSET);   { adrp + add }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
  
  { Patch jzOff }
  Patch32(jzOff, $54000001 or (((CodeLen - jzOff) div 4) and $7ffff) shl 5);
  
  { Write digits: write(1, x3, x1) }
  { ldp x1, x3, [sp], #32 }
  EmitI32($A8C20FE1);
  EmitI32($AA0103E2);  { mov x2, x1 }
  EmitI32($AA0303E1);  { mov x1, x3 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitwriteUIntWA64(width: Integer);
var loopStart, jleOff: Integer;
begin
  EmitI32($D2800001);  { mov x1, #0  (digit count) }
  EmitI32($D2800142);  { mov x2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into w3 }
  EmitI32($18000043);  { ldr w3, [pc+8] }
  EmitI32($14000002);  { b [pc+8] }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($9AC20804);  { udiv x4, x0, x2 }
  EmitI32($9B028085);  { msub x5, x4, x2, x0 }
  EmitI32($AA0403E0);  { mov x0, x4 }
  EmitI32($9100C0A5);  { add x5, x5, #48 }
  EmitI32($D1000463);  { sub x3, x3, #1 }
  EmitI32($39000065);  { strb w5, [x3] }
  EmitI32($91000421);  { add x1, x1, #1 }
  
  EmitI32($F100001F);  { cmp x0, #0 }
  { b.ne loopStart }
  EmitI32($54000001 or (((loopStart - CodeLen) div 4) and $7ffff) shl 5);

  { Save digit start/count; compute padding = width - digits }
  { stp x1, x3, [sp, #-32]! }
  EmitI32($A9BE0FE1);
  
  { Compute padding in x4: x4 = width - x1 }
  EmitLoadImmA64(4, width);
  EmitI32($CB010084);  { sub x4, x4, x1 }
  EmitI32($F100009F);  { cmp x4, #0 }
  
  jleOff := CodeLen;
  EmitI32($5400000D);  { b.le no_pad }
  
  { Print padding: write(1, SpacesOffset, x4) }
  EnsureSpaces;
  EmitI32($AA0403E2);  { mov x2, x4 (len) }
  EmitLoadDataRefA64(1, SpacesOffset);   { adrp + add }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
  
  { Patch jleOff }
  Patch32(jleOff, $5400000D or (((CodeLen - jleOff) div 4) and $7ffff) shl 5);
  
  { Write digits: write(1, x3, x1) }
  { ldp x1, x3, [sp], #32 }
  EmitI32($A8C20FE1);
  EmitI32($AA0103E2);  { mov x2, x1 }
  EmitI32($AA0303E1);  { mov x1, x3 }
  EmitI32($D2800000 + (CurWriteFd shl 5));  { mov x0, #fd }
  EmitI32($D2800808);  { mov x8, #64 }
  EmitSvcA64;  { svc #0 }
end;

procedure EmitLoadImmArm32(rd: Integer; v: Int32);
begin
  if (v >= 0) and (v <= 255) then
    EmitI32($E3A00000 or (rd shl 12) or v)
  else
  begin
    EmitI32($E59F0000 or (rd shl 12));  { ldr rd, [pc] }
    EmitI32($EA000000);                 { b .+8 }
    EmitI32(v);                         { literal }
  end;
end;

procedure EmitwriteSyscallArm32(dataOff, len: Integer);
begin
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E59F1000);  { ldr r1, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitDataRef(dataOff);
  EmitLoadImmArm32(2, len);
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteCharArm32;
begin
  { Load BSS_INTBUF address into r1 }
  EmitI32($E59F1000);  { ldr r1, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF);
  { strb r0, [r1] }
  EmitI32($E5C10000);
  { Make syscall: write(1, r1, 1) }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A02001);  { mov r2, #1 }
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteIntArm32;
var jnsOff, loopStart: Integer;
begin
  { Test if r0 is positive }
  EmitI32($E3500000);  { cmp r0, #0 }
  { bpl positive }
  jnsOff := CodeLen;
  EmitI32($5A000000);
  
  { Negative: print minus, then negate }
  EmitI32($E2600000);  { rsb r0, r0, #0 }
  
  { Save r0 on stack because we need to preserve it during write syscall }
  EmitI32($E92D0001);  { push {r0} }
  EmitwriteSyscallArm32(MINUS_OFFSET, 1);
  EmitI32($E8BD0001);  { pop {r0} }
  
  { Patch the bpl positive jump }
  Patch32(jnsOff, $5A000000 or ((((CodeLen - jnsOff) div 4) - 2) and $00ffffff));
  
  { EmitwriteUIntArm32 logic starts here }
  EmitI32($E3A01000);  { mov r1, #0  (digit count) }
  EmitI32($E3A0200A);  { mov r2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into r3 }
  EmitI32($E59F3000);  { ldr r3, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($E734F210);  { udiv r4, r0, r2 (divides the non-negative magnitude) }
  EmitI32($E0050294);  { mul r5, r4, r2 }
  EmitI32($E0405005);  { sub r5, r0, r5 }
  EmitI32($E1A00004);  { mov r0, r4 }
  EmitI32($E2855030);  { add r5, r5, #48 }
  EmitI32($E2433001);  { sub r3, r3, #1 }
  EmitI32($E5C35000);  { strb r5, [r3] }
  EmitI32($E2811001);  { add r1, r1, #1 }
  
  EmitI32($E3500000);  { cmp r0, #0 }
  { bne loopStart }
  EmitI32($1A000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));
  
  { Write syscall: write(1, r3, r1) }
  EmitI32($E1A02001);  { mov r2, r1 }
  EmitI32($E1A01003);  { mov r1, r3 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteUIntArm32;
var loopStart: Integer;
begin
  EmitI32($E3A01000);  { mov r1, #0  (digit count) }
  EmitI32($E3A0200A);  { mov r2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into r3 }
  EmitI32($E59F3000);  { ldr r3, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($E734F210);  { udiv r4, r0, r2 (unsigned write) }
  EmitI32($E0050294);  { mul r5, r4, r2 }
  EmitI32($E0405005);  { sub r5, r0, r5 }
  EmitI32($E1A00004);  { mov r0, r4 }
  EmitI32($E2855030);  { add r5, r5, #48 }
  EmitI32($E2433001);  { sub r3, r3, #1 }
  EmitI32($E5C35000);  { strb r5, [r3] }
  EmitI32($E2811001);  { add r1, r1, #1 }
  
  EmitI32($E3500000);  { cmp r0, #0 }
  { bne loopStart }
  EmitI32($1A000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));
  
  { Write syscall: write(1, r3, r1) }
  EmitI32($E1A02001);  { mov r2, r1 }
  EmitI32($E1A01003);  { mov r1, r3 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteIntWArm32(width: Integer);
var jnsOff, loopStart, jleOff, jzOff: Integer;
begin
  { Test if r0 is positive }
  EmitI32($E3500000);  { cmp r0, #0 }
  { bpl positive }
  jnsOff := CodeLen;
  EmitI32($5A000000);
  
  { Negative: print minus, then negate }
  EmitI32($E2600000);  { rsb r0, r0, #0 }
  EmitI32($E3A09001);  { mov r9, #1 }
  jzOff := CodeLen;
  EmitI32($EA000000);  { b positive }
  
  { Patch jnsOff }
  Patch32(jnsOff, $5A000000 or ((((CodeLen - jnsOff) div 4) - 2) and $00ffffff));
  EmitI32($E3A09000);  { mov r9, #0 }
  
  { Patch jzOff }
  Patch32(jzOff, $EA000000 or ((((CodeLen - jzOff) div 4) - 2) and $00ffffff));

  { Digit conversion starts here }
  EmitI32($E3A01000);  { mov r1, #0  (digit count) }
  EmitI32($E3A0200A);  { mov r2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into r3 }
  EmitI32($E59F3000);  { ldr r3, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($E734F210);  { udiv r4, r0, r2 (divides the non-negative magnitude) }
  EmitI32($E0050294);  { mul r5, r4, r2 }
  EmitI32($E0405005);  { sub r5, r0, r5 }
  EmitI32($E1A00004);  { mov r0, r4 }
  EmitI32($E2855030);  { add r5, r5, #48 }
  EmitI32($E2433001);  { sub r3, r3, #1 }
  EmitI32($E5C35000);  { strb r5, [r3] }
  EmitI32($E2811001);  { add r1, r1, #1 }
  
  EmitI32($E3500000);  { cmp r0, #0 }
  { bne loopStart }
  EmitI32($1A000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));

  { Save digit start/count and sign flag on stack }
  EmitI32($E92D020A);  { push {r1, r3, r9} }
  
  { Compute padding in r4: r4 = width - r1 - r9 }
  EmitLoadImmArm32(4, width);
  EmitI32($E0444001);  { sub r4, r4, r1 }
  EmitI32($E0444009);  { sub r4, r4, r9 }
  EmitI32($E3540000);  { cmp r4, #0 }
  
  jleOff := CodeLen;
  EmitI32($DA000000);  { ble no_pad }
  
  { Print padding: write(1, SpacesOffset, r4) }
  EnsureSpaces;
  EmitI32($E1A02004);  { mov r2, r4 (len) }
  EmitI32($E59F1000);  { ldr r1, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitDataRef(SpacesOffset);
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
  
  { Patch jleOff }
  Patch32(jleOff, $DA000000 or ((((CodeLen - jleOff) div 4) - 2) and $00ffffff));
  
  { Restore digit start/count and sign flag from stack }
  EmitI32($E8BD020A);  { pop {r1, r3, r9} }
  
  EmitI32($E3590001);  { cmp r9, #1 }
  jzOff := CodeLen;
  EmitI32($1A000000);  { bne no_sign }
  
  { Write minus sign: write(1, MINUS_OFFSET, 1) }
  { Save r1, r3 because write syscall clobbers them }
  EmitI32($E92D000A);  { push {r1, r3} }
  EmitwriteSyscallArm32(MINUS_OFFSET, 1);
  EmitI32($E8BD000A);  { pop {r1, r3} }
  
  { Patch jzOff }
  Patch32(jzOff, $1A000000 or ((((CodeLen - jzOff) div 4) - 2) and $00ffffff));
  
  { Write digits: write(1, r3, r1) }
  EmitI32($E1A02001);  { mov r2, r1 }
  EmitI32($E1A01003);  { mov r1, r3 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteUIntWArm32(width: Integer);
var loopStart, jleOff: Integer;
begin
  EmitI32($E3A01000);  { mov r1, #0  (digit count) }
  EmitI32($E3A0200A);  { mov r2, #10 }
  
  { Load BSS_INTBUF + INTBUF_SIZE into r3 }
  EmitI32($E59F3000);  { ldr r3, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  
  loopStart := CodeLen;
  EmitI32($E734F210);  { udiv r4, r0, r2 (unsigned write) }
  EmitI32($E0050294);  { mul r5, r4, r2 }
  EmitI32($E0405005);  { sub r5, r0, r5 }
  EmitI32($E1A00004);  { mov r0, r4 }
  EmitI32($E2855030);  { add r5, r5, #48 }
  EmitI32($E2433001);  { sub r3, r3, #1 }
  EmitI32($E5C35000);  { strb r5, [r3] }
  EmitI32($E2811001);  { add r1, r1, #1 }
  
  EmitI32($E3500000);  { cmp r0, #0 }
  { bne loopStart }
  EmitI32($1A000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));

  { Save digit start/count on stack }
  EmitI32($E92D000A);  { push {r1, r3} }
  
  { Compute padding in r4: r4 = width - r1 }
  EmitLoadImmArm32(4, width);
  EmitI32($E0444001);  { sub r4, r4, r1 }
  EmitI32($E3540000);  { cmp r4, #0 }
  
  jleOff := CodeLen;
  EmitI32($DA000000);  { ble no_pad }
  
  { Print padding: write(1, SpacesOffset, r4) }
  EnsureSpaces;
  EmitI32($E1A02004);  { mov r2, r4 (len) }
  EmitI32($E59F1000);  { ldr r1, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitDataRef(SpacesOffset);
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
  
  { Patch jleOff }
  Patch32(jleOff, $DA000000 or ((((CodeLen - jleOff) div 4) - 2) and $00ffffff));
  
  { Restore digit start/count from stack }
  EmitI32($E8BD000A);  { pop {r1, r3} }
  
  { Write digits: write(1, r3, r1) }
  EmitI32($E1A02001);  { mov r2, r1 }
  EmitI32($E1A01003);  { mov r1, r3 }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 }
  EmitI32($EF000000);  { svc #0 }
end;

