{ SPDX-License-Identifier: MPL-2.0 }
{ ===== ELF writer ===== }

procedure PatchAddr8(pos: Integer; addr: Int64);
begin
  Code[pos+0] := Byte(addr and $FF);
  Code[pos+1] := Byte((addr shr 8) and $FF);
  Code[pos+2] := Byte((addr shr 16) and $FF);
  Code[pos+3] := Byte((addr shr 24) and $FF);
  if (addr >= 0) and (addr <= 2147483647) then
  begin
    Code[pos+4] := 0;
    Code[pos+5] := 0;
    Code[pos+6] := 0;
    Code[pos+7] := 0;
  end
  else if (addr < 0) and (addr >= -2147483648) then
  begin
    Code[pos+4] := 255;
    Code[pos+5] := 255;
    Code[pos+6] := 255;
    Code[pos+7] := 255;
  end
  else
  begin
    Code[pos+4] := Byte((addr shr 32) and $FF);
    Code[pos+5] := Byte((addr shr 40) and $FF);
    Code[pos+6] := Byte((addr shr 48) and $FF);
    Code[pos+7] := Byte((addr shr 56) and $FF);
  end;
end;

{ ===== the read-only data segment =====
  Data[] is built as ONE buffer and every recorded offset -- a fixup's DataOff,
  a DataPtrFix target, a data-resident global, a GOT slot -- is a position in
  it. The x86-64 executable writer cuts the ranges RoRangeAdd marked out of it
  and loads them through their own PT_LOAD with p_flags R, so a store to any of
  those bytes faults instead of landing. The cut happens HERE, at write time,
  and every consumer of a data offset asks DataRemap for the address, so no
  emitter, backend or frontend learns the split exists.

  Layout, as offsets from dataBase:
    [R  : the read-only pieces, packed from 0]           RoImageLen bytes
    [RW : the rest, from RwFileStart in the FILE]        loaded RwVaShift higher
  The RW pieces sit a page higher in memory than in the file -- the linker's
  usual trick, and the reason the image does not carry a page of zero padding:
  a PT_LOAD needs p_vaddr = p_offset modulo the page, not a page-aligned
  offset. Each piece keeps its offset MODULO RO_RESIDUE, so every alignment an
  emitter asked for relative to Data[0] still holds (the widest is 16, the
  typed-const baker's AlignTo; TypeAlign stops at 8).

  First cut: x86-64 ET_EXEC only, string-literal pool only.
  feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
const
  RO_RESIDUE = 16;

function RoResidueUp(pos, old: Integer): Integer;
begin
  Result := pos + ((((old - pos) mod RO_RESIDUE) + RO_RESIDUE) mod RO_RESIDUE);
end;

procedure RoPieceAddEx(old: Integer; isRo, drop: Boolean);
begin
  if RoPieceCount + 1 >= Length(RoPieceOld) then
  begin
    SetLength(RoPieceOld, 2 * RoPieceCount + 16);
    SetLength(RoPieceNew, 2 * RoPieceCount + 16);
    SetLength(RoPieceIsRo, 2 * RoPieceCount + 16);
    SetLength(RoPieceDrop, 2 * RoPieceCount + 16);
  end;
  RoPieceOld[RoPieceCount] := old;
  RoPieceIsRo[RoPieceCount] := isRo;
  RoPieceDrop[RoPieceCount] := drop;
  Inc(RoPieceCount);
end;

procedure RoPieceAdd(old: Integer; isRo: Boolean);
begin
  RoPieceAddEx(old, isRo, False);
end;

{ The modulus an RW piece [a, e) must keep its offset in, in an ESP object.
  RO_RESIDUE (16) is the safe default: it keeps any alignment an emitter
  asked for relative to Data[0]. But when every byte of the piece belongs to
  a data symbol, or is padding shorter than 16 bytes before the next one,
  each symbol's own alignment divides its old offset, so the largest power of
  two dividing each start (capped at 16) is enough. Without this, a C const
  object moved to .rodata left its residue behind: `counter` after a 28-byte
  `greeting` landed at .data+12 where gcc puts it at 0 (Rainyday
  tests/xtensa/fixed.c checks the address).
  bug-c-xtensa-object-data-puts-a-dead-runtime-string-and-const-arrays-ahead-of-user-data }
function RwPieceModulus(a, e: Integer): Integer;
var k, d, z, m, x, gapFrom: Integer;
    cov: array of Boolean;
    any: Boolean;
begin
  Result := RO_RESIDUE;
  if (DataResvLen = 0) or (e <= a) then Exit;
  SetLength(cov, e - a);
  for x := 0 to e - a - 1 do cov[x] := False;
  m := 1;
  any := False;
  for k := 0 to SymCount - 1 do
    if (Syms[k].Kind = skGlobal) and SymOffIsData(Syms[k].Offset) and (SymAllocSize[k] > 0) then
    begin
      d := SymOffDataPart(Syms[k].Offset);
      if (d < a) or (d >= e) then Continue;
      if d + SymAllocSize[k] > e then Exit;      { straddles the piece end: unknown }
      any := True;
      for x := d to d + SymAllocSize[k] - 1 do cov[x - a] := True;
      { its alignment divides its offset -- and, in C, its size too (sizeof
        is a multiple of alignof), so the smaller bound holds. A C global in
        .data is an initialised one (SymCHasInit); CProgramMode is already
        reset when the object is written. }
      z := 1;
      while (z < RO_RESIDUE) and ((d mod (z * 2)) = 0) and
            (not ((k < Length(SymCHasInit)) and SymCHasInit[k]) or
             ((SymAllocSize[k] mod (z * 2)) = 0)) do z := z * 2;
      if z > m then m := z;
    end;
  if not any then Exit;
  { An uncovered run is alignment padding only if its bytes are zero and it
    is shorter than the alignment of the symbol after it (shorter than 16 at
    the piece's end). Anything else may be an object that is not a symbol --
    a runtime slot -- whose alignment is unknown, so the default stands. }
  gapFrom := -1;
  for x := 0 to e - a do
    if (x < e - a) and (not cov[x]) then
    begin
      if gapFrom < 0 then gapFrom := x;
      if Data[a + x] <> 0 then Exit;
    end
    else if gapFrom >= 0 then
    begin
      if x < e - a then
      begin
        z := 1;
        while (z < RO_RESIDUE) and (((a + x) mod (z * 2)) = 0) do z := z * 2;
        if x - gapFrom >= z then Exit;
      end
      else if x - gapFrom >= RO_RESIDUE then Exit;
      gapFrom := -1;
    end;
  Result := m;
end;

function RoResidueUpM(pos, old, m: Integer): Integer;
begin
  Result := pos + ((((old - pos) mod m) + m) mod m);
end;

{ Decide the split and lay it out. Must run AFTER the last append to Data[]
  (PrepareDynamicData appends) and BEFORE anything resolves a data address. }
procedure RoLayoutPrepare(wanted: Boolean; page: Integer);
var i, cur, pos, len, d, a: Integer;
begin
  RoSplitActive := False;
  RoPieceCount := 0;
  if (not wanted) or NoRoData or ((RoRangeCount = 0) and not DataResvDrop) then Exit;
  cur := 0;
  d := 0;
  { the unreferenced fixed low block: a dropped RW piece, never addressed }
  if DataResvDrop then
  begin
    if (RoRangeCount > 0) and (RoRangeStart[0] < DataResvLen) then
      ErrorNoPos('internal: a read-only range starts inside the fixed low block');
    RoPieceAddEx(0, False, True);
    cur := DataResvLen;
  end;
  for i := 0 to RoRangeCount - 1 do
  begin
    if RoRangeEnd[i] > DataLen then
      ErrorNoPos('internal: a read-only data range runs past DataLen');
    if RoRangeStart[i] > cur then RoPieceAdd(cur, False);
    { the dropped literals inside this range cut it into RO pieces and
      zero-length dropped ones }
    a := RoRangeStart[i];
    while (d < RoDropCount) and (RoDropS[d] < RoRangeEnd[i]) do
    begin
      if (RoDropS[d] < a) or (RoDropE[d] > RoRangeEnd[i]) then
        ErrorNoPos('internal: a dropped string literal is not inside one read-only range');
      if RoDropS[d] > a then RoPieceAdd(a, True);
      RoPieceAddEx(RoDropS[d], True, True);
      a := RoDropE[d];
      Inc(d);
    end;
    if a < RoRangeEnd[i] then RoPieceAdd(a, True);
    cur := RoRangeEnd[i];
  end;
  if d < RoDropCount then
    ErrorNoPos('internal: a dropped string literal lies outside every read-only range');
  if cur < DataLen then RoPieceAdd(cur, False);
  RoPieceOld[RoPieceCount] := DataLen;   { sentinel: the end of the last piece }

  pos := 0;
  for i := 0 to RoPieceCount - 1 do
    if RoPieceDrop[i] then
      RoPieceNew[i] := pos                 { takes no room; never addressed }
    else if RoPieceIsRo[i] then
    begin
      pos := RoResidueUp(pos, RoPieceOld[i]);
      RoPieceNew[i] := pos;
      pos := pos + (RoPieceOld[i + 1] - RoPieceOld[i]);
    end;
  RoImageLen := pos;
  RwVaShift := page;
  RwFileStart := AlignTo(RoImageLen, RO_RESIDUE);
  pos := RwFileStart;
  for i := 0 to RoPieceCount - 1 do
    if (not RoPieceIsRo[i]) and (not RoPieceDrop[i]) then
    begin
      pos := RoResidueUpM(pos, RoPieceOld[i], RwPieceModulus(RoPieceOld[i], RoPieceOld[i + 1]));
      RoPieceNew[i] := pos + RwVaShift;
      len := RoPieceOld[i + 1] - RoPieceOld[i];
      pos := pos + len;
    end;
  RwFileEnd := pos;
  RoSplitActive := True;
end;

function RoPieceOf(o: Integer): Integer;
var lo, hi, mid: Integer;
begin
  lo := 0; hi := RoPieceCount - 1;
  while lo < hi do
  begin
    mid := (lo + hi + 1) div 2;
    if RoPieceOld[mid] <= o then lo := mid else hi := mid - 1;
  end;
  Result := lo;
end;

{ Where the byte at Data[o] is loaded, as an offset from dataBase. Identity
  unless the split is active. o = DataLen is one past the end of the data and
  maps to one past the end of the RW part. Anything else outside Data[] is a
  fixup nobody finished, and remapping it would make a wrong address look
  deliberate -- so say so. }
function DataRemap(o: Integer): Int64;
var k: Integer;
begin
  if not RoSplitActive then begin Result := o; Exit; end;
  if (o < 0) or (o > DataLen) then
    ErrorNoPos('internal: data offset ' + AIntToStr(o) + ' outside the data image');
  if o = DataLen then begin Result := RwFileEnd + RwVaShift; Exit; end;
  k := RoPieceOf(o);
  if RoPieceDrop[k] then
    ErrorNoPos('internal: data offset ' + AIntToStr(o) +
               ' is inside a dropped string literal -- a reference ObjRoDropDeadStrings did not see');
  Result := RoPieceNew[k] + (o - RoPieceOld[k]);
end;

function DataVA(dataBase: Int64; o: Integer): Int64;
begin
  Result := dataBase + DataRemap(o);
end;

{ Where the byte at BSS offset `o` lands once a post-DCE hole is closed, as an
  offset from bssBase. Identity unless a hole was punched -- the BSS twin of
  DataRemap above, and placed beside it so the two cannot drift.

  ONE-SIDED, WHICH IS WHY IT IS FOUR LINES AND DataRemap IS NOT: there is at
  most one hole, so this is a threshold and a subtraction rather than a piece
  table. If a second droppable region ever appears, grow it into RoPieceOf's
  shape instead of adding a second threshold -- two thresholds applied in the
  wrong order is a silent wrong address.

  An offset INSIDE the hole is a live reference to storage that was dropped,
  i.e. the liveness predicate that punched it was wrong. That is a compiler
  bug and not a user error, so it is loud here rather than quietly clamped:
  clamping would resolve the reference to a neighbouring variable and produce
  exactly the plausible-wrong-value failure that is most expensive to chase. }
function BssRemap(o: Integer): Int64;
begin
  if BssDropLen = 0 then begin Result := o; Exit; end;
  if (o >= BssDropOff) and (o < BssDropOff + BssDropLen) then
    ErrorNoPos('internal: BSS offset ' + AIntToStr(o) +
               ' is inside the dropped region [' + AIntToStr(BssDropOff) + ',' +
               AIntToStr(BssDropOff + BssDropLen) + ') -- the drop predicate was wrong');
  if o >= BssDropOff then Result := o - BssDropLen else Result := o;
end;

{ The byte's FILE position relative to the start of the data image. }
function DataFilePos(o: Integer): Integer;
var k: Integer;
begin
  Result := DataRemap(o);
  if RoSplitActive then
  begin
    if o = DataLen then Result := RwFileEnd
    else
    begin
      k := RoPieceOf(o);
      if not RoPieceIsRo[k] then Result := Result - RwVaShift;
    end;
  end;
end;

{ Bytes of data the file carries. }
function DataFileLen: Integer;
begin
  if RoSplitActive then Result := RwFileEnd else Result := DataLen;
end;

{ Where the RW part starts: its file position from the data start, and its VA. }
function DataRwFilePos: Integer;
begin
  if RoSplitActive then Result := RwFileStart else Result := 0;
end;

function DataRwVA(dataBase: Int64): Int64;
begin
  if RoSplitActive then Result := dataBase + RwFileStart + RwVaShift
  else Result := dataBase;
end;

{ Rearrange Data[] into file order. LAST, after every patch into Data[] --
  those are written at old positions (DataPtrFix.DataPos, the RELA table). The
  gaps are alignment filler and are zero. DataLen is NOT changed: it stays the
  count of bytes the program emitted, which is what the ok: line reports. }
procedure RoPermuteData;
var img: array of Byte; i, j, dst, n: Integer;
begin
  if not RoSplitActive then Exit;
  SetLength(img, RwFileEnd + 16);
  for i := 0 to RwFileEnd + 15 do img[i] := 0;
  for i := 0 to RoPieceCount - 1 do
  if not RoPieceDrop[i] then
  begin
    dst := RoPieceNew[i];
    if not RoPieceIsRo[i] then dst := dst - RwVaShift;
    n := RoPieceOld[i + 1] - RoPieceOld[i];
    for j := 0 to n - 1 do img[dst + j] := Data[RoPieceOld[i] + j];
  end;
  Data := img;
  DataCap := Length(img);
end;

procedure DataPutB(v: Byte);
begin
  DataEnsure(1);
  Data[DataLen] := v;
  Inc(DataLen);
end;

procedure DataPutU16(v: Integer);
begin
  DataPutB(Byte(v and $FF));
  DataPutB(Byte((v shr 8) and $FF));
end;

procedure DataPutU32(v: Int64);
begin
  DataPutB(Byte(v and $FF));
  DataPutB(Byte((v shr 8) and $FF));
  DataPutB(Byte((v shr 16) and $FF));
  DataPutB(Byte((v shr 24) and $FF));
end;

procedure DataPutU64(v: Int64);
begin
  DataPutU32(v and $FFFFFFFF);
  if (v >= 0) and (v <= 2147483647) then
    DataPutU32(0)
  else if (v < 0) and (v >= -2147483648) then
    DataPutU32($FFFFFFFF)
  else
    DataPutU32((v shr 32) and $FFFFFFFF);
end;

{ The address in a pointer slot. The blobs of the compiler have slots of eight
  bytes on every target, zeroed when they are laid down; an array or a record
  constant has pointers of the target's own width, with another constant right
  behind the last one, so only that width may be written.
  bug-a-a-constant-array-of-strings-zeroes-the-constant-behind-it }
procedure PatchDataPtr(pos: Integer; v: Int64);
var b: Integer;
begin
  for b := 0 to TARGET_PTR_SIZE - 1 do
    Data[pos + b] := Byte((v shr (8 * b)) and $FF);
end;

procedure PatchDataU64(pos: Integer; v: Int64);
begin
  Data[pos+0] := Byte(v and $FF);
  Data[pos+1] := Byte((v shr 8) and $FF);
  Data[pos+2] := Byte((v shr 16) and $FF);
  Data[pos+3] := Byte((v shr 24) and $FF);
  if (v >= 0) and (v <= 2147483647) then
  begin
    Data[pos+4] := 0;
    Data[pos+5] := 0;
    Data[pos+6] := 0;
    Data[pos+7] := 0;
  end
  else if (v < 0) and (v >= -2147483648) then
  begin
    Data[pos+4] := 255;
    Data[pos+5] := 255;
    Data[pos+6] := 255;
    Data[pos+7] := 255;
  end
  else
  begin
    Data[pos+4] := Byte((v shr 32) and $FF);
    Data[pos+5] := Byte((v shr 40) and $FF);
    Data[pos+6] := Byte((v shr 48) and $FF);
    Data[pos+7] := Byte((v shr 56) and $FF);
  end;
end;

procedure PatchDataI32(pos: Integer; v: Integer);
begin
  Data[pos+0] := Byte(v and $FF);
  Data[pos+1] := Byte((v shr 8) and $FF);
  Data[pos+2] := Byte((v shr 16) and $FF);
  Data[pos+3] := Byte((v shr 24) and $FF);
end;

{ AddDataPtrFix moved to emit.inc (2026-08-25) — next to the other relocation
  recorders, and included early enough that AddMethodFix, its sibling, is
  visible to the frontends that append VMT slots. }

procedure DataPutZ(const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do DataPutB(Ord(s[i]));
  DataPutB(0);
end;

procedure DataPutDyn(tag, value: Int64);
begin
  DataPutU64(tag);
  DataPutU64(value);
end;


{ The LINK symbol for external index `extIdx`: the `external name 'sym'` alias
  when the declaration carried one, else the Pascal identifier. EVERY writer
  that names an undefined symbol must go through here. The dynamic-import paths
  resolved the alias and the three --emit-obj writers did not, which is
  `bug-a-emit-obj-ignores-external-name`; sizing a string table and writing it
  are two separate callers of this, so they cannot drift apart either. }
{ A C asm label's link name for C name nm, or '' (CAsmLbl*, cparser.inc).
  feature-c-asm-labels-rename-the-symbol }
function CAsmLabelOf(const nm: AnsiString): AnsiString;
var k: Integer;
begin
  CAsmLabelOf := '';
  for k := CAsmLblCount - 1 downto 0 do
    if CAsmLblFrom[k] = nm then begin CAsmLabelOf := CAsmLblTo[k]; Exit; end;
end;

function ExternalLinkName(extIdx: Integer): AnsiString;
begin
  if (CAsmLblCount > 0) and (CAsmLabelOf(Procs[ExternalProc[extIdx]].Name) <> '') then
    Result := CAsmLabelOf(Procs[ExternalProc[extIdx]].Name)
  else if ProcExtName[ExternalProc[extIdx]] >= 0 then
    Result := Strs[ProcExtName[ExternalProc[extIdx]]].Text
  else
    Result := Procs[ExternalProc[extIdx]].Name;
end;
{ Which of the program's own definitions the executable's .dynsym exports.
  GNU ld's rule: a definition whose name a DT_NEEDED library mentions in its
  .dynsym, defined or imported. The library then binds to the program's copy
  -- libstdc++.so.6's std::__throw_* calls go to the C++ runtime's
  overrides, and a program-supplied hook a library calls by name is found.
  pxx exported nothing, so the library silently used its own copy: a C
  program defining _ZSt24__throw_out_of_range_fmtPKcz aborted with
  std::out_of_range where gcc's build of it was interposed.

  ONLY THE PROGRAM'S OWN DEFINITIONS. crtl is pxx's libc, compiled into the
  program: exporting its malloc or fwrite would hand libstdc++ (which calls
  glibc's, on glibc's FILE and heap) a different ABI under the same name.
  The Pascal runtime's units likewise (ProcUnitIdx). Static, inline-only and
  hidden/protected definitions never leave their translation unit. x86-64
  only: the libraries are read from this machine's ld.so.cache.
  bug-c-a-dynamic-executable-does-not-export-what-its-shared-libraries-reference }
function ObjSymVisOther(v: Integer; runtime: Boolean): Integer;
{ st_other for a C symbol whose visibility field reads `v`: 1 is an explicit
  visibility("default"), 0 none, which -fvisibility=hidden (CVisHiddenDefault)
  makes hidden for the unit's own definitions, not crtl's. }
begin
  if v = 1 then ObjSymVisOther := 0
  else if (v = 0) and CVisHiddenDefault and (not runtime) then ObjSymVisOther := 2
  else if (v = 0) and CPicMode and runtime then ObjSymVisOther := 2
  else ObjSymVisOther := v;
end;

procedure PlanDynamicExports(const neededLib: array of Integer; neededCount: Integer);
var i, j: Integer; path, nm: AnsiString; want: array of Boolean;
begin
  DynExportCount := 0;
  if TargetArch <> TARGET_X86_64 then Exit;
  SetLength(want, ProcCount);
  for i := 0 to ProcCount - 1 do
    want[i] := (Procs[i].BodyAddr >= 0) and (not ProcExternal[i]) and ProcCdecl[i] and
               (not ProcCStaticLink[i]) and (not CProcInlineOnly(i)) and
               (not ProcObjRuntimeCopy[i]) and (ProcUnitIdx[i] < 0) and
               (ObjSymVisOther(ProcCVis[i], False) = 0) and (Procs[i].Name <> '') and
               (not CaseEqual(Procs[i].Name, 'main'));
  { libraries outer, names inner: ElfSoNamesSymbol keeps ONE file in memory }
  for j := 0 to neededCount - 1 do
  begin
    if not LdCacheNativePathFor(Strs[neededLib[j]].Text, path) then Continue;
    for i := 0 to ProcCount - 1 do
    begin
      if not want[i] then Continue;
      nm := Procs[i].Name;
      if (CAsmLblCount > 0) and (CAsmLabelOf(nm) <> '') then nm := CAsmLabelOf(nm);
      if ElfSoNamesSymbol(path, nm) then
      begin
        want[i] := False;   { once, however many libraries name it }
        if DynExportCount >= Length(DynExportProc) then
          SetLength(DynExportProc, 2 * DynExportCount + 8);
        DynExportProc[DynExportCount] := i;
        Inc(DynExportCount);
      end;
    end;
  end;
end;

{ The same plan made BEFORE dead-code elimination, from the libraries the
  imports name (a weak-only library gets no DT_NEEDED, so it is skipped as
  PrepareDynamicData skips it). DceMarkAll roots every proc it lists: an
  interposer is called by the library, never by the program, so nothing in
  the image reaches it and the pass dropped it (BodyAddr -1 -- measured on
  the std::__throw_out_of_range_fmt case, whose body was gone before the
  writer could export it). The writer's own call then finds the same set,
  since rooted procs keep their bodies. }
{ Does the executable need the dynamic tables (PT_INTERP, PT_DYNAMIC)? An
  import of a function or of a variable (copy relocation) either one. }
function ExeNeedsDynamic: Boolean;
begin
  ExeNeedsDynamic := (ExternalCount > 0) or (CopyRelCount > 0);
end;

function ExeLibcTls: Boolean;
{ Does this executable carry its thread-locals as PT_TLS (EmitTlsVarBase)?
  Only with libc loaded: a static image has nobody to set fs. }
var i: Integer;
begin
  Result := False;
  if (not ExeNeedsDynamic) or (not TlsVarByLibc) then Exit;
  for i := 0 to GlobFixCount - 1 do
    if GlobFixTls[i] = 4 then begin Result := True; Exit; end;
end;

function ExeLibcTlsSpan: Integer;
{ PT_TLS's size, 16-aligned: ld.so ends the first module's block at fs }
begin
  Result := (TlsUserUsed + 15) and (not 15);
end;

procedure PlanDynamicExportsForDce;
var i, j, n, libIdx: Integer; found: Boolean; libs: array of Integer;
begin
  DynExportCount := 0;
  if (not ExeNeedsDynamic) or EmitObjMode or EmitSharedMode then Exit;
  if (TargetArch <> TARGET_X86_64) or (TargetKernel = KERNEL_WINDOWS) then Exit;
  SetLength(libs, ExternalCount);
  n := 0;
  for i := 0 to ExternalCount - 1 do
  begin
    if ProcWeakExternal[ExternalProc[i]] then Continue;
    libIdx := ProcLibrary[ExternalProc[i]];
    if Strs[libIdx].Len = 0 then Continue;   { `external name 'x'` names no library: the symbol comes from whatever is loaded }
    found := False;
    for j := 0 to n - 1 do
      if libs[j] = libIdx then begin found := True; Break; end;
    if not found then begin libs[n] := libIdx; Inc(n); end;
  end;
  PlanDynamicExports(libs, n);
end;

function DynExportName(k: Integer): AnsiString;
begin
  Result := Procs[DynExportProc[k]].Name;
  if (CAsmLblCount > 0) and (CAsmLabelOf(Result) <> '') then
    Result := CAsmLabelOf(Result);
end;

procedure PrepareDynamicData;
var
  i, j, libIdx, relType: Integer;
  found: Boolean;
  nameOff: array[0..MAX_EXTERNAL-1] of Integer;
  expNameOff, copyNameOff: array of Integer;
  nSyms: Integer;
  neededLibStr : array[0..MAX_EXTERNAL-1] of Integer; { distinct Strs[] indices }
  neededLibOff : array[0..MAX_EXTERNAL-1] of Integer; { their dynstr offsets }
  roMark: Integer;
begin
  { FIRST, before any table byte is appended: resolving a synthesised soname
    INTERNS it, and InternStr appends a literal block to Data[]. Called after
    DynamicStrOff it put that block INSIDE .dynstr -- dead bytes the loader
    never read, until the read-only split moved every literal block out of the
    RW image and shortened the table under its own offsets: DT_NEEDED read
    `>` instead of `libc.so.6` (test_synth_soname_survives_redeclaration).
    roMark below makes the next such append loud instead of silent.
    feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
  ResolveSynthImportLibraries;
  roMark := RoRangeCount;
  DynamicInterpOff := DataLen;
  if TargetKernel = KERNEL_OPENBSD then
    DataPutZ('/usr/libexec/ld.so')           { --os=openbsd --rtl-libc }
  else if TargetArch = TARGET_AARCH64 then
    DataPutZ('/lib/ld-linux-aarch64.so.1')
  else
    DataPutZ('/lib64/ld-linux-x86-64.so.2');
  DynamicInterpSize := DataLen - DynamicInterpOff;

  DynamicStrOff := DataLen;
  DataPutB(0);
  { Emit each distinct library soname once (one DT_NEEDED per library, not
    per imported symbol). InternStr dedups library names, so identical
    libraries share a Strs[] index — compare by index. }
  DynamicNeededCount := 0;
  for i := 0 to ExternalCount-1 do
  begin
    { A library reached ONLY by `weakexternal` contributes NO DT_NEEDED, and that
      is the entire point of the directive rather than a detail of it. An
      optional import asks "resolve this IF the program already has the
      library"; emitting DT_NEEDED would LOAD the library in order to answer, so
      the answer would always be yes and the weak binding would buy nothing but
      a dependency. With no DT_NEEDED the symbol is looked up in whatever the
      global scope already holds: present when something else pulled libc in
      (SDL, sqlite), zero when nothing did, zero at static link time.

      The test is per-LIBRARY, not per-symbol: an ordinary `external` naming the
      same library restores DT_NEEDED for every weak sibling of it, which is
      correct -- the dependency was taken for another reason and an optional
      symbol may rely on it.

      THIS LOOP HAS THREE COPIES (64-bit exe, 32-bit exe, --emit-obj) and all
      three carry the skip. They were already three before this change.
      feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
    if ProcWeakExternal[ExternalProc[i]] then Continue;
    libIdx := ProcLibrary[ExternalProc[i]];
    if Strs[libIdx].Len = 0 then Continue;   { `external name 'x'` names no library: the symbol comes from whatever is loaded }
    found := False;
    for j := 0 to DynamicNeededCount-1 do
      if neededLibStr[j] = libIdx then begin found := True; break; end;
    if not found then
    begin
      neededLibStr[DynamicNeededCount] := libIdx;
      neededLibOff[DynamicNeededCount] := DataLen - DynamicStrOff;
      DataPutZ(Strs[libIdx].Text);
      Inc(DynamicNeededCount);
    end;
  end;
  for i := 0 to CopyRelCount - 1 do
  begin
    libIdx := CopyRelLib[i];
    found := False;
    for j := 0 to DynamicNeededCount-1 do
      if neededLibStr[j] = libIdx then begin found := True; break; end;
    if not found then
    begin
      neededLibStr[DynamicNeededCount] := libIdx;
      neededLibOff[DynamicNeededCount] := DataLen - DynamicStrOff;
      DataPutZ(Strs[libIdx].Text);
      Inc(DynamicNeededCount);
    end;
  end;
  { Symbol names (one per imported symbol). An `external 'lib' name 'sym'` clause
    overrides the emitted link symbol (ProcExtName); else the Pascal name. }
  for i := 0 to ExternalCount-1 do
  begin
    nameOff[i] := DataLen - DynamicStrOff;
    DataPutZ(ExternalLinkName(i));
  end;
  PlanDynamicExports(neededLibStr, DynamicNeededCount);
  SetLength(expNameOff, DynExportCount);
  for i := 0 to DynExportCount - 1 do
  begin
    expNameOff[i] := DataLen - DynamicStrOff;
    DataPutZ(DynExportName(i));
  end;
  SetLength(copyNameOff, CopyRelCount);
  for i := 0 to CopyRelCount - 1 do
  begin
    copyNameOff[i] := DataLen - DynamicStrOff;
    DataPutZ(Syms[CopyRelSym[i]].Name);
  end;
  DynamicStrSize := DataLen - DynamicStrOff;
  if RoRangeCount <> roMark then
    ErrorNoPos('internal: a string literal was interned while the dynamic tables were being built');
  while (DataLen mod 8) <> 0 do DataPutB(0);

  DynamicSymOff := DataLen;
  for i := 1 to 24 do DataPutB(0);
  for i := 0 to ExternalCount-1 do
  begin
    DataPutU32(nameOff[i]);
    { $12 = STB_GLOBAL STT_FUNC; $22 = STB_WEAK STT_FUNC for a `weakexternal`.
      The binding is the whole mechanism: a GLOBAL UND the loader cannot resolve
      is a startup `symbol lookup error`, a WEAK UND it cannot resolve leaves
      this symbol's GLOB_DAT slot at zero and the program runs. Measured against
      the real loader on our own ELF before this was built, not assumed.
      feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
    if ProcWeakExternal[ExternalProc[i]] then DataPutB($22) else DataPutB($12);
    DataPutB(0);
    DataPutU16(0);
    DataPutU64(0);
    DataPutU64(0);
  end;
  { the exports follow the imports, so an import's symbol index (its RELA
    r_info below) is unchanged. st_value is the code address, written by
    PatchDynamicExports once the code base is known; st_shndx only has to be
    defined (not SHN_UNDEF) for the loader, which reads st_value. }
  DynExportSymOff := DataLen;
  for i := 0 to DynExportCount - 1 do
  begin
    DataPutU32(expNameOff[i]);
    if ProcCWeakDef[DynExportProc[i]] then DataPutB($22) else DataPutB($12);
    DataPutB(0);
    DataPutU16(1);
    DataPutU64(0);
    DataPutU64(0);
  end;

  { the copy-relocated variables last: GLOBAL OBJECT, defined in the
    program, st_value its .bss address (PatchDynamicExports), st_size the
    library's. bug-c-an-executable-cannot-import-a-variable-from-a-shared-library }
  CopyRelSymOff := DataLen;
  for i := 0 to CopyRelCount - 1 do
  begin
    DataPutU32(copyNameOff[i]);
    if CopyRelTls[i] then
    begin
      { a library's thread-local: GLOBAL TLS, undefined here }
      DataPutB($16);
      DataPutB(0);
      DataPutU16(0);
      DataPutU64(0);
      DataPutU64(0);
    end
    else
    begin
      DataPutB($11);
      DataPutB(0);
      DataPutU16(1);
      DataPutU64(0);
      DataPutU64(CopyRelSize[i]);
    end;
  end;

  { SysV hash: one bucket, every symbol on one chain. The loader walks the
    chain comparing names, so a single bucket is correct for any count. }
  nSyms := ExternalCount + DynExportCount + CopyRelCount;
  DynamicHashOff := DataLen;
  DataPutU32(1); { one hash bucket }
  DataPutU32(nSyms + 1);
  if nSyms > 0 then DataPutU32(1) else DataPutU32(0);
  DataPutU32(0); { null symbol chain }
  for i := 1 to nSyms do
  begin
    if i < nSyms then DataPutU32(i + 1) else DataPutU32(0);
  end;

  { RELA r_info = (sym << 32) | type. GLOB_DAT: x86-64=6, aarch64=1025. }
  if TargetArch = TARGET_AARCH64 then relType := 1025 else relType := 6;
  DynamicRelaOff := DataLen;
  for i := 0 to ExternalCount-1 do
  begin
    DataPutU64(0); { patched to the GOT slot address below }
    DataPutU64(((i + 1) * 4294967296) + relType); { GLOB_DAT }
    DataPutU64(0);
  end;
  CopyRelRelaOff := DataLen;
  for i := 0 to CopyRelCount - 1 do
  begin
    DataPutU64(0); { patched to the variable's address (the TLS slot's) }
    if CopyRelTls[i] then
      DataPutU64((Int64(1 + ExternalCount + DynExportCount + i) * 4294967296) + 18) { R_X86_64_TPOFF64 }
    else
      DataPutU64((Int64(1 + ExternalCount + DynExportCount + i) * 4294967296) + 5); { R_X86_64_COPY }
    DataPutU64(0);
  end;

  DynamicOff := DataLen;
  for i := 0 to DynamicNeededCount-1 do DataPutDyn(1, neededLibOff[i]); { DT_NEEDED }
  DataPutDyn(5, 0);                         { DT_STRTAB }
  DataPutDyn(10, DynamicStrSize);           { DT_STRSZ }
  DataPutDyn(6, 0);                         { DT_SYMTAB }
  DataPutDyn(11, 24);                       { DT_SYMENT }
  DataPutDyn(4, 0);                         { DT_HASH }
  DataPutDyn(7, 0);                         { DT_RELA }
  DataPutDyn(8, (ExternalCount + CopyRelCount) * 24);   { DT_RELASZ }
  DataPutDyn(9, 24);                        { DT_RELAENT }
  DataPutDyn(0, 0);                         { DT_NULL }
  DynamicSize := DataLen - DynamicOff;
end;

{ st_value of each exported definition: its code address; and each copy
  relocation's variable, in .dbss: its st_value and the R_X86_64_COPY's
  r_offset, both its address. }
procedure PatchDynamicExports(codeBase, bssBase: Int64);
var i: Integer; a: Int64;
begin
  for i := 0 to DynExportCount - 1 do
    PatchDataU64(DynExportSymOff + i * 24 + 8, codeBase + Procs[DynExportProc[i]].BodyAddr);
  for i := 0 to CopyRelCount - 1 do
  begin
    a := bssBase + BssRemap(Syms[CopyRelSym[i]].Offset);
    if not CopyRelTls[i] then PatchDataU64(CopyRelSymOff + i * 24 + 8, a);
    PatchDataU64(CopyRelRelaOff + i * 24, a);
  end;
end;

procedure PatchDynamicData(dataBase: Int64);
var i, p: Integer;
begin
  for i := 0 to ExternalCount-1 do
    PatchDataU64(DynamicRelaOff + (i * 24), DataVA(dataBase, ExternalGotOff[i]));
  p := DynamicOff + (DynamicNeededCount * 16);
  PatchDataU64(p + 8, DataVA(dataBase, DynamicStrOff));
  Inc(p, 32);
  PatchDataU64(p + 8, DataVA(dataBase, DynamicSymOff));
  Inc(p, 32);
  PatchDataU64(p + 8, DataVA(dataBase, DynamicHashOff));
  Inc(p, 16);
  PatchDataU64(p + 8, DataVA(dataBase, DynamicRelaOff));
end;

{ ELF32 dynamic-link tables (i386). Mirrors PrepareDynamicData but with 32-bit
  structures: Elf32_Sym=16B, REL (not RELA, 8B) with R_386_GLOB_DAT=6, and
  Elf32_Dyn=8B. The dynamic linker resolves each imported symbol and writes its
  address into the 4-byte GOT slot the call indirects through. Reuses the shared
  Dynamic* globals (only one writer runs per compile); DynamicRelaOff holds the
  REL table offset here. }
procedure PrepareDynamicData32;
var
  i, j, libIdx, relType: Integer;
  found: Boolean;
  nameOff: array[0..MAX_EXTERNAL-1] of Integer;
  neededLibStr : array[0..MAX_EXTERNAL-1] of Integer;
  neededLibOff : array[0..MAX_EXTERNAL-1] of Integer;
  roMark: Integer;
begin
  ResolveSynthImportLibraries;   { first -- it interns; see PrepareDynamicData }
  roMark := RoRangeCount;
  DynamicInterpOff := DataLen;
  if TargetArch = TARGET_ARM32 then
    DataPutZ('/lib/ld-linux.so.3')          { arm EABI (armel) loader }
  else
    DataPutZ('/lib/ld-linux.so.2');         { i386 loader }
  DynamicInterpSize := DataLen - DynamicInterpOff;

  DynamicStrOff := DataLen;
  DataPutB(0);
  DynamicNeededCount := 0;
  for i := 0 to ExternalCount-1 do
  begin
    { Weak-only library: no DT_NEEDED. See the canonical note on the first copy
      of this loop. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
    if ProcWeakExternal[ExternalProc[i]] then Continue;
    libIdx := ProcLibrary[ExternalProc[i]];
    if Strs[libIdx].Len = 0 then Continue;   { `external name 'x'` names no library: the symbol comes from whatever is loaded }
    found := False;
    for j := 0 to DynamicNeededCount-1 do
      if neededLibStr[j] = libIdx then begin found := True; break; end;
    if not found then
    begin
      neededLibStr[DynamicNeededCount] := libIdx;
      neededLibOff[DynamicNeededCount] := DataLen - DynamicStrOff;
      DataPutZ(Strs[libIdx].Text);
      Inc(DynamicNeededCount);
    end;
  end;
  for i := 0 to ExternalCount-1 do
  begin
    nameOff[i] := DataLen - DynamicStrOff;
    DataPutZ(ExternalLinkName(i));
  end;
  DynamicStrSize := DataLen - DynamicStrOff;
  if RoRangeCount <> roMark then
    ErrorNoPos('internal: a string literal was interned while the dynamic tables were being built');
  while (DataLen mod 4) <> 0 do DataPutB(0);

  { dynsym: Elf32_Sym = name(4) value(4) size(4) info(1) other(1) shndx(2). }
  DynamicSymOff := DataLen;
  for i := 1 to 16 do DataPutB(0);              { null symbol }
  for i := 0 to ExternalCount-1 do
  begin
    DataPutU32(nameOff[i]);
    DataPutU32(0);                              { value }
    DataPutU32(0);                              { size }
    { $22 = STB_WEAK for a `weakexternal`, exactly as the 64-bit writer does.
      THIS ARM IS NOT COSMETIC ON i386 AND MISSING IT IS WORSE THAN NOT HAVING
      THE FEATURE: the DT_NEEDED suppression a few dozen lines up already
      applies here, so a weak import left STB_GLOBAL is an unresolvable GLOBAL
      UND with no library to resolve it from -- a guaranteed startup failure on
      a program that works on x86-64. The suppression and the binding are one
      change and must land per-target together.
      feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
    if ProcWeakExternal[ExternalProc[i]] then
      DataPutB($22)                             { STB_WEAK,   STT_FUNC }
    else
      DataPutB($12);                            { STB_GLOBAL, STT_FUNC }
    DataPutB(0);                                { other }
    DataPutU16(0);                              { shndx = SHN_UNDEF }
  end;

  DynamicHashOff := DataLen;
  DataPutU32(1);                                { nbucket }
  DataPutU32(ExternalCount + 1);                { nchain }
  if ExternalCount > 0 then DataPutU32(1) else DataPutU32(0);
  DataPutU32(0);                                { chain[0] }
  for i := 1 to ExternalCount do
  begin
    if i < ExternalCount then DataPutU32(i + 1) else DataPutU32(0);
  end;

  { REL table: Elf32_Rel = offset(4) info(4). info = (sym<<8) | type.
    GLOB_DAT: i386=R_386_GLOB_DAT(6), arm32=R_ARM_GLOB_DAT(21). }
  if TargetArch = TARGET_ARM32 then relType := 21 else relType := 6;
  DynamicRelaOff := DataLen;
  for i := 0 to ExternalCount-1 do
  begin
    DataPutU32(0);                              { patched to the GOT slot VA }
    DataPutU32(((i + 1) * 256) + relType);      { (sym<<8) | GLOB_DAT }
  end;

  { Elf32_Dyn = tag(4) val(4). }
  DynamicOff := DataLen;
  for i := 0 to DynamicNeededCount-1 do
  begin
    DataPutU32(1); DataPutU32(neededLibOff[i]); { DT_NEEDED }
  end;
  DataPutU32(5);  DataPutU32(0);                { DT_STRTAB }
  DataPutU32(10); DataPutU32(DynamicStrSize);   { DT_STRSZ }
  DataPutU32(6);  DataPutU32(0);                { DT_SYMTAB }
  DataPutU32(11); DataPutU32(16);               { DT_SYMENT }
  DataPutU32(4);  DataPutU32(0);                { DT_HASH }
  DataPutU32(17); DataPutU32(0);                { DT_REL }
  DataPutU32(18); DataPutU32(ExternalCount * 8);{ DT_RELSZ }
  DataPutU32(19); DataPutU32(8);                { DT_RELENT }
  DataPutU32(0);  DataPutU32(0);                { DT_NULL }
  DynamicSize := DataLen - DynamicOff;
end;

procedure PatchDynamicData32(dataBase: Int64);
var i, p: Integer;
begin
  for i := 0 to ExternalCount-1 do
    PatchDataI32(DynamicRelaOff + (i * 8), Integer(DataVA(dataBase, ExternalGotOff[i])));
  p := DynamicOff + (DynamicNeededCount * 8);
  PatchDataI32(p + 4, Integer(DataVA(dataBase, DynamicStrOff)));   { DT_STRTAB }
  Inc(p, 16);
  PatchDataI32(p + 4, Integer(DataVA(dataBase, DynamicSymOff)));   { DT_SYMTAB }
  Inc(p, 16);
  PatchDataI32(p + 4, Integer(DataVA(dataBase, DynamicHashOff)));  { DT_HASH }
  Inc(p, 8);
  PatchDataI32(p + 4, Integer(DataVA(dataBase, DynamicRelaOff)));  { DT_REL }
end;

{ aarch64 `adrp xD; add xD, xD, #lo12` at pos (EmitLoadGlobAddrA64): the
  4 KiB page distance from pc into the adrp, the low 12 bits into the add.
  feature-aarch64-kernel-mode-codegen }
procedure PatchA64AdrpAdd(pos: Integer; pc, addr: Int64);
var d, w: Int64;
begin
  d := (addr and not Int64($FFF)) - (pc and not Int64($FFF));
  if (d < -(Int64(1) shl 32)) or (d >= (Int64(1) shl 32)) then
    ErrorNoPos('aarch64: a global is more than 4 GiB from the code that uses it (adrp)');
  d := d div 4096;
  w := $90000000 or (Code[pos] and $1F);
  w := w or ((d and 3) shl 29) or (((d shr 2) and $7FFFF) shl 5);
  Patch32(pos, w);
  w := Int64(Code[pos + 4]) or (Int64(Code[pos + 5]) shl 8) or (Int64(Code[pos + 6]) shl 16) or (Int64(Code[pos + 7]) shl 24);
  w := (w and $FFC003FF) or ((addr and $FFF) shl 10);
  Patch32(pos + 4, w);
end;

{ Point each external indirect call at its resolved GOT slot. x86-64 uses a
  `call qword [abs32]`, so the 32-bit operand is the slot VA. aarch64 builds the
  slot's address into x16 with adrp + add (PatchA64AdrpAdd); the following
  ldr/blr are emitted at codegen time. }
procedure PatchDynCallSites(dataBase, codeVA: Int64);
{ codeVA is the virtual address of Code[0]. Only x86-64 needs it: its external
  call is `call qword ptr [rip+disp32]` through the GOT slot, so the field holds
  a distance rather than the slot's address; aarch64's adrp too. Every other
  target still patches the absolute VA. }
var i: Integer; slotVA: Int64;
begin
  for i := 0 to DynCallCount-1 do
  begin
    slotVA := DataVA(dataBase, ExternalGotOff[DynCallExtIdx[i]]);
    if TargetArch = TARGET_AARCH64 then
    begin
      PatchA64AdrpAdd(DynCallCodePos[i], codeVA + DynCallCodePos[i], slotVA);
    end
    else if TargetArch = TARGET_X86_64 then
      Patch32(DynCallCodePos[i], slotVA - (codeVA + DynCallCodePos[i] + 4))
    else
      Patch32(DynCallCodePos[i], slotVA);
  end;
end;

function IntToHexStr(val: Int64; digits: Integer): AnsiString;
var
  i, temp: Integer;
  ch: Char;
  v: Int64;
begin
  Result := '';
  v := val;
  for i := 1 to digits do
  begin
    temp := v and $F;
    if temp < 10 then
      ch := Chr(Ord('0') + temp)
    else
      ch := Chr(Ord('a') + temp - 10);
    Result := ch + Result;
    v := v shr 4;
  end;
end;

{ Append a short line into the TokChars bounce buffer at pos (clamped to
  STRING_CAP). WriteMapFile used to build the whole map by AnsiString
  concatenation — one `mapContent := mapContent + line` per proc — which is a
  quadratic copy AND drove the allocator's large-block first-fit walk into
  O(n^2): on the 12000-proc token-growth stress test the map writer, not the
  compile, was most of the wall time (bug-a-token-growth-test-is-slow-and-
  times-out; sampled PCs sat in PXXStrConcat/PXXAlloc). Building straight into
  the fixed buffer is a single linear pass. }
procedure MapAppendLine(const s: AnsiString; var pos: Integer);
var k: Integer;
begin
  if not TokCharFits(STRING_CAP) then Exit;
  for k := 1 to Length(s) do
  begin
    if pos >= STRING_CAP then Exit;
    TokChars[pos] := s[k];
    pos := pos + 1;
  end;
end;

procedure WriteMapFile(const outPath: AnsiString; loadBase, codeOffset: Int64);
{ loadBase is a PARAMETER rather than LOAD_ADDR, because writeELF32 loads at
  LOAD_ADDR32 / ESP_LOAD_ADDR32 / the dynamic base, and a map keyed on the
  64-bit constant would be wrong at every line while looking right. }
var
  mapPath: AnsiString;
  f, i, len: Integer;
  addr: Int64;
begin
  mapPath := outPath + '.map';
  len := 0;
  MapAppendLine('# Frankonpiler Map File' + #10, len);
  MapAppendLine('# Executable: ' + outPath + #10, len);
  MapAppendLine('# Base Address: 0x' + IntToHexStr(loadBase, 8) + #10, len);
  MapAppendLine('# Code Offset: 0x' + IntToHexStr(codeOffset, 8) + #10 + #10, len);

  { Entry / _start }
  addr := loadBase + codeOffset;
  MapAppendLine('0x' + IntToHexStr(addr, 16) + ' _start' + #10, len);

  for i := 0 to ProcCount - 1 do
  begin
    if Procs[i].BodyAddr >= 0 then
    begin
      addr := loadBase + codeOffset + Procs[i].BodyAddr;
      MapAppendLine('0x' + IntToHexStr(addr, 16) + ' ' + Procs[i].Name + #10, len);
    end;
  end;
  { The x86-64 literal-to-AnsiString blob, which is no proc and so had no
    line: -O0/-O1 call it once per string-literal conversion, and -O2 hands
    out the static block instead (EmitStaticLitHandle). Naming it lets a
    test count those calls (tools/count_x64_calls_to.py), the only way to see
    that pass stop firing. bug-o-nothing-asserts-that-o2-actually-uses-the-static-literal-handle }
  if (TargetArch = TARGET_X86_64) and (AnsiStrFromLiteralAddr > 0) then
  begin
    addr := loadBase + codeOffset + AnsiStrFromLiteralAddr;
    MapAppendLine('0x' + IntToHexStr(addr, 16) + ' __pxx_blob_ansistr_from_literal' + #10, len);
  end;

  f := OutOpen(mapPath); { O_WRONLY | O_CREAT | O_TRUNC }
  if f >= 0 then
  begin
    AssignPath := mapPath;
    sysfchmod(f, 420); { chmod 644 }
    if len > 0 then
      OutWriteChars(f, TokChars, 0, len);
    sysclose(f);
  end;
end;

{ A section index as st_shndx holds it. From SHN_LORESERVE ($FF00) on the
  field says SHN_XINDEX and .symtab_shndx has the number: written cut to 16
  bits, section 65536 read as 0 and its function was undefined, and later ones
  named some other section. SHN_ABS and SHN_COMMON are passed as -15 and -14,
  since $FFF1 and $FFF2 are real section numbers here. }
function ObjShndx16(shndx: Integer): Integer;
var x: Integer;
begin
  x := 0;
  if shndx >= $FF00 then
  begin
    x := shndx;
    shndx := $FFFF;
  end;
  if ObjXOn then
  begin
    if ObjXCount >= Length(ObjXSec) then SetLength(ObjXSec, ObjXCount * 2 + 1024);
    ObjXSec[ObjXCount] := x;
    Inc(ObjXCount);
  end
  else if x <> 0 then
    ErrorNoPos('this object would have more than 65279 sections, which this target''s ' +
               'writer does not number: leave out --function-sections or split the file');
  ObjShndx16 := shndx and $FFFF;
end;

{$ifdef FPC}
procedure writeU8(var f:File;v:Byte);   begin Blockwrite(f,v,1); end;
procedure writeU16(var f:File;v:Word);
var b:array[0..1]of Byte;
begin b[0]:=v and $FF;b[1]:=(v shr 8)and $FF;Blockwrite(f,b,2);end;
procedure writeU32(var f:File;v:LongWord);
var b:array[0..3]of Byte;
begin b[0]:=v and $FF;b[1]:=(v shr 8)and $FF;b[2]:=(v shr 16)and $FF;b[3]:=(v shr 24)and $FF;Blockwrite(f,b,4);end;
procedure writeU64(var f:File;v:Int64);
begin writeU32(f,LongWord(v and $FFFFFFFF));writeU32(f,LongWord((v shr 32)and $FFFFFFFF));end;
procedure writeStrZ(var f: File; const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do writeU8(f, Ord(s[i]));
  writeU8(f, 0);
end;
procedure writePad(var f: File; n: Integer);
var i: Integer;
begin
  for i := 1 to n do writeU8(f, 0);
end;
procedure writeSym32(var f: File; name, value, size, info, shndx: Integer);
begin
  writeU32(f, name); writeU32(f, value); writeU32(f, size);
  writeU8(f, info); writeU8(f, 0); writeU16(f, ObjShndx16(shndx));
end;
procedure writeRela32(var f: File; offset, symIdx, rtype, addend: Integer);
begin
  writeU32(f, offset); writeU32(f, (symIdx shl 8) or rtype); writeU32(f, addend);
end;
{ An address reference in code: one R_*_32 on a literal word, or on riscv32 a
  lui/addi pair (FixupHiLo/GlobFixHiLo) as R_RISCV_HI20 + R_RISCV_LO12_I. }
procedure writeRelaRef32(var f: File; offset, symIdx, addend: Integer; hiLo, loStore: Boolean);
begin
  if hiLo then
  begin
    writeRela32(f, offset, symIdx, 26, addend);
    if loStore then writeRela32(f, offset + 4, symIdx, 28, addend)   { LO12_S }
    else writeRela32(f, offset + 4, symIdx, 27, addend);            { LO12_I }
  end
  else
    writeRela32(f, offset, symIdx, 1, addend);
end;
{ Elf32_Rel (8 bytes) -- no addend field: the addend lives IN the section bytes
  being relocated. That is not a style choice, it is the i386 psABI: gcc, clang
  and tcc all emit `.rel.text` for -m32, and the SHT_RELA form xtensa and
  riscv32 use is not what an i386 linker expects. So writeELFRel386General
  patches each addend into Code[]/Data[] before writing them.
  feature-a-object-output-for-i386-arm32-and-aarch64 }
procedure writeRel32(var f: File; offset, symIdx, rtype: Integer);
begin
  writeU32(f, offset); writeU32(f, (symIdx shl 8) or rtype);
end;
{ One Elf32_Shdr = writeShdrA (name..size) + writeShdrB (link..entsize).
  Split in two: calls with more than ~6 parameters are miscompiled by the
  self-hosted backend (see bug-many-param-call-corruption). }
procedure writeShdrA(var f: File; name, typ, flags, off, size: Integer);
begin
  writeU32(f, name); writeU32(f, typ); writeU32(f, flags);
  writeU32(f, 0);   { sh_addr = 0 in ET_REL }
  writeU32(f, off); writeU32(f, size);
end;
procedure writeShdrB(var f: File; link, info, alignv, entsize: Integer);
begin
  writeU32(f, link); writeU32(f, info);
  writeU32(f, alignv); writeU32(f, entsize);
end;
{ Elf64_Sym (24 bytes) / Elf64_Rela (24 bytes) / Elf64_Shdr (64 bytes, split
  A/B for the same >6-param reason as writeShdrA/B) for writeELFRelX64. }
procedure writeSym64(var f: File; name: Integer; info, shndx: Integer; value, size: Int64);
begin
  writeU32(f, name); writeU8(f, info); writeU8(f, 0); writeU16(f, ObjShndx16(shndx));
  writeU64(f, value); writeU64(f, size);
end;
{ ...with st_other: a C visibility attribute (ProcCVis/SymCVis).
  bug-c-visibility-attribute-was-ignored }
procedure writeSym64O(var f: File; name: Integer; info, other, shndx: Integer; value, size: Int64);
begin
  writeU32(f, name); writeU8(f, info); writeU8(f, other); writeU16(f, ObjShndx16(shndx));
  writeU64(f, value); writeU64(f, size);
end;
procedure writeRela64(var f: File; offset: Int64; symIdx, rtype: Integer; addend: Int64);
begin
  writeU64(f, offset);
  writeU64(f, (Int64(symIdx) shl 32) or Int64(rtype));
  writeU64(f, addend);
end;
procedure writeShdrA64(var f: File; name, typ: Integer; flags, off, size: Int64);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU64(f, flags); writeU64(f, 0);   { sh_addr = 0 in ET_REL }
  writeU64(f, off); writeU64(f, size);
end;
procedure writeShdrB64(var f: File; link, info: Integer; alignv, entsize: Int64);
begin
  writeU32(f, link); writeU32(f, info);
  writeU64(f, alignv); writeU64(f, entsize);
end;
{ One Elf64_Shdr (64 bytes) for the -g debug sections. All share flags/addr/link/
  info/entsize = 0 and addralign = 1, so only name/type/offset/size vary. }
procedure writeShdr64(var f: File; name, typ: Integer; off, size: Int64);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU64(f, DbgShFlags); writeU64(f, DbgShAddr);
  writeU64(f, off); writeU64(f, size);
  writeU32(f, 0); writeU32(f, 0);     { sh_link, sh_info }
  writeU64(f, DbgShAlign); writeU64(f, 0);  { sh_addralign, sh_entsize }
end;
{ -g section header table: NULL, .text, .data, .bss (allocated — so gdb's
  find_pc_section maps code/data/bss addresses; without .text a subprogram DIE's
  low_pc resolves to no section and gdb segfaults), then the 4 debug sections. }
procedure DbgWriteShdrTable(var f: File; entry, dataBase, bssBase: Int64; codeOffset: Integer; dbgFileBase: Int64);
begin
  writePad(f, 64);   { NULL shdr (index 0) }
  DbgShFlags := 6; DbgShAddr := entry;    DbgShAlign := 16;
  writeShdr64(f, DbgNmText, 1, codeOffset, CodeLen);                  { .text PROGBITS }
  { With the read-only split, .data names the RW part only: the R part sits at
    a different distance from its file bytes, and one section cannot say both. }
  DbgShFlags := 3; DbgShAddr := DataRwVA(dataBase); DbgShAlign := 8;
  writeShdr64(f, DbgNmData, 1, codeOffset + CodeLen + DataRwFilePos,
              DataFileLen - DataRwFilePos);                           { .data PROGBITS }
  DbgShFlags := 3; DbgShAddr := bssBase;  DbgShAlign := 8;
  writeShdr64(f, DbgNmBss, 8, codeOffset + CodeLen + DataFileLen, BSSSize); { .bss NOBITS }
  DbgShFlags := 0; DbgShAddr := 0;        DbgShAlign := 1;
  writeShdr64(f, DbgNmLine,   1, dbgFileBase + DbgLineSecOff,   DbgLineSecSize);
  writeShdr64(f, DbgNmInfo,   1, dbgFileBase + DbgInfoSecOff,   DbgInfoSecSize);
  writeShdr64(f, DbgNmAbbrev, 1, dbgFileBase + DbgAbbrevSecOff, DbgAbbrevSecSize);
  writeShdr64(f, DbgNmFrame,  1, dbgFileBase + DbgFrameSecOff,  DbgFrameSecSize);
  writeShdr64(f, DbgNmShStr,  3, dbgFileBase + DbgShStrSecOff,  DbgShStrSecSize);
end;
{ Elf32_Shdr (40 bytes) for the -g ELF32 targets (i386/arm32). }
procedure writeShdr32(var f: File; name, typ, off, size: Integer);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU32(f, DbgShFlags); writeU32(f, DbgShAddr);
  writeU32(f, off); writeU32(f, size);
  writeU32(f, 0); writeU32(f, 0);     { sh_link, sh_info }
  writeU32(f, DbgShAlign); writeU32(f, 0);  { sh_addralign, sh_entsize }
end;
procedure DbgWriteShdrTable32(var f: File; entry, dataBase, bssBase, codeOffset, dbgFileBase: Integer);
begin
  writePad(f, 40);   { NULL shdr (index 0) }
  DbgShFlags := 6; DbgShAddr := entry;    DbgShAlign := 16;
  writeShdr32(f, DbgNmText, 1, codeOffset, CodeLen);
  { With the read-only split, .data names the RW part only (see the 64-bit copy). }
  DbgShFlags := 3; DbgShAddr := DataRwVA(dataBase); DbgShAlign := 8;
  writeShdr32(f, DbgNmData, 1, codeOffset + CodeLen + DataRwFilePos,
              DataFileLen - DataRwFilePos);
  DbgShFlags := 3; DbgShAddr := bssBase;  DbgShAlign := 8;
  writeShdr32(f, DbgNmBss, 8, codeOffset + CodeLen + DataFileLen, BSSSize);
  DbgShFlags := 0; DbgShAddr := 0;        DbgShAlign := 1;
  writeShdr32(f, DbgNmLine,   1, dbgFileBase + DbgLineSecOff,   DbgLineSecSize);
  writeShdr32(f, DbgNmInfo,   1, dbgFileBase + DbgInfoSecOff,   DbgInfoSecSize);
  writeShdr32(f, DbgNmAbbrev, 1, dbgFileBase + DbgAbbrevSecOff, DbgAbbrevSecSize);
  writeShdr32(f, DbgNmFrame,  1, dbgFileBase + DbgFrameSecOff,  DbgFrameSecSize);
  writeShdr32(f, DbgNmShStr,  3, dbgFileBase + DbgShStrSecOff,  DbgShStrSecSize);
end;
{$else}
procedure writeU8(f: Integer; v: Byte);
begin
  sysbuf[0] := v;
  OutWrite(f, sysbuf, 0, 1);
end;
procedure writeU16(f: Integer; v: Integer);
begin
  sysbuf[0] := v and 255;
  sysbuf[1] := (v shr 8) and 255;
  OutWrite(f, sysbuf, 0, 2);
end;
procedure writeU32(f: Integer; v: Integer);
begin
  sysbuf[0] := v and 255;
  sysbuf[1] := (v shr 8) and 255;
  sysbuf[2] := (v shr 16) and 255;
  sysbuf[3] := (v shr 24) and 255;
  OutWrite(f, sysbuf, 0, 4);
end;
procedure writeU64(f: Integer; v: Int64);
begin
  sysbuf[0] := v and 255;
  sysbuf[1] := (v shr 8) and 255;
  sysbuf[2] := (v shr 16) and 255;
  sysbuf[3] := (v shr 24) and 255;
  { Avoid `v shr 32` for small values: i386 self-host duplicated the low dword. }
  if (v >= 0) and (v <= 2147483647) then
  begin
    sysbuf[4] := 0;
    sysbuf[5] := 0;
    sysbuf[6] := 0;
    sysbuf[7] := 0;
  end
  else if (v < 0) and (v >= -2147483648) then
  begin
    sysbuf[4] := 255;
    sysbuf[5] := 255;
    sysbuf[6] := 255;
    sysbuf[7] := 255;
  end
  else
  begin
    sysbuf[4] := (v shr 32) and 255;
    sysbuf[5] := (v shr 40) and 255;
    sysbuf[6] := (v shr 48) and 255;
    sysbuf[7] := (v shr 56) and 255;
  end;
  OutWrite(f, sysbuf, 0, 8);
end;
procedure writeStrZ(f: Integer; const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do writeU8(f, Ord(s[i]));
  writeU8(f, 0);
end;
procedure writePad(f: Integer; n: Integer);
var i: Integer;
begin
  for i := 1 to n do writeU8(f, 0);
end;
procedure writeSym32(f: Integer; name, value, size, info, shndx: Integer);
begin
  writeU32(f, name); writeU32(f, value); writeU32(f, size);
  writeU8(f, info); writeU8(f, 0); writeU16(f, ObjShndx16(shndx));
end;
procedure writeRela32(f: Integer; offset, symIdx, rtype, addend: Integer);
begin
  writeU32(f, offset); writeU32(f, (symIdx shl 8) or rtype); writeU32(f, addend);
end;
{ See the FPC twin above. }
procedure writeRelaRef32(f: Integer; offset, symIdx, addend: Integer; hiLo, loStore: Boolean);
begin
  if hiLo then
  begin
    writeRela32(f, offset, symIdx, 26, addend);
    if loStore then writeRela32(f, offset + 4, symIdx, 28, addend)   { LO12_S }
    else writeRela32(f, offset + 4, symIdx, 27, addend);            { LO12_I }
  end
  else
    writeRela32(f, offset, symIdx, 1, addend);
end;
{ Elf32_Rel (8 bytes) -- addend in the section bytes; see the FPC twin above. }
procedure writeRel32(f: Integer; offset, symIdx, rtype: Integer);
begin
  writeU32(f, offset); writeU32(f, (symIdx shl 8) or rtype);
end;
{ One Elf32_Shdr = writeShdrA (name..size) + writeShdrB (link..entsize).
  Split in two: calls with more than ~6 parameters are miscompiled by the
  self-hosted backend (see bug-many-param-call-corruption). }
procedure writeShdrA(f: Integer; name, typ, flags, off, size: Integer);
begin
  writeU32(f, name); writeU32(f, typ); writeU32(f, flags);
  writeU32(f, 0);   { sh_addr = 0 in ET_REL }
  writeU32(f, off); writeU32(f, size);
end;
procedure writeShdrB(f: Integer; link, info, alignv, entsize: Integer);
begin
  writeU32(f, link); writeU32(f, info);
  writeU32(f, alignv); writeU32(f, entsize);
end;
{ Elf64_Sym (24 bytes) / Elf64_Rela (24 bytes) / Elf64_Shdr (64 bytes, split
  A/B for the same >6-param reason as writeShdrA/B) for writeELFRelX64. }
procedure writeSym64(f: Integer; name: Integer; info, shndx: Integer; value, size: Int64);
begin
  writeU32(f, name); writeU8(f, info); writeU8(f, 0); writeU16(f, ObjShndx16(shndx));
  writeU64(f, value); writeU64(f, size);
end;
{ ...with st_other: a C visibility attribute (ProcCVis/SymCVis).
  bug-c-visibility-attribute-was-ignored }
procedure writeSym64O(f: Integer; name: Integer; info, other, shndx: Integer; value, size: Int64);
begin
  writeU32(f, name); writeU8(f, info); writeU8(f, other); writeU16(f, ObjShndx16(shndx));
  writeU64(f, value); writeU64(f, size);
end;
procedure writeRela64(f: Integer; offset: Int64; symIdx, rtype: Integer; addend: Int64);
begin
  writeU64(f, offset);
  writeU64(f, (Int64(symIdx) shl 32) or Int64(rtype));
  writeU64(f, addend);
end;
procedure writeShdrA64(f: Integer; name, typ: Integer; flags, off, size: Int64);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU64(f, flags); writeU64(f, 0);   { sh_addr = 0 in ET_REL }
  writeU64(f, off); writeU64(f, size);
end;
procedure writeShdrB64(f: Integer; link, info: Integer; alignv, entsize: Int64);
begin
  writeU32(f, link); writeU32(f, info);
  writeU64(f, alignv); writeU64(f, entsize);
end;
{ One Elf64_Shdr (64 bytes) for the -g debug sections. All share flags/addr/link/
  info/entsize = 0 and addralign = 1, so only name/type/offset/size vary. }
procedure writeShdr64(f: Integer; name, typ: Integer; off, size: Int64);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU64(f, DbgShFlags); writeU64(f, DbgShAddr);
  writeU64(f, off); writeU64(f, size);
  writeU32(f, 0); writeU32(f, 0);     { sh_link, sh_info }
  writeU64(f, DbgShAlign); writeU64(f, 0);  { sh_addralign, sh_entsize }
end;
{ -g section header table: NULL, .text, .data, .bss (allocated — so gdb's
  find_pc_section maps code/data/bss addresses; without .text a subprogram DIE's
  low_pc resolves to no section and gdb segfaults), then the 4 debug sections. }
procedure DbgWriteShdrTable(f: Integer; entry, dataBase, bssBase: Int64; codeOffset: Integer; dbgFileBase: Int64);
var i: Integer;
begin
  for i := 1 to 64 do writeU8(f, 0);   { NULL shdr (index 0) }
  DbgShFlags := 6; DbgShAddr := entry;    DbgShAlign := 16;
  writeShdr64(f, DbgNmText, 1, codeOffset, CodeLen);                  { .text PROGBITS }
  { With the read-only split, .data names the RW part only: the R part sits at
    a different distance from its file bytes, and one section cannot say both. }
  DbgShFlags := 3; DbgShAddr := DataRwVA(dataBase); DbgShAlign := 8;
  writeShdr64(f, DbgNmData, 1, codeOffset + CodeLen + DataRwFilePos,
              DataFileLen - DataRwFilePos);                           { .data PROGBITS }
  DbgShFlags := 3; DbgShAddr := bssBase;  DbgShAlign := 8;
  writeShdr64(f, DbgNmBss, 8, codeOffset + CodeLen + DataFileLen, BSSSize); { .bss NOBITS }
  DbgShFlags := 0; DbgShAddr := 0;        DbgShAlign := 1;
  writeShdr64(f, DbgNmLine,   1, dbgFileBase + DbgLineSecOff,   DbgLineSecSize);
  writeShdr64(f, DbgNmInfo,   1, dbgFileBase + DbgInfoSecOff,   DbgInfoSecSize);
  writeShdr64(f, DbgNmAbbrev, 1, dbgFileBase + DbgAbbrevSecOff, DbgAbbrevSecSize);
  writeShdr64(f, DbgNmFrame,  1, dbgFileBase + DbgFrameSecOff,  DbgFrameSecSize);
  writeShdr64(f, DbgNmShStr,  3, dbgFileBase + DbgShStrSecOff,  DbgShStrSecSize);
end;
{ Elf32_Shdr (40 bytes) for the -g ELF32 targets (i386/arm32). }
procedure writeShdr32(f: Integer; name, typ, off, size: Integer);
begin
  writeU32(f, name); writeU32(f, typ);
  writeU32(f, DbgShFlags); writeU32(f, DbgShAddr);
  writeU32(f, off); writeU32(f, size);
  writeU32(f, 0); writeU32(f, 0);     { sh_link, sh_info }
  writeU32(f, DbgShAlign); writeU32(f, 0);  { sh_addralign, sh_entsize }
end;
procedure DbgWriteShdrTable32(f: Integer; entry, dataBase, bssBase, codeOffset, dbgFileBase: Integer);
var i: Integer;
begin
  for i := 1 to 40 do writeU8(f, 0);   { NULL shdr (index 0) }
  DbgShFlags := 6; DbgShAddr := entry;    DbgShAlign := 16;
  writeShdr32(f, DbgNmText, 1, codeOffset, CodeLen);
  { With the read-only split, .data names the RW part only (see the 64-bit copy). }
  DbgShFlags := 3; DbgShAddr := DataRwVA(dataBase); DbgShAlign := 8;
  writeShdr32(f, DbgNmData, 1, codeOffset + CodeLen + DataRwFilePos,
              DataFileLen - DataRwFilePos);
  DbgShFlags := 3; DbgShAddr := bssBase;  DbgShAlign := 8;
  writeShdr32(f, DbgNmBss, 8, codeOffset + CodeLen + DataFileLen, BSSSize);
  DbgShFlags := 0; DbgShAddr := 0;        DbgShAlign := 1;
  writeShdr32(f, DbgNmLine,   1, dbgFileBase + DbgLineSecOff,   DbgLineSecSize);
  writeShdr32(f, DbgNmInfo,   1, dbgFileBase + DbgInfoSecOff,   DbgInfoSecSize);
  writeShdr32(f, DbgNmAbbrev, 1, dbgFileBase + DbgAbbrevSecOff, DbgAbbrevSecSize);
  writeShdr32(f, DbgNmFrame,  1, dbgFileBase + DbgFrameSecOff,  DbgFrameSecSize);
  writeShdr32(f, DbgNmShStr,  3, dbgFileBase + DbgShStrSecOff,  DbgShStrSecSize);
end;
{$endif}

{ ===== DWARF Tier 1 (-g): .debug_line + minimal CU stub =====================
  PXX is its own linker, so it writes every .debug_* byte itself. Everything
  below builds the section content into the shared DbgBuf byte buffer (no file
  IO, no $ifdef — pure byte math) so both writeELF variants can append it with
  their own primitives. Tier 1 covers x86-64, aarch64, i386 and arm32 -- the set
  DbgArchSupported names below; esp xtensa/riscv32 are excluded (windowed /
  no-frame-pointer ABI, no gdb-over-qemu line path). Corrected 2026-08-30: read
  "x86-64 only for Tier 1". }

{ DbgBuf grows on demand, exactly as Code does through GrowCode -- same doubling,
  same "MAX_ is a ceiling, not an allocation" split. It was a fixed 1 MiB array,
  and the fixed size was not a safety property: `-g -O2` on compiler.pas simply
  exceeded it and died, so the compiler could not be built with debug info at any
  optimisation level above the default. Debug info scales with the program and
  with how much the optimiser has to say about it; a constant chosen once cannot
  track that.
  bug-a-g-with-o2-or-o3-overflows-the-dwarf-buffer-on-compiler-pas }
procedure GrowDbg;
var n: Integer;
begin
  { Name the numbers. The bare 'DWARF buffer overflow (-g)' this replaced said
    nothing about how much was wanted or what the limit was, so establishing that
    the old 1 MiB cap was being missed by 2,339 bytes -- not by an order of
    magnitude -- took a measurement pass instead of a read. }
  if DbgLen >= MAX_DWARF then
    ErrorNoPos('DWARF buffer overflow (-g): emitted ' + AIntToStr(DbgLen) +
          ' bytes of .debug_* content, ceiling MAX_DWARF is ' + AIntToStr(MAX_DWARF) +
          '. Debug info scales with program size; raise MAX_DWARF in defs.inc.');
  if DbgCapacity = 0 then n := 65536 else n := DbgCapacity * 2;
  if n > MAX_DWARF then n := MAX_DWARF;
  SetLength(DbgBuf, n + 16);
  DbgCapacity := n;
end;

procedure DbgPutB(v: Integer);
begin
  if DbgLen >= DbgCapacity then GrowDbg;
  DbgBuf[DbgLen] := v and 255;
  Inc(DbgLen);
end;

procedure DbgPutU16(v: Integer);
begin
  DbgPutB(v and 255); DbgPutB((v shr 8) and 255);
end;

procedure DbgPutU32(v: Integer);
begin
  DbgPutB(v and 255); DbgPutB((v shr 8) and 255);
  DbgPutB((v shr 16) and 255); DbgPutB((v shr 24) and 255);
end;

procedure DbgPutU64(v: Int64);
begin
  DbgPutU32(Integer(v and $FFFFFFFF));
  { Match writeU64's small-value path so we never rely on `v shr 32` for values
    that fit in 32 bits (the i386 self-host duplicated-low-dword landmine). }
  if (v >= 0) and (v <= 2147483647) then DbgPutU32(0)
  else if (v < 0) and (v >= -2147483648) then DbgPutU32(-1)
  else DbgPutU32(Integer((v shr 32) and $FFFFFFFF));
end;

{ A target-width address (4 on i386/arm32, 8 on x86-64/aarch64). }
procedure DbgPutAddr(v: Int64);
begin
  if DbgPtrSize = 8 then DbgPutU64(v) else DbgPutU32(Integer(v and $FFFFFFFF));
end;

{ True for the four targets that get DWARF -g (esp xtensa/riscv32 excluded:
  windowed/no-frame-pointer ABI, no gdb-over-qemu line path). }
function DbgArchSupported: Boolean;
begin
  DbgArchSupported := (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64)
    or (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32);
end;

{ Fill the per-target DWARF parameter globals. }
procedure DbgSetArchParams;
begin
  DbgFrameSavesLR := False; DbgRegLR := 0;
  if TargetArch = TARGET_I386 then
  begin
    DbgPtrSize := 4; DbgRegFrame := 5; DbgRegRA := 8; DbgRegSP := 4;
    DbgPrologAdv1 := 1; DbgPrologAdv2 := 2;       { push ebp; mov ebp,esp }
  end
  else if TargetArch = TARGET_ARM32 then
  begin
    DbgPtrSize := 4; DbgRegFrame := 11; DbgRegRA := 14; DbgRegSP := 13;
    DbgRegLR := 14; DbgFrameSavesLR := True;
    DbgPrologAdv1 := 4; DbgPrologAdv2 := 4;       { push {fp,lr}; mov fp,sp }
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    DbgPtrSize := 8; DbgRegFrame := 29; DbgRegRA := 30; DbgRegSP := 31;
    DbgRegLR := 30; DbgFrameSavesLR := True;
    DbgPrologAdv1 := 4; DbgPrologAdv2 := 4;       { stp x29,x30,[sp,#-16]!; mov x29,sp }
  end
  else
  begin   { x86-64 }
    DbgPtrSize := 8; DbgRegFrame := 6; DbgRegRA := 16; DbgRegSP := 7;
    DbgPrologAdv1 := 1; DbgPrologAdv2 := 3;       { push rbp; mov rbp,rsp }
  end;
end;

{ Overwrite a 4-byte little-endian value already placed in DbgBuf (back-patch). }
procedure DbgPatchU32(pos, v: Integer);
begin
  DbgBuf[pos]   := v and 255;
  DbgBuf[pos+1] := (v shr 8) and 255;
  DbgBuf[pos+2] := (v shr 16) and 255;
  DbgBuf[pos+3] := (v shr 24) and 255;
end;

procedure DbgPutULEB(v: Integer);
var b: Integer;
begin
  repeat
    b := v and $7F;
    v := v shr 7;
    if v <> 0 then b := b or $80;
    DbgPutB(b);
  until v = 0;
end;

procedure DbgPutSLEB(v: Integer);
var b: Integer; more: Boolean;
begin
  more := True;
  while more do
  begin
    b := v and $7F;
    { Arithmetic shift right by 7. Pascal `div` truncates toward zero and `shr`
      is logical, so neither alone gives floor() for negatives — bias first. }
    if v < 0 then v := (v - 127) div 128
    else v := v div 128;
    if ((v = 0) and ((b and $40) = 0)) or ((v = -1) and ((b and $40) <> 0)) then
      more := False
    else
      b := b or $80;
    DbgPutB(b);
  end;
end;

procedure DbgPutStrZ(const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do DbgPutB(Ord(s[i]));
  DbgPutB(0);
end;

{ Overwrite a single byte already in DbgBuf (back-patch a block1 length). }
procedure DbgPatchB(pos, v: Integer);
begin
  DbgBuf[pos] := v and 255;
end;

{ Build a string from a name slice in TokChars (local copy — TokSliceStr in
  rtti_emit.inc is included after this file). }
function DbgTokSlice(off, len: Integer): AnsiString;
var s: AnsiString; i: Integer;
begin
  s := ''; i := 0;
  while i < len do begin AppendChar(s, TokChars[off + i]); Inc(i); end;
  DbgTokSlice := s;
end;

{ Base-type props for a TTypeKind ordinal. Returns True + sets name/enc/size for
  the scalar kinds that map to DW_TAG_base_type; False for record/class/string/
  pointer/etc (handled as structure_type or the pointer cheat). }
function DbgBaseTypeProps(tkOrd: Integer; var nm: AnsiString; var enc, sz: Integer): Boolean;
begin
  DbgBaseTypeProps := True;
  case tkOrd of
    1:  begin nm := 'Integer';    enc := 5; sz := 4; end;  { tyInteger, signed }
    2:  begin nm := 'Boolean';    enc := 2; sz := 1; end;  { boolean }
    3:  begin nm := 'Char';       enc := 8; sz := 1; end;  { unsigned_char }
    7:  begin nm := 'ShortInt';   enc := 5; sz := 1; end;
    8:  begin nm := 'Byte';       enc := 7; sz := 1; end;
    9:  begin nm := 'SmallInt';   enc := 5; sz := 2; end;
    10: begin nm := 'Word';       enc := 7; sz := 2; end;
    11: begin nm := 'LongInt';    enc := 5; sz := 4; end;
    12: begin nm := 'Cardinal';   enc := 7; sz := 4; end;
    13: begin nm := 'Int64';      enc := 5; sz := 8; end;
    14: begin nm := 'QWord';      enc := 7; sz := 8; end;
    15: begin nm := 'NativeInt';  enc := 5; sz := 8; end;
    16: begin nm := 'NativeUInt'; enc := 7; sz := 8; end;
    18: begin nm := 'Single';     enc := 4; sz := 4; end;
    19: begin nm := 'Double';     enc := 4; sz := 8; end;
    20: begin nm := 'Extended';   enc := 4; sz := 10; end;
  else
    DbgBaseTypeProps := False;
  end;
end;

{ Human label for a type, used for the pointer-cheat name and array-of-<T>. }
function DbgTypeDisplayName(tkOrd, recId: Integer): AnsiString;
var nm: AnsiString; enc, sz: Integer;
begin
  if DbgBaseTypeProps(tkOrd, nm, enc, sz) then begin DbgTypeDisplayName := nm; Exit; end;
  case tkOrd of
    4, 23, 25, 26: DbgTypeDisplayName := 'string';
    17: DbgTypeDisplayName := 'Pointer';
    21: DbgTypeDisplayName := 'set';
    22: DbgTypeDisplayName := 'Variant';
    5, 6:  { record / class: use the declared type name if known }
      if (recId >= REC_UCLASS_BASE) and ((recId - REC_UCLASS_BASE) < UClsCount) then
        DbgTypeDisplayName := DbgTokSlice(UClsNOff[recId - REC_UCLASS_BASE], UClsNLen[recId - REC_UCLASS_BASE])
      else if tkOrd = 6 then DbgTypeDisplayName := 'object'
      else DbgTypeDisplayName := 'record';
  else
    DbgTypeDisplayName := 'unknown';
  end;
end;

function DbgTypeLookup(cat, recId, aux: Integer): Integer;
var i: Integer;
begin
  for i := 0 to DbgTypeCount - 1 do
    if (DbgTypeCat[i] = cat) and (DbgTypeRecId[i] = recId) and (DbgTypeAux[i] = aux) then
    begin DbgTypeLookup := DbgTypeOff[i]; Exit; end;
  DbgTypeLookup := -1;
end;

procedure DbgTypeRegister(cat, recId, aux, off: Integer);
begin
  if DbgTypeCount >= MAX_DBG_TYPES then Exit;
  DbgTypeCat[DbgTypeCount] := cat;
  DbgTypeRecId[DbgTypeCount] := recId;
  DbgTypeAux[DbgTypeCount] := aux;
  DbgTypeOff[DbgTypeCount] := off;
  Inc(DbgTypeCount);
end;

function DbgEnsureType(tkOrd, recId, isArr, arrLen, elemTkOrd, elemRec: Integer): Integer; forward;

{ Shared anonymous "pointer to void" DIE — the base every cheat typedef wraps. }
function DbgEnsureVoidPtr: Integer;
var off: Integer;
begin
  off := DbgTypeLookup(9000, 0, 0);
  if off >= 0 then begin DbgEnsureVoidPtr := off; Exit; end;
  off := DbgLen - DbgInfoSecOff;
  DbgTypeRegister(9000, 0, 0, off);
  DbgPutULEB(12); DbgPutB(DbgPtrSize);   { anonymous pointer_type, target ptr width }
  DbgEnsureVoidPtr := off;
end;

function DbgEnsureScalar(tkOrd, recId: Integer): Integer; forward;

{ Shared `^Char` DIE. A managed string HANDLE points straight at the character
  data and PXXStrFromLit NUL-terminates it (the length and refcount live BELOW
  the handle), so "pointer to char" is not a cheat here — it is the literal
  truth, and it is what makes gdb print

      $1 = 0x7fffe7e00018 "point"

  instead of the bare pointer a void* typedef produced. Strings are everywhere
  in this codebase, so this one DIE is most of the practical difference between
  a usable and an unusable `print`. }
function DbgEnsureCharPtr: Integer;
var off, chOff: Integer;
begin
  off := DbgTypeLookup(9001, 0, 0);
  if off >= 0 then begin DbgEnsureCharPtr := off; Exit; end;
  chOff := DbgEnsureScalar(3, 0);          { Char base_type }
  off := DbgLen - DbgInfoSecOff;
  DbgTypeRegister(9001, 0, 0, off);
  DbgPutULEB(13); DbgPutB(DbgPtrSize); DbgPutU32(chOff);   { pointer_type -> Char }
  DbgEnsureCharPtr := off;
end;

{ TRUE for the kinds whose runtime value is a managed-string handle. }
function DbgIsStringKind(tkOrd: Integer): Boolean;
begin
  DbgIsStringKind := (tkOrd = 4) or (tkOrd = 23) or (tkOrd = 25) or (tkOrd = 26);
end;

{ A runtime-layout type that gets a labeled typedef over the void pointer, so gdb
  shows the Pascal name (`string`, `array of Integer`, …) instead of `void *`,
  while `x/s` / handle inspection still work. }
function DbgEmitNamedCheat(const nm: AnsiString): Integer;
var vp, off: Integer;
begin
  vp := DbgEnsureVoidPtr;
  off := DbgLen - DbgInfoSecOff;
  DbgPutULEB(11); DbgPutStrZ(nm); DbgPutU32(vp);   { typedef nm -> void* }
  DbgEmitNamedCheat := off;
end;

{ Emit a DW_TAG_base_type / pointer-cheat / structure_type for a non-array type,
  returning its .debug_info offset (cached). Records emit their members from the
  existing UFld* tables (no field metadata rebuild); class/string/pointer/variant
  degrade to a named typedef over a void pointer. }
function DbgEnsureScalar(tkOrd, recId: Integer): Integer;
var off, i, ci, fb, fc, memOff, fldTk, fldRec, fldArr, fldArrLen, fldDyn: Integer;
    nm: AnsiString; enc, sz: Integer;
begin
  off := DbgTypeLookup(tkOrd, recId, 0);
  if off >= 0 then begin DbgEnsureScalar := off; Exit; end;

  if DbgBaseTypeProps(tkOrd, nm, enc, sz) then
  begin
    off := DbgLen - DbgInfoSecOff;
    DbgTypeRegister(tkOrd, recId, 0, off);
    DbgPutULEB(5); DbgPutStrZ(nm); DbgPutB(enc); DbgPutB(sz);
    DbgEnsureScalar := off; Exit;
  end;

  { A record is a structure_type by value; a CLASS variable holds a POINTER to
    the same structure, so it gets the identical body wrapped in a pointer DIE.
    Without the class case every object was a typedef over void*, and gdb
    answered `Type void is not a structure or union type` to `print n.name` —
    which is most of what you want a debugger for in a NilPy program. }
  if ((tkOrd = 5) or (tkOrd = 6)) and (recId >= REC_UCLASS_BASE) and
     ((recId - REC_UCLASS_BASE) < UClsCount)
     and not UClsIsInterface[recId - REC_UCLASS_BASE] then
  begin
    if tkOrd = 6 then
    begin
      { The pointer DIE is emitted and REGISTERED FIRST, with its target ref4
        left blank and patched once the body exists. A type graph may be
        CYCLIC — `TB = class;` forward, TA holding a TB, TB holding a TA, which
        is what the forward declaration exists to allow — and registering only
        after the body was walked meant the walk re-entered itself and ran the
        compiler's stack out. The pointer is where the cycle is legal, so it is
        where it must be cut. }
      off := DbgLen - DbgInfoSecOff;
      DbgTypeRegister(tkOrd, recId, 0, off);
      DbgPutULEB(13); DbgPutB(DbgPtrSize);
      i := DbgLen; DbgPutU32(0);                  { target ref4 — patched below }
      DbgPatchU32(i, DbgEnsureScalar(5, recId));
      DbgEnsureScalar := off; Exit;
    end;
    { Second cut, for a cycle that reaches a struct BODY while that same body is
      still being emitted (a by-value shape a pointer never breaks). The DIE
      cannot nest inside itself, so the inner reference degrades to the named
      void* cheat rather than recursing. }
    if DbgTypeLookup(9500, recId, 0) >= 0 then
    begin
      DbgEnsureScalar := DbgEmitNamedCheat(DbgTypeDisplayName(tkOrd, recId));
      Exit;
    end;
    DbgTypeRegister(9500, recId, 0, 0);
    ci := recId - REC_UCLASS_BASE;
    fb := UClsFBase[ci]; fc := UClsFCount[ci];
    for i := 0 to fc - 1 do
    begin
      fldTk := UFldTk[fb + i]; fldRec := UFldRec_[fb + i];
      fldArr := 0; if UFldIsArray[fb + i] then fldArr := 1;
      fldArrLen := UFldArrLen[fb + i]; fldDyn := UFldDynDepth[fb + i];
      if fldDyn > 0 then DbgEnsureType(fldTk, fldRec, 1, -1, fldTk, fldRec)
      else if fldArr <> 0 then DbgEnsureType(fldTk, fldRec, 1, fldArrLen, fldTk, fldRec)
      else DbgEnsureScalar(fldTk, fldRec);
    end;
    off := DbgLen - DbgInfoSecOff;
    DbgTypeRegister(tkOrd, recId, 0, off);
    DbgPutULEB(7);                                  { structure_type }
    DbgPutStrZ(DbgTokSlice(UClsNOff[ci], UClsNLen[ci]));
    DbgPutU16(RecSize(recId));                      { byte_size }
    for i := 0 to fc - 1 do
    begin
      fldTk := UFldTk[fb + i]; fldRec := UFldRec_[fb + i];
      fldArr := 0; if UFldIsArray[fb + i] then fldArr := 1;
      fldArrLen := UFldArrLen[fb + i]; fldDyn := UFldDynDepth[fb + i];
      if fldDyn > 0 then memOff := DbgEnsureType(fldTk, fldRec, 1, -1, fldTk, fldRec)
      else if fldArr <> 0 then memOff := DbgEnsureType(fldTk, fldRec, 1, fldArrLen, fldTk, fldRec)
      else memOff := DbgEnsureScalar(fldTk, fldRec);
      DbgPutULEB(8);                                { member }
      DbgPutStrZ(DbgTokSlice(UFldNOff[fb + i], UFldNLen[fb + i]));
      DbgPutU32(memOff);                            { ref4 type }
      DbgPutU16(UFldOff_[fb + i]);                  { data_member_location }
    end;
    DbgPutB(0);                                     { end members }
    DbgEnsureScalar := off; Exit;
  end;

  { A VARIANT is a real two-word record {VType, Payload} — the layout pylib's
    TPyVarRec declares and every NilPy value rides in. As a void* typedef gdb
    printed the TAG as a pointer (`$1 = 0x6` for a variant holding a string),
    which is worse than useless: it looks like an address. Emitted as a
    structure_type it reads as {VType = 6, Payload = 0x7fff...}, and the tag
    tells you how to read the payload (see devdocs/dev/debug-heap.md and
    pylib's PyVarSlot* for the tag values). }
  if tkOrd = 22 then
  begin
    i := DbgEnsureScalar(13, 0);                 { Int64 members }
    off := DbgLen - DbgInfoSecOff;
    DbgTypeRegister(tkOrd, recId, 0, off);
    DbgPutULEB(7);                               { structure_type }
    DbgPutStrZ('Variant');
    DbgPutU16(2 * DbgPtrSize);
    DbgPutULEB(8); DbgPutStrZ('VType');   DbgPutU32(i); DbgPutU16(0);
    DbgPutULEB(8); DbgPutStrZ('Payload'); DbgPutU32(i); DbgPutU16(DbgPtrSize);
    DbgPutB(0);
    DbgEnsureScalar := off; Exit;
  end;

  { A managed string is a real ^Char (see DbgEnsureCharPtr), so it gets a
    typedef over THAT rather than over void* — gdb then prints the text. }
  if DbgIsStringKind(tkOrd) then
  begin
    i := DbgEnsureCharPtr;
    off := DbgLen - DbgInfoSecOff;
    DbgTypeRegister(tkOrd, recId, 0, off);
    DbgPutULEB(11); DbgPutStrZ(DbgTypeDisplayName(tkOrd, recId)); DbgPutU32(i);
    DbgEnsureScalar := off; Exit;
  end;

  { Everything else with runtime/heap layout → named typedef over a void pointer. }
  off := DbgEmitNamedCheat(DbgTypeDisplayName(tkOrd, recId));
  DbgTypeRegister(tkOrd, recId, 0, off);
  DbgEnsureScalar := off;
end;

function DbgEnsureType(tkOrd, recId, isArr, arrLen, elemTkOrd, elemRec: Integer): Integer;
var off, elemOff, cat, aux: Integer;
begin
  if (isArr <> 0) and (arrLen >= 0) then
  begin
    cat := 2000; aux := arrLen * 64 + elemTkOrd;
    off := DbgTypeLookup(cat, elemRec, aux);
    if off >= 0 then begin DbgEnsureType := off; Exit; end;
    elemOff := DbgEnsureScalar(elemTkOrd, elemRec);
    off := DbgLen - DbgInfoSecOff;
    DbgTypeRegister(cat, elemRec, aux, off);
    DbgPutULEB(9);                 { array_type }
    DbgPutU32(elemOff);           { ref4 DW_AT_type }
    DbgPutULEB(10);               { subrange_type }
    if arrLen > 0 then DbgPutU16(arrLen - 1) else DbgPutU16(0);  { upper_bound }
    DbgPutB(0);                   { end children }
    DbgEnsureType := off; Exit;
  end;
  if isArr <> 0 then
  begin
    { dynamic array → pointer-cheat "array of <elem>" }
    cat := 3000; aux := elemTkOrd;
    off := DbgTypeLookup(cat, elemRec, aux);
    if off >= 0 then begin DbgEnsureType := off; Exit; end;
    off := DbgEmitNamedCheat('array of ' + DbgTypeDisplayName(elemTkOrd, elemRec));
    DbgTypeRegister(cat, elemRec, aux, off);
    DbgEnsureType := off; Exit;
  end;
  DbgEnsureType := DbgEnsureScalar(tkOrd, recId);
end;

{ The type offset for one DbgVar entry. }
function DbgVarTypeOff(vi: Integer): Integer;
var isArr: Integer;
begin
  isArr := 0; if DbgVarIsArray[vi] then isArr := 1;
  DbgVarTypeOff := DbgEnsureType(DbgVarTk[vi], DbgVarRec[vi], isArr,
                                 DbgVarArrLen[vi], DbgVarElemTk[vi], DbgVarElemRec[vi]);
end;

{ Pass 1 of .debug_info children: emit every type DIE referenced by a captured
  var, so the param/var DIEs that follow can ref4 backward. }
procedure DbgEmitTypeDIEs;
var i: Integer;
begin
  DbgTypeCount := 0;
  for i := 0 to DbgVarCount - 1 do DbgVarTypeOff(i);
end;

{ Emit a formal_parameter / variable DIE (location: globals = DW_OP_addr abs;
  locals/params = DW_OP_fbreg off, +DW_OP_deref for by-ref). }
procedure DbgEmitOneVar(vi: Integer);
var typeOff, lenPos: Integer;
begin
  typeOff := DbgVarTypeOff(vi);   { cached }
  if DbgVarIsParam[vi] then DbgPutULEB(3) else DbgPutULEB(4);
  DbgPutStrZ(DbgVarName[vi]);
  DbgPutU32(typeOff);             { ref4 DW_AT_type }
  { DW_AT_location, block1 }
  lenPos := DbgLen; DbgPutB(0);   { length placeholder }
  if DbgVarIsGlobal[vi] then
  begin
    DbgPutB($03);                 { DW_OP_addr }
    if SymOffIsData(DbgVarOff[vi]) then
      DbgPutAddr(DbgDataBase + DataRemap(SymOffDataPart(DbgVarOff[vi])))
    else
      DbgPutAddr(DbgBssBase + DbgVarOff[vi]);
  end
  else
  begin
    DbgPutB($91);                 { DW_OP_fbreg }
    DbgPutSLEB(DbgVarOff[vi]);
    if DbgVarIsRef[vi] then DbgPutB($06);  { DW_OP_deref (by-ref param) }
  end;
  DbgPatchB(lenPos, DbgLen - (lenPos + 1));
end;

{ Pass 2: one DW_TAG_subprogram per main-file proc + the program body, each with
  its captured params/locals (globals hang under the main-body subprogram). }
procedure DbgEmitSubprograms(entry: Int64);
var p, i, lenPos: Integer;
begin
  for p := 0 to ProcCount - 1 do
  begin
    if ProcDbgMain[p] and (Procs[p].BodyAddr >= 0) and (not ProcExternal[p]) then
    begin
      DbgPutULEB(2);                              { subprogram }
      DbgPutStrZ(Procs[p].Name);
      DbgPutAddr(entry + Procs[p].BodyAddr);      { low_pc }
      DbgPutAddr(entry + ProcBodyEnd[p]);         { high_pc (absolute) }
      DbgPutB(1); DbgPutB($50 + DbgRegFrame);     { frame_base = DW_OP_reg<frame> }
      for i := 0 to DbgVarCount - 1 do
        if DbgVarProc[i] = p then DbgEmitOneVar(i);
      DbgPutB(0);                                 { end subprogram children }
    end;
  end;
  { Program body as a subprogram named after the program; its vars are globals. }
  if DbgMainBodyEnd > DbgMainBodyStart then
  begin
    DbgPutULEB(2);
    if DbgProgName <> '' then DbgPutStrZ(DbgProgName) else DbgPutStrZ('main');
    DbgPutAddr(entry + DbgMainBodyStart);
    DbgPutAddr(entry + DbgMainBodyEnd);
    DbgPutB(1); DbgPutB($50 + DbgRegFrame);
    DbgPutB(0);   { no children: program globals are CU-level (DbgEmitGlobals) }
  end;
end;

{ Program globals as CU-level variable DIEs (siblings of the subprograms), so gdb
  treats them as true globals visible from every frame — not locals of `main`. }
procedure DbgEmitGlobals;
var i: Integer;
begin
  for i := 0 to DbgVarCount - 1 do
    if DbgVarProc[i] = -1 then DbgEmitOneVar(i);
end;

{ Pad the in-progress .debug_frame entry with DW_CFA_nop to the next pointer-size
  boundary (relative to the section start), as CIE/FDE require. }
procedure DbgFramePad;
begin
  while ((DbgLen - DbgFrameSecOff) mod DbgPtrSize) <> 0 do DbgPutB(0);
end;

{ .debug_frame: one CIE (standard frame-pointer frame for the target) + one FDE
  per main-file proc, plus a program-body FDE with the return address marked
  undefined so the unwinder terminates cleanly (no junk outermost frame).
  Absolute addresses; all regs/offsets come from DbgSetArchParams. }
procedure DbgEmitFrame(entry: Int64);
var lenPos, p: Integer;
begin
  DbgFrameSecOff := DbgLen;
  { ---- CIE ---- }
  lenPos := DbgLen; DbgPutU32(0);
  DbgPutU32(-1);                 { CIE_id = 0xFFFFFFFF (.debug_frame) }
  DbgPutB(1);                    { version }
  DbgPutB(0);                    { augmentation = "" }
  DbgPutULEB(1);                 { code_alignment_factor }
  DbgPutSLEB(-DbgPtrSize);       { data_alignment_factor }
  DbgPutB(DbgRegRA);             { return_address_register }
  DbgPutB($0c); DbgPutULEB(DbgRegSP); DbgPutULEB(DbgPtrSize);  { def_cfa sp, ptr }
  DbgPutB($80 + DbgRegRA); DbgPutULEB(1);                       { offset RA at cfa-ptr }
  DbgFramePad;
  DbgPatchU32(lenPos, DbgLen - (lenPos + 4));

  { ---- one FDE per main-file proc (standard frame-pointer prologue) ---- }
  for p := 0 to ProcCount - 1 do
    if ProcDbgMain[p] and (Procs[p].BodyAddr >= 0) and (not ProcExternal[p]) then
    begin
      lenPos := DbgLen; DbgPutU32(0);
      DbgPutU32(0);                                   { CIE_pointer }
      DbgPutAddr(entry + Procs[p].BodyAddr);          { initial_location }
      DbgPutAddr(ProcBodyEnd[p] - Procs[p].BodyAddr); { address_range }
      DbgPutB($40 + DbgPrologAdv1);                   { advance_loc (frame-setup store) }
      DbgPutB($0e); DbgPutULEB(2 * DbgPtrSize);       { def_cfa_offset }
      DbgPutB($80 + DbgRegFrame); DbgPutULEB(2);      { offset frame-reg at cfa-2*ptr }
      if DbgFrameSavesLR then begin DbgPutB($80 + DbgRegLR); DbgPutULEB(1); end; { offset LR at cfa-ptr }
      DbgPutB($40 + DbgPrologAdv2);                   { advance_loc (mov fp,sp) }
      DbgPutB($0d); DbgPutULEB(DbgRegFrame);          { def_cfa_register frame-reg }
      DbgFramePad;
      DbgPatchU32(lenPos, DbgLen - (lenPos + 4));
    end;

  { ---- program body FDE: RA undefined → unwinder stops here ---- }
  if DbgMainBodyEnd > DbgMainBodyStart then
  begin
    lenPos := DbgLen; DbgPutU32(0);
    DbgPutU32(0);
    DbgPutAddr(entry + DbgMainBodyStart);
    DbgPutAddr(DbgMainBodyEnd - DbgMainBodyStart);
    DbgPutB($07); DbgPutULEB(DbgRegRA);             { DW_CFA_undefined RA }
    DbgFramePad;
    DbgPatchU32(lenPos, DbgLen - (lenPos + 4));
  end;
  DbgFrameSecSize := DbgLen - DbgFrameSecOff;
end;

{ Build all .debug_* section bytes into DbgBuf. entry = runtime VA of code start
  (LOAD_ADDR+codeOffset); codeBytes = CodeLen. DWARF version 3, DWARF32. }
procedure BuildDwarfSections(entry: Int64; codeBytes: Integer);
var i, lenPos, hdrPos, progStart, curLine, curAddr, dLine, dAddr, curFile: Integer;
    j, sortAddr, sortLine, sortFile: Integer;
    sortProl: Boolean;
    nm: AnsiString;
begin
  DbgSetArchParams;
  DbgLen := 0;
  nm := DbgSrcName;
  if nm = '' then nm := 'source.pas';

  { ---- .debug_line ---- }
  DbgLineSecOff := DbgLen;
  lenPos := DbgLen; DbgPutU32(0);   { unit_length — patched }
  DbgPutU16(3);                     { version = DWARF 3 }
  hdrPos := DbgLen; DbgPutU32(0);   { header_length — patched }
  DbgPutB(1);                       { minimum_instruction_length }
  DbgPutB(1);                       { default_is_stmt }
  DbgPutB(256 - 5);                 { line_base = -5 (as unsigned byte) }
  DbgPutB(14);                      { line_range }
  DbgPutB(13);                      { opcode_base }
  { standard_opcode_lengths for opcodes 1..12 }
  DbgPutB(0); DbgPutB(1); DbgPutB(1); DbgPutB(1); DbgPutB(1); DbgPutB(0);
  DbgPutB(0); DbgPutB(0); DbgPutB(1); DbgPutB(0); DbgPutB(0); DbgPutB(1);
  { include_directories: none → just the terminating NUL }
  DbgPutB(0);
  { file_names: the main file is entry 1, then every source registered with
    DbgMarkTokFile (imported `.py` modules, C headers). DWARF numbers these from 1, which
    is why DbgFileOfTok returns i+2 for registered range i. }
  DbgPutStrZ(nm); DbgPutULEB(0); DbgPutULEB(0); DbgPutULEB(0);
  for i := 0 to DbgFileCount - 1 do
  begin
    DbgPutStrZ(DbgFileName[i]); DbgPutULEB(0); DbgPutULEB(0); DbgPutULEB(0);
  end;
  DbgPutB(0);
  { header_length = distance from the byte after header_length to here }
  progStart := DbgLen;
  DbgPatchU32(hdrPos, progStart - (hdrPos + 4));

  { The rows arrive in EMISSION order, which is not address order: codegen places
    out-of-line chunks (and a proc's first-row backfill) away from the main flow,
    so ~104 rows in the compiler's own -g build sit below their predecessor.
    DW_LNS_advance_pc's operand is an UNSIGNED LEB128, so a negative delta was
    emitted as its 32-bit two's complement and the consumer's address register
    carried into bit 32 — permanently. 34% of the rows described addresses that
    do not exist, which is why `info line` on anything in the top fifth of the
    binary answered "no line number information" or named a wrong file.

    Sorting by address is what DWARF wants (a line program maps address -> line,
    so address order IS the correct order) and costs nothing here: the rows are
    already sorted apart from those inversions, and the deepest one displaces
    ~5 KB of code, so this insertion sort is linear in practice. It must be
    STABLE — several rows legitimately share an address, and the first of them
    is the one carrying prologue_end. Shifting rather than swapping gives that.
    See bug-a-dwarf-line-program-emits-backward-address-steps. }
  for i := 1 to DwarfRowCount - 1 do
    if DwarfRowAddr[i] < DwarfRowAddr[i - 1] then
    begin
      sortAddr := DwarfRowAddr[i];
      sortLine := DwarfRowLine[i];
      sortFile := DwarfRowFile[i];
      sortProl := DwarfRowPrologueEnd[i];
      j := i - 1;
      while (j >= 0) and (DwarfRowAddr[j] > sortAddr) do
      begin
        DwarfRowAddr[j + 1] := DwarfRowAddr[j];
        DwarfRowLine[j + 1] := DwarfRowLine[j];
        DwarfRowFile[j + 1] := DwarfRowFile[j];
        DwarfRowPrologueEnd[j + 1] := DwarfRowPrologueEnd[j];
        Dec(j);
      end;
      DwarfRowAddr[j + 1] := sortAddr;
      DwarfRowLine[j + 1] := sortLine;
      DwarfRowFile[j + 1] := sortFile;
      DwarfRowPrologueEnd[j + 1] := sortProl;
    end;

  { line number program }
  { DW_LNE_set_address(entry + first row addr) }
  if DwarfRowCount > 0 then curAddr := DwarfRowAddr[0] else curAddr := 0;
  DbgPutB(0); DbgPutULEB(1 + DbgPtrSize); DbgPutB(2); DbgPutAddr(entry + curAddr); { extended set_address }
  curLine := 1;
  curFile := 1;                          { the line program starts in file 1 }
  for i := 0 to DwarfRowCount - 1 do
  begin
    dAddr := DwarfRowAddr[i] - curAddr;
    if dAddr <> 0 then
    begin
      DbgPutB(2); DbgPutULEB(dAddr);    { DW_LNS_advance_pc }
      curAddr := DwarfRowAddr[i];
    end;
    { A row from another source: switch files before the line delta, since the
      line number is relative to whichever file is current. }
    if DwarfRowFile[i] <> curFile then
    begin
      curFile := DwarfRowFile[i];
      if curFile < 1 then curFile := 1;
      DbgPutB(4); DbgPutULEB(curFile);  { DW_LNS_set_file }
    end;
    dLine := DwarfRowLine[i] - curLine;
    if dLine <> 0 then
    begin
      DbgPutB(3); DbgPutSLEB(dLine);    { DW_LNS_advance_line }
      curLine := DwarfRowLine[i];
    end;
    if DwarfRowPrologueEnd[i] then DbgPutB(10);  { DW_LNS_set_prologue_end }
    DbgPutB(1);                          { DW_LNS_copy → append row }
  end;
  { advance to end of code, then end_sequence }
  dAddr := codeBytes - curAddr;
  if dAddr > 0 then begin DbgPutB(2); DbgPutULEB(dAddr); end;
  DbgPutB(0); DbgPutULEB(1); DbgPutB(1); { DW_LNE_end_sequence }
  DbgLineSecSize := DbgLen - DbgLineSecOff;
  DbgPatchU32(lenPos, DbgLineSecSize - 4);

  { ---- .debug_abbrev ---- }
  DbgAbbrevSecOff := DbgLen;
  { abbrev 1: compile_unit (has children: the subprograms + type DIEs) }
  DbgPutULEB(1); DbgPutULEB($11); DbgPutB(1);   { DW_TAG_compile_unit, children=yes }
  DbgPutULEB($25); DbgPutULEB($08);  { DW_AT_producer, DW_FORM_string }
  DbgPutULEB($13); DbgPutULEB($0b);  { DW_AT_language, DW_FORM_data1 }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($1b); DbgPutULEB($08);  { DW_AT_comp_dir, DW_FORM_string }
  DbgPutULEB($11); DbgPutULEB($01);  { DW_AT_low_pc, DW_FORM_addr }
  DbgPutULEB($12); DbgPutULEB($01);  { DW_AT_high_pc, DW_FORM_addr }
  DbgPutULEB($10); DbgPutULEB($06);  { DW_AT_stmt_list, DW_FORM_data4 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 2: subprogram (children: params + locals) }
  DbgPutULEB(2); DbgPutULEB($2e); DbgPutB(1);   { DW_TAG_subprogram, children=yes }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($11); DbgPutULEB($01);  { DW_AT_low_pc, DW_FORM_addr }
  DbgPutULEB($12); DbgPutULEB($01);  { DW_AT_high_pc, DW_FORM_addr }
  DbgPutULEB($40); DbgPutULEB($0a);  { DW_AT_frame_base, DW_FORM_block1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 3: formal_parameter }
  DbgPutULEB(3); DbgPutULEB($05); DbgPutB(0);   { DW_TAG_formal_parameter, no children }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB($02); DbgPutULEB($0a);  { DW_AT_location, DW_FORM_block1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 4: variable }
  DbgPutULEB(4); DbgPutULEB($34); DbgPutB(0);   { DW_TAG_variable, no children }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB($02); DbgPutULEB($0a);  { DW_AT_location, DW_FORM_block1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 5: base_type }
  DbgPutULEB(5); DbgPutULEB($24); DbgPutB(0);   { DW_TAG_base_type }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($3e); DbgPutULEB($0b);  { DW_AT_encoding, DW_FORM_data1 }
  DbgPutULEB($0b); DbgPutULEB($0b);  { DW_AT_byte_size, DW_FORM_data1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 6: pointer_type (the runtime-layout cheat: a named 8-byte pointer) }
  DbgPutULEB(6); DbgPutULEB($0f); DbgPutB(0);   { DW_TAG_pointer_type }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($0b); DbgPutULEB($0b);  { DW_AT_byte_size, DW_FORM_data1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 7: structure_type (record/class-by-value; members follow) }
  DbgPutULEB(7); DbgPutULEB($13); DbgPutB(1);   { DW_TAG_structure_type, children=yes }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($0b); DbgPutULEB($05);  { DW_AT_byte_size, DW_FORM_data2 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 8: member }
  DbgPutULEB(8); DbgPutULEB($0d); DbgPutB(0);   { DW_TAG_member }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB($38); DbgPutULEB($05);  { DW_AT_data_member_location, DW_FORM_data2 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 9: array_type (fixed array; subrange child gives the count) }
  DbgPutULEB(9); DbgPutULEB($01); DbgPutB(1);   { DW_TAG_array_type, children=yes }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 10: subrange_type }
  DbgPutULEB(10); DbgPutULEB($21); DbgPutB(0);  { DW_TAG_subrange_type }
  DbgPutULEB($2f); DbgPutULEB($05);  { DW_AT_upper_bound, DW_FORM_data2 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 11: typedef (gives the pointer-cheat a real Pascal type name) }
  DbgPutULEB(11); DbgPutULEB($16); DbgPutB(0);  { DW_TAG_typedef }
  DbgPutULEB($03); DbgPutULEB($08);  { DW_AT_name, DW_FORM_string }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 12: anonymous pointer_type (pointer to void — the cheat's base) }
  DbgPutULEB(12); DbgPutULEB($0f); DbgPutB(0);  { DW_TAG_pointer_type }
  DbgPutULEB($0b); DbgPutULEB($0b);  { DW_AT_byte_size, DW_FORM_data1 }
  DbgPutULEB(0); DbgPutULEB(0);
  { abbrev 13: TYPED pointer_type — the ^Char a managed string really is, so
    gdb prints the text rather than the handle (see DbgEnsureCharPtr) }
  DbgPutULEB(13); DbgPutULEB($0f); DbgPutB(0);  { DW_TAG_pointer_type }
  DbgPutULEB($0b); DbgPutULEB($0b);  { DW_AT_byte_size, DW_FORM_data1 }
  DbgPutULEB($49); DbgPutULEB($13);  { DW_AT_type, DW_FORM_ref4 }
  DbgPutULEB(0); DbgPutULEB(0);
  DbgPutULEB(0);                     { end of abbrev table }
  DbgAbbrevSecSize := DbgLen - DbgAbbrevSecOff;

  { ---- .debug_info ---- }
  DbgInfoSecOff := DbgLen;
  lenPos := DbgLen; DbgPutU32(0);   { unit_length — patched }
  DbgPutU16(3);                     { version }
  DbgPutU32(0);                     { debug_abbrev_offset = 0 }
  DbgPutB(DbgPtrSize);              { address_size }
  DbgPutULEB(1);                    { DIE: abbrev code 1 (compile_unit) }
  DbgPutStrZ('frankonpiler');       { DW_AT_producer }
  DbgPutB($09);                     { DW_AT_language = DW_LANG_Pascal83 }
  DbgPutStrZ(nm);                   { DW_AT_name }
  DbgPutStrZ('.');                  { DW_AT_comp_dir }
  DbgPutAddr(entry);               { DW_AT_low_pc }
  DbgPutAddr(entry + codeBytes);   { DW_AT_high_pc }
  DbgPutU32(0);                     { DW_AT_stmt_list → .debug_line offset 0 }

  { Type DIEs first (so param/var ref4s resolve backward), then CU-level globals,
    then the subprograms with their locals as children. }
  DbgEmitTypeDIEs;
  DbgEmitGlobals;
  DbgEmitSubprograms(entry);

  DbgPutB(0);                       { end of compile_unit children }
  DbgInfoSecSize := DbgLen - DbgInfoSecOff;
  DbgPatchU32(lenPos, DbgInfoSecSize - 4);

  { ---- .debug_frame (CFI: robust unwinding + clean bt termination) ---- }
  DbgEmitFrame(entry);

  { ---- .shstrtab ---- }
  DbgShStrSecOff := DbgLen;
  DbgPutB(0);                       { index 0 = empty name }
  DbgNmText := DbgLen - DbgShStrSecOff;   DbgPutStrZ('.text');
  DbgNmData := DbgLen - DbgShStrSecOff;   DbgPutStrZ('.data');
  DbgNmBss := DbgLen - DbgShStrSecOff;    DbgPutStrZ('.bss');
  DbgNmLine := DbgLen - DbgShStrSecOff;   DbgPutStrZ('.debug_line');
  DbgNmInfo := DbgLen - DbgShStrSecOff;   DbgPutStrZ('.debug_info');
  DbgNmAbbrev := DbgLen - DbgShStrSecOff; DbgPutStrZ('.debug_abbrev');
  DbgNmFrame := DbgLen - DbgShStrSecOff;  DbgPutStrZ('.debug_frame');
  DbgNmShStr := DbgLen - DbgShStrSecOff;  DbgPutStrZ('.shstrtab');
  DbgShStrSecSize := DbgLen - DbgShStrSecOff;
end;

{ ---- page-separate CODE from DATA ------------------------------------------
  Pad Code[] until the data section starts on a page of its own.

  THE PADDING GOES INTO Code[], NOT INTO dataBase, and that distinction is the
  whole correctness of this. There is ONE PT_LOAD with p_offset 0, so a virtual
  address IS `LOAD_ADDR + a file offset` — `dataBase := LOAD_ADDR + codeOffset +
  CodeLen`, and the data's file offset is `codeOffset + CodeLen`. Aligning
  dataBase on its own would desynchronise the two and every emitted data
  reference would read 0..4095 bytes early. That version would also pass the
  self-host fixedpoint, because a uniformly-wrong compiler reproduces itself
  perfectly — the gate proves reproduction, not correctness.

  Why it is worth up to 4 KiB per binary: with code and data adjacent, the
  boundary page holds both, and a hot write to a mutable word on that page makes
  a qemu-user-style emulator invalidate the translations it made from that page,
  on every store. Measured 83x on aarch64 and, for the SAME binary that runs in
  0.009s natively, 1600x on x86-64 under qemu-x86_64. The controls that make it
  a mechanism: removing the mutable word removes it, and so does moving the word
  off the shared page while keeping everything else.
  bug-a-a-hot-write-to-a-data-page-that-shares-with-code-costs-1600x-under-qemu

  Fixed HERE rather than in the pass that first put a mutable word beside code
  (a string literal's refcount, feature-opt-o3-static-string-literals), because
  the hazard belongs to the layout and not to that pass: it is any mutable word
  beside code, and the next one would be found the same expensive way.

  4096 IS WHAT THE MEASURED CASES NEED, NOT A PROOF. An emulator's granularity
  follows the target page size, and a host configured for 16 KiB pages would
  still leave a residual shared page. Stated rather than left for a reader to
  take "page-aligned" as "solved everywhere".

  The padding is APPENDED and never inserted: the out-of-line import thunk is
  placed just before this dispatch and its rel32 call sites are already patched
  against its position, so anything but a tail append moves every one of them.
  Appending at the tail is also the one growth that cannot arm the rel8
  truncation of bug-a-a-rel8-jump-patch-truncates-silently-when-its-span-grows,
  since it lengthens no span between a patch site and its target.

  Zero-filled and unreachable: the bytes sit past the last emitted instruction
  and nothing falls through to them, and zero is `udf #0` on aarch64 and faults
  on x86-64 — so a stray jump into the padding dies loudly instead of running.

  EMIT THE BYTES WITH EmitB. `Code` is a DYNAMIC array grown on demand by
  GrowCode, so `Code[CodeLen] := 0; Inc(CodeLen)` writes past CodeCapacity the
  moment the padding crosses it — out of bounds, into whatever heap block
  follows. The first version did exactly that and the symptom was nowhere near
  the cause: it landed in GlobFix, whose entries came back ZEROED, so the ELF
  writer then patched every 4-byte global reference with `bssBase + 0` at code
  offset 0 instead of at its own site. The binary died with SIGILL on its first
  instruction, with a fixup array that had been correct 200 lines earlier
  (measured: gf0.pos 1 before the loop, 0 after). MAX_CODE (32 MiB) is NOT the
  bound that matters here — CodeCapacity is, and it starts at 64 KiB. }
const
  ELF_DATA_PAGE = 4096;
  { aarch64 kernels ship with 4, 16 or 64 KiB pages; 64 KiB covers all three.
    See ElfSegAlign below for why the loader's page and not ours decides this. }
  ELF_AARCH64_PAGE = 65536;

{ THE DATA SECTION MUST BE WORD-ALIGNED, AND FOR YEARS IT ONLY WAS BY LUCK.

  Every executable writer here places data immediately after code --
  `dataBase := LOAD_ADDR + codeOffset + CodeLen` -- so the data section began
  wherever the last instruction happened to end. Code lengths are byte-granular,
  so that is an arbitrary residue: measured across a 129-source differential,
  EVERY program sampled started its data three bytes past a word boundary.

  x86-64 and riscv32 absorb an unaligned word load. Xtensa's l32i/s32i does not
  -- it raises an alignment fault, which surfaces under qemu as
  `uncaught target signal 7 (Bus error)`. So whether a given program died came
  down to whether it happened to dereference a word that landed misaligned: 41
  of 94 windowed-ABI programs did. The other 53 were never safe, only untested.

  The one line that has been holding this up since 75d2ba662 is
  PadCodeToPageBoundary below, which pads to 4096 and therefore to 8 as a side
  effect -- a constant introduced for an unrelated qemu translation-cache
  reason, in a writer under active edit, propping up a correctness property
  nothing asserts. Four routes take it away with no diagnostic: a second
  PT_LOAD, a 16 KiB-page host, `--emit-obj`, and any bare-metal ESP image
  (which skips the page pad outright and so has been misaligned all along).

  Hence this: an explicit, unconditional, stated invariant, and an Error rather
  than a silent miscompile if it is ever violated. Diagnosed by frankS,
  bug-a-a-perf-commit-silently-fixed-41-xtensa-windowed-divergences-and-nobody-knows-why.

  8 and not 4: the same width bssBase has always used two lines below, for the
  same reason plus aarch64's 64-bit exclusives, and a typed constant can be a
  qword. There is no target on which 4 is enough and 8 is too much. }
const
  ELF_DATA_ALIGN = 8;

procedure AlignCodeForData(codeOffset: Int64);
begin
  { Record where filler starts so `-S` can stop there -- see CodePadStart in
    defs.inc. First padder wins: this runs before the page pad, so the listing
    stops at the first byte that is not an instruction, not at the last. }
  if CodePadStart < 0 then CodePadStart := CodeLen;
  while ((codeOffset + CodeLen) mod ELF_DATA_ALIGN) <> 0 do
    EmitB(0);   { EmitB, never `Code[CodeLen] := 0` -- see the note below }
end;

{ The invariant checked where it is USED, not where it is established -- the
  loop above cannot fail, but a writer that computes dataBase without calling
  AlignCodeForData can, and so can a load base that is not itself aligned
  (SocIramBase is a per-chip constant, not something this file controls). An
  Error here is a build that stops; the alternative is a program that faults on
  xtensa and runs everywhere else. }
{ THE BOUND ON THE BARE-METAL HEAP ARENA, checked where the layout is finally
  known rather than where the size is chosen.

  SocNilPyArenaSize picks a number at parse time, when neither the code length
  nor the data length exists yet. That number is therefore a REQUEST, and this
  is what makes it safe to be wrong: the image, its data, its BSS (arena
  included) and a minimum stack all have to fit in the SRAM region between the
  load org and the stack top. If they do not, the build stops here.

  Without this the failure is the expensive kind -- no diagnostic, a stack
  growing down into the top of the heap arena, and a program that returns a
  plausible wrong value somewhere unrelated. A refused build names the number
  to change. }
procedure CheckBareImageFitsSram(loadBase, memsz: Int64);
var top, need: Int64; msg: AnsiString;
begin
  if not EspBareBoot then Exit;
  { Both bare ISAs carve the top ESP_BARE_ISR_STACK_SIZE bytes for the raw-ISR
    stack (defs.inc), so the TASK stack does not start at ESP_BARE_STACK_TOP
    and this check would otherwise credit the image with 1 KiB of headroom
    that belongs to the handler. The check's promise is "the task stack still
    has ESP_BARE_STACK_MIN below its top", so the top it measures from has to
    be the one the entry stub actually loads into sp.

    Deliberately NOT an arch fork, though it was one while riscv32 carved and
    xtensa did not: one expression, so a third bare arch cannot inherit the
    wrong top by omission. }
  top := ESP_BARE_TASK_STACK_TOP;
  need := loadBase + memsz + ESP_BARE_STACK_MIN;
  if need <= top then Exit;
  msg := 'bare-metal image does not fit in SRAM: image+data+bss ends at 0x'
    + IntToHexStr(loadBase + memsz, 8) + ', the stack needs '
    + AIntToStr(ESP_BARE_STACK_MIN) + ' bytes below 0x' + IntToHexStr(top, 8)
    + ' -- over by ' + AIntToStr(need - top) + ' bytes';
  { Name the arena ONLY when one was actually reserved. withHeapArena is false
    for Pascal and C, and a message that blamed SocNilPyArenaSize on a build with
    no arena in it would send the reader to the wrong number -- which is what
    the first draft of this message did. }
  if BSS_HEAP_ARENA > 0 then
    msg := msg + '. The NilPy heap arena is ' + AIntToStr(SocNilPyArenaSize(TargetSoc))
      + ' bytes of that (SocNilPyArenaSize)';
  ErrorNoPos(msg);
end;

procedure CheckDataBaseAligned(dataBase: Int64);
begin
  if (dataBase mod ELF_DATA_ALIGN) <> 0 then
    ErrorNoPos('internal: data section base is not 8-byte aligned -- xtensa l32i '
          + 'will fault on it');
end;

{ THE PAD IS NOW A SEGMENT BOUNDARY, AND ITS SIZE IS THE LOADER'S PAGE, NOT OURS.

  With code and data in separate PT_LOADs the loader maps each one from
  PAGE_START(p_vaddr) at the HARDWARE page size, whatever that is -- p_align is
  a congruence requirement, not a promise about granularity. If the boundary
  between the two segments is not aligned to the loader's page, the data
  segment's mapping starts BELOW the end of the code segment and re-maps that
  overlap R+W. The content stays correct (our p_vaddr = LOAD_ADDR + p_offset
  identity guarantees the same file bytes land at the same addresses either
  way); the PERMISSIONS do not. Real code in the overlap becomes
  non-executable and the program dies on its first call into it.

  4096 is right for x86-64, i386, arm32, riscv32 and hosted xtensa: their Linux
  base page is 4 KiB. It is NOT right for aarch64, whose kernel may be built
  for 4, 16 or 64 KiB -- so aarch64 gets 65536, which is exactly why GNU ld
  defaults `max-page-size` to 0x10000 on that architecture. The cost is up to
  64 KiB of zero padding in an aarch64 image and it buys the property that the
  image is correct on a kernel we have never run it on.

  This is the same lesson as AlignCodeForData above, one level up: the data
  section was word-aligned for years by a coincidence nobody tested, and 41
  xtensa programs were the bill. Sizing this pad to the page size we happen to
  test on would be the identical mistake with a bigger blast radius, because a
  wrong answer here is a SIGSEGV on the first instruction of the overlap rather
  than on one unlucky load. }
function ElfSegAlign: Int64;
begin
  if TargetArch = TARGET_AARCH64 then
    ElfSegAlign := ELF_AARCH64_PAGE
  else
    ElfSegAlign := ELF_DATA_PAGE;
end;

procedure PadCodeToPageBoundary(codeOffset: Int64);
var segAlign: Int64;
begin
  if CodePadStart < 0 then CodePadStart := CodeLen;
  segAlign := ElfSegAlign;
  while ((codeOffset + CodeLen) mod segAlign) <> 0 do
    EmitB(0);   { EmitB, never `Code[CodeLen] := 0` -- see the note above }
end;

{ e_ident[EI_OSABI]. 0 (SYSV) for Linux, as it always was; FreeBSD brands a
  static binary by this byte when there is no ABI note, and refuses an SYSV
  one ("Exec format error"). feature-port-freebsd-native }
function ElfOsAbi: Integer;
begin
  if TargetKernel = KERNEL_FREEBSD then ElfOsAbi := 9 else ElfOsAbi := 0;
end;

{ --os=openbsd: the address of the `syscall` instruction in an obsdabi
  assembler routine -- the first 0F 05 in it. OpenBSD kills a syscall made
  from any address its PT_OPENBSD_SYSCALLS table does not pin for that number
  (pinsyscalls). The table pins every number to ObRawA's site, except
  __tfork (8), whose child resumes after the instruction on a new stack and
  so has its own site in ObTforkA. Any other raw `syscall` left in an image
  dies loudly (SIGABRT, "PINS" in ktrace) instead of passing unnoticed. }
function ObsdPinVA(codeOffset: Integer; const procName: AnsiString): Int64;
var p, a, lim: Integer;
begin
  p := FindProc(procName);
  if (p < 0) or (Procs[p].BodyAddr < 0) then
    ErrorNoPos('internal: --os=openbsd but ' + procName + ' has no code');
  a := Procs[p].BodyAddr;
  lim := a + 96;
  if lim > CodeLen - 1 then lim := CodeLen - 1;
  if TargetArch = TARGET_AARCH64 then
  begin
    { arm64: the first `svc #0` (D4000001), on an instruction boundary. The
      kernel checks the svc's own address (it subtracts the sigcode's
      svc-to-return distance, 12, from the pc it resumes at). }
    lim := lim - 3;
    while (a < lim) and not ((Code[a] = $01) and (Code[a + 1] = $00) and
                             (Code[a + 2] = $00) and (Code[a + 3] = $D4)) do Inc(a, 4);
  end
  else
  while (a < lim) and not ((Code[a] = $0F) and (Code[a + 1] = $05)) do Inc(a);
  if a >= lim then
    ErrorNoPos('internal: --os=openbsd: no syscall instruction in ' + procName);
  ObsdPinVA := ImageBase + codeOffset + a;
end;

procedure ApplyImageFixups(codeVA, dataBase, bssBase, entry: Int64);
{ Resolve every code and data fixup against the addresses an IMAGE will have.
  One copy, because there were two and they had already drifted: writeELF is
  written twice ({$ifdef FPC} / self-hosted, for the file handle type alone)
  and the two patch passes differed only in the COMMENT above the @proc loop --
  which is the half that goes stale silently. Both said `mov rax, imm64` after
  x86-64 started emitting a lea.

  Every rip-relative field here is a DISPLACEMENT measured from the address
  after it, so each needs codeVA -- the virtual address of Code[0]. `entry` is
  separate and is NOT the same number: it carries AsmEntryOff.

  Callers pass absolute VAs for an ET_EXEC and base-relative ones (codeVA =
  file offset, load base 0) for an ET_DYN, where the loader adds the base. }
var
  i: Integer;
  addr: Int64;
  libcTls: Boolean;
begin
  { Apply data fixups (8-byte absolute) }
  for i := 0 to FixCount-1 do
  begin
    addr := DataVA(dataBase, Fixups[i].DataOff);
    { A rewritten `movabs r64, imm64` is now `lea r64, [rip+disp32]`: four
      bytes measured from the end of the instruction, not eight absolute. }
    if FixupPCRel[i] then
      Patch32(Fixups[i].CodePos,
              addr - (codeVA + Fixups[i].CodePos + 4))
    else if FixupHiLo[i] and (TargetArch = TARGET_AARCH64) then
      PatchA64AdrpAdd(Fixups[i].CodePos, codeVA + Fixups[i].CodePos, addr)   { EmitLoadDataRefA64 }
    else
      PatchAddr8(Fixups[i].CodePos, addr);
  end;

  { Apply global fixups (4-byte absolute) }
  libcTls := ExeLibcTls;
  for i := 0 to GlobFixCount-1 do
  begin
    if GlobFixTls[i] = 4 then
    begin
      { EmitTlsVarBase: the segment byte sits 12 before the displacement }
      if libcTls then
      begin
        Code[GlobFix[i].CodePos - 12] := $64;
        Patch32(GlobFix[i].CodePos, -(ExeLibcTlsSpan + TLS_USER_FIRST_OFF));
      end
      else
        Patch32(GlobFix[i].CodePos, 0);
      Continue;
    end;
    { A data-resident global (a typed const array baked into .data) carries a
      BIASED offset -- the one decode point for all of them, because every
      backend reaches a global through the same EmitGlobRef. See DATA_SYM_BIAS. }
    if SymOffIsData(GlobFix[i].BSSoff) then
      addr := DataVA(dataBase, SymOffDataPart(GlobFix[i].BSSoff))
    else
      addr := bssBase + BssRemap(GlobFix[i].BSSoff);
    { PCRel: EmitGlobRef rewrote the operand to [rip+disp32], so the field holds
      the distance from the address AFTER it (rip at execution) to the target,
      not the target. }
    if GlobFixPCRel[i] then
      Patch32(GlobFix[i].CodePos,
              addr - (codeVA + GlobFix[i].CodePos + 4
                      + GlobFixTrail[i]))
    else if GlobFixHiLo[i] and (TargetArch = TARGET_AARCH64) then
      PatchA64AdrpAdd(GlobFix[i].CodePos, codeVA + GlobFix[i].CodePos, addr)
    else
      Patch32(GlobFix[i].CodePos, addr);
  end;
  { PatchDynCallSites RUNS EITHER WAY; only the dynamic TABLES are conditional.
    It walks DynCallCount, which is the count of emitted `call qword [rip+disp32]`
    sites and is independent of ExternalCount -- and a site left unpatched keeps
    whatever placeholder displacement codegen wrote, so the call reads a GOT slot
    that is not the GOT slot. That is not a nil pointer a guard can catch; it is
    garbage.

    It only became reachable when DropWeakOnlyImports started zeroing
    ExternalCount for a weak-only program. Measured 2026-09-14: `@f` on an
    unresolved weak symbol answered 13258598199620634952 in a static link and 0
    in a dynamic one, so a correctly guarded `if @f <> nil` took the WRONG branch
    and called into code bytes. The slot itself was always zero -- only the
    displacement pointing at it was wrong.
    feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  PatchDynCallSites(dataBase, codeVA);
  { Not for --shared either: the .so writer emits its own .rela.dyn and never
    ran PrepareDynamicData, so DynamicRelaOff is 0 there and this wrote the
    executable-shaped rela table over the first bytes of Data[] -- measured on
    an --os=openbsd --shared library (it imports libc): WriteLn's newline
    constant at .data+0x19 became '?', byte 1 of a GOT slot address. }
  if ExeNeedsDynamic and (TargetKernel <> KERNEL_WINDOWS) and not EmitSharedMode then   { PE: PatchPEImports }
  begin
    PatchDynamicData(dataBase);
    PatchDynamicExports(entry, bssBase);
  end;

  for i := 0 to MethodFixCount-1 do
  begin
    addr := entry + Procs[MethodFixups[i].ProcIdx].BodyAddr;
    PatchDataU64(MethodFixups[i].DataPos, addr);
  end;

  { @proc: the routine's own code address -- `lea rax,[rip+disp32]` on x86-64,
    an 8-byte absolute literal elsewhere. }
  for i := 0 to ProcAddrFixCount-1 do
  begin
    { A routine with NO BODY has BodyAddr = -1, and `entry + (-1)` is a
      perfectly plausible-looking address one byte below the entry point. The
      program then jumps there the first time the value is called — a crash
      with no diagnostic, arbitrarily far from the cause (songformatter reached
      it through a Tk callback registered 500 widgets earlier). Say so at LINK
      time instead. }
    if Procs[ProcAddrFix[i].ProcIdx].BodyAddr < 0 then
      ErrorNoPos('@' + Procs[ProcAddrFix[i].ProcIdx].Name +
            ': the address of a routine with no body was taken');
    addr := entry + Procs[ProcAddrFix[i].ProcIdx].BodyAddr;
    { x86-64 emits `lea rax, [rip+disp32]`, so the field is the distance from
      the address AFTER it, four bytes wide. aarch64/arm32/xtensa store an
      8-byte absolute literal and keep PatchAddr8. }
    if TargetArch = TARGET_X86_64 then
      Patch32(ProcAddrFix[i].CodePos,
              addr - (codeVA + ProcAddrFix[i].CodePos + 4))
    else
      PatchAddr8(ProcAddrFix[i].CodePos, addr);
  end;

  for i := 0 to DataPtrFixCount-1 do
    PatchDataPtr(DataPtrFix[i].DataPos, DataVA(dataBase, DataPtrFix[i].TargetOff));

  { C initialisers baked into .data (CStaticDataMode): string literals,
    functions and globals, each plus its addend. }
  for i := 0 to CDRCount-1 do
  begin
    case CDRKind[i] of
      CDR_DATA:
        addr := DataVA(dataBase, CDRTarget[i]);
      CDR_PROC:
        begin
          if Procs[CDRTarget[i]].BodyAddr < 0 then
            ErrorNoPos('a C initialiser takes the address of ' + Procs[CDRTarget[i]].Name +
                       ', which has no body in this program');
          addr := entry + Procs[CDRTarget[i]].BodyAddr;
        end;
    else
      if SymOffIsData(Syms[CDRTarget[i]].Offset) then
        addr := DataVA(dataBase, SymOffDataPart(Syms[CDRTarget[i]].Offset))
      else
        addr := bssBase + BssRemap(Syms[CDRTarget[i]].Offset);
    end;
    PatchDataU64(CDRPos[i], addr + CDRAddend[i]);
  end;

  { Self-relative words inside Data[]: `target - pos`, measured in the IMAGE.
    Unchanged when nothing is split. With the read-only split the two ends move
    by different amounts whenever a literal range lies between them -- both can
    be RW and still drift, because the RW part is compacted. Missing this read
    the wrong RTTI descriptor and released nothing (test_interface_containers:
    rdyn 0 instead of 3). See DataRelFixPos. }
  for i := 0 to DataRelFixCount-1 do
    PatchDataI32(DataRelFixPos[i],
                 Integer(DataRemap(DataRelFixTarget[i]) - DataRemap(DataRelFixPos[i])));
end;

{ --ldso-runnable: the smallest dynamic section a dynamic loader accepts, so a
  STATIC image can be started as `/lib/ld-musl-x86_64.so.1 prog args`. That is
  how Gibix (pxx on the Ginux kernel) runs a program written at runtime: the
  kernel execs only files from its published root filesystem, and musl's ld.so
  is one of them; it then mmaps the program like a library. musl refuses an
  image without PT_DYNAMIC ("Not a valid dynamic program") and segfaults on one
  whose table is only DT_NULL (it divides by DT_HASH's nbucket). The block sits
  between the program headers and the code, inside the R+X segment; the kernel
  ignores PT_DYNAMIC on a direct exec, so the image still runs on its own.
  LDSO_BLOCK_SIZE bytes at VA `va`. Two copies for the two file-handle types.
  feature-a-x86-64-image-base-option-and-musl-loadable-static-output-for-gibix }
{$ifdef FPC}
procedure WriteLdsoBlock(var f: File; va: Int64);
begin
  { the dynamic array: DT_HASH, DT_SYMTAB, DT_STRTAB, DT_STRSZ, DT_SYMENT, DT_NULL }
  writeU64(f,4);  writeU64(f,va + LDSO_DYNAMIC_SIZE);
  writeU64(f,6);  writeU64(f,va + LDSO_DYNAMIC_SIZE + 16);
  writeU64(f,5);  writeU64(f,va + LDSO_DYNAMIC_SIZE + 16 + 24);
  writeU64(f,10); writeU64(f,1);
  writeU64(f,11); writeU64(f,24);
  writeU64(f,0);  writeU64(f,0);
  { DT_HASH: nbucket = 1, nchain = 1, bucket[0] = chain[0] = 0 (STN_UNDEF).
    nbucket must not be 0: musl divides by it on every symbol lookup it makes
    across the loaded objects, and the program is one of them. }
  writeU32(f,1); writeU32(f,1); writeU32(f,0); writeU32(f,0);
  { symbol 0, the null symbol, and the one-byte string table, padded to 8 }
  writeU64(f,0); writeU64(f,0); writeU64(f,0);
  writeU64(f,0);
end;
{$else}
procedure WriteLdsoBlock(f: Integer; va: Int64);
begin
  { the dynamic array: DT_HASH, DT_SYMTAB, DT_STRTAB, DT_STRSZ, DT_SYMENT, DT_NULL }
  writeU64(f,4);  writeU64(f,va + LDSO_DYNAMIC_SIZE);
  writeU64(f,6);  writeU64(f,va + LDSO_DYNAMIC_SIZE + 16);
  writeU64(f,5);  writeU64(f,va + LDSO_DYNAMIC_SIZE + 16 + 24);
  writeU64(f,10); writeU64(f,1);
  writeU64(f,11); writeU64(f,24);
  writeU64(f,0);  writeU64(f,0);
  { DT_HASH: nbucket = 1, nchain = 1, bucket[0] = chain[0] = 0 (STN_UNDEF).
    nbucket must not be 0: musl divides by it on every symbol lookup it makes
    across the loaded objects, and the program is one of them. }
  writeU32(f,1); writeU32(f,1); writeU32(f,0); writeU32(f,0);
  { symbol 0, the null symbol, and the one-byte string table, padded to 8 }
  writeU64(f,0); writeU64(f,0); writeU64(f,0);
  writeU64(f,0);
end;
{$endif}

{$ifdef FPC}
procedure writeELF(const outPath: AnsiString);
var f: File; i: Integer;
    phCount, codeOffset, machine, noteLen, ldsoBlock: Integer;
    dataBase, bssBase, entry, filesz, memsz, addr: Int64;
    doDebug: Boolean; dbgFileBase, shoff: Int64; padN: Integer;
    zb: Byte;
begin
  { Weak-only imports collapse to a static link, and this must run BEFORE
    anything reads ExternalCount -- the PT_INTERP decision, isDyn, and
    PrepareDynamicData all do. See DropWeakOnlyImports for what a late call
    produced. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  DropWeakOnlyImports;
  if TargetArch = TARGET_AARCH64 then
    machine := 183
  else
    machine := 62;
  phCount := 3;   { PT_LOAD code + PT_LOAD data + PT_GNU_STACK (+ PT_LOAD rodata below) }
  codeOffset := CODE_OFFSET;
  if ExeNeedsDynamic then
  begin
    PrepareDynamicData;
    phCount := 5;   { + PT_INTERP + PT_DYNAMIC }
    codeOffset := DYNAMIC_CODE_OFFSET;
  end;
  if ExeLibcTls then
  begin
    Inc(phCount);   { PT_TLS }
    codeOffset := codeOffset + PROG_HEADER_SIZE;
    if ReqBssAlign < 16 then ReqBssAlign := 16;
  end;
  { The read-only data segment -- the two targets this writer serves, x86-64
    and aarch64 (whose data references are all absolute literal words and
    GOT slots, so DataVA covers them). Decided here, after the last append to
    Data[] (PrepareDynamicData) and before anything resolves a data address;
    it is one more program header, so code starts 56 bytes later.
    feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
  RoLayoutPrepare((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64), ElfSegAlign);
  if RoSplitActive then
  begin
    Inc(phCount);
    codeOffset := codeOffset + PROG_HEADER_SIZE;
  end;
  { --os=freebsd: a PT_NOTE carrying NT_FREEBSD_ABI_TAG, the note every native
    FreeBSD binary has. Without it the kernel takes the image's osreldate as 0
    and applies pre-7.0 compatibility -- measured: a stack-guard fault arrived
    as SIGBUS instead of SIGSEGV (machdep.prot_fault_translation=0, "auto").
    The note's bytes sit between the program headers and the code.
    feature-port-freebsd-native }
  noteLen := 0;
  if TargetKernel = KERNEL_FREEBSD then
  begin
    Inc(phCount);
    noteLen := FB_ABI_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end
  else if TargetKernel = KERNEL_OPENBSD then
  begin
    { The OpenBSD ident note, same size and slot as FreeBSD's. Without it
      OpenBSD answers ENOEXEC. Plus PT_OPENBSD_NOBTCFI: on a CPU with BTI
      (arm64) or IBT (amd64) OpenBSD faults every indirect branch that does
      not land on a bti/endbr64, and pxx emits neither; this header is the
      kernel's opt-out (setregs clears the guarded-page bit). }
    Inc(phCount, 2);
    noteLen := OB_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + 2 * PROG_HEADER_SIZE + noteLen;
    if KernelLibc then
    begin
      { PT_PHDR: OpenBSD's kernel passes AT_PHDR only from this header (Linux
        computes it), and ld.so reads the executable's headers through it. }
      Inc(phCount);
      codeOffset := codeOffset + PROG_HEADER_SIZE;
    end;
  end
  else if TargetKernel = KERNEL_NETBSD then
  begin
    { The NetBSD ident note, same size and slot. }
    Inc(phCount);
    noteLen := NB_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end
  else if TargetKernel = KERNEL_DRAGONFLY then
  begin
    { DragonFly's .note.tag, then an empty note so the code stays 8-aligned. }
    Inc(phCount);
    noteLen := DF_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end;
  { Code starts immediately after the program headers (and the FreeBSD note),
    so the constant and the header count are one fact spelled twice and drift
    silently: the image still loads, every address it reports is off by 56,
    and nothing fails. Checked here because this file keeps two parallel
    copies of this writer. }
  { --ldso-runnable: one more header, PT_DYNAMIC, and its block right after the
    headers (before the FreeBSD note, if both). A program that already has
    PT_INTERP + PT_DYNAMIC needs neither. }
  ldsoBlock := 0;
  if LdsoRunnable and (not ExeNeedsDynamic) then
  begin
    Inc(phCount);
    ldsoBlock := LDSO_BLOCK_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + LDSO_BLOCK_SIZE;
  end;
  if codeOffset <> ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE + noteLen + ldsoBlock then
    ErrorNoPos('internal: CODE_OFFSET disagrees with the program-header count');
  AlignCodeForData(codeOffset);   { the invariant; the page pad below only implies it }
  PadCodeToPageBoundary(codeOffset);
  dataBase := ImageBase + codeOffset + CodeLen;
  ElfCodeVA := ImageBase + codeOffset;   { --proc-map reads this. bug-a-proc-map-emits-static-addresses-for-a-dynamic-build }
  CheckDataBaseAligned(dataBase);
  { bssBase must be 8-aligned: aarch64 64-bit exclusives (ldaxr/stlxr in the
    --threadsafe I/O + atomic stubs) SIGBUS on a 4-aligned qword. CodeLen varies
    per program, so an unaligned dataBase+DataLen would randomly misalign BSS. }
  { 64-bit on purpose: AlignTo takes Integer, and with --image-base above
    2 GB it truncated bssBase (p_memsz 0xffffff80..., SIGSEGV at start). }
  bssBase  := (DataVA(dataBase, DataLen) + 7) and (not Int64(7));
  { ...and to a C global's __attribute__((aligned(N))): its offset inside
    .bss is aligned, which is worth nothing unless .bss itself is. }
  if ReqBssAlign > 8 then
    bssBase := (bssBase + ReqBssAlign - 1) and (not Int64(ReqBssAlign - 1));
  entry    := ImageBase + codeOffset + AsmEntryOff;
  filesz   := codeOffset + CodeLen + DataFileLen;
  memsz    := (bssBase - ImageBase) + BSSSize;

  { DbgArchSupported, not a fourth copy of the target list. This line said
    "x86_64 or aarch64" in BOTH writeELF variants and "i386 or arm32" in
    writeELF32, so the DWARF Tier-1 set was written down three times as live
    code while the one function that states it correctly had ZERO call sites.
    Anyone who grepped DbgArchSupported found the right answer and reasonably
    concluded it was enforced; it was not.
    bug-a-the-dwarf-target-set-is-written-down-three-times-and-the-authority-is-dead-code }
  doDebug := DebugInfo and DbgArchSupported;
  shoff := 0;
  if doDebug then
  begin
    DbgBssBase := bssBase;
    DbgDataBase := dataBase;   { a data-resident global's DWARF location — DATA_SYM_BIAS }
    BuildDwarfSections(entry, CodeLen);
    dbgFileBase := filesz;
    if (TargetKernel = KERNEL_OPENBSD) and not KernelLibc then   { past the pin table, written after the data }
      dbgFileBase := dbgFileBase + (OB_SYS_MAXSYSCALL - 1) * 8;
    shoff := dbgFileBase + DbgLen;
    padN := (8 - (shoff mod 8)) mod 8;
    shoff := shoff + padN;
  end;

  ApplyImageFixups(ImageBase + codeOffset, dataBase, bssBase, entry);
  RoPermuteData;   { last: every patch above wrote Data[] at its OLD position }

  Assign(f, outPath); Rewrite(f, 1);

  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,2);writeU8(f,1);writeU8(f,1);writeU8(f,ElfOsAbi);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,2);writeU16(f,machine);writeU32(f,1);
  writeU64(f,entry);writeU64(f,64);writeU64(f,shoff);
  writeU32(f,0);writeU16(f,64);writeU16(f,56);
  if doDebug then
  begin
    writeU16(f,phCount);writeU16(f,64);writeU16(f,9);writeU16(f,8); { e_shnum=9, e_shstrndx=8 }
  end
  else
  begin
    writeU16(f,phCount);writeU16(f,64);writeU16(f,0);writeU16(f,0);
  end;

  if KernelLibc then
  begin
    writeU32(f,6);writeU32(f,4);  { PT_PHDR, R -- first, as the spec asks }
    writeU64(f,ELF_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE);writeU64(f,ImageBase + ELF_HEADER_SIZE);
    writeU64(f,phCount * PROG_HEADER_SIZE);writeU64(f,phCount * PROG_HEADER_SIZE);writeU64(f,8);
  end;
  { PT_LOAD #1 -- headers + code, R+X. p_filesz = p_memsz: nothing in this
    segment is zero-filled at load, the page pad is real bytes in the file. }
  writeU32(f,1);writeU32(f,5);  { PT_LOAD, R+X }
  writeU64(f,0);writeU64(f,ImageBase);writeU64(f,ImageBase);
  writeU64(f,codeOffset + CodeLen);writeU64(f,codeOffset + CodeLen);
  writeU64(f,ElfSegAlign);
  { PT_LOAD -- the read-only data, R only, when there is a split: a store to
    any of these bytes faults. p_filesz = p_memsz, nothing is zero-filled. }
  if RoSplitActive then
  begin
    writeU32(f,1);writeU32(f,4);  { PT_LOAD, R }
    writeU64(f,codeOffset + CodeLen);writeU64(f,dataBase);writeU64(f,dataBase);
    writeU64(f,RoImageLen);writeU64(f,RoImageLen);
    writeU64(f,ElfSegAlign);
  end;
  { PT_LOAD -- data + bss, R+W and NO X. p_memsz runs to the end of bss,
    which the kernel zero-fills past p_filesz. bssBase is the end of the data
    rounded up to 8, so the gap is inside this segment and is zeroed too. With
    the split this segment starts at the RW part, a page higher in memory than
    in the file -- p_vaddr and p_offset still agree modulo the page. }
  writeU32(f,1);writeU32(f,6);  { PT_LOAD, R+W }
  writeU64(f,codeOffset + CodeLen + DataRwFilePos);
  writeU64(f,DataRwVA(dataBase));writeU64(f,DataRwVA(dataBase));
  writeU64(f,DataFileLen - DataRwFilePos);
  writeU64(f,(bssBase - DataRwVA(dataBase)) + BSSSize);
  writeU64(f,ElfSegAlign);
  if ExeNeedsDynamic then
  begin
    writeU32(f,3);writeU32(f,4); { PT_INTERP, R }
    writeU64(f,codeOffset + CodeLen + DataFilePos(DynamicInterpOff));
    writeU64(f,DataVA(dataBase, DynamicInterpOff));writeU64(f,DataVA(dataBase, DynamicInterpOff));
    writeU64(f,DynamicInterpSize);writeU64(f,DynamicInterpSize);writeU64(f,1);
    writeU32(f,2);writeU32(f,6); { PT_DYNAMIC, RW }
    writeU64(f,codeOffset + CodeLen + DataFilePos(DynamicOff));
    writeU64(f,DataVA(dataBase, DynamicOff));writeU64(f,DataVA(dataBase, DynamicOff));
    writeU64(f,DynamicSize);writeU64(f,DynamicSize);writeU64(f,8);
  end;
  if ldsoBlock > 0 then
  begin
    writeU32(f,2);writeU32(f,4); { PT_DYNAMIC, R -- the --ldso-runnable block }
    writeU64(f,ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,LDSO_DYNAMIC_SIZE);writeU64(f,LDSO_DYNAMIC_SIZE);writeU64(f,8);
  end;
  if TargetKernel = KERNEL_OPENBSD then
  begin
    if KernelLibc then
    begin
      { --rtl-libc: no syscalls here to pin (ld.so pins libc's). The slot
        carries PT_TLS instead: TlsLibcSpan zero bytes, which ld.so places
        right below fs for every thread -- the pxx block (TlsSegDispBias). }
      writeU32(f,7);writeU32(f,4);             { PT_TLS, R }
      writeU64(f,codeOffset + CodeLen);
      writeU64(f,dataBase);writeU64(f,dataBase);
      writeU64(f,0);writeU64(f,TlsLibcSpan);writeU64(f,16);
    end
    else
    begin
    { OpenBSD takes this slot for PT_OPENBSD_SYSCALLS (it ignores
      PT_GNU_STACK). The table is written after the data: entries 1..
      OB_SYS_MAXSYSCALL-1, 8 bytes each. }
    writeU32(f,PT_OPENBSD_SYSCALLS);writeU32(f,4);
    writeU64(f,codeOffset + CodeLen + DataFileLen);
    writeU64(f,0);writeU64(f,0);
    writeU64(f,(OB_SYS_MAXSYSCALL - 1) * 8);writeU64(f,(OB_SYS_MAXSYSCALL - 1) * 8);writeU64(f,4);
    end;
    writeU32(f,PT_OPENBSD_NOBTCFI);writeU32(f,0);   { no branch-target CFI: see the phCount note }
    writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);
  end
  else
  begin
  writeU32(f,$6474E551);writeU32(f,6); { PT_GNU_STACK, RW (no X): no executable
    stack request, else newer kernels refuse to load the image entirely
    (bug-elf-missing-pt-gnu-stack) }
  writeU64(f,0);writeU64(f,0);writeU64(f,0);
  writeU64(f,0);writeU64(f,0);writeU64(f,$10);
  end;
  if ExeLibcTls then
  begin
    { PT_TLS, R. The template is the init image in .bss: ld.so copies it from
      memory (never from the file), once for the main thread before the entry
      code, when it is still zero, and for every later thread, when the
      initialisers have filled it. bssBase is 16-aligned for it. }
    addr := bssBase + BssRemap(BSS_TLS_IMAGE);
    if addr mod 16 <> 0 then ErrorNoPos('internal: the thread-local init image is not 16-aligned');
    writeU32(f,7);writeU32(f,4);
    writeU64(f,codeOffset + CodeLen + DataRwFilePos + (addr - DataRwVA(dataBase)));
    writeU64(f,addr);writeU64(f,addr);
    writeU64(f,ExeLibcTlsSpan);writeU64(f,ExeLibcTlsSpan);writeU64(f,16);
  end;
  if noteLen > 0 then
  begin
    writeU32(f,4);writeU32(f,4);           { PT_NOTE, R }
    writeU64(f,codeOffset - noteLen);
    writeU64(f,ImageBase + codeOffset - noteLen);writeU64(f,ImageBase + codeOffset - noteLen);
    writeU64(f,noteLen);writeU64(f,noteLen);writeU64(f,4);
  end;
  { The bytes after the headers: the --ldso-runnable block, then the
    FreeBSD note, which ends where the code starts. }
  if ldsoBlock > 0 then
    WriteLdsoBlock(f, ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
  if (noteLen > 0) and (TargetKernel = KERNEL_DRAGONFLY) then
  begin
    writeU32(f,10);writeU32(f,4);writeU32(f,1);  { namesz, descsz, NT_VERSION }
    writeU8(f,68);writeU8(f,114);writeU8(f,97);writeU8(f,103);    { "DragonFly", NUL, pad }
    writeU8(f,111);writeU8(f,110);writeU8(f,70);writeU8(f,108);
    writeU8(f,121);writeU8(f,0);writeU8(f,0);writeU8(f,0);
    writeU32(f,DF_OS_VERSION);
    writeU32(f,0);writeU32(f,0);writeU32(f,0);   { an empty note: padding }
  end
  else if (noteLen > 0) and (TargetKernel = KERNEL_NETBSD) then
  begin
    writeU32(f,7);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_NETBSD_IDENT }
    writeU8(f,78);writeU8(f,101);writeU8(f,116);writeU8(f,66);   { "NetBSD", NUL, pad }
    writeU8(f,83);writeU8(f,68);writeU8(f,0);writeU8(f,0);
    writeU32(f,NB_OS_VERSION);
  end
  else if (noteLen > 0) and (TargetKernel = KERNEL_OPENBSD) then
  begin
    writeU32(f,8);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_OPENBSD_IDENT }
    writeU8(f,79);writeU8(f,112);writeU8(f,101);writeU8(f,110);   { "OpenBSD", NUL }
    writeU8(f,66);writeU8(f,83);writeU8(f,68);writeU8(f,0);
    writeU32(f,0);
  end
  else if noteLen > 0 then
  begin
    writeU32(f,8);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_FREEBSD_ABI_TAG }
    writeU8(f,70);writeU8(f,114);writeU8(f,101);writeU8(f,101);   { "FreeBSD", NUL }
    writeU8(f,66);writeU8(f,83);writeU8(f,68);writeU8(f,0);
    writeU32(f,FB_ABI_OSRELDATE);
  end;

  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  if DataFileLen > 0 then Blockwrite(f,Data[0],DataFileLen);
  if (TargetKernel = KERNEL_OPENBSD) and not KernelLibc then
  begin
    addr := ObsdPinVA(codeOffset, 'ObRawA');
    for i := 1 to OB_SYS_MAXSYSCALL - 1 do
    begin
      if i = OB_SYS_TFORK then writeU32(f, ObsdPinVA(codeOffset, 'ObTforkA'))
      else writeU32(f, addr);
      writeU32(f, i);                      { {vaddr, sysno} }
    end;
  end;
  if doDebug then
  begin
    if DbgLen > 0 then Blockwrite(f,DbgBuf[0],DbgLen);
    zb := 0;
    for i := 1 to padN do Blockwrite(f,zb,1);
    DbgWriteShdrTable(f, entry, dataBase, bssBase, codeOffset, dbgFileBase);
  end;
  Close(f);
  FpChmod(outPath,&755);
  if EmitMapFile then WriteMapFile(outPath, ImageBase, codeOffset);
end;
{$else}
procedure writeELF(const outPath: AnsiString);
var f: Integer; i: Integer;
    phCount, codeOffset, machine, noteLen, ldsoBlock: Integer;
    dataBase, bssBase, entry, filesz, memsz, addr: Int64;
    doDebug: Boolean; dbgFileBase, shoff: Int64; padN: Integer;
begin
  { Weak-only imports collapse to a static link, and this must run BEFORE
    anything reads ExternalCount -- the PT_INTERP decision, isDyn, and
    PrepareDynamicData all do. See DropWeakOnlyImports for what a late call
    produced. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  DropWeakOnlyImports;
  if TargetArch = TARGET_AARCH64 then
    machine := 183
  else
    machine := 62;
  phCount := 3;   { PT_LOAD code + PT_LOAD data + PT_GNU_STACK (+ PT_LOAD rodata below) }
  codeOffset := CODE_OFFSET;
  if ExeNeedsDynamic then
  begin
    PrepareDynamicData;
    phCount := 5;   { + PT_INTERP + PT_DYNAMIC }
    codeOffset := DYNAMIC_CODE_OFFSET;
  end;
  if ExeLibcTls then
  begin
    Inc(phCount);   { PT_TLS }
    codeOffset := codeOffset + PROG_HEADER_SIZE;
    if ReqBssAlign < 16 then ReqBssAlign := 16;
  end;
  { The read-only data segment -- the two targets this writer serves, x86-64
    and aarch64 (whose data references are all absolute literal words and
    GOT slots, so DataVA covers them). Decided here, after the last append to
    Data[] (PrepareDynamicData) and before anything resolves a data address;
    it is one more program header, so code starts 56 bytes later.
    feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
  RoLayoutPrepare((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64), ElfSegAlign);
  if RoSplitActive then
  begin
    Inc(phCount);
    codeOffset := codeOffset + PROG_HEADER_SIZE;
  end;
  { --os=freebsd: a PT_NOTE carrying NT_FREEBSD_ABI_TAG, the note every native
    FreeBSD binary has. Without it the kernel takes the image's osreldate as 0
    and applies pre-7.0 compatibility -- measured: a stack-guard fault arrived
    as SIGBUS instead of SIGSEGV (machdep.prot_fault_translation=0, "auto").
    The note's bytes sit between the program headers and the code.
    feature-port-freebsd-native }
  noteLen := 0;
  if TargetKernel = KERNEL_FREEBSD then
  begin
    Inc(phCount);
    noteLen := FB_ABI_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end
  else if TargetKernel = KERNEL_OPENBSD then
  begin
    { The OpenBSD ident note, same size and slot as FreeBSD's. Without it
      OpenBSD answers ENOEXEC. Plus PT_OPENBSD_NOBTCFI: on a CPU with BTI
      (arm64) or IBT (amd64) OpenBSD faults every indirect branch that does
      not land on a bti/endbr64, and pxx emits neither; this header is the
      kernel's opt-out (setregs clears the guarded-page bit). }
    Inc(phCount, 2);
    noteLen := OB_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + 2 * PROG_HEADER_SIZE + noteLen;
    if KernelLibc then
    begin
      { PT_PHDR: OpenBSD's kernel passes AT_PHDR only from this header (Linux
        computes it), and ld.so reads the executable's headers through it. }
      Inc(phCount);
      codeOffset := codeOffset + PROG_HEADER_SIZE;
    end;
  end
  else if TargetKernel = KERNEL_NETBSD then
  begin
    { The NetBSD ident note, same size and slot. }
    Inc(phCount);
    noteLen := NB_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end
  else if TargetKernel = KERNEL_DRAGONFLY then
  begin
    { DragonFly's .note.tag, then an empty note so the code stays 8-aligned. }
    Inc(phCount);
    noteLen := DF_IDENT_NOTE_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + noteLen;
  end;
  { Code starts immediately after the program headers (and the FreeBSD note),
    so the constant and the header count are one fact spelled twice and drift
    silently: the image still loads, every address it reports is off by 56,
    and nothing fails. Checked here because this file keeps two parallel
    copies of this writer. }
  { --ldso-runnable: one more header, PT_DYNAMIC, and its block right after the
    headers (before the FreeBSD note, if both). A program that already has
    PT_INTERP + PT_DYNAMIC needs neither. }
  ldsoBlock := 0;
  if LdsoRunnable and (not ExeNeedsDynamic) then
  begin
    Inc(phCount);
    ldsoBlock := LDSO_BLOCK_SIZE;
    codeOffset := codeOffset + PROG_HEADER_SIZE + LDSO_BLOCK_SIZE;
  end;
  if codeOffset <> ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE + noteLen + ldsoBlock then
    ErrorNoPos('internal: CODE_OFFSET disagrees with the program-header count');
  AlignCodeForData(codeOffset);   { the invariant; the page pad below only implies it }
  PadCodeToPageBoundary(codeOffset);
  dataBase := ImageBase + codeOffset + CodeLen;
  ElfCodeVA := ImageBase + codeOffset;   { --proc-map reads this. bug-a-proc-map-emits-static-addresses-for-a-dynamic-build }
  CheckDataBaseAligned(dataBase);
  { bssBase must be 8-aligned: aarch64 64-bit exclusives (ldaxr/stlxr in the
    --threadsafe I/O + atomic stubs) SIGBUS on a 4-aligned qword. CodeLen varies
    per program, so an unaligned dataBase+DataLen would randomly misalign BSS. }
  { 64-bit on purpose: AlignTo takes Integer, and with --image-base above
    2 GB it truncated bssBase (p_memsz 0xffffff80..., SIGSEGV at start). }
  bssBase  := (DataVA(dataBase, DataLen) + 7) and (not Int64(7));
  { ...and to a C global's __attribute__((aligned(N))): its offset inside
    .bss is aligned, which is worth nothing unless .bss itself is. }
  if ReqBssAlign > 8 then
    bssBase := (bssBase + ReqBssAlign - 1) and (not Int64(ReqBssAlign - 1));
  entry    := ImageBase + codeOffset + AsmEntryOff;
  filesz   := codeOffset + CodeLen + DataFileLen;
  memsz    := (bssBase - ImageBase) + BSSSize;

  { DWARF -g. Build the .debug_* bytes, then place a section-header table after
    them (the load image is unchanged — debug sections live past p_filesz,
    unmapped).

    Corrected 2026-08-30: this said "Tier 1 is x86-64 only", ONE LINE above a
    condition that also tests aarch64, and Tier 1 in fact covers FOUR targets --
    the 32-bit writer below (~line 1895) gates i386 and arm32 the same way.
    Measured, not read: `-g` on all four emits 4 .debug sections. Reading only
    the condition under this comment gives the answer "two", which is what makes
    this worth a note rather than a silent edit. }
  { DbgArchSupported, not a fourth copy of the target list. This line said
    "x86_64 or aarch64" in BOTH writeELF variants and "i386 or arm32" in
    writeELF32, so the DWARF Tier-1 set was written down three times as live
    code while the one function that states it correctly had ZERO call sites.
    Anyone who grepped DbgArchSupported found the right answer and reasonably
    concluded it was enforced; it was not.
    bug-a-the-dwarf-target-set-is-written-down-three-times-and-the-authority-is-dead-code }
  doDebug := DebugInfo and DbgArchSupported;
  shoff := 0;
  if doDebug then
  begin
    DbgBssBase := bssBase;
    DbgDataBase := dataBase;   { a data-resident global's DWARF location — DATA_SYM_BIAS }
    BuildDwarfSections(entry, CodeLen);
    dbgFileBase := filesz;
    if (TargetKernel = KERNEL_OPENBSD) and not KernelLibc then   { past the pin table, written after the data }
      dbgFileBase := dbgFileBase + (OB_SYS_MAXSYSCALL - 1) * 8;
    shoff := dbgFileBase + DbgLen;
    padN := (8 - (shoff mod 8)) mod 8;
    shoff := shoff + padN;
  end;

  ApplyImageFixups(ImageBase + codeOffset, dataBase, bssBase, entry);
  RoPermuteData;   { last: every patch above wrote Data[] at its OLD position }

  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }

  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,2);writeU8(f,1);writeU8(f,1);writeU8(f,ElfOsAbi);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,2);writeU16(f,machine);writeU32(f,1);
  writeU64(f,entry);writeU64(f,64);writeU64(f,shoff);
  writeU32(f,0);writeU16(f,64);writeU16(f,56);
  if doDebug then
  begin
    writeU16(f,phCount);writeU16(f,64);writeU16(f,9);writeU16(f,8); { e_shnum=9, e_shstrndx=8 }
  end
  else
  begin
    writeU16(f,phCount);writeU16(f,64);writeU16(f,0);writeU16(f,0);
  end;

  if KernelLibc then
  begin
    writeU32(f,6);writeU32(f,4);  { PT_PHDR, R -- first, as the spec asks }
    writeU64(f,ELF_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE);writeU64(f,ImageBase + ELF_HEADER_SIZE);
    writeU64(f,phCount * PROG_HEADER_SIZE);writeU64(f,phCount * PROG_HEADER_SIZE);writeU64(f,8);
  end;
  { PT_LOAD #1 -- headers + code, R+X. p_filesz = p_memsz: nothing in this
    segment is zero-filled at load, the page pad is real bytes in the file. }
  writeU32(f,1);writeU32(f,5);  { PT_LOAD, R+X }
  writeU64(f,0);writeU64(f,ImageBase);writeU64(f,ImageBase);
  writeU64(f,codeOffset + CodeLen);writeU64(f,codeOffset + CodeLen);
  writeU64(f,ElfSegAlign);
  { PT_LOAD -- the read-only data, R only, when there is a split: a store to
    any of these bytes faults. p_filesz = p_memsz, nothing is zero-filled. }
  if RoSplitActive then
  begin
    writeU32(f,1);writeU32(f,4);  { PT_LOAD, R }
    writeU64(f,codeOffset + CodeLen);writeU64(f,dataBase);writeU64(f,dataBase);
    writeU64(f,RoImageLen);writeU64(f,RoImageLen);
    writeU64(f,ElfSegAlign);
  end;
  { PT_LOAD -- data + bss, R+W and NO X. p_memsz runs to the end of bss,
    which the kernel zero-fills past p_filesz. bssBase is the end of the data
    rounded up to 8, so the gap is inside this segment and is zeroed too. With
    the split this segment starts at the RW part, a page higher in memory than
    in the file -- p_vaddr and p_offset still agree modulo the page. }
  writeU32(f,1);writeU32(f,6);  { PT_LOAD, R+W }
  writeU64(f,codeOffset + CodeLen + DataRwFilePos);
  writeU64(f,DataRwVA(dataBase));writeU64(f,DataRwVA(dataBase));
  writeU64(f,DataFileLen - DataRwFilePos);
  writeU64(f,(bssBase - DataRwVA(dataBase)) + BSSSize);
  writeU64(f,ElfSegAlign);
  if ExeNeedsDynamic then
  begin
    writeU32(f,3);writeU32(f,4); { PT_INTERP, R }
    writeU64(f,codeOffset + CodeLen + DataFilePos(DynamicInterpOff));
    writeU64(f,DataVA(dataBase, DynamicInterpOff));writeU64(f,DataVA(dataBase, DynamicInterpOff));
    writeU64(f,DynamicInterpSize);writeU64(f,DynamicInterpSize);writeU64(f,1);
    writeU32(f,2);writeU32(f,6); { PT_DYNAMIC, RW }
    writeU64(f,codeOffset + CodeLen + DataFilePos(DynamicOff));
    writeU64(f,DataVA(dataBase, DynamicOff));writeU64(f,DataVA(dataBase, DynamicOff));
    writeU64(f,DynamicSize);writeU64(f,DynamicSize);writeU64(f,8);
  end;
  if ldsoBlock > 0 then
  begin
    writeU32(f,2);writeU32(f,4); { PT_DYNAMIC, R -- the --ldso-runnable block }
    writeU64(f,ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
    writeU64(f,LDSO_DYNAMIC_SIZE);writeU64(f,LDSO_DYNAMIC_SIZE);writeU64(f,8);
  end;
  if TargetKernel = KERNEL_OPENBSD then
  begin
    if KernelLibc then
    begin
      { --rtl-libc: no syscalls here to pin (ld.so pins libc's). The slot
        carries PT_TLS instead: TlsLibcSpan zero bytes, which ld.so places
        right below fs for every thread -- the pxx block (TlsSegDispBias). }
      writeU32(f,7);writeU32(f,4);             { PT_TLS, R }
      writeU64(f,codeOffset + CodeLen);
      writeU64(f,dataBase);writeU64(f,dataBase);
      writeU64(f,0);writeU64(f,TlsLibcSpan);writeU64(f,16);
    end
    else
    begin
    { OpenBSD takes this slot for PT_OPENBSD_SYSCALLS (it ignores
      PT_GNU_STACK). The table is written after the data: entries 1..
      OB_SYS_MAXSYSCALL-1, 8 bytes each. }
    writeU32(f,PT_OPENBSD_SYSCALLS);writeU32(f,4);
    writeU64(f,codeOffset + CodeLen + DataFileLen);
    writeU64(f,0);writeU64(f,0);
    writeU64(f,(OB_SYS_MAXSYSCALL - 1) * 8);writeU64(f,(OB_SYS_MAXSYSCALL - 1) * 8);writeU64(f,4);
    end;
    writeU32(f,PT_OPENBSD_NOBTCFI);writeU32(f,0);   { no branch-target CFI: see the phCount note }
    writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);writeU64(f,0);
  end
  else
  begin
  writeU32(f,$6474E551);writeU32(f,6); { PT_GNU_STACK, RW (no X): no executable
    stack request, else newer kernels refuse to load the image entirely
    (bug-elf-missing-pt-gnu-stack) }
  writeU64(f,0);writeU64(f,0);writeU64(f,0);
  writeU64(f,0);writeU64(f,0);writeU64(f,$10);
  end;
  if ExeLibcTls then
  begin
    { PT_TLS, R. The template is the init image in .bss: ld.so copies it from
      memory (never from the file), once for the main thread before the entry
      code, when it is still zero, and for every later thread, when the
      initialisers have filled it. bssBase is 16-aligned for it. }
    addr := bssBase + BssRemap(BSS_TLS_IMAGE);
    if addr mod 16 <> 0 then ErrorNoPos('internal: the thread-local init image is not 16-aligned');
    writeU32(f,7);writeU32(f,4);
    writeU64(f,codeOffset + CodeLen + DataRwFilePos + (addr - DataRwVA(dataBase)));
    writeU64(f,addr);writeU64(f,addr);
    writeU64(f,ExeLibcTlsSpan);writeU64(f,ExeLibcTlsSpan);writeU64(f,16);
  end;
  if noteLen > 0 then
  begin
    writeU32(f,4);writeU32(f,4);           { PT_NOTE, R }
    writeU64(f,codeOffset - noteLen);
    writeU64(f,ImageBase + codeOffset - noteLen);writeU64(f,ImageBase + codeOffset - noteLen);
    writeU64(f,noteLen);writeU64(f,noteLen);writeU64(f,4);
  end;
  { The bytes after the headers: the --ldso-runnable block, then the
    FreeBSD note, which ends where the code starts. }
  if ldsoBlock > 0 then
    WriteLdsoBlock(f, ImageBase + ELF_HEADER_SIZE + phCount * PROG_HEADER_SIZE);
  if (noteLen > 0) and (TargetKernel = KERNEL_DRAGONFLY) then
  begin
    writeU32(f,10);writeU32(f,4);writeU32(f,1);  { namesz, descsz, NT_VERSION }
    writeU8(f,68);writeU8(f,114);writeU8(f,97);writeU8(f,103);    { "DragonFly", NUL, pad }
    writeU8(f,111);writeU8(f,110);writeU8(f,70);writeU8(f,108);
    writeU8(f,121);writeU8(f,0);writeU8(f,0);writeU8(f,0);
    writeU32(f,DF_OS_VERSION);
    writeU32(f,0);writeU32(f,0);writeU32(f,0);   { an empty note: padding }
  end
  else if (noteLen > 0) and (TargetKernel = KERNEL_NETBSD) then
  begin
    writeU32(f,7);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_NETBSD_IDENT }
    writeU8(f,78);writeU8(f,101);writeU8(f,116);writeU8(f,66);   { "NetBSD", NUL, pad }
    writeU8(f,83);writeU8(f,68);writeU8(f,0);writeU8(f,0);
    writeU32(f,NB_OS_VERSION);
  end
  else if (noteLen > 0) and (TargetKernel = KERNEL_OPENBSD) then
  begin
    writeU32(f,8);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_OPENBSD_IDENT }
    writeU8(f,79);writeU8(f,112);writeU8(f,101);writeU8(f,110);   { "OpenBSD", NUL }
    writeU8(f,66);writeU8(f,83);writeU8(f,68);writeU8(f,0);
    writeU32(f,0);
  end
  else if noteLen > 0 then
  begin
    writeU32(f,8);writeU32(f,4);writeU32(f,1);   { namesz, descsz, NT_FREEBSD_ABI_TAG }
    writeU8(f,70);writeU8(f,114);writeU8(f,101);writeU8(f,101);   { "FreeBSD", NUL }
    writeU8(f,66);writeU8(f,83);writeU8(f,68);writeU8(f,0);
    writeU32(f,FB_ABI_OSRELDATE);
  end;

  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  if DataFileLen > 0 then OutWrite(f, Data, 0, DataFileLen);
  if (TargetKernel = KERNEL_OPENBSD) and not KernelLibc then
  begin
    addr := ObsdPinVA(codeOffset, 'ObRawA');
    for i := 1 to OB_SYS_MAXSYSCALL - 1 do
    begin
      if i = OB_SYS_TFORK then writeU32(f, ObsdPinVA(codeOffset, 'ObTforkA'))
      else writeU32(f, addr);
      writeU32(f, i);                      { {vaddr, sysno} }
    end;
  end;
  if doDebug then
  begin
    if DbgLen > 0 then OutWrite(f, DbgBuf, 0, DbgLen);
    for i := 1 to padN do writeU8(f,0);
    DbgWriteShdrTable(f, entry, dataBase, bssBase, codeOffset, dbgFileBase);
  end;
  sysfchmod(f, 493); { chmod 755 }
  sysclose(f);
  if EmitMapFile then WriteMapFile(outPath, ImageBase, codeOffset);
end;
{$endif}

procedure writeELF32(const outPath: AnsiString);
{ Static i386 ET_EXEC writer (feature-target-i386). One PT_LOAD mapping the
  whole file at LOAD_ADDR32 — p_offset must equal p_vaddr mod pagesize, so
  offset 0 (the gen_arch_probe.py lesson). v1 constraints are enforced, not
  assumed: anything needing 64-bit-only fixup machinery is a hard error. }
var
  i, codeOffset, phnum: Integer;
  isDyn: Boolean;
  loadBase, dataBase, bssBase, entry, filesz, memsz, addr: Int64;
  doDebug: Boolean; dbgFileBase, shoff32, padN: Integer;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  { Weak-only imports collapse to a static link, and this must run BEFORE
    anything reads ExternalCount -- the PT_INTERP decision, isDyn, and
    PrepareDynamicData all do. See DropWeakOnlyImports for what a late call
    produced. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  DropWeakOnlyImports;
  isDyn := False;
  if (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) then
  begin
    if ExternalCount > 0 then isDyn := True;
  end;
  if (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) then
  begin
    { Neither backend emits a dynamic segment, so a `cdecl external` cannot be
      resolved — the restriction is real. Three things were wrong with SAYING
      so: it named esp32 for BOTH architectures, so `--target=riscv32` was told
      about a chip it was not targeting; it named no symbol, so the `in:` line
      pointed at whichever RTL unit happened to hold the first external
      (softfloat.pas) with nothing to grep for; and it did not say what to do.
      bug-a-a-riscv32-diagnostic-names-the-wrong-target

      A FOURTH, MEASURED 2026-09-02: it advised changing the TARGET when on
      xtensa the fix is almost always changing the PLATFORM or PROFILE, and
      that sent FOUR sessions in one evening to the conclusion that xtensa
      cannot compile ordinary programs. It cannot compile them in ONE
      configuration. Bare `--target=xtensa` defaults to the IDF profile, whose
      heap is newlib's (builtinheap.pas declares calloc/free external precisely
      so the IDF link resolves them) — so this fires on `hello.pas` too, and it
      fires on a build that is CORRECTLY configured and simply is not meant to
      become a standalone image here.

      That is why the advice now leads with the two configurations that produce
      a runnable image on this same target, and says what the IDF profile's
      externals are for. Suggesting a different target for a build whose only
      problem is that it is an IDF build is how a working target gets written
      off. The old text was never false — it was correct about something else,
      which is the failure mode that costs the most here. }
    if ExternalCount > 0 then
      ErrorNoPos('target ' + TargetDisplayName + ': external (dynamic) symbols are '
            + 'not supported on this target (first one: '
            + Procs[ExternalProc[0]].Name + '); this backend emits no dynamic '
            + 'segment. If you meant a HOSTED image, add --platform=posix (it '
            + 'uses syscalls and declares no externals, and is what the cross '
            + 'test suite runs under qemu); for a standalone bare-metal image '
            + 'add --esp-profile=bare. The default IDF profile''s externals are '
            + 'meant to be resolved by the IDF link, not by this writer — if '
            + 'that is what you want, link the object with the IDF toolchain '
            + 'rather than asking for a complete executable here. Otherwise '
            + 'link the dependency in statically, or build for a target that '
            + 'emits a dynamic segment (x86-64, i386, arm32, aarch64).');
    { @proc address fixups (ProcAddrFix) are 32-bit-absolute patched in place
      below and work for the bare ET_EXEC image on both riscv32 (auipc +
      inline literal) and xtensa (L32R inline literal) — each IR_PROCADDR
      emits a Patch32-friendly word. Method fixups remain unsupported. }
    { Method-address fixups (VMT slots in the data blob) use the generic
      PatchDataU64 loop below — 8-byte slots, 32-bit address in the low dword,
      same as i386/arm32. Nothing esp-specific remains. }
  end;

  { A bare-metal ESP image keeps the original SINGLE RWX PT_LOAD: it loads into
    SoC SRAM as one region, no loader enforces a second segment's permissions,
    and the split would cost a page of padding in a memory measured in hundreds
    of KB to buy nothing. Everything hosted gets code and data separated. }
  if EspBareBoot then
  begin
    phnum := 2;   { PT_LOAD (RWX) + PT_GNU_STACK }
    codeOffset := ESP_CODE_OFFSET32;
  end
  else
  begin
    phnum := 3;   { PT_LOAD code + PT_LOAD data + PT_GNU_STACK }
    codeOffset := CODE_OFFSET32;
  end;
  if isDyn then
  begin
    PrepareDynamicData32;          { appends interp/dynstr/dynsym/hash/rel/dynamic }
    phnum := 5;   { + PT_INTERP + PT_DYNAMIC }
    codeOffset := DYNAMIC_CODE_OFFSET32;
  end;
  { The read-only data segment for the hosted 32-bit targets, i386 and arm32 --
    the same layout as writeELF (RoLayoutPrepare), decided after the last
    append to Data[] (PrepareDynamicData32) and before anything resolves a data
    address. One more program header, so code starts 32 bytes later. Not the
    bare ESP image, which is one RWX region with nothing to enforce a second.
    feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
  RoLayoutPrepare(((TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32))
                  and (not EspBareBoot), ElfSegAlign);
  if RoSplitActive then
  begin
    Inc(phnum);
    codeOffset := codeOffset + PROG32_HEADER_SIZE;
  end;
  { See the same check in writeELF: the constant and the header count are one
    fact spelled twice, and drift produces an image that loads and lies. }
  if codeOffset <> ELF32_HEADER_SIZE + phnum * PROG32_HEADER_SIZE then
    ErrorNoPos('internal: CODE_OFFSET32 disagrees with the program-header count');
  { Bare-metal ESP image loads into the SoC SRAM (one RWX region under qemu);
    everything else uses the classic i386 ET_EXEC base. }
  if EspBareBoot then
  begin
    { the CHIP owns its load org, not the ISA — same values for the two chips
      the generic targets default to, so this is byte-identical for them.
      decide-esp-soc-axis-and-capability-table }
    loadBase := SocIramBase(TargetSoc);
  end
  else loadBase := LOAD_ADDR32;
  { NOT for a bare-metal ESP image: it loads into SoC SRAM measured in
    hundreds of KB, where 4 KiB is a real cost — and nothing is translating
    from that page there, so the hazard does not exist to be avoided. }
  { Unconditional, ESP included: the bare image skips the page pad, so this is
    the ONLY thing aligning its data -- and xtensa is the target that faults. }
  AlignCodeForData(codeOffset);
  if not EspBareBoot then PadCodeToPageBoundary(codeOffset);
  dataBase := loadBase + codeOffset + CodeLen;
  CheckDataBaseAligned(dataBase);
  { BSS holds word-sized globals laid out with AlignTo offsets, so the base
    itself must be aligned — Xtensa s32i/l32i (and strict RV32 cores) trap on
    misaligned word access. Code+data lengths are byte-granular, so pad. }
  bssBase  := AlignTo(DataVA(dataBase, DataLen), 8);
  { AsmEntryOff: .asm frontend `global <label>` entry override — always 0
    (inert) for every non-.asm compile, same contract as the x86-64 writers. }
  entry    := loadBase + codeOffset + AsmEntryOff;
  filesz   := codeOffset + CodeLen + DataFileLen;
  memsz    := (bssBase - loadBase) + BSSSize;
  CheckBareImageFitsSram(loadBase, memsz);
  { The vector table's alignment, asserted against the address the image
    ACTUALLY gets rather than the one codegen assumed. EmitBareVectorTableAfterDce
    padded using ESP_CODE_OFFSET32 and a per-chip base it read directly; this
    is the same number arrived at by the writer's own route, so if either the
    header count, the load base or the entry offset ever moves, the two
    disagree here instead of shipping a VECBASE whose low bits the hardware
    discards -- which is not a wrong table, it is a table at a DIFFERENT
    address, with no diagnostic anywhere. }
  if BareVecTableAt >= 0 then
  begin
    { The one link between the install (emitted while parsing) and the table
      (appended after DCE): the word the install loads gets the table's final
      virtual address here. }
    if BareVecBaseDataOff >= 0 then
      PatchDataU64(BareVecBaseDataOff, entry + BareVecTableAt);
    if ((entry + BareVecTableAt) mod ESP_BARE_VEC_ALIGN) <> 0 then
      ErrorNoPos('internal: the bare exception vector table landed at 0x'
        + IntToHexStr(entry + BareVecTableAt, 8) + ', which is not '
        + AIntToStr(ESP_BARE_VEC_ALIGN) + '-byte aligned; VECBASE would '
        + 'silently truncate it to a different address');
  end;
  { The riscv32 counterpart, and it guards a NARROWER window for a WIDER
    reason. mtvec's low two bits are a MODE field (0 Direct, 1 Vectored, 2-3
    reserved), so an unaligned handler does not land slightly wrong -- it
    selects a different dispatch mode AND a different base, from one write that
    the hardware accepts without complaint. Nothing aligns Procs[].BodyAddr, so
    this is asserted rather than assumed; if it ever fires the fix is to pad the
    handler's body, not to mask the bits here, because masking installs an
    address the source never named. }
  if (BareIsrProcIdx >= 0) and (TargetArch = TARGET_RISCV32) and EspBareBoot then
    if ((entry + Procs[BareIsrProcIdx].BodyAddr) mod 4) <> 0 then
      ErrorNoPos('internal: the `interrupt;` handler '
        + Procs[BareIsrProcIdx].Name + ' landed at 0x'
        + IntToHexStr(entry + Procs[BareIsrProcIdx].BodyAddr, 8)
        + ', which is not 4-byte aligned; mtvec would read its low bits as a '
        + 'MODE field and dispatch from a different address');

  { DWARF -g for the 32-bit hosted targets (i386/arm32). esp (bare/xtensa/riscv32)
    is excluded. Section headers placed past p_filesz, like the 64-bit path. }
  { Same one authority as the two 64-bit writers -- see the note there.
    `not EspBareBoot` STAYS. It is redundant today (compiler.pas:1702 halts
    unless the target is xtensa or riscv32, neither of which DbgArchSupported
    accepts), but "redundant" is a claim about a validation elsewhere, and
    deleting a live condition on the strength of one is a separate change
    needing its own proof. It costs a boolean.
    bug-a-the-dwarf-target-set-is-written-down-three-times-and-the-authority-is-dead-code }
  doDebug := DebugInfo and DbgArchSupported and (not EspBareBoot);
  shoff32 := 0;
  if doDebug then
  begin
    DbgBssBase := bssBase;
    DbgDataBase := dataBase;   { a data-resident global's DWARF location — DATA_SYM_BIAS }
    BuildDwarfSections(entry, CodeLen);
    dbgFileBase := filesz;
    shoff32 := dbgFileBase + DbgLen;
    padN := (4 - (shoff32 mod 4)) mod 4;
    shoff32 := shoff32 + padN;
  end;

  { Data fixups: 4-byte absolute on this target (EmitDataRef emitted 4 bytes). }
  for i := 0 to FixCount-1 do
  begin
    addr := DataVA(dataBase, Fixups[i].DataOff);
    Patch32(Fixups[i].CodePos, addr);
  end;

  { Global (BSS) fixups: 4-byte absolute, same as x86-64. }
  for i := 0 to GlobFixCount-1 do
  begin
    { A data-resident global (a typed const array baked into .data) carries a
      BIASED offset -- the one decode point for all of them, because every
      backend reaches a global through the same EmitGlobRef. See DATA_SYM_BIAS. }
    if SymOffIsData(GlobFix[i].BSSoff) then
      addr := DataVA(dataBase, SymOffDataPart(GlobFix[i].BSSoff))
    else
      addr := bssBase + BssRemap(GlobFix[i].BSSoff);
    { PCRel is never set on this path today -- EmitGlobRef's rewrite is guarded
      on TARGET_X86_64 and this writer serves i386 and arm32. Kept identical to
      the two 64-bit loops on purpose: three copies of one decision that differ
      is the shape that let a record-field elSize sit wrong for 2.5 months
      (eb3b51755). If a 32-bit PC-relative form is ever added, this loop is
      already the same shape and does not need finding. }
    if GlobFixPCRel[i] then
      Patch32(GlobFix[i].CodePos,
              addr - (LOAD_ADDR + codeOffset + GlobFix[i].CodePos + 4
                      + GlobFixTrail[i]))
    else
      Patch32(GlobFix[i].CodePos, addr);
  end;

  { @proc: 32-bit absolute code address (i386 `mov eax,imm32` / arm32 literal
    word) patched in place. }
  for i := 0 to ProcAddrFixCount-1 do
  begin
    addr := entry + Procs[ProcAddrFix[i].ProcIdx].BodyAddr;
    Patch32(ProcAddrFix[i].CodePos, addr);
  end;

  { Method-pointer fixups: patch the 32-bit code address into each VMT slot
    (data blob). Slots are 8 bytes; the address fits in the low dword, the high
    dword stays zero (PatchDataU64 writes the full Int64 and addr < 2^32). The
    esp32 targets are still rejected by the guard above. }
  for i := 0 to MethodFixCount-1 do
    PatchDataU64(MethodFixups[i].DataPos, entry + Procs[MethodFixups[i].ProcIdx].BodyAddr);

  { Data->data pointer relocations (RTTI/layout blobs). Slots are 8 bytes; the
    32-bit absolute target fits in the low dword, high dword stays zero. }
  for i := 0 to DataPtrFixCount-1 do
    PatchDataPtr(DataPtrFix[i].DataPos, DataVA(dataBase, DataPtrFix[i].TargetOff));

  { Self-relative data words (target - pos; RTTI typeRef/baseTypeRef) were
    computed at emission against the unsplit image -- recompute them. Identity
    without the split. }
  for i := 0 to DataRelFixCount-1 do
    PatchDataI32(DataRelFixPos[i],
                 Integer(DataRemap(DataRelFixTarget[i]) - DataRemap(DataRelFixPos[i])));

  { Dynamic externals: point each FF/14/25 indirect call at its GOT slot VA, and
    fill the dynamic-section absolute pointers (STRTAB/SYMTAB/HASH/REL).

    THE CALL-SITE LOOP RUNS EITHER WAY; only the dynamic TABLES are conditional,
    and this is the 32-bit sibling of the same fix in ApplyImageFixups -- found
    by running the i386 row, not by reading. DynCallCount is the count of emitted
    indirect-call sites and does not follow isDyn: a weak-only program collapses
    to a static link (DropWeakOnlyImports), so isDyn goes False while the call
    sites remain, and each one keeps the placeholder operand codegen wrote. The
    GOT slot is correctly zero; the operand naming it is not, so `@f` answers
    garbage instead of nil and a correctly guarded `if @f <> nil` calls into it.
    Measured 2026-09-14: test_weakexternal_absent segfaults on i386 with this
    loop inside the guard and passes with it outside.
    feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  for i := 0 to DynCallCount-1 do
  begin
    addr := DataVA(dataBase, ExternalGotOff[DynCallExtIdx[i]]);
    if TargetArch = TARGET_ARM32 then
    begin
      { movw ip,#lo16 ; movt ip,#hi16 — A2 encoding imm4:imm12 fields. }
      Patch32(DynCallCodePos[i],
        Integer($E3000000) or ((Code[DynCallCodePos[i] + 1] and $F0) shl 8) or   { ip or lr }
        (((addr and $F000) shl 4) or (addr and $FFF)));
      Patch32(DynCallCodePos[i] + 4,
        Integer($E3400000) or ((Code[DynCallCodePos[i] + 5] and $F0) shl 8) or
        ((((addr shr 16) and $F000) shl 4) or ((addr shr 16) and $FFF)));
    end
    else
      Patch32(DynCallCodePos[i], addr);   { i386 call dword [abs32] operand }
  end;
  if isDyn then
    PatchDynamicData32(dataBase);
  RoPermuteData;   { LAST: every patch above wrote Data[] at old positions }

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF32 ehdr (52 bytes) }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,1);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 32, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,2);
  if TargetArch = TARGET_ARM32 then writeU16(f,40)
  else if TargetArch = TARGET_RISCV32 then writeU16(f,243)
  else if TargetArch = TARGET_XTENSA then writeU16(f,94)
  else writeU16(f,3);
  writeU32(f,1);            { ET_EXEC, EM_ARM/EM_386 }
  writeU32(f,entry);writeU32(f,ELF32_HEADER_SIZE);writeU32(f,shoff32);
  if TargetArch = TARGET_ARM32 then writeU32(f,$05000000) else writeU32(f,0);
  writeU16(f,ELF32_HEADER_SIZE);writeU16(f,PROG32_HEADER_SIZE);
  if doDebug then
  begin
    writeU16(f,phnum);writeU16(f,40);writeU16(f,9);writeU16(f,8); { shentsize=40, shnum=9, shstrndx=8 }
  end
  else
  begin
    writeU16(f,phnum);writeU16(f,0);writeU16(f,0);writeU16(f,0);
  end;

  { phdr32 (32 bytes each). The ESP bare image is one RWX segment covering the
    whole file, as it has always been; every hosted image is code R+X then
    data+bss R+W. }
  if EspBareBoot then
  begin
    writeU32(f,1);writeU32(f,0);                        { PT_LOAD, offset 0 }
    writeU32(f,loadBase);writeU32(f,loadBase);
    writeU32(f,filesz);writeU32(f,memsz);
    writeU32(f,7);writeU32(f,$1000);                    { flags RWX, align }
  end
  else
  begin
    writeU32(f,1);writeU32(f,0);                        { PT_LOAD, offset 0 }
    writeU32(f,loadBase);writeU32(f,loadBase);
    writeU32(f,codeOffset + CodeLen);writeU32(f,codeOffset + CodeLen);
    writeU32(f,5);writeU32(f,ElfSegAlign);              { flags R+X }
    if RoSplitActive then
    begin
      writeU32(f,1);writeU32(f,codeOffset + CodeLen);   { PT_LOAD, read-only data }
      writeU32(f,dataBase);writeU32(f,dataBase);
      writeU32(f,RoImageLen);writeU32(f,RoImageLen);
      writeU32(f,4);writeU32(f,ElfSegAlign);            { flags R }
    end;
    writeU32(f,1);writeU32(f,codeOffset + CodeLen + DataRwFilePos); { PT_LOAD, data offset }
    writeU32(f,DataRwVA(dataBase));writeU32(f,DataRwVA(dataBase));
    writeU32(f,DataFileLen - DataRwFilePos);
    writeU32(f,(bssBase - DataRwVA(dataBase)) + BSSSize);
    writeU32(f,6);writeU32(f,ElfSegAlign);              { flags R+W, no X }
  end;
  if isDyn then
  begin
    { PT_INTERP (R): the dynamic loader path. }
    writeU32(f,3);                                      { p_type = PT_INTERP }
    writeU32(f,codeOffset + CodeLen + DataFilePos(DynamicInterpOff)); { p_offset }
    writeU32(f,DataVA(dataBase, DynamicInterpOff));     { p_vaddr }
    writeU32(f,DataVA(dataBase, DynamicInterpOff));     { p_paddr }
    writeU32(f,DynamicInterpSize);                      { p_filesz }
    writeU32(f,DynamicInterpSize);                      { p_memsz }
    writeU32(f,4);writeU32(f,1);                        { flags=R, align }
    { PT_DYNAMIC (RW). }
    writeU32(f,2);                                      { p_type = PT_DYNAMIC }
    writeU32(f,codeOffset + CodeLen + DataFilePos(DynamicOff)); { p_offset }
    writeU32(f,DataVA(dataBase, DynamicOff));           { p_vaddr }
    writeU32(f,DataVA(dataBase, DynamicOff));           { p_paddr }
    writeU32(f,DynamicSize);                            { p_filesz }
    writeU32(f,DynamicSize);                            { p_memsz }
    writeU32(f,6);writeU32(f,4);                        { flags=RW, align }
  end;
  { PT_GNU_STACK (RW, no X): see bug-elf-missing-pt-gnu-stack. }
  writeU32(f,$6474E551);                                { p_type }
  writeU32(f,0);writeU32(f,0);writeU32(f,0);            { offset, vaddr, paddr }
  writeU32(f,0);writeU32(f,0);                          { filesz, memsz }
  writeU32(f,6);writeU32(f,$10);                        { flags=RW, align }

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  if DataFileLen > 0 then Blockwrite(f,Data[0],DataFileLen);
  if doDebug then
  begin
    if DbgLen > 0 then Blockwrite(f,DbgBuf[0],DbgLen);
    for i := 1 to padN do writeU8(f,0);
    DbgWriteShdrTable32(f, entry, dataBase, bssBase, codeOffset, dbgFileBase);
  end;
  Close(f);
  FpChmod(outPath,&755);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  if DataFileLen > 0 then OutWrite(f, Data, 0, DataFileLen);
  if doDebug then
  begin
    if DbgLen > 0 then OutWrite(f, DbgBuf, 0, DbgLen);
    for i := 1 to padN do writeU8(f,0);
    DbgWriteShdrTable32(f, entry, dataBase, bssBase, codeOffset, dbgFileBase);
  end;
  sysfchmod(f, 493); { chmod 755 }
  sysclose(f);
{$endif}
  { The 32-bit writer emitted no map at all, so `--map` was silently a no-op for
    i386, arm32, riscv32 and xtensa -- the four targets with NO other route to a
    symbol, since --emit-obj refuses on three of them. A guest core's PC was
    therefore unresolvable by construction
    (bug-a-no-cross-target-can-build-the-compiler-itself). }
  if EmitMapFile then WriteMapFile(outPath, loadBase, codeOffset);
end;

function CodePosToIramOff(cp: Integer): Integer;
{ If cp falls inside an iram proc's body range, return its offset within
  .iram1.text; otherwise -1 (the position stays in flash .text). }
var i: Integer;
begin
  Result := -1;
  for i := 0 to ProcCount-1 do
    if ProcIram[i] and (Procs[i].BodyAddr >= 0) and
       (cp >= Procs[i].BodyAddr) and (cp < ProcBodyEnd[i]) then
    begin
      Result := ObjProcIramOff[i] + (cp - Procs[i].BodyAddr);
      Exit;
    end;
end;

{ ===== The read-only split in an ESP-IDF relocatable object =====
  An object has no segments, so the read-only pieces go into their own SECTION,
  .rodata, and the linker script decides where it lives. ESP-IDF's puts .rodata
  in flash (DROM), which is the reason for doing this at all: every byte moved
  there is a byte of SRAM given back. The layout is RoLayoutPrepare's with no
  VA shift: RO pieces at [0, RoImageLen) and RW pieces from RwFileStart, and
  one Data[] write covers both, because the gap between them is zero filler.

  After that, a data offset is a (section, offset) PAIR, and every relocation
  these writers emit against Data[] goes through ObjDataSym/ObjDataOff. Where
  the relocated word itself sits in RO, it belongs in .rela.rodata. gcc emits
  exactly that on both ISAs (xtensa-esp-elf-gcc 15.2.0 and riscv32, measured),
  so a read-only section that carries relocations is ordinary in an IDF build. }
function ObjDataIsRo(o: Integer): Boolean;
begin
  Result := RoSplitActive and (o >= 0) and (o < DataLen) and RoPieceIsRo[RoPieceOf(o)];
end;

{ The offset within the section ObjDataSym names. }
function ObjDataOff(o: Integer): Integer;
begin
  Result := Integer(DataRemap(o));
  if RoSplitActive and (not ObjDataIsRo(o)) then Result := Result - RwFileStart;
end;

function ObjDataSym(o, dataSym, roSym: Integer): Integer;
begin
  if ObjDataIsRo(o) then Result := roSym else Result := dataSym;
end;

{ Size of the .data section. }
function ObjRwLen: Integer;
begin
  if RoSplitActive then Result := RwFileEnd - RwFileStart else Result := DataLen;
end;

{ How many data-resident relocations (DataPtrFix, MethodFixups) land in the RO
  part, or in the RW part. }
function ObjDataRelocCount(wantRo: Boolean): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to DataPtrFixCount-1 do
    if ObjDataIsRo(DataPtrFix[i].DataPos) = wantRo then Inc(Result);
  for i := 0 to MethodFixCount-1 do
    if ObjDataIsRo(MethodFixups[i].DataPos) = wantRo then Inc(Result);
  { the baked C initialisers; only the ESP writers call this }
  for i := 0 to CDRCount-1 do
    if ObjDataIsRo(CDRPos[i]) = wantRo then Inc(Result);
end;

{ Fold RoAddS/RoAddE[0..RoAddCount) -- ascending, outside every existing
  range -- into the RO list. The existing blocks keep their ends, derived as
  ObjRoKeepIramLiteralsWritable derives them (a block ends at the next start
  inside its range, or at the range's end); the list is rebuilt in ascending
  order with the new ranges interleaved by start. }
procedure RoMergeAdded;
var i, k, r, n: Integer;
    entS, entE: array of Integer;
begin
  if RoAddCount = 0 then Exit;
  n := RoEntryCount;
  SetLength(entS, n + 1);
  SetLength(entE, n + 1);
  r := 0;
  for k := 0 to n - 1 do
  begin
    while RoRangeEnd[r] <= RoEntryStart[k] do Inc(r);
    entS[k] := RoEntryStart[k];
    if (k + 1 < n) and (RoEntryStart[k + 1] < RoRangeEnd[r]) then
      entE[k] := RoEntryStart[k + 1]
    else
      entE[k] := RoRangeEnd[r];
  end;
  RoRangeCount := 0;
  RoEntryCount := 0;
  i := 0; k := 0;
  while (i < n) or (k < RoAddCount) do
  begin
    if (k >= RoAddCount) or ((i < n) and (entS[i] < RoAddS[k])) then
    begin
      RoRangeAdd(entS[i], entE[i]);
      Inc(i);
    end
    else
    begin
      RoRangeAdd(RoAddS[k], RoAddE[k]);
      Inc(k);
    end;
  end;
  RoAddCount := 0;
end;

procedure RoAddPush(a, b: Integer);
begin
  if RoAddCount >= Length(RoAddS) then
  begin
    SetLength(RoAddS, 2 * RoAddCount + 16);
    SetLength(RoAddE, 2 * RoAddCount + 16);
  end;
  RoAddS[RoAddCount] := a;
  RoAddE[RoAddCount] := b;
  Inc(RoAddCount);
end;

{ Class RTTI to .rodata in an ESP object, when nothing can read it with the
  flash cache off. RoRttiWanted keeps it writable on --emit-obj because an
  ISR calling a virtual method reads the VMT through an instance -- no fixup
  for ObjRoKeepIramLiteralsWritable to see. But that needs an `iram;` (or
  `interrupt;`) routine: without one, every pxx routine is itself in flash and
  already needs the cache, so a VMT beside it costs nothing new. Then the
  recorded candidates (RttiRoMark) join the RO ranges -- about 2 KB of SRAM in
  a program that only has the RTL's built-in classes.

  A self-relative word (AddDataRelFix) must not span the two sections, so a
  candidate tied by one to data that stays writable stays writable too,
  iterated until nothing changes. The merged list is rebuilt in ascending
  order, existing blocks and candidates interleaved by start. }
procedure ObjRoAdoptRttiCandidates;
var i, k, a, b: Integer;
    keep: array of Boolean;
    changed, roP, roT: Boolean;

  function CandAt(x: Integer): Integer;
  var l, h, m: Integer;
  begin
    Result := -1;
    l := 0; h := RttiRoCandCount - 1;
    while l <= h do
    begin
      m := (l + h) div 2;
      if x < RttiRoCandStart[m] then h := m - 1
      else if x >= RttiRoCandEnd[m] then l := m + 1
      else begin Result := m; Exit; end;
    end;
  end;

  function BaseRoAt(x: Integer): Boolean;
  var l, h, m: Integer;
  begin
    Result := False;
    l := 0; h := RoRangeCount - 1;
    while l <= h do
    begin
      m := (l + h) div 2;
      if x < RoRangeStart[m] then h := m - 1
      else if x >= RoRangeEnd[m] then l := m + 1
      else begin Result := True; Exit; end;
    end;
  end;

begin
  if NoRoData or (RttiRoCandCount = 0) then Exit;
  for i := 0 to ProcCount - 1 do
    if (Procs[i].BodyAddr >= 0) and
       (((i < Length(ProcIram)) and ProcIram[i]) or
        ((i < Length(ProcIsInterrupt)) and ProcIsInterrupt[i])) then Exit;

  SetLength(keep, RttiRoCandCount);
  for k := 0 to RttiRoCandCount - 1 do keep[k] := True;
  repeat
    changed := False;
    for i := 0 to DataRelFixCount - 1 do
    begin
      a := CandAt(DataRelFixPos[i]);
      b := CandAt(DataRelFixTarget[i]);
      roP := BaseRoAt(DataRelFixPos[i]) or ((a >= 0) and keep[a]);
      roT := BaseRoAt(DataRelFixTarget[i]) or ((b >= 0) and keep[b]);
      if roP <> roT then
      begin
        if (a >= 0) and keep[a] then begin keep[a] := False; changed := True; end;
        if (b >= 0) and keep[b] then begin keep[b] := False; changed := True; end;
      end;
    end;
  until not changed;

  RoAddCount := 0;
  for k := 0 to RttiRoCandCount - 1 do
    if keep[k] then RoAddPush(RttiRoCandStart[k], RttiRoCandEnd[k]);
  RoMergeAdded;
end;

{ A literal an `iram;` routine references directly stays in .data.
  `iram;` exists for code that runs while the flash cache is OFF -- an ISR
  registered IRAM-safe runs during flash writes -- and IDF's linker script puts
  .rodata in flash, so a literal there faults on exactly the path the
  directive promises. test_esp_isr_register's handler passes a format string
  to esp_rom_printf, which is that case. C has the same rule and makes the
  programmer spell it (DRAM_STR); here the compiler can see the reference, so
  it keeps the block writable itself. Only DIRECT references: a table in .data
  pointing at a .rodata literal is still read through flash, as in C.
  A block is RoEntryStart[k] up to the next start in its range or the range's
  end; the range list is rebuilt from the blocks that stay. }
procedure ObjRoKeepIramLiteralsWritable;
var i, k, r, lo, hi, mid, o: Integer;
    entEnd: array of Integer;
    keep: array of Boolean;
    any: Boolean;
begin
  if NoRoData or (RoEntryCount = 0) then Exit;
  any := False;
  for i := 0 to FixCount-1 do
    if CodePosToIramOff(Fixups[i].CodePos) >= 0 then any := True;
  if not any then Exit;
  SetLength(entEnd, RoEntryCount);
  SetLength(keep, RoEntryCount);
  r := 0;
  for k := 0 to RoEntryCount-1 do
  begin
    while RoRangeEnd[r] <= RoEntryStart[k] do Inc(r);
    if (k + 1 < RoEntryCount) and (RoEntryStart[k + 1] < RoRangeEnd[r]) then
      entEnd[k] := RoEntryStart[k + 1]
    else
      entEnd[k] := RoRangeEnd[r];
    keep[k] := True;
  end;
  for i := 0 to FixCount-1 do
    if CodePosToIramOff(Fixups[i].CodePos) >= 0 then
    begin
      o := Fixups[i].DataOff;
      lo := 0; hi := RoEntryCount - 1;
      while lo < hi do
      begin
        mid := (lo + hi + 1) div 2;
        if RoEntryStart[mid] <= o then lo := mid else hi := mid - 1;
      end;
      if (RoEntryStart[lo] <= o) and (o < entEnd[lo]) then keep[lo] := False;
    end;
  RoRangeCount := 0;
  for k := 0 to RoEntryCount-1 do
    if keep[k] then RoRangeAppend(RoEntryStart[k], entEnd[k]);
end;

{ Decide the split for an ESP object and settle everything it moves. Must run
  after the last append to Data[] and before anything is written. The
  self-relative words (AddDataRelFix) were computed at emission against the
  unsplit image. Their two ends must share a section: a distance across two
  sections is decided by the linker, and no 32-bit word written here could
  hold it. Permutes Data[] into file order LAST, after those patches, which
  are at old positions. }
procedure ObjRoAdoptDeadTypedConsts; forward;   { body after ObjDataIsExport }

{ An unreferenced string literal takes no room in an ESP object.
  InternStr writes every literal into Data[] the moment it is parsed, and
  nothing ever took one out: the literals of a routine the DCE dropped, and
  every `external name 'x'` (the name goes into the symbol table, never into
  the image), were all carried into .rodata -- flash on ESP.

  Live is any reference into the literal's whole entry [EntryStart, EntryEnd)
  -- the same four tables, read after DceRun compacted them, that
  ObjRoAdoptDeadTypedConsts trusts: a code reference (Fixups, GlobFix), a data
  word pointing into it or stored in it (DataPtrFix), a self-relative word at
  either end (DataRelFix). Anything else that addressed one in a relocatable
  object would need a relocation, and every relocation goes through
  ObjDataOff -> DataRemap, which refuses an offset inside a dropped piece. So
  a reference this misses is a compile-time internal error, not a wrong
  address.

  Only a literal wholly inside one read-only range is dropped (one kept
  writable for an IRAM routine is referenced anyway). riscv32/xtensa
  --emit-obj --platform=esp, the same gate as the DCE's class-slot and
  kind-arm cuts. PXXDBG=a.datamap prints the total. }
procedure ObjRoDropDeadStrings;
var hit, svlDeadAt: array of Boolean;
    svlDead: array of Boolean;
    mS, mE: array of Integer;
    i, r, a, e, x, n, bytes, k, m, j, nSvl, bSvl: Integer;
    live: Boolean;

  procedure MarkRef(o: Integer);
  begin
    if (o >= 0) and (o < DataLen) then hit[o] := True;
  end;

begin
  RoDropCount := 0;
  if NoRoData or (not EmitObjMode) or (TargetPlatform <> PLATFORM_ESP) or
     not ((TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA)) then Exit;
  SetLength(hit, DataLen + 1);
  for i := 0 to DataLen do hit[i] := False;
  for i := 0 to FixCount - 1 do MarkRef(Fixups[i].DataOff);
  for i := 0 to GlobFixCount - 1 do
    if SymOffIsData(GlobFix[i].BSSoff) then MarkRef(SymOffDataPart(GlobFix[i].BSSoff));
  { A static variant literal (IRStaticVariantLit, ir.inc) is live only through
    the code that takes its address, so it is decided HERE, from the code
    references alone, before the data words are marked: a dead slot's own
    DataPtrFix (its string payload) must not keep that string alive, and it
    must leave the table, or the writer would relocate into a dropped piece. }
  SetLength(svlDead, IRSvlCount + 1);
  SetLength(svlDeadAt, DataLen + 1);
  for i := 0 to DataLen do svlDeadAt[i] := False;
  for k := 0 to IRSvlCount - 1 do
  begin
    svlDead[k] := True;
    for x := IRSvlOff[k] to IRSvlOff[k] + 15 do
      if hit[x] then svlDead[k] := False;
    if svlDead[k] then
      for x := IRSvlOff[k] to IRSvlOff[k] + 15 do svlDeadAt[x] := True;
  end;
  m := 0;
  for i := 0 to DataPtrFixCount - 1 do
    if not svlDeadAt[DataPtrFix[i].DataPos] then
    begin
      DataPtrFix[m] := DataPtrFix[i];
      Inc(m);
    end;
  DataPtrFixCount := m;
  for i := 0 to DataPtrFixCount - 1 do
  begin
    MarkRef(DataPtrFix[i].TargetOff);
    MarkRef(DataPtrFix[i].DataPos);
  end;
  for i := 0 to DataRelFixCount - 1 do
  begin
    MarkRef(DataRelFixPos[i]);
    MarkRef(DataRelFixTarget[i]);
  end;
  for i := 0 to MethodFixCount - 1 do MarkRef(MethodFixups[i].DataPos);
  { a C initialiser baked into .data (a freestanding object's
    `const char *g = "x";`) holds the literal's address in its slot }
  for i := 0 to CDRCount - 1 do
  begin
    MarkRef(CDRPos[i]);
    if CDRKind[i] = CDR_DATA then MarkRef(CDRTarget[i]);
  end;

  n := 0; bytes := 0;
  r := 0;
  for i := 0 to StrCount - 1 do
  begin
    a := Strs[i].EntryStart;
    e := Strs[i].EntryEnd;
    while (r < RoRangeCount) and (RoRangeEnd[r] <= a) do Inc(r);
    if r >= RoRangeCount then Break;
    if (RoRangeStart[r] > a) or (RoRangeEnd[r] < e) then Continue;
    live := False;
    x := a;
    while (not live) and (x < e) do
    begin
      if hit[x] then live := True;
      Inc(x);
    end;
    if live then Continue;
    if RoDropCount >= Length(RoDropS) then
    begin
      SetLength(RoDropS, 2 * RoDropCount + 64);
      SetLength(RoDropE, 2 * RoDropCount + 64);
    end;
    RoDropS[RoDropCount] := a;
    RoDropE[RoDropCount] := e;
    Inc(RoDropCount);
    Inc(n);
    bytes := bytes + (e - a);
  end;
  { the dead static variant literals, merged in: the piece builder walks
    RoDropS in ascending order, and both lists already are }
  SetLength(mS, RoDropCount + IRSvlCount + 1);
  SetLength(mE, RoDropCount + IRSvlCount + 1);
  m := 0; j := 0; nSvl := 0; bSvl := 0;
  r := 0;
  k := 0;
  while (j < RoDropCount) or (k < IRSvlCount) do
  begin
    if (k < IRSvlCount) and
       ((j >= RoDropCount) or (IRSvlOff[k] < RoDropS[j])) then
    begin
      a := IRSvlOff[k];
      e := a + 16;
      while (r < RoRangeCount) and (RoRangeEnd[r] <= a) do Inc(r);
      if svlDead[k] and (r < RoRangeCount) and
         (RoRangeStart[r] <= a) and (RoRangeEnd[r] >= e) then
      begin
        mS[m] := a; mE[m] := e; Inc(m);
        Inc(nSvl); bSvl := bSvl + 16;
      end;
      Inc(k);
    end
    else
    begin
      mS[m] := RoDropS[j]; mE[m] := RoDropE[j]; Inc(m);
      Inc(j);
    end;
  end;
  if m > Length(RoDropS) then
  begin
    SetLength(RoDropS, m);
    SetLength(RoDropE, m);
  end;
  for i := 0 to m - 1 do
  begin
    RoDropS[i] := mS[i];
    RoDropE[i] := mE[i];
  end;
  RoDropCount := m;
  if PxxDbgEnabled('a.datamap') then
  begin
    WriteLn('PXXDBG a.datamap   unreferenced string literals dropped: ', n, ' (', bytes, 'B)');
    WriteLn('PXXDBG a.datamap   unreferenced variant literals dropped: ', nSvl, ' (', bSvl, 'B)');
  end;
  { The fixed low block (INTBUF, '-', #10): a freestanding C object that
    never writes a number references none of it, and it sat ahead of the
    first user variable -- gcc's .data starts with that variable (Rainyday
    tests/xtensa/fixed.c checks its address). DataResvLen is 32 here, so the
    drop keeps every later offset's residue. }
  DataResvDrop := False;
  if DataResvLen > 0 then
  begin
    DataResvDrop := True;
    for i := 0 to DataResvLen - 1 do
      if hit[i] then DataResvDrop := False;
    if DataResvDrop and PxxDbgEnabled('a.datamap') then
      WriteLn('PXXDBG a.datamap   unreferenced fixed low block dropped: ', DataResvLen, 'B');
  end;
end;

function DataMapRoBytes(s, e: Integer): Integer;
{ a.datamap: how many bytes of Data[s..e) a RoRangeAdd marked read-only. The
  ranges stay in Data[] coordinates through RoPermuteData, so this is valid
  after the object is written. }
var r, a, b: Integer;
begin
  Result := 0;
  if (s < 0) or (e <= s) then Exit;
  for r := 0 to RoRangeCount - 1 do
  begin
    a := RoRangeStart[r]; if a < s then a := s;
    b := RoRangeEnd[r];   if b > e then b := e;
    if b > a then Result := Result + (b - a);
  end;
end;

procedure ObjRoPrepare;
var i, p, t: Integer;
begin
  ObjRoAdoptRttiCandidates;
  ObjRoAdoptDeadTypedConsts;
  ObjRoKeepIramLiteralsWritable;
  ObjRoDropDeadStrings;
  RoLayoutPrepare(True, 0);
  if not RoSplitActive then Exit;
  for i := 0 to DataRelFixCount-1 do
  begin
    p := DataRelFixPos[i];
    t := DataRelFixTarget[i];
    if ObjDataIsRo(p) <> ObjDataIsRo(t) then
      ErrorNoPos('internal: a self-relative data word spans .rodata and .data');
    PatchDataI32(p, ObjDataOff(t) - ObjDataOff(p));
  end;
  RoPermuteData;
end;

{ Bodies below, after the Obj*Is* predicates they call -- pxx prescans headers
  and the FPC seed does not, so a body placed here would build fine and fail
  only in the seed canary. }
procedure ObjPlanEspSymbols(numSectionSyms: Integer;
                            var strSize, numLocalProcs, numExportProcs,
                                numExportData, appMainOff, firstGlobal,
                                extSym0: Integer); forward;
{ The .symtab index of every defined proc, in the layout the HOSTED writers
  emit (writeELFRelX64General and its i386 sibling): null, three section syms,
  local procs, local data, then firstGlobal onward for the exported ones. The
  ESP writer has its own version of this inside ObjPlanEspSymbols because its
  symbol table is laid out differently; the two must not be merged by someone
  who notices they look alike.

  Split into a second pass for the same reason that one is: an exported proc's
  index depends on numLocalProcs AND numLocalData, neither of which is known
  until the first pass has counted them. Getting it wrong aims a call at the
  wrong symbol, which the linker resolves happily -- a wild jump, not an
  error -- so ObjCallFixIsRelocatable refuses anything it cannot index. }
function ObjEspImportCount: Integer; forward;
function ObjEspImportStrLen: Integer; forward;
function ObjEspImportSymForOff(bssOff: Integer; var addend: Integer): Integer; forward;
function ObjDataImportOrdinal(symIdx: Integer): Integer; forward;
function ObjDataIsReferenced(i: Integer): Boolean; forward;
function ObjEspProcIsExported(procIdx: Integer): Boolean; forward;

{ st_info for an imported VARIABLE's UND symbol: $10 GLOBAL NOTYPE, or $20 WEAK
  for a C `extern` declared __attribute__((weak)) -- the data twin of ObjExtBind.
  bug-c-a-weak-extern-object-is-a-strong-undefined-symbol }
function ObjDataImpBind(i: Integer): Byte;
begin
  if (i < Length(SymObjDataWeak)) and SymObjDataWeak[i] then ObjDataImpBind := $20
  else ObjDataImpBind := $10;
  { STT_TLS: ld refuses a TLS relocation against a non-TLS symbol }
  if (i < Length(SymElfTls)) and SymElfTls[i] then ObjDataImpBind := ObjDataImpBind or 6;
end;

function ObjExtBind(extIdx: Integer): Byte;
{ st_info for an imported function's UND symbol: $10 GLOBAL NOTYPE, or $20
  WEAK NOTYPE for a `weakexternal`. The dynamic writers already honoured the
  bit; the four --emit-obj writers wrote every import GLOBAL, so an object
  said the OPPOSITE of the source -- a required symbol where it asked for an
  optional one -- and the final link refused a program whose own `@f <> nil`
  test was written for exactly that absence. An undefined weak resolves to 0
  in a static link, which is the nil the caller tests for. }
begin
  if ProcWeakExternal[ExternalProc[extIdx]] then ObjExtBind := $20
  else ObjExtBind := $10;
end;

{ R_RISCV_CALL_PLT for an `auipc; jalr` external call (DynCallIsCall), else
  the 32-bit word relocation (R_RISCV_32 / R_XTENSA_32, both type 1). }
function DynCallRelType(i: Integer): Integer;
begin
  if DynCallIsCall[i] then Result := 19 else Result := 1;
end;

{ EF_RISCV_RVC when the object holds compressed instructions (--rv32-rvc);
  0 otherwise and on every other machine. }
function Rv32ObjEFlags: Cardinal;
begin
  if (TargetArch = TARGET_RISCV32) and RvcOn then Result := 1 else Result := 0;
end;

{ The ESP object writers' view of the C initialisers baked into .data
  (CStaticDataMode, which a freestanding ESP object turns on --
  EspFreestandingObj): each CDataReloc slot is one data word relocated with
  R_XTENSA_32 / R_RISCV_32 (type 1 on both). Section symbols differ between
  the two writers, so the caller passes them: text, iram text (-1 when the
  writer has none), data, bss, rodata.
  feature-xtensa-freestanding-objects-carry-the-idf-application-runtime }
{ NAMED DATA SECTIONS: a C global with __attribute__((section("x"))) in a
  freestanding ESP object (CApplyGlobalSection, cparser.inc) gets an ELF
  section of exactly that name, holding a copy of its bytes -- what gcc does,
  and what an IDF app descriptor in .rodata_desc needs (esp32s3.ld KEEPs it
  first in DROM). One section per variable; several of one name are legal in
  a relocatable object and ld concatenates them. The bytes keep a dead twin in
  .data, as an IRAM routine keeps one in .text, so no Data[] offset moves;
  every reference to the variable relocates against its own section instead
  (ObjEspDataRef). Only writeELF32RelIram emits them: writeELF32Rel routes
  there when ObjNsCount > 0.
  feature-c-section-attribute-on-esp }
var
  ObjNsSym, ObjNsOff, ObjNsLen, ObjNsFileOff, ObjNsNameOff: array of Integer;
  ObjNsCount, ObjNsSym0, ObjNsShndx0: Integer;

procedure ObjNsCollect;
var i, k: Integer;
  procedure ObjNsRefuseIn(pos: Integer);
  var j: Integer;
  begin
    for j := 0 to ObjNsCount - 1 do
      if (pos >= ObjNsOff[j]) and (pos < ObjNsOff[j] + ObjNsLen[j]) then
        ErrorNoPos('C global ' + Syms[ObjNsSym[j]].Name + ' in section "' +
                   SymSectionName[ObjNsSym[j]] + '" holds an address, and a named' +
                   ' data section carries no relocations yet -- keep pointers out of it');
  end;
begin
  ObjNsCount := 0;
  if not EspFreestandingObj then Exit;
  for i := 0 to SymCount - 1 do
    if (i < Length(SymSectionName)) and (SymSectionName[i] <> '') and
       SymOffIsData(Syms[i].Offset) and (SymAllocSize[i] > 0) then
    begin
      if ObjNsCount >= Length(ObjNsSym) then
      begin
        SetLength(ObjNsSym, ObjNsCount + 16); SetLength(ObjNsOff, ObjNsCount + 16);
        SetLength(ObjNsLen, ObjNsCount + 16); SetLength(ObjNsFileOff, ObjNsCount + 16);
        SetLength(ObjNsNameOff, ObjNsCount + 16);
      end;
      ObjNsSym[ObjNsCount] := i;
      ObjNsOff[ObjNsCount] := SymOffDataPart(Syms[i].Offset);
      ObjNsLen[ObjNsCount] := SymAllocSize[i];
      Inc(ObjNsCount);
    end;
  if ObjNsCount = 0 then Exit;
  for k := 0 to DataPtrFixCount - 1 do ObjNsRefuseIn(DataPtrFix[k].DataPos);
  for k := 0 to MethodFixCount - 1 do ObjNsRefuseIn(MethodFixups[k].DataPos);
  for k := 0 to CDRCount - 1 do ObjNsRefuseIn(CDRPos[k]);
end;

function ObjNsOf(o: Integer): Integer;
var k: Integer;
begin
  Result := -1;
  for k := 0 to ObjNsCount - 1 do
    if (o >= ObjNsOff[k]) and (o < ObjNsOff[k] + ObjNsLen[k]) then begin Result := k; Exit; end;
end;

{ symbol + addend for a reference to Data[] offset o }
procedure ObjEspDataRef(o, sData, sRo: Integer; var sym: Integer; var addend: Int64);
var k: Integer;
begin
  k := ObjNsOf(o);
  if k >= 0 then
  begin
    sym := ObjNsSym0 + k;
    addend := o - ObjNsOff[k];
  end
  else
  begin
    sym := ObjDataSym(o, sData, sRo);
    addend := ObjDataOff(o);
  end;
end;

{ .BSS WITHOUT THE IMPORTS' STORAGE. A C global every declaration of which
  said `extern` (ObjDataIsImport) got a .bss slot at parse time -- the fold
  that makes it an import runs only here, after every declaration is seen --
  and every reference to it relocates against its UND symbol. The slot was
  dead, and it was in EVERY object that included the header: Gibux's 61
  ESP32-S3 objects carried 1.9 MB of .bss against gcc's 120 KB, on a chip with
  512 KB of SRAM. The ESP writers now cut those ranges out: each live offset
  moves down by the cut bytes below it. Cuts are whole 16-byte granules
  (ObjBssGran), so every shift is a multiple of 16 and no surviving variable
  loses its alignment; a small import costs at most its granule remainders.
  bug-c-extern-declarations-get-bss-in-every-object }
const ObjBssGran = 16;
var
  ObjBssCutOff, ObjBssCutLen: array of Integer;
  ObjBssCutCount, ObjBssCutTotal: Integer;


procedure ObjBssPlan;
var i, j, lo, hi, t: Integer;
  procedure ObjBssAddCut(a, b: Integer);
  begin
    if ObjBssCutCount >= Length(ObjBssCutOff) then
    begin
      SetLength(ObjBssCutOff, ObjBssCutCount + 64);
      SetLength(ObjBssCutLen, ObjBssCutCount + 64);
    end;
    ObjBssCutOff[ObjBssCutCount] := a;
    ObjBssCutLen[ObjBssCutCount] := b - a;
    Inc(ObjBssCutCount);
  end;
begin
  ObjBssCutCount := 0;
  ObjBssCutTotal := 0;
  for i := 0 to SymCount - 1 do
    if ObjDataIsImport(i) and (not SymOffIsData(Syms[i].Offset)) and
       (Syms[i].Offset >= 0) and (SymAllocSize[i] > 0) then
    begin
      lo := AlignTo(Syms[i].Offset, ObjBssGran);
      hi := ((Syms[i].Offset + SymAllocSize[i]) div ObjBssGran) * ObjBssGran;
      if hi > BSSSize then hi := (BSSSize div ObjBssGran) * ObjBssGran;
      if hi > lo then ObjBssAddCut(lo, hi);
    end;
  { sort by offset, then merge overlaps (two names folded onto one slot) }
  for i := 1 to ObjBssCutCount - 1 do
  begin
    j := i;
    while (j > 0) and (ObjBssCutOff[j - 1] > ObjBssCutOff[j]) do
    begin
      t := ObjBssCutOff[j]; ObjBssCutOff[j] := ObjBssCutOff[j - 1]; ObjBssCutOff[j - 1] := t;
      t := ObjBssCutLen[j]; ObjBssCutLen[j] := ObjBssCutLen[j - 1]; ObjBssCutLen[j - 1] := t;
      Dec(j);
    end;
  end;
  j := 0;
  for i := 0 to ObjBssCutCount - 1 do
    if (j > 0) and (ObjBssCutOff[i] <= ObjBssCutOff[j - 1] + ObjBssCutLen[j - 1]) then
    begin
      if ObjBssCutOff[i] + ObjBssCutLen[i] > ObjBssCutOff[j - 1] + ObjBssCutLen[j - 1] then
        ObjBssCutLen[j - 1] := ObjBssCutOff[i] + ObjBssCutLen[i] - ObjBssCutOff[j - 1];
    end
    else
    begin
      ObjBssCutOff[j] := ObjBssCutOff[i];
      ObjBssCutLen[j] := ObjBssCutLen[i];
      Inc(j);
    end;
  ObjBssCutCount := j;
  for i := 0 to ObjBssCutCount - 1 do ObjBssCutTotal := ObjBssCutTotal + ObjBssCutLen[i];
end;

{ a live .bss offset, after the cuts below it }
function ObjBssOff(o: Integer): Integer;
var k: Integer;
begin
  Result := o;
  for k := 0 to ObjBssCutCount - 1 do
    if ObjBssCutOff[k] + ObjBssCutLen[k] <= o then Result := Result - ObjBssCutLen[k];
end;

function ObjProcIsDefined(procIdx: Integer): Boolean; forward;
procedure ObjEspCdrRel(i, extSym0, sText, sIram, sData, sBss, sRo: Integer;
                       var sym: Integer; var addend: Int64);
var p, k: Integer; rel: Int64;
begin
  addend := CDRAddend[i];
  p := CDRTarget[i];
  case CDRKind[i] of
    CDR_DATA:
      begin
        ObjEspDataRef(p, sData, sRo, sym, rel);
        addend := addend + rel;
      end;
    CDR_PROC:
      if ObjProcIsDefined(p) then
      begin
        if (sIram >= 0) and ProcIram[p] then
        begin
          sym := sIram;
          addend := addend + ObjProcIramOff[p];
        end
        else
        begin
          sym := sText;
          addend := addend + Procs[p].BodyAddr;
        end;
      end
      else
      begin
        sym := -1;
        for k := 0 to ExternalCount - 1 do
          if ExternalProc[k] = p then sym := extSym0 + k;
        if sym < 0 then
          ErrorNoPos('internal: a C initialiser names ' + Procs[p].Name +
                     ', which has neither a body nor an import (CRegisterCDataImports)');
      end;
  else
    if ObjDataIsImport(p) then
      sym := extSym0 + ExternalCount + ObjDataImportOrdinal(p)
    else if SymOffIsData(Syms[p].Offset) then
    begin
      ObjEspDataRef(SymOffDataPart(Syms[p].Offset), sData, sRo, sym, rel);
      addend := addend + rel;
    end
    else
    begin
      sym := sBss;
      addend := addend + ObjBssOff(Syms[p].Offset);
    end;
  end;
end;

{ A data symbol this object defines: in .data (or .rodata) when the C
  initialiser placed it there, else in .bss. }
procedure ObjEspDataSymLoc(i, shData, shBss, shRo: Integer; var shndx, value: Integer);
var k: Integer;
begin
  k := -1;
  if SymOffIsData(Syms[i].Offset) then k := ObjNsOf(SymOffDataPart(Syms[i].Offset));
  if k >= 0 then
  begin
    shndx := ObjNsShndx0 + k;
    value := SymOffDataPart(Syms[i].Offset) - ObjNsOff[k];
  end
  else if SymOffIsData(Syms[i].Offset) then
  begin
    if ObjDataIsRo(SymOffDataPart(Syms[i].Offset)) then shndx := shRo else shndx := shData;
    value := ObjDataOff(SymOffDataPart(Syms[i].Offset));
  end
  else
  begin
    shndx := shBss;
    value := ObjBssOff(Syms[i].Offset);
  end;
end;

{ XTENSA LITERAL TABLE (.xt.lit): the ranges of .text / .iram1.text that are
  literal words, as gcc's objects carry. ld needs it to accept a dynamic
  relocation in a read-only section: linking a PIE (-pie, as Gibux's user
  programs are linked, tests/xtensa/prog.ld) turns every R_XTENSA_32 into
  R_XTENSA_RELATIVE, and outside a listed literal range that is the error
  "dangerous relocation: dynamic relocation in read-only section". Every
  relocated word in pxx's code IS a literal (both ESP backends route each
  absolute address through an l32r slot), so the table is exactly the
  relocated words, coalesced into runs. Entries are (address, size) pairs with
  an R_XTENSA_32 on the address against the code section's symbol.
  feature-xtensa-objects-carry-a-literal-table }
var
  ObjXtLitStart, ObjXtLitLen, ObjXtLitSym: array of Integer;
  ObjXtLitCount: Integer;
  ObjXtLitMarkT, ObjXtLitMarkI: array of Boolean;

procedure ObjXtLitMark(pos: Integer; iram: Boolean);
var m: Integer;
begin
  if iram then
  begin
    m := CodePosToIramOff(pos);
    if m >= 0 then
    begin
      ObjXtLitMarkI[m div 4] := True;
      Exit;
    end;
  end;
  ObjXtLitMarkT[pos div 4] := True;
end;

procedure ObjXtLitAdd(start, len, sym: Integer);
begin
  if ObjXtLitCount >= Length(ObjXtLitStart) then
  begin
    SetLength(ObjXtLitStart, ObjXtLitCount * 2 + 64);
    SetLength(ObjXtLitLen, ObjXtLitCount * 2 + 64);
    SetLength(ObjXtLitSym, ObjXtLitCount * 2 + 64);
  end;
  ObjXtLitStart[ObjXtLitCount] := start;
  ObjXtLitLen[ObjXtLitCount] := len;
  ObjXtLitSym[ObjXtLitCount] := sym;
  Inc(ObjXtLitCount);
end;

procedure ObjXtLitPlan(iram: Boolean; iramSize: Integer);
var i, k, run, n: Integer;
begin
  ObjXtLitCount := 0;
  if TargetArch <> TARGET_XTENSA then Exit;
  n := CodeLen div 4 + 1;
  SetLength(ObjXtLitMarkT, n);
  for i := 0 to n - 1 do ObjXtLitMarkT[i] := False;
  if iram then
  begin
    SetLength(ObjXtLitMarkI, iramSize div 4 + 1);
    for i := 0 to iramSize div 4 do ObjXtLitMarkI[i] := False;
  end;
  for i := 0 to FixCount-1 do ObjXtLitMark(Fixups[i].CodePos, iram);
  for i := 0 to GlobFixCount-1 do ObjXtLitMark(GlobFix[i].CodePos, iram);
  for i := 0 to DynCallCount-1 do ObjXtLitMark(DynCallCodePos[i], iram);
  if iram then
  begin
    for i := 0 to IramCallFixCount-1 do ObjXtLitMark(IramCallFix[i].CodePos, True);
    for i := 0 to ProcAddrFixCount-1 do ObjXtLitMark(ProcAddrFix[i].CodePos, True);
  end;
  k := 0;
  while k < n do
  begin
    if ObjXtLitMarkT[k] then
    begin
      run := 0;
      while (k + run < n) and ObjXtLitMarkT[k + run] do Inc(run);
      ObjXtLitAdd(k * 4, run * 4, 1);
      k := k + run;
    end
    else Inc(k);
  end;
  if iram then
  begin
    n := iramSize div 4 + 1;
    k := 0;
    while k < n do
    begin
      if ObjXtLitMarkI[k] then
      begin
        run := 0;
        while (k + run < n) and ObjXtLitMarkI[k + run] do Inc(run);
        ObjXtLitAdd(k * 4, run * 4, 2);
        k := k + run;
      end
      else Inc(k);
    end;
  end;
end;

{$ifdef FPC}
procedure ObjXtLitWrite(var f: File);
{$else}
procedure ObjXtLitWrite(f: Integer);
{$endif}
var k: Integer;
begin
  for k := 0 to ObjXtLitCount - 1 do
  begin
    writeU32(f, 0);
    writeU32(f, ObjXtLitLen[k]);
  end;
  for k := 0 to ObjXtLitCount - 1 do
    writeRela32(f, k * 8, ObjXtLitSym[k], 1, ObjXtLitStart[k]);
end;

{ app_main is WEAK in a freestanding object (see writeELF32RelIram), and in a
  posix object with no `main`: a program linked from several posix objects
  (busybox, one per translation unit) has exactly one main, and only that
  object's process entry may define app_main; every other object's stub would
  be a duplicate definition. feature-xtensa-posix-objects-get-a-process-entry }
{ The binding of an exported proc in the ESP-family (xtensa/riscv32) object
  writers: GLOBAL, except WEAK for a C definition that asked for it
  (ProcCWeakDef, which these writers used to drop) and for the crtl copies a
  --shared-runtime object still carries (stdarg, setjmp: compiler support,
  stateless, one per object by design), so that N objects and the runtime
  object link -- measured: `multiple definition of __pxx_va_start_impl`.
  NOT ObjProcBind's weak-everything: these writers resolve a call inside the
  object when they emit it, so a weak crtl copy that loses still runs for its
  own object's callers, with its own state -- two heaps, two stdouts, and a
  clean link. Self-contained objects stay GLOBAL and collide loudly; on
  xtensa and riscv32 a multi-object program takes --shared-runtime.
  feature-xtensa-shared-runtime-objects-link }
function ObjEspProcBind(procIdx: Integer): Byte;
begin
  if ProcCWeakDef[procIdx] or (ProcObjRuntimeCopy[procIdx] and SharedRuntime) then
    Result := $20
  else
    Result := $10;
end;

{ A hosted xtensa object whose file-scope initialisers need code (pxx keeps
  most initialised globals in .bss and fills them at run time) gets one
  .init_array slot pointing at its init thunk, as the x86-64 writer does.
  Before, only the object holding main ran its initialisers -- at the top of
  main -- and every other object's globals read zero: busybox's bb_banner and
  every libbb table. crtl's __pxx_run_initializers walks the array before main.
  feature-xtensa-objects-run-their-initialisers }
function ObjInitArrHas: Boolean;
begin
  Result := ((TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32)) and (InitThunkOff >= 0);
end;

{ ESP-IDF's linker scripts for the Xtensa chips gather constructors from
  .ctors (as xtensa gcc emits them) and leave .init_array out; the RISC-V ones
  and hosted programs use .init_array. }
function ObjInitArrIsCtors: Boolean;
begin
  Result := (TargetArch = TARGET_XTENSA) and (TargetPlatform <> PLATFORM_POSIX);
end;

function ObjInitArrRelaName: AnsiString;
begin
  if ObjInitArrIsCtors then Result := '.rela.ctors' else Result := '.rela.init_array';
end;

function ObjInitArrSecType: Integer;   { SHT_PROGBITS or SHT_INIT_ARRAY }
begin
  if ObjInitArrIsCtors then Result := 1 else Result := 14;
end;

function ObjAppMainIsWeak: Boolean;
begin
  { a C object of routines for an IDF project: the project's app_main, in
    another object, wins. bug-c-two-c-objects-for-esp-idf-both-define-app-main }
  Result := EspFreestandingObj or CEspObjNoMain or
            ((TargetPlatform = PLATFORM_POSIX) and (FindProc('main') < 0));
end;

procedure ObjApplyAsmLabels; forward;

procedure writeELF32RelIram(const outPath: AnsiString);
{ Extended ET_REL writer used when the program has `iram;` procedures: emits a
  second executable section `.iram1.text` (the IDF linker script routes it to
  internal IRAM). The byte image of each iram proc is duplicated out of the main
  Code[] buffer into .iram1.text (its dead twin stays in .text so flash
  PC-relative call offsets computed at emit time remain valid). Cross-section
  calls were emitted as indirect literal loads (IramCallFix) and are relocated
  here against the callee proc's own local symbol. Sections (11):
  0 null,1 .text,2 .rela.text,3 .iram1.text,4 .rela.iram1.text,5 .data,
  6 .rela.data,7 .bss,8 .symtab,9 .strtab,10 .shstrtab, and with the
  read-only split 11 .rodata, 12 .rela.rodata -- appended, as in
  writeELF32Rel, so no existing index moves. .rodata's section symbol is
  local symbol 5. }
var
  i, machine, iramSize, mapped: Integer;
  numLocalProcs, numExportProcs, numExportData, extSym0: Integer;
  numSyms, firstGlobal, symIdx: Integer;
  textOff, iramOff, dataOff, symOff, strOff: Integer;
  relaTextOff, relaIramOff, relaDataOff, shstrOff, shOff, strSize: Integer;
  relaTextCount, relaIramCount, relaDataCount, appMainOff: Integer;
  rodataOff, relaRoOff, relaRoCount, shstrSize, shnum, nSecSyms, pass: Integer;
  impStr, impK, impAdd: Integer;
  cdrSym, cdrSh, cdrVal: Integer; cdrAdd: Int64;
  xtLitOff, xtLitName, xtLitShndx: Integer;
  iaOff, iaName, iaShndx: Integer;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  if TargetArch = TARGET_XTENSA then machine := 94 else machine := 243;

  { Assign each iram proc a contiguous offset within .iram1.text. }
  iramSize := 0;
  for i := 0 to ProcCount-1 do
    if ProcIram[i] and (Procs[i].BodyAddr >= 0) and (not ProcExternal[i]) then
    begin
      { Keep each body at its Code[] address modulo 4: an L32R reads the
        word-ALIGNED address its offset names, and the inline pools were laid
        out for the body's Code[] position. Packed end to end, a body after
        one of odd length shifted its pools off the word and read garbage --
        Gibux's caches_init loaded 0x81000000 as its frame size and faulted.
        It also keeps a CALLn target word-aligned. ObjIramPad writes the gap.
        bug-esp-iram-bodies-packed-off-their-literal-alignment }
      while (iramSize and 3) <> (Procs[i].BodyAddr and 3) do Inc(iramSize);
      ObjProcIramOff[i] := iramSize;
      iramSize := iramSize + (ProcBodyEnd[i] - Procs[i].BodyAddr);
    end;

  ObjRoPrepare;
  ObjBssPlan;
  if RoSplitActive then nSecSyms := 5 else nSecSyms := 4;
  ObjNsCollect;
  ObjNsSym0 := nSecSyms + 1;
  ObjPlanEspSymbols(nSecSyms + ObjNsCount, strSize, numLocalProcs, numExportProcs, numExportData,
                    appMainOff, firstGlobal, extSym0);
  numSyms := extSym0 + ExternalCount + ObjEspImportCount;

  { Partition relocation counts by which text section their CodePos lands in. }
  relaTextCount := 0; relaIramCount := 0;
  for i := 0 to FixCount-1 do
  begin
    if CodePosToIramOff(Fixups[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
    if FixupHiLo[i] then    { the LO12_I half }
      if CodePosToIramOff(Fixups[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
  end;
  for i := 0 to GlobFixCount-1 do
  begin
    if CodePosToIramOff(GlobFix[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
    if GlobFixHiLo[i] then
      if CodePosToIramOff(GlobFix[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
  end;
  for i := 0 to DynCallCount-1 do
    if CodePosToIramOff(DynCallCodePos[i]) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
  for i := 0 to IramCallFixCount-1 do
    if CodePosToIramOff(IramCallFix[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
  { @proc: each IR_PROCADDR literal word gets an absolute (R_*_32) reloc against
    the target proc's symbol — the @isr address for esp_intr_alloc. }
  for i := 0 to ProcAddrFixCount-1 do
    if CodePosToIramOff(ProcAddrFix[i].CodePos) >= 0 then Inc(relaIramCount) else Inc(relaTextCount);
  relaDataCount := ObjDataRelocCount(False);
  relaRoCount := ObjDataRelocCount(True);
  if RoSplitActive then
  begin
    shnum := 13;
    shstrSize := 116;                    { + '.rodata' + '.rela.rodata' }
  end
  else
  begin
    shnum := 11;
    shstrSize := 95;
  end;
  ObjNsShndx0 := shnum;
  for i := 0 to ObjNsCount - 1 do
  begin
    ObjNsNameOff[i] := shstrSize;
    shstrSize := shstrSize + Length(SymSectionName[ObjNsSym[i]]) + 1;
  end;
  shnum := shnum + ObjNsCount;
  { .xt.lit + .rela.xt.lit, after the named sections (ObjXtLitPlan) }
  ObjXtLitPlan(True, iramSize);
  xtLitShndx := shnum;
  xtLitName := shstrSize;                { '.rela.xt.lit'; +5 is '.xt.lit' }
  if ObjXtLitCount > 0 then
  begin
    shnum := shnum + 2;
    shstrSize := shstrSize + 13;
  end;
  { .init_array + .rela.init_array (ObjInitArrHas) }
  iaShndx := shnum;
  iaName := shstrSize;                   { '.rela.init_array'; +5 is '.init_array' }
  if ObjInitArrHas then
  begin
    shnum := shnum + 2;
    shstrSize := shstrSize + Length(ObjInitArrRelaName) + 1;
  end;

  textOff := ELF32_HEADER_SIZE;
  iramOff := AlignTo(textOff + CodeLen, 4);
  rodataOff := AlignTo(iramOff + iramSize, 8);
  dataOff := rodataOff + DataRwFilePos;  { = rodataOff with no split }
  symOff  := AlignTo(rodataOff + DataFileLen, 4);
  strOff  := symOff + numSyms * 16;
  relaTextOff := AlignTo(strOff + strSize, 4);
  relaIramOff := relaTextOff + relaTextCount * 12;
  relaDataOff := relaIramOff + relaIramCount * 12;
  relaRoOff := relaDataOff + relaDataCount * 12;
  xtLitOff := relaRoOff + relaRoCount * 12;
  iaOff := xtLitOff + ObjXtLitCount * 20;
  shstrOff := iaOff;
  if ObjInitArrHas then shstrOff := iaOff + 16;  { the 4-byte slot + one RELA }
  shOff := shstrOff + shstrSize;
  for i := 0 to ObjNsCount - 1 do
  begin
    ObjNsFileOff[i] := AlignTo(shOff, 8);
    shOff := ObjNsFileOff[i] + ObjNsLen[i];
  end;
  shOff := AlignTo(shOff, 4);

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath);
{$endif}

  { ehdr (ET_REL), 11 or 13 sections, shstrndx 10 }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,1);writeU8(f,1);writeU8(f,1);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,1);writeU16(f,machine);writeU32(f,1);
  writeU32(f,0);writeU32(f,0);writeU32(f,shOff);
  writeU32(f,Rv32ObjEFlags);
  writeU16(f,ELF32_HEADER_SIZE);writeU16(f,0);writeU16(f,0);
  writeU16(f,40);writeU16(f,shnum);writeU16(f,10);

  { .text = full Code[] (iram procs keep a dead twin here so flash PC-relative
    offsets stay valid); .iram1.text = the live copy of each iram proc body. }
{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  writePad(f, iramOff - (textOff + CodeLen));
  impAdd := 0;   { bytes of .iram1.text written so far }
  for i := 0 to ProcCount-1 do
    if ProcIram[i] and (Procs[i].BodyAddr >= 0) and (not ProcExternal[i]) then
    begin
      writePad(f, ObjProcIramOff[i] - impAdd);
      Blockwrite(f, Code[Procs[i].BodyAddr], ProcBodyEnd[i] - Procs[i].BodyAddr);
      impAdd := ObjProcIramOff[i] + ProcBodyEnd[i] - Procs[i].BodyAddr;
    end;
  writePad(f, rodataOff - (iramOff + iramSize));
  if DataFileLen > 0 then Blockwrite(f,Data[0],DataFileLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  writePad(f, iramOff - (textOff + CodeLen));
  impAdd := 0;   { bytes of .iram1.text written so far }
  for i := 0 to ProcCount-1 do
    if ProcIram[i] and (Procs[i].BodyAddr >= 0) and (not ProcExternal[i]) then
    begin
      writePad(f, ObjProcIramOff[i] - impAdd);
      OutWrite(f, Code, Procs[i].BodyAddr, ProcBodyEnd[i] - Procs[i].BodyAddr);
      impAdd := ObjProcIramOff[i] + ProcBodyEnd[i] - Procs[i].BodyAddr;
    end;
  writePad(f, rodataOff - (iramOff + iramSize));
  if DataFileLen > 0 then OutWrite(f, Data, 0, DataFileLen);
{$endif}
  writePad(f, symOff - (rodataOff + DataFileLen));

  { .symtab: null, 4 section syms (.text/.iram1.text/.data/.bss), plus .rodata's
    with the split, procs, app_main, externals. }
  writeSym32(f, 0, 0, 0, 0, 0);
  writeSym32(f, 0, 0, 0, 3, 1);   { .text }
  writeSym32(f, 0, 0, 0, 3, 3);   { .iram1.text }
  writeSym32(f, 0, 0, 0, 3, 5);   { .data }
  writeSym32(f, 0, 0, 0, 3, 7);   { .bss }
  if RoSplitActive then
    writeSym32(f, 0, 0, 0, 3, 11); { .rodata }
  for i := 0 to ObjNsCount - 1 do
    writeSym32(f, 0, 0, 0, 3, ObjNsShndx0 + i);   { a named data section (ObjNsCollect) }
  for i := 0 to ProcCount-1 do
    if (ObjProcStrOff[i] >= 0) and (not ObjEspProcIsExported(i)) then
    begin
      if ProcIram[i] then
        writeSym32(f, ObjProcStrOff[i], ObjProcIramOff[i], 0, 2, 3)  { LOCAL FUNC in .iram1.text }
      else
        writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, 0, 2, 1); { LOCAL FUNC in .text }
    end;
  { a freestanding object has no IDF to call it: WEAK, so two objects never
    collide over it and the kernel's own app_main, if any, wins }
  if ObjAppMainIsWeak then writeSym32(f, appMainOff, 0, 0, $22, 1)   { WEAK: ObjAppMainIsWeak }
  else writeSym32(f, appMainOff, 0, 0, $12, 1);  { GLOBAL FUNC app_main = entry }
  { The MARKED surface, and only it: a cdecl routine keeps its section -- an
    iram proc stays in .iram1.text -- so exporting it does not move its code. }
  for i := 0 to ProcCount-1 do
    if (ObjProcStrOff[i] >= 0) and ObjEspProcIsExported(i) then
    begin
      if ProcIram[i] then
        writeSym32(f, ObjProcStrOff[i], ObjProcIramOff[i], 0, ObjEspProcBind(i) or 2, 3)
      else
        writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, 0, ObjEspProcBind(i) or 2, 1);
    end;
  for i := 0 to SymCount-1 do
    if ObjDataStrOff[i] >= 0 then
    begin
      ObjEspDataSymLoc(i, 5, 7, 11, cdrSh, cdrVal);
      writeSym32(f, ObjDataStrOff[i], cdrVal, SymAllocSize[i], $11, cdrSh);
    end;
  for i := 0 to ExternalCount-1 do
    writeSym32(f, ObjExtStrOff[i], 0, 0, ObjExtBind(i), 0);  { NOTYPE UNDEF, GLOBAL or WEAK }
  impStr := strSize - ObjEspImportStrLen;
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
    begin
      writeSym32(f, impStr, 0, 0, ObjDataImpBind(i), 0);  { imported variable: NOTYPE UNDEF, GLOBAL or WEAK }
      impStr := impStr + Length(Syms[i].Name) + 1;
    end;

  { .strtab -- proc names in INDEX order, not symbol order (see the planner). }
  writeU8(f, 0);
  for i := 0 to ProcCount-1 do
    if ObjProcStrOff[i] >= 0 then writeStrZ(f, Procs[i].Name);
  writeStrZ(f, 'app_main');
  for i := 0 to SymCount-1 do
    if ObjDataStrOff[i] >= 0 then writeStrZ(f, Syms[i].Name);
  for i := 0 to ExternalCount-1 do
    writeStrZ(f, ExternalLinkName(i));
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then writeStrZ(f, Syms[i].Name);
  writePad(f, relaTextOff - (strOff + strSize));

  { .rela.text — only relocs whose CodePos stays in flash .text.
    Section syms: 3 = .data, 4 = .bss, 5 = .rodata. }
  for i := 0 to FixCount-1 do
    if CodePosToIramOff(Fixups[i].CodePos) < 0 then
      writeRelaRef32(f, Fixups[i].CodePos, ObjDataSym(Fixups[i].DataOff, 3, 5),
                  ObjDataOff(Fixups[i].DataOff), FixupHiLo[i], False);
  for i := 0 to GlobFixCount-1 do
    if CodePosToIramOff(GlobFix[i].CodePos) < 0 then
    begin
      impK := ObjEspImportSymForOff(GlobFix[i].BSSoff, impAdd);
      if SymOffIsData(GlobFix[i].BSSoff) then      { baked typed const: .data/.rodata }
      begin
        ObjEspDataRef(SymOffDataPart(GlobFix[i].BSSoff), 3, 5, cdrSym, cdrAdd);
        writeRelaRef32(f, GlobFix[i].CodePos, cdrSym, Integer(cdrAdd), GlobFixHiLo[i], GlobFixLoStore[i]);
      end
      else if impK >= 0 then
        writeRelaRef32(f, GlobFix[i].CodePos, extSym0 + ExternalCount + ObjDataImportOrdinal(impK), impAdd, GlobFixHiLo[i], GlobFixLoStore[i])
      else
        writeRelaRef32(f, GlobFix[i].CodePos, 4, ObjBssOff(GlobFix[i].BSSoff), GlobFixHiLo[i], GlobFixLoStore[i]);
    end;
  for i := 0 to DynCallCount-1 do
    if CodePosToIramOff(DynCallCodePos[i]) < 0 then
      writeRela32(f, DynCallCodePos[i], extSym0 + DynCallExtIdx[i], DynCallRelType(i), 0);
  for i := 0 to IramCallFixCount-1 do
    if CodePosToIramOff(IramCallFix[i].CodePos) < 0 then
      writeRela32(f, IramCallFix[i].CodePos, ObjProcSymIdx[IramCallFix[i].ProcIdx], 1, 0);
  for i := 0 to ProcAddrFixCount-1 do
    if CodePosToIramOff(ProcAddrFix[i].CodePos) < 0 then
      writeRela32(f, ProcAddrFix[i].CodePos, ObjProcSymIdx[ProcAddrFix[i].ProcIdx], 1, 0);

  { .rela.iram1.text — relocs whose CodePos was duplicated into .iram1.text;
    offsets remapped to the section-local position. }
  for i := 0 to FixCount-1 do
  begin
    mapped := CodePosToIramOff(Fixups[i].CodePos);
    if mapped >= 0 then
      writeRelaRef32(f, mapped, ObjDataSym(Fixups[i].DataOff, 3, 5),
                  ObjDataOff(Fixups[i].DataOff), FixupHiLo[i], False);
  end;
  for i := 0 to GlobFixCount-1 do
  begin
    mapped := CodePosToIramOff(GlobFix[i].CodePos);
    if mapped >= 0 then
    begin
      impK := ObjEspImportSymForOff(GlobFix[i].BSSoff, impAdd);
      if SymOffIsData(GlobFix[i].BSSoff) then      { baked typed const: .data/.rodata }
      begin
        ObjEspDataRef(SymOffDataPart(GlobFix[i].BSSoff), 3, 5, cdrSym, cdrAdd);
        writeRelaRef32(f, mapped, cdrSym, Integer(cdrAdd), GlobFixHiLo[i], GlobFixLoStore[i]);
      end
      else if impK >= 0 then
        writeRelaRef32(f, mapped, extSym0 + ExternalCount + ObjDataImportOrdinal(impK), impAdd, GlobFixHiLo[i], GlobFixLoStore[i])
      else
        writeRelaRef32(f, mapped, 4, ObjBssOff(GlobFix[i].BSSoff), GlobFixHiLo[i], GlobFixLoStore[i]);
    end;
  end;
  for i := 0 to DynCallCount-1 do
  begin
    mapped := CodePosToIramOff(DynCallCodePos[i]);
    if mapped >= 0 then writeRela32(f, mapped, extSym0 + DynCallExtIdx[i], DynCallRelType(i), 0);
  end;
  for i := 0 to IramCallFixCount-1 do
  begin
    mapped := CodePosToIramOff(IramCallFix[i].CodePos);
    if mapped >= 0 then writeRela32(f, mapped, ObjProcSymIdx[IramCallFix[i].ProcIdx], 1, 0);
  end;
  for i := 0 to ProcAddrFixCount-1 do
  begin
    mapped := CodePosToIramOff(ProcAddrFix[i].CodePos);
    if mapped >= 0 then writeRela32(f, mapped, ObjProcSymIdx[ProcAddrFix[i].ProcIdx], 1, 0);
  end;

  { .rela.data then .rela.rodata: the same relocations as the base writer,
    split by which part of the image the relocated word sits in (pass 0 the RW
    part, pass 1 the RO part). Iram method targets use the .iram1.text
    section sym. }
  for pass := 0 to 1 do
  begin
    for i := 0 to DataPtrFixCount-1 do
      if ObjDataIsRo(DataPtrFix[i].DataPos) = (pass = 1) then
        writeRela32(f, ObjDataOff(DataPtrFix[i].DataPos),
                    ObjDataSym(DataPtrFix[i].TargetOff, 3, 5), 1,
                    ObjDataOff(DataPtrFix[i].TargetOff));
    for i := 0 to MethodFixCount-1 do
      if ObjDataIsRo(MethodFixups[i].DataPos) = (pass = 1) then
      begin
        if ProcIram[MethodFixups[i].ProcIdx] then
          writeRela32(f, ObjDataOff(MethodFixups[i].DataPos), 2, 1,
                      ObjProcIramOff[MethodFixups[i].ProcIdx])
        else
          writeRela32(f, ObjDataOff(MethodFixups[i].DataPos), 1, 1,
                      Procs[MethodFixups[i].ProcIdx].BodyAddr);
      end;
    for i := 0 to CDRCount-1 do
      if ObjDataIsRo(CDRPos[i]) = (pass = 1) then
      begin
        ObjEspCdrRel(i, extSym0, 1, 2, 3, 4, 5, cdrSym, cdrAdd);
        writeRela32(f, ObjDataOff(CDRPos[i]), cdrSym, 1, Integer(cdrAdd));
      end;
  end;

  ObjXtLitWrite(f);
  if ObjInitArrHas then
  begin
    writeU32(f, 0);                                  { RELA: the value is the addend }
    writeRela32(f, 0, 1, 1, InitThunkOff);           { R_XTENSA_32 / R_RISCV_32 vs .text }
  end;

  { .shstrtab: 95-byte blob, 116 with the split }
  writeU8(f, 0);
  writeStrZ(f, '.text');            { 1 }
  writeStrZ(f, '.rela.text');       { 7 }
  writeStrZ(f, '.iram1.text');      { 18 }
  writeStrZ(f, '.rela.iram1.text'); { 30 }
  writeStrZ(f, '.data');            { 47 }
  writeStrZ(f, '.rela.data');       { 53 }
  writeStrZ(f, '.bss');             { 64 }
  writeStrZ(f, '.symtab');          { 69 }
  writeStrZ(f, '.strtab');          { 77 }
  writeStrZ(f, '.shstrtab');        { 85 }
  if RoSplitActive then
  begin
    writeStrZ(f, '.rodata');        { 95 }
    writeStrZ(f, '.rela.rodata');   { 103 }
  end;
  for i := 0 to ObjNsCount - 1 do writeStrZ(f, SymSectionName[ObjNsSym[i]]);
  if ObjXtLitCount > 0 then writeStrZ(f, '.rela.xt.lit');
  if ObjInitArrHas then writeStrZ(f, ObjInitArrRelaName);
  impAdd := shstrOff + shstrSize;   { the file position, from here on }
  for i := 0 to ObjNsCount - 1 do
  begin
    writePad(f, ObjNsFileOff[i] - impAdd);
{$ifdef FPC}
    Blockwrite(f, Data[Integer(DataRemap(ObjNsOff[i]))], ObjNsLen[i]);   { RoPermuteData moved it }
{$else}
    OutWrite(f, Data, Integer(DataRemap(ObjNsOff[i])), ObjNsLen[i]);
{$endif}
    impAdd := ObjNsFileOff[i] + ObjNsLen[i];
  end;
  writePad(f, shOff - impAdd);

  { Section headers. $40 = SHF_INFO_LINK on rela sections. }
  writeShdrA(f, 0, 0, 0, 0, 0);                              writeShdrB(f, 0, 0, 0, 0);
  writeShdrA(f, 1, 1, 6, textOff, CodeLen);                  writeShdrB(f, 0, 0, 4, 0);
  writeShdrA(f, 7, 4, $40, relaTextOff, relaTextCount*12);   writeShdrB(f, 8, 1, 4, 12);
  writeShdrA(f, 18, 1, 6, iramOff, iramSize);                writeShdrB(f, 0, 0, 4, 0);
  writeShdrA(f, 30, 4, $40, relaIramOff, relaIramCount*12);  writeShdrB(f, 8, 3, 4, 12);
  writeShdrA(f, 47, 1, 3, dataOff, ObjRwLen);                writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 53, 4, $40, relaDataOff, relaDataCount*12);  writeShdrB(f, 8, 5, 4, 12);
  writeShdrA(f, 64, 8, 3, rodataOff + DataFileLen, BSSSize - ObjBssCutTotal); writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 69, 2, 0, symOff, numSyms*16);               writeShdrB(f, 9, firstGlobal, 4, 16);
  writeShdrA(f, 77, 3, 0, strOff, strSize);                  writeShdrB(f, 0, 0, 1, 0);
  writeShdrA(f, 85, 3, 0, shstrOff, shstrSize);              writeShdrB(f, 0, 0, 1, 0);
  if RoSplitActive then
  begin
    writeShdrA(f, 95, 1, 2, rodataOff, RoImageLen);          writeShdrB(f, 0, 0, 8, 0);
    writeShdrA(f, 103, 4, $40, relaRoOff, relaRoCount*12);   writeShdrB(f, 8, 11, 4, 12);
  end;
  { the named data sections: SHF_ALLOC, plus SHF_WRITE unless .rodata* or a
    variable the read-only split put in the RO part }
  for i := 0 to ObjNsCount - 1 do
  begin
    if (Copy(SymSectionName[ObjNsSym[i]], 1, 7) = '.rodata') or ObjDataIsRo(ObjNsOff[i]) then
      writeShdrA(f, ObjNsNameOff[i], 1, 2, ObjNsFileOff[i], ObjNsLen[i])
    else
      writeShdrA(f, ObjNsNameOff[i], 1, 3, ObjNsFileOff[i], ObjNsLen[i]);
    writeShdrB(f, 0, 0, 8, 0);
  end;
  if ObjXtLitCount > 0 then
  begin
    writeShdrA(f, xtLitName + 5, 1, 0, xtLitOff, ObjXtLitCount*8);           { .xt.lit }
    writeShdrB(f, 0, 0, 4, 0);
    writeShdrA(f, xtLitName, 4, $40, xtLitOff + ObjXtLitCount*8, ObjXtLitCount*12); { .rela.xt.lit }
    writeShdrB(f, 8, xtLitShndx, 4, 12);   { link: .symtab is section 8 here }
  end;
  if ObjInitArrHas then
  begin
    writeShdrA(f, iaName + 5, ObjInitArrSecType, 3, iaOff, 4);      { .init_array or .ctors, WA }
    writeShdrB(f, 0, 0, 4, 4);
    writeShdrA(f, iaName, 4, $40, iaOff + 4, 12);    { .rela.init_array }
    writeShdrB(f, 8, iaShndx, 4, 12);
  end;

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420);
  sysclose(f);
{$endif}
end;

procedure writeELF32Rel(const outPath: AnsiString);
{ Relocatable ELF32 object writer (feature-elf-rel-writer): ET_REL .o for the
  esp32-idf profile. Both ESP backends route every absolute address through a
  32-bit literal slot and resolve intra-object calls at emit time, so every
  relocation is a plain data-word R_XTENSA_32 / R_RISCV_32 (type 1 on both) —
  no code relocations, no linker-relaxation interaction.
  File layout (written sequentially; the self-hosted writer cannot seek):
  ehdr, .text, .data, .symtab, .strtab, .rela.text, .rela.data, .shstrtab,
  section headers. Symbols: section syms, every proc as LOCAL FUNC (debug
  visibility without link-time name collisions), the program entry exported
  GLOBAL as app_main, externals as UNDEF GLOBAL.
  With the read-only split (ObjRoPrepare) the RO part of Data[] is a .rodata
  section plus .rela.rodata, APPENDED after .shstrtab's index as sections 9 and
  10 so that no existing index moves; its content is written just before .data,
  in one write with it. The .rodata section symbol is local symbol 4. }
var
  i, machine: Integer;
  numLocalProcs, numExportProcs, numExportData, extSym0: Integer;
  numSyms, firstGlobal: Integer;
  textOff, dataOff, symOff, strOff, relaTextOff, relaDataOff: Integer;
  shstrOff, shOff, strSize: Integer;
  relaTextCount, relaDataCount, appMainOff: Integer;
  rodataOff, relaRoOff, relaRoCount, shstrSize, shnum, nSecSyms, pass: Integer;
  impStr, impK, impAdd: Integer;
  cdrSym, cdrSh, cdrVal: Integer; cdrAdd: Int64;
  xtLitOff, xtLitName, xtLitShndx: Integer;
  iaOff, iaName, iaShndx: Integer;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  { An INTERNAL invariant, not the user-facing refusal. Naming the whole
    supported set from in here is what went stale twice: this writer serves two
    targets and cannot see who else has a writer, so every sentence it wrote
    about the others was a copy that nothing updated. The set now lives in
    TargetHasObjectWriter and the refusal is at compiler.pas's dispatch, which
    is the code that reads the predicate.

    Kept rather than deleted because it is reachable: it fires the moment a new
    dispatch route sends an unrelated target here, which is exactly the change
    that would otherwise emit a silently wrong ELF32 object.
    bug-a-the-emit-obj-refusal-names-a-target-set-that-excludes-x86-64 }
  if (TargetArch <> TARGET_XTENSA) and (TargetArch <> TARGET_RISCV32) then
    ErrorNoPos('internal: writeELF32Rel serves --target=xtensa and --target=riscv32 '
        + 'only, but was dispatched for --target=' + TargetArchName(TargetArch));
  ObjApplyAsmLabels;
  { ...and so do named data sections (ObjNsCollect), which only it emits }
  ObjNsCollect;
  if ObjNsCount > 0 then
  begin
    writeELF32RelIram(outPath);
    Exit;
  end;
  { Programs with `iram;` procedures need the two-text-section writer, which also
    handles @proc (ProcAddrFix) relocs — dispatch BEFORE the guard below. }
  for i := 0 to ProcCount-1 do
    if ProcIram[i] and (Procs[i].BodyAddr >= 0) then
    begin
      writeELF32RelIram(outPath);
      Exit;
    end;
  { @proc / proc-type values (ProcAddrFix): the extended writer above already
    relocates them against the proc's LOCAL symbol — route through it; with no
    iram procs its .iram1.text section is simply empty. This is what lets a
    PLAIN (task-context) routine's address be registered as an SDK callback
    without the iram; mislabel (bug-esp-emit-obj-proc-fixup-non-iram). }
  if ProcAddrFixCount > 0 then
  begin
    writeELF32RelIram(outPath);
    Exit;
  end;
  if TargetArch = TARGET_XTENSA then machine := 94 else machine := 243;

  ObjRoPrepare;
  ObjBssPlan;
  if RoSplitActive then nSecSyms := 4 else nSecSyms := 3;
  ObjPlanEspSymbols(nSecSyms, strSize, numLocalProcs, numExportProcs, numExportData,
                    appMainOff, firstGlobal, extSym0);
  numSyms := extSym0 + ExternalCount + ObjEspImportCount;
  relaTextCount := FixCount + GlobFixCount + DynCallCount;
  for i := 0 to FixCount-1 do if FixupHiLo[i] then Inc(relaTextCount);         { LO12_I halves }
  for i := 0 to GlobFixCount-1 do if GlobFixHiLo[i] then Inc(relaTextCount);
  relaDataCount := ObjDataRelocCount(False);
  relaRoCount := ObjDataRelocCount(True);
  if RoSplitActive then
  begin
    shnum := 11;
    shstrSize := 87;                             { + '.rodata' + '.rela.rodata' }
  end
  else
  begin
    shnum := 9;
    shstrSize := 66;
  end;
  { .xt.lit + .rela.xt.lit, appended after every fixed index (ObjXtLitPlan) }
  ObjXtLitPlan(False, 0);
  xtLitShndx := shnum;
  xtLitName := shstrSize;                        { '.rela.xt.lit'; +5 is '.xt.lit' }
  if ObjXtLitCount > 0 then
  begin
    shnum := shnum + 2;
    shstrSize := shstrSize + 13;
  end;
  { .init_array + .rela.init_array (ObjInitArrHas) }
  iaShndx := shnum;
  iaName := shstrSize;                           { '.rela.init_array'; +5 is '.init_array' }
  if ObjInitArrHas then
  begin
    shnum := shnum + 2;
    shstrSize := shstrSize + Length(ObjInitArrRelaName) + 1;
  end;

  textOff := ELF32_HEADER_SIZE;                  { 52, already 4-aligned }
  rodataOff := AlignTo(textOff + CodeLen, 8);
  dataOff := rodataOff + DataRwFilePos;          { = rodataOff with no split }
  symOff  := AlignTo(rodataOff + DataFileLen, 4);
  strOff  := symOff + numSyms * 16;
  relaTextOff := AlignTo(strOff + strSize, 4);
  relaDataOff := relaTextOff + relaTextCount * 12;
  relaRoOff := relaDataOff + relaDataCount * 12;
  xtLitOff := relaRoOff + relaRoCount * 12;
  iaOff := xtLitOff + ObjXtLitCount * 20;
  shstrOff := iaOff;
  if ObjInitArrHas then shstrOff := iaOff + 16;  { the 4-byte slot + one RELA }
  shOff := AlignTo(shstrOff + shstrSize, 4);

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF32 ehdr (52 bytes), ET_REL }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,1);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 32, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,1);writeU16(f,machine);writeU32(f,1);      { ET_REL }
  writeU32(f,0);writeU32(f,0);writeU32(f,shOff);        { entry, phoff, shoff }
  writeU32(f,Rv32ObjEFlags);                            { e_flags }
  writeU16(f,ELF32_HEADER_SIZE);writeU16(f,0);writeU16(f,0);
  writeU16(f,40);writeU16(f,shnum);writeU16(f,8); { shentsize, shnum, shstrndx }

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  writePad(f, rodataOff - (textOff + CodeLen));
  if DataFileLen > 0 then Blockwrite(f,Data[0],DataFileLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  writePad(f, rodataOff - (textOff + CodeLen));
  if DataFileLen > 0 then OutWrite(f, Data, 0, DataFileLen);
{$endif}
  writePad(f, symOff - (rodataOff + DataFileLen));

  { .symtab; sh_info below = firstGlobal (locals first, per the ELF spec) }
  writeSym32(f, 0, 0, 0, 0, 0);
  writeSym32(f, 0, 0, 0, 3, 1);   { STT_SECTION .text }
  writeSym32(f, 0, 0, 0, 3, 3);   { STT_SECTION .data }
  writeSym32(f, 0, 0, 0, 3, 5);   { STT_SECTION .bss }
  if RoSplitActive then
    writeSym32(f, 0, 0, 0, 3, 9); { STT_SECTION .rodata }
  for i := 0 to ProcCount-1 do
    if (ObjProcStrOff[i] >= 0) and (not ObjEspProcIsExported(i)) then
      writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, 0, 2, 1); { LOCAL FUNC }
  if ObjAppMainIsWeak then writeSym32(f, appMainOff, 0, 0, $22, 1)   { WEAK: ObjAppMainIsWeak }
  else writeSym32(f, appMainOff, 0, 0, $12, 1);  { GLOBAL FUNC app_main = entry }
  for i := 0 to ProcCount-1 do
    if (ObjProcStrOff[i] >= 0) and ObjEspProcIsExported(i) then
      writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, 0, ObjEspProcBind(i) or 2, 1); { FUNC, ObjEspProcBind }
  for i := 0 to SymCount-1 do
    if ObjDataStrOff[i] >= 0 then
    begin
      ObjEspDataSymLoc(i, 3, 5, 9, cdrSh, cdrVal);
      writeSym32(f, ObjDataStrOff[i], cdrVal, SymAllocSize[i], $11, cdrSh);
    end;
  for i := 0 to ExternalCount-1 do
    writeSym32(f, ObjExtStrOff[i], 0, 0, ObjExtBind(i), 0); { NOTYPE UNDEF, GLOBAL or WEAK }
  impStr := strSize - ObjEspImportStrLen;
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
    begin
      writeSym32(f, impStr, 0, 0, ObjDataImpBind(i), 0);  { imported variable: NOTYPE UNDEF, GLOBAL or WEAK }
      impStr := impStr + Length(Syms[i].Name) + 1;
    end;

  { .strtab -- proc names in INDEX order, not symbol order (see the planner). }
  writeU8(f, 0);
  for i := 0 to ProcCount-1 do
    if ObjProcStrOff[i] >= 0 then writeStrZ(f, Procs[i].Name);
  writeStrZ(f, 'app_main');
  for i := 0 to SymCount-1 do
    if ObjDataStrOff[i] >= 0 then writeStrZ(f, Syms[i].Name);
  for i := 0 to ExternalCount-1 do
    writeStrZ(f, ExternalLinkName(i));
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then writeStrZ(f, Syms[i].Name);
  writePad(f, relaTextOff - (strOff + strSize));

  { .rela.text: literal slots -> .data / .rodata / .bss / undefined externals.
    Symbol indices: 1 = .text section sym, 2 = .data, 3 = .bss, 4 = .rodata. }
  for i := 0 to FixCount-1 do
    writeRelaRef32(f, Fixups[i].CodePos, ObjDataSym(Fixups[i].DataOff, 2, 4),
                ObjDataOff(Fixups[i].DataOff), FixupHiLo[i], False);
  for i := 0 to GlobFixCount-1 do
  begin
    { A data-resident global (a typed const array baked into .data, see
      TryBakeConstArrayIntoData) carries a BIASED offset and relocates
      against .data/.rodata, not .bss. }
    if SymOffIsData(GlobFix[i].BSSoff) then
      writeRelaRef32(f, GlobFix[i].CodePos, ObjDataSym(SymOffDataPart(GlobFix[i].BSSoff), 2, 4),
                  ObjDataOff(SymOffDataPart(GlobFix[i].BSSoff)), GlobFixHiLo[i], GlobFixLoStore[i])
    else
    begin
      impK := ObjEspImportSymForOff(GlobFix[i].BSSoff, impAdd);
      if impK >= 0 then
        writeRelaRef32(f, GlobFix[i].CodePos, extSym0 + ExternalCount + ObjDataImportOrdinal(impK), impAdd, GlobFixHiLo[i], GlobFixLoStore[i])
      else
        writeRelaRef32(f, GlobFix[i].CodePos, 3, ObjBssOff(GlobFix[i].BSSoff), GlobFixHiLo[i], GlobFixLoStore[i]);
    end;
  end;
  for i := 0 to DynCallCount-1 do
    writeRela32(f, DynCallCodePos[i], extSym0 + DynCallExtIdx[i], DynCallRelType(i), 0);

  { .rela.data: data->data pointers and data->code method slots. Slots are 8
    bytes wide (layout shared with 64-bit targets); the reloc patches the low
    word, the high word stays zero. Pass 0 writes .rela.data (the word sits
    in the RW part), pass 1 .rela.rodata (it sits in the RO part). }
  for pass := 0 to 1 do
  begin
    for i := 0 to DataPtrFixCount-1 do
      if ObjDataIsRo(DataPtrFix[i].DataPos) = (pass = 1) then
        writeRela32(f, ObjDataOff(DataPtrFix[i].DataPos),
                    ObjDataSym(DataPtrFix[i].TargetOff, 2, 4), 1,
                    ObjDataOff(DataPtrFix[i].TargetOff));
    for i := 0 to MethodFixCount-1 do
      if ObjDataIsRo(MethodFixups[i].DataPos) = (pass = 1) then
        writeRela32(f, ObjDataOff(MethodFixups[i].DataPos), 1, 1,
                    Procs[MethodFixups[i].ProcIdx].BodyAddr);
    for i := 0 to CDRCount-1 do
      if ObjDataIsRo(CDRPos[i]) = (pass = 1) then
      begin
        ObjEspCdrRel(i, extSym0, 1, -1, 2, 3, 4, cdrSym, cdrAdd);
        writeRela32(f, ObjDataOff(CDRPos[i]), cdrSym, 1, Integer(cdrAdd));
      end;
  end;

  ObjXtLitWrite(f);
  if ObjInitArrHas then
  begin
    writeU32(f, 0);                                  { RELA: the value is the addend }
    writeRela32(f, 0, 1, 1, InitThunkOff);           { R_XTENSA_32 / R_RISCV_32 vs .text }
  end;

  { .shstrtab: fixed 66-byte blob; name offsets hardcoded in the shdrs below }
  writeU8(f, 0);
  writeStrZ(f, '.text');        { 1 }
  writeStrZ(f, '.rela.text');   { 7 }
  writeStrZ(f, '.data');        { 18 }
  writeStrZ(f, '.rela.data');   { 24 }
  writeStrZ(f, '.bss');         { 35 }
  writeStrZ(f, '.symtab');      { 40 }
  writeStrZ(f, '.strtab');      { 48 }
  writeStrZ(f, '.shstrtab');    { 56 }
  if RoSplitActive then
  begin
    writeStrZ(f, '.rodata');      { 66 }
    writeStrZ(f, '.rela.rodata'); { 74 }
  end;
  if ObjXtLitCount > 0 then writeStrZ(f, '.rela.xt.lit');
  if ObjInitArrHas then writeStrZ(f, ObjInitArrRelaName);
  writePad(f, shOff - (shstrOff + shstrSize));

  { shdrs: 0 null, 1 .text, 2 .rela.text, 3 .data, 4 .rela.data, 5 .bss,
    6 .symtab, 7 .strtab, 8 .shstrtab. $40 = SHF_INFO_LINK on rela sections. }
  writeShdrA(f, 0, 0, 0, 0, 0);
  writeShdrB(f, 0, 0, 0, 0);
  writeShdrA(f, 1, 1, 6, textOff, CodeLen);
  writeShdrB(f, 0, 0, 4, 0);
  writeShdrA(f, 7, 4, $40, relaTextOff, relaTextCount*12);
  writeShdrB(f, 6, 1, 4, 12);
  writeShdrA(f, 18, 1, 3, dataOff, ObjRwLen);
  writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 24, 4, $40, relaDataOff, relaDataCount*12);
  writeShdrB(f, 6, 3, 4, 12);
  writeShdrA(f, 35, 8, 3, rodataOff + DataFileLen, BSSSize - ObjBssCutTotal);
  writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 40, 2, 0, symOff, numSyms*16);
  writeShdrB(f, 7, firstGlobal, 4, 16);
  writeShdrA(f, 48, 3, 0, strOff, strSize);
  writeShdrB(f, 0, 0, 1, 0);
  writeShdrA(f, 56, 3, 0, shstrOff, shstrSize);
  writeShdrB(f, 0, 0, 1, 0);
  if RoSplitActive then
  begin
    writeShdrA(f, 66, 1, 2, rodataOff, RoImageLen);   { 9 .rodata: SHF_ALLOC only }
    writeShdrB(f, 0, 0, 8, 0);
    writeShdrA(f, 74, 4, $40, relaRoOff, relaRoCount*12); { 10 .rela.rodata }
    writeShdrB(f, 6, 9, 4, 12);
  end;
  if ObjXtLitCount > 0 then
  begin
    writeShdrA(f, xtLitName + 5, 1, 0, xtLitOff, ObjXtLitCount*8);           { .xt.lit }
    writeShdrB(f, 0, 0, 4, 0);
    writeShdrA(f, xtLitName, 4, $40, xtLitOff + ObjXtLitCount*8, ObjXtLitCount*12); { .rela.xt.lit }
    writeShdrB(f, 6, xtLitShndx, 4, 12);
  end;
  if ObjInitArrHas then
  begin
    writeShdrA(f, iaName + 5, ObjInitArrSecType, 3, iaOff, 4);      { .init_array or .ctors, WA }
    writeShdrB(f, 0, 0, 4, 4);
    writeShdrA(f, iaName, 4, $40, iaOff + 4, 12);    { .rela.init_array }
    writeShdrB(f, 6, iaShndx, 4, 12);
  end;

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420); { chmod 644 — a .o is not executable }
  sysclose(f);
{$endif}
end;

{ ===== General x86-64 relocatable object writer =====
  feature-a-a-general-x86-64-relocatable-object-writer, under
  meta-a-pxx-produces-linkable-code.

  The ELF64 sibling of writeELF32Rel: everything a compiler BACKEND produces --
  procedures as symbols, .data, .bss, and the backend relocation kinds -- as an
  ET_REL object a real linker consumes.

  WHY THIS IS NOT writeELFRelX64. That one is the .asm FRONTEND's writer: its
  symbols are `global` labels (AsmGlobalSym*) and its only relocations are
  `call <extern>` sites (AsmObjCall*), which is complete for a .asm source,
  where data is appended into Code[] and addressed as part of .text. compiler.pas
  dispatched --emit-obj by ARCHITECTURE, so every Pascal, C and NilPy program on
  x86-64 -- the DEFAULT target -- landed there and got an object describing none
  of itself. The dispatch now asks what the object has to CARRY.

  RELOCATION MODEL: absolute, so a link needs -no-pie. The x86-64 backend
  reaches .data through an 8-byte absolute operand (EmitDataRef) and a global
  through a 4-byte sign-extended displacement (EmitGlobRef -- every x86-64 site
  is a `[disp32]` SIB form), which are R_X86_64_64 and R_X86_64_32S. A linker
  can satisfy those only in a non-PIE link with everything below 2 GiB, and
  modern toolchains default to PIE, so `gcc -no-pie` is part of the contract
  rather than a detail. Lifting it means teaching the backend a rip-relative
  global-reference form under --emit-obj (R_X86_64_PC32) -- backend work, not
  writer work, and a separate ticket
  (feature-a-x86-64-object-output-is-position-dependent).

  EXTERNAL CALLS NEED NO BACKEND CHANGE, which is what kept this writer small.
  An external call on x86-64 is already `call qword ptr [abs32]` through a GOT
  slot the compiler allocates in its OWN .data (RegisterExternal). In an object
  that is two ordinary relocations -- the operand is R_X86_64_32S against .data,
  and the 8-byte slot is R_X86_64_64 against the extern's UND symbol -- and the
  LINKER fills the slot. No PLT, no rewriting of the call site, no new emit
  mode. @extern (EmitExternalProcAddr) rides the same pair.

  EXPORT SURFACE: the routines declared with the C convention -- ProcCdecl, i.e.
  Pascal `cdecl` and every function of a C translation unit -- under their own
  names, GLOBAL FUNC. Everything else defined is a LOCAL FUNC: visible to a
  debugger, invisible to the linker, so an object cannot collide with its host
  over an RTL name. Nothing exported means nothing linkable, and we say so
  rather than write it (the failure otherwise surfaces at someone else's link
  step with no cause attached --
  bug-a-emit-obj-on-x86-64-produces-an-object-with-no-symbols-data-or-relocations).

  NOT EXPORTED: the program entry at .text+0. It is the
  set-up-globals-run-the-body-and-exit path, so a C caller invoking it would
  terminate the process rather than return. The consequence is real and belongs
  in the ticket, not hidden here: a pxx object linked into a foreign program
  runs NO global/unit initialisation, so an exported routine must not depend on
  any.

  File layout (written sequentially; the self-hosted writer cannot seek):
  ehdr, .text, .data, .symtab, .strtab, .rela.text, .rela.data,
  [.init_array, .rela.init_array], [.fini_array, .rela.fini_array], .shstrtab,
  section headers. Sections: 0 null, 1 .text, 2 .rela.text, 3 .data,
  4 .rela.data, 5 .bss, 6 .symtab, 7 .strtab, 8 .shstrtab, then the array
  sections if this object HAS initialisers.

  THE ARRAY SECTIONS ARE APPENDED AFTER .shstrtab's INDEX, not inserted in file
  order, and that is deliberate: every existing section keeps the index it had,
  so e_shstrndx stays 8 and no link/info field in the eight headers below has to
  move. Their CONTENT still lands before .shstrtab because the self-hosted
  writer cannot seek and must write sequentially -- index order and file order
  are independent, and only one of them was expensive to change.

  The .shstrtab blob stays the 66-byte one writeELF32Rel uses when there are no
  array sections, and grows 29 bytes per pair that exists.

  WHAT THAT BUYS, SCOPED TO WHAT WAS ACTUALLY MEASURED -- an object whose
  frontend emits no thunk is byte-identical to what this writer produced before
  the feature, verified against the pre-feature compiler with the two compiler
  shas asserted to differ. Today that means every PASCAL object, because the
  Pascal frontend does not emit the thunks yet. It does NOT mean "any object with
  no initialisers": a C object always carries a finalizer runner, so it gains
  .fini_array either way, and gains .init_array only when it has pre-main work.
  The first version of this comment said the wider thing and the control that
  "confirmed" it was a Pascal object -- a population that cannot contain the C
  thunk at all, so it agreed without ever having been able to disagree.
  bug-a-c-an-emit-obj-object-linked-into-a-non-pxx-program-never-runs-its-initialisers }

function ObjProcIsDefined(procIdx: Integer): Boolean;
{ Has this proc entry a body in Code[]? False for an `external` declaration and
  for a bare signature (a `cdecl` PROC TYPE registers a Procs[] entry too, and
  ProcCdecl is True on it -- BodyAddr is what tells the two apart). }
begin
  Result := (Procs[procIdx].BodyAddr >= 0) and (not ProcExternal[procIdx]);
end;

{ Is this routine the PASCAL runtime -- a body from one of the compiler's own
  builtin units (heap, strings, interfaces, exceptions, ...), compiled into
  every object the way crtl is?

  The same argument ObjProcBind makes for crtl applies, and it was never
  applied here: LOCAL copies mean one allocator AND ONE HEAP PER OBJECT for
  Pascal-level allocation, and ~14 KB of identical helpers per object that no
  linker may fold (toybox: 205 objects, 2.9 MB). WEAK keeps one copy, and that
  copy carries its own state's addresses, so every caller reaches the same
  heap. Only on the hosted x86-64/aarch64 object route; an ESP image keeps its
  runtime private (ObjRuntimeIsPrivate), and nothing changes there.
  decide-a-is-a-pxx-object-a-self-contained-runtime-or-a-translation-unit }
function ObjRuntimeIsPrivate: Boolean; forward;
function ObjProcIsBuiltinRtl(procIdx: Integer): Boolean;
var u: AnsiString;
begin
  Result := False;
  if not EmitObjMode or EmitSharedMode then Exit;
  if (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_AARCH64) then Exit;
  if ObjRuntimeIsPrivate then Exit;
  if (ProcUnitIdx[procIdx] < 0) or (ProcUnitIdx[procIdx] >= Length(Strs)) then Exit;
  u := LowerCase(Strs[ProcUnitIdx[procIdx]].Text);
  { the units every hosted object carries (measured on a C object: 1,540
    builtinheap, 130 platform_backend, 124 platform, 122 pxxcio) }
  Result := (u = 'builtinheap') or (u = 'platform') or (u = 'platform_backend') or
            (u = 'pxxcio') or
            { --threadsafe: the pthread trampoline is cdecl, so it was a STRONG
              global in every object -- two objects collided at a gcc link, and
              pxx --link kept one silently, which hung pthread_create from the
              second object (Gibux s13). Weak like the rest: one copy wins. }
            (u = 'palthread') or
            { its block install and PxxHostCThreadStart, cdecl too, moved out of
              palthread (bug-c-thread-local-storage-still-shares-one-copy-off-
              x86-64-and-a-warning-is-all-that-stands-there): the same collision
              (c_objth_g, two --threadsafe objects at a gcc link) }
            (u = 'palhostthread');
  { a unit's own initialisation/finalisation stays per object: each object's
    thunk runs its own, and a shared one would run N times }
  if Result and ((Copy(Procs[procIdx].Name, 1, 7) = '__fini_') or
                 (Copy(Procs[procIdx].Name, 1, 7) = '__init_')) then Result := False;
end;

var
  ObjImportNameCachedFor: Integer = -1;
  ObjImportNames: array of AnsiString;

function ObjProcShadowsAnImport(procIdx: Integer): Boolean;
{ Does this object also IMPORT a library routine under this routine's name?
  Then the definition must stay LOCAL. In an executable the import is a
  dynamic relocation and a same-named body is internal, so the two never meet;
  in an object both are the same NAME, and every linker (gcc's and pxx --link
  alike) binds the UND to the object's own exported definition. That is how
  crtl's pthread_create, calling PalThreadCreate, got itself back as palthread's
  "libc" pthread_create and deadlocked on its own registry lock (Gibux s13).
  The pthread pair is renamed at the source now (crtl's pthread.h), which keeps
  the family's one shared registry -- making two of its members LOCAL would
  split it. This is the guard for the rest: crtl's dlopen/dlsym/dlclose against
  the -dPXX_DYNLIB_LIBC imports, and anything that later grows the same shape.
  A local copy is strictly better than a call that finds itself.
  bug-a-an-object-s-crtl-definition-captured-the-runtime-s-own-libc-import }
var i, n: Integer;
begin
  Result := False;
  if ObjImportNameCachedFor <> ProcCount then
  begin
    n := 0;
    SetLength(ObjImportNames, 0);
    for i := 0 to ProcCount - 1 do
      { ProcExternal, not ProcLibrary alone: a C prototype is tagged libc when
        it is declared, and keeps the tag after crtl supplies its body }
      if (ProcLibrary[i] >= 0) and ProcExternal[i] then
      begin
        SetLength(ObjImportNames, n + 1);
        if ProcExtName[i] >= 0 then ObjImportNames[n] := Strs[ProcExtName[i]].Text
        else ObjImportNames[n] := Procs[i].Name;
        Inc(n);
      end;
    ObjImportNameCachedFor := ProcCount;
  end;
  if ProcExternal[procIdx] then Exit;
  for i := 0 to Length(ObjImportNames) - 1 do
    if ObjImportNames[i] = Procs[procIdx].Name then begin Result := True; Exit; end;
end;

function ObjProcIsExported(procIdx: Integer): Boolean;
{ Does this routine belong in the object's link-visible surface? Only if its
  NAME and its CONVENTION both mean something outside this compilation, which
  is exactly the C-convention set. An internal-convention routine exported
  under its Pascal name would be callable and wrong.

  `static` REMOVES a C function from that surface, and it is not an
  optimisation: C 6.2.2p3 gives it internal linkage, so the name means nothing
  outside this translation unit and two objects that both define it are not in
  conflict. Emitted GLOBAL, they are -- busybox puts `static ALWAYS_INLINE`
  helpers in libbb.h (bb_ascii_isalnum, bb_strtoi32, is_tty_secure,
  new_tls_state, ...), every translation unit that includes it defined them,
  and the 82-object link died on `multiple definition of' before reaching
  anything else. Nothing here needs a new symbol group: a defined-but-not-
  exported proc already lands in the LOCAL block ahead of firstGlobal, which
  is where every non-cdecl Pascal routine has always gone.

  The DATA side has said this since the linkage work landed (ObjDataIsLocal
  reads SymCStaticLink) -- functions were the arm that never got the sibling.
  Measured: for `static int helper(int)` in a shared header, gcc emits `t' and
  we emitted `T'.
  bug-a-static-c-functions-are-emitted-as-global-symbols

  An `exports` name whose convention is C without the flag -- riscv32, where
  the one convention IS C and the parser never sets ProcCdecl -- joins too.
  Reading the flag alone left a validated `exports f` LOCAL in the riscv32
  object: `undefined reference to f` from the C side. Only NAMED routines: the
  whole riscv32 program is C-convention and must not all go GLOBAL. }
var i: Integer;
begin
  Result := False;
  if ProcCStaticLink[procIdx] then Exit;
  if CProcInlineOnly(procIdx) then Exit;   { C99 inline definition: no external one here }
  if ObjProcShadowsAnImport(procIdx) then Exit;
  { crtl's own bodies (the stdarg helpers a --freestanding object still
    carries) stay LOCAL under --private-runtime (GRUB modules). The flag, not
    ObjRuntimeIsPrivate: on ESP "exported" is also what makes crtl a DCE root,
    and ObjPlanEspSymbols writes it LOCAL itself -- asking ESP here dropped
    crtl's malloc from c_crtl_rvesp.o (Makefile, test-emit-obj). }
  if ProcObjRuntimeCopy[procIdx] and PrivateRuntime then Exit;
  if ProcCdecl[procIdx] then begin Result := True; Exit; end;
  if ObjProcIsBuiltinRtl(procIdx) then begin Result := True; Exit; end;
  if not ProcConventionIsC(procIdx) then Exit;
  for i := 0 to ExportCount - 1 do
    if FindProc(ExportName[i]) = procIdx then begin Result := True; Exit; end;
end;

{ numExtraLocal: LOCAL symbols emitted after the local data block and before
  the first global -- today the init/fini thunk symbols under
  --function-sections. It only has to move firstGlobal; the thunks are not in
  Procs[] and have no ObjProcSymIdx row. }
procedure ObjPlanHostedProcSymIdx(numLocalProcs, numLocalData, numExtraLocal: Integer);
var i, n, firstGlobal: Integer;
begin
  for i := 0 to ProcCount-1 do ObjProcSymIdx[i] := -1;
  n := 0;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then
    begin
      ObjProcSymIdx[i] := 4 + n;
      Inc(n);
    end;
  firstGlobal := 4 + numLocalProcs + numLocalData + numExtraLocal;
  n := 0;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
    begin
      ObjProcSymIdx[i] := firstGlobal + n;
      Inc(n);
    end;
end;

{ May a reference that names a PROC BY INDEX -- @proc's address, a VMT slot --
  become a relocation against that proc's own symbol, instead of `.text` plus a
  baked body offset?

  The same substitution ObjCallFixIsRelocatable makes for calls, and needed for
  the same reason: a `.text + <offset>` addend is computed for THIS object's
  copy of the callee, so a linker that drops or replaces that copy leaves the
  slot pointing at whatever moved in. It is also STRICTLY WORSE than a baked
  call displacement, because a VMT slot is data the program dereferences rather
  than a jump the linker could at least be told about.

  Simpler than the call predicate by exactly one clause: there is no target
  snapshot to disagree with. CallFixTarget exists because a call site records
  which body it was aimed at and a later same-named static can overwrite the
  row; ProcAddrFix and MethodFixups carry no such snapshot, so there is nothing
  here to compare and nothing to refuse on. That is a difference in the DATA,
  not a relaxation -- if either grows a target snapshot, this predicate needs
  the clause too. }
{ Names for the init/fini thunk symbols. LOCAL, so they cannot collide across
  objects and cannot join the export surface -- both properties the COMDAT
  group-signature question will need again. }
const
  OBJ_INIT_THUNK_NAME = '__pxx_init_thunk';
  OBJ_FINI_THUNK_NAME = '__pxx_fini_thunk';

{ Is this callee one of the WEAK runtime bodies every object carries (crtl, the
  builtin Pascal units, a C __attribute__((weak)) definition)? Then a call to it
  is a relocation even WITHOUT --function-sections, so the linker's choice of
  ONE copy reaches every caller. Baked, each object's own calls kept going to
  its own copy and its own heap globals: gcc's libiberty xmalloc allocated from
  xmalloc.o's heap while every other object's free() put the block in the
  first object's bins, so xmalloc's heap never reused a byte -- cc1plus 4.7.4
  (built by pxx) took 6.6 GB on insn-recog.c where the glibc build takes 0.5,
  and two 3-line objects (malloc in one, free in the other, 200000 x 4 KiB)
  took 802 MB. The ObjProcBind note's "every caller reaches the same allocator"
  held only for calls BETWEEN objects. Same predicate as ObjProcBind's WEAK
  arm, and nothing on a private-runtime (ESP) object. }
function ObjProcIsSharedWeak(p: Integer): Boolean;
begin
  Result := False;
  if not EmitObjMode or EmitSharedMode then Exit;   { a .so keeps its calls in itself }
  if ObjRuntimeIsPrivate then Exit;
  Result := ProcObjRuntimeCopy[p] or ObjProcIsBuiltinRtl(p) or ProcCWeakDef[p];
end;

function ObjProcRefIsRelocatable(p: Integer): Boolean;
begin
  ObjProcRefIsRelocatable := False;
  if (p < 0) or (p >= ProcCount) then Exit;
  if not FunctionSections and not ObjProcIsSharedWeak(p) then Exit;
  if not EmitObjMode then Exit;
  if (p < 0) or (p >= ProcCount) then Exit;
  if not ObjProcIsDefined(p) then Exit;
  if ObjProcSymIdx[p] < 0 then Exit;
  ObjProcRefIsRelocatable := True;
end;

function ObjCallFixIsRelocatable(i: Integer): Boolean;
var p: Integer;
begin
  ObjCallFixIsRelocatable := False;
  if not EmitObjMode then Exit;
  p := CallFix[i].ProcIdx;
  if (p < 0) or (p >= ProcCount) then Exit;
  if not FunctionSections and not ObjProcIsSharedWeak(p) then Exit;
  if (CallFixTarget[i] >= 0) and (CallFixTarget[i] <> Procs[p].BodyAddr) then Exit;
  if not ObjProcIsDefined(p) then Exit;
  if ObjProcSymIdx[p] < 0 then Exit;
  ObjCallFixIsRelocatable := True;
end;

{ May this call site become a relocation against the callee's symbol?

  Refuses exactly one shape, and getting the test right mattered. CallFixTarget
  is an unconditional SNAPSHOT of Procs[procIdx].BodyAddr taken when the site was
  recorded (symtab.inc), so it is -1 only for a FORWARD reference. Reading
  ">= 0" as "pinned to a specific body" therefore refused every BACKWARD call --
  measured, 1004 of 1084 sites in a C object against 80 accepted. The report
  below is what caught that; the predicate looked obviously right.

  The real hazard is narrower: the snapshot DISAGREEING with the row. A C file
  with two same-named file-scope statics compiles both and the later body
  overwrites the row, so a site aimed at the first body would be silently
  re-aimed at the second -- links cleanly, runs the wrong function, which is how
  test/cstatic_same_module_dup.c once went from "2 11" to "11 11". Those stay
  baked, and because they stay baked they are also what will block per-function
  sections later, so they are COUNTED rather than assumed absent. }
{ What this flag did and, more usefully, what it could NOT do. The count that
  matters is not how many calls were relocated but how many call sites remain
  BAKED, because per-function sections cannot land while any of them do: a baked
  displacement is computed for this object's own copy of the callee, so a linker
  that drops or replaces that copy leaves the jump pointing into whatever moves
  in. Printed rather than inferred -- the first reading of this feature counted
  80 relocations against 1124 call instructions in .text and no amount of
  reasoning about EmitCallProc would have said which of the four reasons
  accounted for the other 1044. }
procedure ObjReportFunctionSections;
var i, reloc, tgtPinned, undef, noSym: Integer;
    firstBaked, pinnedNames: AnsiString;
begin
  if not FunctionSections then Exit;
  reloc := 0; tgtPinned := 0; undef := 0; noSym := 0;
  pinnedNames := '';
  for i := 0 to CallFixCount-1 do
    if ObjCallFixIsRelocatable(i) then Inc(reloc)
    else if (CallFix[i].ProcIdx >= 0) and (CallFix[i].ProcIdx < ProcCount) and
            (CallFixTarget[i] >= 0) and
            (CallFixTarget[i] <> Procs[CallFix[i].ProcIdx].BodyAddr) then
    begin
      Inc(tgtPinned);
      { NAMED, not just counted. This number is the one thing left blocking
        per-function sections, and driving it to zero means knowing WHICH
        callee's snapshot disagrees with its row. The count alone is actively
        misleading: it sent its first reader looking for duplicate file-scope
        statics in the translation unit under compilation, which has none --
        the six in a plain C object are all `sysret', and both definitions are
        in CRTL (fcntl.c and unistd.c), pulled into the same buffer behind a
        program whose only libc reference is printf.
        ONE NAME PER SITE, NOT PER CALLEE, so a repeated name is the finding
        rather than a printing bug: six sites, one callee. Capped at 8 with the
        cap stated in the output, so a pathological object prints a line and
        not a megabyte, and nobody reads a truncation as a total. }
      if tgtPinned <= 8 then
        pinnedNames := pinnedNames + ' ' + Procs[CallFix[i].ProcIdx].Name
      else if tgtPinned = 9 then
        pinnedNames := pinnedNames + ' ...(first 8 only)';
    end
    else if (CallFix[i].ProcIdx < 0) or (CallFix[i].ProcIdx >= ProcCount) or
            (not ObjProcIsDefined(CallFix[i].ProcIdx)) then Inc(undef)
    else Inc(noSym);
  write(StdErr, 'function-sections: CallFix ', CallFixCount,
          '  relocated ', reloc,
          '  pinned-target ', tgtPinned,
          '  undefined ', undef,
          '  no-symbol ', noSym);
  if tgtPinned > 0 then write(StdErr, '  (pinned:', pinnedNames, ')');
  writeln(StdErr, '');
  { The other two families that name a proc by index, counted for the same
    reason: what blocks per-function sections is the number still BAKED, and
    a VMT slot left baked is worse than a baked call because the program
    dereferences it. Reported even when both are zero -- a zero here means
    "this program has no @proc and no virtual method", which is a fact about
    the PROGRAM, and reading a silent line as "nothing left to do" is how a
    census of one shape gets mistaken for a census of all of them. }
  reloc := 0; noSym := 0;
  for i := 0 to ProcAddrFixCount-1 do
    if ObjProcRefIsRelocatable(ProcAddrFix[i].ProcIdx) then Inc(reloc) else Inc(noSym);
  writeln(StdErr, 'function-sections: ProcAddrFix ', ProcAddrFixCount,
          '  relocated ', reloc, '  baked ', noSym);
  reloc := 0; noSym := 0; firstBaked := '';
  for i := 0 to MethodFixCount-1 do
    if ObjProcRefIsRelocatable(MethodFixups[i].ProcIdx) then Inc(reloc)
    else
    begin
      Inc(noSym);
      { NAME the first one. A bare count says work remains and gives nothing to
        grep for, and these are precisely the entries that will block
        per-function sections -- the reader's next question is always "which",
        and answering it costs one string. }
      if (firstBaked = '') and (MethodFixups[i].ProcIdx >= 0)
         and (MethodFixups[i].ProcIdx < ProcCount) then
        firstBaked := Procs[MethodFixups[i].ProcIdx].Name;
    end;
  write(StdErr, 'function-sections: MethodFix ', MethodFixCount,
        '  relocated ', reloc, '  baked ', noSym);
  if noSym > 0 then write(StdErr, '  (first: ', firstBaked, ')');
  writeln(StdErr, '');
end;

{ ===== --function-sections: one .text section PER FUNCTION ===================
  The flag's first step made every internal call a relocation against the
  callee's own symbol, and its help text has said since that this is "a
  prerequisite for letting a linker drop or share runtime code" -- but the object
  still had ONE .text, so a linker could keep or drop only the whole of it, and
  it kept all of it: 86 busybox objects linked 86 private copies of crtl, and
  `ld --gc-sections` recovered 16 bytes. This is the other half.

  THE CUTS: offset 0, the entry of every proc that has a body, and the two
  init/fini thunks. Each section runs from its cut to the next, so EVERY BYTE OF
  CODE IS IN EXACTLY ONE SECTION -- including code no proc owns (the runtime
  stubs the frontend emits ahead of the first proc, which stay in the section
  called plain `.text`, and whatever a lazy emitter left between two bodies,
  which rides with the proc before it). Cutting at extents instead would need an
  extent for code nothing records the end of, which is why the thunk symbols
  carry size 0.

  WHAT MAKES A CUT SAFE is that no displacement crosses it BAKED. Calls to procs
  already relocate (CallFix, ProcAddrFix, MethodFix -- ObjReportFunctionSections
  counts what does not). The remaining code->code references are the ones DCE
  already has to re-aim when it moves code, and it finds them in exactly one
  table, CodeRef: every stub call goes through IREmitCodeCall, which records
  there. A CodeRef whose site and target fall in DIFFERENT sections becomes a
  PC32 against the target section's STT_SECTION symbol -- never against a proc
  symbol, because a GLOBAL or WEAK one resolves to whichever object's copy the
  linker chose, and a stub sitting after this object's body is not in that copy.
  tools/function_sections_baked.sh disassembles an object and counts any
  direct reference that crosses a section boundary with no relocation; it reads
  zero on a split object and ~1180 on an unsplit one.

  ALIGNMENT: the largest power of two up to 16 that divides the cut's offset.
  So a linker that keeps every section and packs them in order reproduces the
  unsplit layout byte for byte -- each cut is already at an offset its own
  alignment allows, so no padding is inserted -- and one that drops some keeps
  every body at least as aligned as the emitter put it.

  WITHOUT THE FLAG there is one cut, at 0, and every helper below answers
  exactly what the writer used to hard-code (`.text`, symbol 1, the offset
  unchanged), so the default object is byte-identical. }
var
  ObjCutOff   : array of Integer;     { sorted, unique; [0] = 0 }
  ObjCutName  : array of AnsiString;  { '' for the head, else the owner's name }
  ObjCutFull  : array of AnsiString;  { the cut's section name: .text.<ObjCutName>, or the function's own section (ObjCutAddProc) }
  ObjCutShndx : array of Integer;     { section header index of the cut's .text }
  ObjCutSym   : array of Integer;     { its STT_SECTION symbol }
  ObjCutRelAt : array of Integer;     { first index into the sorted .rela.text entries }
  ObjCutRelN  : array of Integer;     { how many of them have their site in this cut }
  ObjCutRelaNm: array of Integer;     { .shstrtab offset of '.rela.text.<name>'; +5 is '.text.<name>' }
  ObjCutCount : Integer;
  { every .rela.text entry, collected before any is written, because a split
    object needs them grouped by section and the counts before the headers }
  ObjRelPos   : array of Int64;
  ObjRelAddn  : array of Int64;
  ObjRelSym   : array of Integer;
  ObjRelType  : array of Integer;
  ObjRelCount : Integer;
  ObjCodeRefCross, ObjCodeRefStale: Integer;

procedure ObjRelPush(pos: Int64; sym, rtype: Integer; addend: Int64);
var n: Integer;
begin
  if ObjRelCount >= Length(ObjRelPos) then
  begin
    n := Length(ObjRelPos) * 2;
    if n < 256 then n := 256;
    SetLength(ObjRelPos, n); SetLength(ObjRelAddn, n);
    SetLength(ObjRelSym, n); SetLength(ObjRelType, n);
  end;
  ObjRelPos[ObjRelCount] := pos;
  ObjRelSym[ObjRelCount] := sym;
  ObjRelType[ObjRelCount] := rtype;
  ObjRelAddn[ObjRelCount] := addend;
  Inc(ObjRelCount);
end;

{ The cut containing code offset `off`: the last one at or below it. }
function ObjCutOf(off: Int64): Integer;
var lo, hi, mid: Integer;
begin
  lo := 0; hi := ObjCutCount - 1;
  while lo < hi do
  begin
    mid := (lo + hi + 1) div 2;
    if ObjCutOff[mid] <= off then lo := mid else hi := mid - 1;
  end;
  ObjCutOf := lo;
end;

function ObjCutEnd(c: Integer): Integer;
begin
  if c + 1 < ObjCutCount then ObjCutEnd := ObjCutOff[c + 1] else ObjCutEnd := CodeLen;
end;

function ObjCutAlign(c: Integer): Integer;
var a, cap: Integer;
begin
  { past 16 only for a file-scope asm `.balign 32` label (CFsaCodeAlign):
    the section must be as aligned as the label inside it }
  cap := 16;
  if CFsaCodeAlign > cap then cap := CFsaCodeAlign;
  a := 1;
  if c = 0 then a := cap
  else
    while (a < cap) and ((ObjCutOff[c] mod (a * 2)) = 0) do a := a * 2;
  ObjCutAlign := a;
end;

{ A code offset as (symbol, offset from that symbol): the section symbol of the
  cut holding it. One cut means symbol 1 and the offset itself. }
function ObjTextSym(off: Int64): Integer;
begin
  ObjTextSym := ObjCutSym[ObjCutOf(off)];
end;
function ObjTextRel(off: Int64): Int64;
begin
  ObjTextRel := off - ObjCutOff[ObjCutOf(off)];
end;
function ObjTextShndx(off: Int64): Integer;
begin
  ObjTextShndx := ObjCutShndx[ObjCutOf(off)];
end;

{ The section-name suffix for a function: its own name, EXCEPT where ld's
  default script reads the name as a PLACEMENT HINT. That script gathers
  `.text.unlikely`, `*_unlikely`, `.text.exit`, `.text.startup`, `.text.hot`
  (each with a `.*` tail) and `.text.sorted.*` ahead of all other code, so crtl's
  own `exit` came out as `.text.exit` and was moved to the front -- correctly
  relocated, and a claim ("this is exit-time code") nobody made. Measured with
  GNU ld 2.46: 16 bytes of padding and every address after it shifted, which is
  what cost the flag its byte-identical-link check. Those names get a `pxx.`
  prefix, and a `_unlikely` ending a `.pxx` tail; everything else is spelled as
  gcc would. }
function ObjCutIsLdHintName(const nm, w: AnsiString): Boolean;
begin
  ObjCutIsLdHintName := (nm = w) or (Copy(nm, 1, Length(w) + 1) = w + '.');
end;

function ObjCutSecSuffix(const nm: AnsiString): AnsiString;
var r: AnsiString;
begin
  r := nm;
  if ObjCutIsLdHintName(nm, 'unlikely') or ObjCutIsLdHintName(nm, 'exit')
     or ObjCutIsLdHintName(nm, 'startup') or ObjCutIsLdHintName(nm, 'hot')
     or (Copy(nm, 1, 7) = 'sorted.') then
    r := 'pxx.' + r;
  if (Length(nm) >= 9) and (Copy(nm, Length(nm) - 8, 9) = '_unlikely') then
    r := r + '.pxx';
  ObjCutSecSuffix := r;
end;

procedure ObjCutAdd(off: Integer; const nm: AnsiString);
begin
  { 0 is the head's; at or past the end a cut would be an empty section }
  if (off <= 0) or (off >= CodeLen) then Exit;
  ObjCutOff[ObjCutCount] := off;
  ObjCutName[ObjCutCount] := ObjCutSecSuffix(nm);
  ObjCutFull[ObjCutCount] := '.text.' + ObjCutName[ObjCutCount];
  { Freestanding (kernel) code: every cut is named plain .text, one section
    per function still. A kernel's linker script gathers .text, not
    .text.<fn> (Linux's TEXT_MAIN outside LD_DEAD_CODE_DATA_ELIMINATION), so
    each .text.<fn> was an orphan placed after _etext, in the gap that
    mark_rodata_ro makes non-executable: the next call into one, a page
    fault, faulted again forever (boot attempt 25). }
  if FreestandingMode then ObjCutFull[ObjCutCount] := '.text';
  Inc(ObjCutCount);
end;

{ ...or the section a function asked for, __attribute__((section(".init.text")))
  (Linux's __init): its cut is that section, as gcc's -ffunction-sections
  keeps it. }
procedure ObjCutAddProc(i: Integer);
begin
  ObjCutAdd(Procs[i].BodyAddr, Procs[i].Name);
  if (i < Length(ProcSectionName)) and (ProcSectionName[i] <> '') and
     (ObjCutCount > 1) and (ObjCutOff[ObjCutCount - 1] = Procs[i].BodyAddr) then
    ObjCutFull[ObjCutCount - 1] := ProcSectionName[i];
end;

{ The cuts and their symbol indices; section indices come later, once the
  relocations are counted. `firstSecSym` is where the section symbols start --
  after the thunk symbols, inside the LOCAL block. }
{ A local function every caller of which sits in one named section, and
  whose address nothing takes, is code of that section: it goes there too.
  gcc inlines such a helper (memblock.h's `static inline` memblock_alloc_node,
  called from __init code, calling __init memblock_alloc_try_nid); pxx emits
  it out of line, and in .text it is a reference from .text to .init.text
  that modpost refuses (boot attempt 14). Repeated until nothing moves, so a
  helper of such a helper follows. Only under --function-sections. }
procedure ObjPropagateProcSections;
var i, k, n, lo, hi, mid, caller, callee: Integer;
    order: array of Integer;
    sec: array of AnsiString;
    taken, mixed: array of Boolean;
    changed: Boolean;
  function OwnerOf(pos: Integer): Integer;
  begin
    Result := -1;
    lo := 0; hi := n - 1;
    while lo <= hi do
    begin
      mid := (lo + hi) div 2;
      if Procs[order[mid]].BodyAddr <= pos then
      begin
        if pos < ProcBodyEnd[order[mid]] then begin Result := order[mid]; Exit; end;
        lo := mid + 1;
      end
      else hi := mid - 1;
    end;
  end;
  function SecOf(p: Integer): AnsiString;
  begin
    Result := '';
    if (p < Length(ProcSectionName)) then Result := ProcSectionName[p];
  end;
  { Linux's init-time sections, between which .ref.text may stand: it may
    reference them and they may call it (modpost's whitelist; mm/sparse.c's
    __ref sparse_index_alloc and __init sparse_init_nid both call the helper) }
  function InitLike(const t: AnsiString): Boolean;
  begin
    Result := (t = '.init.text') or (t = '.ref.text') or (t = '.meminit.text');
  end;
begin
  if not FunctionSections or (ProcCount = 0) then Exit;
  { the defined procs by body address }
  SetLength(order, ProcCount);
  n := 0;
  for i := 0 to ProcCount - 1 do
    if ObjProcIsDefined(i) and (ProcBodyEnd[i] > Procs[i].BodyAddr) then
    begin
      k := n;
      while (k > 0) and (Procs[order[k - 1]].BodyAddr > Procs[i].BodyAddr) do
      begin order[k] := order[k - 1]; Dec(k); end;
      order[k] := i;
      Inc(n);
    end;
  if n = 0 then Exit;
  SetLength(taken, ProcCount);
  for i := 0 to ProcCount - 1 do taken[i] := ObjProcIsExported(i) or not ObjProcIsDefined(i);
  for i := 0 to ProcAddrFixCount - 1 do
    if (ProcAddrFix[i].ProcIdx >= 0) and (ProcAddrFix[i].ProcIdx < ProcCount) then
      taken[ProcAddrFix[i].ProcIdx] := True;
  for i := 0 to CDRCount - 1 do
    if (CDRKind[i] = CDR_PROC) and (CDRTarget[i] >= 0) and (CDRTarget[i] < ProcCount) and
       not (CDRPc32[i] and (CDRAddend[i] <> 0) and (CDRAddend[i] <> -4)) then
      taken[CDRTarget[i]] := True;
  SetLength(sec, ProcCount);
  SetLength(mixed, ProcCount);
  repeat
    changed := False;
    for i := 0 to ProcCount - 1 do begin sec[i] := ''; mixed[i] := False; end;
    for i := 0 to CallFixCount - 1 do
    begin
      callee := CallFix[i].ProcIdx;
      if (callee < 0) or (callee >= ProcCount) or taken[callee] then Continue;
      caller := OwnerOf(CallFix[i].CodePos);
      if caller = callee then Continue;
      if caller < 0 then begin mixed[callee] := True; Continue; end;
      if SecOf(caller) = '' then mixed[callee] := True
      else if sec[callee] = '' then sec[callee] := SecOf(caller)
      else if sec[callee] <> SecOf(caller) then
      begin
        if InitLike(sec[callee]) and InitLike(SecOf(caller)) then sec[callee] := '.ref.text'
        else mixed[callee] := True;
      end;
    end;
    for i := 0 to ProcCount - 1 do
      if (not taken[i]) and (not mixed[i]) and (sec[i] <> '') and (SecOf(i) = '') then
      begin
        if Length(ProcSectionName) <= i then SetLength(ProcSectionName, ProcCount + 1);
        ProcSectionName[i] := sec[i];
        changed := True;
      end;
  until not changed;
end;

procedure ObjPlanCuts(firstSecSym: Integer);
var i, j, gap, t: Integer; s, u: AnsiString;
begin
  SetLength(ObjCutOff, ProcCount + 3);
  SetLength(ObjCutName, ProcCount + 3);
  SetLength(ObjCutFull, ProcCount + 3);
  ObjCutOff[0] := 0; ObjCutName[0] := ''; ObjCutFull[0] := '.text';
  ObjCutCount := 1;
  if FunctionSections then
  begin
    for i := 0 to ProcCount-1 do
      if ObjProcIsDefined(i) then ObjCutAddProc(i);
    if InitThunkOff >= 0 then ObjCutAdd(InitThunkOff, OBJ_INIT_THUNK_NAME);
    if FiniThunkOff >= 0 then ObjCutAdd(FiniThunkOff, OBJ_FINI_THUNK_NAME);
    { shell sort [1..] by offset, then drop repeats (the first name stands) }
    gap := (ObjCutCount - 1) div 2;
    while gap > 0 do
    begin
      for i := 1 + gap to ObjCutCount - 1 do
      begin
        t := ObjCutOff[i]; s := ObjCutName[i]; u := ObjCutFull[i];
        j := i;
        while (j - gap >= 1) and (ObjCutOff[j - gap] > t) do
        begin
          ObjCutOff[j] := ObjCutOff[j - gap]; ObjCutName[j] := ObjCutName[j - gap];
          ObjCutFull[j] := ObjCutFull[j - gap];
          j := j - gap;
        end;
        ObjCutOff[j] := t; ObjCutName[j] := s; ObjCutFull[j] := u;
      end;
      gap := gap div 2;
    end;
    j := 1;
    for i := 1 to ObjCutCount - 1 do
      if ObjCutOff[i] <> ObjCutOff[j - 1] then
      begin
        ObjCutOff[j] := ObjCutOff[i]; ObjCutName[j] := ObjCutName[i];
        ObjCutFull[j] := ObjCutFull[i];
        Inc(j);
      end;
    ObjCutCount := j;
  end;
  SetLength(ObjCutShndx, ObjCutCount);
  SetLength(ObjCutSym, ObjCutCount);
  SetLength(ObjCutRelAt, ObjCutCount);
  SetLength(ObjCutRelN, ObjCutCount);
  SetLength(ObjCutRelaNm, ObjCutCount);
  ObjCutShndx[0] := 1;
  ObjCutSym[0] := 1;
  for i := 1 to ObjCutCount - 1 do
  begin
    ObjCutShndx[i] := 0;
    ObjCutSym[i] := firstSecSym + i - 1;
  end;
  ObjRelCount := 0;
  ObjCodeRefCross := 0;
  ObjCodeRefStale := 0;
end;

{ The CodeRefs that cross a cut, as PC32s. A slot whose bytes do not hold the
  displacement its record describes is STALE -- the record outlived the code it
  was taken for -- and relocating it would write over whatever is there now, so
  it is counted and refused rather than trusted. None has been seen; the count
  is printed so that stays a measurement. }
procedure ObjPushCodeRefs;
var i, pos, tgt: Integer; baked: Int64;
begin
  if ObjCutCount <= 1 then Exit;
  for i := 0 to CodeRefCount - 1 do
  begin
    pos := CodeRefPos[i];
    tgt := CodeRefTarget[i];
    if (pos < 0) or (pos + 4 > CodeLen) or (tgt < 0) or (tgt >= CodeLen) then Continue;
    if ObjCutOf(pos) = ObjCutOf(tgt) then Continue;
    baked := Int64(Code[pos]) or (Int64(Code[pos+1]) shl 8) or
             (Int64(Code[pos+2]) shl 16) or (Int64(Code[pos+3]) shl 24);
    { aarch64: the site is a b/bl (IREmitCodeCall's runtime-stub call) whose
      imm26 must reach a stub in another section: R_AARCH64_CALL26 (bl) or
      JUMP26 (b) against the target's section. It was read as an x86 rel32,
      always "stale", and left unrelocated -- a bl that only worked while the
      linker kept the sections in order. feature-aarch64-kernel-mode-codegen }
    if TargetArch = TARGET_AARCH64 then
    begin
      if ((baked and $7C000000) <> $14000000) or
         (pos + (((baked and $03FFFFFF) xor $02000000) - $02000000) * 4 <> tgt) then
      begin
        Inc(ObjCodeRefStale);
        Continue;
      end;
      Inc(ObjCodeRefCross);
      if (baked and $80000000) <> 0 then
        ObjRelPush(pos, ObjTextSym(tgt), 283, ObjTextRel(tgt))
      else
        ObjRelPush(pos, ObjTextSym(tgt), 282, ObjTextRel(tgt));
      Continue;
    end;
    if baked >= $80000000 then baked := baked - $100000000;
    if baked <> Int64(tgt) - (pos + 4) then
    begin
      Inc(ObjCodeRefStale);
      Continue;
    end;
    Inc(ObjCodeRefCross);
    ObjRelPush(pos, ObjTextSym(tgt), 2, ObjTextRel(tgt) - 4);
  end;
end;

{ Group the collected entries by the cut their SITE is in, keeping their order
  within a cut, and make each site section-relative. Run ONCE: a second pass
  would read the relative sites as absolute ones. }
procedure ObjGroupRelocs;
var i, c, n: Integer;
    cutOf: array of Integer;
    sPos, sAdd: array of Int64; sSym, sTyp, fill: array of Integer;
begin
  { A RELA field holds ZERO, as gas writes it, not the displacement the call
    or lea was baked with. GNU ld and pxx --link ignore the bytes (S+A-P
    overwrites them), but GRUB does not: grub-mkimage and its module loader
    (kern/x86_64/dl.c) compute *field + A + S - P, so a baked displacement
    was counted twice -- every intra-object call in a pxx GRUB module
    landed elsewhere (grub_pci_iterate returning before its first hook, a
    3500-page allocation). Last use of these bytes is ObjPushCodeRefs'
    stale check above. x86-64 only: aarch64 has instruction-field types. }
  if TargetArch = TARGET_X86_64 then
    for i := 0 to ObjRelCount - 1 do
      case ObjRelType[i] of
        1: for n := 0 to 7 do Code[ObjRelPos[i] + n] := 0;         { R_X86_64_64 }
        2, 4, 9, 10, 11: for n := 0 to 3 do Code[ObjRelPos[i] + n] := 0;  { PC32 PLT32 GOTPCREL 32 32S }
      end;
  for c := 0 to ObjCutCount - 1 do ObjCutRelN[c] := 0;
  SetLength(cutOf, ObjRelCount);
  for i := 0 to ObjRelCount - 1 do
  begin
    cutOf[i] := ObjCutOf(ObjRelPos[i]);
    Inc(ObjCutRelN[cutOf[i]]);
  end;
  n := 0;
  for c := 0 to ObjCutCount - 1 do begin ObjCutRelAt[c] := n; n := n + ObjCutRelN[c]; end;
  if ObjCutCount > 1 then
  begin
    SetLength(sPos, ObjRelCount); SetLength(sAdd, ObjRelCount);
    SetLength(sSym, ObjRelCount); SetLength(sTyp, ObjRelCount);
    SetLength(fill, ObjCutCount);
    for c := 0 to ObjCutCount - 1 do fill[c] := ObjCutRelAt[c];
    for i := 0 to ObjRelCount - 1 do
    begin
      c := cutOf[i];
      sPos[fill[c]] := ObjRelPos[i] - ObjCutOff[c];
      sAdd[fill[c]] := ObjRelAddn[i];
      sSym[fill[c]] := ObjRelSym[i];
      sTyp[fill[c]] := ObjRelType[i];
      Inc(fill[c]);
    end;
    for i := 0 to ObjRelCount - 1 do
    begin
      ObjRelPos[i] := sPos[i]; ObjRelAddn[i] := sAdd[i];
      ObjRelSym[i] := sSym[i]; ObjRelType[i] := sTyp[i];
    end;
  end;
end;

{ Number the cut sections: cut c >= 1 gets its .text from `firstShndx` on,
  followed directly by its .rela.text when it has any relocation. Returns the
  next free index. }
function ObjNumberCuts(firstShndx: Integer): Integer;
var c, n: Integer;
begin
  n := firstShndx;
  for c := 1 to ObjCutCount - 1 do
  begin
    ObjCutShndx[c] := n;
    Inc(n);
    if ObjCutRelN[c] > 0 then Inc(n);
  end;
  ObjNumberCuts := n;
end;


function ObjProcBind(procIdx: Integer): Byte;
{ The st_info BINDING NIBBLE, already shifted: $10 GLOBAL, $20 WEAK.

  WHY THE RUNTIME IS WEAK AND THE PROGRAM IS NOT. crtl is pulled into every
  --emit-obj object WHOLESALE -- a two-line .c comes out with 117 global
  definitions, 116 of them crtl -- so any two pxx objects collide on all 116 and
  ld refuses the link outright. WEAK makes the linker keep one definition and
  discard the rest, which is what every C runtime does for the same reason.

  NOT LOCAL, and the difference matters. A self-contained runtime per object
  looks like the tidier answer and is wrong: object A's `malloc` would take from
  A's heap and object B's `free` would return to B's, so a pointer crossing a
  translation unit corrupts rather than collides. Weak keeps ONE copy of the
  code, and that copy carries its own state's addresses, so every caller reaches
  the same allocator AND the same heap.

  THAT ARGUMENT COVERS STATE REACHED THROUGH CODE AND NOTHING ELSE, which is why
  the data half of this change exists. A program that reads `errno` or `optind`
  BY NAME never goes through a crtl routine, so no surviving copy funnels it --
  and those had no linkage at all, so two objects kept separate copies in
  silence. Measured by frankD against gcc: `errno=0 strerror=[]` where gcc says
  `errno=2 strerror=[No such file or directory]`, and busybox's `cat` losing its
  reason string and taking `-u` as a filename, one bug each. So the state is
  exported weak alongside the code; see ObjDataIsRuntime.
  bug-a-every-object-defines-the-whole-of-crtl-globally-so-no-two-objects-link }
begin
  if ProcObjRuntimeCopy[procIdx] or ObjProcIsBuiltinRtl(procIdx) or ProcCWeakDef[procIdx] then ObjProcBind := $20
  else ObjProcBind := $10;
end;

function ObjRuntimeIsPrivate: Boolean;
{ Is crtl kept OUT of the object's link surface altogether -- LOCAL code, no
  exported state -- rather than shared WEAK as ObjProcBind argues above?

  On an ESP platform, yes, and weak is actively wrong there. The host is an
  ESP-IDF image that links its own libc (picolibc) and reaches it from IDF
  itself, so the picolibc members holding `close`, `read`, `malloc`, `stdout`
  and the rest are pulled whatever we do. STRONG beats WEAK without a
  diagnostic, so a weak crtl gets overridden PIECEMEAL: crtl's printf writing
  through picolibc's `stdout`, a different FILE layout. And GLOBAL, which is
  what these writers emitted before, is 41 `multiple definition` errors and no
  image -- measured 2026-09-24 on a printf hello for esp32c3 (gettimeofday,
  close, select, malloc, memcpy, stdin/stdout/stderr, errno as TLS vs non-TLS).

  The objection ObjProcBind raises against LOCAL -- two objects' heaps -- does
  not arise here: under PXX_ESP_IDF crtl's malloc/free reach the IDF heap
  (calloc/free externals), so every object shares one allocator anyway. What
  stays per-object is crtl's own bookkeeping (its FILE table, errno, optind),
  which is the Pascal RTL's position on this platform already: every RTL
  routine is LOCAL so an object cannot collide with its host over an RTL name.
  And the imports crtl makes of the host by the same NAME it defines -- the U
  `read` beside crtl's T `read` -- only reach IDF when crtl's copy is local;
  exported, the linker binds them back to crtl itself. }
begin
  ObjRuntimeIsPrivate := (TargetPlatform = PLATFORM_ESP) or PrivateRuntime;
end;

function ObjProcSize(procIdx: Integer): Int64;
begin
  if ProcBodyEnd[procIdx] > Procs[procIdx].BodyAddr then
    Result := ProcBodyEnd[procIdx] - Procs[procIdx].BodyAddr
  else
    Result := 0;
end;

{ An entry stub that calls the body right after it (ProcEntryStubLen): the
  body is a local function of its own, <name>.pxx_body, and the routine's
  symbol covers the stub. A call inside one symbol is "unannotated
  intra-function call" to objtool (Linux's x86_pmu_handle_irq). 0 = none. }
function ObjProcStubLen(procIdx: Integer): Integer;
begin
  Result := 0;
  if (procIdx < Length(ProcEntryStubLen)) and (ProcEntryStubLen[procIdx] > 0) and
     (ObjProcSize(procIdx) > ProcEntryStubLen[procIdx]) then
    Result := ProcEntryStubLen[procIdx];
end;

function ObjProcSymSize(procIdx: Integer): Int64;
begin
  if ObjProcStubLen(procIdx) > 0 then Result := ObjProcStubLen(procIdx)
  else Result := ObjProcSize(procIdx);
end;

function ObjDataIsCandidate(i: Integer): Boolean;
{ Is symbol `i` a C file-scope variable that took global storage?

  SymObjDataScope is MEMBERSHIP and the linkage flags are not: SymObjDataExternOnly and
  SymCStaticLink both default to False, and False is a meaningful answer for
  each, so neither can separate a C global from the several thousand RTL globals
  that share Syms. Asking the linkage first is how an export pass ends up
  exporting the whole runtime. }
begin
  ObjDataIsCandidate := (i >= 0) and (i < SymCount) and
                        (SymObjDataScope[i] or SymObjRuntimeCopy[i]) and
                        (Syms[i].Kind = skGlobal) and (Syms[i].Name <> '');
end;

function ObjDataIsRuntime(i: Integer): Boolean;
{ Is this one of pxx's OWN C runtime's variables, rather than the user's?

  RUNTIME WINS OVER SCOPE WHEN BOTH ARE SET, and that combination is the common
  case rather than a corner: `#include <stdio.h>` puts `extern FILE *stdin;` in
  the USER's translation unit, so the user's file really does declare it, while
  crtl holds the DEFINITION. Asking only "did the user's file mention this name"
  therefore called `stdin` and `stdout` the program's own, and two objects that
  both included stdio.h collided on them -- before reaching the 116 code
  symbols, and for a different reason.

  The question that answers correctly is WHOSE DEFINITION, not whose mention. A
  crtl definition makes it runtime state however many user files declare it.
  bug-a-every-object-defines-the-whole-of-crtl-globally-so-no-two-objects-link }
begin
  ObjDataIsRuntime := ObjDataIsCandidate(i) and SymObjRuntimeCopy[i];
end;

function ObjDataIsImport(i: Integer): Boolean;
{ Every declaration of this NAME said `extern` and none defined it. Rule 3 of
  C 6.9.2 as the ticket states it -- and note `static` wins outright, because an
  internal-linkage name is never undefined-elsewhere.

  A NAME OUR OWN RUNTIME OWNS IS NEVER IMPORTED, whatever the fold says. We
  ship a C runtime; asking the host's libc for a piece of its state is how a
  non-TLS reference to `errno` meets glibc's TLS one, and ld does not warn --
  it refuses libc.so outright with "bad value". A translation unit that pulls
  crtl's declaration of errno without pulling the module that defines it is
  the shape that reaches here, and it is a real one: test_shared_lib.c does it.
  The answer is a private slot, which is what it had before this ticket, not an
  UND that the linker will resolve into a different runtime. }
begin
  { --shared-runtime is the exception, and the reason it exists: the runtime
    object linked beside this one DOES own the definition, so the private slot
    would be a second, never-initialised stdout (measured: toybox's xprintf
    passed NULL to ferror). }
  { ...and so are the bounds the LINKER defines: no runtime owns them, a
    private slot is two equal zeros-or-garbage, and crtl's xtensa
    __pxx_run_initializers walked one into a nil call.
    feature-xtensa-objects-run-their-initialisers }
  { ...and the TLS template pxx --link describes with __pxx_tls_image,
    _filesz, _memsz and _align: crtl's pthread_create reads them WEAKLY to
    give each new thread its ELF TLS block, and a private slot would be a
    nonzero "template" of garbage size. feature-a-pxx-link-has-no-elf-tls }
  ObjDataIsImport := ObjDataIsCandidate(i) and SymObjDataExternOnly[i] and
                     (not SymCStaticLink[i]) and
                     ((not SymObjRuntimeCopy[i]) or SharedRuntime or
                      (Syms[i].Name = '__init_array_start') or
                      (Syms[i].Name = '__init_array_end') or
                      (Copy(Syms[i].Name, 1, 10) = '__pxx_tls_'));
end;

var ObjRtSharedUnit: Integer = -2;   { Strs[] index of 'pxxcio', looked up once }

function ObjDataIsRuntimeStatic(i: Integer): Boolean;
{ One of crtl's own file-scope `static`s: the rand seed, strtok's cursor, the
  FILE table, getopt's position, the per-thread ctype, the passwd buffers.

  A default object is one .text and its calls are baked, so each object runs
  ITS OWN copy of srand, rand and strtok, and a LOCAL static gives each copy
  its own state: srand in one object did not seed rand in another, and
  strtok(NULL) in the second segfaulted (toybox: uselocale in main.c, wcwidth
  in fold.c still "C"). ObjProcBind's "one surviving copy carries the state"
  only holds where calls are relocated (--function-sections).

  So the state is exported WEAK under a reserved name (ObjNameRuntimeStatics),
  and every reference already names an exported symbol
  (ObjDataExportSymForOff): N objects bind to ONE copy, whichever object's code
  runs. That is the 2026-11-14 object-model decision, self-contained and
  mergeable. ESP keeps crtl private (ObjRuntimeIsPrivate).

  pxxcio's unit globals too: they are atexit's table (gAtExitFns, gAtExitCap,
  gAtExitCount), and crtl's atexit/exit reach it through the builtin RTL's
  __pxx_atexit, so a handler registered in one object was never run by the
  other's exit. pxxcio has no initialisation section, so one shared copy is
  never re-set per object. builtinheap's state stays per object: its unit
  initialisation runs in every object, and blocks already cross objects
  correctly (measured: 2000 blocks malloc'd in one object and freed in the
  other, none corrupted).
  bug-a-default-emit-obj-objects-each-keep-private-crtl-state }
begin
  if ObjRtSharedUnit = -2 then ObjRtSharedUnit := InternStr('pxxcio');
  ObjDataIsRuntimeStatic :=
    ((ObjDataIsCandidate(i) and SymCStaticLink[i] and SymObjRuntimeCopy[i]) or
     ((i >= 0) and (i < SymCount) and (Syms[i].Kind = skGlobal) and
      (Syms[i].Name <> '') and (i < Length(SymUnitIdx)) and
      (SymUnitIdx[i] = ObjRtSharedUnit) and EmitObjMode and not EmitSharedMode))
    and not ObjRuntimeIsPrivate and
    { the writers that name them (ObjNameRuntimeStatics): writeELFRelX64General
      (x86-64, aarch64) and writeELFRel386General (i386, arm32). xtensa and
      riscv32 objects go through writeELF32Rel, which would export them
      GLOBAL under their bare names (measured: check_xtensa_posix_main,
      `multiple definition of gAtExitFns`). }
    ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64) or
     (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32));
end;

var
  ObjUnrefSet: array of Boolean;           { see ObjDataUnreferenced }
  ObjUnrefFor: Integer = -1;               { the GlobFixCount + CDRCount + SymCount it was built for }

function ObjDataUnreferenced(i: Integer): Boolean;
{ i386: a .bss global that pxx itself put in every object, and that nothing
  in this one names: crtl's shared runtime state (weak, so the object that
  uses it brings its own copy, ObjDataIsRuntimeStatic) and the slot of a C
  global register variable (CRewriteGlobalRegVars, __pxx_greg_*). Written,
  each kept its bytes and the unnamed runtime slots beside it: 48 bytes of
  every Linux setup object that uses neither. The set is built once per
  object, from the code's .bss references (GlobFix) and the initialisers'
  (CDR_SYM). }
var j, k, o, n, stamp: Integer;
  function Candidate(q: Integer): Boolean;
  begin
    Candidate := (Syms[q].Kind = skGlobal) and (Syms[q].Offset >= 0) and
      (not SymOffIsData(Syms[q].Offset)) and (SymAllocSize[q] > 0) and
      (ObjDataIsRuntimeStatic(q) or
       (Copy(Syms[q].Name, 1, 11) = '__pxx_greg_'));
  end;
begin
  Result := False;
  if (TargetArch <> TARGET_I386) or (not IsCFrontend) then Exit;
  stamp := GlobFixCount + CDRCount * 7 + SymCount * 131;
  if (ObjUnrefFor <> stamp) or (Length(ObjUnrefSet) < SymCount) then
  begin
    SetLength(ObjUnrefSet, SymCount);
    for j := 0 to SymCount - 1 do
    begin
      ObjUnrefSet[j] := False;
      if not Candidate(j) then Continue;
      o := Syms[j].Offset; n := SymAllocSize[j];
      ObjUnrefSet[j] := True;
      for k := 0 to GlobFixCount - 1 do
        if (not SymOffIsData(GlobFix[k].BSSoff)) and (GlobFix[k].BSSoff >= o) and
           (GlobFix[k].BSSoff < o + n) then begin ObjUnrefSet[j] := False; Break; end;
      if ObjUnrefSet[j] then
        for k := 0 to CDRCount - 1 do
          if (CDRKind[k] = CDR_SYM) and ((CDRTarget[k] = j) or
             ((Syms[CDRTarget[k]].Kind = skGlobal) and (Syms[CDRTarget[k]].Offset >= o) and
              (Syms[CDRTarget[k]].Offset < o + n))) then begin ObjUnrefSet[j] := False; Break; end;
    end;
    ObjUnrefFor := stamp;
    if PxxDbgEnabled('obj.unref') then
      for j := 0 to SymCount - 1 do
        if (Copy(Syms[j].Name, 1, 11) = '__pxx_greg_') or (Pos('gAtExit', Syms[j].Name) > 0) then
          writeln(StdErr, 'obj.unref: ', Syms[j].Name, ' cand=', Candidate(j), ' unref=', ObjUnrefSet[j],
                  ' kind=', Ord(Syms[j].Kind), ' off=', Syms[j].Offset, ' size=', SymAllocSize[j]);
  end;
  if (i >= 0) and (i < Length(ObjUnrefSet)) then Result := ObjUnrefSet[i];
end;

function ObjDataIsLocal(i: Integer): Boolean;
begin
  ObjDataIsLocal := ObjDataIsCandidate(i) and SymCStaticLink[i] and
                    (not ObjDataIsRuntimeStatic(i)) and (not ObjDataUnreferenced(i));
end;

function ObjDataExportInfo(i: Integer): Byte;
{ st_info for an exported data symbol: $11 GLOBAL OBJECT, $21 WEAK OBJECT.
  The runtime's state is weak for the same reason its code is -- see
  ObjProcBind, which carries the argument and the measurement. }
begin
  if SymObjRuntimeCopy[i] or SymObjDataWeak[i] or ObjDataIsRuntimeStatic(i) then
    ObjDataExportInfo := $21
  else ObjDataExportInfo := $11;
  if SymElfTls[i] then ObjDataExportInfo := (ObjDataExportInfo and $F0) or 6;  { STT_TLS }
end;

function ObjDataIsExport(i: Integer): Boolean;
{ A definition with external linkage: not static, and not extern-only. Covers
  both an initialised definition and a tentative one, which is deliberate --
  `extern T n;` then a bare `T n;` is a DEFINITION and SymObjDataExternOnly has
  already been folded back to False for it. }
begin
  ObjDataIsExport := ((ObjDataIsCandidate(i) and (not SymCStaticLink[i]) and
                      (not SymObjDataExternOnly[i]) and
                      not (SymObjRuntimeCopy[i] and ObjRuntimeIsPrivate))
                     or ObjDataIsRuntimeStatic(i)) and (not ObjDataUnreferenced(i));
end;

const OBJ_RT_STATIC_PREFIX = '__pxx_crtl_static.';

{ crtl's statics take a reserved name before any symbol name is measured, so
  a user's own global `ctype_tab` or `pw_fp` can neither take their place nor
  be taken over by them. The `.` keeps the name out of C's spelling space.
  Every object built by the same compiler spells them the same, which is what
  makes them one. See ObjDataIsRuntimeStatic. }
procedure ObjNameRuntimeStatics;
var j: Integer;
begin
  for j := 0 to SymCount - 1 do
    if ObjDataIsRuntimeStatic(j) and
       (Copy(Syms[j].Name, 1, Length(OBJ_RT_STATIC_PREFIX)) <> OBJ_RT_STATIC_PREFIX) then
      Syms[j].Name := OBJ_RT_STATIC_PREFIX + Syms[j].Name;
end;

{ -fcommon: an exported C global that no declaration initialised, in no
  named section, not thread-local and not weak, is SHN_COMMON -- value = its
  alignment, size = its size -- and the linker merges every object's copy
  with the one real definition. Its .bss slot stays and is unnamed; every
  reference already names the symbol (ObjDataExportSymForOff).
  feature-c-fcommon-tentative-definitions-are-common-symbols }
function ObjDataIsCommon(i: Integer): Boolean;
begin
  ObjDataIsCommon := CObjCommon and ObjDataIsExport(i) and
                     (i < Length(SymCHasInit)) and (not SymCHasInit[i]) and
                     (not SymOffIsData(Syms[i].Offset)) and (not SymElfTls[i]) and
                     (not SymObjDataWeak[i]) and (SymAllocSize[i] > 0) and
                     { the runtime's shared state is a WEAK definition, not a
                       tentative one of the user's (ObjDataIsRuntimeStatic) }
                     (not ObjDataIsRuntimeStatic(i)) and
                     ((i >= Length(SymSectionName)) or (SymSectionName[i] = ''));
end;

function ObjCommonAlign(i: Integer): Integer;
var a: Integer;
begin
  a := 1;
  while (a < 16) and (SymAllocSize[i] mod (a * 2) = 0) do a := a * 2;
  if a > 8 then a := 8;
  ObjCommonAlign := a;
end;

{ A typed const that DCE left unreferenced goes to .rodata. Baking
  (TryBakeConstArrayIntoData) puts a literal array in .data -- SRAM on
  ESP-IDF -- and keeps it writable because {$J+} lets a program assign it.
  Once DCE has removed every routine that names it (IPIO2, the 480-byte trig
  reduction table, in a program that does no trig), nothing can read or
  write it, and flash holds it for free.

  Live is any reference into [start, end): a surviving code reference
  (GlobFix, Fixups), a data word pointing into it or stored in it
  (DataPtrFix), or a self-relative word at either end (DataRelFix). These tables are read AFTER
  DceRun compacted them, which is what makes "dead" mean unreachable rather
  than merely unwritten. Exported and imported names are never candidates:
  code outside this object can reach them. Called from ObjRoPrepare. }
{ A C const object moved to .rodata takes the zero padding after it, up to
  the next data symbol, when that is shorter than 16 bytes and no other
  read-only range starts in it. Left behind, the padding would begin the RW
  piece, which keeps the padding's residue and not the next variable's
  (RwPieceModulus). }
function ConstObjPaddedEnd(e: Integer): Integer;
var k, d, nxt, x: Integer;
begin
  Result := e;
  nxt := DataLen;
  for k := 0 to SymCount - 1 do
    if (Syms[k].Kind = skGlobal) and SymOffIsData(Syms[k].Offset) and (SymAllocSize[k] > 0) then
    begin
      d := SymOffDataPart(Syms[k].Offset);
      if (d >= e) and (d < nxt) then nxt := d;
    end;
  if (nxt <= e) or (nxt - e >= RO_RESIDUE) then Exit;
  for x := e to nxt - 1 do
    if Data[x] <> 0 then Exit;
  for k := 0 to RoRangeCount - 1 do
    if (RoRangeStart[k] >= e) and (RoRangeStart[k] < nxt) then Exit;
  for k := 0 to RoAddCount - 1 do
    if (RoAddS[k] >= e) and (RoAddS[k] < nxt) then Exit;
  Result := nxt;
end;

{ ...and the zero padding BEFORE it, when that starts where another read-only
  range ends: the alignment padding its own allocation laid down. Left behind
  it is an RW piece of its own, with no symbol, which keeps the 16-byte
  residue: since the _Complex layouts are pulled into every C file
  (047fff63a8) `greeting` sits 8-aligned after an RO range, and `counter`
  moved to .data+0x10. Only a run shorter than 16 bytes, all zero, with no
  symbol in it and nothing pointing into it.
  bug-c-esp-object-data-keeps-the-padding-before-a-const-object }
function ConstObjPaddedStart(d: Integer): Integer;
var k, p, x, s: Integer;
begin
  Result := d;
  p := -1;
  for k := 0 to RoRangeCount - 1 do
    if (RoRangeEnd[k] <= d) and (RoRangeEnd[k] > p) then p := RoRangeEnd[k];
  for k := 0 to RoAddCount - 1 do
    if (RoAddE[k] <= d) and (RoAddE[k] > p) then p := RoAddE[k];
  if (p < 0) or (p >= d) or (d - p >= RO_RESIDUE) or (p < DataResvLen) then Exit;
  for x := p to d - 1 do
    if Data[x] <> 0 then Exit;
  for k := 0 to SymCount - 1 do
    if (Syms[k].Kind = skGlobal) and SymOffIsData(Syms[k].Offset) and (SymAllocSize[k] > 0) then
    begin
      s := SymOffDataPart(Syms[k].Offset);
      if (s < d) and (s + SymAllocSize[k] > p) then Exit;
    end;
  for k := 0 to GlobFixCount - 1 do
    if SymOffIsData(GlobFix[k].BSSoff) then
    begin
      x := SymOffDataPart(GlobFix[k].BSSoff);
      if (x >= p) and (x < d) then Exit;
    end;
  for k := 0 to FixCount - 1 do
    if (Fixups[k].DataOff >= p) and (Fixups[k].DataOff < d) then Exit;
  for k := 0 to DataPtrFixCount - 1 do
    if ((DataPtrFix[k].TargetOff >= p) and (DataPtrFix[k].TargetOff < d)) or
       ((DataPtrFix[k].DataPos >= p) and (DataPtrFix[k].DataPos < d)) then Exit;
  for k := 0 to DataRelFixCount - 1 do
    if ((DataRelFixPos[k] >= p) and (DataRelFixPos[k] < d)) or
       ((DataRelFixTarget[k] >= p) and (DataRelFixTarget[k] < d)) then Exit;
  Result := p;
end;

procedure ObjRoAdoptDeadTypedConsts;
var k, i, j, d, e, t: Integer;
    live, relTouch: Boolean;

  { Half-open. An address equal to `e` is the NEXT object's start far more
    often than this one's end -- a pointer stored right after TableB in the
    fixture aimed there -- and a real one-past-the-end reference comes with a
    reference to the start, which keeps the table anyway. }
  function DeadConstRefIn(x: Integer): Boolean;
  begin
    Result := (x >= d) and (x < e);
  end;

begin
  if NoRoData then Exit;
  RoAddCount := 0;
  for k := 0 to SymCount - 1 do
    if (Syms[k].Kind = skGlobal) and SymOffIsData(Syms[k].Offset) and
       (SymAllocSize[k] > 0) and (not ObjDataIsExport(k)) and
       (not ObjDataIsImport(k)) then
    begin
      d := SymOffDataPart(Syms[k].Offset);
      e := d + SymAllocSize[k];
      live := False;
      i := 0;
      while (not live) and (i < GlobFixCount) do
      begin
        if SymOffIsData(GlobFix[i].BSSoff) and DeadConstRefIn(SymOffDataPart(GlobFix[i].BSSoff)) then
          live := True;
        Inc(i);
      end;
      i := 0;
      while (not live) and (i < FixCount) do
      begin
        if DeadConstRefIn(Fixups[i].DataOff) then live := True;
        Inc(i);
      end;
      i := 0;
      while (not live) and (i < DataPtrFixCount) do
      begin
        if DeadConstRefIn(DataPtrFix[i].TargetOff) or DeadConstRefIn(DataPtrFix[i].DataPos) then live := True;
        Inc(i);
      end;
      i := 0;
      relTouch := False;
      while (not relTouch) and (i < DataRelFixCount) do
      begin
        if DeadConstRefIn(DataRelFixPos[i]) or DeadConstRefIn(DataRelFixTarget[i]) then relTouch := True;
        Inc(i);
      end;
      { A C object whose type is const goes to .rodata referenced or not, as
        gcc puts it -- unless a self-relative word has an end in it (both ends
        must share a section; ObjRoPrepare refuses the split otherwise).
        bug-c-xtensa-object-data-puts-a-dead-runtime-string-and-const-arrays-ahead-of-user-data }
      if relTouch then live := True
      else if (k < Length(SymCConstObj)) and SymCConstObj[k] then
      begin
        live := False;
        e := ConstObjPaddedEnd(e);
        d := ConstObjPaddedStart(d);
      end;
      if not live then RoAddPush(d, e);
    end;
  { ascending by start, as RoMergeAdded needs }
  for i := 1 to RoAddCount - 1 do
  begin
    j := i;
    while (j > 0) and (RoAddS[j - 1] > RoAddS[j]) do
    begin
      t := RoAddS[j]; RoAddS[j] := RoAddS[j - 1]; RoAddS[j - 1] := t;
      t := RoAddE[j]; RoAddE[j] := RoAddE[j - 1]; RoAddE[j - 1] := t;
      Dec(j);
    end;
  end;
  if PxxDbgEnabled('a.datamap') then
    for i := 0 to RoAddCount - 1 do
      WriteLn('PXXDBG a.datamap   dead typed const to .rodata: ', RoAddE[i] - RoAddS[i],
              'B @', RoAddS[i]);
  RoMergeAdded;
end;

var
  { ObjDataIsReferenced's index of the fixup lists (see there). Rebuilt when
    GlobFixCount, CDRCount or the symbol count move. }
  ODRefGF: Integer = -1;
  ODRefCDR: Integer = -1;
  ODRefSyms: Integer = -1;
  ODRefOff: array of Integer;
  ODRefOffN: Integer = 0;
  ODRefSym: array of Boolean;

procedure ObjDataRefIndexBuild;
var k, n, gap, i, j, t: Integer;
begin
  SetLength(ODRefOff, 2 * GlobFixCount + 1);
  n := 0;
  for k := 0 to GlobFixCount - 1 do
    if not SymOffIsData(GlobFix[k].BSSoff) then
    begin
      ODRefOff[n] := GlobFix[k].BSSoff;
      Inc(n);
      { an inline asm address inside a global names the global too
        (GlobFixBase): Linux's sparse-vmemmap.c reaches boot_cpu_data only
        through _static_cpu_has's cap_byte, and unreferenced, the import had
        no symbol to relocate against }
      if (k < Length(GlobFixBase)) and (GlobFixBase[k] >= 0) then
      begin
        ODRefOff[n] := GlobFixBase[k];
        Inc(n);
      end;
    end;
  { shell sort, ascending }
  gap := n div 2;
  while gap > 0 do
  begin
    for i := gap to n - 1 do
    begin
      t := ODRefOff[i];
      j := i;
      while (j >= gap) and (ODRefOff[j - gap] > t) do
      begin
        ODRefOff[j] := ODRefOff[j - gap];
        j := j - gap;
      end;
      ODRefOff[j] := t;
    end;
    gap := gap div 2;
  end;
  ODRefOffN := n;
  SetLength(ODRefSym, SymCount + 1);
  for k := 0 to SymCount do ODRefSym[k] := False;
  for k := 0 to CDRCount - 1 do
    if (CDRKind[k] = CDR_SYM) and (CDRTarget[k] >= 0) and (CDRTarget[k] <= SymCount) then
      ODRefSym[CDRTarget[k]] := True;
  ODRefGF := GlobFixCount;
  ODRefCDR := CDRCount;
  ODRefSyms := SymCount;
end;

function ObjDataIsReferenced(i: Integer): Boolean;
{ Does any relocation actually reach this symbol's own slot?

  gcc emits UND only for an imported name the translation unit USES, and an
  unreferenced UND would be a name this object asks the linker to find for no
  reason. The reference test is an exact match on the symbol's base, which is
  what every measured C shape produces: a constant index and a field offset are
  computed after the LEA, so `ia[5]`, `st.c` and `ta[4].y` all relocate to the
  bare base.

  It used to scan GlobFix and the CDR list for every symbol it was asked
  about, and the object writers ask about every symbol, several times: on gcc's
  lto/lto-lang.cc that was 53 percent of a 52-second compile. The fixup lists
  are complete by the time an object is written, so they are indexed once (a
  sorted array of the non-data fixup offsets, and a flag per symbol for the
  initialiser references) and the index is rebuilt if either list or the
  symbol table changes size. The only in-place rewrites after that point
  (Obj386DropDeadLiterals) touch data offsets and CDR_DATA rows, which this
  test does not read. }
var lo, hi, mid, off: Integer;
begin
  if (ODRefGF <> GlobFixCount) or (ODRefCDR <> CDRCount) or (ODRefSyms <> SymCount) then
    ObjDataRefIndexBuild;
  ObjDataIsReferenced := False;
  if (i >= 0) and (i <= SymCount) and ODRefSym[i] then
  begin
    ObjDataIsReferenced := True;
    Exit;
  end;
  off := Syms[i].Offset;
  lo := 0;
  hi := ODRefOffN - 1;
  while lo <= hi do
  begin
    mid := (lo + hi) div 2;
    if ODRefOff[mid] = off then
    begin
      ObjDataIsReferenced := True;
      Exit;
    end;
    if ODRefOff[mid] < off then lo := mid + 1 else hi := mid - 1;
  end;
end;

function ObjDataShndx(i: Integer): Integer;
{ The x86-64 object's section index for a C global: 3 = .data for one
  CPlaceGlobalInData moved there, else 5 = .bss. }
begin
  if SymOffIsData(Syms[i].Offset) then ObjDataShndx := 3 else ObjDataShndx := 5;
end;

{ ---- an import reserves no .bss in an object --------------------------------
  `extern struct proc procs[128];` in a header gave EVERY object that included
  it a private 420 KB slot: the parser allocates storage for the declaration
  before anyone knows it will stay extern-only, and the object writer then
  names the import's UND symbol for every reference (ObjDataSymIndexForOff), so
  the slot is never addressed -- just carried. Ten Gibux objects carried 5.5 MB
  of .bss that way.

  The x86-64 object writer punches those slots out at write time, the shape of
  BssDropOff/BssRemap: stored offsets stay in ORIGINAL coordinates and are
  remapped where an offset leaves the compiler (a .bss-relative relocation
  addend, a .bss symbol's st_value, the section size). A hole is the import's
  slot rounded DOWN to the section alignment, so everything above it keeps its
  alignment. Small imports (an `extern int`) are left alone: under one
  alignment unit there is nothing to save.

  SAFE BY REFUSAL: an import is referenced only at its exact base offset, and
  that reference goes through its symbol. If any section-relative reference
  falls inside a hole anyway, the plan is abandoned and the object is written
  as before -- a bigger .bss, never a wrong address. Every other writer sees
  ObjBssHoleCount = 0, the identity. Gibux item 6. }
function ObjDataSymIndexForOff(bssOff: Integer): Integer; forward;
function ObjGlobFixDataSym(i: Integer; var add: Integer; var isImport: Boolean): Integer; forward;
function ObjSecAlign(req: Integer): Integer; forward;

var
  ObjBssHoleS, ObjBssHoleL: array of Integer;
  { a soft hole is one of ObjBssPlanGapDrops' runs: nothing addresses it (it
    checked every section-relative reference), so an offset in it can only
    be a dead runtime global's own base -- it clamps to the run's start }
  ObjBssHoleSoft: array of Boolean;
  ObjBssHoleCount: Integer;
  ObjBssDropTotal: Integer;

function ObjBssRemap(o: Integer): Integer;
var k, d: Integer;
begin
  d := 0;
  for k := 0 to ObjBssHoleCount - 1 do
    if o >= ObjBssHoleS[k] + ObjBssHoleL[k] then d := d + ObjBssHoleL[k]
    else if (o > ObjBssHoleS[k]) and ObjBssHoleSoft[k] then
      d := d + (o - ObjBssHoleS[k])
    else if o > ObjBssHoleS[k] then
      ErrorNoPos('internal: .bss offset ' + AIntToStr(o) + ' is inside a dropped import slot ['
                 + AIntToStr(ObjBssHoleS[k]) + ',' + AIntToStr(ObjBssHoleS[k] + ObjBssHoleL[k])
                 + ') -- ObjBssPlanImportDrops should have abandoned the plan');
  ObjBssRemap := o - d;
end;

function ObjBssInHole(o: Integer): Boolean;
var k: Integer;
begin
  ObjBssInHole := False;
  for k := 0 to ObjBssHoleCount - 1 do
    if (o > ObjBssHoleS[k]) and (o < ObjBssHoleS[k] + ObjBssHoleL[k]) then
    begin
      ObjBssInHole := True;
      Exit;
    end;
end;

{ ...and on i386, a RUNTIME global that nothing left after DCE refers to: no
  ELF symbol of its own (ObjDataIsCandidate), no code reference into its range
  (GlobFix), no initialiser naming it (CDR). The pass's own check below still
  abandons the plan if any section-relative reference lands in a hole. The
  heap's FreeBins (512 B) sat in every C object, GRUB i386-pc's 28 kernel
  objects included, which have a hard size limit.
  feature-i386-objects-drop-unreferenced-class-slots }
function ObjBssRuntimeDead(i: Integer): Boolean;
var k, o, n: Integer;
begin
  Result := False;
  if TargetArch <> TARGET_I386 then Exit;
  if (Syms[i].Kind <> skGlobal) or SymOffIsData(Syms[i].Offset) or (Syms[i].Offset < 0) then Exit;
  if (SymAllocSize[i] <= 0) or ObjDataIsCandidate(i) or ObjDataIsImport(i) then Exit;
  o := Syms[i].Offset;
  n := SymAllocSize[i];
  for k := 0 to GlobFixCount - 1 do
    if (not SymOffIsData(GlobFix[k].BSSoff)) and (GlobFix[k].BSSoff >= o) and
       (GlobFix[k].BSSoff < o + n) then Exit;
  for k := 0 to CDRCount - 1 do
    if (CDRKind[k] = CDR_SYM) and
       ((CDRTarget[k] = i) or
        ((Syms[CDRTarget[k]].Kind = skGlobal) and
         (Syms[CDRTarget[k]].Offset >= o) and (Syms[CDRTarget[k]].Offset < o + n))) then Exit;
  { AN OVERLAY OWNS NO STORAGE: `xm: TM absolute r.m` may have no reference of
    its own while `r` is used through its base, so only the variable underneath
    may give the bytes up -- and a reference made through an overlay lands in
    that one's range above.
    bug-a-an-i386-object-drops-the-storage-under-an-unused-absolute-variable }
  for k := 0 to i - 1 do
    if (Syms[k].Kind = skGlobal) and (Syms[k].Offset <= o) and (SymAllocSize[k] > 0) and
       (not SymOffIsData(Syms[k].Offset)) and (Syms[k].Offset + SymAllocSize[k] > o) then Exit;
  Result := True;
end;

procedure ObjBssAddHole(st, len: Integer; soft: Boolean);
var k: Integer;
begin
  if ObjBssHoleCount >= Length(ObjBssHoleS) then
  begin
    SetLength(ObjBssHoleS, ObjBssHoleCount * 2 + 8);
    SetLength(ObjBssHoleL, ObjBssHoleCount * 2 + 8);
  end;
  if Length(ObjBssHoleSoft) < Length(ObjBssHoleS) then
    SetLength(ObjBssHoleSoft, Length(ObjBssHoleS));
  k := ObjBssHoleCount;
  while (k > 0) and (ObjBssHoleS[k - 1] > st) do
  begin
    ObjBssHoleS[k] := ObjBssHoleS[k - 1];
    ObjBssHoleL[k] := ObjBssHoleL[k - 1];
    ObjBssHoleSoft[k] := ObjBssHoleSoft[k - 1];
    Dec(k);
  end;
  ObjBssHoleS[k] := st;
  ObjBssHoleL[k] := len;
  ObjBssHoleSoft[k] := soft;
  Inc(ObjBssHoleCount);
end;

function ObjBssFsaTarget(i: Integer): Boolean;
{ Is Syms[i] the target of a file-scope asm alias? Its storage gets a symbol
  of its own (ObjPlanFsaAliases), so it must keep its bytes. }
var k: Integer;
begin
  Result := False;
  for k := 0 to CFsaAliasCount - 1 do
    if CFsaAliasTarget[k] = Syms[i].Name then begin Result := True; Exit; end;
end;

function ObjBssKeepMask(var keep: array of Boolean): Boolean;
{ keep[o] = .bss byte o stays. Kept: a named global something still
  references, or one the object writes a symbol for (a local, an export, an
  alias target: a written symbol inside a dropped run would alias its
  neighbour, and another object may bind to it); and every UNNAMED stretch
  a section-relative reference lands in, whole, from the named global before
  it to the one after (a C function-local static has no symbol, and an
  unnamed slot has no known extent; storage never straddles a named global).
  An import's slot counts as kept: it has its own hole, which begins at its
  base, as its symbol needs. False when the plan cannot go: a reference
  lands inside a named global that is otherwise dead. }
var i, o, lo, hi, gAdd: Integer; gImp: Boolean;
    named: array of Boolean;
  procedure KeepRef(r: Integer; const why: AnsiString);
  var q: Integer;
  begin
    if (r < 0) or (r >= BSSSize) or keep[r] then Exit;
    if named[r] then
    begin
      if PxxDbgEnabled('obj.bssgap') then
        writeln(StdErr, 'obj.bssgap: kept, ', why, ' reaches .bss ', r, ' inside a dead global');
      Result := False;
      Exit;
    end;
    lo := r;
    while (lo > 0) and (not named[lo - 1]) do Dec(lo);
    hi := r;
    while (hi < BSSSize) and (not named[hi]) do Inc(hi);
    for q := lo to hi - 1 do keep[q] := True;
  end;
begin
  Result := True;
  SetLength(named, BSSSize);
  for o := 0 to BSSSize - 1 do begin keep[o] := False; named[o] := False; end;
  for i := 0 to SymCount - 1 do
    if (Syms[i].Kind = skGlobal) and (Syms[i].Offset >= 0) and (SymAllocSize[i] > 0) and
       (not SymOffIsData(Syms[i].Offset)) then
    begin
      for o := Syms[i].Offset to Syms[i].Offset + SymAllocSize[i] - 1 do
        if o < BSSSize then named[o] := True;
      { an import has no storage here: every reference to it relocates
        against its UND symbol (ObjGlobFixDataSym, CDR_SYM's import arm), so
        its slot joins the runs around it. Kept, a 4-byte import split the
        run it sat in, and each half lost up to an alignment unit: most of
        the 270 bytes left in each of Linux's setup objects. }
      if ((not ObjBssRuntimeDead(i)) and (not ObjDataIsImport(i))) or
         ObjDataIsLocal(i) or ObjDataIsExport(i) or ObjBssFsaTarget(i) then
      begin
        for o := Syms[i].Offset to Syms[i].Offset + SymAllocSize[i] - 1 do
          if o < BSSSize then keep[o] := True;
      end;
    end;
  for i := 0 to GlobFixCount - 1 do
    if (not SymOffIsData(GlobFix[i].BSSoff)) and (GlobFix[i].BSSoff >= 0) and
       not ((ObjGlobFixDataSym(i, gAdd, gImp) >= 0) and gImp) then
      KeepRef(GlobFix[i].BSSoff, 'code');
  for i := 0 to CDRCount - 1 do
    if (CDRKind[i] = CDR_SYM) and (not ObjDataIsImport(CDRTarget[i])) and
       (Syms[CDRTarget[i]].Kind = skGlobal) and (not SymOffIsData(Syms[CDRTarget[i]].Offset)) and
       (Syms[CDRTarget[i]].Offset >= 0) then
      KeepRef(Syms[CDRTarget[i]].Offset + Integer(CDRAddend[i]), 'an initialiser');
end;

procedure ObjBssPlanGapDrops(a: Integer);
{ i386: the .bss bytes no live named global owns -- the runtime's fixed
  slots (exception top, heap and I/O state at fixed offsets), the padding
  between globals, and runtime globals DCE left unreferenced that are too
  small for a hole of their own (ObjBssRuntimeDead wants a whole alignment
  unit; side by side, the 4-byte ones make long runs). In an object they are
  reached only through a .bss relocation (GlobFix, a CDR_SYM initialiser);
  when none lands outside the kept globals, nothing in the object can
  address them, and each run goes, rounded inward to the section alignment
  so what follows keeps its alignment. Imports keep the hole the caller gave
  them. Linux's 16-bit setup: about 600 bytes of every object's .bss. }
var i, o, st, en, nx, k: Integer;
    keep: array of Boolean;
begin
  if TargetArch <> TARGET_I386 then Exit;
  if BSSSize <= 0 then Exit;
  SetLength(keep, BSSSize);
  if not ObjBssKeepMask(keep) then Exit;
  { the per-symbol runtime holes are replaced by the runs; imports stay }
  k := 0;
  for i := 0 to ObjBssHoleCount - 1 do
    if keep[ObjBssHoleS[i]] then
    begin
      ObjBssHoleS[k] := ObjBssHoleS[i];
      ObjBssHoleL[k] := ObjBssHoleL[i];
      ObjBssHoleSoft[k] := False;
      Inc(k);
    end;
  ObjBssHoleCount := k;
  o := 0;
  while o < BSSSize do
  begin
    if keep[o] then begin Inc(o); Continue; end;
    nx := o;
    while (nx < BSSSize) and (not keep[nx]) do Inc(nx);
    st := ((o + a - 1) div a) * a;
    if nx >= BSSSize then en := nx else en := (nx div a) * a;
    if en > st then ObjBssAddHole(st, en - st, True);
    o := nx;
  end;
end;

procedure ObjBssPlanImportDrops;
var i, k, a, len, t, gAdd: Integer; gImp: Boolean;
    ok: Boolean;
begin
  ObjBssHoleCount := 0;
  ObjBssDropTotal := 0;
  a := ObjSecAlign(ReqBssAlign);
  for i := 0 to SymCount - 1 do
    if (ObjDataIsImport(i) or ObjBssRuntimeDead(i)) and (not SymOffIsData(Syms[i].Offset)) and
       (SymAllocSize[i] >= a) then
    begin
      len := (SymAllocSize[i] div a) * a;
      ObjBssAddHole(Syms[i].Offset, len, False);   { by start offset }
    end;
  ObjBssPlanGapDrops(a);
  if ObjBssHoleCount = 0 then Exit;
  { overlapping slots (two names, one storage) would be counted twice }
  ok := True;
  for k := 1 to ObjBssHoleCount - 1 do
    if ObjBssHoleS[k] < ObjBssHoleS[k - 1] + ObjBssHoleL[k - 1] then ok := False;
  { every section-relative .bss reference must miss the holes }
  for i := 0 to GlobFixCount - 1 do
    if ok and (not SymOffIsData(GlobFix[i].BSSoff)) and
       not ((ObjGlobFixDataSym(i, gAdd, gImp) >= 0) and gImp) and ObjBssInHole(GlobFix[i].BSSoff) then
      ok := False;
  for i := 0 to SymCount - 1 do
    if ok and ObjDataIsCandidate(i) and (not ObjDataIsImport(i)) and
       (not SymOffIsData(Syms[i].Offset)) and ObjBssInHole(Syms[i].Offset) then
      ok := False;
  for i := 0 to CDRCount - 1 do
    if ok and (CDRKind[i] = CDR_SYM) then
    begin
      t := CDRTarget[i];
      if (not ObjDataIsImport(t)) and (not SymOffIsData(Syms[t].Offset)) and
         ObjBssInHole(Syms[t].Offset + Integer(CDRAddend[i])) then
        ok := False;
    end;
  if not ok then
  begin
    if PxxDbgEnabled('obj.bssgap') then
      writeln(StdErr, 'obj.bssgap: plan abandoned, a reference lands in a hole');
    ObjBssHoleCount := 0;
    Exit;
  end;
  for k := 0 to ObjBssHoleCount - 1 do
    ObjBssDropTotal := ObjBssDropTotal + ObjBssHoleL[k];
end;

function ObjDataValue(i: Integer): Integer;
begin
  if SymOffIsData(Syms[i].Offset) then ObjDataValue := SymOffDataPart(Syms[i].Offset)
  else ObjDataValue := ObjBssRemap(Syms[i].Offset);
end;

function ObjSecAlign(req: Integer): Integer;
{ .data/.bss sh_addralign: 16, or a C global's larger aligned(N) }
begin
  if req > 16 then ObjSecAlign := req else ObjSecAlign := 16;
end;

{ ===== --function-sections for DATA: a section per C global (x86-64) =========
  The .data/.bss half of what ObjPlanCuts does for code, and gcc's
  -fdata-sections. Without it an object's .data and .bss are one section each,
  addressed section-relative, so a linker's GC can drop none of it: every
  object kept every crtl buffer it carried (pxx_env_buf 16 KiB, pxx_tz_buf
  8 KiB, gr_line, ...), ~39 KiB of named statics per toybox object, whichever
  object's weak crtl copy won.

  THE CUTS. One per C global this object DEFINES (ObjDataIsLocal or
  ObjDataIsExport) with a size, at its start; a cut runs to the next cut or the
  section end, so the bytes between two globals -- string literals, GOT slots,
  Pascal state, padding -- belong to the global BEFORE them, and the bytes
  before the first global stay in the head section (.data/.bss, symbols 2/3).
  Contiguous on purpose: a gap that is its own section could be dropped while
  something that only computes its address from a neighbour still needs it;
  attached to a neighbour, the worst case is a neighbour kept alive.

  THE REFERENCES. Every relocation into .data/.bss is section-relative in this
  writer, built from an offset (ObjDRef). The cut is chosen by that offset --
  for a C initialiser `&g + k`, by g's base, the addend carried on top -- and
  the addend becomes relative to the cut. The measured C shapes reference a
  global at its base and add the index after the LEA (ObjDataIsReferenced), so
  an offset decides the owner; a reference that lands EXACTLY on the next
  global's start is taken as that global, the half-open rule
  ObjRoAdoptDeadTypedConsts uses.

  SAFE BY REFUSAL. A self-relative word in .data (AddDataRelFix, RTTI) must not
  span two sections; if one would, no .data cut is made at all. Overlapping
  globals keep the first. Only under --function-sections, which aarch64
  refuses, so only x86-64 objects are ever cut, and an object without the flag
  is byte-for-byte what it was. }
var
  ODCSec   : array of Integer;     { 0 = .data, 1 = .bss }
  ODCOff   : array of Integer;     { start: .data offset, or REMAPPED .bss offset }
  ODCEndT  : array of Integer;     { the global's own end (planning only) }
  ODCName  : array of AnsiString;
  ODCSymI  : array of Integer;   { the Syms index the cut was made for, -1 if none }
  ODCFull  : array of AnsiString;  { a C section("name") global: the section's whole name; '' = .data.<ODCName> }
  { a const C object whose bytes are all baked: .rodata.<ODCName>, SHF_ALLOC
    only. A candidate at planning; ObjNumberDataCuts keeps it only when the
    cut has no relocation (gcc's .data.rel.ro case stays writable).
    feature-c-const-objects-go-to-rodata-in-x86-64-objects }
  ODCRo    : array of Boolean;
  ODCShndx : array of Integer;
  ODCSym   : array of Integer;     { its STT_SECTION symbol }
  ODCRelAt : array of Integer;     { first index of its entries in ODR* }
  ODCRelN  : array of Integer;
  ODCNm    : array of Integer;     { .shstrtab: '.rela.data.<n>' (+5 '.data.<n>') or '.bss.<n>' }
  ODCCount : Integer;
  ODCFirstBss : Integer;           { first .bss cut; = ODCCount when there is none }
  ODCDroppedData : Boolean;        { .data cuts refused (a self-relative word spans two) }
  { every .rela.data entry, collected, then grouped by the cut its SITE is in }
  ODRPos, ODRAddn : array of Int64;
  ODRSym, ODRType : array of Integer;
  ODRCount, ODRHeadN : Integer;

function ObjDSecEnd(sec: Integer): Integer;
begin
  if sec = 0 then ObjDSecEnd := DataLen else ObjDSecEnd := BSSSize - ObjBssDropTotal;
end;

{ The data cut holding offset `off` of section `sec`, -1 for the head. }
function ObjDCutOf(sec, off: Integer): Integer;
var lo, hi, mid: Integer;
begin
  ObjDCutOf := -1;
  if sec = 0 then begin lo := 0; hi := ODCFirstBss - 1; end
  else begin lo := ODCFirstBss; hi := ODCCount - 1; end;
  if hi < lo then Exit;
  if off < ODCOff[lo] then Exit;
  while lo < hi do
  begin
    mid := (lo + hi + 1) div 2;
    if ODCOff[mid] <= off then lo := mid else hi := mid - 1;
  end;
  ObjDCutOf := lo;
end;

function ObjDCutEnd(c: Integer): Integer;
begin
  if (c + 1 < ODCCount) and (ODCSec[c + 1] = ODCSec[c]) then ObjDCutEnd := ODCOff[c + 1]
  else ObjDCutEnd := ObjDSecEnd(ODCSec[c]);
end;

{ The head section's size: up to the first cut of that section. }
function ObjDHeadEnd(sec: Integer): Integer;
var c: Integer;
begin
  if sec = 0 then c := 0 else c := ODCFirstBss;
  if (c < ODCCount) and (ODCSec[c] = sec) then ObjDHeadEnd := ODCOff[c]
  else ObjDHeadEnd := ObjDSecEnd(sec);
end;

{ ObjDCutKernelPlain: under -mcmodel=kernel a variable's .bss cut is named
  `.bss`, not `.bss.<name>` (see the shstrtab writer): ld put those orphans
  past __end_of_kernel_reserve. The .data cuts keep `.data.<name>`: ld
  places those orphans after .data, inside what the kernel reserves, and
  in `.data` modpost reads the address constants pxx keeps there (the
  pools, pxx.*) and dead asm sections (__pxx_asmsec_N) as section
  mismatches: arch/x86/kernel/alternative.c's &int3_selftest_ip, an
  .init.text symbol. }
function ObjDCutKernelPlain(c: Integer): Boolean;
begin
  Result := CGccCmodelKernel and (ODCSec[c] <> 0);
end;

{ -fPIE (CGccPie): a load of an external function's address, `mov rax,
  [rip+slot]` (48 8B 05), names the function through the GOT instead
  (R_X86_64_REX_GOTPCRELX), and pxx's slot is not read. }
function ObjDynSiteIsGotLoad(i: Integer): Boolean;
var p: Integer;
begin
  p := DynCallCodePos[i];
  Result := CGccPie and (TargetArch = TARGET_X86_64) and (p >= 3) and
            (Code[p - 3] = $48) and (Code[p - 2] = $8B) and (Code[p - 1] = $05);
end;

{ An inline asm section's cut (__pxx_asmsec_N): N, its data symbol; -1 if
  the cut is not one. Digits by hand, as the name is ours. }
function ObjDCutAsmSecSym(c: Integer): Integer;
begin
  { the symbol the cut was made for (a file-scope asm's data has its own
    label, so the name says nothing); the CAsmSec* arrays are 0 for
    anything that is no asm section }
  Result := -1;
  if c < Length(ODCSymI) then Result := ODCSymI[c];
end;

{ ...its sh_entsize ("M",@progbits,N), 0 if none or if the section is no
  whole number of entries (an empty one is a placeholder byte) }
function ObjDCutAsmSecEnt(c: Integer): Integer;
var n: Integer;
begin
  Result := 0;
  if (ODCFull[c] = '') or (ODCFull[c] = '.discard.pxx.deadasm') then Exit;
  n := ObjDCutAsmSecSym(c);
  if (n >= 0) and (n < Length(CAsmSecSymEntSize)) then Result := CAsmSecSymEntSize[n];
  if (Result > 0) and ((ObjDCutEnd(c) - ODCOff[c]) mod Result <> 0) then Result := 0;
end;

{ ...and the ELF flags its asm gave it; 0 = none given (WA, as .data) }
function ObjDCutAsmSecFlags(c: Integer): Integer;
var n: Integer;
begin
  Result := 0;
  { a dead routine's sections lose their name (compiler.pas, after DceRun)
    and folded code's go to .discard.pxx.deadasm: neither is code anyone
    runs, and objtool decodes every executable section of vmlinux.o, the
    .discard ones included ("can't decode instruction" in init/main.o) }
  if (ODCFull[c] = '') or (ODCFull[c] = '.discard.pxx.deadasm') then Exit;
  n := ObjDCutAsmSecSym(c);
  if (n >= 0) and (n < Length(CAsmSecSymFlags)) then Result := CAsmSecSymFlags[n];
  { SHF_MERGE only with an entry size the section is a whole number of }
  if ((Result and $10) <> 0) and (ObjDCutAsmSecEnt(c) = 0) then Result := Result and not $10;
end;

{ A const C object in a named section, __attribute__((section(".init.rodata")))
  (Linux's __initconst): read-only, as gcc writes it. It was WA, and ld -r kept
  it apart from gcc's A section of that name. One holding an address stays
  writable unless the object is a kernel's (below), as gcc's "aw" under PIE. }
function ObjDCutNamedConst(c: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if (ODCFull[c] = '') or (ODCFull[c] = '.discard.pxx.deadasm') then Exit;
  if (c >= Length(ODCSymI)) or (ODCSymI[c] < 0) then Exit;
  i := ODCSymI[c];
  if not CStaticDataMode or (i >= Length(SymCConstObj)) or not SymCConstObj[i] then Exit;
  if (i < Length(SymCInitByCode)) and SymCInitByCode[i] then Exit;
  if SymTlsOffset[i] >= 0 then Exit;
  { one holding an address only in a kernel (-mcmodel=kernel, never a PIE):
    a pxx object without -fPIC may still be linked into gcc's default PIE,
    where a relocation in a read-only section is a text relocation (the
    .rodata.<name> candidate's rule) }
  if (ODCRelN[c] > 0) and (CPicMode or not CGccCmodelKernel) then Exit;
  if Copy(ODCFull[c], 1, 6) = '.tdata' then Exit;
  Result := True;
end;

{ A named section gcc would write NOBITS: a `.bss` or `.bss.<x>` name
  (__attribute__((section(".bss..page_aligned")))) whose bytes are all zero
  and hold no address. pxx placed it in .data, PROGBITS, and a kernel link
  made the whole output .bss file contents. }
function ObjDCutNamedBss(c: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (ODCFull[c] <> '.bss') and (Copy(ODCFull[c], 1, 5) <> '.bss.') then Exit;
  if ODCRelN[c] > 0 then Exit;
  for k := ODCOff[c] to ObjDCutEnd(c) - 1 do
    if (k < Length(Data)) and (Data[k] <> 0) then Exit;
  Result := True;
end;

{ The alignment the cut's start had inside its section, up to the section's
  own: a linker that places it on that boundary keeps every offset inside it
  aligned as it was. }
function ObjDCutAlign(c: Integer): Integer;
var a, cap, sz, nat: Integer;
begin
  if ODCSec[c] = 0 then cap := ObjSecAlign(ReqDataAlign) else cap := ObjSecAlign(ReqBssAlign);
  { A named section (a link set) is concatenated with the same section of
    every other object, and ld pads each input to its alignment: an 8-byte
    entry aligned 16 left an 8-byte hole that __stop_ - __start_ counted as a
    null entry. Its natural alignment, as gcc gives it -- the largest power of
    two dividing its size, at most 8. feature-c-section-attribute-on-x86-64-objects }
  if ODCFull[c] <> '' then
  begin
    sz := ODCEndT[c] - ODCOff[c];
    nat := 1;
    while (nat < 8) and (sz mod (nat * 2) = 0) do nat := nat * 2;
    { an inline asm section: what its asm asked for, as gas's. Linux's
      .altinstructions entries are 14 bytes, walked back to back across
      objects; 28 bytes took 4 and the linker padded the 14 before it }
    sz := ObjDCutAsmSecSym(c);
    if (sz >= 0) and (sz < Length(CAsmSecSymAlign)) and (CAsmSecSymAlign[sz] > 0) then
      nat := CAsmSecSymAlign[sz];
    if nat < cap then cap := nat;
  end;
  a := 1;
  { a C string literal (InternCStr) needs none, as gcc's .rodata.str1.1;
    reading one from its offset claimed whatever that offset happened to
    divide by, and a linker then padded every literal to it }
  if Copy(ODCName[c], 1, 8) = 'pxx.cstr' then cap := 1;
  if ODCOff[c] = 0 then a := cap
  else
    while (a < cap) and ((ODCOff[c] mod (a * 2)) = 0) do a := a * 2;
  { a named section's object asked for more, __attribute__((section(
    ".bss..page_aligned"), aligned(4096))) (Linux's page tables and stacks):
    the cut starts at the object, so its own alignment is the section's.
    It was the natural one, at most 8 }
  if (ODCFull[c] <> '') and (c < Length(ODCSymI)) and (ODCSymI[c] >= 0) and
     (ODCSymI[c] < Length(SymCDeclAlign)) and (SymCDeclAlign[ODCSymI[c]] > a) then
    a := SymCDeclAlign[ODCSymI[c]];
  ObjDCutAlign := a;
end;

{ A reference to offset `off` of section `sec` (0 .data, 1 .bss): the symbol
  to relocate against, and the part of the addend that locates `off` in it. }
procedure ObjDRef(sec, off: Integer; var sym: Integer; var rel: Int64);
var c: Integer;
begin
  c := ObjDCutOf(sec, off);
  if c < 0 then
  begin
    sym := 2 + sec;
    rel := off;
  end
  else
  begin
    sym := ODCSym[c];
    rel := Int64(off) - ODCOff[c];
  end;
end;

function ObjDataSecOf(i: Integer): Integer;
begin
  if SymOffIsData(Syms[i].Offset) then ObjDataSecOf := 0 else ObjDataSecOf := 1;
end;

{ st_shndx / st_value of a data symbol this object defines }
function ObjDataSymShndx(i: Integer): Integer;
var c: Integer;
begin
  c := ObjDCutOf(ObjDataSecOf(i), ObjDataValue(i));
  if c < 0 then ObjDataSymShndx := ObjDataShndx(i) else ObjDataSymShndx := ODCShndx[c];
end;

function ObjDataSymValue(i: Integer): Integer;
var c: Integer;
begin
  c := ObjDCutOf(ObjDataSecOf(i), ObjDataValue(i));
  if c < 0 then ObjDataSymValue := ObjDataValue(i)
  else ObjDataSymValue := ObjDataValue(i) - ODCOff[c];
end;

procedure ObjDCutAdd(sec, off, en: Integer; const nm: AnsiString);
var n: Integer;
begin
  if ODCCount >= Length(ODCOff) then
  begin
    n := Length(ODCOff) * 2;
    if n < 64 then n := 64;
    SetLength(ODCSec, n); SetLength(ODCOff, n); SetLength(ODCEndT, n);
    SetLength(ODCName, n); SetLength(ODCFull, n); SetLength(ODCRo, n);
    SetLength(ODCSymI, n);
  end;
  ODCSec[ODCCount] := sec;
  ODCOff[ODCCount] := off;
  ODCEndT[ODCCount] := en;
  ODCName[ODCCount] := nm;
  ODCFull[ODCCount] := '';
  ODCRo[ODCCount] := False;
  ODCSymI[ODCCount] := -1;
  Inc(ODCCount);
end;

{ (sec, off) order }
function ObjDCutLess(a, b: Integer): Boolean;
begin
  if ODCSec[a] <> ODCSec[b] then ObjDCutLess := ODCSec[a] < ODCSec[b]
  else ObjDCutLess := ODCOff[a] < ODCOff[b];
end;

procedure ObjDCutSwap(a, b: Integer);
var t: Integer; s: AnsiString; bo: Boolean;
begin
  t := ODCSec[a]; ODCSec[a] := ODCSec[b]; ODCSec[b] := t;
  t := ODCOff[a]; ODCOff[a] := ODCOff[b]; ODCOff[b] := t;
  t := ODCEndT[a]; ODCEndT[a] := ODCEndT[b]; ODCEndT[b] := t;
  s := ODCName[a]; ODCName[a] := ODCName[b]; ODCName[b] := s;
  s := ODCFull[a]; ODCFull[a] := ODCFull[b]; ODCFull[b] := s;
  bo := ODCRo[a]; ODCRo[a] := ODCRo[b]; ODCRo[b] := bo;
  t := ODCSymI[a]; ODCSymI[a] := ODCSymI[b]; ODCSymI[b] := t;
end;

{ The data cuts and their symbol indices; section indices come later
  (ObjNumberDataCuts), once the relocations are counted. }
procedure ObjPlanDataCuts(firstSecSym: Integer);
var i, j, k, sec, off, en, prevSec, prevEnd, gap, nNamed, nAll: Integer;
    ok: Boolean;

  procedure SortCuts;
  var si, sj, sg: Integer;
  begin
    sg := ODCCount div 2;
    while sg > 0 do
    begin
      for si := sg to ODCCount - 1 do
      begin
        sj := si;
        while (sj - sg >= 0) and ObjDCutLess(sj, sj - sg) do
        begin
          ObjDCutSwap(sj, sj - sg);
          sj := sj - sg;
        end;
      end;
      sg := sg div 2;
    end;
  end;

begin
  ODCCount := 0;
  ODCFirstBss := 0;
  ODCDroppedData := False;
  ODRCount := 0;
  ODRHeadN := 0;
  if TargetArch <> TARGET_X86_64 then Exit;
  { Without --function-sections only the C literals are cut (below): they
    are read-only data in a plain object too, so a plain object and a split
    one lay a program out the same way once linked (c_function_sections),
    and a literal is not writable in either. }
  if FunctionSections then
  for i := 0 to SymCount - 1 do
    if (ObjDataIsLocal(i) or ObjDataIsExport(i)) and (SymAllocSize[i] > 0) then
    begin
      sec := ObjDataSecOf(i);
      off := ObjDataValue(i);
      en := off + SymAllocSize[i];
      if (off >= 0) and (en <= ObjDSecEnd(sec)) then
      begin
        ObjDCutAdd(sec, off, en, Syms[i].Name);
        ODCSymI[ODCCount - 1] := i;
        { __attribute__((section("link_set_x"))): the cut IS that section,
          under its own name (NetBSD's link sets, rump's evcnts and domains;
          the linker makes __start_/__stop_ for a C-identifier name).
          feature-c-section-attribute-on-x86-64-objects }
        if (i < Length(SymSectionName)) and (SymSectionName[i] <> '') then
          ODCFull[ODCCount - 1] := SymSectionName[i]
        { A const C object whose initialiser was baked whole (no store ran as
          code) is .rodata.<name>, as gcc places it -- a candidate here, kept
          only if the cut turns out to carry no relocation. }
        else if (sec = 0) and CStaticDataMode and
                (i < Length(SymCConstObj)) and SymCConstObj[i] and
                not ((i < Length(SymCInitByCode)) and SymCInitByCode[i]) and
                (SymTlsOffset[i] < 0) then
          ODCRo[ODCCount - 1] := True;
      end;
    end;
  { Every interned string is an entry of its own, [EntryStart, EntryEnd), and
    is referenced only inside it (the handle and the chars sit at fixed
    offsets in the entry). Without a cut each, a crtl copy's whole literal
    pool rode with whichever global preceded it and stayed alive in every
    object (toybox: 182 x 17.6 KiB). Not when the section indices would reach
    SHN_LORESERVE (0xff00): past it the object gets extended numbering
    (ObjShndx16), and these cuts would only make it bigger. }
  if ObjCutCount * 2 + (ODCCount + StrCount + CStrCount) * 2 + 32 < $FF00 then
  begin
    if FunctionSections then
    for i := 0 to StrCount - 1 do
      if (Strs[i].EntryStart >= 0) and (Strs[i].EntryEnd > Strs[i].EntryStart) and
         (Strs[i].EntryEnd <= DataLen) then
        ObjDCutAdd(0, Strs[i].EntryStart, Strs[i].EntryEnd, 'pxx.str' + AIntToStr(i));
    { ...and so is every C literal (InternCStr), read-only as gcc has it.
      Without a cut each, one rode in whichever cut preceded it, and kept it
      alive. feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
    for i := 0 to CStrCount - 1 do
      if CStrOff[i] + Length(CStrText[i]) + 1 <= DataLen then
      begin
        { a wide literal's keeps the alignment InternCStr gave it }
        if (Length(CStrText[i]) > 0) and (CStrText[i][Length(CStrText[i])] = #0) then
          ObjDCutAdd(0, CStrOff[i], CStrOff[i] + Length(CStrText[i]) + 1, 'pxx.cwstr' + AIntToStr(i))
        else
          ObjDCutAdd(0, CStrOff[i], CStrOff[i] + Length(CStrText[i]) + 1, 'pxx.cstr' + AIntToStr(i));
        ODCRo[ODCCount - 1] := True;
      end;
  end;
  { shell sort by (sec, off) }
  SortCuts;
  { drop a global that starts inside the one before it (the first stands) }
  k := 0; prevSec := -1; prevEnd := 0;
  for i := 0 to ODCCount - 1 do
  begin
    if (ODCSec[i] = prevSec) and (ODCOff[i] < prevEnd) then Continue;
    if k <> i then
    begin
      ODCSec[k] := ODCSec[i]; ODCOff[k] := ODCOff[i];
      ODCEndT[k] := ODCEndT[i]; ODCName[k] := ODCName[i]; ODCFull[k] := ODCFull[i];
      ODCRo[k] := ODCRo[i]; ODCSymI[k] := ODCSymI[i];
    end;
    prevSec := ODCSec[k];
    prevEnd := ODCEndT[k];
    Inc(k);
  end;
  ODCCount := k;
  { A named section holds its global and nothing else: a link set is an array
    the linker concatenates, and __stop_ - __start_ counts its entries, so
    the alignment padding up to the next global must not ride in it. The gap
    becomes a cut of its own (anything in it then has a section to relocate
    against). feature-c-section-attribute-on-x86-64-objects }
  nNamed := 0;
  nAll := ODCCount;
  for i := 0 to nAll - 1 do
    if (ODCFull[i] <> '') or ODCRo[i] then
    begin
      { a read-only cut is split the same way, for a different reason: the
        bytes after the object may be something writable with no symbol of
        its own, and they must not become read-only with it }
      Inc(nNamed);
      if (i + 1 < nAll) and (ODCSec[i + 1] = ODCSec[i]) then en := ODCOff[i + 1]
      else en := ObjDSecEnd(ODCSec[i]);
      if en > ODCEndT[i] then
        ObjDCutAdd(ODCSec[i], ODCEndT[i], en, 'pxx.pad' + AIntToStr(i));
    end;
  if ODCCount <> nAll then SortCuts;
  ODCFirstBss := 0;
  while (ODCFirstBss < ODCCount) and (ODCSec[ODCFirstBss] = 0) do Inc(ODCFirstBss);
  { a self-relative word must stay inside one section with its target }
  ok := True;
  for i := 0 to DataRelFixCount - 1 do
    if ObjDCutOf(0, DataRelFixPos[i]) <> ObjDCutOf(0, DataRelFixTarget[i]) then ok := False;
  if not ok then
  begin
    for i := 0 to ODCFirstBss - 1 do
      if ODCFull[i] <> '' then
        ErrorNoPos('--emit-obj: C global in section "' + ODCFull[i] + '" cannot be given'
                   + ' its own section: this object has a self-relative data word that'
                   + ' spans two globals, so its .data stays one section');
    ODCDroppedData := True;
    for i := ODCFirstBss to ODCCount - 1 do
    begin
      j := i - ODCFirstBss;
      ODCSec[j] := ODCSec[i]; ODCOff[j] := ODCOff[i];
      ODCEndT[j] := ODCEndT[i]; ODCName[j] := ODCName[i]; ODCFull[j] := ODCFull[i];
      ODCRo[j] := ODCRo[i]; ODCSymI[j] := ODCSymI[i];
    end;
    ODCCount := ODCCount - ODCFirstBss;
    ODCFirstBss := 0;
  end;
  SetLength(ODCShndx, ODCCount + 1);
  SetLength(ODCSym, ODCCount + 1);
  SetLength(ODCRelAt, ODCCount + 1);
  SetLength(ODCRelN, ODCCount + 1);
  SetLength(ODCNm, ODCCount + 1);
  for i := 0 to ODCCount - 1 do
  begin
    ODCShndx[i] := 0;
    ODCSym[i] := firstSecSym + i;
    ODCRelAt[i] := 0;
    ODCRelN[i] := 0;
    ODCNm[i] := 0;
  end;
end;

procedure ObjDRelPush(pos: Int64; sym, rtype: Integer; addend: Int64);
var n: Integer;
begin
  if ODRCount >= Length(ODRPos) then
  begin
    n := Length(ODRPos) * 2;
    if n < 256 then n := 256;
    SetLength(ODRPos, n); SetLength(ODRAddn, n);
    SetLength(ODRSym, n); SetLength(ODRType, n);
  end;
  ODRPos[ODRCount] := pos;
  ODRSym[ODRCount] := sym;
  ODRType[ODRCount] := rtype;
  ODRAddn[ODRCount] := addend;
  Inc(ODRCount);
end;

{ Group the .rela.data entries: the head's first (in collection order, so an
  uncut object writes the file it always did), then each cut's, sites made
  cut-relative. Run ONCE. }
procedure ObjGroupDataRelocs;
var i, c, n: Integer;
    cutOf, fill: array of Integer;
    sPos, sAdd: array of Int64; sSym, sTyp: array of Integer;
begin
  ODRHeadN := ODRCount;
  if ODCFirstBss = 0 then Exit;   { no .data cut }
  SetLength(cutOf, ODRCount);
  ODRHeadN := 0;
  for c := 0 to ODCCount - 1 do ODCRelN[c] := 0;
  for i := 0 to ODRCount - 1 do
  begin
    cutOf[i] := ObjDCutOf(0, Integer(ODRPos[i]));
    if cutOf[i] < 0 then Inc(ODRHeadN) else Inc(ODCRelN[cutOf[i]]);
  end;
  n := ODRHeadN;
  for c := 0 to ODCCount - 1 do begin ODCRelAt[c] := n; n := n + ODCRelN[c]; end;
  SetLength(sPos, ODRCount); SetLength(sAdd, ODRCount);
  SetLength(sSym, ODRCount); SetLength(sTyp, ODRCount);
  SetLength(fill, ODCCount + 1);
  for c := 0 to ODCCount - 1 do fill[c] := ODCRelAt[c];
  n := 0;
  for i := 0 to ODRCount - 1 do
  begin
    c := cutOf[i];
    if c < 0 then
    begin
      sPos[n] := ODRPos[i]; sAdd[n] := ODRAddn[i];
      sSym[n] := ODRSym[i]; sTyp[n] := ODRType[i];
      Inc(n);
    end
    else
    begin
      sPos[fill[c]] := ODRPos[i] - ODCOff[c];
      sAdd[fill[c]] := ODRAddn[i];
      sSym[fill[c]] := ODRSym[i];
      sTyp[fill[c]] := ODRType[i];
      Inc(fill[c]);
    end;
  end;
  for i := 0 to ODRCount - 1 do
  begin
    ODRPos[i] := sPos[i]; ODRAddn[i] := sAdd[i];
    ODRSym[i] := sSym[i]; ODRType[i] := sTyp[i];
  end;
end;

{ Number the data cuts after the code cuts: a .data cut is followed by its
  .rela.data.<name> when it has entries; a .bss cut has none. }
function ObjNumberDataCuts(firstShndx: Integer): Integer;
var c, n: Integer;
begin
  n := firstShndx;
  for c := 0 to ODCCount - 1 do
  begin
    { the read-only decision, now that the relocations are grouped: a const
      object holding an address stays writable (gcc's .data.rel.ro; a
      relocation in a read-only section is a text relocation under PIE) }
    ODCRo[c] := ODCRo[c] and (ODCSec[c] = 0) and (ODCRelN[c] = 0) and
                (ODCFull[c] = '') and not ODCDroppedData;
    ODCShndx[c] := n;
    Inc(n);
    if (ODCSec[c] = 0) and (ODCRelN[c] > 0) then Inc(n);
  end;
  ObjNumberDataCuts := n;
end;

function SymIsCopyRelocated(i: Integer): Boolean;
var k: Integer;
begin
  SymIsCopyRelocated := False;
  for k := 0 to CopyRelCount - 1 do
    if CopyRelSym[k] = i then begin SymIsCopyRelocated := True; Exit; end;
end;

procedure CheckUndefinedExternData;
{ An EXECUTABLE that uses a C `extern` variable nothing defines is refused.
  ld refuses it too ("undefined reference to `ghost'"), and so does pxx's own
  Pascal frontend for `var x: T; external;` in an executable, for the same
  reason. Without this the name kept the private .bss slot its declaration
  reserved (see ObjReportImportedDataWaste), and the program read zero, or an
  empty string, with no diagnostic.
  An object leaves it UND for the linker, and a shared library for its host,
  so both are exempt. A name crtl owns is never an import (ObjDataIsImport),
  so `stdin` or `environ` declared by a header cannot trip this. The use test is
  SymIRReached, which every target's lowering sets, not the x86-only GlobFix
  that ObjDataIsReferenced reads. Only a declaration nobody USES is let
  through, as with ld. }
var i, n: Integer; names, more: AnsiString;
begin
  if EmitObjMode or EmitSharedMode then Exit;
  { an undefined WEAK one is 0, not an error (CWeakDataIsNull); but one lowered
    as 0 that a LATER declaration defined has code that ignores the definition }
  for i := 0 to Length(SymWeakNulled) - 1 do
    if (i < SymCount) and SymWeakNulled[i] and not ObjDataIsImport(i) then
      ErrorNoPos('weak variable `' + Syms[i].Name + ''' is defined after a use that ' +
                 'was compiled as an undefined weak reference (address 0). Move the ' +
                 'definition above its first use (bug-c-weak-data-references-bind-locally-and-skip-the-got)');
  n := 0; names := '';
  for i := 0 to SymCount - 1 do
    if ObjDataIsImport(i) and SymIRReached[i] and
       not ((i < Length(SymObjDataWeak)) and SymObjDataWeak[i]) and
       not SymIsCopyRelocated(i) then
    begin
      if n < 8 then
      begin
        if n > 0 then names := names + ', ';
        names := names + '`' + Syms[i].Name + '''';
      end;
      Inc(n);
    end;
  if n = 0 then Exit;
  if n > 8 then
  begin
    Str(n - 8, more);
    names := names + ' and ' + more + ' more';
  end;
  ErrorNoPos('undefined reference to extern variable ' + names +
             ': it is declared `extern'' and used, and nothing defines it. ' +
             'An executable has no import for it to bind to, so it would read ' +
             'zero. Define it in one translation unit, or build with --emit-obj ' +
             'and link it where it is defined');
end;

procedure ObjReportImportedDataWaste;
{ How much .bss this object reserved for names it can never address.

  feature-a-an-extern-only-variable-still-reserves-its-storage: the reservation
  happens at declaration time and the import decision is a fold over every
  declaration of the name, so the allocator cannot know. By the time
  ObjDataIsImport is final the slot exists, and the writer then retargets every
  reference to the UND symbol -- so the bytes are paid for and unreachable.

  AN INSTRUMENT RATHER THAN A FIX, and deliberately: that ticket asks to check
  first whether real inputs make a reclaim pass worth anything, and nothing
  could answer it. The UND symbol carries st_size 0 and NOTYPE, so `readelf`
  cannot see the reservation from outside -- the size lives only in
  SymAllocSize, here. Measured 2026-09-18 on this box: ZERO on every ESP object
  (both ISAs refuse an imported variable outright, ObjRefuseEspDataImports) and
  on a Pascal object built from lib/rtl, which declares no `external` variable
  at all. The population is hosted C.

  Printed under PXXDBG=a.impwaste rather than always, because on a clean object
  the answer is 0 and a zero printed every build is a line nobody reads. }
var i, n, ref, lo, hi, others: Integer;
    waste, wasteRef: Int64;
begin
  if not PxxDbgEnabled('a.impwaste') then Exit;
  n := 0; ref := 0; waste := 0; wasteRef := 0;
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) then
    begin
      Inc(n); waste := waste + SymAllocSize[i];
      if ObjDataIsReferenced(i) then
      begin
        Inc(ref); wasteRef := wasteRef + SymAllocSize[i];
      end;
      WriteLn('PXXDBG a.impwaste sym ', Syms[i].Name,
              ' off=', Syms[i].Offset, ' size=', SymAllocSize[i],
              ' referenced=', Ord(ObjDataIsReferenced(i)));
    end;
  { TWO BOUNDS, BECAUSE THE SUM OF SIZES IS NOT THE ANSWER. Each slot is aligned,
    so removing an import also frees the padding that followed it -- measured on
    busybox's editors/sed.c, 34 imports sum to 103 bytes while occupying an
    offset span of 241. The sum is therefore a LOWER bound. The span is an upper
    bound only if nothing else was allocated between the first and last import,
    which is why the interleaved count below is printed rather than assumed: a
    nonzero `others-in-span` means the span over-counts and the truth is between.

    Both counts are also split by REFERENCED. An unreferenced import costs the
    .bss slot and nothing else -- no UND symbol is emitted for it at all (see
    ObjDataIsReferenced) -- while a referenced one also carries the UND entry and
    its relocations. A reclaim pass would recover both. }
  lo := -1; hi := -1;
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) then
    begin
      if (lo < 0) or (Syms[i].Offset < lo) then lo := Syms[i].Offset;
      if Syms[i].Offset + SymAllocSize[i] > hi then hi := Syms[i].Offset + SymAllocSize[i];
    end;
  others := 0;
  if lo >= 0 then
    for i := 0 to SymCount-1 do
      if ObjDataIsCandidate(i) and (not ObjDataIsImport(i)) and
         (Syms[i].Offset >= lo) and (Syms[i].Offset < hi) then Inc(others);
  WriteLn('PXXDBG a.impwaste total imports=', n, ' bytes>=', waste,
          '  of which referenced=', ref, ' bytes=', wasteRef,
          '  span=', hi - lo, ' (', lo, '..', hi, ')',
          '  others-in-span=', others, '  bss=', BSSSize);
end;

{ The data symbols by offset, and each one's place in the export and the import
  group: a relocation asked for all three with a walk of every symbol, 200 s
  for an object of 48000 variables. Only between ObjOffIdxOpen and ObjOffIdxOn
  := False, the span of writeELFRelX64General and the i386 one in which the symbol table is laid
  out and nothing moves. Chains ascend, so the first match is the walk's. }
var
  ObjOffIdxOn: Boolean;
  ObjOffIdxMask: Integer;
  ObjOffIdxHead, ObjOffIdxNext, ObjOffIdxExp, ObjOffIdxImp: array of Integer;

procedure ObjOffIdxOpen;
var k, h, m, e, n: Integer;
begin
  m := 1024;
  while m < SymCount * 2 do m := m * 2;
  SetLength(ObjOffIdxHead, m);
  ObjOffIdxMask := m - 1;
  for k := 0 to m - 1 do ObjOffIdxHead[k] := -1;
  SetLength(ObjOffIdxNext, SymCount + 1);
  SetLength(ObjOffIdxExp, SymCount + 1);
  SetLength(ObjOffIdxImp, SymCount + 1);
  e := 0; n := 0;
  for k := 0 to SymCount - 1 do
  begin
    ObjOffIdxExp[k] := -1;
    ObjOffIdxImp[k] := -1;
    if ObjDataIsExport(k) then begin ObjOffIdxExp[k] := e; Inc(e); end;
    if ObjDataIsImport(k) then begin ObjOffIdxImp[k] := n; Inc(n); end;
  end;
  for k := SymCount - 1 downto 0 do
    if (ObjOffIdxExp[k] >= 0) or (ObjOffIdxImp[k] >= 0) then
    begin
      h := (Syms[k].Offset xor (Syms[k].Offset shr 3)) and ObjOffIdxMask;
      ObjOffIdxNext[k] := ObjOffIdxHead[h];
      ObjOffIdxHead[h] := k;
    end;
  ObjOffIdxOn := True;
end;

function ObjOffIdxFind(off: Integer; wantImport: Boolean): Integer;
var k: Integer;
begin
  k := ObjOffIdxHead[(off xor (off shr 3)) and ObjOffIdxMask];
  while k >= 0 do
  begin
    if Syms[k].Offset = off then
      if (wantImport and (ObjOffIdxImp[k] >= 0)) or ((not wantImport) and (ObjOffIdxExp[k] >= 0)) then Break;
    k := ObjOffIdxNext[k];
  end;
  ObjOffIdxFind := k;
end;

function ObjDataSymIndexForOff(bssOff: Integer): Integer;
{ The IMPORT whose slot starts exactly at `bssOff`, or -1.

  Exact match, not range containment, and that is a measured choice rather than
  a simplification: the design this replaces assumed element and field offsets
  were folded into the relocation addend, and for C they are not (see the
  ticket's table). A range test would additionally have to decide how far an
  import extends, and an incomplete array reserves a single element -- so a
  range keyed on the reservation would be too SMALL for any folded reference
  while a range keyed on the next symbol's base would silently swallow one. }
var k: Integer;
begin
  if ObjOffIdxOn then begin ObjDataSymIndexForOff := ObjOffIdxFind(bssOff, True); Exit; end;
  ObjDataSymIndexForOff := -1;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and (Syms[k].Offset = bssOff) then
    begin
      ObjDataSymIndexForOff := k;
      Exit;
    end;
end;

function ObjDataExportSymForOff(bssOff: Integer): Integer;
{ The EXPORTED definition whose slot starts exactly at `bssOff`, or -1.

  The twin of ObjDataSymIndexForOff, and it exists for the same reason with the
  arrow reversed. An import must name its symbol or it reads a private slot; an
  EXPORT must name its symbol or it *is* the private slot -- every reference
  inside this object resolves to its own .bss and the linker's choice between
  two definitions of the name reaches nobody. Measured: two objects that both
  used errno linked cleanly and each read its own copy, so `errno` came back 0
  where gcc says 2. Sharing a definition is a two-sided contract and only the
  import side was wired.

  .data too: the export loop writes each symbol's own section (ObjDataShndx /
  ObjDataSymShndx), so a global CPlaceGlobalInData moved there is named
  correctly. It used to be refused here, from when that loop said .bss for
  every symbol -- and with --c-static-data on by default for gc-ready objects,
  a baked weak crtl global (`int optind = 1;`) then bound every reference in
  its object to the private copy: toybox's getopt set one optind and
  getopt_long read another. Both encodings compare raw: a .data offset carries
  DATA_SYM_BIAS on both sides. }
var k: Integer;
begin
  if ObjOffIdxOn then begin ObjDataExportSymForOff := ObjOffIdxFind(bssOff, False); Exit; end;
  ObjDataExportSymForOff := -1;
  for k := 0 to SymCount-1 do
    if ObjDataIsExport(k) and (Syms[k].Offset = bssOff) then
    begin
      ObjDataExportSymForOff := k;
      Exit;
    end;
end;

function ObjDataLocalTlsSymIdx(bssOff: Integer): Integer;
{ The x86-64 object's symbol index of the LOCAL (static) __thread variable
  whose slot starts at `bssOff`, or -1. The layout is the writer's: null,
  .text, .data, .bss, the local procs, then the local data in Syms order.
  An initial-exec reference (-ftls-model=initial-exec) to a static one needs
  this: R_X86_64_GOTTPOFF cannot carry an offset into a section symbol, the
  addend is the PC correction. feature-c-emit-obj-objects-can-go-into-a-shared-library }
var k, n: Integer;
begin
  ObjDataLocalTlsSymIdx := -1;
  n := 4;
  for k := 0 to ProcCount-1 do
    if ObjProcIsDefined(k) and (not ObjProcIsExported(k)) then n := n + 1;
  for k := 0 to SymCount-1 do
    if ObjDataIsLocal(k) then
    begin
      if SymElfTls[k] and (Syms[k].Offset = bssOff) then
      begin
        ObjDataLocalTlsSymIdx := n;
        Exit;
      end;
      n := n + 1;
    end;
end;

function ObjDataExportOrdinal(symIdx: Integer): Integer;
{ Position within the EXPORT group, counted with the predicate the planner and
  both writers walk -- see ObjDataImportOrdinal for why it is recomputed. }
var k, n: Integer;
begin
  if ObjOffIdxOn then begin ObjDataExportOrdinal := ObjOffIdxExp[symIdx]; Exit; end;
  n := 0;
  for k := 0 to SymCount-1 do
  begin
    if ObjDataIsExport(k) then
    begin
      if k = symIdx then
      begin
        ObjDataExportOrdinal := n;
        Exit;
      end;
      n := n + 1;
    end;
  end;
  ObjDataExportOrdinal := -1;
end;

function ObjGlobFixDataSym(i: Integer; var add: Integer; var isImport: Boolean): Integer;
{ The data symbol code fixup `i` relocates against -- an import or an export,
  -1 for a section-relative one -- and the addend. At the symbol's exact start,
  or INSIDE it when the fixup carries the symbol's start in GlobFixBase: an
  element or field the code folded into the address (`mov eax, ext+12`), or
  inline asm's `%a` of &var.field. The addend is the distance; 0 at the start. }
var b: Integer;
begin
  add := 0;
  isImport := True;
  Result := ObjDataSymIndexForOff(GlobFix[i].BSSoff);
  if Result >= 0 then Exit;
  isImport := False;
  Result := ObjDataExportSymForOff(GlobFix[i].BSSoff);
  if Result >= 0 then Exit;
  if (i >= Length(GlobFixBase)) or (GlobFixBase[i] < 0) then Exit;
  b := GlobFixBase[i];
  isImport := True;
  Result := ObjDataSymIndexForOff(b);
  if Result < 0 then
  begin
    isImport := False;
    Result := ObjDataExportSymForOff(b);
  end;
  if Result >= 0 then add := GlobFix[i].BSSoff - b;
end;

function ObjDataRelocIsSymbolic(bssOff: Integer): Boolean;
{ Does this reference name a data SYMBOL rather than a section? Import or
  export -- the i386 writer needs the question without needing the index. }
begin
  ObjDataRelocIsSymbolic := (ObjDataSymIndexForOff(bssOff) >= 0) or
                            (ObjDataExportSymForOff(bssOff) >= 0);
end;

function ObjEspProcIsExported(procIdx: Integer): Boolean;
{ ObjProcIsExported, minus the one name this writer already owns.

  The entry symbol is emitted as GLOBAL `app_main` at the program entry,
  because that is the name the IDF calls. A C source that DEFINES `app_main`
  therefore has a proc of that name too -- pxx's entry stub runs the
  initialisers and calls it -- and exporting that proc as well puts two GLOBAL
  definitions of `app_main` in one object, at different values. Measured when
  the export loop was first written: symbol 8 at 0 and symbol 10 at 0x134.
  The entry symbol wins; the user's own stays LOCAL, exactly as it was before
  any of this.

  crtl's own bodies stay LOCAL on an ESP platform too -- see
  ObjRuntimeIsPrivate. }
begin
  Result := ObjProcIsExported(procIdx) and
            (not CaseEqual(Procs[procIdx].Name, 'app_main')) and
            not (ProcObjRuntimeCopy[procIdx] and ObjRuntimeIsPrivate);
end;

procedure ObjPlanEspSymbols(numSectionSyms: Integer;
                            var strSize, numLocalProcs, numExportProcs,
                                numExportData, appMainOff, firstGlobal,
                                extSym0: Integer);
{ One symbol plan for both ELF32 object writers.

  WHY THE ESP OBJECT EXPORTED ONLY `app_main` until now, and why widening it is
  not a policy change: the writer was built for the ESP-IDF component shape --
  the SDK calls one entry point -- and every proc was LOCAL FUNC deliberately,
  as a guard against name collisions inside an IDF build. That guard is worth
  keeping, and it is kept: what appears in the global group is exactly what the
  programmer MARKED. A `cdecl` routine and a `cvar`/`public` global are explicit
  requests to be linkable by name; an unmarked program's object is unchanged
  byte for byte, which the test asserts rather than assumes.

  So the divergence being removed is not "ESP objects become chatty". It is that
  the SAME source exported on x86-64 and i386 and silently did not here -- the
  marker meant something on four targets and nothing on two.

  STRTAB ORDER IS DELIBERATELY NOT THE SYMBOL ORDER. Proc names stay in index
  order, exactly where they were, so an unmarked object's .strtab is unchanged;
  only the symbol SLOT a name is referenced from moves. Data names go after
  app_main and before the externals.

  ObjProcSymIdx is computed in a second pass because a proc's index depends on
  how many procs stayed local, which the first pass is still counting. The Iram
  writer relocates @proc literals against it, so getting this wrong is a wild
  code pointer rather than a link error. }
var i, n: Integer;
begin
  strSize := 1;
  numLocalProcs := 0;
  numExportProcs := 0;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) then
    begin
      ObjProcStrOff[i] := strSize;
      strSize := strSize + Length(Procs[i].Name) + 1;
      if ObjEspProcIsExported(i) then Inc(numExportProcs) else Inc(numLocalProcs);
    end
    else
      ObjProcStrOff[i] := -1;

  appMainOff := strSize;
  strSize := strSize + 9;                   { 'app_main' + NUL }

  numExportData := 0;
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then
    begin
      ObjDataStrOff[i] := strSize;
      strSize := strSize + Length(Syms[i].Name) + 1;
      Inc(numExportData);
    end
    else
      ObjDataStrOff[i] := -1;

  for i := 0 to ExternalCount-1 do
  begin
    ObjExtStrOff[i] := strSize;
    strSize := strSize + Length(ExternalLinkName(i)) + 1;
  end;
  strSize := strSize + ObjEspImportStrLen;   { imported variables, after the externals }

  firstGlobal := 1 + numSectionSyms + numLocalProcs;
  extSym0 := firstGlobal + 1 + numExportProcs + numExportData;

  n := 0;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjEspProcIsExported(i)) then
    begin
      ObjProcSymIdx[i] := 1 + numSectionSyms + n;
      Inc(n);
    end;
  n := 0;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjEspProcIsExported(i) then
    begin
      ObjProcSymIdx[i] := firstGlobal + 1 + n;
      Inc(n);
    end;
end;

{ IMPORTED VARIABLES IN THE ESP OBJECTS. They were refused outright
  (ObjRefuseEspDataImports) because every GlobFix relocated against this
  object's .bss section symbol, so an `external` variable would have read a
  private zero slot. ESP-IDF's prebuilt blobs (libnet80211.a's
  g_wifi_osi_funcs, ...) offer no accessor to call instead, and a header
  imported with `uses` declares them `extern`. Each REFERENCED import is now
  an UNDEF GLOBAL symbol after the externals (names in .strtab after theirs,
  same order), and a reference relocates against it with R_*_32 like any
  other literal word.

  CONTAINMENT, not the exact match the hosted writers use: a Pascal field read
  `g_pair.b` folds the field offset into the slot offset, and an exact match
  let it fall back to .bss -- the silent zero this replaces. The addend carries
  the offset into the import. An access past the reservation (an
  `extern T a[];` indexed beyond its one reserved element) is not found here
  and still lands in .bss; that is the one shape left uncovered.
  bug-b-extern-variables-from-c-headers-on-esp }
function ObjEspImportCount: Integer;
var k, n: Integer;
begin
  n := 0;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and ObjDataIsReferenced(k) then Inc(n);
  ObjEspImportCount := n;
end;

function ObjEspImportStrLen: Integer;
var k, n: Integer;
begin
  n := 0;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and ObjDataIsReferenced(k) then
      n := n + Length(Syms[k].Name) + 1;
  ObjEspImportStrLen := n;
end;

function ObjEspImportSymForOff(bssOff: Integer; var addend: Integer): Integer;
var k, sz: Integer;
begin
  ObjEspImportSymForOff := -1;
  addend := 0;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and ObjDataIsReferenced(k) and
       (not SymOffIsData(Syms[k].Offset)) then
    begin
      sz := SymAllocSize[k];
      if sz < 1 then sz := 1;
      if (bssOff >= Syms[k].Offset) and (bssOff < Syms[k].Offset + sz) then
      begin
        addend := bssOff - Syms[k].Offset;
        ObjEspImportSymForOff := k;
        Exit;
      end;
    end;
end;

function ObjDataImportOrdinal(symIdx: Integer): Integer;
{ The position of `symIdx` within the IMPORT group, counted with exactly the
  predicate the planner and the writers walk. Recomputed rather than stored so
  there is one definition of the order: a stored ordinal would be a second copy
  free to disagree with the emission loop, and a wrong symbol index still
  links. }
var k, n: Integer;
begin
  n := 0;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and ObjDataIsReferenced(k) then
    begin
      if k = symIdx then
      begin
        ObjDataImportOrdinal := n;
        Exit;
      end;
      Inc(n);
    end;
  ObjDataImportOrdinal := -1;
end;

function ObjDataOffIsInsideAnImport(bssOff: Integer): Integer;
{ The import whose reserved extent STRICTLY CONTAINS `bssOff` without starting
  at it, or -1. This is the shape the exact-match lookup cannot serve, and the
  reason it exists is that relocating it against `.bss` is the original defect
  wearing a new hat: it would link cleanly and read this object's own memory.

  It is separate from the lookup so it can be MEASURED before it is trusted --
  see the `a.datareloc` channel. A guard whose case nobody has constructed is
  not obviously better than no guard: it reads as "handled" to the next person.
  Track B looked for one from the Pascal side (a global AnsiString indexed
  through EmitStringCharLoad) and found the +8 lands on the string HEADER after
  the pointer load, never on the symbol's own slot, so it does not reach here. }
var k: Integer;
begin
  ObjDataOffIsInsideAnImport := -1;
  for k := 0 to SymCount-1 do
    if ObjDataIsImport(k) and (bssOff > Syms[k].Offset) and
       (bssOff < Syms[k].Offset + SymAllocSize[k]) then
    begin
      ObjDataOffIsInsideAnImport := k;
      Exit;
    end;
end;


{ External k's symbol index: extSym0 + its ordinal. While ObjExtMapActive
  (the x86-64 object writer) the ordinal counts LIVE externals only and a dead
  one has no symbol (-1). }
function ObjExtSym(extSym0, k: Integer): Integer;
begin
  if not ObjExtMapActive then begin Result := extSym0 + k; Exit; end;
  if (k < 0) or (k >= Length(ObjExtNew)) or (ObjExtNew[k] < 0) then Result := -1
  else Result := extSym0 + ObjExtNew[k];
end;

{ WHICH EXTERNALS THE OBJECT NAMES AT ALL. Every external the parse reached got
  a GOT slot, including ones only a header's static inline (or a body DCE
  removed) called; gcc emits neither the function nor the reference. The slot
  of a dead one was already left unrelocated
  (bug-c-objects-require-externals-only-dead-code-called), but its UND symbol
  stayed in .symtab, and `nm -u` reads .symtab: GRUB's gensyminfo.sh listed
  regexp.module as needing gl_dynarray_at_failure, which only gnulib's unused
  static inline dynarray `_at` calls, and moddep.lst stopped with "not
  defined". So a dead external is left out, as an unreferenced data import
  already is. Live = a call or load through its slot (DynCall*) or a C
  initialiser naming it (CDR_PROC to a proc with no body here). }
procedure ObjPlanExtLive;
var i, k, p: Integer;
begin
  SetLength(ObjExtNew, ExternalCount + 1);
  for k := 0 to ExternalCount - 1 do ObjExtNew[k] := -1;
  for i := 0 to DynCallCount - 1 do
    if (DynCallExtIdx[i] >= 0) and (DynCallExtIdx[i] < ExternalCount) then
      ObjExtNew[DynCallExtIdx[i]] := 0;
  for i := 0 to CDRCount - 1 do
    if CDRKind[i] = CDR_PROC then
    begin
      p := CDRTarget[i];
      if not ObjProcRefIsRelocatable(p) and not ObjProcIsDefined(p) then
        for k := 0 to ExternalCount - 1 do
          if ExternalProc[k] = p then ObjExtNew[k] := 0;
    end;
  ObjExtLiveN := 0;
  for k := 0 to ExternalCount - 1 do
    if ObjExtNew[k] = 0 then
    begin
      ObjExtNew[k] := ObjExtLiveN;
      Inc(ObjExtLiveN);
    end;
  ObjExtMapActive := True;
end;

procedure ObjPlanHostedSymbols(var strSize, numLocalProcs, numExportProcs,
                               numLocalData, numExportData, numImportData: Integer);
{ The EXPORT POLICY of a hosted relocatable object, in one place because it is
  the half that must never drift between targets: if x86-64 and i386 disagreed
  about what an object exports, the i386 link that exists to MEASURE the C-ABI
  convention would be measuring the writer instead.

  Assigns every .strtab name offset in the order the symbol table emits them --
  local procs, local data, exported procs, exported data, externals, imported
  data -- and counts each group. The caller writes the symbols; it does not
  decide who is in them.

  The data groups arrived with
  bug-a-an-object-neither-exports-nor-imports-data-symbols-and-links-silently-wrong:
  before them an object emitted no OBJECT symbol at all, so a defined global was
  invisible to the linker and an `extern` one was relocated into this object's
  OWN .bss -- two objects sharing a global linked cleanly and read different
  memory. }
var i: Integer;
begin
  strSize := 1;                { index 0 is the empty name }
  numLocalProcs := 0;
  numExportProcs := 0;
  numLocalData := 0;
  numExportData := 0;
  numImportData := 0;
  for i := 0 to ProcCount-1 do
    ObjProcStrOff[i] := -1;
  for i := 0 to SymCount-1 do
    ObjDataStrOff[i] := -1;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then
    begin
      ObjProcStrOff[i] := strSize;
      strSize := strSize + Length(Procs[i].Name) + 1;
      Inc(numLocalProcs);
    end;
  { DATA joins in the three groups the symbol table emits it in, and the order
    below IS that layout. ELF requires every LOCAL before every GLOBAL with
    sh_info naming the first global, so local (static) data sits with the local
    procs ahead of firstGlobal, and the two global groups follow the exported
    procs. Both writers walk these same predicates in this same order; the
    counts returned here are what their index arithmetic is built on. }
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then
    begin
      ObjDataStrOff[i] := strSize;
      strSize := strSize + Length(Syms[i].Name) + 1;
      Inc(numLocalData);
    end;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
    begin
      ObjProcStrOff[i] := strSize;
      strSize := strSize + Length(Procs[i].Name) + 1;
      Inc(numExportProcs);
    end;
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then
    begin
      ObjDataStrOff[i] := strSize;
      strSize := strSize + Length(Syms[i].Name) + 1;
      Inc(numExportData);
    end;
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) >= 0 then
    begin
      ObjExtStrOff[i] := strSize;
      strSize := strSize + Length(ExternalLinkName(i)) + 1;
    end;
  { Imports last, and only those a relocation actually reaches -- an
    unreferenced UND asks the linker to resolve a name this object never uses. }
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
    begin
      ObjDataStrOff[i] := strSize;
      strSize := strSize + Length(Syms[i].Name) + 1;
      Inc(numImportData);
    end;
  { A C translation unit that preprocesses to nothing is ordinary C, not a
    mistake: gcc emits an empty object for it, and libraries switch whole
    files off that way (libtomcrypt's error_to_string.c, dropbear's
    progressmeter.c). The refusal is for Pascal, where an object that exports
    nothing means a unit forgot cdecl/cvar/public. }
  if (numExportProcs = 0) and (numExportData = 0) and (not IsCFrontend) then
    ErrorNoPos('--emit-obj: this object would define no linkable symbol, so nothing '
        + 'could ever link against it. A pxx object exports the routines '
        + 'declared with the C convention -- Pascal `cdecl`, or any function of '
        + 'a .c translation unit -- plus any file-scope variable a .c '
        + 'translation unit defines and any Pascal global marked `cvar` or '
        + '`public`. Mark what the object is for, or build an executable '
        + 'instead');
end;

procedure ObjCheckProcAddrBodies;
{ @proc on a bodiless routine, refused at the same point the ET_EXEC writers
  refuse it. In an object it would otherwise become a relocation with addend
  -1: a valid-looking entry pointing one byte below .text. }
var i: Integer;
begin
  for i := 0 to ProcAddrFixCount-1 do
    if Procs[ProcAddrFix[i].ProcIdx].BodyAddr < 0 then
      ErrorNoPos('@' + Procs[ProcAddrFix[i].ProcIdx].Name +
            ': the address of a routine with no body was taken');
end;

procedure ObjBuildTextRelocsX64(firstGlobal, extSym0, impSym0,
                                numExportProcs: Integer);
{ Everything that goes into .rela.text for an x86-64 object, lifted out of
  writeELFRelX64General UNCHANGED so the aarch64 sibling below it could be
  added without a third copy of the ELF64 scaffolding.

  THE SPLIT IS WHERE THE ARCHITECTURE ACTUALLY IS. Everything the caller still
  does -- symbol planning, the string table, the section headers, the file
  layout -- is ELF64 and is identical for both machines; only the relocation
  TYPES and the SHAPE of each site differ, and that is exactly this procedure.
  The control for the lift is byte-identity, which is available here and is
  the reason to do it this way: the objects this produces must be the files
  they were before the refactor, and four saved ones (the reloc probe and a
  function-sections case, x86-64 and i386) are compared to check it. }
var i, dsym, csym, gfAdd: Integer; crel: Int64;
begin
  { .rela.text. Section syms: 1 = .text, 2 = .data, 3 = .bss -- or a data
    cut's own (ObjDRef), under --function-sections.
    R_X86_64_64 = 1, R_X86_64_32S = 11. }
  for i := 0 to FixCount-1 do
  begin
    { rtype 1 = R_X86_64_64 (absolute), 2 = R_X86_64_PC32 for the lea form }
    ObjDRef(0, Fixups[i].DataOff, csym, crel);
    if FixupPCRel[i] then
      ObjRelPush(Fixups[i].CodePos, csym, 2, crel - 4)
    else
      ObjRelPush(Fixups[i].CodePos, csym, 1, crel);
  end;
  for i := 0 to GlobFixCount-1 do
  begin
    { A data-resident global (a typed const baked into .data) carries a BIASED
      offset; SymOffIsData is the one decode point for all of them.
      UNREACHABLE TODAY, DELIBERATELY, AND NOT DEAD: the promotion that creates
      such a global bails out under EmitObjMode (symtab.inc, `if EmitObjMode or
      EmitSharedMode then Exit`) precisely because an object writer must name a
      SECTION rather than patch an address, and no writer did. This arm is that
      missing half for x86-64 -- so lifting the refusal here is a symtab
      question, not a writer one. Do not "simplify" it away on the evidence
      that no object reaches it; that evidence is the refusal, not the shape of
      the data. (The ELF32 sibling still reads the offset raw, which is correct
      only while that refusal stands.) }
    { rtype 11 = R_X86_64_32S (absolute), 2 = R_X86_64_PC32. A PC32 addend is
      relative to the address AFTER the field, so it carries the -4 PLUS any
      instruction bytes that trail the displacement -- which is what
      GlobFixTrail[i] holds, per site.

      This comment used to say "measured across 1271 sites, no site on this
      path has bytes trailing the field, so the correction is -4 everywhere and
      never -8", three lines above the code that adds GlobFixTrail. That census
      was taken over objects built WITHOUT --threadsafe and the shape lives in
      lock code, so the population could not contain it; believing it cost a
      hang in test_multithreading. The same false claim was asserted in
      emit.inc (fixed in 3156ac887) -- this was its third copy. Do not restore
      it. }
    { An IMPORTED global must relocate against ITS OWN SYMBOL, not against this
      object's .bss. Relocating it section-relative is the defect this whole
      ticket is named for: the link succeeds, and the program reads a private
      slot in the importing object instead of the definition. dsym < 0 means
      "not an import", which is every reference in an executable and every
      reference to a global this TU defines, so the old paths below are
      unchanged for them.

      The addend is 0, not the slot offset: an UND symbol has no value yet, and
      the linker supplies it. The PC32 correction still applies. }
    dsym := ObjDataSymIndexForOff(GlobFix[i].BSSoff);
    gfAdd := 0;
    { an inline asm address INSIDE an import (`%a` of
      "i"(&boot_cpu_data.x86_capability[66]), _static_cpu_has's cap_byte): the
      fixup carries the import's own offset (GlobFixBase), and the distance is
      the addend. Relocated against .bss, Linux's feature test read a private
      slot and pgtable_l5_enabled() walked the wrong page tables (boot 21). }
    if (dsym < 0) and (i < Length(GlobFixBase)) and (GlobFixBase[i] >= 0) then
    begin
      dsym := ObjDataSymIndexForOff(GlobFixBase[i]);
      if dsym >= 0 then gfAdd := GlobFix[i].BSSoff - GlobFixBase[i];
    end;
    if dsym >= 0 then
      dsym := impSym0 + ObjDataImportOrdinal(dsym)
    else
    begin
      { An EXPORTED definition names its own symbol for the mirror-image
        reason -- see ObjDataExportSymForOff. Addend 0 either way: an import's
        value comes from the linker, an export's from its own st_value, and
        adding this object's .bss offset on top of either is the same wrong
        address. }
      dsym := ObjDataExportSymForOff(GlobFix[i].BSSoff);
      if dsym >= 0 then
        dsym := firstGlobal + numExportProcs + ObjDataExportOrdinal(dsym);
    end;
    { ELF TLS (EmitElfTlsAddr). Initial-exec names the variable's symbol with
      the -4 PC addend, so it needs a symbol: an import or an export. Local-exec
      is S + A - TP, so the cut's section symbol plus the offset serves a
      `static` one. feature-c-thread-local-in-x86-64-objects }
    if (i < Length(GlobFixTls)) and (GlobFixTls[i] = 2) then
    begin
      if dsym < 0 then dsym := ObjDataLocalTlsSymIdx(GlobFix[i].BSSoff);
      if dsym < 0 then
        ErrorNoPos('--emit-obj: internal: an initial-exec __thread reference has no symbol');
      ObjRelPush(GlobFix[i].CodePos, dsym, 22, -4);
      Continue;
    end;
    if (i < Length(GlobFixTls)) and (GlobFixTls[i] = 1) then
    begin
      if dsym >= 0 then
        ObjRelPush(GlobFix[i].CodePos, dsym, 23, 0)
      else
      begin
        if not SymOffIsData(GlobFix[i].BSSoff) then
          ErrorNoPos('--emit-obj: internal: a local-exec __thread variable is not in .tdata');
        ObjDRef(0, SymOffDataPart(GlobFix[i].BSSoff), csym, crel);
        ObjRelPush(GlobFix[i].CodePos, csym, 23, crel);
      end;
      Continue;
    end;
    { an undefined weak variable's GOT slot (EmitWeakDataGotAddr) }
    if (i < Length(GlobFixTls)) and (GlobFixTls[i] = 3) then
    begin
      if dsym < 0 then
        ErrorNoPos('--emit-obj: internal: a weak variable''s GOT reference has no symbol');
      ObjRelPush(GlobFix[i].CodePos, dsym, 42, -4);   { R_X86_64_REX_GOTPCRELX }
      Continue;
    end;
    if dsym >= 0 then
    begin
      if GlobFixPCRel[i] then
        ObjRelPush(GlobFix[i].CodePos, dsym, 2, gfAdd - 4 - GlobFixTrail[i])
      else
        ObjRelPush(GlobFix[i].CodePos, dsym, 11, gfAdd);
    end
    else
    begin
      if SymOffIsData(GlobFix[i].BSSoff) then
        ObjDRef(0, SymOffDataPart(GlobFix[i].BSSoff), csym, crel)
      else
        ObjDRef(1, ObjBssRemap(GlobFix[i].BSSoff), csym, crel);
      if GlobFixPCRel[i] then
        ObjRelPush(GlobFix[i].CodePos, csym, 2, crel - 4 - GlobFixTrail[i])
      else
        ObjRelPush(GlobFix[i].CodePos, csym, 11, crel);
    end;
  end;
  { `call qword ptr [abs32]` / `mov rax,[abs32]`: the operand names OUR GOT
    slot in .data, not the callee. The slot's own relocation is in .rela.data. }
  for i := 0 to DynCallCount-1 do
  begin
    { A CALL TO ANOTHER OBJECT'S FUNCTION IS A DIRECT CALL. `call [rip+slot]`
      (FF 15) becomes `addr32 call rel32` (67 E8, the same 6 bytes, the form
      ld's GOTPCRELX relaxation writes) with R_X86_64_PLT32 against the
      callee: ld and --link resolve it directly, or through a PLT in a shared
      link. It went through a writable pointer in .data: slower, and in
      Rainyday's kernel 9,800 of them, each a hijack target (their ticket
      0158). Loads of the slot (`@f`, a stored function address) keep it.
      Not under -mcmodel=large: there the call stays `call [rip+slot]`, and
      the slot's R_X86_64_64 is the only relocation against another module
      GRUB's module verifier accepts (gcc: movabs + R_X86_64_64). A PLT32
      against grub_malloc stopped the x86_64-efi build ("relocation 0x4 is
      not module-local"). feature-nodisx-grub-built-by-pxx }
    if (TargetArch = TARGET_X86_64) and not CGccCmodelLarge and (DynCallCodePos[i] >= 2) and
       (Code[DynCallCodePos[i] - 2] = $FF) and
       ((Code[DynCallCodePos[i] - 1] = $15) or (Code[DynCallCodePos[i] - 1] = $25)) and
       (ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0) then
    begin
      { a static call site, a call to Linux's trampoline __SCT__<name>:
        `call rel32; nop`, the call first. The kernel patches the five bytes
        at the site objtool recorded (__static_call_transform, after
        __static_call_validate reads the opcode there): behind a 67 prefix
        the site's first byte was no call, and the boot stopped at the first
        static_call_update (arch/x86/events/core.o).
        bug-c-a-call-through-a-functions-own-address-is-indirect }
      if (Length(ExternalLinkName(DynCallExtIdx[i])) > 7) and
         (Copy(ExternalLinkName(DynCallExtIdx[i]), 1, 7) = '__SCT__') then
      begin
        if Code[DynCallCodePos[i] - 1] = $25 then Code[DynCallCodePos[i] - 2] := $E9
        else Code[DynCallCodePos[i] - 2] := $E8;
        Code[DynCallCodePos[i] - 1] := 0; Code[DynCallCodePos[i]] := 0;
        Code[DynCallCodePos[i] + 1] := 0; Code[DynCallCodePos[i] + 2] := 0;
        Code[DynCallCodePos[i] + 3] := $90;
        ObjRelPush(DynCallCodePos[i] - 1, ObjExtSym(extSym0, DynCallExtIdx[i]), 4, -4);
        Continue;
      end;
      Code[DynCallCodePos[i] - 2] := $67;
      { a `jmp` ($25) is EmitRetpolineSlot's }
      if Code[DynCallCodePos[i] - 1] = $25 then Code[DynCallCodePos[i] - 1] := $E9
      else Code[DynCallCodePos[i] - 1] := $E8;
      ObjRelPush(DynCallCodePos[i], ObjExtSym(extSym0, DynCallExtIdx[i]), 4, -4);
      Continue;
    end;
    { a bare `E8/E9 rel32` to an import, exactly five bytes (CFsaResolveCalls
      slot 5: Linux's static_call trampoline `.byte 0xe9; .long f - (. + 4)`,
      which __static_call_validate wants followed by its ud1 at +5): PLT32
      against the callee. A slot site has 15/25 before its rel32, never E8/E9. }
    if (TargetArch = TARGET_X86_64) and (DynCallCodePos[i] >= 1) and
       ((Code[DynCallCodePos[i] - 1] = $E8) or (Code[DynCallCodePos[i] - 1] = $E9)) and
       (ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0) then
    begin
      ObjRelPush(DynCallCodePos[i], ObjExtSym(extSym0, DynCallExtIdx[i]), 4, -4);
      Continue;
    end;
    { -fPIE: `mov rax, f@GOTPCREL(%rip)`, R_X86_64_REX_GOTPCRELX (42) }
    if ObjDynSiteIsGotLoad(i) and (ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0) then
    begin
      ObjRelPush(DynCallCodePos[i], ObjExtSym(extSym0, DynCallExtIdx[i]), 42, -4);
      Continue;
    end;
    { `call qword ptr [rip+disp32]` naming our own GOT slot in .data: PC32, so
      the addend carries the -4 to the end of the instruction. }
    ObjDRef(0, ExternalGotOff[DynCallExtIdx[i]], csym, crel);
    ObjRelPush(DynCallCodePos[i], csym, 2, crel - 4);
  end;
  { @proc: the `mov rax, imm64` operand, absolute against .text }
  { @proc: `lea rax,[rip+disp32]` against .text -- PC32 (rtype 2), addend
    carrying the -4 to the end of the instruction. It was R_X86_64_64 against
    an absolute code address, the last absolute relocation .text emitted. }
  { --function-sections names the CALLEE'S symbol with the standard rel32 bias
    instead, so the linker computes S + (-4) - P. RELA carries its addend
    explicitly and ignores the bytes already in .text, so both spellings resolve
    to the same address in a link that keeps this object's copy -- which is what
    makes the byte-identity check below a real test rather than a tautology. }
  for i := 0 to ProcAddrFixCount-1 do
    if ObjProcRefIsRelocatable(ProcAddrFix[i].ProcIdx) then
      ObjRelPush(ProcAddrFix[i].CodePos,
                  ObjProcSymIdx[ProcAddrFix[i].ProcIdx], 2, -4)
    else
      ObjRelPush(ProcAddrFix[i].CodePos,
                  ObjTextSym(Procs[ProcAddrFix[i].ProcIdx].BodyAddr), 2,
                  ObjTextRel(Procs[ProcAddrFix[i].ProcIdx].BodyAddr) - 4);

  { --function-sections: the internal calls, LAST in .rela.text so the entries
    above keep the file offsets they had. addend -4 is the standard rel32 bias,
    so the linker computes S + (-4) - P -- exactly the displacement
    ApplyCallFixups baked. RELA carries its addend explicitly and IGNORES the
    bytes already sitting in .text, so the two agree by construction and the
    LINKED binary must be byte-identical with the flag on and off. That identity
    is how this step is verified: on its own it has no observable effect, and a
    step with no observable effect can only be checked by proving it changed
    nothing. }
  for i := 0 to CallFixCount-1 do
    if ObjCallFixIsRelocatable(i) then
    begin
      { -fPIC: R_X86_64_PLT32, which ld accepts against a default-visibility
        function in a shared library (and resolves directly otherwise) }
      if CPicMode then
        ObjRelPush(CallFix[i].CodePos, ObjProcSymIdx[CallFix[i].ProcIdx], 4, -4)
      else
        ObjRelPush(CallFix[i].CodePos, ObjProcSymIdx[CallFix[i].ProcIdx], 2, -4);
    end;
end;

procedure ObjBuildTextRelocsA64(firstGlobal, extSym0, impSym0,
                                numExportProcs: Integer);
{ The aarch64 twin. The same four sources of .text relocations, four different
  shapes -- and the shapes are the finding, not the psABI numbers.

  WHAT THE BACKEND ACTUALLY EMITS, MEASURED RATHER THAN ASSUMED (2026-09-22).
  Grepping ir_codegen_aarch64.inc for the fixup arrays returns NOTHING, which
  reads as "this backend records no relocations" and is wrong: it reaches them
  through the SHARED emitters in emit.inc, so the sites are invisible at the
  file with the target's name on it. The design banked on the ticket was
  written from the psABI and expected instruction-field relocations throughout;
  three of the four sites are DATA WORDS in .text, because this backend
  materialises an address from an inline literal pool -- `ldr w0,[pc+8]` /
  `b .+8` / the word -- rather than from a movz/movk pair. Only the
  external-call site is an instruction field.

    EmitDataRef     8-byte literal   ABS64 (257) vs .data + DataOff
    EmitGlobRef     4-byte literal   ABS32 (258) vs .data/.bss + offset
    DynCall         movz+movk        MOVW_UABS_G0_NC/G1_NC (264/266) vs .data
    ProcAddrFix     8-byte literal   ABS64 (257) vs .text

  TWO RELOCATIONS FOR ONE SITE, and it is the only place in any writer here
  where that happens. R_AARCH64_MOVW_UABS_G0_NC writes bits [15:0] of S+A into
  the movz's imm16 field (instruction bits 5..20) and G1_NC writes bits [31:16]
  of the SAME S+A into the movk's, so both entries carry the same addend and
  differ only in type and in the four-byte step between the instructions. Get
  the addend right on one and wrong on the other and the link still succeeds;
  the program then calls a plausible address in the wrong 64 KiB.

  ABS32 ON A 64-BIT TARGET IS NOT A SLIP -- it is what `ldr w0` asks for. The
  literal is four bytes and the load zero-extends, so the reference cannot
  survive a .bss above 4 GiB, and ABS32 is the relocation that SAYS so: it
  carries an overflow check, and a linker refuses rather than truncating. An
  ABS64 here would write eight bytes over four and destroy the branch that
  follows the literal. }
var i, dsym, rty, rty2, rsym: Integer; radd: Int64;
begin
  { Section syms: 1 = .text, 2 = .data, 3 = .bss -- the same three the caller
    writes, and this object keeps that numbering so the two writers' symbol
    tables stay comparable. }
  { EmitDataRef: an 8-byte literal in .text holding a .data address. No
    PC-relative form exists on this path -- FixupPCRel is set only by the i386
    rewrites and the x86-64 lea form, neither of which this backend reaches --
    so every entry here is absolute. REFUSING is cheaper than a branch that
    cannot be taken, and it is the guard that fires if one of those shared
    rewrites ever grows an arm that reaches aarch64. }
  for i := 0 to FixCount-1 do
  begin
    if FixupPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative data fixup on aarch64, '
          + 'which no emitter on this target produces; the shared EmitDataRef '
          + 'rewrites are i386 and x86-64 only, so arriving here means one of '
          + 'them has grown an arm that fires for this target');
    if FixupHiLo[i] then
    begin
      { EmitLoadDataRefA64's adrp + add }
      ObjRelPush(Fixups[i].CodePos, 2, 275, Fixups[i].DataOff);
      ObjRelPush(Fixups[i].CodePos + 4, 2, 277, Fixups[i].DataOff);
    end
    else
      ObjRelPush(Fixups[i].CodePos, 2, 257, Fixups[i].DataOff);
  end;
  { EmitGlobRef: a 4-byte literal. The import/export symbol lookup is the same
    decision the x86-64 builder makes and for the same reason -- an IMPORTED
    global must name its OWN undefined symbol, not this object's .bss, or the
    link succeeds and the program reads a private slot in the importing object
    instead of the definition. Addend 0 in that case: an UND symbol has no
    value yet and the linker supplies it. }
  for i := 0 to GlobFixCount-1 do
  begin
    if GlobFixPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative global fixup on '
          + 'aarch64, which EmitGlobRef produces only for i386 and x86-64');
    dsym := ObjDataSymIndexForOff(GlobFix[i].BSSoff);
    if dsym >= 0 then
      dsym := impSym0 + ObjDataImportOrdinal(dsym)
    else
    begin
      dsym := ObjDataExportSymForOff(GlobFix[i].BSSoff);
      if dsym >= 0 then
        dsym := firstGlobal + numExportProcs + ObjDataExportOrdinal(dsym);
    end;
    { an adrp + add pair (EmitLoadGlobAddrA64): ADR_PREL_PG_HI21 on the
      adrp, ADD_ABS_LO12_NC on the add, the same symbol and addend; else the
      ABS32 of a 4-byte literal (inline asm's) }
    if GlobFixHiLo[i] then begin rty := 275; rty2 := 277; end else begin rty := 258; rty2 := -1; end;
    if dsym >= 0 then begin rsym := dsym; radd := 0; end
    else if SymOffIsData(GlobFix[i].BSSoff) then begin rsym := 2; radd := SymOffDataPart(GlobFix[i].BSSoff); end
    { remapped past the dropped .bss holes (ObjBssPlanImportDrops), as the
      x86-64 writer does: the raw offset of a variable after a hole points
      past this object's shrunken .bss, into the NEXT object's (Rainyday
      aarch64: vm.c's early_used landed in timer.c's data) }
    else begin rsym := 3; radd := ObjBssRemap(GlobFix[i].BSSoff); end;
    ObjRelPush(GlobFix[i].CodePos, rsym, rty, radd);
    if rty2 > 0 then ObjRelPush(GlobFix[i].CodePos + 4, rsym, rty2, radd);
  end;
  { The external call. DynCallCodePos is the movz; the movk is four bytes on.
    The operand names OUR GOT slot in .data, never the callee -- the slot's own
    ABS64 against the extern's UND symbol goes into .rela.data in the caller,
    exactly as on x86-64. }
  { 264 = R_AARCH64_MOVW_UABS_G0_NC, 266 = G1_NC. NOT 263 and 264, which is
    what this emitted for two hours on 2026-09-22 and is wrong TWICE: 263 is
    MOVW_UABS_G0 -- the OVERFLOW-CHECKED G0 -- so a linker would refuse any
    slot address above 0xffff, and 264 on the movk is still a G0, writing bits
    15:0 into the field that must hold bits 31:16. The result is a call to a
    plausible address in the wrong 64 KiB, or a refused link.

    THE HARNESS HELD THE SAME WRONG TABLE, SO THE TWO AGREED. It was found
    only by asking clang to emit a MOVW group of its own (-fno-pic
    -mcmodel=large over `&extern_var`) and reading the types off ITS object:
    llvm prints them by name, G0_NC then G1_NC, at 0x108 and 0x10a. An oracle
    that shares your constants is not an oracle -- this is that hazard, caught
    in the one arm of this writer no other check could reach.

    THE NUMBERING IS OBSERVED, NOT READ, AND THAT MATTERS BECAUSE THE FIRST
    CORRECTION WAS ONLY HALF OBSERVED. G0=263, G0_NC=264, G1=265, G1_NC=266,
    G2=267, G2_NC=268, G3=269 -- every row assembled from its own named
    specifier (`movk x0, #:abs_g1_nc:sym` and its six siblings) and read back
    off the object. The first pass observed only the four clang emits for
    `&extern_var` and recovered the checked three BY RE-READING THE PSABI,
    which is the same source of belief that had just failed. tools/
    reloc_resolve_check.py's check_movw_table re-derives all seven from the
    assembler on every aarch64 run, so this comment cannot quietly drift back
    into being a reading.

    _NC alternates with the checked form, so an off-by-one lands on the
    checked variant of the SAME group rather than on a different group, which
    is why the mistake read as plausible and survived review. The checked/_NC
    distinction is also exactly what the 4 GiB limit above turns on. }
  for i := 0 to DynCallCount-1 do
  begin
    { A CALL through the slot (EmitExternalCallA64: adrp x16; add x16;
      ldr x16, [x16]; blr x16) becomes `bl sym` + three nops with CALL26
      against the external, as x86-64 turns `call [slot]` into `call rel32`:
      a kernel's 8820 calls between its own units went through a memory load
      each. `@extern` (an ldr x0) keeps the slot. }
    { already a bl (EmitExternalCallA64 in object mode) }
    if (DynCallCodePos[i] + 4 <= CodeLen) and
       (Code[DynCallCodePos[i]] = $00) and (Code[DynCallCodePos[i] + 1] = $00) and
       (Code[DynCallCodePos[i] + 2] = $00) and (Code[DynCallCodePos[i] + 3] = $94) then
    begin
      if ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0 then
        ObjRelPush(DynCallCodePos[i], ObjExtSym(extSym0, DynCallExtIdx[i]), 283, 0);
      Continue;
    end;
    if (DynCallCodePos[i] + 16 <= CodeLen) and
       (ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0) and
       (Code[DynCallCodePos[i] + 8] = $10) and (Code[DynCallCodePos[i] + 9] = $02) and
       (Code[DynCallCodePos[i] + 10] = $40) and (Code[DynCallCodePos[i] + 11] = $F9) and
       (Code[DynCallCodePos[i] + 12] = $00) and (Code[DynCallCodePos[i] + 13] = $02) and
       (Code[DynCallCodePos[i] + 14] = $3F) and (Code[DynCallCodePos[i] + 15] = $D6) then
    begin
      Patch32(DynCallCodePos[i], $94000000);         { bl sym }
      Patch32(DynCallCodePos[i] + 4, $D503201F);     { nop }
      Patch32(DynCallCodePos[i] + 8, $D503201F);     { nop }
      Patch32(DynCallCodePos[i] + 12, $D503201F);    { nop }
      ObjRelPush(DynCallCodePos[i], ObjExtSym(extSym0, DynCallExtIdx[i]), 283, 0);
      Continue;
    end;
    { adrp + add since 2026-12-24 (the movz/movk below reached 4 GiB only) }
    ObjRelPush(DynCallCodePos[i], 2, 275,
               ExternalGotOff[DynCallExtIdx[i]]);
    ObjRelPush(DynCallCodePos[i] + 4, 2, 277,
               ExternalGotOff[DynCallExtIdx[i]]);
  end;
  { @proc: an 8-byte literal, absolute against .text. The x86-64 sibling is
    PC32 with a -4 bias because its site is an instruction displacement; this
    one is a data word, so the addend is the plain .text offset and there is no
    bias to get wrong. }
  for i := 0 to ProcAddrFixCount-1 do
    if ObjProcRefIsRelocatable(ProcAddrFix[i].ProcIdx) then
      ObjRelPush(ProcAddrFix[i].CodePos,
                 ObjProcSymIdx[ProcAddrFix[i].ProcIdx], 257, 0)
    else
      ObjRelPush(ProcAddrFix[i].CodePos,
                 ObjTextSym(Procs[ProcAddrFix[i].ProcIdx].BodyAddr), 257,
                 ObjTextRel(Procs[ProcAddrFix[i].ProcIdx].BodyAddr));
  { --function-sections: every internal bl becomes R_AARCH64_CALL26 (283)
    against the callee's symbol, addend 0 (the linker computes S + A - P into
    imm26, the displacement ApplyCallFixups baked), LAST in .rela.text as on
    x86-64. The linker range-checks +/-128 MiB. Without the flag only the calls
    to the weak runtime copies are relocated (ObjProcIsSharedWeak). }
  for i := 0 to CallFixCount-1 do
    if ObjCallFixIsRelocatable(i) then
      ObjRelPush(CallFix[i].CodePos, ObjProcSymIdx[CallFix[i].ProcIdx], 283, 0);
end;

procedure ObjCDataRelaSym(i, firstGlobal, numExportProcs, extSym0, impSym0: Integer;
                          var sym: Integer; var addend: Int64);
{ The symbol and addend of CDataReloc entry i, for an R_X86_64_64 in .rela.data.
  Section symbols: 1 = .text, 2 = .data, 3 = .bss -- the ones every other
  relocation here uses. A function or a variable defined in another object
  relocates against its own UND symbol; an exported definition against its
  own symbol, for the reason ObjDataExportSymForOff gives. }
var p, k, e: Integer; rel: Int64;
begin
  addend := CDRAddend[i];
  case CDRKind[i] of
    CDR_DATA:
      begin
        ObjDRef(0, CDRTarget[i], sym, rel);
        addend := addend + rel;
      end;
    CDR_PROC:
      begin
        p := CDRTarget[i];
        { a PC32 into the MIDDLE of a defined routine (an inline asm
          section's `.long 771b - .`, a replacement's `jmp 1b`) names the
          code's section, as gas does: objtool reads a jump that relocates
          against a function symbol as a sibling call to its start
          ("sibling call from callable instruction with modified stack
          frame" for every static_cpu_has replacement). A call (-4) or an
          entry naming the start (0) keeps the function's symbol. }
        if CDRPc32[i] and ObjProcIsDefined(p) and (addend <> 0) and (addend <> -4) then
        begin
          sym := ObjTextSym(Procs[p].BodyAddr);
          addend := addend + ObjTextRel(Procs[p].BodyAddr);
        end
        else if ObjProcRefIsRelocatable(p) then
          sym := ObjProcSymIdx[p]
        else if ObjProcIsDefined(p) then
        begin
          sym := ObjTextSym(Procs[p].BodyAddr);
          addend := addend + ObjTextRel(Procs[p].BodyAddr);
        end
        else
        begin
          sym := -1;
          for k := 0 to ExternalCount - 1 do
            if ExternalProc[k] = p then sym := ObjExtSym(extSym0, k);
          if sym < 0 then
            ErrorNoPos('internal: a C initialiser names ' + Procs[p].Name +
                       ', which has neither a body nor an import (CRegisterCDataImports)');
        end;
      end;
  else
    begin
      p := CDRTarget[i];
      if ObjDataIsImport(p) then
        sym := impSym0 + ObjDataImportOrdinal(p)
      else
      begin
        e := ObjDataExportSymForOff(Syms[p].Offset);
        if e >= 0 then
          sym := firstGlobal + numExportProcs + ObjDataExportOrdinal(e)
        else if SymOffIsData(Syms[p].Offset) then
        begin
          ObjDRef(0, SymOffDataPart(Syms[p].Offset), sym, rel);
          addend := addend + rel;
        end
        else
        begin
          ObjDRef(1, ObjBssRemap(Syms[p].Offset), sym, rel);
          addend := addend + rel;
        end;
      end;
    end;
  end;
end;

procedure Obj386DropDeadImportSlots; forward;

procedure CRegisterCDataImports;
{ A function a baked C initialiser points at, with no body in this object and
  never called from it, has no External entry and so no UND symbol to
  relocate against. Give it one -- as a call would have -- before the writer
  lays the object out. }
var i, k: Integer; found: Boolean;
begin
  for i := 0 to CDRCount - 1 do
    if (CDRKind[i] = CDR_PROC) and (not ObjProcIsDefined(CDRTarget[i])) then
    begin
      found := False;
      for k := 0 to ExternalCount - 1 do
        if ExternalProc[k] = CDRTarget[i] then found := True;
      if not found then RegisterExternal(CDRTarget[i]);
    end;
end;

{ File-scope asm aliases (CFsaAlias*, cparser.inc): each becomes a GLOBAL or
  WEAK symbol at its target's section and offset, appended after every other
  symbol (no relocation names it). The target must be defined in this
  object; an alias name the object also imports would be two symbols of one
  name, and is refused rather than guessed at. feature-c-file-scope-asm-symbol-aliases }
var
  OFsaProc, OFsaSym, OFsaBind, OFsaStrOff: array of Integer;
  OFsaCount: Integer;
  OFsaExtOf, OFsaImpOf: array of Integer;   { by external / Syms index: the alias defining it, or -1 }
  OFsaSlot: array of Boolean;               { the alias took over an import's slot }

function ObjFsaBindOf(const nm: AnsiString): Integer;
var k: Integer;
begin
  ObjFsaBindOf := 0;
  for k := 0 to CFsaBindCount - 1 do
    if CFsaBindName[k] = nm then
      if CFsaBindKind[k] > ObjFsaBindOf then ObjFsaBindOf := CFsaBindKind[k];
end;

procedure ObjPlanFsaAliases(var strSize: Integer);
var k, j, b: Integer; a, t: AnsiString;
begin
  OFsaCount := 0;
  SetLength(OFsaExtOf, ExternalCount + 1);
  for j := 0 to ExternalCount - 1 do OFsaExtOf[j] := -1;
  SetLength(OFsaImpOf, SymCount + 1);
  for j := 0 to SymCount - 1 do OFsaImpOf[j] := -1;
  if CFsaAliasCount = 0 then Exit;
  SetLength(OFsaProc, CFsaAliasCount); SetLength(OFsaSym, CFsaAliasCount);
  SetLength(OFsaBind, CFsaAliasCount); SetLength(OFsaStrOff, CFsaAliasCount);
  SetLength(OFsaSlot, CFsaAliasCount);
  for k := 0 to CFsaAliasCount - 1 do
  begin
    a := CFsaAliasName[k];
    t := CFsaAliasTarget[k];
    b := ObjFsaBindOf(a);
    { an inline asm label: gas makes it local, but here it takes over the
      import slot of the `extern` that names it, and a local symbol cannot
      sit among the globals; it is global }
    if (b = 0) and (CFsaAliasProc[k] >= 0) then b := 1;
    if b = 0 then
      ErrorNoPos('C: file-scope asm alias ' + a + ' = ' + t + ' has no .globl or .weak:'
                 + ' a local alias is not supported');
    OFsaProc[k] := -1; OFsaSym[k] := -1;
    if CFsaAliasProc[k] >= 0 then OFsaProc[k] := CFsaAliasProc[k]
    else
    for j := 0 to ProcCount - 1 do
      if (Procs[j].Name = t) and ObjProcIsDefined(j) then begin OFsaProc[k] := j; Break; end;
    if OFsaProc[k] < 0 then
      for j := 0 to SymCount - 1 do
        if (Syms[j].Name = t) and (ObjDataIsLocal(j) or ObjDataIsExport(j)) then
        begin OFsaSym[k] := j; Break; end;
    if (OFsaProc[k] < 0) and (OFsaSym[k] < 0) then
      ErrorNoPos('C: file-scope asm alias ' + a + ' = ' + t + ': ' + t
                 + ' is not defined in this translation unit');
    for j := 0 to ProcCount - 1 do
      if (Procs[j].Name = a) and ObjProcIsDefined(j) then
        ErrorNoPos('C: file-scope asm alias ' + a + ' = ' + t + ': ' + a + ' is also defined here');
    { The file also CALLS or READS the alias by name (locks.c calls
      mutex_spin_exit, vm.c reads uvm_vnodeops): that import's symbol becomes
      the definition, so its relocations bind to it and the name is in the
      symbol table once. }
    OFsaSlot[k] := False;
    for j := 0 to ExternalCount - 1 do
      if (ExternalLinkName(j) = a) and (ObjExtSym(0, j) >= 0) then begin OFsaExtOf[j] := k; OFsaSlot[k] := True; end;
    for j := 0 to SymCount - 1 do
      if (Syms[j].Name = a) and ObjDataIsImport(j) and ObjDataIsReferenced(j) then
      begin OFsaImpOf[j] := k; OFsaSlot[k] := True; end;
    if b = 2 then OFsaBind[k] := 2 else OFsaBind[k] := 1;
    if not OFsaSlot[k] then
    begin
      OFsaStrOff[k] := strSize;
      strSize := strSize + Length(a) + 1;
      Inc(OFsaCount);
    end;
  end;
end;

{$ifdef FPC}
procedure ObjWriteFsaAliasSym(var f: File; strOff, k: Integer);
{$else}
procedure ObjWriteFsaAliasSym(f: Integer; strOff, k: Integer);
{$endif}
begin
  if (OFsaProc[k] >= 0) and (CFsaAliasOff[k] <> 0) then
    { an inline asm label inside the routine: no size, as gas's }
    writeSym64(f, strOff, Byte((OFsaBind[k] shl 4) or 2),
               ObjTextShndx(Procs[OFsaProc[k]].BodyAddr),
               ObjTextRel(Procs[OFsaProc[k]].BodyAddr) + CFsaAliasOff[k], 0)
  else if OFsaProc[k] >= 0 then
    writeSym64(f, strOff, Byte((OFsaBind[k] shl 4) or 2),
               ObjTextShndx(Procs[OFsaProc[k]].BodyAddr),
               ObjTextRel(Procs[OFsaProc[k]].BodyAddr), ObjProcSize(OFsaProc[k]))
  else
    writeSym64(f, strOff, Byte((OFsaBind[k] shl 4) or 1),
               ObjDataSymShndx(OFsaSym[k]), ObjDataSymValue(OFsaSym[k]), SymAllocSize[OFsaSym[k]]);
end;

{ asm labels: a DEFINED function or global takes its label as its symbol name
  in this object (imports get it through ExternalLinkName). Renamed in place
  once, here, after every lookup by C name is done.
  feature-c-asm-labels-rename-the-symbol }
procedure ObjApplyAsmLabels;
var j: Integer; nm: AnsiString;
begin
  if CAsmLblCount = 0 then Exit;
  for j := 0 to ProcCount - 1 do
    if ObjProcIsDefined(j) then
    begin
      nm := CAsmLabelOf(Procs[j].Name);
      if nm <> '' then Procs[j].Name := nm;
    end;
  for j := 0 to SymCount - 1 do
    if (Syms[j].Kind = skGlobal) then
    begin
      nm := CAsmLabelOf(Syms[j].Name);
      if nm <> '' then Syms[j].Name := nm;
    end;
end;

procedure writeELFRelX64General(const outPath: AnsiString);
var
  i, wkI, k, e: Integer;
  slotRead: array of Boolean;
  numLocalProcs, numExportProcs, numSyms, firstGlobal, extSym0: Integer;
  numLocalData, numExportData, numImportData, impSym0, dsym: Integer;
  textOff, dataOff, symOff, strOff, relaTextOff, relaDataOff: Integer;
  shstrOff, shOff, strSize: Integer;
  relaTextCount, relaDataCount: Integer;
  initArrOff, relaInitArrOff, finiArrOff, relaFiniArrOff: Integer;
  initArrSec, finiArrSec, numSects, shstrSize: Integer;
  initArrNm, relaInitArrNm, finiArrNm, relaFiniArrNm: Integer;
  hasInitArr, hasFiniArr: Boolean;
  headDead: Boolean;
  headNm: Integer;
    nThunkSym, initThunkSym, finiThunkSym: Integer;
    thunkInitStrOff, thunkFiniStrOff, thunkNext: Integer;
    stubStrOff: array of Integer;   { a stub body's name in .strtab, -1 if none (ObjProcStubLen) }
  nSecSym, c, extraRelaOff, extraRelaCount: Integer;
  dataRelaOff, dataRelaCount, dshstr, xOff, xNm: Integer;
  machine, rAbs64: Integer;
  cdrSym: Integer; cdrAdd: Int64;   { a CDataReloc entry's symbol and addend }
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  { AN INLINE ASM WHOSE CODE WAS NEVER EMITTED: the optimiser folded away
    the arm it was in (Linux's __access_ok, `if (__builtin_constant_p(..))`
    with an asm in each arm), but its .pushsection data was laid out when
    the template was read. Its `661b - .` was never resolved, and objtool
    refused vmlinux.o (".altinstructions: can't find orig reloc"). gcc emits
    no section entry for code it dropped; here the region goes to a section
    a kernel link discards. }
  for i := 0 to AsmSecPendCount - 1 do
    if AsmSecPendData[i] >= 0 then
      for e := 0 to AsmSecGlobCount - 1 do
        if (AsmSecPendData[i] >= AsmSecGlobPos[e]) and
           (AsmSecPendData[i] < AsmSecGlobPos[e] + AsmSecGlobLen[e]) and
           (AsmSecGlobSym[e] >= 0) and (AsmSecGlobSym[e] < Length(SymSectionName)) then
          SymSectionName[AsmSecGlobSym[e]] := '.discard.pxx.deadasm';
  { A weak C DEFINITION only means something if the calls to it can be
    re-bound: a strong definition in another object must win, and in one
    .text section the call was already a resolved rel32 to this object's own
    copy (gcc: wk() -> 20 with the strong object linked, pxx: 2). Function
    sections relocate every call against the callee's symbol, so an object
    holding one is written that way. Read only by the writers, so it can be
    decided here, after the parse has seen the attribute.
    bug-c-attribute-weak-was-ignored }
  if not FunctionSections then
    for wkI := 0 to ProcCount - 1 do
      if ProcCWeakDef[wkI] and ObjProcIsDefined(wkI) then
      begin
        FunctionSections := True;
        Break;
      end;
  { ...and a section("name") global: the data cuts that carry it come with
    function sections. feature-c-section-attribute-on-x86-64-objects }
  if not FunctionSections then
    for wkI := 0 to Length(SymSectionName) - 1 do
      if SymSectionName[wkI] <> '' then
      begin
        FunctionSections := True;
        Break;
      end;
  ObjApplyAsmLabels;       { before any symbol name is measured }
  ObjNameRuntimeStatics;   { ditto }
  Obj386DropDeadImportSlots;   { -mcmodel=large's slots only dead code loads (X64LargeImportSlot) }
  CRegisterCDataImports;   { before anything counts ExternalCount }
  ObjBssPlanImportDrops;   { before any .bss offset is written out }
  ObjPlanExtLive;          { before ObjPlanHostedSymbols lays the externals out }
  { An INTERNAL assertion, not a user-facing refusal: compiler.pas only reaches
    here with TargetArch = TARGET_X86_64, and the refusal a user sees is the
    TargetHasObjectWriter one beside that dispatch. It still has to name the
    right set, because the next reader of this line takes it for a statement of
    fact -- and it was one: it said "i386 [...] ha[s] no object writer yet"
    while writeELFRel386General had existed for a day. Enumerate, do not
    assert. }
  if (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_AARCH64) then
    ErrorNoPos('--emit-obj: internal -- the general ELF64 object writer was '
        + 'reached with --target=' + TargetArchName(TargetArch)
        + ', and it serves x86-64 and aarch64 only. Targets with a writer of '
        + 'any kind: ' + EmitObjTargetList + '; each of the others reaches its '
        + 'own, not this one, so arriving here is a dispatch bug rather than a '
        + 'missing writer.');
  { The two machines this body serves. EM_X86_64 = 62, EM_AARCH64 = 183, and
    the absolute-pointer relocation .rela.data writes is R_X86_64_64 = 1 or
    R_AARCH64_ABS64 = 257. Those three numbers, plus ObjBuildTextRelocs*, are
    the ENTIRE difference between the two objects -- measured by diffing the
    two writers rather than assumed, which is why there is one body and not a
    third copy. }
  if TargetArch = TARGET_AARCH64 then
  begin
    machine := 183; rAbs64 := 257;
    { --function-sections needs R_AARCH64_CALL26 for the calls that cross a
      cut, and ObjBuildTextRelocsA64 emits none. Refusing is the whole reason
      that procedure can leave the CallFix loop out: a half-served flag here
      would produce an object that LINKS and whose cross-section calls branch
      into the wrong section. The refusal names what is missing so the next
      reader does not have to find it. }
    { --function-sections (and so --freestanding) is served:
      ObjBuildTextRelocsA64 relocates every internal bl with
      R_AARCH64_CALL26. feature-aarch64-kernel-mode-codegen }
  end
  else
  begin
    machine := 62; rAbs64 := 1;
  end;

  ObjCheckProcAddrBodies;
  ObjPlanHostedSymbols(strSize, numLocalProcs, numExportProcs,
                       numLocalData, numExportData, numImportData);

  { null + 3 section syms + local procs + local data | exported procs +
    exported data + external funcs + imported data. extSym0 moves by
    numExportData and impSym0 is new; every relocation that names a symbol
    index is built from these three. }
  { --function-sections: the init and fini thunks get LOCAL FUNC symbols of
    their own, so .rela.init_array/.rela.fini_array can name THEM with addend 0
    instead of `.text` plus a baked offset. They were the last two code
    references in the object still bound to the section symbol, and they cannot
    be left that way for per-function sections: each thunk falls INSIDE the
    range of whatever proc precedes it -- a different proc in every program --
    so a `.text + off` addend is a promise about a layout the linker is about
    to change.

    Gated, so the DEFAULT object is byte-identical: without the flag no symbol
    is added, firstGlobal does not move, and every index built from it is what
    it was. }
  nThunkSym := 0;
  if FunctionSections then
  begin
    if InitThunkOff >= 0 then Inc(nThunkSym);
    if FiniThunkOff >= 0 then Inc(nThunkSym);
  end;
  initThunkSym := -1; finiThunkSym := -1;
  thunkInitStrOff := 0; thunkFiniStrOff := 0;
  if nThunkSym > 0 then
  begin
    thunkNext := 4 + numLocalProcs + numLocalData;
    if InitThunkOff >= 0 then begin initThunkSym := thunkNext; Inc(thunkNext); end;
    if FiniThunkOff >= 0 then finiThunkSym := thunkNext;
    { The two names go at the END of .strtab, not beside their symbols. A string
      table is a blob addressed by explicit per-symbol offsets, so the order is
      free -- and appending is the only placement whose offset is knowable here,
      because ObjPlanHostedSymbols returns a TOTAL and not a running position.
      The SYMBOLS still sit between the local data and the first global, which
      is the part firstGlobal cares about. }
    if InitThunkOff >= 0 then
    begin
      thunkInitStrOff := strSize;
      strSize := strSize + Length(OBJ_INIT_THUNK_NAME) + 1;
    end;
    if FiniThunkOff >= 0 then
    begin
      thunkFiniStrOff := strSize;
      strSize := strSize + Length(OBJ_FINI_THUNK_NAME) + 1;
    end;
  end;

  { the entry stubs' bodies, LOCAL FUNC after the thunk symbols; their
    names at the end of .strtab, as the thunks' }
  SetLength(stubStrOff, ProcCount + 1);
  for i := 0 to ProcCount - 1 do
  begin
    stubStrOff[i] := -1;
    if ObjProcIsDefined(i) and (ObjProcStubLen(i) > 0) then
    begin
      stubStrOff[i] := strSize;
      strSize := strSize + Length(Procs[i].Name) + Length('.pxx_body') + 1;
      Inc(nThunkSym);
    end;
  end;

  { --function-sections: one STT_SECTION symbol per cut after the head (whose
    section symbol is the fixed symbol 1), LOCAL, after the thunk symbols. }
  ObjPropagateProcSections;
  ObjPlanCuts(4 + numLocalProcs + numLocalData + nThunkSym);
  { and the data cuts' after them -- see ObjPlanDataCuts }
  ObjPlanDataCuts(4 + numLocalProcs + numLocalData + nThunkSym + ObjCutCount - 1);
  nSecSym := ObjCutCount - 1 + ODCCount;

  firstGlobal := 4 + numLocalProcs + numLocalData + nThunkSym + nSecSym;
  extSym0 := firstGlobal + numExportProcs + numExportData;
  impSym0 := extSym0 + ObjExtLiveN;
  numSyms := impSym0 + numImportData;
  ObjPlanFsaAliases(strSize);
  numSyms := numSyms + OFsaCount;

  ObjPlanHostedProcSymIdx(numLocalProcs, numLocalData, nThunkSym + nSecSym);

  { The .rela.text construction is the one part of this writer that is about
    the ARCHITECTURE; everything else below is ELF64. Dispatch rather than
    fork the whole procedure -- a third copy of the scaffolding is what
    normalise-dont-special-case is about, and the second copy (i386) is a
    different FORMAT, which is the case that genuinely needs one. }
  ObjOffIdxOpen;
  if TargetArch = TARGET_AARCH64 then
    ObjBuildTextRelocsA64(firstGlobal, extSym0, impSym0, numExportProcs)
  else
    ObjBuildTextRelocsX64(firstGlobal, extSym0, impSym0, numExportProcs);
  { CodeRefs that cross a cut -- none without the flag }
  ObjPushCodeRefs;
  ObjReportFunctionSections;
  if FunctionSections then
    writeln(StdErr, 'function-sections: sections ', ObjCutCount,
            '  CodeRef ', CodeRefCount, '  cross-section relocated ', ObjCodeRefCross,
            '  stale ', ObjCodeRefStale);
  ObjReportImportedDataWaste;
  ObjGroupRelocs;
  relaTextCount := ObjCutRelN[0];
  extraRelaCount := ObjRelCount - relaTextCount;

  { .rela.data: data->data pointers, data->code method slots, and one
    R_X86_64_64 per external GOT slot against that extern's UND symbol, then
    the C initialisers baked into .data (CStaticDataMode). Collected, then
    grouped by data cut; an uncut object writes them in this order, as before. }
  for i := 0 to DataPtrFixCount-1 do
  begin
    ObjDRef(0, DataPtrFix[i].TargetOff, dsym, cdrAdd);
    ObjDRelPush(DataPtrFix[i].DataPos, dsym, rAbs64, cdrAdd);
  end;
  { A VMT slot is R_X86_64_64 -- an absolute address, addend 0 against the
    method's own symbol under --function-sections, where it was `.text` plus the
    body offset. }
  for i := 0 to MethodFixCount-1 do
    if ObjProcRefIsRelocatable(MethodFixups[i].ProcIdx) then
      ObjDRelPush(MethodFixups[i].DataPos,
                  ObjProcSymIdx[MethodFixups[i].ProcIdx], rAbs64, 0)
    else
      ObjDRelPush(MethodFixups[i].DataPos,
                  ObjTextSym(Procs[MethodFixups[i].ProcIdx].BodyAddr), rAbs64,
                  ObjTextRel(Procs[MethodFixups[i].ProcIdx].BodyAddr));
  { ONLY A LIVE EXTERNAL'S SLOT IS RELOCATED. Every external the parse
    reached got a slot, including ones only a header's static inline or a
    since-removed body called; gcc emits neither, so those calls never exist
    there. The slot's relocation made the object REQUIRE the symbol anyway:
    rump's librump, linked whole, wanted 18 functions no rump library defines
    (pmap_pv_remove, vm_map_lock, ...). Live = a call or load through the
    slot that survived DCE (DynCall*), or a C initialiser naming it (CDR).
    A dead slot stays zero, and its UND symbol is left unreferenced, which no
    linker resolves. bug-c-objects-require-externals-only-dead-code-called }
  { AND ONLY A SLOT SOMETHING STILL READS. On x86-64 a call no longer goes
    through the slot (ObjBuildTextRelocsX64 rewrote it to `addr32 call rel32`,
    67 E8), so a slot only called stays zero with no relocation: no function
    address in writable .data that nothing calls through (Rainyday's kernel
    write-protects nothing there, so each was a target). A load of the slot
    (`&f`) or a C initialiser naming the external keeps it. }
  SetLength(slotRead, ExternalCount + 1);
  for i := 0 to ExternalCount-1 do slotRead[i] := TargetArch <> TARGET_X86_64;
  for i := 0 to DynCallCount-1 do
    if (DynCallExtIdx[i] >= 0) and (DynCallExtIdx[i] < ExternalCount) then
      { 67 E8 / 67 E9 (rewritten slot calls and jmps) and the bare E8/E9 of
        CFsaResolveCalls slot 5 call the function directly }
      if not ((DynCallCodePos[i] >= 1) and
              ((Code[DynCallCodePos[i] - 1] = $E8) or (Code[DynCallCodePos[i] - 1] = $E9))) and
         not (ObjDynSiteIsGotLoad(i) and (ObjExtSym(extSym0, DynCallExtIdx[i]) >= 0)) then
        slotRead[DynCallExtIdx[i]] := True;
  for i := 0 to CDRCount-1 do
    if CDRKind[i] = CDR_PROC then
      for k := 0 to ExternalCount-1 do
        if ExternalProc[k] = CDRTarget[i] then slotRead[k] := True;
  for i := 0 to ExternalCount-1 do
    if (ObjExtSym(extSym0, i) >= 0) and slotRead[i] then   { live: ObjPlanExtLive }
      ObjDRelPush(ExternalGotOff[i], ObjExtSym(extSym0, i), rAbs64, 0);
  for i := 0 to CDRCount-1 do
  begin
    ObjCDataRelaSym(i, firstGlobal, numExportProcs, extSym0, impSym0, cdrSym, cdrAdd);
    if CDRPc32[i] and (machine = 62) then
      ObjDRelPush(CDRPos[i], cdrSym, 2, cdrAdd)       { R_X86_64_PC32 }
    else
      ObjDRelPush(CDRPos[i], cdrSym, rAbs64, cdrAdd);
  end;
  ObjGroupDataRelocs;
  relaDataCount := ODRHeadN;
  dataRelaCount := ODRCount - ODRHeadN;
  if PxxDbgEnabled('obj.datasections') or (FunctionSections and (ODCCount > 0) and PxxDbgEnabled('a.datamap')) then
    writeln(StdErr, 'data-sections: .data cuts ', ODCFirstBss, '  .bss cuts ',
            ODCCount - ODCFirstBss, '  .data refused ', ODCDroppedData);

  textOff := ELF_HEADER_SIZE;                    { 64, already 8-aligned }
  dataOff := AlignTo(textOff + CodeLen, 16);
  symOff  := AlignTo(dataOff + DataLen, 8);
  strOff  := symOff + numSyms * 24;
  relaTextOff := AlignTo(strOff + strSize, 8);
  relaDataOff := relaTextOff + relaTextCount * 24;

  { .init_array / .fini_array exist only when a frontend emitted the thunks --
    which today means --emit-obj on x86-64 through the C frontend, and --shared.
    See the header comment for the exact scope of "unchanged": it is narrower
    than it first reads, and the first control I ran for it was vacuous. }
  hasInitArr := InitThunkOff >= 0;
  hasFiniArr := FiniThunkOff >= 0;
  initArrSec := -1;
  finiArrSec := -1;
  numSects := 9;
  if hasInitArr then begin initArrSec := numSects; numSects := numSects + 2; end;
  if hasFiniArr then begin finiArrSec := numSects; numSects := numSects + 2; end;
  numSects := ObjNumberCuts(numSects);
  numSects := ObjNumberDataCuts(numSects);
  { ..and .symtab_shndx last, when the numbers no longer fit 16 bits }
  ObjXOn := numSects >= $FF00;
  ObjXCount := 0;
  if ObjXOn then Inc(numSects);

  { Names are appended to the 66-byte base blob only for sections that EXIST, so
    an object without initialisers is byte-for-byte the file it was before this
    feature. That property is worth four conditional sums: the first version of
    this wrote all four names unconditionally to keep the offsets constant, and
    the A/B caught it -- every object grew 58 bytes and e_shoff moved, which is a
    change to every consumer of every object for the benefit of objects that do
    not use the feature. 12 = len('.init_array')+1, 17 = len('.rela.init_array')+1. }
  { THE HEAD NOBODY CALLS. With function sections every routine is a
    section of its own; what stays in .text is the code before the first
    one, pxx's fixed runtime stubs (exit by syscall, refcount and string
    thunks). A C object that uses none of them (Linux: every one) carried
    1.2 KiB of them, and since a .text is merged with every gcc object's,
    objtool decoded them in vmlinux.o and stopped at their calls between
    each other ("unannotated intra-function call", no function symbol
    covers them). When nothing outside the head refers to it -- no
    relocation of another section names its symbol, no routine body lies
    in it, no init/fini thunk either -- it is .discard.pxx.head, allocated but
    not code, which a kernel link discards. }
  { an init/fini thunk is usually a section of its own (mm/slub.o's
    __pxx_fini_thunk); only one in the head keeps it }
  headDead := FunctionSections and (ObjCutCount > 1) and (ObjCutEnd(0) > 0) and
              ((InitThunkOff < 0) or (ObjCutOf(InitThunkOff) <> 0)) and
              ((FiniThunkOff < 0) or (ObjCutOf(FiniThunkOff) <> 0));
  if headDead then
    for i := ObjCutRelN[0] to ObjRelCount - 1 do
      if ObjRelSym[i] = ObjCutSym[0] then headDead := False;
  if headDead then
    for i := 0 to ODRCount - 1 do
      if ODRSym[i] = ObjCutSym[0] then headDead := False;
  if headDead then
    for i := 0 to ProcCount - 1 do
      if ObjProcIsDefined(i) and (ObjCutOf(Procs[i].BodyAddr) = 0) then headDead := False;
  shstrSize := 66;
  headNm := 0;
  if headDead then
  begin
    headNm := shstrSize;   { '.rela.discard.pxx.head', the section from +5 }
    shstrSize := shstrSize + 23;
  end;
  initArrNm := 0; relaInitArrNm := 0; finiArrNm := 0; relaFiniArrNm := 0;
  if hasInitArr then
  begin
    initArrNm := shstrSize; relaInitArrNm := shstrSize + 12;
    shstrSize := shstrSize + 29;
  end;
  if hasFiniArr then
  begin
    finiArrNm := shstrSize; relaFiniArrNm := shstrSize + 12;
    shstrSize := shstrSize + 29;
  end;
  { '.rela.text.<name>' per cut; its '.text.<name>' is the same string from +5 }
  for c := 1 to ObjCutCount - 1 do
  begin
    ObjCutRelaNm[c] := shstrSize;
    shstrSize := shstrSize + Length(ObjCutFull[c]) + 6;
  end;
  { '.rela.data.<name>' (+5 '.data.<name>') per .data cut, '.bss.<name>' per .bss }
  for c := 0 to ODCCount - 1 do
  begin
    ODCNm[c] := shstrSize;
    if ODCFull[c] <> '' then
    begin
      { '.rela<name>' then the section from +5, like the others; a .bss one is
        just '<name>' }
      if ODCSec[c] = 0 then shstrSize := shstrSize + Length(ODCFull[c]) + 6
      else shstrSize := shstrSize + Length(ODCFull[c]) + 1;
    end
    else if ODCRo[c] then shstrSize := shstrSize + Length(ODCName[c]) + 14
    { a kernel's cuts take gcc's plain names (ObjDCutKernelPlain) }
    else if ObjDCutKernelPlain(c) then shstrSize := shstrSize + 5
    else if ODCSec[c] = 0 then shstrSize := shstrSize + Length(ODCName[c]) + 12
    else shstrSize := shstrSize + Length(ODCName[c]) + 6;
  end;

  { Every offset here is already 8-aligned: relaDataOff is, 24 and 8 preserve
    it, so the array sections need no padding of their own. }
  initArrOff     := relaDataOff + relaDataCount * 24;
  relaInitArrOff := initArrOff;
  if hasInitArr then relaInitArrOff := initArrOff + 8;
  finiArrOff := relaInitArrOff;
  if hasInitArr then finiArrOff := relaInitArrOff + 24;
  relaFiniArrOff := finiArrOff;
  if hasFiniArr then relaFiniArrOff := finiArrOff + 8;
  extraRelaOff := relaFiniArrOff;
  if hasFiniArr then extraRelaOff := relaFiniArrOff + 24;
  dataRelaOff := extraRelaOff + extraRelaCount * 24;
  xOff := dataRelaOff + dataRelaCount * 24;
  shstrOff := xOff;
  xNm := shstrSize;
  if ObjXOn then
  begin
    shstrOff := xOff + numSyms * 4;
    shstrSize := shstrSize + 14;
  end;
  shOff := AlignTo(shstrOff + shstrSize, 8);

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF64 ehdr (64 bytes), ET_REL, EM_X86_64 or EM_AARCH64 }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,2);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 64, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,1);writeU16(f,machine);writeU32(f,1);      { ET_REL, EM_X86_64/EM_AARCH64 }
  writeU64(f,0);writeU64(f,0);writeU64(f,shOff);        { entry, phoff, shoff }
  writeU32(f,0);                                        { e_flags }
  writeU16(f,ELF_HEADER_SIZE);writeU16(f,0);writeU16(f,0);
  { shentsize, shnum, shstrndx; a count past 16 bits is in header 0's sh_size }
  writeU16(f,64);
  if ObjXOn then writeU16(f,0) else writeU16(f,numSects);
  writeU16(f,8);

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  writePad(f, dataOff - (textOff + CodeLen));
  if DataLen > 0 then Blockwrite(f,Data[0],DataLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  writePad(f, dataOff - (textOff + CodeLen));
  if DataLen > 0 then OutWrite(f, Data, 0, DataLen);
{$endif}
  writePad(f, symOff - (dataOff + DataLen));

  { .symtab; sh_info below = firstGlobal (locals first, per the ELF spec) }
  writeSym64(f, 0, 0, 0, 0, 0);
  writeSym64(f, 0, 3, 1, 0, 0);   { STT_SECTION .text }
  writeSym64(f, 0, 3, 3, 0, 0);   { STT_SECTION .data }
  writeSym64(f, 0, 3, 5, 0, 0);   { STT_SECTION .bss }
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then
      writeSym64(f, ObjProcStrOff[i], $02, ObjTextShndx(Procs[i].BodyAddr),
                 ObjTextRel(Procs[i].BodyAddr), ObjProcSymSize(i));
  { LOCAL data ($01 = LOCAL OBJECT), shndx 5 = .bss. A `static` file-scope
    variable must never become an export -- it is the control that catches a
    pass which simply exports everything. }
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then
    begin
      if SymElfTls[i] then
        writeSym64(f, ObjDataStrOff[i], $06, ObjDataSymShndx(i), ObjDataSymValue(i), SymAllocSize[i])
      else
        writeSym64(f, ObjDataStrOff[i], $01, ObjDataSymShndx(i), ObjDataSymValue(i), SymAllocSize[i]);
    end;
  { The thunk symbols, if any: LOCAL FUNC ($02) in .text, between the local
    data and the first global so firstGlobal describes them. SIZE 0 ON PURPOSE
    -- a thunk is code no proc owns and its extent is recorded nowhere, so
    stating one would be inventing it. That is a real limit for a later
    --gc-sections, which wants a size; it is none for a relocation, which wants
    an address. }
  if initThunkSym >= 0 then
    writeSym64(f, thunkInitStrOff, $02, ObjTextShndx(InitThunkOff), ObjTextRel(InitThunkOff), 0);
  if finiThunkSym >= 0 then
    writeSym64(f, thunkFiniStrOff, $02, ObjTextShndx(FiniThunkOff), ObjTextRel(FiniThunkOff), 0);
  for i := 0 to ProcCount - 1 do
    if stubStrOff[i] >= 0 then
      writeSym64(f, stubStrOff[i], $02, ObjTextShndx(Procs[i].BodyAddr),
                 ObjTextRel(Procs[i].BodyAddr) + ObjProcStubLen(i),
                 ObjProcSize(i) - ObjProcStubLen(i));
  { the cut sections' own symbols ($03 = LOCAL SECTION), in cut order }
  for c := 1 to ObjCutCount - 1 do
    writeSym64(f, 0, $03, ObjCutShndx[c], 0, 0);
  for c := 0 to ODCCount - 1 do
    writeSym64(f, 0, $03, ODCShndx[c], 0, 0);
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
      writeSym64O(f, ObjProcStrOff[i], Byte(ObjProcBind(i) or 2),
                 ObjSymVisOther(ProcCVis[i], ProcObjRuntimeCopy[i] or ObjProcIsBuiltinRtl(i)), ObjTextShndx(Procs[i].BodyAddr),
                 ObjTextRel(Procs[i].BodyAddr), ObjProcSymSize(i));
  { EXPORTED data ($11 = GLOBAL OBJECT). A tentative definition is a definition
    (C 6.9.2) and lands here with the rest -- and as a real .bss OBJECT, not
    SHN_COMMON, which is -fno-common semantics and matches gcc 10 and later. }
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then
    begin
      if ObjDataIsCommon(i) then
        writeSym64(f, ObjDataStrOff[i], $11, -14, ObjCommonAlign(i), SymAllocSize[i])
      else
        writeSym64O(f, ObjDataStrOff[i], ObjDataExportInfo(i),
                   ObjSymVisOther(SymCVis[i], SymObjRuntimeCopy[i] or ObjDataIsRuntimeStatic(i)),
                   ObjDataSymShndx(i), ObjDataSymValue(i), SymAllocSize[i]);
    end;
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) < 0 then
      { dead: no symbol (ObjPlanExtLive) }
    else if OFsaExtOf[i] >= 0 then
      ObjWriteFsaAliasSym(f, ObjExtStrOff[i], OFsaExtOf[i])
    else
      writeSym64(f, ObjExtStrOff[i], ObjExtBind(i), 0, 0, 0);  { NOTYPE UNDEF, GLOBAL or WEAK }
  { IMPORTED data ($10 = GLOBAL NOTYPE, shndx 0 = UND, value 0, size 0). The
    size lives on the DEFINITION in another TU -- `extern char b[];` carries
    none -- so emitting anything but 0 here would be inventing it. }
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
    begin
      if OFsaImpOf[i] >= 0 then ObjWriteFsaAliasSym(f, ObjDataStrOff[i], OFsaImpOf[i])
      else writeSym64(f, ObjDataStrOff[i], ObjDataImpBind(i), 0, 0, 0);
    end;
  { file-scope asm aliases, last (ObjPlanFsaAliases) }
  for i := 0 to CFsaAliasCount - 1 do
    if not OFsaSlot[i] then ObjWriteFsaAliasSym(f, OFsaStrOff[i], i);

  { .strtab, in the same order }
  writeU8(f, 0);
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then writeStrZ(f, Procs[i].Name);
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then writeStrZ(f, Syms[i].Name);
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then writeStrZ(f, Procs[i].Name);
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then writeStrZ(f, Syms[i].Name);
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) >= 0 then writeStrZ(f, ExternalLinkName(i));
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then writeStrZ(f, Syms[i].Name);
  if initThunkSym >= 0 then writeStrZ(f, OBJ_INIT_THUNK_NAME);
  if finiThunkSym >= 0 then writeStrZ(f, OBJ_FINI_THUNK_NAME);
  for i := 0 to ProcCount - 1 do
    if stubStrOff[i] >= 0 then writeStrZ(f, Procs[i].Name + '.pxx_body');
  for i := 0 to CFsaAliasCount - 1 do
    if not OFsaSlot[i] then writeStrZ(f, CFsaAliasName[i]);
  writePad(f, relaTextOff - (strOff + strSize));

  { .rela.text: the head's entries (all of them, unsplit) -- collected above }
  for i := 0 to ObjCutRelN[0] - 1 do
    writeRela64(f, ObjRelPos[i], ObjRelSym[i], ObjRelType[i], ObjRelAddn[i]);

  { .rela.data: the head's entries, collected and grouped above }
  for i := 0 to ODRHeadN - 1 do
    writeRela64(f, ODRPos[i], ODRSym[i], ODRType[i], ODRAddn[i]);

  { .init_array / .fini_array: ONE 8-byte slot each, whose VALUE is supplied by
    the relocation rather than by these bytes. The slot is written as zero
    because an ET_REL object states addresses only through relocations -- .text
    has no address yet, so "the address of the init thunk" can only be
    (section .text) + InitThunkOff, which is exactly what an R_X86_64_64 against
    the .text section symbol says. Symbol 1 is that section symbol, the same one
    the method-slot fixups above relocate against. }
  if hasInitArr then
  begin
    writeU64(f, 0);
    if initThunkSym >= 0 then writeRela64(f, 0, initThunkSym, rAbs64, 0)
    else writeRela64(f, 0, ObjTextSym(InitThunkOff), rAbs64, ObjTextRel(InitThunkOff));
  end;
  if hasFiniArr then
  begin
    writeU64(f, 0);
    if finiThunkSym >= 0 then writeRela64(f, 0, finiThunkSym, rAbs64, 0)
    else writeRela64(f, 0, ObjTextSym(FiniThunkOff), rAbs64, ObjTextRel(FiniThunkOff));
  end;

  { the cut sections' relocations, grouped, after the head's and the arrays' }
  for i := ObjCutRelN[0] to ObjRelCount - 1 do
    writeRela64(f, ObjRelPos[i], ObjRelSym[i], ObjRelType[i], ObjRelAddn[i]);
  { and the data cuts' }
  for i := ODRHeadN to ODRCount - 1 do
    writeRela64(f, ODRPos[i], ODRSym[i], ODRType[i], ODRAddn[i]);
  { .symtab_shndx: one word per symbol, as writeSym64 recorded them }
  if ObjXOn then
  begin
    if ObjXCount <> numSyms then
      ErrorNoPos('internal: .symtab_shndx has ' + AIntToStr(ObjXCount) + ' entries for ' + AIntToStr(numSyms) + ' symbols');
    for i := 0 to numSyms - 1 do writeU32(f, ObjXSec[i]);
  end;

  { .shstrtab: 66-byte base blob, plus 29 bytes per array pair that exists. }
  writeU8(f, 0);
  writeStrZ(f, '.text');            { 1 }
  writeStrZ(f, '.rela.text');       { 7 }
  writeStrZ(f, '.data');            { 18 }
  writeStrZ(f, '.rela.data');       { 24 }
  writeStrZ(f, '.bss');             { 35 }
  writeStrZ(f, '.symtab');          { 40 }
  writeStrZ(f, '.strtab');          { 48 }
  writeStrZ(f, '.shstrtab');        { 56 }
  if headDead then writeStrZ(f, '.rela.discard.pxx.head');
  if hasInitArr then
  begin
    writeStrZ(f, '.init_array');
    writeStrZ(f, '.rela.init_array');
  end;
  if hasFiniArr then
  begin
    writeStrZ(f, '.fini_array');
    writeStrZ(f, '.rela.fini_array');
  end;
  for c := 1 to ObjCutCount - 1 do writeStrZ(f, '.rela' + ObjCutFull[c]);
  for c := 0 to ODCCount - 1 do
    if ODCFull[c] <> '' then
    begin
      if ODCSec[c] = 0 then writeStrZ(f, '.rela' + ODCFull[c])
      else writeStrZ(f, ODCFull[c]);
    end
    else if ODCRo[c] then writeStrZ(f, '.rela.rodata.' + ODCName[c])
    { ObjDCutKernelPlain: a kernel built without -fdata-sections places
      only `.bss` (BSS_MAIN) there; `.bss.<name>` was an orphan, which ld put after __bss_stop, past __end_of_kernel_reserve:
      memory the page allocator then handed out. Linux's fs_bio_set (in
      block/bio.c) was overwritten by the disk read of a superblock, and
      the boot oopsed in mempool_free. Several sections of one name are
      one output section to ld. }
    else if ObjDCutKernelPlain(c) then writeStrZ(f, '.bss')
    else if ODCSec[c] = 0 then writeStrZ(f, '.rela.data.' + ODCName[c])
    else writeStrZ(f, '.bss.' + ODCName[c]);
  if ObjXOn then writeStrZ(f, '.symtab_shndx');
  writePad(f, shOff - (shstrOff + shstrSize));

  { shdrs. $40 = SHF_INFO_LINK on rela sections; 6 = ALLOC|EXEC, 3 = ALLOC|WRITE. }
  if ObjXOn then writeShdrA64(f, 0, 0, 0, 0, numSects)
  else writeShdrA64(f, 0, 0, 0, 0, 0);
  writeShdrB64(f, 0, 0, 0, 0);
  { a dead head is not allocated: nothing loads it, objtool does not decode
    it, and pxx --link takes it as one that carries nothing (an A one was
    refused: c_rename_globals_host's head under --function-sections) }
  if headDead then
    writeShdrA64(f, headNm + 5, 1, 0, textOff, ObjCutEnd(0))
  else
    writeShdrA64(f, 1, 1, 6, textOff, ObjCutEnd(0));
  writeShdrB64(f, 0, 0, ObjCutAlign(0), 0);
  if headDead then
    writeShdrA64(f, headNm, 4, $40, relaTextOff, relaTextCount*24)
  else
  writeShdrA64(f, 7, 4, $40, relaTextOff, relaTextCount*24);
  writeShdrB64(f, 6, 1, 8, 24);
  writeShdrA64(f, 18, 1, 3, dataOff, ObjDHeadEnd(0));
  writeShdrB64(f, 0, 0, ObjSecAlign(ReqDataAlign), 0);
  writeShdrA64(f, 24, 4, $40, relaDataOff, relaDataCount*24);
  writeShdrB64(f, 6, 3, 8, 24);
  writeShdrA64(f, 35, 8, 3, dataOff + DataLen, ObjDHeadEnd(1));
  writeShdrB64(f, 0, 0, ObjSecAlign(ReqBssAlign), 0);
  writeShdrA64(f, 40, 2, 0, symOff, numSyms*24);
  writeShdrB64(f, 7, firstGlobal, 8, 24);
  writeShdrA64(f, 48, 3, 0, strOff, strSize);
  writeShdrB64(f, 0, 0, 1, 0);
  writeShdrA64(f, 56, 3, 0, shstrOff, shstrSize);
  writeShdrB64(f, 0, 0, 1, 0);
  { 14 = SHT_INIT_ARRAY, 15 = SHT_FINI_ARRAY, flags 3 = ALLOC|WRITE. entsize 8
    because the linker concatenates these section-wise into one array. The rela
    sections link to .symtab (6) and INFO to the array section they patch. }
  if hasInitArr then
  begin
    writeShdrA64(f, initArrNm, 14, 3, initArrOff, 8);
    writeShdrB64(f, 0, 0, 8, 8);
    writeShdrA64(f, relaInitArrNm, 4, $40, relaInitArrOff, 24);
    writeShdrB64(f, 6, initArrSec, 8, 24);
  end;
  if hasFiniArr then
  begin
    writeShdrA64(f, finiArrNm, 15, 3, finiArrOff, 8);
    writeShdrB64(f, 0, 0, 8, 8);
    writeShdrA64(f, relaFiniArrNm, 4, $40, relaFiniArrOff, 24);
    writeShdrB64(f, 6, finiArrSec, 8, 24);
  end;
  { the cut sections: bytes in place inside the one code blob, each followed by
    its .rela.text.<name> when it has one. sh_info names the section patched. }
  for c := 1 to ObjCutCount - 1 do
  begin
    writeShdrA64(f, ObjCutRelaNm[c] + 5, 1, 6, textOff + ObjCutOff[c],
                 ObjCutEnd(c) - ObjCutOff[c]);
    writeShdrB64(f, 0, 0, ObjCutAlign(c), 0);
    if ObjCutRelN[c] > 0 then
    begin
      writeShdrA64(f, ObjCutRelaNm[c], 4, $40,
                   extraRelaOff + (ObjCutRelAt[c] - ObjCutRelN[0]) * 24, ObjCutRelN[c] * 24);
      writeShdrB64(f, 6, ObjCutShndx[c], 8, 24);
    end;
  end;
  { the data cuts, the same way: .data bytes in place inside the one data blob,
    each followed by its .rela.data.<name> when it has one; .bss is NOBITS. }
  for c := 0 to ODCCount - 1 do
    if ODCSec[c] = 0 then
    begin
      { SHF_TLS on a C `__thread` variable's .tdata.<name> }
      if Copy(ODCFull[c], 1, 6) = '.tdata' then
        writeShdrA64(f, ODCNm[c] + 5, 1, $403, dataOff + ODCOff[c], ObjDCutEnd(c) - ODCOff[c])
      else if ODCRo[c] or ObjDCutNamedConst(c) then
        writeShdrA64(f, ODCNm[c] + 5, 1, 2, dataOff + ODCOff[c], ObjDCutEnd(c) - ODCOff[c])
      else if ObjDCutAsmSecFlags(c) > 0 then
        writeShdrA64(f, ODCNm[c] + 5, 1, ObjDCutAsmSecFlags(c), dataOff + ODCOff[c], ObjDCutEnd(c) - ODCOff[c])
      else if ObjDCutNamedBss(c) then
        writeShdrA64(f, ODCNm[c] + 5, 8, 3, dataOff + ODCOff[c], ObjDCutEnd(c) - ODCOff[c])
      else
      writeShdrA64(f, ODCNm[c] + 5, 1, 3, dataOff + ODCOff[c], ObjDCutEnd(c) - ODCOff[c]);
      writeShdrB64(f, 0, 0, ObjDCutAlign(c), ObjDCutAsmSecEnt(c));
      if ODCRelN[c] > 0 then
      begin
        writeShdrA64(f, ODCNm[c], 4, $40,
                     dataRelaOff + (ODCRelAt[c] - ODRHeadN) * 24, ODCRelN[c] * 24);
        writeShdrB64(f, 6, ODCShndx[c], 8, 24);
      end;
    end
    else
    begin
      writeShdrA64(f, ODCNm[c], 8, 3, dataOff + DataLen, ObjDCutEnd(c) - ODCOff[c]);
      writeShdrB64(f, 0, 0, ObjDCutAlign(c), 0);
    end;
  if ObjXOn then
  begin
    writeShdrA64(f, xNm, 18, 0, xOff, numSyms * 4);   { SHT_SYMTAB_SHNDX of .symtab (6) }
    writeShdrB64(f, 6, 0, 4, 4);
    ObjXOn := False;
  end;

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420); { chmod 644 -- a .o is not executable }
  sysclose(f);
{$endif}
  ObjOffIdxOn := False;
  ObjExtMapActive := False;   { ObjPlanExtLive is this writer's alone }
end;


{ ===== General i386 relocatable object writer =====
  feature-a-object-output-for-i386-arm32-and-aarch64, under
  meta-a-pxx-produces-linkable-code.

  The ELF32/i386 twin of writeELFRelX64General, and it exists for a reason
  beyond symmetry: **i386 is the target that can settle the C-ABI convention.**
  x86-64 never diverged, so an x86-64 object proves the machinery and answers
  nothing; i386, arm32 and aarch64 did. A gcc -m32 caller linking one of these
  turns decide-does-a-c-function-always-use-the-c-abi from an argument into a
  measurement.

  IT SHARES THE POLICY AND NOT THE FORMAT. ObjPlanHostedSymbols decides the
  export surface for both, so the two cannot drift -- if they disagreed about
  what an object exports, the i386 link would be measuring the writer instead of
  the ABI. Everything below it is format, and the format genuinely differs.

  WHY THIS IS NOT writeELF32Rel WITH `machine := 3`. That writer serves
  freestanding ESP firmware, and two of its choices are wrong here:

    - it exports `app_main` and makes every proc LOCAL, which is the right
      surface for an IDF image and defines nothing a linker can use;
    - it relocates each external DIRECTLY at a .text literal slot, because both
      ESP backends reach an external through a literal holding its address.
      i386 does not: it emits `call dword [abs32]` through a GOT slot the
      compiler allocates in its OWN .data (RegisterExternal), exactly like
      x86-64. That needs TWO relocations -- the operand against .data with the
      slot offset as addend, and the slot itself against the extern -- and a
      writer that emits only the first produces an object that links cleanly and
      jumps to zero.

  RELOCATION FORM: SHT_REL, not SHT_RELA, and every type is R_386_32 (1). The
  i386 psABI has no addend field; gcc, clang and tcc all emit `.rel.text` for
  -m32. So each addend is patched into Code[]/Data[] BEFORE the sections are
  written -- the backend left zeros at every one of these sites, so patching
  them is a fill, not an overwrite.

  Absolute, therefore `-no-pie`, for the same reason as x86-64 and one more
  besides: on i386 even a PIE build of ordinary C uses a GOT, and none of our
  operands are PC-relative.

  File layout (written sequentially; the self-hosted writer cannot seek):
  ehdr, .text, .data, .symtab, .strtab, .rel.text, .rel.data, .shstrtab,
  section headers. Sections (9): 0 null, 1 .text, 2 .rel.text, 3 .data,
  4 .rel.data, 5 .bss, 6 .symtab, 7 .strtab, 8 .shstrtab. }

function M16Abs16At(pos: Integer): Boolean;
begin
  Result := (pos >= 0) and (pos < Length(M16Abs16)) and M16Abs16[pos];
end;

procedure Patch386Abs(pos: Integer; v: Int64);
{ an absolute field's addend: four bytes, or the two of an -m16 disp16 }
begin
  if M16Abs16At(pos) then
  begin
    Code[pos] := Byte(v and $FF); Code[pos + 1] := Byte((v shr 8) and $FF);
  end
  else Patch32(pos, v);
end;

function Rel386Type(pcRel: Boolean): Integer; forward;

function Rel386TypeAt(pos: Integer; pcRel: Boolean): Integer;
{ R_386_16 (20) for an -m16 disp16, else Rel386Type }
begin
  if (not pcRel) and M16Abs16At(pos) then Result := 20 else Result := Rel386Type(pcRel);
end;

function Rel386Type(pcRel: Boolean): Integer;
{ R_386_PC32 (2) or R_386_32 (1). The whole difference between an object that
  takes `-Wl,-z,text` and one that forces a writable .text, in one place so the
  four fixup arrays cannot disagree. }
begin
  if pcRel then Rel386Type := 2 else Rel386Type := 1;
end;

function ObjGotLocalName(extIdx: Integer): AnsiString;
{ The name of the LOCAL symbol that marks external extIdx's GOT slot in .data.
  arm32 only -- see ObjGotStrOff in defs.inc for why the slot needs a symbol of
  its own at all.

  THE PREFIX IS NOT COSMETIC. A leading `$` would be, and would be wrong: on ARM
  `$a`, `$d` and `$t` are MAPPING SYMBOLS that mark ARM code, data and Thumb
  code, and a disassembler and a linker both read them. Observed 2026-09-22 in
  clang's own output for a hand-written .s -- it emits `$a` at 0 and `$d` at the
  first `.word`. A name in that namespace is the one shape here that a tool
  would interpret rather than ignore. `.pxxgot.` cannot collide with a C or
  Pascal identifier either, since neither can contain a dot. }
begin
  ObjGotLocalName := '.pxxgot.' + ExternalLinkName(extIdx);
end;

{ named data sections on i386: see Obj386NsCollect }
var
  Obj386NsSym, Obj386NsOff, Obj386NsLen, Obj386NsNameOff, Obj386NsFileOff: array of Integer;
  Obj386NsCount, Obj386NsSym0: Integer;
  { a named section's own relocations: the .rel.data entries whose site lies
    in its bytes, copied into `.rel<name>` at the offset within the section
    (the .data twin keeps its entries). -1 = none for that section. }
  Obj386NsRelCnt, Obj386NsRelFileOff, Obj386NsRelNameOff, Obj386NsRelSec: array of Integer;
  Obj386NsShndx0: Integer;   { the first named section's header index }

{ k when a .data offset lies in named section k's bytes, else -1 }
function Obj386NsFor(off: Integer): Integer;
var k: Integer;
begin
  Result := -1;
  for k := 0 to Obj386NsCount - 1 do
    if (off >= Obj386NsOff[k]) and (off < Obj386NsOff[k] + Obj386NsLen[k]) then
    begin
      Result := k;
      Exit;
    end;
end;

procedure ObjBuildTextRelocs386(firstGlobal, impSym0, numExportProcs: Integer);
{ Everything that goes into .rel.text for an i386 object, lifted out of
  writeELFRel386General UNCHANGED so the arm32 sibling below it could be added
  without a third copy of the ELF32 scaffolding -- the same split, for the same
  reason, that ObjBuildTextRelocsX64/A64 made in the ELF64 writer.

  It buffers through ObjRelPush rather than writing entries as it goes, which
  is the one behavioural change: push order is write order, so the file is
  unchanged, and the caller can now take relTextCount from ObjRelCount instead
  of recomputing the sum. That matters because arm32 emits TWO entries per
  external call and one arithmetic statement of the count would have been
  wrong for it while looking right.

  The control for the lift is byte-identity: the i386 objects this produces
  must be the files they were before it. }
var i, dsym, n, p, gAdd: Integer; gImp: Boolean; expIdx: array of Integer;
begin
  for i := 0 to FixCount-1 do
    if Obj386NsFor(Fixups[i].DataOff) >= 0 then
      ObjRelPush(Fixups[i].CodePos, Obj386NsSym0 + Obj386NsFor(Fixups[i].DataOff), Rel386TypeAt(Fixups[i].CodePos, FixupPCRel[i]), 0)
    else
      ObjRelPush(Fixups[i].CodePos, 2, Rel386TypeAt(Fixups[i].CodePos, FixupPCRel[i]), 0);
  for i := 0 to GlobFixCount-1 do
  begin
    { An IMPORTED global relocates against its OWN symbol here too. REL (not
      RELA) carries no addend field, so the addend already sits in the code
      word: the patch loop writes it, and for an import that must be 0 rather
      than this object's private .bss offset -- the linker supplies the address.
      Getting only one of the two right is the silent-wrong-read bug again. }
    dsym := ObjGlobFixDataSym(i, gAdd, gImp);
    if dsym >= 0 then
    begin
      if gImp then dsym := impSym0 + ObjDataImportOrdinal(dsym)
      else dsym := firstGlobal + numExportProcs + ObjDataExportOrdinal(dsym);
    end;
    if dsym >= 0 then
      ObjRelPush(GlobFix[i].CodePos, dsym, Rel386TypeAt(GlobFix[i].CodePos, GlobFixPCRel[i]), 0)
    else if SymOffIsData(GlobFix[i].BSSoff) and (Obj386NsFor(SymOffDataPart(GlobFix[i].BSSoff)) >= 0) then
      ObjRelPush(GlobFix[i].CodePos, Obj386NsSym0 + Obj386NsFor(SymOffDataPart(GlobFix[i].BSSoff)),
                 Rel386TypeAt(GlobFix[i].CodePos, GlobFixPCRel[i]), 0)
    else if SymOffIsData(GlobFix[i].BSSoff) then
      ObjRelPush(GlobFix[i].CodePos, 2, Rel386TypeAt(GlobFix[i].CodePos, GlobFixPCRel[i]), 0)
    else
      ObjRelPush(GlobFix[i].CodePos, 3, Rel386TypeAt(GlobFix[i].CodePos, GlobFixPCRel[i]), 0);
  end;
  { `call dword [abs32]`: the operand names OUR GOT slot in .data, not the
    callee. The slot's own relocation is in .rel.data. }
  for i := 0 to DynCallCount-1 do
    if DynCallDirect[i] then
    begin
      { a direct call: PC32 against the external's own symbol. extSym0 is
        where the externals start, just below the imports. }
      if ObjExtMapActive then dsym := impSym0 - ObjExtLiveN else dsym := impSym0 - ExternalCount;
      dsym := ObjExtSym(dsym, DynCallExtIdx[i]);
      if dsym < 0 then ErrorNoPos('internal: i386 object: a direct call to an external with no symbol');
      ObjRelPush(DynCallCodePos[i], dsym, 2, 0);
    end
    else
      ObjRelPush(DynCallCodePos[i], 2, Rel386Type(DynCallPCRel[i]), 0);
  for i := 0 to ProcAddrFixCount-1 do
    ObjRelPush(ProcAddrFix[i].CodePos, 1, Rel386Type(ProcAddrPCRel[i]), 0);
  { A CALL TO A WEAK DEFINITION goes through the callee's symbol, so a strong
    definition in another object replaces it at link time. This object has
    one .text, so every other call is a resolved rel32 to its own copy, and so
    was this one: c_weak_a.o + c_weak_b.o printed 2 where gcc and the x86-64
    objects print 20. On x86-64 the same thing comes from --function-sections
    (ObjCallFixIsRelocatable), which this writer does not have. R_386_PC32 is
    REL, so the addend lives in the code word: -4, the rel32 bias. The symbol
    is the callee's GLOBAL row, numbered as the table below emits them.
    bug-c-a-strong-definition-does-not-replace-a-weak-one-in-an-i386-object }
  SetLength(expIdx, ProcCount);
  n := 0;
  for i := 0 to ProcCount-1 do
  begin
    expIdx[i] := -1;
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
    begin
      expIdx[i] := firstGlobal + n;
      Inc(n);
    end;
  end;
  for i := 0 to CallFixCount-1 do
  begin
    p := CallFix[i].ProcIdx;
    if (p >= 0) and (p < ProcCount) and ProcCWeakDef[p] and (expIdx[p] >= 0) and
       ((CallFixTarget[i] < 0) or (CallFixTarget[i] = Procs[p].BodyAddr)) then
    begin
      Patch32(CallFix[i].CodePos, -4);
      ObjRelPush(CallFix[i].CodePos, expIdx[p], 2, 0);   { R_386_PC32 }
    end;
  end;
end;

procedure ObjBuildTextRelocsArm32(firstGlobal, gotSym0, impSym0,
                                  numExportProcs: Integer);
{ The arm32 twin. Same four sources, and the shapes were taken from the
  EMITTERS rather than from the psABI, because that is what the aarch64 work
  found the hard way -- grepping ir_codegen_arm32.inc for the fixup arrays
  returns one hit in 4000 lines and reads as "this backend records no
  relocations", when in fact it reaches three of the four through the shared
  emitters in emit.inc.

    EmitDataRef     4-byte literal   ABS32 (2)  vs .data + DataOff
    EmitGlobRef     4-byte literal   ABS32 (2)  vs .data/.bss + offset
    DynCall         movw+movt        MOVW_ABS_NC (43) / MOVT_ABS (44)
    ProcAddrFix     4-byte literal   ABS32 (2)  vs .text

  So arm32 is i386's SHAPE with aarch64's external call: three inline literal
  pools (`ldr r0,[pc]` / `b .+8` / the word) and one instruction-field pair.

  EVERY NUMBER HERE WAS OBSERVED, NOT READ (2026-09-22), and the reason is the
  aarch64 MOVW bug: that writer and its own harness held the same wrong type
  numbers, taken from the same document, so every comparison between them was
  green. clang assembles arm32 on this box even with no arm toolchain, so each
  row below came off an object it produced:

    R_ARM_MOVW_ABS_NC = 0x2b = 43   R_ARM_MOVT_ABS = 0x2c = 44
    R_ARM_ABS32       = 2

  ABS32 IS 2 AND NOT 1, and 1 is the answer three independent analogies give:
  R_386_32, R_RISCV_32 and R_AARCH64_ABS64 are all 1 on their own targets, and
  an inference that is right three times out of three is not a careless guess
  -- it is a well-founded one, which is exactly what makes it dangerous. On ARM
  1 is R_ARM_PC24, a real relocation, so the wrong number does not refuse; it
  asks the linker to write a branch displacement into a data word.

  THE ADDEND IS 0 ON EVERY ROW, AND THAT IS A DESIGN AND NOT A CONVENIENCE.
  SHT_REL keeps the addend in the field being relocated, and for MOVW/MOVT that
  field is the instruction's SPLIT 16-bit immediate -- imm4 at bits 19:16, imm12
  at bits 11:0 -- which is SIGNED 16-BIT. Measured: clang accepts
  `movw r0, #:lower16:sym+32767` and refuses +65535 with "Relocation Not In
  Range", and both entries of a pair carry the same FULL addend (A=8 encodes as
  imm12=8 in the movw AND in the movt). The aarch64 design -- relocate against
  the .data section symbol, put ExternalGotOff in the addend -- therefore cannot
  be copied here: .data in the self-hosted compiler is 607044 bytes with the GOT
  slots at 72% and 99% of it. gotSym0 is what removes that ceiling instead of
  raising it: a LOCAL symbol placed at each slot, so the offset lives in a
  32-bit st_value and the addend is 0. Observed to work in clang's own output --
  a local at .data+0x40 relocated by a movw/movt pair with a zero field.

  This is the failure mode the ticket's own evidence is about: a writer built
  the other way would pass every object test in this repo, because every probe
  here has a .data small enough to fit under 32767, and fail on the first real
  program. The probe's SIZE is the population parameter, and nothing states it. }
var i, dsym: Integer;
begin
  { The three literal-pool sites have no PC-relative form on this target:
    FixupPCRel and GlobFixPCRel are set only by the i386 rewrites (each guarded
    by `if TargetArch <> TARGET_I386 then Exit`) and by the x86-64 lea form.
    REFUSING is cheaper than a branch that cannot be taken, and it is the guard
    that fires if one of those shared rewrites ever grows an arm reaching here
    -- at which point the addend would silently need a PC term. }
  for i := 0 to FixCount-1 do
  begin
    if FixupPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative data fixup on arm32, '
          + 'which no emitter on this target produces; the shared EmitDataRef '
          + 'rewrites are i386 and x86-64 only, so arriving here means one of '
          + 'them has grown an arm that fires for this target');
    ObjRelPush(Fixups[i].CodePos, 2, 2, 0);
  end;
  for i := 0 to GlobFixCount-1 do
  begin
    if GlobFixPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative global fixup on arm32, '
          + 'which EmitGlobRef produces only for i386 and x86-64');
    dsym := ObjDataSymIndexForOff(GlobFix[i].BSSoff);
    if dsym >= 0 then dsym := impSym0 + ObjDataImportOrdinal(dsym)
    else
    begin
      dsym := ObjDataExportSymForOff(GlobFix[i].BSSoff);
      if dsym >= 0 then
        dsym := firstGlobal + numExportProcs + ObjDataExportOrdinal(dsym);
    end;
    if dsym >= 0 then
      ObjRelPush(GlobFix[i].CodePos, dsym, 2, 0)
    else if SymOffIsData(GlobFix[i].BSSoff) then
      ObjRelPush(GlobFix[i].CodePos, 2, 2, 0)
    else
      ObjRelPush(GlobFix[i].CodePos, 3, 2, 0);
  end;
  { The external call. DynCallCodePos is the movw; the movt is four bytes on.
    TWO RELOCATIONS FOR ONE SITE, the only place in this writer where that
    happens: MOVW_ABS_NC writes bits [15:0] of S+A into the split immediate and
    MOVT_ABS writes bits [31:16] of the SAME S+A into the identical field of the
    next instruction. Get one right and the other wrong and the link still
    succeeds; the program then calls a plausible address in the wrong 64 KiB.
    Both name the slot's own local symbol, never the callee -- the slot's ABS32
    against the extern's UND symbol is in .rel.data. }
  for i := 0 to DynCallCount-1 do
  begin
    if DynCallPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative external call on arm32; '
          + 'this target reaches an external through a movw/movt pair, which '
          + 'has no PC-relative form here');
    ObjRelPush(DynCallCodePos[i],
               gotSym0 + DynCallExtIdx[i], 43, 0);
    ObjRelPush(DynCallCodePos[i] + 4,
               gotSym0 + DynCallExtIdx[i], 44, 0);
  end;
  { @proc: a 4-byte literal, absolute against .text, with the body offset
    patched into the word as the addend -- the i386 sibling's shape exactly. }
  for i := 0 to ProcAddrFixCount-1 do
  begin
    if ProcAddrPCRel[i] then
      ErrorNoPos('--emit-obj: internal -- a PC-relative @proc fixup on arm32');
    ObjRelPush(ProcAddrFix[i].CodePos, 1, 2, 0);
  end;
end;

{ CDataReloc entry i in an i386 object: the symbol its R_386_32 names, and the
  value the 4-byte slot must hold, since SHT_REL has no addend field. The
  same choices as the code references in ObjBuildTextRelocs386: an import or
  an export by its own symbol (value = the addend alone), other data by
  section (2 .data, 3 .bss) plus its offset, a defined function by .text (1)
  plus its body, an undefined one by its UND symbol.
  feature-c-i386-objects-bake-c-initialisers }
procedure Obj386CDataRel(i, firstGlobal, numExportProcs, extSym0, impSym0: Integer;
                         var sym: Integer; var value: Int64);
var p, k, e: Integer;
begin
  value := CDRAddend[i];
  p := CDRTarget[i];
  case CDRKind[i] of
    CDR_DATA:
      begin
        sym := 2;
        value := value + p;
      end;
    CDR_PROC:
      if ObjProcIsDefined(p) then
      begin
        sym := 1;
        value := value + Procs[p].BodyAddr;
      end
      else
      begin
        sym := -1;
        for k := 0 to ExternalCount - 1 do
          if ExternalProc[k] = p then sym := ObjExtSym(extSym0, k);
        if sym < 0 then
          ErrorNoPos('internal: a C initialiser names ' + Procs[p].Name +
                     ', which has neither a body nor an import (CRegisterCDataImports)');
      end;
  else
    begin
      e := ObjDataExportSymForOff(Syms[p].Offset);
      if ObjDataIsImport(p) then
        sym := impSym0 + ObjDataImportOrdinal(p)
      else if e >= 0 then
        sym := firstGlobal + numExportProcs + ObjDataExportOrdinal(e)
      else if SymOffIsData(Syms[p].Offset) then
      begin
        sym := 2;
        value := value + SymOffDataPart(Syms[p].Offset);
      end
      else
      begin
        sym := 3;
        value := value + ObjBssRemap(Syms[p].Offset);
      end;
    end;
  end;
end;

{ NAMED DATA SECTIONS on i386: `__attribute__((section("name")))` on a C
  global. The i386 writer had no such sections, so the global silently stayed
  in .data. GRUB i386-pc's `GRUB_MOD_LICENSE` is
  `static const char grub_module_license[] __attribute__((section
  (".module_license"), used))`, and grub-module-verifier refused every module
  ("incompatible license"). Only the shape nothing in this object refers to
  is emitted: a copy of the bytes in its own SHF_ALLOC section, with a twin
  left in .data, as the ESP path keeps one. A named global that code or data
  here DOES refer to would need its references relocated against the new
  section, so it is refused rather than half done.
  feature-c-section-attribute-on-i386-objects
  CODE REFERENCES (Fixups, GlobFix) are relocated: each named section has
  a local STT_SECTION symbol (Obj386NsSym0 + k, after the local data
  symbols), a reference into its range names that symbol, and the in-place
  addend is the offset within the section. Linux's 16-bit setup keeps its
  video card drivers in `.videocards` and writes their fields from code
  (video-vga.c, video-vesa.c, video-bios.c). The .data twin stays, now
  unread. A named global that is EXPORTED, or that data holds the address
  of, is still refused: its symbol and its data relocations would still
  name the twin. }
{ the tables and Obj386NsFor are declared before ObjBuildTextRelocs386, which reads them }

procedure Obj386NsCollect;
var i, k, o, n: Integer;
  function NsInRange(pos: Integer): Boolean;
  begin
    NsInRange := (pos >= o) and (pos < o + n);
  end;
  procedure Refuse(const why: AnsiString);
  begin
    ErrorNoPos('C global ' + Syms[i].Name + ' in section "' + SymSectionName[i] + '": '
      + why + ' -- on i386 a named data section holds only data nothing in this'
      + ' object refers to so far (feature-c-section-attribute-on-i386-objects)');
  end;
begin
  Obj386NsCount := 0;
  for i := 0 to SymCount - 1 do
    if (i < Length(SymSectionName)) and (SymSectionName[i] <> '') and (SymAllocSize[i] > 0) then
    begin
      if not SymOffIsData(Syms[i].Offset) then
        Refuse('it has no initialiser (a .bss-like named section is not supported)');
      o := SymOffDataPart(Syms[i].Offset);
      n := SymAllocSize[i];
      for k := 0 to FixCount - 1 do
        if NsInRange(Fixups[k].DataOff) and (ObjDataExportSymForOff(Syms[i].Offset) >= 0) then
          Refuse('code refers to it and it is exported');
      for k := 0 to GlobFixCount - 1 do
        if SymOffIsData(GlobFix[k].BSSoff) and NsInRange(SymOffDataPart(GlobFix[k].BSSoff)) and
           ((ObjDataExportSymForOff(Syms[i].Offset) >= 0) or ObjDataRelocIsSymbolic(GlobFix[k].BSSoff)) then
          Refuse('code refers to it and it is exported');
      for k := 0 to DataPtrFixCount - 1 do
        if NsInRange(DataPtrFix[k].TargetOff) then
          Refuse('it is the target of an address');
      for k := 0 to CDRCount - 1 do
        if ((CDRKind[k] = CDR_SYM) and (CDRTarget[k] = i))
           or ((CDRKind[k] = CDR_DATA) and NsInRange(CDRTarget[k])) then
          Refuse('it is the target of an address');
      for k := 0 to ExternalCount - 1 do
        if NsInRange(ExternalGotOff[k]) then Refuse('it holds a GOT slot');
      if Obj386NsCount >= Length(Obj386NsSym) then
      begin
        SetLength(Obj386NsSym, Obj386NsCount + 8); SetLength(Obj386NsOff, Obj386NsCount + 8);
        SetLength(Obj386NsLen, Obj386NsCount + 8); SetLength(Obj386NsNameOff, Obj386NsCount + 8);
        SetLength(Obj386NsFileOff, Obj386NsCount + 8);
        SetLength(Obj386NsRelCnt, Obj386NsCount + 8); SetLength(Obj386NsRelFileOff, Obj386NsCount + 8);
        SetLength(Obj386NsRelNameOff, Obj386NsCount + 8); SetLength(Obj386NsRelSec, Obj386NsCount + 8);
      end;
      Obj386NsSym[Obj386NsCount] := i;
      Obj386NsOff[Obj386NsCount] := o;
      Obj386NsLen[Obj386NsCount] := n;
      Obj386NsRelCnt[Obj386NsCount] := 0;
      for k := 0 to DataPtrFixCount - 1 do
        if NsInRange(DataPtrFix[k].DataPos) then Inc(Obj386NsRelCnt[Obj386NsCount]);
      for k := 0 to MethodFixCount - 1 do
        if NsInRange(MethodFixups[k].DataPos) then Inc(Obj386NsRelCnt[Obj386NsCount]);
      for k := 0 to CDRCount - 1 do
        if NsInRange(CDRPos[k]) then Inc(Obj386NsRelCnt[Obj386NsCount]);
      Obj386NsRelSec[Obj386NsCount] := -1;
      Inc(Obj386NsCount);
    end;
end;

{ An i386 object carries no string literal nothing refers to. InternStr writes
  every literal into Data[] when it is parsed, so the runtime's error and
  Variant messages (1.5 KB) rode in every C object whether or not the code
  that prints them survived the DCE; GRUB i386-pc's 28 kernel objects have a
  hard size limit. The ESP twin is ObjRoDropDeadStrings; this writer has no
  .rodata split, so the dead bytes are cut out of Data[] itself, before the
  writer reads any table, and every table holding a data offset is moved.

  Live is any reference into a literal's bytes, read from the tables this
  writer turns into relocations or symbols: Fixups, GlobFix, DataPtrFix (both
  ends), DataRelFix (both ends), MethodFixups, CDR, the GOT slots and every
  data symbol. A reference outside those tables would need a relocation this
  writer does not emit, so it cannot exist in a working object.

  ALIGNMENT: a run of dead bytes is cut by a multiple of 16 only (its tail
  stays as padding), so every later offset keeps its residue mod 16. Not with
  -g: the DWARF tables hold data offsets too.
  feature-i386-objects-drop-unreferenced-class-slots }
{ An imported variable's private slot (I386ImportSlotForOff) whose loading
  code the DCE dropped: its R_386_32 would name an import only dead code
  read, and an import nothing else defines would then fail the link. Its
  CDR row goes; the 4 bytes stay as dead padding.
  bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it }
procedure Obj386DropDeadImportSlots;
var i, k, n: Integer;
    isSlot, loaded: Boolean;
begin
  if X386ImpSlotCount = 0 then Exit;
  n := 0;
  for i := 0 to CDRCount - 1 do
  begin
    isSlot := False;
    if CDRKind[i] = CDR_SYM then
      for k := 0 to X386ImpSlotCount - 1 do
        if X386ImpSlotPos[k] = CDRPos[i] then isSlot := True;
    loaded := not isSlot;
    if isSlot then
      for k := 0 to FixCount - 1 do
        if Fixups[k].DataOff = CDRPos[i] then loaded := True;
    if loaded then
    begin
      CDRPos[n] := CDRPos[i];
      CDRKind[n] := CDRKind[i];
      CDRTarget[n] := CDRTarget[i];
      CDRAddend[n] := CDRAddend[i];
      CDRPc32[n] := CDRPc32[i];
      Inc(n);
    end;
  end;
  CDRCount := n;
end;

function ObjGotSlotDead(k: Integer): Boolean;
begin
  Result := (k >= 0) and (k < Length(ObjGotDead)) and ObjGotDead[k];
end;

procedure Obj386DropDeadLiterals;
var dead, hit, named, cbyte, alignOnly, slotRead: array of Boolean;
    newOff: array of Integer;
    i, k, a, e, x, shift, runS, cut: Integer;

  procedure MarkRef(o: Integer);
  begin
    if (o >= 0) and (o < DataLen) then hit[o] := True;
  end;
  procedure MarkDeadRange(s, t: Integer);
  var y: Integer; live: Boolean;
  begin
    if (s < 0) or (t > DataLen) or (t <= s) then Exit;
    live := False;
    for y := s to t - 1 do if hit[y] then live := True;
    if not live then
      for y := s to t - 1 do dead[y] := True;
  end;
  function LitDropMap(o: Integer): Integer;
  begin
    if (o < 0) or (o > DataLen) then begin Result := o; Exit; end;
    Result := newOff[o];
  end;

begin
  SetLength(ObjGotDead, ExternalCount + 1);
  for i := 0 to ExternalCount do ObjGotDead[i] := False;
  if DebugInfo or (DataLen <= 0) or (StrCount + CStrCount = 0) then Exit;
  SetLength(hit, DataLen + 1);
  SetLength(dead, DataLen + 1);
  for i := 0 to DataLen do begin hit[i] := False; dead[i] := False; end;
  for i := 0 to FixCount - 1 do MarkRef(Fixups[i].DataOff);
  for i := 0 to GlobFixCount - 1 do
    if SymOffIsData(GlobFix[i].BSSoff) then MarkRef(SymOffDataPart(GlobFix[i].BSSoff));
  for i := 0 to DataPtrFixCount - 1 do
  begin
    MarkRef(DataPtrFix[i].TargetOff);
    MarkRef(DataPtrFix[i].DataPos);
  end;
  for i := 0 to DataRelFixCount - 1 do
  begin
    MarkRef(DataRelFixPos[i]);
    MarkRef(DataRelFixTarget[i]);
  end;
  for i := 0 to MethodFixCount - 1 do MarkRef(MethodFixups[i].DataPos);
  for i := 0 to CDRCount - 1 do
  begin
    MarkRef(CDRPos[i]);
    if CDRKind[i] = CDR_DATA then MarkRef(CDRTarget[i]);
  end;
  { a GOT slot is read only by the calls and loads through it; a direct
    call (DynCallDirect) names the external's symbol instead }
  SetLength(slotRead, ExternalCount + 1);
  for i := 0 to ExternalCount do slotRead[i] := False;
  for i := 0 to DynCallCount - 1 do
    if (not DynCallDirect[i]) and (DynCallExtIdx[i] >= 0) and (DynCallExtIdx[i] < ExternalCount) then
      slotRead[DynCallExtIdx[i]] := True;
  for i := 0 to ExternalCount - 1 do
    if slotRead[i] then MarkRef(ExternalGotOff[i]);
  for i := 0 to SymCount - 1 do
    if SymOffIsData(Syms[i].Offset) then
    begin
      a := SymOffDataPart(Syms[i].Offset);
      for x := a to a + SymAllocSize[i] - 1 do MarkRef(x);
      MarkRef(a);
    end;

  for i := 0 to StrCount - 1 do
    MarkDeadRange(Strs[i].EntryStart, Strs[i].EntryEnd);
  for i := 0 to CStrCount - 1 do
    MarkDeadRange(CStrOff[i], CStrOff[i] + Length(CStrText[i]) + 1);
  { the UNNAMED stretches -- the runtime's fixed block and slots, the
    padding between items -- no data symbol or literal owns: a whole run
    between two named items with no reference anywhere in it is dead as a
    literal is. An unnamed item never straddles a named one, so a reference
    into it lands inside its own run. 150 to 200 bytes of every object. }
  SetLength(named, DataLen + 1);
  for i := 0 to DataLen do named[i] := False;
  for i := 0 to SymCount - 1 do
    if SymOffIsData(Syms[i].Offset) then
    begin
      a := SymOffDataPart(Syms[i].Offset);
      for x := a to a + SymAllocSize[i] - 1 do
        if (x >= 0) and (x < DataLen) then named[x] := True;
      if (a >= 0) and (a < DataLen) then named[a] := True;
    end;
  for i := 0 to StrCount - 1 do
    if Strs[i].EntryStart >= 0 then
      for x := Strs[i].EntryStart to Strs[i].EntryEnd - 1 do
        if (x >= 0) and (x < DataLen) then named[x] := True;
  for i := 0 to CStrCount - 1 do
    for x := CStrOff[i] to CStrOff[i] + Length(CStrText[i]) do
      if (x >= 0) and (x < DataLen) then named[x] := True;
  x := 0;
  while x < DataLen do
  begin
    if named[x] then begin Inc(x); Continue; end;
    e := x;
    while (e < DataLen) and (not named[e]) do Inc(e);
    MarkDeadRange(x, e);
    x := e;
  end;

  for i := 0 to ExternalCount - 1 do
    if (ExternalGotOff[i] >= 0) and (ExternalGotOff[i] < DataLen) then
      ObjGotDead[i] := dead[ExternalGotOff[i]];
  { alignOnly[o]: every live byte from o on is a C string's (byte-aligned),
    so a dead run before o may go whole -- nothing after it has a residue to
    keep. A C object's literals mostly follow its initialised data. }
  SetLength(cbyte, DataLen + 1);
  for i := 0 to DataLen do cbyte[i] := False;
  for i := 0 to CStrCount - 1 do
    if (Length(CStrText[i]) = 0) or (CStrText[i][Length(CStrText[i])] <> #0) then   { a wide one is 4-aligned }
      for x := CStrOff[i] to CStrOff[i] + Length(CStrText[i]) do
        if (x >= 0) and (x < DataLen) then cbyte[x] := True;
  SetLength(alignOnly, DataLen + 1);
  alignOnly[DataLen] := True;
  for i := DataLen - 1 downto 0 do
    alignOnly[i] := alignOnly[i + 1] and (dead[i] or cbyte[i]);
  { new offsets: each maximal dead run loses (len div 16) * 16 bytes from its
    start (all of it when only C strings follow); the bytes kept of it are
    dead padding nobody addresses }
  SetLength(newOff, DataLen + 1);
  shift := 0; i := 0;
  while i < DataLen do
  begin
    if not dead[i] then
    begin
      newOff[i] := i - shift;
      if shift > 0 then Data[i - shift] := Data[i];
      Inc(i);
      Continue;
    end;
    runS := i;
    while (i < DataLen) and dead[i] do Inc(i);
    if alignOnly[i] then cut := i - runS
    else cut := ((i - runS) div 16) * 16;
    for k := runS to i - 1 do
    begin
      if k - runS < cut then newOff[k] := runS - shift   { unaddressed: any value }
      else
      begin
        newOff[k] := k - shift - cut;
        Data[k - shift - cut] := Data[k];
      end;
    end;
    shift := shift + cut;
  end;
  newOff[DataLen] := DataLen - shift;
  if shift = 0 then Exit;

  for i := 0 to FixCount - 1 do Fixups[i].DataOff := LitDropMap(Fixups[i].DataOff);
  for i := 0 to GlobFixCount - 1 do
    if SymOffIsData(GlobFix[i].BSSoff) then
      GlobFix[i].BSSoff := DATA_SYM_BIAS + LitDropMap(SymOffDataPart(GlobFix[i].BSSoff));
  for i := 0 to DataPtrFixCount - 1 do
  begin
    DataPtrFix[i].TargetOff := LitDropMap(DataPtrFix[i].TargetOff);
    DataPtrFix[i].DataPos := LitDropMap(DataPtrFix[i].DataPos);
  end;
  for i := 0 to DataRelFixCount - 1 do
  begin
    DataRelFixPos[i] := LitDropMap(DataRelFixPos[i]);
    DataRelFixTarget[i] := LitDropMap(DataRelFixTarget[i]);
    PatchDataI32(DataRelFixPos[i], DataRelFixTarget[i] - DataRelFixPos[i]);
  end;
  for i := 0 to MethodFixCount - 1 do MethodFixups[i].DataPos := LitDropMap(MethodFixups[i].DataPos);
  for i := 0 to CDRCount - 1 do
  begin
    CDRPos[i] := LitDropMap(CDRPos[i]);
    if CDRKind[i] = CDR_DATA then CDRTarget[i] := LitDropMap(CDRTarget[i]);
  end;
  for i := 0 to ExternalCount - 1 do ExternalGotOff[i] := LitDropMap(ExternalGotOff[i]);
  for i := 0 to SymCount - 1 do
    if SymOffIsData(Syms[i].Offset) then
      Syms[i].Offset := DATA_SYM_BIAS + LitDropMap(SymOffDataPart(Syms[i].Offset));
  for i := 0 to StrCount - 1 do
    if Strs[i].EntryStart >= 0 then
    begin
      Strs[i].Offset := LitDropMap(Strs[i].Offset);
      Strs[i].EntryStart := LitDropMap(Strs[i].EntryStart);
      Strs[i].EntryEnd := LitDropMap(Strs[i].EntryEnd);
    end;
  for i := 0 to CStrCount - 1 do CStrOff[i] := LitDropMap(CStrOff[i]);
  DataLen := DataLen - shift;
end;

procedure writeELFRel386General(const outPath: AnsiString);
var
  cdrSym: Integer; cdrVal: Int64;
  i, j, gAdd: Integer; gImp: Boolean;
  numLocalProcs, numExportProcs, numSyms, firstGlobal, extSym0: Integer;
  numLocalData, numExportData, numImportData, impSym0, dsym: Integer;
  textOff, dataOff, symOff, strOff, relTextOff, relDataOff: Integer;
  shstrOff, shOff, strSize: Integer;
  relTextCount, relDataCount: Integer;
  initArrOff, relInitArrOff, finiArrOff, relFiniArrOff: Integer;
  initArrSec, finiArrSec, numSects, shstrSize: Integer;
  initArrNm, relInitArrNm, finiArrNm, relFiniArrNm: Integer;
  machine, eflags, textAlign, rAbs32, gotSymCount, gotSym0: Integer;
  nSym, nStr: Integer;
  isArm: Boolean;
  hasInitArr, hasFiniArr: Boolean;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  { arm32 SHARES THIS WRITER because it shares the FORMAT -- ELF32, SHT_REL,
    the same nine-section layout, the same 8-byte .data GOT slots. Only the
    machine, the relocation type numbers, the external-call site's shape and
    one extra group of local symbols differ, and those are the locals below
    plus ObjBuildTextRelocsArm32. i386 stays here rather than being forked for
    the same reason x86-64 and aarch64 share writeELFRelX64General: a second
    copy of the scaffolding is a second place for the symbol-index arithmetic
    to drift, and that arithmetic is what decides whether a relocation names
    the symbol it meant to. }
  isArm := TargetArch = TARGET_ARM32;
  if (TargetArch <> TARGET_I386) and (not isArm) then
    ErrorNoPos('--emit-obj: the general ELF32 object writer serves i386 and '
        + 'arm32 only');

  ObjCheckProcAddrBodies;
  ObjApplyAsmLabels;
  CRegisterCDataImports;   { before anything counts ExternalCount, as the x86-64 writer }
  ObjNameRuntimeStatics;   { before ObjPlanHostedSymbols measures names }
  { i386 names only the LIVE externals, as x86-64 does (ObjPlanExtLive).
    GRUB i386-pc: kern/corecmd.o named grub_putcode and
    grub_unicode_get_comb_type, which only static inlines in term.h call.
    The kernel link stopped on them as undefined. arm32 too: its GOT-slot
    locals stay indexed by the external's own number (gotSym0 + k, every
    external keeps its slot), and only the UND names go through ObjExtSym.
    bug-c-an-unreferenced-external-stays-in-the-symbol-table-as-undefined }
  ObjExtMapActive := False;
  ObjPlanExtLive;
  { .bss without the imports' slots, as x86-64 (ObjBssPlanImportDrops): a
    C global only ever declared `extern` had a dead slot in every object
    that saw the header. GRUB i386-pc: grub_disk_cache_table[1021] from
    disk.h, 24.5 KB in each kernel object, 350 KB of kernel .bss against
    gcc's 30 KB and over what a BIOS core may occupy. arm32 shares this
    writer and keeps its layout (holes 0: ObjBssRemap is the identity).
    bug-c-extern-declarations-get-bss-in-every-object }
  if not isArm then Obj386DropDeadImportSlots;
  if not isArm then Obj386DropDeadLiterals;
  if isArm then ObjBssHoleCount := 0 else ObjBssPlanImportDrops;
  ObjPlanHostedSymbols(strSize, numLocalProcs, numExportProcs,
                       numLocalData, numExportData, numImportData);
  { __attribute__((alias)) and file-scope asm aliases, as the x86-64 writer
    emits them (ObjPlanFsaAliases): a GLOBAL or WEAK symbol at the target,
    after every other symbol. i386 dropped them silently: GRUB i386-pc's
    `grub_err_printf __attribute__ ((alias("grub_printf")))` in kern/misc.c
    was missing, and the kernel link stopped on it. An alias that the same
    object also imports (x86-64 lets the import's slot become the
    definition) is refused here rather than half done. }
  ObjPlanFsaAliases(strSize);
  for i := 0 to CFsaAliasCount - 1 do
    if OFsaSlot[i] then
      ErrorNoPos('C: alias ' + CFsaAliasName[i] + ' = ' + CFsaAliasTarget[i]
        + ': this object also uses ' + CFsaAliasName[i] + ' by name, which the'
        + ' 32-bit object writers do not support yet');

  { ONE LOCAL SYMBOL PER EXTERNAL, arm32 only -- see ObjGotLocalName and
    ObjBuildTextRelocsArm32 for why the GOT slot needs a symbol rather than an
    addend. Their names continue the string table ObjPlanHostedSymbols just
    laid out, so they are written LAST in .strtab; their SYMBOLS sit in the
    middle of .symtab, with the other locals, and st_name is an offset so the
    two orders need not agree. }
  gotSymCount := 0;
  if isArm then Obj386NsCount := 0 else Obj386NsCollect;
  Obj386NsSym0 := 4 + numLocalProcs + numLocalData;   { one STT_SECTION local per named section }
  gotSym0 := 4 + numLocalProcs + numLocalData + Obj386NsCount;
  if isArm then
  begin
    gotSymCount := ExternalCount;
    for i := 0 to ExternalCount-1 do
    begin
      ObjGotStrOff[i] := strSize;
      strSize := strSize + Length(ObjGotLocalName(i)) + 1;
    end;
  end;

  { null + 3 section syms + local procs + local data + GOT slot locals |
    exported procs + exported data + external funcs + imported data. extSym0
    moves by numExportData and impSym0 is new; every relocation that names a
    symbol index is built from these three.

    ELF REQUIRES EVERY LOCAL BEFORE EVERY GLOBAL, with sh_info naming the first
    non-local -- so inserting a group of locals shifts EVERY global's index and
    must move sh_info by the same amount. Off by a constant does not refuse: it
    points each relocation at a neighbouring symbol and links. That is safe by
    construction here only because firstGlobal is the single expression all
    three of the others are derived from, and ObjAssertSymbolOrder below checks
    the result rather than trusting the derivation. }
  firstGlobal := gotSym0 + gotSymCount;
  extSym0 := firstGlobal + numExportProcs + numExportData;
  if ObjExtMapActive then impSym0 := extSym0 + ObjExtLiveN
  else impSym0 := extSym0 + ExternalCount;
  numSyms := impSym0 + numImportData + OFsaCount;

  { .rel.text is BUILT before the file offsets are computed, and relTextCount
    comes from the buffer rather than from a sum. arm32 emits two entries per
    external call, so a sum written for i386 would be short by DynCallCount and
    every section after .rel.text would land at the wrong offset -- an object
    that is structurally wrong in a way no relocation assertion looks at. }
  ObjRelCount := 0;
  ObjOffIdxOpen;
  if isArm then
    ObjBuildTextRelocsArm32(firstGlobal, gotSym0, impSym0, numExportProcs)
  else
    ObjBuildTextRelocs386(firstGlobal, impSym0, numExportProcs);
  relTextCount := ObjRelCount;
  relDataCount := DataPtrFixCount + MethodFixCount + CDRCount;
  for i := 0 to ExternalCount-1 do
    if (ObjExtSym(0, i) >= 0) and not ObjGotSlotDead(i) then Inc(relDataCount);

  { EM_386 = 3 with no flags; EM_ARM = 40 with EF_ARM_EABI_VER5 = $05000000.
    Observed off clang's own arm32 object on 2026-09-22 ("Version5 EABI"), not
    read: an e_flags of 0 declares EABI version 0 and ld refuses to combine it
    with anything a modern toolchain produced.
    R_386_32 = 1, R_ARM_ABS32 = 2 -- see ObjBuildTextRelocsArm32 on why 1 is
    the plausible wrong answer here and what it would do.
    .text alignment: 16 is an x86 cache-line habit; ARM instructions are 4-byte
    and 4 is what clang emits. }
  machine := 3; eflags := 0; rAbs32 := 1; textAlign := 16;
  if isArm then
  begin
    machine := 40; eflags := $05000000; rAbs32 := 2; textAlign := 4;
  end;

  { SHT_REL addends, written into the bytes the relocation covers. Every site
    below holds zero from the backend, so this fills rather than overwrites --
    and the values are the SAME ones the ELF64 writer passes as explicit
    r_addend, which is the property to preserve if either side is ever
    changed. }
  { A PC-RELATIVE site needs a DIFFERENT addend from the absolute one beside it,
    and it is not a constant. The linker stores S + A - P; the instruction wants
    (S + symOffset) - anchorAddr, where anchorAddr is the address the body's
    `call/pop` pushed. P is the field's own address, so

        A = symOffset + (fieldPos - anchorPos)

    and the backend recorded (fieldPos - anchorPos) per site as *PicDelta when it
    rewrote the operand. It is per-SITE, not per-body: two references from the
    same body sit at different distances past the one anchor. PicDelta is 0 on
    every absolute site, so the two arms below could be one expression -- they
    are kept apart because reading `+ PicDelta` on a row typed R_386_32 would
    suggest the addend has a PC term there, and it must not. }
  for i := 0 to FixCount-1 do
  begin
    j := 0;   { a named section's reference counts from that section's start }
    if Obj386NsFor(Fixups[i].DataOff) >= 0 then j := Obj386NsOff[Obj386NsFor(Fixups[i].DataOff)];
    if FixupPCRel[i] then
      Patch32(Fixups[i].CodePos, Fixups[i].DataOff - j + FixupPicDelta[i])
    else
      Patch386Abs(Fixups[i].CodePos, Fixups[i].DataOff - j);
  end;
  for i := 0 to GlobFixCount-1 do
  begin
    { REL carries no addend field, so the in-place code word IS the addend. For
      an IMPORT it must be 0 (plus the PC-relative correction), never this
      object's own .bss offset -- writing the offset here while naming the
      import's symbol in .rel.text would resolve to the definition PLUS a
      private offset, which is a wrong address that still links.
      The x86-64 twin puts the same 0 in the RELA addend field. }
    if ObjGlobFixDataSym(i, gAdd, gImp) >= 0 then
    begin
      { the addend: 0 at the symbol's start, the distance for an address
        inside it (GlobFixBase) }
      if GlobFixPCRel[i] then
        Patch32(GlobFix[i].CodePos, gAdd + GlobFixPicDelta[i])
      else
        Patch386Abs(GlobFix[i].CodePos, gAdd);
    end
    else if SymOffIsData(GlobFix[i].BSSoff) then
    begin
      j := 0;
      if Obj386NsFor(SymOffDataPart(GlobFix[i].BSSoff)) >= 0 then
        j := Obj386NsOff[Obj386NsFor(SymOffDataPart(GlobFix[i].BSSoff))];
      if GlobFixPCRel[i] then
        Patch32(GlobFix[i].CodePos, SymOffDataPart(GlobFix[i].BSSoff) - j + GlobFixPicDelta[i])
      else
        Patch386Abs(GlobFix[i].CodePos, SymOffDataPart(GlobFix[i].BSSoff) - j);
    end
    else
    begin
      if GlobFixPCRel[i] then
        Patch32(GlobFix[i].CodePos, ObjBssRemap(GlobFix[i].BSSoff) + GlobFixPicDelta[i])
      else
        Patch386Abs(GlobFix[i].CodePos, ObjBssRemap(GlobFix[i].BSSoff));
    end;
  end;
  { NOT ON arm32, DELIBERATELY. There the site is a movw/movt pair whose addend
    field is the instruction's split 16-bit immediate, and the design puts the
    slot offset in a local symbol's st_value with the addend 0 -- so the right
    thing to write here is the zero the emitter already left. Patch32 would
    write the offset as a flat 32-bit word straight over both halves of the
    movw's encoding, destroying the instruction. }
  if not isArm then
    for i := 0 to DynCallCount-1 do
      if DynCallDirect[i] then
        Patch32(DynCallCodePos[i], -4)             { S + A - P, A = -4: the rel32 bias }
      else if DynCallPCRel[i] then
        Patch32(DynCallCodePos[i], ExternalGotOff[DynCallExtIdx[i]] + DynCallPicDelta[i])
      else
        Patch32(DynCallCodePos[i], ExternalGotOff[DynCallExtIdx[i]]);
  for i := 0 to ProcAddrFixCount-1 do
    if ProcAddrPCRel[i] then
      Patch32(ProcAddrFix[i].CodePos, Procs[ProcAddrFix[i].ProcIdx].BodyAddr + ProcAddrPicDelta[i])
    else
      Patch32(ProcAddrFix[i].CodePos, Procs[ProcAddrFix[i].ProcIdx].BodyAddr);
  { The compiler's .data slots are 8 bytes wide (the layout is shared with the 64-bit
    targets); R_386_32 covers the low dword and the high dword stays zero,
    which is what a 32-bit pointer read of the slot sees. }
  for i := 0 to DataPtrFixCount-1 do
    PatchDataPtr(DataPtrFix[i].DataPos, DataPtrFix[i].TargetOff);
  for i := 0 to MethodFixCount-1 do
    PatchDataU64(MethodFixups[i].DataPos, Procs[MethodFixups[i].ProcIdx].BodyAddr);
  for i := 0 to ExternalCount-1 do
    if not ObjGotSlotDead(i) then PatchDataU64(ExternalGotOff[i], 0);
  { baked C initialiser addresses (CStaticDataMode): the 4-byte slot holds
    the addend, as every REL site here does }
  for i := 0 to CDRCount-1 do
  begin
    Obj386CDataRel(i, firstGlobal, numExportProcs, extSym0, impSym0, cdrSym, cdrVal);
    Data[CDRPos[i]] := Byte(cdrVal and $FF);
    Data[CDRPos[i] + 1] := Byte((cdrVal shr 8) and $FF);
    Data[CDRPos[i] + 2] := Byte((cdrVal shr 16) and $FF);
    Data[CDRPos[i] + 3] := Byte((cdrVal shr 24) and $FF);
  end;

  textOff := ELF32_HEADER_SIZE;                  { 52, already 4-aligned }
  dataOff := AlignTo(textOff + CodeLen, 8);
  symOff  := AlignTo(dataOff + DataLen, 4);
  strOff  := symOff + numSyms * 16;
  relTextOff := AlignTo(strOff + strSize, 4);
  relDataOff := relTextOff + relTextCount * 8;

  { .init_array / .fini_array, the i386 twin of the x86-64 writer's. Same shape,
    three differences that are all the psABI and none of them cosmetic: entries
    are 4 bytes not 8, the relocation is R_386_32 (1) against the .text section
    symbol, and SHT_REL carries NO addend field -- so the thunk offset is written
    into the section BYTES and the relocation only says "add .text here".
    bug-a-an-i386-emit-obj-object-still-never-runs-its-initialisers }
  hasInitArr := InitThunkOff >= 0;
  hasFiniArr := FiniThunkOff >= 0;
  initArrSec := -1;
  finiArrSec := -1;
  numSects := 9;
  if hasInitArr then begin initArrSec := numSects; numSects := numSects + 2; end;
  if hasFiniArr then begin finiArrSec := numSects; numSects := numSects + 2; end;
  Obj386NsShndx0 := numSects;
  numSects := numSects + Obj386NsCount;   { Obj386NsCollect ran before the symbol bases }
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then
    begin
      Obj386NsRelSec[i] := numSects;
      Inc(numSects);
    end;

  { Names appended only for sections that exist, so an object without a thunk is
    byte-identical to what this writer produced before. 12 = len('.init_array')+1,
    16 = len('.rel.init_array')+1 -- REL, not RELA: one byte shorter than the
    x86-64 twin's, which is exactly the kind of constant that gets copied. }
  shstrSize := 64;
  initArrNm := 0; relInitArrNm := 0; finiArrNm := 0; relFiniArrNm := 0;
  if hasInitArr then
  begin
    initArrNm := shstrSize; relInitArrNm := shstrSize + 12;
    shstrSize := shstrSize + 28;
  end;
  if hasFiniArr then
  begin
    finiArrNm := shstrSize; relFiniArrNm := shstrSize + 12;
    shstrSize := shstrSize + 28;
  end;
  for i := 0 to Obj386NsCount - 1 do
  begin
    Obj386NsNameOff[i] := shstrSize;
    shstrSize := shstrSize + Length(SymSectionName[Obj386NsSym[i]]) + 1;
  end;
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then
    begin
      Obj386NsRelNameOff[i] := shstrSize;
      shstrSize := shstrSize + 4 + Length(SymSectionName[Obj386NsSym[i]]) + 1;   { .rel<name> }
    end;

  initArrOff    := relDataOff + relDataCount * 8;
  relInitArrOff := initArrOff;
  if hasInitArr then relInitArrOff := initArrOff + 4;
  finiArrOff := relInitArrOff;
  if hasInitArr then finiArrOff := relInitArrOff + 8;
  relFiniArrOff := finiArrOff;
  if hasFiniArr then relFiniArrOff := finiArrOff + 4;
  shstrOff := relFiniArrOff;
  if hasFiniArr then shstrOff := relFiniArrOff + 8;
  for i := 0 to Obj386NsCount - 1 do   { the named sections' bytes, their relocations, then .shstrtab }
  begin
    Obj386NsFileOff[i] := shstrOff;
    shstrOff := shstrOff + Obj386NsLen[i];
  end;
  j := shstrOff;
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then
    begin
      if shstrOff = j then shstrOff := AlignTo(shstrOff, 4);
      Obj386NsRelFileOff[i] := shstrOff;
      shstrOff := shstrOff + Obj386NsRelCnt[i] * 8;
    end;
  shOff := AlignTo(shstrOff + shstrSize, 4);

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF32 ehdr (52 bytes), ET_REL, EM_386 }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,1);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 32, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,1);writeU16(f,machine);writeU32(f,1);      { ET_REL, EM_386/EM_ARM }
  writeU32(f,0);writeU32(f,0);writeU32(f,shOff);        { entry, phoff, shoff }
  writeU32(f,eflags);                                   { e_flags }
  writeU16(f,ELF32_HEADER_SIZE);writeU16(f,0);writeU16(f,0);
  writeU16(f,40);writeU16(f,numSects);writeU16(f,8); { shentsize, shnum, shstrndx }

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
  writePad(f, dataOff - (textOff + CodeLen));
  if DataLen > 0 then Blockwrite(f,Data[0],DataLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
  writePad(f, dataOff - (textOff + CodeLen));
  if DataLen > 0 then OutWrite(f, Data, 0, DataLen);
{$endif}
  writePad(f, symOff - (dataOff + DataLen));

  { .symtab; sh_info below = firstGlobal (locals first, per the ELF spec) }
  writeSym32(f, 0, 0, 0, 0, 0);
  writeSym32(f, 0, 0, 0, 3, 1);   { STT_SECTION .text }
  writeSym32(f, 0, 0, 0, 3, 3);   { STT_SECTION .data }
  writeSym32(f, 0, 0, 0, 3, 5);   { STT_SECTION .bss }
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then
      writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, ObjProcSize(i), $02, 1);
  { The data groups, in the same order and by the same predicates as the x86-64
    writer -- the policy is shared, so these six loops are the FORMAT half of
    one decision taken in ObjPlanHostedSymbols. If only one writer emitted them
    the counts that writer returns would no longer describe the table it wrote,
    which is exactly the truncated object this loop was added to fix. }
  { a variable CPlaceGlobalInData moved to .data (a weak definition's baked
    initialiser) carries a TAGGED offset: its value is the .data part and its
    section is .data (3), not .bss (5) -- written raw it was a .bss symbol at
    0x200006c8 and the program segfaulted. bug-c-a-strong-definition-does-not-replace-a-weak-one-in-an-i386-object }
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then
      if SymOffIsData(Syms[i].Offset) then
        writeSym32(f, ObjDataStrOff[i], SymOffDataPart(Syms[i].Offset), SymAllocSize[i], $01, 3)
      else
        writeSym32(f, ObjDataStrOff[i], ObjBssRemap(Syms[i].Offset), SymAllocSize[i], $01, 5);
  { The arm32 GOT-slot locals, LAST in the local half and therefore immediately
    before firstGlobal. $01 = STB_LOCAL | STT_OBJECT; shndx 3 is .data; the
    slot is 8 bytes wide because the .data layout is shared with the 64-bit
    targets, even though a 32-bit pointer read only reaches the low word. The
    loop runs zero times on i386, so that object is unchanged byte for byte. }
  { the named sections' STT_SECTION locals (Obj386NsSym0); their sections
    are the last Obj386NsCount headers }
  for i := 0 to Obj386NsCount - 1 do
    writeSym32(f, 0, 0, 0, 3, Obj386NsShndx0 + i);
  for i := 0 to gotSymCount-1 do
    writeSym32(f, ObjGotStrOff[i], ExternalGotOff[i], 8, $01, 3);
  { THE LOCAL/GLOBAL BOUNDARY, COUNTED RATHER THAN DERIVED. sh_info below is
    written as firstGlobal, and firstGlobal is an ARITHMETIC statement of where
    this point falls; this is the only line that observes where it ACTUALLY
    falls. The two agree by construction today, which is exactly why the check
    is worth having: adding a group of locals means editing both the sum and
    the emission order, and if only one is edited nothing refuses -- ELF simply
    has every global index shifted by N, and each relocation then names a
    NEIGHBOURING symbol and links. A wrong answer that is structurally valid is
    the failure mode this whole ticket is about. }
  nSym := 4 + numLocalProcs + numLocalData + Obj386NsCount + gotSymCount;   { + the named sections' STT_SECTION locals }
  if nSym <> firstGlobal then
    ErrorNoPos('--emit-obj: internal -- the ELF32 symbol table emitted ' +
        AIntToStr(nSym) + ' local symbols but sh_info says ' +
        AIntToStr(firstGlobal) + '. Every STB_LOCAL must precede every global '
        + 'and sh_info must be the index of the first non-local; a mismatch '
        + 'shifts every global index and the object still links, naming a '
        + 'neighbouring symbol at each relocation');
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
      writeSym32(f, ObjProcStrOff[i], Procs[i].BodyAddr, ObjProcSize(i), Byte(ObjProcBind(i) or 2), 1);
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then
      if SymOffIsData(Syms[i].Offset) then
        writeSym32(f, ObjDataStrOff[i], SymOffDataPart(Syms[i].Offset), SymAllocSize[i], ObjDataExportInfo(i), 3)
      else
        writeSym32(f, ObjDataStrOff[i], ObjBssRemap(Syms[i].Offset), SymAllocSize[i], ObjDataExportInfo(i), 5);
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) >= 0 then   { live (ObjPlanExtLive) }
      writeSym32(f, ObjExtStrOff[i], 0, 0, ObjExtBind(i), 0);  { NOTYPE UNDEF, GLOBAL or WEAK }
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
      writeSym32(f, ObjDataStrOff[i], 0, 0, ObjDataImpBind(i), 0);
  for i := 0 to CFsaAliasCount - 1 do   { aliases last (ObjPlanFsaAliases) }
    if OFsaProc[i] >= 0 then
      writeSym32(f, OFsaStrOff[i], Procs[OFsaProc[i]].BodyAddr, ObjProcSize(OFsaProc[i]),
                 Byte((OFsaBind[i] shl 4) or 2), 1)
    else if SymOffIsData(Syms[OFsaSym[i]].Offset) then
      writeSym32(f, OFsaStrOff[i], SymOffDataPart(Syms[OFsaSym[i]].Offset),
                 SymAllocSize[OFsaSym[i]], Byte((OFsaBind[i] shl 4) or 1), 3)
    else
      writeSym32(f, OFsaStrOff[i], ObjBssRemap(Syms[OFsaSym[i]].Offset),
                 SymAllocSize[OFsaSym[i]], Byte((OFsaBind[i] shl 4) or 1), 5);

  { .strtab, in the same order }
  writeU8(f, 0);
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then writeStrZ(f, Procs[i].Name);
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then writeStrZ(f, Syms[i].Name);
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then writeStrZ(f, Procs[i].Name);
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then writeStrZ(f, Syms[i].Name);
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) >= 0 then writeStrZ(f, ExternalLinkName(i));
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then writeStrZ(f, Syms[i].Name);
  for i := 0 to CFsaAliasCount - 1 do writeStrZ(f, CFsaAliasName[i]);
  { The GOT-slot names continue the table, which is where their offsets were
    assigned. Their SYMBOLS are in the middle of .symtab and their NAMES are at
    the end of .strtab, and that is fine: st_name is an offset, not an order. }
  for i := 0 to gotSymCount-1 do writeStrZ(f, ObjGotLocalName(i));
  { .strtab's REAL length against the one ObjPlanHostedSymbols budgeted. Every
    st_name written above is an offset into this table, so a group added to the
    emission loops and not to the plan (or the reverse) silently renames every
    symbol after it -- and a symbol table full of valid-looking wrong names is
    a linkable object. The pad below is the only other thing that would notice,
    and it notices by going negative, which writePad treats as zero. }
  nStr := 1;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and (not ObjProcIsExported(i)) then
      nStr := nStr + Length(Procs[i].Name) + 1;
  for i := 0 to SymCount-1 do
    if ObjDataIsLocal(i) then nStr := nStr + Length(Syms[i].Name) + 1;
  for i := 0 to ProcCount-1 do
    if ObjProcIsDefined(i) and ObjProcIsExported(i) then
      nStr := nStr + Length(Procs[i].Name) + 1;
  for i := 0 to SymCount-1 do
    if ObjDataIsExport(i) then nStr := nStr + Length(Syms[i].Name) + 1;
  for i := 0 to ExternalCount-1 do
    if ObjExtSym(0, i) >= 0 then
      nStr := nStr + Length(ExternalLinkName(i)) + 1;
  for i := 0 to SymCount-1 do
    if ObjDataIsImport(i) and ObjDataIsReferenced(i) then
      nStr := nStr + Length(Syms[i].Name) + 1;
  for i := 0 to CFsaAliasCount - 1 do
    nStr := nStr + Length(CFsaAliasName[i]) + 1;
  for i := 0 to gotSymCount-1 do
    nStr := nStr + Length(ObjGotLocalName(i)) + 1;
  if nStr <> strSize then
    ErrorNoPos('--emit-obj: internal -- the ELF32 .strtab is ' + AIntToStr(nStr) +
        ' bytes and ' + AIntToStr(strSize) + ' were budgeted; every st_name '
        + 'after the divergence names the wrong string');
  writePad(f, relTextOff - (strOff + strSize));

  { .rel.text, flushed from the buffer ObjBuildTextRelocs386/Arm32 filled.

    TWO i386 types: R_386_32 = 1 (absolute) and R_386_PC32 = 2 (relative to the
    PC-anchored base in esi). A site is relative exactly when the emitter marked
    it so, which is the SAME flag pair x86-64 already uses for its rip form --
    reused rather than duplicated, because a second parallel notion of "this
    fixup is relative" is how the two x86-64 arms came to disagree once already.

    This reads False for every i386 site until the addressing conversion sets
    it, so landing it is inert.
    bug-a-an-i386-object-from-the-c-frontend-carries-text-relocations

    FOUR ARRAYS, ONE QUESTION. Each of Fixups/GlobFix/DynCall/ProcAddrFix carries
    its own PCRel flag, so the relocation TYPE is chosen in four places; Rel386Type
    is the one place that answers it for i386, and the arm32 builder refuses all
    four rather than growing a fifth. The arm added second is the one that stays
    wrong, and there were already four (frankA, 2026-09-01). }
  for i := 0 to relTextCount-1 do
    writeRel32(f, Integer(ObjRelPos[i]), ObjRelSym[i], ObjRelType[i]);

  { .rel.data: data->data pointers, data->code method slots, and one entry per
    external GOT slot against that extern's UND symbol. }
  for i := 0 to DataPtrFixCount-1 do
    writeRel32(f, DataPtrFix[i].DataPos, 2, rAbs32);
  for i := 0 to MethodFixCount-1 do
    writeRel32(f, MethodFixups[i].DataPos, 1, rAbs32);
  for i := 0 to ExternalCount-1 do
    if (ObjExtSym(extSym0, i) >= 0) and not ObjGotSlotDead(i) then
      writeRel32(f, ExternalGotOff[i], ObjExtSym(extSym0, i), rAbs32);
  for i := 0 to CDRCount-1 do
  begin
    Obj386CDataRel(i, firstGlobal, numExportProcs, extSym0, impSym0, cdrSym, cdrVal);
    writeRel32(f, CDRPos[i], cdrSym, rAbs32);
  end;

  { .init_array / .fini_array contents. Unlike the x86-64 twin, the slot is NOT
    zero: SHT_REL has no addend field, so the thunk's code offset lives in these
    four bytes and the relocation supplies only the .text base. Writing zero
    here -- the x86-64 habit -- yields a null pointer the C runtime calls. }
  if hasInitArr then
  begin
    writeU32(f, InitThunkOff);
    writeRel32(f, 0, 1, rAbs32);     { absolute vs the .text section symbol }
  end;
  if hasFiniArr then
  begin
    writeU32(f, FiniThunkOff);
    writeRel32(f, 0, 1, rAbs32);
  end;

  { the named sections' bytes (Obj386NsCollect), then .shstrtab }
  for i := 0 to Obj386NsCount - 1 do
    for j := 0 to Obj386NsLen[i] - 1 do
      writeU8(f, Data[Obj386NsOff[i] + j]);
  { .rel<name>: the same entries .rel.data has for these bytes, counted from
    the section's start. The addends are already in the copied bytes. }
  dsym := 0;
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then
    begin
      if dsym = 0 then
      begin
        dsym := 1;
        j := Obj386NsFileOff[Obj386NsCount - 1] + Obj386NsLen[Obj386NsCount - 1];
        writePad(f, Obj386NsRelFileOff[i] - j);
      end;
      for j := 0 to DataPtrFixCount-1 do
        if Obj386NsFor(DataPtrFix[j].DataPos) = i then
          writeRel32(f, DataPtrFix[j].DataPos - Obj386NsOff[i], 2, rAbs32);
      for j := 0 to MethodFixCount-1 do
        if Obj386NsFor(MethodFixups[j].DataPos) = i then
          writeRel32(f, MethodFixups[j].DataPos - Obj386NsOff[i], 1, rAbs32);
      for j := 0 to CDRCount-1 do
        if Obj386NsFor(CDRPos[j]) = i then
        begin
          Obj386CDataRel(j, firstGlobal, numExportProcs, extSym0, impSym0, cdrSym, cdrVal);
          writeRel32(f, CDRPos[j] - Obj386NsOff[i], cdrSym, rAbs32);
        end;
    end;

  { .shstrtab: 64-byte base blob, plus 28 bytes per array pair that exists. }
  writeU8(f, 0);
  writeStrZ(f, '.text');        { 1 }
  writeStrZ(f, '.rel.text');    { 7 }
  writeStrZ(f, '.data');        { 17 }
  writeStrZ(f, '.rel.data');    { 23 }
  writeStrZ(f, '.bss');         { 33 }
  writeStrZ(f, '.symtab');      { 38 }
  writeStrZ(f, '.strtab');      { 46 }
  writeStrZ(f, '.shstrtab');    { 54 }
  if hasInitArr then
  begin
    writeStrZ(f, '.init_array');
    writeStrZ(f, '.rel.init_array');
  end;
  if hasFiniArr then
  begin
    writeStrZ(f, '.fini_array');
    writeStrZ(f, '.rel.fini_array');
  end;
  for i := 0 to Obj386NsCount - 1 do writeStrZ(f, SymSectionName[Obj386NsSym[i]]);
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then writeStrZ(f, '.rel' + SymSectionName[Obj386NsSym[i]]);
  writePad(f, shOff - (shstrOff + shstrSize));

  { shdrs. SHT_REL = 9, entsize 8. $40 = SHF_INFO_LINK; 6 = ALLOC|EXEC,
    3 = ALLOC|WRITE, 8 = SHT_NOBITS for .bss. }
  writeShdrA(f, 0, 0, 0, 0, 0);
  writeShdrB(f, 0, 0, 0, 0);
  writeShdrA(f, 1, 1, 6, textOff, CodeLen);
  writeShdrB(f, 0, 0, textAlign, 0);
  writeShdrA(f, 7, 9, $40, relTextOff, relTextCount*8);
  writeShdrB(f, 6, 1, 4, 8);
  writeShdrA(f, 17, 1, 3, dataOff, DataLen);
  writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 23, 9, $40, relDataOff, relDataCount*8);
  writeShdrB(f, 6, 3, 4, 8);
  writeShdrA(f, 33, 8, 3, dataOff + DataLen, BSSSize - ObjBssDropTotal);
  writeShdrB(f, 0, 0, 8, 0);
  writeShdrA(f, 38, 2, 0, symOff, numSyms*16);
  writeShdrB(f, 7, firstGlobal, 4, 16);
  writeShdrA(f, 46, 3, 0, strOff, strSize);
  writeShdrB(f, 0, 0, 1, 0);
  writeShdrA(f, 54, 3, 0, shstrOff, shstrSize);
  writeShdrB(f, 0, 0, 1, 0);
  { 14 = SHT_INIT_ARRAY, 15 = SHT_FINI_ARRAY, flags 3 = ALLOC|WRITE, entsize 4.
    The rel sections link to .symtab (6) and INFO to the array they patch. }
  if hasInitArr then
  begin
    writeShdrA(f, initArrNm, 14, 3, initArrOff, 4);
    writeShdrB(f, 0, 0, 4, 4);
    writeShdrA(f, relInitArrNm, 9, $40, relInitArrOff, 8);
    writeShdrB(f, 6, initArrSec, 4, 8);
  end;
  if hasFiniArr then
  begin
    writeShdrA(f, finiArrNm, 15, 3, finiArrOff, 4);
    writeShdrB(f, 0, 0, 4, 4);
    writeShdrA(f, relFiniArrNm, 9, $40, relFiniArrOff, 8);
    writeShdrB(f, 6, finiArrSec, 4, 8);
  end;
  { the named sections: PROGBITS, ALLOC (+WRITE unless read-only data) }
  for i := 0 to Obj386NsCount - 1 do
  begin
    if ObjDataIsRo(Obj386NsOff[i]) then
      writeShdrA(f, Obj386NsNameOff[i], 1, 2, Obj386NsFileOff[i], Obj386NsLen[i])
    else
      writeShdrA(f, Obj386NsNameOff[i], 1, 3, Obj386NsFileOff[i], Obj386NsLen[i]);
    writeShdrB(f, 0, 0, 4, 0);
  end;
  { their .rel<name>: SHT_REL, INFO_LINK, linked to .symtab (6) }
  for i := 0 to Obj386NsCount - 1 do
    if Obj386NsRelCnt[i] > 0 then
    begin
      writeShdrA(f, Obj386NsRelNameOff[i], 9, $40, Obj386NsRelFileOff[i], Obj386NsRelCnt[i] * 8);
      writeShdrB(f, 6, Obj386NsShndx0 + i, 4, 8);
    end;

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420); { chmod 644 -- a .o is not executable }
  sysclose(f);
{$endif}
  ObjExtMapActive := False;   { ObjPlanExtLive: this object only }
  ObjOffIdxOn := False;
end;

{ Relocatable ELF64 object writer for the .asm frontend's `-c`/--emit-obj
  mode (feature-asm-source-frontend task #5), x86-64 only. Everything the
  .asm frontend assembles -- code, the inline `section .data` bytes, even a
  data label's own bytes -- lives in ONE combined Code[]/CodeLen blob (see
  the comments in asmfront.inc's ParseAsmProgram): there is no separate data
  segment to emit, so this writer has just one content section, `.text`,
  covering the whole blob. `global <label>` symbols and `extern` UND symbols
  both index into that single section. Internal jmp/jcc/[rel] references are
  already fully resolved by ParseAsmProgram (Patch32) before this runs --
  the only relocations this object needs are `call <extern>` sites
  (AsmObjCallPos/AsmObjCallExtIdx), each an R_X86_64_PLT32 against the
  extern's UND symbol, exactly what `nasm -f elf64` + `extern foo` + `call
  foo` produces.
  File layout (written sequentially; the self-hosted writer cannot seek):
  ehdr, .text, .symtab, .strtab, .rela.text, .shstrtab, section headers. }
procedure writeELFRelX64(const outPath: AnsiString);
var
  i, machine: Integer;
  numSyms, firstGlobal, relaTextCount: Integer;
  textOff, symOff, strOff, relaTextOff, shstrOff, shOff, strSize: Integer;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  if TargetArch <> TARGET_X86_64 then
    ErrorNoPos('--emit-obj: .asm frontend object output is x86-64 only');

  { THIS WRITER IS THE .asm FRONTEND'S, AND THE DISPATCH SENDS IT EVERYTHING.

    Read what it emits below: `.text`, a symbol per `global <label>` from the
    .asm frontend (AsmGlobalSym*), the UND externs, and one relocation per
    `call <extern>` (AsmObjCall*). There is no `.data`, no `.bss`, and no
    relocation kind for anything a compiler BACKEND produces. That is correct
    for a .asm source, where data is appended into Code[] and addressed as part
    of .text (`dataBase := CodeLen`, asmfront.inc) -- and it is why the guard
    below is about the program, not about the frontend.

    compiler.pas dispatches `--emit-obj` by ARCHITECTURE: x86-64 comes here,
    everything else to writeELF32Rel, which is the GENERAL object writer (procs
    as symbols, .data, .bss, .rela.data) and refuses anything but xtensa and
    riscv32. So a Pascal, C or NilPy program on x86-64 -- the DEFAULT target --
    landed here and this writer faithfully wrote everything it knew, which was
    nothing: 4 symbols, none of them defined, a zero-size .rela.text, no data
    and no bss, for a program with 132 procedures. The `ok:` line downstream
    then reported `data=2864B bss=42332B procs=132` about a file containing
    none of it.

    There is no general x86-64 relocatable writer to route those programs to.
    Until there is (feature-a-a-general-x86-64-relocatable-object-writer), REFUSE
    -- an unlinkable object reported as success is strictly worse than an error,
    because the failure surfaces at someone else's link step with no cause
    attached. The test is what the object would have to CARRY, so a .asm source
    that only needs text, globals and extern calls still works exactly as before.
    bug-a-emit-obj-on-x86-64-produces-an-object-with-no-symbols-data-or-relocations }
  if (BSSSize > 0) or (FixCount > 0) or (GlobFixCount > 0) or
     (DataPtrFixCount > 0) or (MethodFixCount > 0) or (ProcAddrFixCount > 0) then
    ErrorNoPos('--emit-obj: this program needs a general relocatable object (data, '
        + 'bss or backend relocations) and the x86-64 object writer only '
        + 'handles .asm-frontend output (text, global labels, extern calls). '
        + 'Emitting one would silently drop them. Build an executable instead, '
        + 'or use --target=xtensa/riscv32 --platform=esp for object output');
  if (AsmGlobalSymCount = 0) and (ProcCount > 0) then
    ErrorNoPos('--emit-obj: the x86-64 object writer exports symbols only for .asm '
        + '`global` labels, so this object would define nothing and could not '
        + 'be linked against');

  machine := 62;   { EM_X86_64 }

  { .strtab layout: 0 = empty, then global-label names, then extern names }
  strSize := 1;
  for i := 0 to AsmGlobalSymCount - 1 do
  begin
    AsmGlobalSymStrOff[i] := strSize;
    strSize := strSize + Length(AsmGlobalSymName[i]) + 1;
  end;
  for i := 0 to ExternalCount - 1 do
  begin
    ObjExtStrOff[i] := strSize;
    strSize := strSize + Length(ExternalLinkName(i)) + 1;
  end;

  firstGlobal := 2;   { null sym + .text section sym }
  numSyms := firstGlobal + AsmGlobalSymCount + ExternalCount;
  relaTextCount := AsmObjCallCount;

  textOff := ELF_HEADER_SIZE;                       { 64, already 8-aligned }
  symOff  := AlignTo(textOff + CodeLen, 8);
  strOff  := symOff + numSyms * 24;
  relaTextOff := AlignTo(strOff + strSize, 8);
  shstrOff := relaTextOff + relaTextCount * 24;
  shOff := AlignTo(shstrOff + 44, 8);               { 44 = .shstrtab blob size }

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF64 ehdr (64 bytes), ET_REL }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,2);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 64, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,1);writeU16(f,machine);writeU32(f,1);      { ET_REL }
  writeU64(f,0);writeU64(f,0);writeU64(f,shOff);        { entry, phoff, shoff }
  writeU32(f,0);                                        { e_flags }
  writeU16(f,ELF_HEADER_SIZE);writeU16(f,0);writeU16(f,0);
  writeU16(f,64);writeU16(f,6);writeU16(f,5);   { shentsize, shnum=6, shstrndx=5 }

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
{$endif}
  writePad(f, symOff - (textOff + CodeLen));

  { .symtab; sh_info below = firstGlobal (locals first, per the ELF spec) }
  writeSym64(f, 0, 0, 0, 0, 0);
  writeSym64(f, 0, 3, 1, 0, 0);   { STT_SECTION .text }
  for i := 0 to AsmGlobalSymCount - 1 do
    writeSym64(f, AsmGlobalSymStrOff[i], $10, 1, AsmGlobalSymOff[i], 0); { GLOBAL NOTYPE, in .text }
  for i := 0 to ExternalCount - 1 do
    writeSym64(f, ObjExtStrOff[i], $10, 0, 0, 0);   { GLOBAL NOTYPE UNDEF }

  { .strtab }
  writeU8(f, 0);
  for i := 0 to AsmGlobalSymCount - 1 do writeStrZ(f, AsmGlobalSymName[i]);
  for i := 0 to ExternalCount - 1 do writeStrZ(f, ExternalLinkName(i));
  writePad(f, relaTextOff - (strOff + strSize));

  { .rela.text: one R_X86_64_PLT32 per `call <extern>` site. addend -4:
    the call encodes rel32 relative to the END of the 4-byte field (the
    next instruction), so S + A - P with A=-4 lands exactly there -- the
    same convention gas/nasm use for `call` to an undefined symbol. }
  for i := 0 to AsmObjCallCount - 1 do
    writeRela64(f, AsmObjCallPos[i], firstGlobal + AsmGlobalSymCount + AsmObjCallExtIdx[i], 4, -4);

  { .shstrtab: fixed 44-byte blob; name offsets hardcoded in the shdrs below }
  writeU8(f, 0);
  writeStrZ(f, '.text');        { 1 }
  writeStrZ(f, '.rela.text');   { 7 }
  writeStrZ(f, '.symtab');      { 18 }
  writeStrZ(f, '.strtab');      { 26 }
  writeStrZ(f, '.shstrtab');    { 34 }
  writePad(f, shOff - (shstrOff + 44));

  { shdrs: 0 null, 1 .text, 2 .rela.text, 3 .symtab, 4 .strtab, 5 .shstrtab.
    $40 = SHF_INFO_LINK on the rela section. }
  writeShdrA64(f, 0, 0, 0, 0, 0);
  writeShdrB64(f, 0, 0, 0, 0);
  writeShdrA64(f, 1, 1, 6, textOff, CodeLen);
  writeShdrB64(f, 0, 0, 16, 0);
  writeShdrA64(f, 7, 4, $40, relaTextOff, relaTextCount * 24);
  writeShdrB64(f, 3, 1, 8, 24);
  writeShdrA64(f, 18, 2, 0, symOff, numSyms * 24);
  writeShdrB64(f, 4, firstGlobal, 8, 24);
  writeShdrA64(f, 26, 3, 0, strOff, strSize);
  writeShdrB64(f, 0, 0, 1, 0);
  writeShdrA64(f, 34, 3, 0, shstrOff, 44);
  writeShdrB64(f, 0, 0, 1, 0);

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420); { chmod 644 — a .o is not executable }
  sysclose(f);
{$endif}
end;

{ x86-64 ET_DYN shared-library writer for the .asm frontend's `--shared` mode
  (feature-asm-source-frontend task #6). No PIC codegen retrofit needed: the
  .asm frontend's own addressing is already position-independent by
  construction (labels/branches are rip-relative, `[base+disp]` is register-
  relative, immediates are immediates -- there is no absolute-address
  operand form in this frontend at all), and `call <extern>` in this mode
  uses a rip-relative GOT access (see the EmitSharedMode branch in
  ParseAsmProgram) whose displacement is fixed at assemble time regardless
  of where the .so eventually loads. So there are zero R_X86_64_RELATIVE
  relocations to emit for our own code/data -- the only relocations this .so
  needs are R_X86_64_GLOB_DAT entries filling each extern's GOT slot, which
  the dynamic linker processes via PT_DYNAMIC (the same mechanism
  PrepareDynamicData/PatchDynamicData already use for a linked ET_EXEC's
  dynamic imports).
  No section headers: the dynamic linker (and a real linker consuming this
  .so, e.g. `gcc -shared`/`ld -lfoo`) resolves everything through
  PT_DYNAMIC and its DT_SYMTAB/DT_STRTAB/DT_HASH -- section headers are
  supplementary, not required (the ET_EXEC writer already omits them too
  unless `-g`).
  Preferred load base = 0 (vaddr == file offset throughout): rip-relative
  code doesn't care what base the loader eventually picks, so there's no
  reason to reserve a nonzero preferred address.
  File layout (written sequentially; the self-hosted writer cannot seek):
  ehdr, 2 phdrs (PT_LOAD, PT_DYNAMIC), .text (Code[]), GOT (Data[]),
  .dynstr, .dynsym, .hash, .rela.dyn, dynamic entries. }
procedure writeELFSharedX64(const outPath: AnsiString);
var
  i, j, libIdx, dynCount, numDynSyms, neededCount: Integer;
  found: Boolean;
  textOff, dataOff, dynstrOff, dynsymOff, hashOff, relaDynOff, dynamicOff: Integer;
  dynstrSize, hashSize, dynamicSize, fileSize, phOff: Integer;
  fromAsm: Boolean;
  expCount, relCount, memSize, bssBase: Integer;
  shstrOff, shstrSize, shOff, sIdx: Integer;
  shName, shType, shFlags, shOffs, shSize, shLink, shInfo, shAlign, shEnt:
    array[0..9] of Int64;
  strOffExport: array[0..MAX_ASM_GLOBALS-1] of Integer;
  strOffImport: array[0..MAX_EXTERNAL-1] of Integer;
  neededLibStr: array[0..MAX_EXTERNAL-1] of Integer;
  neededLibOff: array[0..MAX_EXTERNAL-1] of Integer;
{$ifdef FPC}
  f: File;
{$else}
  f: Integer;
{$endif}
begin
  RefuseSharedOffX86_64;

  { WHICH FRONTEND PRODUCED THIS. AsmGlobalSymCount is nonzero only when
    ParseAsmProgram populated it, so it is the .asm shape's own signature --
    the same discriminator writeELFRelX64General uses to pick a writer, and
    deliberately not TargetArch, which sent every compiled program into a
    writer that could describe none of it.

    The two differ in exactly three things -- where the export list comes
    from, whether there is a .bss, and whether Data[] holds absolute pointers
    needing R_X86_64_RELATIVE. Everything after this is written once, over an
    export list built here, rather than branched at each use: the .asm and
    compiled paths disagreeing about their own symbol table is precisely the
    drift this writer cannot afford. }
  fromAsm := AsmGlobalSymCount > 0;

  { .dynstr: 0 = empty, then export names, then import (extern) names }
  dynstrSize := 1;
  expCount := 0;
  if fromAsm then
    for i := 0 to AsmGlobalSymCount - 1 do
    begin
      strOffExport[i] := dynstrSize;
      dynstrSize := dynstrSize + Length(AsmGlobalSymName[i]) + 1;
      Inc(expCount);
    end
  else
  begin
    { Same export surface as an object: the C-convention routines, under their
      own names. ObjProcStrOff is reused as the per-proc name offset, so a
      compiled .so and a compiled .o cannot disagree about who is exported. }
    for i := 0 to ProcCount-1 do
      ObjProcStrOff[i] := -1;
    for i := 0 to ProcCount-1 do
      if ObjProcIsDefined(i) and ObjProcIsExported(i) then
      begin
        ObjProcStrOff[i] := dynstrSize;
        dynstrSize := dynstrSize + Length(Procs[i].Name) + 1;
        Inc(expCount);
      end;
    if expCount = 0 then
      ErrorNoPos('--shared: this library would export no symbol, so nothing could '
          + 'ever link or dlopen against it. A pxx shared library exports the '
          + 'routines declared with the C convention -- Pascal `cdecl`, or any '
          + 'function of a .c translation unit. Mark what the library is for, '
          + 'or build an executable instead');
    ObjCheckProcAddrBodies;
  end;

  dynCount := expCount + ExternalCount;
  numDynSyms := dynCount + 1;   { + null symbol }

  { Absolute pointers that live IN .data: data->data (DataPtrFix) and the
    data->code method slots (MethodFixups). Code no longer contributes any --
    it is all rip-relative since
    feature-a-x86-64-object-output-is-position-dependent -- so these are the
    only things whose stored value depends on the load address, and each needs
    one R_X86_64_RELATIVE. The .asm frontend produces neither. }
  if fromAsm then relCount := 0 else relCount := DataPtrFixCount + MethodFixCount;
  for i := 0 to ExternalCount - 1 do
  begin
    strOffImport[i] := dynstrSize;
    dynstrSize := dynstrSize + Length(ExternalLinkName(i)) + 1;
  end;

  { DT_NEEDED: one per distinct imported library (Strs[] index dedup, same
    as PrepareDynamicData). }
  ResolveSynthImportLibraries;
  neededCount := 0;
  for i := 0 to ExternalCount - 1 do
  begin
    { Weak-only library: no DT_NEEDED. See the canonical note on the first copy
      of this loop. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
    if ProcWeakExternal[ExternalProc[i]] then Continue;
    libIdx := ProcLibrary[ExternalProc[i]];
    if Strs[libIdx].Len = 0 then Continue;   { `external name 'x'` names no library: the symbol comes from whatever is loaded }
    found := False;
    for j := 0 to neededCount - 1 do
      if neededLibStr[j] = libIdx then found := True;
    if not found then
    begin
      neededLibStr[neededCount] := libIdx;
      neededLibOff[neededCount] := dynstrSize;
      dynstrSize := dynstrSize + Length(Strs[libIdx].Text) + 1;
      Inc(neededCount);
    end;
  end;

  { .hash word count: nbucket + nchain (2) + bucket[0] (1) + chain[0..dynCount] (dynCount+1) = dynCount+4 words. }
  hashSize := (dynCount + 4) * 4;
  { DT_NEEDED*, DT_HASH, DT_STRTAB, DT_STRSZ, DT_SYMTAB, DT_SYMENT, DT_RELA,
    DT_RELASZ, DT_RELAENT, DT_RELACOUNT, DT_NULL -- 10 fixed entries,
    Elf64_Dyn = 16 bytes -- plus DT_INIT and DT_FINI when the frontend emitted
    thunks for them. COUNTED FROM THE SAME CONDITION that writes them below,
    not from a second reading of it: this size decides where .dynstr lands, so a
    count that disagrees with the writes by one entry moves every following
    section by 16 bytes and the library loads with a shredded string table. }
  dynamicSize := (neededCount + 10) * 16;
  if InitThunkOff >= 0 then Inc(dynamicSize, 16);
  if FiniThunkOff >= 0 then Inc(dynamicSize, 16);

  phOff := ELF_HEADER_SIZE;
  textOff := phOff + 4 * PROG_HEADER_SIZE;   { 2 x PT_LOAD + PT_DYNAMIC + PT_GNU_STACK }
  { The data starts on a page of its own: the text is mapped R+X and the rest
    RW, never one RWX segment. NetBSD (PaX MPROTECT) refuses to map a
    writable executable segment ("mmap of data failed: Permission denied")
    and OpenBSD enforces W^X; Linux took it, but should not have to. }
  dataOff := AlignTo(textOff + CodeLen, 4096);
  dynstrOff := dataOff + DataLen;
  dynsymOff := AlignTo(dynstrOff + dynstrSize, 8);
  hashOff := dynsymOff + numDynSyms * 24;
  relaDynOff := AlignTo(hashOff + hashSize, 8);
  dynamicOff := relaDynOff + (relCount + ExternalCount) * 24;
  fileSize := dynamicOff + dynamicSize;

  { .bss lives past the end of the file: the PT_LOAD's memsz exceeds its filesz
    and the kernel zero-fills the difference. Placing it last is what keeps
    vaddr = file offset for everything that IS in the file, which the rest of
    this writer assumes everywhere (st_value, DT_*, every rip displacement).
    The .asm frontend has no .bss, and BSSSize is 0 for it. }
  { SECTION HEADERS. A running loader never reads them -- it works off program
    headers, which is why the .asm --shared output has managed without any --
    but `ld` REFUSES a shared object that has none: linking `prog.c ./lib.so`
    gives "file in wrong format", while dlopen of the same file succeeds. So
    they are what separates a dlopen-able artefact from a linkable library.
    69 bytes of names, then ten Elf64_Shdr. }
  shstrOff := fileSize;
  shstrSize := 69;
  shOff := AlignTo(shstrOff + shstrSize, 8);
  fileSize := shOff + 10 * 64;

  { .bss lives past the end of the file: the PT_LOAD's memsz exceeds its filesz
    and the kernel zero-fills the difference. Placing it last is what keeps
    vaddr = file offset for everything that IS in the file, which the rest of
    this writer assumes everywhere (st_value, DT_*, every rip displacement).
    The .asm frontend has no .bss, and BSSSize is 0 for it. }
  bssBase := AlignTo(fileSize, 16);
  memSize := bssBase + BSSSize;

  { resolve each --shared extern call's rip-relative GOT displacement, now
    that dataOff (the GOT region's vaddr, base 0 == file offset) is known --
    same target-(patch_pos+4) formula every other rip-relative site in this
    compiler uses. AsmSoCallPos[i] is a Code[]-internal (0-based) offset,
    same as CodeLen always is; the *vaddr* of that patch site is textOff +
    AsmSoCallPos[i] (textOff = start of Code[] within the file/address
    space), which is what the CPU's actual rip-relative arithmetic runs
    from at runtime -- using the bare Code[]-relative position here (missing
    the +textOff) produced a displacement too large by exactly textOff.
    Must happen before Code[] is written out below. }
  for i := 0 to AsmSoCallCount - 1 do
    Patch32(AsmSoCallPos[i], (dataOff + ExternalGotOff[AsmSoCallExtIdx[i]]) - (textOff + AsmSoCallPos[i] + 4));

  { A compiled source carries the backend's whole relocation inventory, so it
    needs the same pass an executable gets -- with BASE-0 addresses, because
    this image is loaded wherever the loader puts it and every rip-relative
    displacement is a DIFFERENCE, unchanged by the base. The absolute values
    this leaves in Data[] are the ones .rela.dyn then relocates.

    codeVA and entry are both textOff: entry differs from the code base only
    by AsmEntryOff, which belongs to the frontend that does not come here. }
  if not fromAsm then
    ApplyImageFixups(textOff, dataOff, bssBase, textOff);

{$ifdef FPC}
  Assign(f, outPath); Rewrite(f, 1);
{$else}
  AssignPath := outPath;
  f := OutOpen(AssignPath); { O_WRONLY | O_CREAT | O_TRUNC }
{$endif}

  { ELF64 ehdr, ET_DYN, no section headers }
  writeU8(f,$7F);writeU8(f,$45);writeU8(f,$4C);writeU8(f,$46);
  writeU8(f,2);writeU8(f,1);writeU8(f,1);writeU8(f,0);  { class 64, LE, v1 }
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU8(f,0);writeU8(f,0);writeU8(f,0);writeU8(f,0);
  writeU16(f,3);writeU16(f,62);writeU32(f,1);           { ET_DYN, EM_X86_64 }
  writeU64(f,0);writeU64(f,phOff);writeU64(f,shOff);    { entry=0, phoff, shoff }
  writeU32(f,0);                                        { e_flags }
  writeU16(f,ELF_HEADER_SIZE);writeU16(f,PROG_HEADER_SIZE);writeU16(f,4);
  writeU16(f,64);writeU16(f,10);writeU16(f,9);  { shentsize, shnum, shstrndx }

  { PT_LOAD 1: the headers and the code, R+X. }
  writeU32(f,1);writeU32(f,5);
  writeU64(f,0);writeU64(f,0);writeU64(f,0);
  writeU64(f,textOff + CodeLen);writeU64(f,textOff + CodeLen);writeU64(f,$1000);
  { PT_LOAD 2: data, the dynamic tables and .bss, RW; vaddr = file offset as
    everywhere in this writer. memsz > filesz: the tail is .bss, zero-filled
    by the kernel. }
  writeU32(f,1);writeU32(f,6);
  writeU64(f,dataOff);writeU64(f,dataOff);writeU64(f,dataOff);
  writeU64(f,fileSize - dataOff);writeU64(f,memSize - dataOff);writeU64(f,$1000);

  { PT_DYNAMIC }
  writeU32(f,2);writeU32(f,6);
  writeU64(f,dynamicOff);writeU64(f,dynamicOff);writeU64(f,dynamicOff);
  writeU64(f,dynamicSize);writeU64(f,dynamicSize);writeU64(f,8);

  { PT_GNU_STACK (RW, no X): without it a modern kernel refuses to dlopen this
    .so at all, since the absent header defaults to "requires an executable
    stack" (bug-elf-missing-pt-gnu-stack). }
  writeU32(f,$6474E551);writeU32(f,6);
  writeU64(f,0);writeU64(f,0);writeU64(f,0);
  writeU64(f,0);writeU64(f,0);writeU64(f,$10);

{$ifdef FPC}
  if CodeLen > 0 then Blockwrite(f,Code[0],CodeLen);
{$else}
  if CodeLen > 0 then OutWrite(f, Code, 0, CodeLen);
{$endif}
  writePad(f, dataOff - (textOff + CodeLen));

{$ifdef FPC}
  if DataLen > 0 then Blockwrite(f,Data[0],DataLen);
{$else}
  if DataLen > 0 then OutWrite(f, Data, 0, DataLen);
{$endif}
  writePad(f, dynstrOff - (dataOff + DataLen));

  { .dynstr }
  writeU8(f, 0);
  if fromAsm then
    for i := 0 to AsmGlobalSymCount - 1 do writeStrZ(f, AsmGlobalSymName[i])
  else
    for i := 0 to ProcCount-1 do
      if ObjProcStrOff[i] >= 0 then writeStrZ(f, Procs[i].Name);
  for i := 0 to ExternalCount - 1 do writeStrZ(f, ExternalLinkName(i));
  for i := 0 to neededCount - 1 do writeStrZ(f, Strs[neededLibStr[i]].Text);
  writePad(f, dynsymOff - (dynstrOff + dynstrSize));

  { .dynsym: null, then export syms (defined -- st_value is a real virtual
    address here, base 0 so textOff+offset-into-Code[]; shndx=1 is a
    placeholder, there is no real section header table to match it against
    -- what matters for dynamic symbol resolution is shndx<>SHN_UNDEF and
    st_value), then import syms (UND). }
  writeSym64(f, 0, 0, 0, 0, 0);
  if fromAsm then
    for i := 0 to AsmGlobalSymCount - 1 do
      writeSym64(f, strOffExport[i], $10, 1, textOff + AsmGlobalSymOff[i], 0)
  else
    { $12 = GLOBAL FUNC, where the .asm labels are $10 GLOBAL NOTYPE: these are
      known to be routines and their size is known, so say so. A dlsym'd NOTYPE
      resolves fine, but the type and st_size are what every disassembler and
      profiler reads. }
    for i := 0 to ProcCount-1 do
      if ObjProcStrOff[i] >= 0 then
        writeSym64(f, ObjProcStrOff[i], $12, 1,
                   textOff + Procs[i].BodyAddr, ObjProcSize(i));
  for i := 0 to ExternalCount - 1 do
    if ProcWeakExternal[ExternalProc[i]] then
      writeSym64(f, strOffImport[i], $20, 0, 0, 0)   { STB_WEAK  NOTYPE UND }
    else
      writeSym64(f, strOffImport[i], $10, 0, 0, 0);  { STB_GLOBAL NOTYPE UND }

  { .hash: SysV DT_HASH, single bucket (same naive-but-correct scheme
    PrepareDynamicData already uses for the ET_EXEC path). }
  writeU32(f, 1); writeU32(f, numDynSyms);
  if dynCount > 0 then writeU32(f, 1) else writeU32(f, 0);
  writeU32(f, 0);
  for i := 1 to dynCount do
  begin
    if i < dynCount then writeU32(f, i + 1) else writeU32(f, 0);
  end;
  writePad(f, relaDynOff - (hashOff + hashSize));

  { .rela.dyn: one R_X86_64_GLOB_DAT per extern, filling its GOT slot
    (already allocated by RegisterExternal in Data[]/ExternalGotOff) with
    the dynamic linker's resolved runtime address at load time. Import
    symbol index = 1 (null) + AsmGlobalSymCount (exports) + i. }
  { R_X86_64_RELATIVE (type 8) FIRST, because DT_RELACOUNT below tells the
    loader the first N entries are exactly these and it may take a fast path
    over them. With RELA the loader stores (load_base + addend) and ignores
    what is in the slot, so the addend is the base-0 address ApplyImageFixups
    already computed. }
  if not fromAsm then
  begin
    for i := 0 to DataPtrFixCount-1 do
      writeRela64(f, dataOff + DataPtrFix[i].DataPos, 0, 8,
                  dataOff + DataPtrFix[i].TargetOff);
    for i := 0 to MethodFixCount-1 do
      writeRela64(f, dataOff + MethodFixups[i].DataPos, 0, 8,
                  textOff + Procs[MethodFixups[i].ProcIdx].BodyAddr);
  end;
  for i := 0 to ExternalCount - 1 do
    writeRela64(f, dataOff + ExternalGotOff[i], 1 + expCount + i, 6, 0);

  { PT_DYNAMIC entries }
  for i := 0 to neededCount - 1 do
  begin
    writeU64(f, 1); writeU64(f, neededLibOff[i]);   { DT_NEEDED }
  end;
  writeU64(f, 4); writeU64(f, hashOff);              { DT_HASH }
  writeU64(f, 5); writeU64(f, dynstrOff);            { DT_STRTAB }
  writeU64(f, 10); writeU64(f, dynstrSize);          { DT_STRSZ }
  writeU64(f, 6); writeU64(f, dynsymOff);            { DT_SYMTAB }
  writeU64(f, 11); writeU64(f, 24);                  { DT_SYMENT }
  writeU64(f, 7); writeU64(f, relaDynOff);           { DT_RELA }
  writeU64(f, 8); writeU64(f, (relCount + ExternalCount) * 24); { DT_RELASZ }
  writeU64(f, 9); writeU64(f, 24);                   { DT_RELAENT }
  writeU64(f, $6ffffff9); writeU64(f, relCount);     { DT_RELACOUNT }
  { DT_INIT / DT_FINI -- the whole point of the thunks. A .so has no ELF entry
    point, so this is the ONLY way the loader can be told to run anything before
    a caller arrives; without them the initialisers sit in the image with
    nothing able to reach them (bug-a-c-a-shared-library-never-runs-its-
    initialisation). vaddr = file offset holds for everything IN the file in
    this layout, which is why a code offset plus textOff is the address. }
  if InitThunkOff >= 0 then
  begin
    writeU64(f, 12); writeU64(f, textOff + InitThunkOff);   { DT_INIT }
  end;
  if FiniThunkOff >= 0 then
  begin
    writeU64(f, 13); writeU64(f, textOff + FiniThunkOff);   { DT_FINI }
  end;
  writeU64(f, 0); writeU64(f, 0);                    { DT_NULL }

  { .shstrtab -- 69 bytes, and the offsets below are hand-counted against it.
    Written as one literal rather than assembled, so the two cannot drift. }
  writeU8(f, 0);
  writeStrZ(f, '.text');      {  1 }
  writeStrZ(f, '.data');      {  7 }
  writeStrZ(f, '.bss');       { 13 }
  writeStrZ(f, '.dynstr');    { 18 }
  writeStrZ(f, '.dynsym');    { 26 }
  writeStrZ(f, '.hash');      { 34 }
  writeStrZ(f, '.rela.dyn');  { 40 }
  writeStrZ(f, '.dynamic');   { 50 }
  writeStrZ(f, '.shstrtab');  { 59 }
  writePad(f, shOff - (shstrOff + shstrSize));

  { Ten Elf64_Shdr. sh_addr = sh_offset throughout, which is the whole reason
    this writer keeps vaddr equal to the file offset. .dynsym's sh_link is
    .dynstr and its sh_info is the index of the first non-local symbol -- 1,
    since only the null symbol is local; getting sh_info wrong makes ld treat
    the exports as locals and refuse to bind them. }
  shName[0]:=0;  shType[0]:=0;  shFlags[0]:=0; shOffs[0]:=0;          shSize[0]:=0;                          shLink[0]:=0; shInfo[0]:=0; shAlign[0]:=0;  shEnt[0]:=0;
  shName[1]:=1;  shType[1]:=1;  shFlags[1]:=6; shOffs[1]:=textOff;    shSize[1]:=CodeLen;                    shLink[1]:=0; shInfo[1]:=0; shAlign[1]:=16; shEnt[1]:=0;
  shName[2]:=7;  shType[2]:=1;  shFlags[2]:=3; shOffs[2]:=dataOff;    shSize[2]:=DataLen;                    shLink[2]:=0; shInfo[2]:=0; shAlign[2]:=8;  shEnt[2]:=0;
  shName[3]:=13; shType[3]:=8;  shFlags[3]:=3; shOffs[3]:=bssBase;    shSize[3]:=BSSSize;                    shLink[3]:=0; shInfo[3]:=0; shAlign[3]:=16; shEnt[3]:=0;
  shName[4]:=18; shType[4]:=3;  shFlags[4]:=2; shOffs[4]:=dynstrOff;  shSize[4]:=dynstrSize;                 shLink[4]:=0; shInfo[4]:=0; shAlign[4]:=1;  shEnt[4]:=0;
  shName[5]:=26; shType[5]:=11; shFlags[5]:=2; shOffs[5]:=dynsymOff;  shSize[5]:=numDynSyms * 24;            shLink[5]:=4; shInfo[5]:=1; shAlign[5]:=8;  shEnt[5]:=24;
  shName[6]:=34; shType[6]:=5;  shFlags[6]:=2; shOffs[6]:=hashOff;    shSize[6]:=hashSize;                   shLink[6]:=5; shInfo[6]:=0; shAlign[6]:=8;  shEnt[6]:=4;
  shName[7]:=40; shType[7]:=4;  shFlags[7]:=2; shOffs[7]:=relaDynOff; shSize[7]:=(relCount+ExternalCount)*24;shLink[7]:=5; shInfo[7]:=0; shAlign[7]:=8;  shEnt[7]:=24;
  shName[8]:=50; shType[8]:=6;  shFlags[8]:=3; shOffs[8]:=dynamicOff; shSize[8]:=dynamicSize;                shLink[8]:=4; shInfo[8]:=0; shAlign[8]:=8;  shEnt[8]:=16;
  shName[9]:=59; shType[9]:=3;  shFlags[9]:=0; shOffs[9]:=shstrOff;   shSize[9]:=shstrSize;                  shLink[9]:=0; shInfo[9]:=0; shAlign[9]:=1;  shEnt[9]:=0;
  for sIdx := 0 to 9 do
  begin
    writeU32(f, Integer(shName[sIdx])); writeU32(f, Integer(shType[sIdx]));
    writeU64(f, shFlags[sIdx]);
    { sh_addr: 0 for a non-allocated section, else the vaddr, which is the file
      offset in this base-0 image. }
    if shFlags[sIdx] = 0 then writeU64(f, 0) else writeU64(f, shOffs[sIdx]);
    writeU64(f, shOffs[sIdx]); writeU64(f, shSize[sIdx]);
    writeU32(f, Integer(shLink[sIdx])); writeU32(f, Integer(shInfo[sIdx]));
    writeU64(f, shAlign[sIdx]); writeU64(f, shEnt[sIdx]);
  end;

{$ifdef FPC}
  Close(f);
{$else}
  sysfchmod(f, 420); { chmod 644 — a .so is not executable }
  sysclose(f);
{$endif}
end;

{$ifndef FPC}
function sysgetdents64(fd: Integer; var buf; count: Integer): Integer;
begin
{$ifdef CPU_WASM32}
  { wasm has no syscall instruction, so __pxxrawsyscall (IR op 54) is the one
    node this target can never lower -- it was the LAST unlowerable body in
    compiler.pas. WASI spells the same operation fd_readdir, in a different
    record and with the walk position handed back to the caller as a cookie;
    PXXWasiGetDents translates both. The unit is in scope here because the
    demand scan pulls it for any wasm32 compilation containing a sys*
    intrinsic, which this file is full of. }
  Result := PXXWasiGetDents(fd, @buf, count);
{$else}
  Result := Integer(__pxxrawsyscall(217, fd, Int64(@buf), count, 0, 0, 0));
{$endif}
end;
{$endif}

{ THE directory scanner. Fills DirEntNames/DirEntCount with dir's entries
  ('.' and '..' dropped), and sets DirEntTruncated when there were more than
  MAX_DIRENT of them.

  One scanner, two callers (the case-insensitive path fallback below and
  `--list-libraries`), because a second copy of a getdents walk is exactly the
  duplicated path devdocs/dev/normalise-dont-special-case.md is about: the two
  would drift, and the one nobody runs is the one that breaks. The FPC arm
  exists because the seed build has no raw syscalls; both arms produce the same
  DirEntNames, so everything above this line is target-agnostic. }
procedure PxxListDir(const dir: AnsiString);
var scanDir, entry: AnsiString;
    fd, n, off, reclen: Integer;
{$ifdef FPC}
    sr: TSearchRec;
{$else}
    buf: array[0..4095] of Byte;
    b: Byte;
{$endif}
begin
  DirEntCount := 0;
  DirEntTruncated := False;
  scanDir := dir;
  if Length(scanDir) = 0 then scanDir := '.';
{$ifdef FPC}
  if FindFirst(scanDir + '/*', faAnyFile, sr) = 0 then
  begin
    repeat
      if (sr.Name <> '.') and (sr.Name <> '..') then
      begin
        if DirEntCount >= MAX_DIRENT then
          DirEntTruncated := True
        else
        begin
          DirEntNames[DirEntCount] := sr.Name;
          Inc(DirEntCount);
        end;
      end;
    until FindNext(sr) <> 0;
    FindClose(sr);
  end;
{$else}
  fd := sysopen(scanDir, 65536); { O_DIRECTORY }
  if fd < 0 then Exit;
  n := sysgetdents64(fd, buf, 4096);
  while n > 0 do
  begin
    off := 0;
    while off < n do
    begin
      { d_reclen at +16, the NUL-terminated d_name at +19 (d_type sits at +18) }
      reclen := Integer(buf[off + 16]) + Integer(buf[off + 17]) * 256;
      if reclen <= 0 then
        off := n
      else
      begin
        entry := '';
        b := buf[off + 19];
        while b <> 0 do
        begin
          AppendChar(entry, Chr(b));
          off := off + 1;
          b := buf[off + 19];
        end;
        off := off - Length(entry);
        if (entry <> '.') and (entry <> '..') then
        begin
          if DirEntCount >= MAX_DIRENT then
            DirEntTruncated := True
          else
          begin
            DirEntNames[DirEntCount] := entry;
            Inc(DirEntCount);
          end;
        end;
        off := off + reclen;
      end;
    end;
    n := sysgetdents64(fd, buf, 4096);
  end;
  sysclose(fd);
{$endif}
end;

{ The names in dir, each followed by '/'; '' for a truncated listing. Read once
  per directory. }
function DirNamesOnce(const dir: AnsiString): AnsiString;
var i, k: Integer; all: AnsiString;
begin
  for i := 0 to DirSeenCount - 1 do
    if DirSeenPath[i] = dir then
    begin
      Result := DirSeenNames[i];
      Exit;
    end;
  PxxListDir(dir);
  all := '';
  if not DirEntTruncated then
    for i := 0 to DirEntCount - 1 do
    begin
      for k := 1 to Length(DirEntNames[i]) do AppendChar(all, DirEntNames[i][k]);
      AppendChar(all, '/');
    end;
  if DirSeenCount < MAX_DIR_SEEN then
  begin
    DirSeenPath[DirSeenCount] := dir;
    DirSeenNames[DirSeenCount] := all;
    Inc(DirSeenCount);
  end;
  Result := all;
end;

{ 'lib/RTL/SysUtils.pas' -> 'lib/rtl/sysutils.pas', when EXACTLY ONE entry of
  the directory matches case-insensitively. Two matches is not a resolution: on
  a case-sensitive filesystem both are real files and picking either is a guess,
  so it stays unresolved. }
function ResolveCaseInsensitivePath(const path: AnsiString; var resolved: AnsiString): Boolean;
var dir, want, candidate, names: AnsiString;
    matches, i, off, first: Integer;
begin
  Result := False;
  resolved := path;
  dir := GetFilePath(path);
  want := '';
  if Length(path) = 0 then Exit;
  for off := Length(dir) + 1 to Length(path) do
    AppendChar(want, path[off]);
  if Length(want) = 0 then Exit;

  names := DirNamesOnce(dir);
  { A truncated scan cannot answer this: the one entry that matches may be the
    one past the cap, and "no match" would then read as "the file is missing"
    when it is a case mismatch we simply did not look at. }
  if Length(names) = 0 then Exit;

  matches := 0;
  candidate := '';
  first := 1;
  for i := 1 to Length(names) do
    if names[i] = '/' then
    begin
      if (i - first = Length(want)) and CaseEqual(Copy(names, first, i - first), want) then
      begin
        Inc(matches);
        candidate := dir + Copy(names, first, i - first);
      end;
      first := i + 1;
    end;

  if matches = 1 then
  begin
    resolved := candidate;
    Result := True;
  end;
end;

{ ---- --rename-globals: NetBSD's rump rename, done on the finished object ----
  NetBSD renames every global of a rump kernel object to rumpns_<name>, both
  the ones it defines and the ones it uses, except names starting rump, RUMP,
  __ (and _GLOBAL_OFFSET_TABLE, .TOC.): `nm -go | awk` makes the list and
  `objcopy --redefine-syms` applies it. This is the same rule, applied by pxx
  to the object it just wrote, so a target with pxx and no binutils can build
  a rump kernel (Nodisx, rumpnic). It works on the FILE, not on the writers'
  tables, so every object shape (function sections, aliases, TLS, common) is
  covered by one pass: the new names are appended to a copy of .strtab placed
  at the end of the file, and each renamed symbol's st_name points there.
  Relocations name symbols by index and are untouched. ELF64 little-endian
  only (x86-64, aarch64), which is what pxx's hosted objects are. }
function RgU(const s: AnsiString; off: Int64; n: Integer): Int64;
var i: Integer; v: Int64;
begin
  v := 0;
  for i := n - 1 downto 0 do
    v := (v shl 8) or Ord(s[off + i + 1]);
  RgU := v;
end;

procedure RgPut(var s: AnsiString; off: Int64; n: Integer; v: Int64);
var i: Integer;
begin
  for i := 0 to n - 1 do
  begin
    s[off + i + 1] := Chr(v and 255);
    v := v shr 8;
  end;
end;

function RgKept(const name: AnsiString): Boolean;
var list, item: AnsiString; i: Integer;
begin
  RgKept := False;
  list := RenameGlobalsKeep + ',';
  item := '';
  for i := 1 to Length(list) do
    if list[i] = ',' then
    begin
      if (Length(item) > 0) and (Copy(name, 1, Length(item)) = item) then
      begin
        RgKept := True;
        Exit;
      end;
      item := '';
    end
    else
      item := item + list[i];
end;

{ --redefine-sym=OLD=NEW: one pair into RedefineSyms. A name may not hold
  a bar or an equals sign (no ELF symbol a C or Pascal compile makes does). }
procedure AddRedefineSym(const pair: AnsiString);
var eq: Integer; oldName, newName: AnsiString;
begin
  eq := Pos('=', pair);
  if eq <= 1 then
    ErrorNoPos('--redefine-sym= needs OLD=NEW, got ' + pair);
  oldName := Copy(pair, 1, eq - 1);
  newName := Copy(pair, eq + 1, Length(pair) - eq);
  if (newName = '') or (Pos('|', pair) > 0) or (Pos('=', newName) > 0) then
    ErrorNoPos('--redefine-sym= needs OLD=NEW, got ' + pair);
  if RedefineSyms = '' then RedefineSyms := '|';
  RedefineSyms := RedefineSyms + oldName + '=' + newName + '|';
end;

{ --redefine-syms=FILE: objcopy's file format, one `OLD NEW` pair per line,
  separated by blanks; a hash sign starts a comment. }
procedure AddRedefineSymsFile(const path: AnsiString);
var text, line, a, b: AnsiString; i, j, lineNo: Integer;
begin
  LoadFile(path, text);
  if Length(text) = 0 then
    ErrorNoPos('--redefine-syms: cannot read ' + path + ' (or it is empty)');
  text := text + #10;
  line := '';
  lineNo := 0;
  for i := 1 to Length(text) do
    if text[i] = #10 then
    begin
      Inc(lineNo);
      j := Pos('#', line);
      if j > 0 then line := Copy(line, 1, j - 1);
      for j := 1 to Length(line) do
        if (line[j] = #9) or (line[j] = #13) then line[j] := ' ';
      while (Length(line) > 0) and (line[1] = ' ') do Delete(line, 1, 1);
      while (Length(line) > 0) and (line[Length(line)] = ' ') do SetLength(line, Length(line) - 1);
      if line <> '' then
      begin
        j := Pos(' ', line);
        if j = 0 then
          ErrorNoPos('--redefine-syms: ' + path + ':' + AIntToStr(lineNo) + ': expected OLD NEW');
        a := Copy(line, 1, j - 1);
        b := Copy(line, j + 1, Length(line) - j);
        while (Length(b) > 0) and (b[1] = ' ') do Delete(b, 1, 1);
        if Pos(' ', b) > 0 then
          ErrorNoPos('--redefine-syms: ' + path + ':' + AIntToStr(lineNo) + ': expected OLD NEW');
        AddRedefineSym(a + '=' + b);
      end;
      line := '';
    end
    else
      line := line + text[i];
end;

{ The NEW name for OLD from RedefineSyms, or the empty string when OLD is
  not mapped. }
function RgMapped(const name: AnsiString): AnsiString;
var p, q: Integer; key: AnsiString;
begin
  RgMapped := '';
  if RedefineSyms = '' then Exit;
  key := '|' + name + '=';
  p := Pos(key, RedefineSyms);
  if p = 0 then Exit;
  p := p + Length(key);
  q := p;
  while RedefineSyms[q] <> '|' do Inc(q);
  RgMapped := Copy(RedefineSyms, p, q - p);
end;

procedure ObjRenameGlobals(const path: AnsiString);
var s, add, nm, strtab, mapped: AnsiString;
    shoff, symoff, symsize, stroff, strsize, sh, p, q: Int64;
    shentsize, shnum, i, k, symsec, strsec, nsyms, bind, typ, f: Integer;
    info: Byte;
    buf: array of Byte;
begin
  LoadFile(path, s);
  if (Length(s) < 64) or (Ord(s[5]) <> 2) or (Ord(s[6]) <> 1) then
    ErrorNoPos('--rename-globals/--redefine-sym: ' + path + ' is not a little-endian ELF64 object');
  shoff := RgU(s, $28, 8);
  shentsize := Integer(RgU(s, $3A, 2));
  shnum := Integer(RgU(s, $3C, 2));
  if shnum = 0 then shnum := Integer(RgU(s, shoff + 32, 8));   { more than 65279 sections }
  symsec := -1;
  for i := 0 to shnum - 1 do
    if RgU(s, shoff + Int64(i) * shentsize + 4, 4) = 2 then symsec := i;   { SHT_SYMTAB }
  if symsec < 0 then Exit;
  sh := shoff + Int64(symsec) * shentsize;
  symoff := RgU(s, sh + 24, 8);
  symsize := RgU(s, sh + 32, 8);
  strsec := Integer(RgU(s, sh + 40, 4));
  sh := shoff + Int64(strsec) * shentsize;
  stroff := RgU(s, sh + 24, 8);
  strsize := RgU(s, sh + 32, 8);
  nsyms := Integer(symsize div 24);
  add := '';
  for k := 1 to nsyms - 1 do
  begin
    p := symoff + Int64(k) * 24;
    info := Ord(s[p + 5]);
    bind := info shr 4;
    typ := info and 15;
    { named, not a SECTION or FILE symbol. --redefine-sym takes any binding,
      as objcopy does; the prefix takes GLOBAL and WEAK only. }
    if (typ <> 3) and (typ <> 4) and (RgU(s, p, 4) <> 0) then
    begin
      nm := '';
      q := stroff + RgU(s, p, 4);
      while (q < Length(s)) and (s[q + 1] <> #0) do
      begin
        nm := nm + s[q + 1];
        q := q + 1;
      end;
      mapped := RgMapped(nm);
      if mapped <> '' then
      begin
        RgPut(s, p, 4, strsize + Length(add));
        add := add + mapped + #0;
      end
      else if (RenameGlobalsPrefix <> '') and ((bind = 1) or (bind = 2)) and not RgKept(nm) then
      begin
        RgPut(s, p, 4, strsize + Length(add));
        add := add + RenameGlobalsPrefix + nm + #0;
      end;
    end;
  end;
  if Length(add) = 0 then Exit;
  strtab := Copy(s, stroff + 1, strsize);
  RgPut(s, sh + 24, 8, Length(s));
  RgPut(s, sh + 32, 8, strsize + Length(add));
  s := s + strtab + add;
  SetLength(buf, Length(s));
  for i := 0 to Length(s) - 1 do buf[i] := Ord(s[i + 1]);
  f := OutOpen(path);
  if f < 0 then
    ErrorNoPos('--rename-globals: cannot rewrite ' + path);
  { OutWriteShort is NOT reset: it may already hold a short write of the
    object itself, which the full-disk check after the writers reports }
  OutWrite(f, buf, 0, Length(s));
  sysclose(f);
  if OutWriteShort then
    ErrorNoPos('--rename-globals: short write to ' + path);
end;

procedure LoadFile(const path: AnsiString; var dst: AnsiString);
var f, n, chunk: Integer; i, used: Int64;
begin
  { Staging buffer is the global LoadFileBuf — global rather than a stack local
    because an 8 MB frame here overflowed a default 8 MB stack (FPC
    cold-bootstrap segfaulted in this prologue). Single-use, never re-entered,
    so a shared global is safe.

    Most callers reach PXXStrLoadFile instead: `LoadFile` is intercepted in
    pasparser_stmt.inc as a builtin. But a self-hosted pxx DOES run this body
    on some paths: `pxx --link` crashed here, in the copy loop, on gcc 14's
    1.2 GB libbackend.a while used and LoadFileCap were Integer (the doubling
    passed 2^31). They are Int64 now and each sysread is at most 1 GB.

    LOOPS TO EOF. It used to do ONE sysread of STRING_CAP bytes and keep
    whatever came back, so on the seed path a file over 8 MB compiled as its
    first 8 MB with no diagnostic. A truncated source is the worst shape this
    could have: it usually still parses. The loop ends on n <= 0, so EOF and
    error are both terminal and a read error yields the bytes already taken --
    same as before for that case, and nothing here could distinguish them.
    feature-dynamic-compiler-tables }
  LoadPath := path;
  SetLength(dst, 0);
  f := sysopen(LoadPath, 0);
  if f < 0 then Exit;
  if LoadFileCap = 0 then
  begin
    LoadFileCap := 262144;
    SetLength(LoadFileBuf, LoadFileCap);
  end;
  used := 0;
  repeat
    if used = LoadFileCap then
    begin
      LoadFileCap := LoadFileCap * 2;
      SetLength(LoadFileBuf, LoadFileCap);
    end;
    { sysread takes an Integer count; the buffer and the total are Int64.
      With Integer here a 1.2 GB archive (gcc 14's libbackend.a, linked
      by pxx --link) doubled the capacity past 2^31 and crashed in the copy }
    if LoadFileCap - used > 1073741824 then chunk := 1073741824
    else chunk := Integer(LoadFileCap - used);
    n := sysread(f, LoadFileBuf[used], chunk);
    if n > 0 then used := used + n;
  until n <= 0;
  sysclose(f);
  SetLength(dst, used);
  for i := 0 to used - 1 do
    dst[i + 1] := Chr(LoadFileBuf[i]);
end;

procedure LoadFileCI(const path: AnsiString; var dst: AnsiString);
var realPath: AnsiString;
begin
  LoadInput(path, dst);
  if Length(dst) = 0 then
  begin
    if ResolveCaseInsensitivePath(path, realPath) then
      LoadInput(realPath, dst);
  end;
end;

function GetFilePath(const path: AnsiString): AnsiString;
var i, lastSlash: Integer;
begin
  lastSlash := 0;
  for i := 1 to Length(path) do
  begin
{$ifdef PXX_OS_WINDOWS}
    { a compiler built for Windows: argv[0] and typed paths use '\' too
      (D:\pxx\compiler\pascal26.exe), and its ExeDir finds lib/ through it }
    if (path[i] = '/') or (path[i] = '\') then
{$else}
    if path[i] = '/' then
{$endif}
      lastSlash := i;
  end;
  Result := '';
  if lastSlash > 0 then
  begin
    SetLength(Result, lastSlash);
    for i := 1 to lastSlash do
      Result[i] := path[i];
  end;
end;

function GetFileBaseName(const path: AnsiString): AnsiString;
{ Strip directory and extension: 'test/gui/helloworld/main.lpr' -> 'main'.
  Used to resolve the `*` in $R *.lfm / $R *.res to the current unit. }
var i, lastSlash, lastDot: Integer; s: AnsiString;
begin
  lastSlash := 0; lastDot := 0;
  for i := 1 to Length(path) do
  begin
{$ifdef PXX_OS_WINDOWS}
    if (path[i] = '/') or (path[i] = '\') then lastSlash := i;
{$else}
    if path[i] = '/' then lastSlash := i;
{$endif}
    if path[i] = '.' then lastDot := i;
  end;
  if lastDot <= lastSlash then lastDot := Length(path) + 1;
  s := '';
  for i := lastSlash + 1 to lastDot - 1 do
    AppendChar(s, path[i]);
  Result := s;
end;

procedure NormalizePath(var p: AnsiString);
{ Collapse '.' and '..' segments so resolved unit/include paths are canonical
  in diagnostics and dedup keys. Leading '..' segments of a relative path are
  preserved; '..' at the root of an absolute path stays at the root. Segment
  bounds are tracked as integer offsets into the input, so no string tables. }
var
  keptStart, keptLen: array[0..127] of Integer;
  depth, i, k, segStart, segLen: Integer;
  res: AnsiString;
  isAbs, isDot, isDotDot, popPrev: Boolean;
begin
  isAbs := (Length(p) > 0) and (p[1] = '/');
  depth := 0;
  segStart := 1;
  for i := 1 to Length(p) + 1 do
  begin
    if (i > Length(p)) or (p[i] = '/') then
    begin
      segLen := i - segStart;
      isDot := False; isDotDot := False;
      if segLen = 1 then isDot := p[segStart] = '.';
      if segLen = 2 then
        isDotDot := (p[segStart] = '.') and (p[segStart + 1] = '.');
      if (segLen > 0) and not isDot then
      begin
        if isDotDot then
        begin
          popPrev := False;
          if depth > 0 then
            popPrev := not ((keptLen[depth - 1] = 2) and
                            (p[keptStart[depth - 1]] = '.') and
                            (p[keptStart[depth - 1] + 1] = '.'));
          if popPrev then
            Dec(depth)
          else if not isAbs then
          begin
            { relative path climbing above its start: keep the '..' }
            if depth >= 128 then ErrorNoPos('NormalizePath: path too deep');
            keptStart[depth] := segStart; keptLen[depth] := segLen;
            Inc(depth);
          end;
          { absolute path: '..' at the root is dropped }
        end
        else
        begin
          if depth >= 128 then ErrorNoPos('NormalizePath: path too deep');
          keptStart[depth] := segStart; keptLen[depth] := segLen;
          Inc(depth);
        end;
      end;
      segStart := i + 1;
    end;
  end;
  res := '';
  if isAbs then AppendChar(res, '/');
  for k := 0 to depth - 1 do
  begin
    if k > 0 then AppendChar(res, '/');
    for i := keptStart[k] to keptStart[k] + keptLen[k] - 1 do
      AppendChar(res, p[i]);
  end;
  p := res;
end;

{ ===== -g line markers (Pascal include splice) ================================
  ExpandIncludes splices every `{$I}` into ONE buffer and the lexer numbers
  lines in that buffer, so `info line IRDump` answered "line 61871 of
  compiler.pas" — a real line of the 1001-line file's include-EXPANDED text,
  and the wrong file name for every routine that actually lives in an .inc.

  Same shape, and the same fix, as the C side's
  bug-c-dwarf-lines-index-the-preprocessed-text: emit gcc-style
  `# <line> "<path>"` markers at each splice boundary and let the lexer recover
  the origin (PasLexLineMarker in lexer.inc). Two markers per include — one
  entering the file at its line 1, one resuming the includer at the line after
  the directive — so a marker is an ABSOLUTE anchor and no drift accumulates
  between them.

  Emitted for any source that names itself by passing a non-empty selfPath.

  This was gated on -g until 2026-08-21, which meant that without -g every line
  number after an include was an offset into the SPLICED text and named no real
  line of any file: an error at globtype.pas:800 was reported as `pascal26:1103`
  in an 843-line file, the 303 being fpcdefs.inc's length. -g quietly fixed it,
  which is how it hid — the markers were built for DWARF and the diagnostics
  were getting them by accident. The C side has always emitted its markers
  unconditionally (cpreproc.inc), and this is the Pascal side catching up.
  bug-a-a-parse-error-in-a-used-unit-reports-a-line-in-no-file }
function IncSmallIntStr(n: Integer): AnsiString;
{ Decimal text of a small non-negative int. elfwriter.inc is included before
  cpreproc.inc, so its CPSmallIntStr twin is not in scope here, and this
  dialect surface has no IntToStr. }
var r: AnsiString;
begin
  if n <= 0 then begin IncSmallIntStr := '0'; Exit; end;
  r := '';
  while n > 0 do
  begin
    r := Chr(Ord('0') + (n mod 10)) + r;
    n := n div 10;
  end;
  IncSmallIntStr := r;
end;

procedure IncEmitLineMarker(const path: AnsiString; line: Integer);
{ Append `# <line> "<path>"` on a line of its own. The lexer does not count the
  marker's own newline, so a marker never shifts the numbering it just set. }
begin
  if (Length(IncExpanded) > 0) and (IncExpanded[Length(IncExpanded)] <> #10) then
    AppendChar(IncExpanded, #10);
  AppendString(IncExpanded, '# ');
  AppendString(IncExpanded, IncSmallIntStr(line));
  AppendString(IncExpanded, ' "');
  AppendString(IncExpanded, path);
  AppendString(IncExpanded, '"');
  AppendChar(IncExpanded, #10);
end;

{ The build time for {$I %DATE%} / {$I %TIME%}: YYYY/MM/DD and HH:MM:SS as
  fpc writes them, but in UTC (owner 2026-11-26: "you can keep utc for now";
  fpc's are local time, so the strings differ from fpc's by the zone offset).
  SOURCE_DATE_EPOCH wins when set, as in every reproducible-build toolchain.
  Read once per compilation, so %DATE% and %TIME% agree with each other.
  feature-p-date-and-time-include-macros-in-utc }
var
  PasBuildClockDone: Boolean;
  PasBuildDate, PasBuildTime: AnsiString;

function PasPad2(v: Int64): AnsiString;
begin
  if v < 10 then PasPad2 := '0' + AInt64ToStr(v) else PasPad2 := AInt64ToStr(v);
end;

function PasBuildClock(line: Integer): Boolean;
var t, days, secs, z, era, doe, yoe, y, doy, mp, d, m, rc: Int64;
    env: AnsiString; i: Integer;
    ts: array[0..1] of Int64;
begin
  PasBuildClock := True;
  if PasBuildClockDone then Exit;
  t := -1;
  env := PxxGetEnv('SOURCE_DATE_EPOCH');
  if env <> '' then
  begin
    t := 0;
    for i := 1 to Length(env) do
    begin
      if (env[i] < '0') or (env[i] > '9') then
        ErrorAt(line, 'SOURCE_DATE_EPOCH is not a number of seconds: "' + env + '"');
      t := t * 10 + (Ord(env[i]) - Ord('0'));
    end;
  end
  else
  begin
    ts[0] := 0; ts[1] := 0;
{$ifdef FPC}
    t := FpTime;
    rc := 0;
{$else}
{$if defined(CPUX86_64)}
    rc := __pxxrawsyscall(228, 0, Int64(@ts[0]), 0, 0, 0, 0);   { clock_gettime(CLOCK_REALTIME) }
    if rc = 0 then t := ts[0];
{$elseif defined(CPUAARCH64)}
    rc := __pxxrawsyscall(113, 0, Int64(@ts[0]), 0, 0, 0, 0);
    if rc = 0 then t := ts[0];
{$else}
    rc := -38;
{$endif}
{$endif}
    if (rc <> 0) or (t < 0) then
    begin
      PasBuildClock := False;
      Exit;
    end;
  end;
  { civil-from-days (H. Hinnant's algorithm), proleptic Gregorian }
  days := t div 86400;
  secs := t mod 86400;
  z := days + 719468;
  era := z div 146097;
  doe := z - era * 146097;
  yoe := (doe - doe div 1460 + doe div 36524 - doe div 146096) div 365;
  y := yoe + era * 400;
  doy := doe - (365 * yoe + yoe div 4 - yoe div 100);
  mp := (5 * doy + 2) div 153;
  d := doy - (153 * mp + 2) div 5 + 1;
  if mp < 10 then m := mp + 3 else m := mp - 9;
  if m <= 2 then y := y + 1;
  PasBuildDate := AInt64ToStr(y) + '/' + PasPad2(m) + '/' + PasPad2(d);
  PasBuildTime := PasPad2(secs div 3600) + ':' + PasPad2((secs div 60) mod 60) + ':' + PasPad2(secs mod 60);
  PasBuildClockDone := True;
end;

{ fpc's `{$I %NAME%}` compile-time info macro: the STRING it expands to, as
  fpc 3.2.2 answers it (measured, see the ticket's table). `nm` is the name
  without the percent signs, `selfPath` the file the directive sits in, `line`
  its line there. %DATE% and %TIME% come from PasBuildClock (UTC, or
  SOURCE_DATE_EPOCH); where no clock can be read they are REFUSED, never left
  at 0: this used to compile `const d = ;` as the Integer 0 with no word.
  bug-p-compile-time-info-macros-are-not-implemented-and-silently-yield-zero }
function PasInfoMacro(const nm, selfPath: AnsiString; line: Integer): AnsiString;
var k, slash: Integer; v: AnsiString;
begin
  v := '';
  if CaseEqual(nm, 'FILE') then
  begin
    slash := 0;
    for k := 1 to Length(selfPath) do
      if selfPath[k] = '/' then slash := k;
    for k := slash + 1 to Length(selfPath) do AppendChar(v, selfPath[k]);
  end
  else if CaseEqual(nm, 'LINE') then
    v := IncSmallIntStr(line)
  else if CaseEqual(nm, 'FPCVERSION') then
    v := '3.2.2'                     { the dialect pxx follows; same as VER3_2_2 under --mimic-fpc }
  else if CaseEqual(nm, 'FPCTARGET') or CaseEqual(nm, 'FPCTARGETCPU') then
  begin
    case TargetArch of
      TARGET_X86_64:  v := 'x86_64';
      TARGET_I386:    v := 'i386';
      TARGET_AARCH64: v := 'aarch64';
      TARGET_ARM32:   v := 'arm';
      TARGET_XTENSA:  v := 'xtensa';
      TARGET_RISCV32: v := 'riscv32';
      TARGET_WASM32:  v := 'wasm32';
    else
      v := TargetArchName(TargetArch);
    end;
  end
  else if CaseEqual(nm, 'FPCTARGETOS') then
  begin
    if TargetPlatform = PLATFORM_ESP then v := 'FreeRTOS'
    else if TargetPlatform = PLATFORM_WASI then v := 'WASI'
    else
      case TargetKernel of
        KERNEL_FREEBSD:   v := 'FreeBSD';
        KERNEL_OPENBSD:   v := 'OpenBSD';
        KERNEL_NETBSD:    v := 'NetBSD';
        KERNEL_DRAGONFLY: v := 'DragonFly';
        KERNEL_MINIX:     v := 'Minix';
        KERNEL_WINDOWS:   v := 'Win64';
      else
        v := 'Linux';
      end;
  end
  else if CaseEqual(nm, 'DATE') or CaseEqual(nm, 'TIME') then
  begin
    if not PasBuildClock(line) then
      ErrorAt(line, 'the include macro %' + nm + '% needs the build time, and this build of '
                 + 'pxx cannot read a clock here; set SOURCE_DATE_EPOCH');
    if CaseEqual(nm, 'DATE') then v := PasBuildDate else v := PasBuildTime;
  end
  else
  begin
    { fpc: any other name is that ENVIRONMENT variable, '' plus a warning when unset. }
    v := PxxGetEnv(nm);
    if v = '' then
      WarnAt(line, 'Include environment "' + nm + '" not found in environment');
  end;
  PasInfoMacro := v;
end;

procedure ExpandIncludes(var src: AnsiString; const baseDir, selfPath: AnsiString);
{ Replace active dollar-include directives with file contents, RECURSIVELY: an
  include inside an include is ordinary Pascal and FPC expands it, so we must
  too. Until 2026-08-20 this ran one level deep and a nested directive was left
  in the text, where the lexer skipped it as an unknown directive — a silent
  drop that compiled a DIFFERENT program than FPC did from the same source
  (bug-a-a-nested-include-is-silently-dropped).

  Recursion, not a re-scan of the result: the -g line markers name the file a
  line came from, and a second pass over already-spliced text would attribute
  the inner file's lines to the outer one. Recursing lets each file emit its own
  markers, which is why the splice below saves and restores the two module-level
  buffers rather than making the pass re-entrant on globals.

  Conditional directives remain in the text for the real lexer pass; this
  pre-pass only simulates enough state to avoid loading includes from inactive
  branches.

  selfPath is the path of `src` itself, used to name it in the -g line markers
  above. Pass '' to suppress markers entirely: a Pascal UNIT is deliberately
  left out of the line table (see the DbgMarkTokFile note in dbg_filetable.inc — the
  RTL would swamp it), and a marker is exactly what would opt it back in. }
var
  i, j, k, incDi, closePos, macEnd, savedMacroCount, condCount, savedDefineCount, savedDefineCharLen: Integer;
  markLine, markPos: Integer;   { -g: line of src at markPos, both advance forward only }
  wantMarkers: Boolean;
  fname, command, name, exprSource: AnsiString;
  incNested, incDir, savedExpanded: AnsiString;   { see the recursive splice below }
  macName, macVal: AnsiString; macLine: Integer;   { a {$I %MACRO%} expansion (PasInfoMacro) }
  cond, active, outermost, savedNestedComments, optOn: Boolean;
  savedCondQuiet: Boolean;
  condParent, condActive, condTaken: array[0..MAX_PAS_CONDS-1] of Boolean;
  savedDefineActive: array[0..MAX_PAS_DEFINES-1] of Boolean;
  savedDefineHasValue: array[0..MAX_PAS_DEFINES-1] of Boolean;
  savedDefineValue: array[0..MAX_PAS_DEFINES-1] of Int64;
{$ifdef FPC}
  c: Char;
{$else}
  c: Integer;
{$endif}
  fullPath: AnsiString;
begin
  { THE DEFINE TABLE IS SAVED AND RESTORED ONLY BY THE OUTERMOST CALL, and the
    per-nesting-level rollback this replaces was a real bug: an include's
    {$DEFINE} is part of the INCLUDER's textual state, not a scope of its own,
    and FPC has no such rollback.

    What it cost (bug-p-a-define-set-in-an-include-is-invisible-to-the-includers-
    own-include-selection, found by frankD while landing {$CLAIM}): the classic
    config-include pattern lost BOTH arms, silently.

      <$I setsdef.inc>        (it holds  <$DEFINE FROM_CONFIG_INC> )
      <$IFDEF FROM_CONFIG_INC> <$I yes.inc> <$ELSE> <$I no.inc> <$ENDIF>

    (Angle brackets, not braces: this pass is a raw text scan, and spelling the
    example literally cost a build here -- see the brace-comment scanner far
    below, whose missing NestedComments arm that failure exposed and which is
    now fixed. Braces would work today; angle brackets do not depend on it.)

    This pass rolled the define back when setsdef.inc finished, so it spliced
    the ELSE arm and left the yes-arm include unexpanded. The LEXER then walked
    the result, where the DEFINE now sits INLINE, so it took the yes arm --
    whose body nobody had expanded. Neither arm's content reached the program
    and nothing errored, because each pass was self-consistent and they merely
    disagreed. FPC prints `include saw the define`; pxx printed nothing.

    `outermost` and not simply "always keep": the outermost restore is what
    isolates one compilation unit from the next, which is the whole reason
    {$CLAIM} had to be invented. IncExpandDepth is already maintained around the
    recursive splice below, so it is exactly the discriminator wanted -- a unit's
    own ExpandIncludes runs at depth 0 and still gets its rollback. }
  outermost := IncExpandDepth = 0;
  savedNestedComments := NestedComments;
  savedDefineCount := PasDefineCount;
  savedMacroCount := PasMacroCount;
  savedDefineCharLen := PasDefineCharLen;
  for k := 0 to MAX_PAS_DEFINES - 1 do
  begin
    savedDefineActive[k] := PasDefineActive[k];
    savedDefineHasValue[k] := PasDefineHasValue[k];
    savedDefineValue[k] := PasDefineValue[k];
  end;
  condCount := 0;
  active := True;
  SetLength(IncExpanded, 0);
  wantMarkers := Length(selfPath) > 0;
  markLine := 1;
  markPos := 1;
  { Name the source from its very first token, so a diagnostic in the text
    BEFORE any include still knows which file it is in. Without this the first
    range only starts at the first splice, and everything above it inherits
    whatever file was marked last — which, for a `uses`d unit, is the previous
    unit. Sets SrcLine := 1, which it already is, so numbering is untouched. }
  if wantMarkers then IncEmitLineMarker(selfPath, 1);
  i := 1;
  while i <= Length(src) do
  begin
    { The paren-star spelling of a directive: rewritten in place, at the same
      width, so this pass and the lexer both read the brace form.
      bug-p-a-paren-star-directive-is-taken-for-a-comment }
    if (i + 2 <= Length(src)) and (src[i] = '(') and (src[i + 1] = '*') and (src[i + 2] = '$') then
    begin
      k := i + 3;
      while (k < Length(src)) and not ((src[k] = '*') and (src[k + 1] = ')')) do Inc(k);
      if k < Length(src) then
      begin
        src[i] := ' '; src[i + 1] := '{';
        src[k] := '}'; src[k + 1] := ' ';
        AppendChar(IncExpanded, ' ');
        Inc(i);
      end;
    end;
    if (i < Length(src)) and (src[i] = '{') and (src[i + 1] = '$') then
    begin
      j := i + 2;
      while (j <= Length(src)) and (src[j] in [' ', #9, #13, #10]) do Inc(j);
      command := '';
      while (j <= Length(src)) and
            (src[j] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) do
      begin
        AppendChar(command, src[j]);
        Inc(j);
      end;
      while (j <= Length(src)) and (src[j] in [' ', #9, #13, #10]) do Inc(j);
      name := '';
      k := j;
      while (k <= Length(src)) and
            (src[k] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) do
      begin
        AppendChar(name, src[k]);
        Inc(k);
      end;
      closePos := j;
      while (closePos <= Length(src)) and (src[closePos] <> '}') do Inc(closePos);
      if CaseEqual(command, 'define') then
      begin
        macEnd := PasMacroEndAt(src, k);
        if macEnd > closePos then
        begin
          { the directives in a macro's text are the macro's }
          if active then
          begin
            PasDefine(name);
            PasSetDefineText(name, PasMacroTextAt(src, k));
          end;
          AppendRange(IncExpanded, src, i, macEnd);
          i := macEnd + 1;
          Continue;
        end;
      end;
      if closePos > Length(src) then ErrorNoPos('unterminated Pascal directive during include expansion');

      if CaseEqual(command, 'ifdef') or CaseEqual(command, 'ifndef') or
         CaseEqual(command, 'if') or CaseEqual(command, 'ifopt') then
      begin
        if condCount >= MAX_PAS_CONDS then ErrorNoPos('include conditional nesting overflow');
        cond := False;
        if CaseEqual(command, 'ifopt') then
        begin
          { SAME ANSWER AS THE REAL LEXER, from the same function. This read
            `cond := False` with a comment saying compiler option switches are
            not modelled -- the identical stale line ParseFactorCore's copy
            carried, left behind when that one was fixed. It is the second path
            that stayed broken, and here it is WORSE than choosing the wrong
            arm: this pre-pass decides whether an include is LOADED, so a
            dollar-I inside a true dollar-IFOPT arm was dropped from the text,
            the real lexer then took that arm and found nothing in it, and
            neither arm ran. No diagnostic. Measured 2026-09-05 with R+ then
            IFOPT R+ around an include: fpc printed the included line, we
            printed nothing at all.

            RESIDUAL, and it is why the probe above still fails: this pass does
            not track switch DIRECTIVES, only defines, so a dollar-R-plus
            written in the source above the dollar-IFOPT is invisible here and
            the letter answers at its command-line/default state. Six of the
            eight letters we model default ON (C I Z G J X) and are therefore
            fixed by this; R and Q default off and agree with the old answer
            anyway. bug-p-ifopt-is-hardwired-false-so-the-wrong-arm-compiles

            An unmodelled letter keeps branching OFF rather than flipping to
            ON: loading an include from an arm that should be dead is not free
            -- a missing file is a hard error even in a dead branch (measured),
            so guessing ON would trade a silent drop for a spurious refusal. }
          if not PasIfOptState(name, optOn) then cond := False
          else if (k <= Length(src)) and (src[k] = '-') then cond := not optOn
          else cond := optOn;
        end
        else if CaseEqual(command, 'if') then
        begin
          { Inactive branches need only nesting bookkeeping (FPC semantics):
            don't evaluate $IF expressions inside a dead region. }
          if active then
          begin
            exprSource := '';
            for k := j to closePos - 1 do AppendChar(exprSource, src[k]);
            { QUIET: this pass runs before a single token exists (measured:
              TokCount = 0 here), so any question whose answer lives in the
              token stream -- declared(), a source `const`, sizeof of a
              source type alias -- is unanswerable NOW and answerable in the
              real lex that follows. Halting here would refuse the file over a
              question the compiler is about to answer correctly. See
              PasCondQuiet in paslexer.inc for the residual this trades for. }
            savedCondQuiet := PasCondQuiet;
            PasCondQuiet := True;
            cond := EvalPasCondExprText(exprSource);
            PasCondQuiet := savedCondQuiet;
          end;
        end
        else
        begin
          cond := PasDefineExists(name);
          if CaseEqual(command, 'ifndef') then cond := not cond;
        end;
        condParent[condCount] := active;
        condActive[condCount] := active and cond;
        condTaken[condCount] := active and cond;
        active := condActive[condCount];
        Inc(condCount);
      end
      else if CaseEqual(command, 'elseif') then
      begin
        if condCount = 0 then ErrorNoPos('unexpected elseif directive during include expansion');
        k := condCount - 1;
        cond := False;
        { Evaluate only when this branch could fire (parent active, no branch
          taken yet) — a dead $ELSEIF may use syntax we cannot evaluate. }
        if condParent[k] and not condTaken[k] then
        begin
          exprSource := '';
          for k := j to closePos - 1 do AppendChar(exprSource, src[k]);
          savedCondQuiet := PasCondQuiet;   { same pre-pass, same reason }
          PasCondQuiet := True;
          cond := EvalPasCondExprText(exprSource);
          PasCondQuiet := savedCondQuiet;
          k := condCount - 1;
        end;
        condActive[k] := condParent[k] and not condTaken[k] and cond;
        if condActive[k] then condTaken[k] := True;
        active := condActive[k];
      end
      else if CaseEqual(command, 'else') then
      begin
        if condCount = 0 then ErrorNoPos('unexpected else directive during include expansion');
        k := condCount - 1;
        condActive[k] := condParent[k] and not condTaken[k];
        condTaken[k] := True;
        active := condActive[k];
      end
      else if CaseEqual(command, 'endif') or CaseEqual(command, 'ifend') then
      begin
        if condCount = 0 then ErrorNoPos('unexpected endif directive during include expansion');
        Dec(condCount);
        if condCount = 0 then active := True
        else active := condActive[condCount - 1];
      end
      else if active and CaseEqual(command, 'define') then
      begin
        PasDefine(name);
        PasSetDefineText(name, PasMacroTextAt(src, k));   { of a text on one line: see macEnd }
      end
      else if active and CaseEqual(command, 'claim') then
        { PasDefine, NOT PasClaim — deliberately, and it is the whole reason this
          arm exists rather than being left out. Every source file is walked
          TWICE: once here, to resolve which {$include}s to follow, and again by
          the lexer over the expanded text. A durable claim taken on the first
          walk is still held on the second, so the unit's own
          `{$IFNDEF C} {$CLAIM C} {$DEFINE I_WON} {$ENDIF}` takes the ELSE arm
          when the lexer arrives and NOBODY ever sets I_WON — the documented
          claim-and-skip pattern defeating itself. Measured, first cut of
          feature-p-defineglobal-a-define-that-crosses-unit-boundaries: unit `a`
          printed "stood down" with no other claimant in the program.
          This pass is a PREVIEW; its define table is snapshotted and rolled back
          at the bottom of this routine, so defining the name here gives an
          {$IFDEF} later in the same expansion the right answer and leaves the
          durable claim to the one authoritative walk. }
        PasDefine(name)
      else if active and CaseEqual(command, 'undef') then
        PasUndefine(name)
      else if active and CaseEqual(command, 'mode') then
        { COMMENT NESTING IS MODE-DEPENDENT, so this pass has to track it or its
          brace scanner below reads a comment the LEXER will read differently.
          Delphi mode turns nesting off; everything else has it on, which is the
          real fpc 3.2.2 default. Measured 2026-09-04: without this arm a
          {$MODE DELPHI} source whose comment holds an unmatched open-brace had
          its following {$I} swallowed as comment text by this pass while fpc
          and the lexer both expanded it -- `undefined variable` from a file
          that compiles under fpc. The lexer sets the same two globals from its
          own {$mode}; we restore ours at the outermost exit so a source without
          a mode directive still meets PasInitDefines' default. }
        NestedComments := not ModeReadsAsDelphi(name)
      else if active and CaseEqual(command, 'nestedcomments') then
      begin
        if CaseEqual(name, 'on') then NestedComments := True
        else if CaseEqual(name, 'off') then NestedComments := False;
      end;

      if active and (CaseEqual(command, 'include') or CaseEqual(command, 'i')) then
      begin
        fname := '';
        while (j <= Length(src)) and (src[j] <> '}') and (src[j] <> #10) do
        begin
          c := src[j];
          { Windows-style separators in include paths ({$I inc\foo.inc} —
            rtl-generics writes them) resolve on unix like FPC does:
            translate to '/'. }
{$ifdef FPC}
          if c = '\' then c := '/';
          if (c <> '''') and (c <> '"') and (c <> ' ') then AppendChar(fname, c);
{$else}
          if c = 92 then c := 47;
          if (c <> 39) and (c <> 34) and (c <> 32) then AppendChar(fname, Chr(c));
{$endif}
          Inc(j);
        end;
        if (Length(fname) >= 2) and (fname[1] = '%') and
           (fname[Length(fname)] = '%') and (j <= Length(src)) then
        begin
          { `{$I %MACRO%}`: fpc's compile-time info macro, expanded HERE to the
            quoted string literal it stands for (PasInfoMacro). The lexer never
            had a handler for it, so leaving it "for the lexer" compiled
            `const d = ;` as 0. }
          macName := '';
          for k := 2 to Length(fname) - 1 do AppendChar(macName, fname[k]);
          macLine := 1;
          for k := 1 to i - 1 do
            if src[k] = #10 then Inc(macLine);
          macVal := PasInfoMacro(macName, selfPath, macLine);
          AppendChar(IncExpanded, '''');
          for k := 1 to Length(macVal) do
          begin
            if macVal[k] = '''' then AppendChar(IncExpanded, '''');
            AppendChar(IncExpanded, macVal[k]);
          end;
          AppendChar(IncExpanded, '''');
          i := j + 1;                   { past the closing brace }
        end
        else if ((Length(fname) > 0) and ((fname[1] = '+') or (fname[1] = '-')) and
                 ((Length(fname) = 1) or (fname[2] = ',') or (fname[2] = ' '))) or
           ((Length(fname) > 0) and (fname[1] = '%')) then
        begin
          { NOT an include: `{$I+}` / `{$I-,R-}` IO-checking switches -- leave them
            in the text for the lexer (the hard miss-error below must not fire
            on them). A malformed macro with no closing percent sign stays
            here too. }
          AppendChar(IncExpanded, src[i]);
          Inc(i);
        end
        else if (Length(fname) > 0) and (j <= Length(src)) then
        begin
          if fname[1] = '/' then
            fullPath := fname
          else
          begin
            fullPath := baseDir;
            for k := 1 to Length(fname) do AppendChar(fullPath, fname[k]);
          end;
          NormalizePath(fullPath);
          LoadFileCI(fullPath, IncIncluded);
          { Search the -Fi include roots after the including file's dir
            (FPC order). A miss everywhere is a hard error — the old silent
            drop compiled with silently different configuration
            (bug-pascal-include-search-silent-miss). Empty content doubles as
            the miss signal, so a genuinely empty include file also errors;
            an empty include is a no-op, put a comment in it if one is real. }
          if (Length(IncIncluded) = 0) and (fname[1] <> '/') then
            for incDi := 0 to PasIncDirCount - 1 do
            begin
              fullPath := PasIncDirs[incDi];
              for k := 1 to Length(fname) do AppendChar(fullPath, fname[k]);
              NormalizePath(fullPath);
              LoadFileCI(fullPath, IncIncluded);
              if Length(IncIncluded) > 0 then Break;
            end;
          if Length(IncIncluded) = 0 then
          begin
            ErrorIdent := fname;
            ErrorNoPos('cannot open include file');
          end;
          { Expand the includes INSIDE this file before splicing it in. The
            recursive call reuses IncExpanded/IncIncluded (they are module-level
            buffers, not locals), so hand it copies and put ours back after. }
          incNested := IncIncluded;
          savedExpanded := IncExpanded;
          incDir := '';
          for k := Length(fullPath) downto 1 do
            if fullPath[k] = '/' then
            begin
              AppendRange(incDir, fullPath, 1, k);
              Break;
            end;
          if Length(incDir) = 0 then incDir := baseDir;
          Inc(IncExpandDepth);
          if IncExpandDepth > MAX_INC_DEPTH then
          begin
            ErrorIdent := fname;
            ErrorNoPos('include nesting too deep (circular include?)');
          end;
          if wantMarkers then
            ExpandIncludes(incNested, incDir, fullPath)
          else
            ExpandIncludes(incNested, incDir, '');
          Dec(IncExpandDepth);
          IncExpanded := savedExpanded;
          IncIncluded := incNested;
          if wantMarkers then
          begin
            { The included text starts at ITS line 1; afterwards the includer
              resumes at the line the directive's closing brace sits on. }
            IncEmitLineMarker(fullPath, 1);
            AppendString(IncExpanded, IncIncluded);
            while markPos <= j do
            begin
              if src[markPos] = #10 then Inc(markLine);
              Inc(markPos);
            end;
            IncEmitLineMarker(selfPath, markLine);
          end
          else
            AppendString(IncExpanded, IncIncluded);
          i := j + 1;
        end
        else
        begin
          AppendChar(IncExpanded, src[i]);
          Inc(i);
        end;
      end
      else
      begin
        AppendChar(IncExpanded, src[i]);
        Inc(i);
      end;
    end
    else
    begin
      k := i;
      while k <= Length(src) do
      begin
        if (k < Length(src)) and (src[k] = '{') and (src[k + 1] = '$') then
          Break;                            { real directive boundary }
        if (k > i) and (k + 2 <= Length(src)) and (src[k] = '(') and (src[k + 1] = '*') and
           (src[k + 2] = '$') then Break;
        if src[k] = #39 then
        begin
          { String literal: a "{$...}" inside it is text, not a directive (an
            unterminated literal ends at the newline, like the lexer). }
          Inc(k);
          while (k <= Length(src)) and (src[k] <> #39) and (src[k] <> #10) do Inc(k);
          if k <= Length(src) then Inc(k);   { the closing quote / the newline }
        end
        else if (src[k] = '/') and (k < Length(src)) and (src[k + 1] = '/') then
        begin
          { Line comment: inert to the end of the line. }
          while (k <= Length(src)) and (src[k] <> #10) do Inc(k);
        end
        else if (src[k] = '(') and (k < Length(src)) and (src[k + 1] = '*') then
        begin
          { Paren-star comment: EVERYTHING inside — including {$...} directives
            — is comment text, mirroring the lexer's paren-star scanner (same-type
            nesting per NestedComments; braces are delimiter-inert). Without
            this, commented-out directive examples were expanded: ZenGL's
            zgl_gltypeconst C-junk block and Synapse jedi.inc's doc comment
            killed every unit (bug-pascal-directive-inside-paren-star-comment). }
          j := 1;
          Inc(k, 2);
          while (k <= Length(src)) and (j > 0) do
          begin
            if (src[k] = '*') and (k < Length(src)) and (src[k + 1] = ')') then
            begin Dec(j); Inc(k, 2); end
            else if NestedComments and (src[k] = '(') and (k < Length(src)) and
                    (src[k + 1] = '*') then
            begin Inc(j); Inc(k, 2); end
            else
              Inc(k);
          end;
        end
        else if src[k] = '{' then
        begin
          { Brace comment: skip to its matching close-brace. Nests on an inner
            open-brace under NestedComments, and ALWAYS on a directive-looking
            open-brace-dollar so its close-brace does not end the comment early
            and its directive text is not taken for a real one. The comment is
            still copied through for the real lexer pass.

            The NestedComments half is the SIBLING ARM of lexer.inc's brace
            scanner and was missing until 2026-09-04, so the two walks disagreed
            about where a comment ends. Only a comment nested TWO deep shows it:
            the inner plain open-brace was not counted, so its close-brace
            decremented a level it never opened and this pass left the comment
            early -- while the lexer, which counts it, did not.

              { a { b <$DEFINE Q> } <$IFDEF Q> <$I yes.inc> <$ELSE> <$I no.inc> <$ENDIF> }

            (angle brackets: this pass is a raw text scan and a real one here
            would be expanded out of this comment.) Everything from the second
            close-brace on was read as live directives by THIS pass and as
            comment text by the lexer, so pxx tried to open no.inc from inside a
            comment and failed the build; fpc 3.2.2 compiles it. Found by
            writing such a comment in this very procedure. }
          j := 1;
          Inc(k);
          while (k <= Length(src)) and (j > 0) do
          begin
            if (src[k] = '{') and
               (NestedComments or
                ((k < Length(src)) and (src[k + 1] = '$'))) then Inc(j)
            else if src[k] = '}' then Dec(j);
            Inc(k);
          end;
        end
        else
          Inc(k);
      end;
      AppendRange(IncExpanded, src, i, k - 1);
      i := k;
    end;
  end;
  if condCount <> 0 then ErrorNoPos('unterminated conditional directive during include expansion');
  if outermost then
  begin
    NestedComments := savedNestedComments;
    PasDefineCount := savedDefineCount;
    PasMacroCount := savedMacroCount;
    PasDefineCharLen := savedDefineCharLen;
    for k := 0 to MAX_PAS_DEFINES - 1 do
    begin
      PasDefineActive[k] := savedDefineActive[k];
      PasDefineHasValue[k] := savedDefineHasValue[k];
      PasDefineValue[k] := savedDefineValue[k];
    end;
  end;
  src := IncExpanded;
end;
