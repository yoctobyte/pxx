{ SPDX-License-Identifier: MPL-2.0 }
{ ===== RTTI emission (Phase 1: published-only, streaming-grade) =====

  Emits, for every class with >=1 published member, a compile-time RTTI blob
  into Data[], plus a name->RTTI registry. Layout is OUR own (see defs.inc
  RTTI_* constants); the public reflection API (Phase 2) puts TypInfo names on
  top of it. Cross-references between blobs use AddDataPtrFix (data->data);
  method/proc code addresses use MethodFixups (patched to runtime addresses at
  link time), exactly as the VMT does.

  proto-unit shape:
    needs:  UCls*/UFld*/UMth*/UProp* tables, UClsVMTOffset, UClsSize_,
            Find*/InternStr/Strs/DataPut*/AddDataPtrFix/MethodFixups
    provides: EmitRTTI, EmitPySignatures, DumpRTTITables

  This file is included after elfwriter.inc (DataPut*/PatchDataU64 live there)
  and is driven once from the main program after parsing. }

procedure EmitLayoutRTTI; forward;

function FieldIsDynHandleSlots(fi: Integer): Boolean;
{ Does this field hold dynamic-array HANDLES -- one (`array of T`) or a fixed
  run of them (`array[1..3] of TDyn`, UFldElemDynDepth)? The descriptor writers
  and the managed-record gate ask this one question; the second shape is a
  kind-2 member whose arrCount is the fixed length, which the runtime walk
  already strides at pointer size.
  bug-p-a-record-field-of-a-named-fixed-array-of-dynamic-arrays-loses-its-element-depth }
begin
  FieldIsDynHandleSlots := UFldIsArray[fi] and
    ((UFldArrLen[fi] = -1) or (UFldElemDynDepth[fi] > 0));
end;

function FieldHandleDynDepth(fi: Integer): Integer;
{ The nesting of each handle FieldIsDynHandleSlots describes. }
begin
  if UFldElemDynDepth[fi] > 0 then FieldHandleDynDepth := UFldElemDynDepth[fi]
  else FieldHandleDynDepth := UFldDynDepth[fi];
end;

function FieldIsManaged(fi: Integer): Boolean;
begin
  FieldIsManaged := False;
  if UFldTk[fi] = Ord(tyAnsiString) then FieldIsManaged := True
  else if FieldIsDynHandleSlots(fi) then FieldIsManaged := True
  else if (UFldTk[fi] = Ord(tyRecord)) and RecordHasManagedFields(UFldRec_[fi]) then FieldIsManaged := True;
end;

function FieldIsComInterface(fi: Integer): Boolean;
{ A COM/ARC interface field (tyRecord whose rec is a COM interface): a
  refcounted handle. Used only for CLASS layout descriptors (member kind 4),
  where the release runs OUTSIDE the heap lock — the record path stays a benign
  leak pending a reentrant heap lock
  (bug-a-class-managed-fields-not-finalized-on-destroy). A CORBA interface
  field is NOT managed (plain pointer, no lifetime coupling). }
var fci: Integer;
begin
  FieldIsComInterface := False;
  if UFldTk[fi] <> Ord(tyRecord) then Exit;
  { a FIXED array of them is one member with a count; a dynamic one is kind 2.
    bug-a-a-record-with-an-array-of-interfaces-leaks-them-and-a-copy-shares-them }
  if FieldIsDynHandleSlots(fi) then Exit;
  if UFldRec_[fi] < REC_UCLASS_BASE then Exit;
  fci := UFldRec_[fi] - REC_UCLASS_BASE;
  if (fci >= 0) and (fci < UClsCount) and UClsIsInterface[fci] and UClsIsComInterface[fci] then
    FieldIsComInterface := True;
end;

function FieldSlotIsWalkable(fi: Integer): Boolean;
{ Is this field a Variant/promo SLOT the record walk can stride over -- i.e. a
  scalar, or a FIXED-length array of them?

  A DYNAMIC array is excluded because it is already a member by another route:
  FieldIsManaged says True for it, the chain gives it kind 2, and its element
  kind comes from ManagedElemKind via the dyn descriptor. Counting it here as
  well would describe one field twice.

  A FIXED array needs nothing new. The mKind chain already lands it on the
  matching scalar arm, and arrCount beside it carries the length -- exactly how
  a fixed array of AnsiString has always been walked ("arrCount carries its
  length and the walk strides by pointer size", in the chain's own comment).
  Kinds 5 and 7 stride by 16 and by typeRef respectively, so the same applies.

  This was scalar-only until it was measured, and the gap was the biggest of the
  family -- 1000 trips, `record ARR; s: AnsiString`, live blocks:

    array[0..3] of Variant, plain local          3799 -> 6
    array[0..3] of PromoInt, plain local         3860 -> 8
    array[0..3] of Variant, in a dyn array      11398 -> 9
    array[0..3] of PromoInt, in a dyn array     11110 -> 12

  THE ARRAY AS ITS OWN LOCAL WAS ALWAYS CLEAN, and so was the record when the
  array was its ONLY member -- so both obvious probes report success. It takes a
  SECOND managed member, which is what makes the record managed and switches its
  finalization from direct field-by-field scope exit to the descriptor walk. The
  walk then omits whatever it cannot describe. Becoming managed LOSES coverage
  for an undescribed member, which is the opposite direction from the gate bug
  in RecordHasManagedFieldsDepth2 and the reason this survived it. }
begin
  FieldSlotIsWalkable := not FieldIsDynHandleSlots(fi);
end;

function RecordDescMember(fi: Integer): Boolean;
{ RECORD-descriptor member predicate: the string/dynarray/nested-record members
  PXXRecordRetain/Release walk under the heap lock, PLUS COM interface members
  (kind 4), which PXXRecordRetainIntf/ReleaseIntf walk BEFORE it is taken. One
  descriptor, two walks split by lock discipline — the same split a CLASS layout
  descriptor has always had. bug-a-a-record-copy-does-not-retain-an-interface-field }
begin
  RecordDescMember := FieldIsManaged(fi) or FieldIsComInterface(fi) or
    { ...plus a scalar Variant field (kind 5), for the reason ClassFieldNeedsFinal
      below gives for carrying the same arm: the variant slot can hold a managed
      string, a promo or a refcounted object, and PXXRecordRelease already clears
      it via PXXVarClear. Extended HERE and not in FieldIsManaged deliberately —
      that predicate also selects CODEGEN PATHS, and widening it flips records
      with variant fields into the managed-record paths wholesale, which is the
      much broader change that comment warns about. This one only decides who
      becomes a descriptor member.

      Measured, dyn array of `record v: Variant; s: AnsiString`, 1000 trips of 8:
      live=7357 before, and the variants were the survivors -- the string member
      was walked and freed, the variant member was not in the descriptor at all.

      SCOPE, AS OF a544cab70: this used to reach only a record that was
      ALREADY managed by virtue of some other member, and `record v: Variant;
      end` alone stayed broken at live=7708 because RecordHasManagedFields did
      not count a variant. That gate now counts one, so the record is managed,
      ManagedElemKind answers for the element, and a walk exists for this
      descriptor to serve. The old wording is corrected rather than deleted
      because the two halves are separable and a reader needs to know which one
      they are looking at: this predicate decides who is DESCRIBED, the gate
      decides whether anything is WALKED, and describing a member is useless
      until the record is walked at all. }
    ((UFldTk[fi] = Ord(tyVariant)) and FieldSlotIsWalkable(fi)) or
    { ...and a PROMOTABLE INT member (kind 7), whose heap tier owns an
      AnsiString payload exactly as a variant's does. Same reasoning as the
      variant arm above and the same containment: RecordDescMember, never
      FieldIsManaged. A FIXED `array[0..N] of PromoInt` MEMBER is covered too,
      via FieldSlotIsWalkable -- it was the largest leak of the family and its
      measurements are in that function's header. }
    (TypeIsPromoInt(IntToTypeKind(UFldTk[fi])) and FieldSlotIsWalkable(fi));
end;

function ClassFieldNeedsFinal(fi: Integer): Boolean;
{ CLASS-descriptor member predicate: everything the record path manages, plus
  COM interface fields (kind 4) and Variant fields (kind 5 — a variant slot can
  hold a managed string, a promo, or a refcounted NilPy object; the walker
  clears it via PXXVarClear on finalize, feature-nilpy-object-reclamation).
  CLASS descriptors only on purpose: extending FieldIsManaged itself would
  flip records with variant fields into the managed-record codegen paths,
  a much broader change than destroy-time finalize. }
begin
  ClassFieldNeedsFinal := FieldIsManaged(fi) or FieldIsComInterface(fi) or
    ((UFldTk[fi] = Ord(tyVariant)) and FieldSlotIsWalkable(fi)) or
    { A promo field's heap tier owns an AnsiString payload, so a class holding
      one must release it on finalize for the same reason it releases a variant
      (kind 7). }
    (TypeIsPromoInt(IntToTypeKind(UFldTk[fi])) and FieldSlotIsWalkable(fi)) or
    { NilPy only: class-typed fields are refcounted bindings (kind 6) —
      released on finalize so a dying instance drops its children. In Pascal
      mode a class field is a manual-lifetime pointer and stays out. }
    (isNilPy and (UFldTk[fi] = Ord(tyClass)) and not UFldIsArray[fi]);
end;

function RecordManagedFieldCount(ci: Integer): Integer;
var base, cnt, i, managed: Integer;
begin
  managed := 0;
  base := UClsFBase[ci];
  cnt := UClsFCount[ci];
  for i := 0 to cnt - 1 do
  begin
    if RecordDescMember(base + i) then Inc(managed);
  end;
  RecordManagedFieldCount := managed;
end;

function TokSliceStr(off, len: Integer): AnsiString;
{ Build a real string from a name slice in TokChars (self-host safe: AppendChar). }
var s: AnsiString; i: Integer;
begin
  s := '';
  i := 0;
  while i < len do
  begin
    AppendChar(s, TokChars[off + i]);
    Inc(i);
  end;
  TokSliceStr := s;
end;

function ClassImplementsGuidedInterface(ci: Integer): Boolean;
{ True if this class (or an ancestor) has an IMT for an interface that carries a
  GUID. Such a class needs an RTTI header even with NO published members, because
  TObject.GetInterface reaches its interface table through that header — without
  this a plain `class(TObject, IFoo)` would be invisible to a GUID lookup. }
var i, curr: Integer;
begin
  ClassImplementsGuidedInterface := False;
  curr := ci;
  while curr >= 0 do
  begin
    for i := 0 to IMTCount - 1 do
      if (IMTClass[i] = curr) and UClsHasGuid[IMTIntf[i]] then
      begin
        ClassImplementsGuidedInterface := True;
        Exit;
      end;
    curr := UClsParent[curr];
  end;
end;

function ClassHasPublished(ci: Integer): Boolean;
{ True if this class OR any ancestor declares a published member. A class that
  only inherits published members is still streamable (GetClass must find it),
  so it needs an RTTI header too. }
var base, cnt, i, curr: Integer;
begin
  ClassHasPublished := False;
  curr := ci;
  while curr >= 0 do
  begin
    base := UClsFBase[curr]; cnt := UClsFCount[curr];
    for i := 0 to cnt - 1 do
      if UFldPub[base + i] = 1 then begin ClassHasPublished := True; Exit; end;
    base := UClsMBase[curr]; cnt := UClsMCount[curr];
    for i := 0 to cnt - 1 do
      if UMthPub[base + i] = 1 then begin ClassHasPublished := True; Exit; end;
    base := UClsPBase[curr]; cnt := UClsPCount[curr];
    for i := 0 to cnt - 1 do
      if UPropPub[base + i] = 1 then begin ClassHasPublished := True; Exit; end;
    curr := UClsParent[curr];
  end;
end;

{ Streamable = the class declares or inherits a published member, or implements a
  guided interface. This is what the RTTI REGISTRY (GetClass / .lfm streaming) lists.

  It used to be enough to ask "does this class have an RTTI blob", because a blob was
  only emitted for exactly these classes. That proxy is now WRONG: every class carries
  a blob so that ClassName can answer for it. Registering all of them would let
  GetClass resolve names that were never meant to be streamable -- and it silently
  changed the registry count, which is what test_rtti_reg caught. }
function ClassIsStreamable(ci: Integer): Boolean;
begin
  ClassIsStreamable := (not UClsIsRecord[ci]) and
    (ClassHasPublished(ci) or ClassImplementsGuidedInterface(ci));
end;

{ What GetClass finds: the streamable classes, and a Python program's own,
  which pickle looks up by name. }
function ClassIsRegistered(ci: Integer): Boolean;
begin
  ClassIsRegistered := ClassIsStreamable(ci) or
    (isNilPy and UClsCaseSensFields[ci] and not UClsIsRecord[ci]);
end;

procedure DataPutZeros(n: Integer);
var i: Integer;
begin
  i := 0;
  while i < n do begin DataPutB(0); Inc(i); end;
end;

{ Emit an enum type RTTI blob: name ptr, value count, ptr to array of name ptrs.
  Returns the Data[] offset of the header. }
function EmitEnumRTTI(etid: Integer): Integer;
var hdr, arrOff, base, cnt, i, strIdx: Integer;
    nm: AnsiString;
begin
  base := EnumTypeValBase[etid];
  cnt := EnumTypeValCount[etid];
  arrOff := DataLen;
  DataPutZeros(cnt * 8);
  for i := 0 to cnt - 1 do
  begin
    nm := TokSliceStr(EnumValNOff[base + i], EnumValNLen[base + i]);
    strIdx := InternStr(nm);
    AddDataPtrFix(arrOff + i * 8, Strs[strIdx].Offset);
  end;
  hdr := DataLen;
  DataPutZeros(24);
  nm := TokSliceStr(EnumTypeNOff[etid], EnumTypeNLen[etid]);
  strIdx := InternStr(nm);
  AddDataPtrFix(hdr + 0, Strs[strIdx].Offset);
  PatchDataU64(hdr + 8, cnt);
  if cnt > 0 then AddDataPtrFix(hdr + 16, arrOff);
  EmitEnumRTTI := hdr;
end;

function AccessorPart(ci, pri, fLen, mOff, mLen: Integer; setter: Boolean; at: Integer): Integer;
{ Write the getter or setter of property pri: the kind (0 field or none, 1
  method) at at - 8, the reference at at. The result is its part of PropProcs.
  A virtual method is given by its slot: the record serves the descendants too.
  bug-p-a-virtual-property-accessor-called-through-rtti-is-the-base-classs }
var mIdx, fIdx: Integer; nm: AnsiString;
begin
  Result := 3;
  if fLen > 0 then
  begin
    if setter then nm := TokSliceStr(UPropWriteFOff[pri], fLen) else nm := TokSliceStr(UPropReadFOff[pri], fLen);
    fIdx := FindUField(PropAccessorClass(ci, pri), nm);
    if fIdx >= 0 then PatchDataU64(at, UFldOff_[fIdx]);
    Result := 0;
  end
  else if mLen > 0 then
  begin
    PatchDataU64(at - 8, 1);
    Result := 1;
    mIdx := FindPropMeth(ci, pri, TokSliceStr(mOff, mLen), setter);
    if mIdx < 0 then Exit;
    if UMthVirSlot[mIdx] >= 0 then
    begin
      PatchDataU64(at, UMthVirSlot[mIdx] * 8);
      Result := 2;
    end
    else if UMthProc_[mIdx] >= 0 then AddMethodFix(at, UMthProc_[mIdx], MFK_RTTIPROP);
  end;
end;

{ Fill a PropInfo record at the already-reserved offset piPos for property pri
  belonging to ci. The record (RTTI_PROP_SIZE bytes) must be reserved by the
  caller BEFORE calling this: InternStr appends string data to Data[], so any
  interning done here would otherwise land between consecutive records and
  break the runtime's fixed-stride props[i] indexing. }
procedure EmitPropInfo(ci, pri, piPos: Integer);
var tk, kind, tci, eid, strIdx, fIdx, mIdx, procIdx, procs: Integer;
    nm: AnsiString;
begin
  { name }
  nm := TokSliceStr(UPropNOff[pri], UPropNLen[pri]);
  strIdx := InternStr(nm);
  AddDataPtrFix(piPos + 0, Strs[strIdx].Offset);

  { kind from declared type (enum identity overrides the integer fallback) }
  tk := UPropTk[pri];
  if UPropEnumId[pri] >= 0 then kind := RTTI_KIND_ENUM
  else if tk = Ord(tyString) then kind := RTTI_KIND_STRING
  else if tk = Ord(tyClass) then kind := RTTI_KIND_CLASS
  else if tk = Ord(tySet) then kind := RTTI_KIND_SET
  else if tk = Ord(tyRecord) then
  begin
    tci := UPropRec[pri] - REC_UCLASS_BASE;
    if (tci >= 0) and (tci < UClsCount) and 
       (LowerCase(TokSliceStr(UClsNOff[tci], UClsNLen[tci])) = 'tmethod') then
      kind := RTTI_KIND_METHOD
    else
      kind := RTTI_KIND_INT;
  end
  else kind := RTTI_KIND_INT;
  PatchDataU64(piPos + 8, kind);

  { typeRef: class props -> class RTTI; enum props -> enum RTTI }
  if kind = RTTI_KIND_CLASS then
  begin
    tci := UPropRec[pri] - REC_UCLASS_BASE;
    if (tci >= 0) and (tci < UClsCount) and (UClsRTTIOff[tci] >= 0) then
      AddDataPtrFix(piPos + 16, UClsRTTIOff[tci]);
  end
  else if kind = RTTI_KIND_ENUM then
  begin
    eid := UPropEnumId[pri];
    if (eid >= 0) and (EnumTypeRTTIOff[eid] >= 0) then
      AddDataPtrFix(piPos + 16, EnumTypeRTTIOff[eid]);
  end
  else if kind = RTTI_KIND_SET then
  begin
    { typeRef -> element enum RTTI, so streaming can map member names to bits }
    eid := UPropSetEnumId[pri];
    if (eid >= 0) and (EnumTypeRTTIOff[eid] >= 0) then
      AddDataPtrFix(piPos + 16, EnumTypeRTTIOff[eid]);
  end;

  { ordType: type-kind hint (size/sign for ordinals) }
  PatchDataU64(piPos + 56, tk);

  { StoredProc, Index, Default and PropProcs, the last as fpc packs it: bits 0-1
    the getter, 2-3 the setter, 4-5 stored (0 field, 1 method, 2 virtual method: its byte offset
    in the VMT, 3 constant, and for an accessor none) and
    6 for an index }
  procs := AccessorPart(ci, pri, UPropReadFLen[pri], UPropReadMOff[pri], UPropReadMLen[pri], False, piPos + 32)
           + 4 * AccessorPart(ci, pri, UPropWriteFLen[pri], UPropWriteMOff[pri], UPropWriteMLen[pri], True, piPos + 48);
  if UPropHasIndex[pri] then procs := procs + 64;
  if UPropStored[pri] = 2 then
  begin
    nm := TokSliceStr(UPropStOff[pri], UPropStLen[pri]);
    fIdx := FindUField(PropAccessorClass(ci, pri), nm);
    if fIdx >= 0 then PatchDataU64(piPos + 72, UFldOff_[fIdx])
    else
    begin
      mIdx := FindUMeth(PropAccessorClass(ci, pri), nm);
      procs := procs + 16;
      if mIdx >= 0 then
        if UMthVirSlot[mIdx] >= 0 then
        begin
          procs := procs + 16;
          PatchDataU64(piPos + 72, UMthVirSlot[mIdx] * 8);
        end
        else if UMthProc_[mIdx] >= 0 then AddMethodFix(piPos + 72, UMthProc_[mIdx], MFK_RTTIPROP);
    end;
  end
  else
  begin
    procs := procs + 48;
    if UPropStored[pri] = 0 then PatchDataU64(piPos + 72, 1);
  end;
  { Index in the low half, Default in the high one }
  PatchDataU64(piPos + 80, (Int64(UPropDef[pri]) shl 32) or (UPropIndexVal[pri] and $FFFFFFFF));
  PatchDataU64(piPos + 88, procs);
  UPropRttiOff[pri] := piPos;   { EmitTypeInfoHeaders fills PropType }
end;

{ Fill a MethInfo record (RTTI_METH_SIZE bytes) at the already-reserved offset
  miPos for method mi: name, code, arity (Params incl. Self), return type kind,
  and a pointer to an `arity`-long array of Ord(TTypeKind) param kinds (appended
  at the current tail — like the name InternStr, so it does not split the
  reserved record array). The generic native-call trampoline reads arity +
  param kinds to marshal variant args to each param's type. Record must be
  reserved by the caller first. }
{ PyProcIsNilPyDef is forward-declared in compiler.pas (EmitMethInfo below
  and pyparser.inc both call it before its body). }

procedure AddMethSigFix(dataPos, procIdx: Integer);
var n: Integer;
begin
  if MethSigFixCount >= MethSigFixCap then
  begin
    if MethSigFixCap = 0 then n := 256 else n := MethSigFixCap * 2;
    SetLength(MethSigFixPos, n);
    SetLength(MethSigFixProc, n);
    MethSigFixCap := n;
  end;
  MethSigFixPos[MethSigFixCount] := dataPos;
  MethSigFixProc[MethSigFixCount] := procIdx;
  Inc(MethSigFixCount);
end;

procedure EmitMethInfo(mi, miPos: Integer);
var strIdx, procIdx, arity, p, paramOff, flags: Integer;
    nm: AnsiString;
begin
  nm := TokSliceStr(UMthNOff[mi], UMthNLen[mi]);
  { the one name pyeval looks for, UCtorName's rule at run time }
  if isNilPy and UMthIsCtor[mi] and CaseEqual(nm, 'create') then nm := '__init__';
  strIdx := InternStr(nm);
  AddDataPtrFix(miPos + 0, Strs[strIdx].Offset);
  procIdx := UMthProc_[mi];
  if procIdx >= 0 then AddMethodFix(miPos + 8, procIdx, MFK_RTTIMETH);
  arity := 0;
  if procIdx >= 0 then
  begin
    arity := Procs[procIdx].ParamCount;
    PatchDataU64(miPos + 16, arity);
    { retKind 0 = no result (a procedure); a function stores its RetType kind, so
      the trampoline boxes a return value only when there is one. }
    if Procs[procIdx].IsFunc then
      PatchDataU64(miPos + 24, Ord(Procs[procIdx].RetType))
    else
      PatchDataU64(miPos + 24, 0);
  end;
  if arity > 0 then
  begin
    { The param block is `arity` KIND words followed by `arity` NAME pointers —
      one block, one pointer, so the MethInfo record itself does not grow and
      neither lib/rtl/typinfo.pas's mirror nor the three stride consumers move
      (project_rtti_method_table_multi_consumer_stride_landmine). A reader that
      only wants kinds reads the first `arity` words exactly as before.

      Names exist because a reflected caller cannot otherwise bind a KEYWORD
      argument: pyeval had the kwarg's name and nothing to match it against, so
      it appended kwargs POSITIONALLY and `w.put(chars=x, index=y)` silently
      swapped them (bug-nilpy-pyeval-fallback-still-binds-host-kwargs-by-position).
      Reserve the whole block BEFORE interning any name — InternStr appends to
      Data[], and interning mid-reservation would split the array. }
    paramOff := DataLen;
    { ...plus ONE WORD for the PYSIG pointer — see RTTI_METH_FLAG_HASSIG. It is
      reserved unconditionally and left nil when there is no signature, so the
      block has one shape rather than two; the FLAG, not the size, is what says
      whether the word means anything. }
    DataPutZeros(arity * 8 * 2 + 8);
    RttiRoMark(paramOff, DataLen);
    Inc(DataMapRttiArr, arity * 8 * 2 + 8);   { a.datamap }
    for p := 0 to arity - 1 do
      PatchDataU64(paramOff + p * 8, Ord(Procs[procIdx].Params[p].TypeKind));
    for p := 0 to arity - 1 do
    begin
      strIdx := InternStr(Procs[procIdx].Params[p].Name);
      AddDataPtrFix(paramOff + (arity + p) * 8, Strs[strIdx].Offset);
    end;
    AddDataPtrFix(miPos + 32, paramOff);
    AddMethSigFix(paramOff + arity * 8 * 2, procIdx);
  end;
  flags := 0;
  if UMthPub[mi] = 1 then flags := RTTI_METH_FLAG_PUBLISHED;
  if UMthIsStatic[mi] then flags := flags or RTTI_METH_FLAG_CLASSLEVEL;
  { The flag is set from PyProcIsNilPyDef, which is the SAME test
    EmitPySignatures gates its own emission on. Asking the same question twice
    is deliberate: ProcSigOff is not yet filled here, so the alternative is a
    flag that disagrees with the pointer. }
  if (arity > 0) and (procIdx >= 0) and PyProcHasSig(procIdx) then
    flags := flags or RTTI_METH_FLAG_HASSIG;
  if (procIdx >= 0) and (ProcPyStarIdx[procIdx] >= 0) then
    flags := flags or ((ProcPyStarIdx[procIdx] + 1) shl RTTI_METH_STARIDX_SHIFT);
  if flags <> 0 then PatchDataU64(miPos + 40, flags);
end;

{ Fill a FieldInfo record (RTTI_FIELD_SIZE bytes) at fiPos for field fi:
  name ptr, byte offset, type kind, record id (for class/record/aggregate
  fields; REC_NONE otherwise), and a flags word whose bit0 marks a PUBLISHED
  field (the streamer wires a named child into its published field; reflection
  get/set-by-name ignores the bit and reaches any field). Record must be
  reserved by the caller first (InternStr appends to Data[]). }
procedure EmitFieldInfo(fi, fiPos: Integer);
var strIdx, flags: Integer; nm: AnsiString;
begin
  nm := TokSliceStr(UFldNOff[fi], UFldNLen[fi]);
  strIdx := InternStr(nm);
  AddDataPtrFix(fiPos + 0, Strs[strIdx].Offset);
  PatchDataU64(fiPos + 8, UFldOff_[fi]);
  PatchDataU64(fiPos + 16, UFldTk[fi]);
  PatchDataU64(fiPos + 24, UFldRec_[fi]);
  flags := 0;
  if UFldPub[fi] = 1 then flags := flags or RTTI_FIELD_FLAG_PUBLISHED;
  PatchDataU64(fiPos + 32, flags);
end;

{ A def's Python-visible NAME from its proc name: the last component of a
  qualified one (`mk.inner` -> `inner`), `<lambda>` for a lifted lambda
  (`$pylam1`), and an internal `$...` suffix dropped (`m$shadowed12` -> `m`).
  bug-n-a-function-value-has-no-name }
function PySigDisplayName(const nm: AnsiString): AnsiString;
var k, i: Integer;
begin
  Result := nm;
  k := Length(Result);
  while (k > 0) and (Result[k] <> '.') do Dec(k);
  if k > 0 then Result := Copy(Result, k + 1, Length(Result) - k);
  if (Copy(Result, 1, 6) = '$pylam') or (Copy(Result, 1, 8) = '_pxxkwl_') then
  begin
    Result := '<lambda>';
    Exit;
  end;
  { a generator taken as a VALUE is its factory, `$pygenmk_<gpi>` (pyparser's
    PyGenFactoryFor); its name is the generator's }
  if Copy(Result, 1, 9) = '$pygenmk_' then
  begin
    k := 0;
    for i := 10 to Length(Result) do
      if Result[i] in ['0'..'9'] then k := k * 10 + (Ord(Result[i]) - Ord('0'));
    if (k > 0) and (k < ProcCount) then Result := PySigDisplayName(Procs[k].Name);
    Exit;
  end;
  { ...and a generator method the one beside it that makes the generator }
  if Copy(Result, 1, 9) = '__pxxgen_' then Result := Copy(Result, 10, Length(Result));
  k := Pos('$', Result);
  if k > 1 then Result := Copy(Result, 1, k - 1);
  { a def that got another name because its own is bound again (PyNcAltName) }
  k := Pos('__pxxc', Result);
  if k > 1 then Result := Copy(Result, 1, k - 1);
  { A DECORATED def is compiled under a hidden name (pylexer.inc's decorator
    rewrite, `__pxxdec<N>_<name>`), and the decorator receives THAT function --
    so `fn.__name__` in every logging/registry decorator answered
    `__pxxdec1_add` where CPython says `add`. The user's own name is the part
    after the sequence number. }
  if (Copy(Result, 1, 8) = '__pxxdec') or (Copy(Result, 1, 7) = '_pxxpd_') then
  begin
    k := 9;
    while (k <= Length(Result)) and (Result[k] in ['0'..'9']) do Inc(k);
    if (k > 9) and (k < Length(Result)) and (Result[k] = '_') then
      Result := Copy(Result, k + 1, Length(Result) - k);
  end;
end;

{ Emit one PYSIG_SIZE signature record per NilPy `def`, and record its Data[]
  offset in ProcSigOff so a callable value can point at it.

  Static data, deliberately: the record is never allocated and never freed, so a
  variant slot holding its address still owns nothing and the non-owning lifetime
  every callable-bearing tag already had is preserved BY CONSTRUCTION rather than
  by remembering to. That property is why this shape was chosen; see
  feature-n-a-callable-value-carries-its-signature-type.

  Self is excluded from both counts because the user-space call site counts
  user-space arguments -- a method's receiver is supplied by the dispatcher, and
  a plain def has no Self at all. Params[0] is Self exactly when the proc is a
  method, which ProcIsMethod_ answers.

  The defaults array is RESERVED here and left zero. Populating it needs every
  defaulted parameter to have a hidden global holding its def-time value, which
  today exists only for NON-constant defaults (ProcParamDefaultSym); giving the
  constant ones one too is the next increment. Reserved rather than omitted so
  the record layout is final and no consumer has to cope with two shapes. }
function PyProcIsNilPyDef(pi: Integer): Boolean;
{ A def the NilPy frontend parsed -- the MAIN module's own (ProcUnitIdx < 0) or
  an IMPORTED .npy module's. NOT a Pascal routine from pylib/pyeval/the RTL,
  which share the same unit-index space and would otherwise get a record each:
  measured +170 KB of .data on the compiler's own self-build for records nothing
  can reach.
  Imported defs were skipped by the first cut, and the resolver's hard error is
  what caught it -- `describe` reached as a callable value from another module
  had a sentinel and no record. Their defaults matter exactly as much as the
  main module's, so the test is "did NilPy parse it", not "is it local". }
var k: Integer;
begin
  Result := True;
  if ProcUnitIdx[pi] < 0 then Exit;
  for k := 0 to PyModUnitCount - 1 do
    if PyModUnitIdx[k] = ProcUnitIdx[pi] then Exit;
  Result := False;
end;

{ Does proc pi get a signature record: a NilPy def, or, in a NilPy program, a
  Pascal library class's method with a default value? A call that finds the
  method at run time (`fp.read()` on an unknown fp that is an io.BytesIO) has
  the defaults from nowhere else. pylib's own classes have their own by-name
  route. }
{ The same of a proc. A built-in used as a value is a lambda whose first
  parameter is `_pxxbi_<name>` (PySubBuiltinValues); #1 before the name says so. }
function PyProcDisplayName(pi: Integer): AnsiString;
var k: Integer;
begin
  Result := PySigDisplayName(Procs[pi].Name);
  if Result = 'pyprint_value' then begin Result := #1'print'; Exit; end;
  if Result = '<lambda>' then
    for k := 0 to 1 do             { 1: behind the dummy of a lambda of defaults only }
      if k < Procs[pi].ParamCount then
        if Copy(Procs[pi].Params[k].Name, 1, 7) = '_pxxbi_' then
          Result := #1 + Copy(Procs[pi].Params[k].Name, 8, Length(Procs[pi].Params[k].Name));
end;

{ A NilPy class hoisted out of a def carries its __qualname__ spelled with
  identifier characters (PyNestedClassHoist) }
function PyUnhoist(const s: AnsiString): AnsiString;
var k: Integer;
begin
  Result := s;
  if Pos('__pxxloc_', Result) = 0 then Exit;
  k := Pos('__pxxdot_', Result);
  while k > 0 do
  begin
    Result := Copy(Result, 1, k - 1) + '.' + Copy(Result, k + 9, Length(Result));
    k := Pos('__pxxdot_', Result);
  end;
  k := Pos('__pxxloc_', Result);
  while k > 0 do
  begin
    Result := Copy(Result, 1, k - 1) + '.<locals>.' + Copy(Result, k + 9, Length(Result));
    k := Pos('__pxxloc_', Result);
  end;
end;

{ What stands before the name in `__qualname__`: `K.`, `outer.<locals>.` }
function PyProcQualPrefix(pi: Integer; isMeth: Boolean): AnsiString;
var k, up: Integer; m: Boolean; nm: AnsiString;
begin
  Result := '';
  if isMeth then
  begin
    nm := Procs[pi].Name;
    k := Length(nm);
    while (k > 0) and (nm[k] <> '.') do Dec(k);
    Result := PyUnhoist(Copy(nm, 1, k));
    Exit;
  end;
  up := ProcLexParent[pi];
  if (up < 0) or (up >= ProcCount) or (up = pi) or not PyProcIsNilPyDef(up) then Exit;
  m := False;
  for k := 0 to UMthCount - 1 do
    if UMthProc_[k] = up then begin m := True; Break; end;
  Result := PyProcQualPrefix(up, m) + PyProcDisplayName(up) + '.<locals>.';
end;

function PyProcHasSig(pi: Integer): Boolean;
var c, k: Integer; dflt, txt: Boolean;
begin
  Result := PyProcIsNilPyDef(pi);
{$ifndef PXX_NO_NILPY}
  if Result or not isNilPy then Exit;
  if ProcPyKwIdx[pi] >= 0 then begin Result := True; Exit; end;    { print as a value }
  dflt := False;
  txt := False;
  for k := 1 to Procs[pi].ParamCount - 1 do
    if ProcParamHasDefault[pi * MAX_PROC_PARAMS + k] then
    begin
      dflt := True;
      if ProcParamDefaultIsStr[pi * MAX_PROC_PARAMS + k] and (Procs[pi].RetType <> tyClass) then txt := True;
    end;
  if not dflt then Exit;
  for c := 0 to UClsCount - 1 do
    { of pylib's own classes one with a text for a default, `b.decode()`: the
      dispatch without a record passes an empty one }
    if (UClsMCount[c] > 0) and (txt or not PyRecIsPylibOwnClass(REC_UCLASS_BASE + c)) then
      for k := UClsMBase[c] to UClsMBase[c] + UClsMCount[c] - 1 do
        if UMthProc_[k] = pi then begin Result := True; Exit; end;
{$endif}
end;

{ Does the program read a function's name -- `.__name__` / `.__qualname__`
  anywhere in its Python token ranges (an imported mimic module counts: that is
  how argparse asks)? Gates PYSIG_STAR_HASFNAME. A bare `__name__` is the
  module-name idiom (`if __name__ == "__main__"`) and does not count. }
function PyProgramReadsFuncName: Boolean;
{$ifdef PXX_NO_NILPY}
begin
  Result := False;
end;
{$else}
var rIdx, lo, hi, j: Integer;
begin
  { `f() missing 1 required ..` and `<function f at ..>` need it as well: where
    data is RAM they do without }
  Result := not TargetIsEspClass;
  if Result then Exit;
  rIdx := 0;
  while PyPyRangeAt(rIdx, lo, hi) do
  begin
    Inc(rIdx);
    for j := lo + 1 to hi - 1 do
      if (Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind = tkDot) and
         ((GetTokenStr(j) = '__name__') or (GetTokenStr(j) = '__qualname__')) then
      begin
        Result := True;
        Exit;
      end;
  end;
end;
{$endif}

{ ...and `.__module__`: the names of the modules stand before those of the defs }
function PyProgramReadsModule: Boolean;
{$ifdef PXX_NO_NILPY}
begin
  Result := False;
end;
{$else}
var rIdx, lo, hi, j: Integer;
begin
  Result := False;
  rIdx := 0;
  while PyPyRangeAt(rIdx, lo, hi) do
  begin
    Inc(rIdx);
    for j := lo + 1 to hi - 1 do
      if (Tokens[j].Kind in [tkIdent, tkString]) and (GetTokenStr(j) = '__module__') then begin Result := True; Exit; end;
  end;
end;
{$endif}

function PyProgramReadsDoc: Boolean;
{ The same for a docstring: `.__doc__`, or its name in a string. }
{$ifdef PXX_NO_NILPY}
begin
  Result := False;
end;
{$else}
var rIdx, lo, hi, j: Integer;
begin
  Result := False;
  rIdx := 0;
  while PyPyRangeAt(rIdx, lo, hi) do
  begin
    Inc(rIdx);
    for j := lo + 1 to hi - 1 do
      if (((Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind = tkDot)) or (Tokens[j].Kind = tkString)) and
         (Tokens[j].SLen = 7) then
        if GetTokenStr(j) = '__doc__' then begin Result := True; Exit; end;
  end;
end;
{$endif}

function PyProgramReadsHdr: Boolean;
{ ...and for the parameters of a def: `.__annotations__` and its like. }
{$ifdef PXX_NO_NILPY}
begin
  Result := False;
end;
{$else}
var rIdx, lo, hi, j: Integer; nm: AnsiString;
begin
  if PyHdrTxWant < 0 then
  begin
    PyHdrTxWant := 0;
    rIdx := 0;
    while PyPyRangeAt(rIdx, lo, hi) do
    begin
      Inc(rIdx);
      for j := lo + 1 to hi - 1 do
        if (((Tokens[j].Kind = tkIdent) and (Tokens[j - 1].Kind = tkDot)) or (Tokens[j].Kind = tkString)) and
           (Tokens[j].SLen >= 8) and (Tokens[j].SLen <= 15) and (TokChars[Tokens[j].SOffset] = '_') then
        begin
          nm := GetTokenStr(j);
          if (nm = '__annotations__') or (nm = '__defaults__') or (nm = '__kwdefaults__') or
             (nm = '__code__') or (nm = '__pxxsig__') then PyHdrTxWant := 1;
        end;
    end;
  end;
  Result := PyHdrTxWant = 1;
end;
{$endif}

function PyHdrIndex(pi: Integer): Integer;
{ The header of proc pi, or of the def a `$pycallwrap_<n>` stands for; -1. }
var k, n: Integer; nm: AnsiString;
begin
  nm := Procs[pi].Name;
  if (Copy(nm, 1, 12) = '$pycallwrap_') or (Copy(nm, 1, 9) = '$pygenmk_') then
  begin
    n := 0;
    for k := 10 to Length(nm) do
      if (nm[k] >= '0') and (nm[k] <= '9') then n := n * 10 + Ord(nm[k]) - Ord('0');
    if (n >= 0) and (n < ProcCount) then pi := n;
  end;
  Result := -1;
  for k := 0 to PyHdrTxN - 1 do
    if PyHdrTxProc[k] = pi then Result := k;
end;

function PyDocIndex(pi: Integer): Integer;
{ The docstring of proc pi, or of the def a `$pycallwrap_<n>` stands for; -1. }
var k, n: Integer; nm: AnsiString;
begin
  nm := Procs[pi].Name;
  if Copy(nm, 1, 12) = '$pycallwrap_' then
  begin
    n := 0;
    for k := 13 to Length(nm) do
      if (nm[k] >= '0') and (nm[k] <= '9') then n := n * 10 + Ord(nm[k]) - Ord('0');
    if (n >= 0) and (n < ProcCount) then pi := n;
  end;
  Result := -1;
  for k := 0 to PyDocN - 1 do
    if PyDocProc[k] = pi then Result := k;
end;

procedure EmitPySignatures;
var pi, k, j, nUser, reqN, dfltOff, firstUser, slot, pend, namesOff: Integer;
    textAt, textK: Integer;
    lastDecl: Integer;   { one past the last DECLARED (non-collector) parameter }
    readsMod, wantDoc, wantHdr: Boolean; docAt, hdrAt: Integer; nm: AnsiString;
    wantFName: Boolean;  { PYSIG_STAR_HASFNAME -- see PyProgramReadsFuncName }
    starWord: Int64;
    kwWord: Int64;       { the `**kwargs` slot, PYSIG_STAR_KWSHIFT-shifted; 0 = none }
    kwStripped: Boolean; { ...and it was the LAST parameter, so it left the counts }
begin
  { ProcCapacity, not MAX_PROCS: these tables are allocated to fit (see
    EnsureProcCapacity) and a loop to the old fixed bound now writes off the end
    of the heap block. Every ALLOCATED slot is still initialised, so the -1
    sentinel means the same thing it always did. }
  for pi := 0 to ProcCapacity - 1 do ProcSigOff[pi] := -1;
  for pi := 0 to ProcCapacity - 1 do ProcSigDfltOff[pi] := -1;
  { NilPy compiles only. Without this a PASCAL program emits a record per
    main-program proc: measured +170 KB of .data on the compiler's own
    self-build, for records nothing can ever reach -- a callable value is a
    NilPy construct. The caller's guard excludes C/BASIC/Rust/... but NOT
    Pascal, so the test has to be here. }
  if not isNilPy then Exit;
  wantDoc := (PyDocN > 0) and PyProgramReadsDoc;
  readsMod := (PyUnitMods <> '') and PyProgramReadsModule;
  wantHdr := (PyHdrTxN > 0) and PyProgramReadsHdr;
  wantFName := PyProgramReadsFuncName or wantDoc or wantHdr;
  for pi := 0 to ProcCount - 1 do
    if (not wantFName) and (Copy(Procs[pi].Name, 1, 6) = '$pylam') then
      wantFName := Copy(PyProcDisplayName(pi), 1, 1) = #1;
  { Where an ORPHANED def-time store lands -- see PyDfltScratchOff in defs.inc.
    Emitted unconditionally so the address exists even in a module with no
    unbakeable defaults; 16 bytes is one variant. }
  { PXXDBG=n.procs: the whole proc table, index -> name/arity/unit. The IR and
    AST dumps print a callee as a bare `call a=1508`, and mapping that back by
    hand is how an hour went into a dispatcher that turned out not to be the one
    the call site used. }
  if PxxDbgEnabled('n.procs') then
    for pi := 0 to ProcCount - 1 do
      WriteLn('PXXDBG n.procs pi=', pi, ' name=', Procs[pi].Name,
              ' nparams=', Procs[pi].ParamCount, ' unit=', ProcUnitIdx[pi]);
  { 8-aligned, here and before every record below: the default slots are
    VARIANTS, and a def-time store of a float default writes the Double at +8
    with vstr, which faults on arm32 at an address that is not a word multiple.
    The parameter-name strings written after each record left the next one at
    whatever length the names summed to (`def g(k=d)` over a float died with
    SIGBUS once a print label moved the layout). }
  while (DataLen mod 8) <> 0 do DataPutB(0);
  PyDfltScratchOff := DataLen;
  DataPutZeros(48);
  for pi := 0 to ProcCount - 1 do
  begin
    { NilPy defs only: a routine declared by the MAIN PROGRAM of a NilPy
      compile. Pascal RTL/pylib routines (ProcUnitIdx >= 0) are never reached
      through a NilPy callable value, and a record for all 2900 procs would be
      pure data bloat.

      NOT ProcPyDefTok, which is what this first used and which was WRONG:
      that array holds the token index of a def that SHADOWS A BUILTIN, and 0
      means "no position recorded" -- so it is overloaded with "position 0" and
      silently dropped any def that is the module's FIRST statement. Measured:
      `def g(...)` at the top of a file produced no record at all, while the
      same def one line below a `print` produced one. A def whose meaning
      depends on where it stands is a different question from whether it IS a
      def, and this pass is asking the second one. }
    if not PyProcHasSig(pi) then Continue;
    { Is pi a METHOD (Params[0] = Self)? There is no per-proc flag: every other
      site is handed `firstParam` by a caller that knows from context, and this
      pass has no such caller. UMthProc_ is the post-parse source of truth, so
      ask it. Scanned only for NilPy defs, so the cost is defs x methods once. }
    firstUser := 0;
    for k := 0 to UMthCount - 1 do
      if UMthProc_[k] = pi then
      begin
        firstUser := 1;
        Break;
      end;
    { A TRAILING `*args` COLLECTOR is not a parameter the caller fills. It can
      never carry a default and is never required -- the callee packs it itself
      -- but it was counted here like any other declared parameter, which
      inflated BOTH counts by one. `def f(a, lo=7, *rest)` therefore recorded
      reqN=2/TotN=3 instead of reqN=1/TotN=2, and every consumer that trusts
      those numbers was wrong about the same def: the dispatcher either refused
      a legal `f(1)` as "missing 1 required positional argument(s)" or, on the
      star path that skipped this record entirely, ran with `lo` unset and
      returned a plausible wrong number.
      bug-n-calling-through-a-function-alias-with-a-default-omitted-segfaults

      Stripped only when the star is the LAST parameter once a trailing
      `**kwargs` collector has come off (below). Two reasons:

      * Indices stay put. Dflts and Names are indexed by (k - firstUser), so
        dropping a parameter that is not last would leave a live index >= the
        shrunken count and write past the array. Scanning from the END can only
        ever remove a suffix, so every surviving index is unchanged by
        construction.
      * A `**kwargs` collector is stripped too, but only because the bridge
        now builds the dict for its slot (PyBoundCallStarSig in pylib.pas).
        Uncounted WITHOUT that, the body would be dispatched at an arity it
        does not have, which is a segfault -- the reason it stayed counted,
        and every such call refused, until
        feature-n-a-kwargs-collecting-callee-through-a-callable-value. }
    lastDecl := Procs[pi].ParamCount;
    { A TRAILING `**kwargs` collector comes off first, by the same suffix rule,
      and its USER-SPACE slot is recorded in the star word (PYSIG_STAR_KWSHIFT)
      so the bridge can hand the body the dict it expects there -- built from
      the keywords no parameter claims, empty when there are none. Before that
      existed the collector was left counted on purpose, so the bridge REFUSED
      every such call rather than dispatch without the dict.
      feature-n-a-kwargs-collecting-callee-through-a-callable-value }
    { A LIFTED nested def or lambda has its capture parameters appended after
      the collector, so there the collector is not last: its slot is still
      recorded (the lifted-closure bridge reads it, PyBoundFnCallvnMaskBody)
      but the counts keep it, as they keep the captures. }
    kwWord := 0;
    kwStripped := False;
    if ProcPyKwIdx[pi] >= firstUser then
    begin
      kwWord := Int64(ProcPyKwIdx[pi] - firstUser + 1) shl PYSIG_STAR_KWSHIFT;
      if lastDecl - 1 = ProcPyKwIdx[pi] then
      begin
        Dec(lastDecl);
        kwStripped := True;
      end;
    end;
    if ((ProcPyKwIdx[pi] < 0) or kwStripped) and
       (lastDecl - 1 = ProcPyStarIdx[pi]) and
       (lastDecl - 1 >= firstUser) then Dec(lastDecl);
    nUser := lastDecl - firstUser;
    if nUser < 0 then nUser := 0;
    reqN := 0;
    for k := firstUser to lastDecl - 1 do
      if not ProcParamHasDefault[pi * MAX_PROC_PARAMS + k] and
         ((ProcPyKwOnly[pi] < 0) or (k < ProcPyKwOnly[pi])) then Inc(reqN);

    while (DataLen mod 8) <> 0 do DataPutB(0);
    ProcSigOff[pi] := DataLen;
    if PxxDbgEnabled('n.sig') then
      WriteLn('PXXDBG n.sig pi=', pi, ' name=', Procs[pi].Name,
              ' paramCount=', Procs[pi].ParamCount, ' firstUser=', firstUser,
              ' nUser=', nUser, ' reqN=', reqN, ' off=', DataLen);
    DataPutZeros(PYSIG_SIZE);
    AddMethodFix(ProcSigOff[pi] + PYSIG_OFF_CODE, pi, MFK_PYSIG);
    PatchDataU64(ProcSigOff[pi] + PYSIG_OFF_REQN, reqN);
    PatchDataU64(ProcSigOff[pi] + PYSIG_OFF_TOTN, nUser);
    starWord := kwWord;
    if firstUser = 1 then
      if Procs[pi].Params[0].Name = '$clsrecv' then starWord := starWord or PYSIG_STAR_STATIC;
    if ProcPyStarIdx[pi] >= 0 then starWord := starWord or (ProcPyStarIdx[pi] + 1);
    if (ProcPyKwOnly[pi] >= firstUser) and (ProcPyKwOnly[pi] < lastDecl) then
      starWord := starWord or (Int64(ProcPyKwOnly[pi] - firstUser + 1) shl PYSIG_STAR_KOSHIFT);
    if starWord <> 0 then
      PatchDataU64(ProcSigOff[pi] + PYSIG_OFF_STAR, starWord);
    if nUser > 0 then
    begin
      dfltOff := DataLen;
      ProcSigDfltOff[pi] := dfltOff;
      { 16 bytes per slot: each is a VARIANT {VType, Payload}, not a pointer. }
      DataPutZeros(nUser * 16);
      AddDataPtrFix(ProcSigOff[pi] + PYSIG_OFF_DFLTS, dfltOff);
      { Mark every slot UNFILLED first, then bake over the ones we can settle
        statically. Zero would read as VT_EMPTY, which is None -- see
        PYSIG_DFLT_UNSET. }
      for k := 0 to nUser - 1 do
        PatchDataU64(dfltOff + k * 16, PYSIG_DFLT_UNSET);
{$ifndef PXX_NO_NILPY}
      { a dataclass's generated ctor has its defaults in the field table }
      j := PyDcCiOfCtor(pi);
      if j >= 0 then
        for k := firstUser to lastDecl - 1 do
          if PyDcFieldKind(j, Procs[pi].Params[k].Name) <> PYDC_NONE then
          begin
            PatchDataU64(dfltOff + (k - firstUser) * 16, VT_EMPTY);
            PatchDataU64(dfltOff + (k - firstUser) * 16 + 8, PYSIG_DCFIELD_PAY);
          end;
{$endif}
      for k := firstUser to lastDecl - 1 do
      begin
        if not ProcParamHasDefault[pi * MAX_PROC_PARAMS + k] then Continue;
        slot := dfltOff + (k - firstUser) * 16;
        { A NON-constant default already has a hidden global carrying its
          def-time value (ProcParamDefaultSym); it cannot be baked and is left
          UNSET for the def-time store to fill. Same for a STRING: VT_STRING's
          payload is a MANAGED AnsiString ref, and baking a static pointer into
          a managed slot is how refcount corruption starts. }
        if ProcParamDefaultSym[pi * MAX_PROC_PARAMS + k] >= 0 then
        begin
          { Point the def-time store that PyEvalParamDefault queued at THIS
            slot. The store was built while the header was parsed, before this
            Proc existed, so it names the hidden global instead and the pairing
            is made here -- after every registration site has settled. }
{$ifdef PXX_NO_NILPY}
          { ProcParamDefaultSym is only ever set by the NilPy header parser, so
            with that frontend compiled out this arm is unreachable rather than
            merely unused. It is guarded and not deleted because the reachable
            version is the one that matters and it lives three lines down.
            feature-a-build-a-reduced-compiler-by-selecting-frontends-and-targets }
          Error('internal: a non-constant parameter default in a build without the NilPy frontend');
{$else}
          pend := PyDfltPendFor(ProcParamDefaultGName[pi * MAX_PROC_PARAMS + k]);
          PyDfltPendOff[pend] := slot;
          if PxxDbgEnabled('n.sig') then
            WriteLn('PXXDBG n.sig dflt ', Procs[pi].Name, '.',
                    Procs[pi].Params[k].Name, ' pend=', pend,
                    ' gname=', ProcParamDefaultGName[pi * MAX_PROC_PARAMS + k],
                    ' slot=', slot);
{$endif}
          Continue;
        end;
        if ProcParamDefaultIsStr[pi * MAX_PROC_PARAMS + k] then
        begin
          while (DataLen mod 8) <> 0 do DataPutB(0);
          textAt := DataLen;
          DataPutZeros(8);
          PatchDataU64(textAt, ProcParamDefaultSLen[pi * MAX_PROC_PARAMS + k]);
          for textK := 0 to ProcParamDefaultSLen[pi * MAX_PROC_PARAMS + k] - 1 do
            DataPutB(Ord(TokChars[ProcParamDefaultSOff[pi * MAX_PROC_PARAMS + k] + textK]));
          PatchDataU64(slot, PYSIG_DFLT_TEXT);
          AddDataPtrFix(slot + 8, textAt);
          while (DataLen mod 8) <> 0 do DataPutB(0);   { the name table comes next: a bus error on xtensa }
          Continue;
        end;
        if ProcParamDefaultIsSet[pi * MAX_PROC_PARAMS + k] then Continue;
        if ProcParamDefaultIsNone[pi * MAX_PROC_PARAMS + k] then
          PatchDataU64(slot, VT_EMPTY)             { None IS VT_EMPTY }
        else if ProcParamDefaultIsBool[pi * MAX_PROC_PARAMS + k] then
        begin
          PatchDataU64(slot, VT_BOOL);
          PatchDataU64(slot + 8, ProcParamDefaultVal[pi * MAX_PROC_PARAMS + k]);
        end
        else if ProcParamDefaultIsFloat[pi * MAX_PROC_PARAMS + k] then
        begin
          { DefaultVal already holds the IEEE-754 bits, as a float TOKEN does. }
          PatchDataU64(slot, VT_DOUBLE);
          PatchDataU64(slot + 8, ProcParamDefaultVal[pi * MAX_PROC_PARAMS + k]);
        end
        else if (Procs[pi].Params[k].TypeKind = tyVariant) and (not PyProcIsNilPyDef(pi)) and
                (ProcParamDefaultVal[pi * MAX_PROC_PARAMS + k] = 0) then
          PatchDataU64(slot, VT_EMPTY)             { a Pascal `const v: Variant = nil` }
        else
        begin
          PatchDataU64(slot, VT_INT64);
          PatchDataU64(slot + 8, ProcParamDefaultVal[pi * MAX_PROC_PARAMS + k]);
        end;
      end;
    end;
    { The PARAMETER NAMES, in the same record rather than a second mechanism:
      TotN pointers, then the NUL-terminated names themselves. A keyword
      argument arriving through a callable value has nothing else to match
      against -- the box carries a code address, and the names are the only
      thing that turns `final=True` into a parameter position at run time.
      Emitted here so a proc with nUser = 0 simply leaves the field nil, which
      the dispatcher reads as "no names known" and treats exactly as it did
      before they existed. }
    docAt := -1;
    if wantDoc then docAt := PyDocIndex(pi);
    hdrAt := -1;
    if wantHdr then hdrAt := PyHdrIndex(pi);
    if nUser > 8 then PySigWideSeen := True;
    if nUser > 0 then
    begin
      namesOff := DataLen;
      if hdrAt >= 0 then DataPutZeros((nUser + 3) * 8)
      else if docAt >= 0 then DataPutZeros((nUser + 2) * 8)
      else if wantFName then DataPutZeros((nUser + 1) * 8)   { + the def's own name }
      else DataPutZeros(nUser * 8);
      AddDataPtrFix(ProcSigOff[pi] + PYSIG_OFF_NAMES, namesOff);
      for k := firstUser to lastDecl - 1 do
      begin
        AddDataPtrFix(namesOff + (k - firstUser) * 8, DataLen);
        DataPutZ(Procs[pi].Params[k].Name);
      end;
    end;
    { ...and the def's own name after them (PYSIG_STAR_HASFNAME): `__name__`
      reads it, and so does every message about a wrong call. A def with no
      parameters gets a one-entry array. }
    if wantFName then
    begin
      { with parameters, the slot was reserved with the pointer array above
        (the parameter-name strings follow that array) }
      if nUser = 0 then
      begin
        namesOff := DataLen;
        DataPutZeros(8);
        if hdrAt >= 0 then DataPutZeros(16)
        else if docAt >= 0 then DataPutZeros(8);
        AddDataPtrFix(ProcSigOff[pi] + PYSIG_OFF_NAMES, namesOff);
      end;
      { [0 module] 2-or-1 0 qualname-prefix name 0 }
      nm := '';
      if readsMod and (ProcUnitIdx[pi] >= 0) then nm := PyUnitModName(ProcUnitIdx[pi]);
      if nm <> '' then
      begin
        DataPutB(0);
        for k := 1 to Length(nm) do DataPutB(Ord(nm[k]));
        DataPutB(2);
      end
      else DataPutB(1);
      DataPutB(0);
      nm := PyProcQualPrefix(pi, firstUser = 1);
      for k := 1 to Length(nm) do DataPutB(Ord(nm[k]));
      AddDataPtrFix(namesOff + nUser * 8, DataLen);
      DataPutZ(PyProcDisplayName(pi));
      starWord := starWord or PYSIG_STAR_HASFNAME;
      if docAt >= 0 then
      begin
        AddDataPtrFix(namesOff + (nUser + 1) * 8, DataLen);
        DataPutZ(PyDocOf(docAt));
        starWord := starWord or PYSIG_STAR_HASDOC;
      end;
      if hdrAt >= 0 then
      begin
        AddDataPtrFix(namesOff + (nUser + 2) * 8, DataLen);
        DataPutZ(PyHdrTx[hdrAt]);
        starWord := starWord or PYSIG_STAR_HASHDR;
      end;
      PatchDataU64(ProcSigOff[pi] + PYSIG_OFF_STAR, starWord);
    end;
  end;

  { ...and now every ProcSigOff is settled, so the method blocks reserved
    during EmitRTTI can be pointed at their signatures. A proc that got no
    record leaves its slot nil; the reader tests the pointer as well as the
    flag, so a nil is simply "no defaults known" and not a crash. }
  for k := 0 to MethSigFixCount - 1 do
  begin
    pi := MethSigFixProc[k];
    if (pi >= 0) and (pi < ProcCount) and (ProcSigOff[pi] >= 0) then
      AddDataPtrFix(MethSigFixPos[k], ProcSigOff[pi]);
  end;
end;

function TypeInfoOrdName(tk: Integer): AnsiString; forward;
{ Forward because the block below is called from EmitRTTI, which sits EARLIER in
  this file than TypeInfoOrdName's body. pxx prescans headers and FPC is
  single-pass, so the call compiles here and not under the FPC seed -- exactly
  the class gate.sh's seed canary exists for, and exactly what it caught:
  `rtti_emit.inc(862,31) Error: Identifier not found "TypeInfoOrdName"`, with
  `make compiler/pascal26` and --tier quick both green. }

{ ===== A SPECIALIZATION'S ClassName ======================================

  `TIntegerStack = specialize TAdvStack<Integer>` is an ALIAS for a
  specialization, and its ClassName is the SPECIALIZATION's name, not the
  alias's. pxx implements a specialization by splicing the template's tokens
  out under the alias's name, so the class is REGISTERED as `TIntegerStack` and
  reported that way -- which is wrong twice over:

    * it is not the language's answer. fpc 3.2.2 and Delphi both report
      `Template<Args>`; measured against fpc, `TAdvStack<System.LongInt>`.
    * with TWO aliases of one specialization it is not even a property of the
      TYPE. Only the first alias mints; the second becomes a UClass alias of
      it, so ClassName answers whichever name happens to be declared FIRST and
      swapping two unrelated declarations changes it.

  The second reason is why this is a defect on our own terms and not FPC
  parity: an observable that moves with declaration order is not reporting
  anything about the type.

  Measured rules, fpc 3.2.2, one probe per row rather than recalled:

    Template<Arg,Arg>     no space after the comma
    System.LongInt        a builtin, unit-qualified, through its ALIASES:
                          Integer, LongInt and a user `TMyInt = Integer` all
                          answer System.LongInt, and `string` answers
                          System.AnsiString
    g3.TRec               a user type takes its DECLARING unit (the program's
                          own name when it is declared in the main program)
    g3.TBox<System.LongInt>   a specialization used as an ARGUMENT carries its
                          own canonical name, qualified -- so this is recursive

  Note the outermost name is NOT unit-qualified and an argument always is; that
  asymmetry is fpc's and is measured, not assumed.

  This lives in rtti_emit rather than at the mint site for a reason worth
  keeping: the answer is needed only when the name is written into the class
  blob, every input (the specialization table, UClsUnitIdx, the name->kind
  table) is already in scope HERE, and pasparser_generic.inc is included before
  both helpers it would otherwise need forwarded. It also means the parser's
  registered name -- which is what every lookup keys on -- is untouched.
  bug-p-a-nested-specialization-is-named-by-its-alias-so-one-name-serves-every-outer-specialization }

function SpecCanonUnitName(unitIdx: Integer): AnsiString;
{ The same rule the UnitName field below uses: -1 is the MAIN PROGRAM, whose
  name fpc reports as the program's own. }
begin
  if unitIdx >= 0 then SpecCanonUnitName := Strs[unitIdx].Text
  else SpecCanonUnitName := DbgProgName;
end;

function SpecCanonBuiltinName(const nm: AnsiString): AnsiString;
{ fpc's canonical System spelling for a builtin argument, or '' if this name is
  not a builtin at all. Measured against fpc 3.2.2 one probe per row, and the
  shape of the answer is what makes it a NAME table and not a KIND table:

  ALMOST EVERY BUILTIN KEEPS ITS OWN NAME. Only true aliases fold, and folding
  by TTypeKind would have collapsed the ones that do not -- WideString,
  UnicodeString, UTF8String and RawByteString all share one kind here and fpc
  reports four different names, so a kind-keyed table cannot express this and
  would have silently answered AnsiString for all four. TypeInfoOrdName below is
  kind-keyed for exactly the reason it can afford to be: it feeds GetTypeName,
  where one spelling per kind IS the contract.

  The folds, all measured: Integer/LongInt/Int32 -> LongInt;
  Cardinal/LongWord/DWord/UInt32 -> LongWord; string/AnsiString -> AnsiString;
  AnsiChar -> Char.

  ONE MEASURED DIVERGENCE, DELIBERATE: fpc resolves PtrInt and SizeInt to the
  pointer-width integer -- `System.Int64` on x86-64 and System.LongInt on a
  32-bit target -- so its answer for those two names is TARGET-DEPENDENT. We
  keep the written name. A class's own name changing with the target is worse
  than a stable one that differs from fpc on two spellings nobody specializes
  over, and a fixture asserting `System.Int64` there would pass on the host and
  fail on i386 -- the native-only defect class this repo has been bitten by.
  Recorded in the ticket rather than hidden. }
begin
  SpecCanonBuiltinName := '';
  { the four folds }
  if CaseEqual(nm, 'integer') or CaseEqual(nm, 'longint') or CaseEqual(nm, 'int32') then
    SpecCanonBuiltinName := 'LongInt'
  else if CaseEqual(nm, 'cardinal') or CaseEqual(nm, 'longword') or
          CaseEqual(nm, 'dword') or CaseEqual(nm, 'uint32') then
    SpecCanonBuiltinName := 'LongWord'
  else if CaseEqual(nm, 'string') or CaseEqual(nm, 'ansistring') then
    SpecCanonBuiltinName := 'AnsiString'
  else if CaseEqual(nm, 'ansichar') or CaseEqual(nm, 'char') then
    SpecCanonBuiltinName := 'Char'
  { the width spellings, which fold the same way their canonical name does }
  else if CaseEqual(nm, 'int8') or CaseEqual(nm, 'shortint') then SpecCanonBuiltinName := 'ShortInt'
  else if CaseEqual(nm, 'uint8') or CaseEqual(nm, 'byte') then SpecCanonBuiltinName := 'Byte'
  else if CaseEqual(nm, 'int16') or CaseEqual(nm, 'smallint') then SpecCanonBuiltinName := 'SmallInt'
  else if CaseEqual(nm, 'uint16') or CaseEqual(nm, 'word') then SpecCanonBuiltinName := 'Word'
  else if CaseEqual(nm, 'uint64') or CaseEqual(nm, 'qword') then SpecCanonBuiltinName := 'QWord'
  else if CaseEqual(nm, 'int64') then SpecCanonBuiltinName := 'Int64'
  { and the ones that keep their own spelling, listed so an unknown identifier
    is NOT given a System. prefix it has no right to }
  else if CaseEqual(nm, 'shortstring') then SpecCanonBuiltinName := 'ShortString'
  else if CaseEqual(nm, 'widestring') then SpecCanonBuiltinName := 'WideString'
  else if CaseEqual(nm, 'unicodestring') then SpecCanonBuiltinName := 'UnicodeString'
  else if CaseEqual(nm, 'utf8string') then SpecCanonBuiltinName := 'UTF8String'
  else if CaseEqual(nm, 'rawbytestring') then SpecCanonBuiltinName := 'RawByteString'
  else if CaseEqual(nm, 'boolean') then SpecCanonBuiltinName := 'Boolean'
  else if CaseEqual(nm, 'bytebool') then SpecCanonBuiltinName := 'ByteBool'
  else if CaseEqual(nm, 'wordbool') then SpecCanonBuiltinName := 'WordBool'
  else if CaseEqual(nm, 'longbool') then SpecCanonBuiltinName := 'LongBool'
  else if CaseEqual(nm, 'qwordbool') then SpecCanonBuiltinName := 'QWordBool'
  else if CaseEqual(nm, 'widechar') then SpecCanonBuiltinName := 'WideChar'
  else if CaseEqual(nm, 'unicodechar') then SpecCanonBuiltinName := 'UnicodeChar'
  else if CaseEqual(nm, 'ucs4char') then SpecCanonBuiltinName := 'UCS4Char'
  else if CaseEqual(nm, 'single') then SpecCanonBuiltinName := 'Single'
  else if CaseEqual(nm, 'double') then SpecCanonBuiltinName := 'Double'
  else if CaseEqual(nm, 'extended') then SpecCanonBuiltinName := 'Extended'
  else if CaseEqual(nm, 'real') then SpecCanonBuiltinName := 'Real'
  else if CaseEqual(nm, 'comp') then SpecCanonBuiltinName := 'Comp'
  else if CaseEqual(nm, 'currency') then SpecCanonBuiltinName := 'Currency'
  else if CaseEqual(nm, 'nativeint') then SpecCanonBuiltinName := 'NativeInt'
  else if CaseEqual(nm, 'nativeuint') then SpecCanonBuiltinName := 'NativeUInt'
  else if CaseEqual(nm, 'ptrint') then SpecCanonBuiltinName := 'PtrInt'
  else if CaseEqual(nm, 'ptruint') then SpecCanonBuiltinName := 'PtrUInt'
  else if CaseEqual(nm, 'sizeint') then SpecCanonBuiltinName := 'SizeInt'
  else if CaseEqual(nm, 'sizeuint') then SpecCanonBuiltinName := 'SizeUInt'
  else if CaseEqual(nm, 'pointer') then SpecCanonBuiltinName := 'Pointer'
  else if CaseEqual(nm, 'pchar') then SpecCanonBuiltinName := 'PChar'
  else if IsPWideCharTypeName(nm) then SpecCanonBuiltinName := 'PWideChar'
  else if CaseEqual(nm, 'variant') then SpecCanonBuiltinName := 'Variant'
  else if CaseEqual(nm, 'olevariant') then SpecCanonBuiltinName := 'OleVariant';
end;

function SpecRowByName(const nm: AnsiString): Integer;
var k: Integer;
begin
  SpecRowByName := -1;
  for k := 0 to SpecializationCount - 1 do
    if CaseEqual(Specializations[k].Name, nm) then
    begin SpecRowByName := k; Exit; end;
end;

function SpecCanonName(k, depth: Integer): AnsiString; forward;

function SpecCanonArgName(const nm: AnsiString; depth: Integer): AnsiString;
{ One argument, unit-qualified. THE ORDER IS THE RULE, and each step is here
  because the step after it would have answered wrongly:

  * a specialization ALIAS is also a UClass, so it must be asked first or it
    answers with its own alias spelling -- the very thing this fixes.
  * a builtin is asked before the user tables so nothing named `Integer` in a
    stale alias row can shadow it.
  * a CLASS or RECORD alias (`TAliasCls = TCls`) is already a UClass alias
    here, so FindUClass hands back the REAL class and its own name -- which is
    what fpc reports, with no alias walk needed.
  * an ENUM keeps its own name (measured: `g4.TMyEnum`), so it is asked BEFORE
    the scalar alias table, which would otherwise fold it to System.LongInt --
    an enum is tyInteger plus an identity, and the kind alone cannot say so.
  * only then a scalar alias (`TMyInt = Integer`), which fpc DOES resolve. }
var sk, ci, tk, ck: Integer; b, cnm: AnsiString;
begin
  sk := SpecRowByName(nm);
  if sk >= 0 then
  begin
    SpecCanonArgName := SpecCanonUnitName(SpecUnitIdx[sk]) + '.' +
                        SpecCanonName(sk, depth + 1);
    Exit;
  end;
  b := SpecCanonBuiltinName(nm);
  if b <> '' then begin SpecCanonArgName := 'System.' + b; Exit; end;
  ci := FindUClass(nm);
  if ci >= 0 then
  begin
    { The RESOLVED class must be canonicalised too, not just named. An INLINE
      nested specialization (`specialize TBox<specialize TBox<Integer>>`) is
      normalised to a generated alias, and when its arguments match one already
      declared it is deduped onto that class with RegisterUClassAlias -- so the
      generated name has no specialization row of its own, and reading the
      class's REGISTERED name here handed back the outer alias spelling
      (`TIntBox`) one level down, which is the same defect this fixes wearing a
      different name. Measured: the `nested` row of the fixture. }
    cnm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
    ck := SpecRowByName(cnm);
    if ck >= 0 then cnm := SpecCanonName(ck, depth + 1);
    SpecCanonArgName := SpecCanonUnitName(UClsUnitIdx[ci]) + '.' + cnm;
    Exit;
  end;
  if FindEnumType(nm) >= 0 then
  begin
    SpecCanonArgName := SpecCanonUnitName(CurrentUnitIdx) + '.' + nm;
    Exit;
  end;
  { AliasSemId excludes an enum alias and AliasIsSub a named SUBRANGE: both are
    DISTINCT named types that fpc reports under their own name, and both are
    tyInteger-shaped, so the kind alone would fold them to System.LongInt /
    System.ShortInt. `TSub = 0..7` answering System.ShortInt is exactly the
    wrongness this guard exists for -- measured, fpc says `g4.TSub`. }
  tk := FindTypeAlias(nm);
  if (tk >= 0) and (AliasSemId[tk] = 0) and (not AliasIsSub[tk]) then
  begin
    b := SpecCanonBuiltinName(TypeInfoOrdName(AliasTk[tk]));
    if b <> '' then begin SpecCanonArgName := 'System.' + b; Exit; end;
  end;
  { A subrange, a set, an enum alias, or a name this cannot classify. fpc keeps
    the written name for a subrange (measured: `g4.TSub`), and keeping it is
    also the honest answer for the rest -- a name we did not resolve is better
    reported as itself than folded to a kind we are guessing at. }
  SpecCanonArgName := SpecCanonUnitName(CurrentUnitIdx) + '.' + nm;
end;

function SpecCanonName(k, depth: Integer): AnsiString;
var i: Integer; r: AnsiString;
begin
  { A specialization cannot contain itself -- ParseSpecialization refuses that
    as a circular specialization -- so this depth stop is a belt, not the rule.
    Answering the plain template name is the pre-existing behaviour's shape and
    cannot loop. }
  if (k < 0) or (k >= SpecializationCount) or (depth > 8) then
  begin SpecCanonName := ''; Exit; end;
  r := Specializations[k].TemplateName + '<';
  for i := 0 to SpecNParams[k] - 1 do
  begin
    if i > 0 then r := r + ',';
    r := r + SpecCanonArgName(SpecConcreteNames[k * MAX_TEMPLATE_PARAMS + i], depth);
  end;
  SpecCanonName := r + '>';
end;

function ClassRttiName(ci: Integer): AnsiString;
{ The name written into the class blob, which is what ClassName reads back. }
var nm: AnsiString; k, dEnd: Integer;
begin
  nm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
  k := SpecRowByName(nm);
  if k >= 0 then
  begin
    ClassRttiName := SpecCanonName(k, 0);
    if ClassRttiName <> '' then Exit;
  end;
  nm := PyUnhoist(nm);
  { ...and one of several classes of a name its statement number (PyClassRebind) }
  k := Pos('__pxxc', nm);
  if (k > 0) and (k + 6 <= Length(nm)) and (nm[k + 6] >= '0') and (nm[k + 6] <= '9') then
  begin
    dEnd := k + 6;
    while (dEnd <= Length(nm)) and (nm[dEnd] >= '0') and
          (nm[dEnd] <= '9') do Inc(dEnd);
    nm := Copy(nm, 1, k - 1) + Copy(nm, dEnd, Length(nm));
  end;
  ClassRttiName := nm;
end;

{ The proc a class's header names as its DESTRUCTOR (+128), or -1.

  The nearest `Destroy` declared by a PASCAL class on the parent chain. A class
  whose members match case-SENSITIVELY is a NilPy (or C) class, and its methods
  are skipped: a Python `def Destroy(self)` or tkinter's `destroy()` is an
  ordinary method, and running it because an object died would be a call the
  program never made. TObject's empty default answers -1, so a class with no
  destructor of its own costs the runtime no call. }
function RttiClassDestructor(ci: Integer): Integer;
var curr, i, base, cnt, pi: Integer;
begin
  Result := -1;
  curr := ci;
  while curr >= 0 do
  begin
    if not UClsCaseSensFields[curr] then
    begin
      base := UClsMBase[curr];
      cnt := UClsMCount[curr];
      for i := 0 to cnt - 1 do
        if UNameMatch(UMthNOff[base + i], UMthNLen[base + i], 'destroy') and
           (not UMthIsStatic[base + i]) and (not UMthIsCtor[base + i]) and
           (not UMthNoSelf[base + i]) then
        begin
          pi := UMthProc_[base + i];
          if (pi >= 0) and (not CaseEqual(Procs[pi].Name, '__pxxTObjectDestroy')) then
            Result := pi;
          Exit;
        end;
    end;
    curr := UClsParent[curr];
  end;
end;

{ -1 = "no RTTI / layout for this class", before anything reads them. EmitRTTI
  sets them as it writes; a compile that never calls it (a C object) left them
  0, so every class seemed to own RTTI at Data[0] and DCE's class-data test
  (DceClassRoots) saw the runtime's own error strings there as a class
  reference. That kept TInterfacedObject's slots and ~17 KB of release code in
  every i386 C object. feature-i386-objects-drop-unreferenced-class-slots }
procedure RTTIResetClassOffsets;
var ci: Integer;
begin
  for ci := 0 to MAX_UCLASS - 1 do UClsRTTIOff[ci] := -1;
  for ci := 0 to MAX_UCLASS - 1 do UClsLayoutOff[ci] := -1;
  for ci := 0 to MAX_UCLASS - 1 do UClsRttiBodyS[ci] := -1;
end;

{ The layout descriptors without the rest of EmitRTTI, for a front end that
  emits no class RTTI. Only when some record needs one, so a C program's data
  does not move. }
procedure EmitLayoutRTTIAlone;
var ci: Integer;
    need: Boolean;
begin
  need := False;
  for ci := 0 to UClsCount - 1 do
    if UClsIsRecord[ci] and RecordHasManagedFields(ci + REC_UCLASS_BASE) then
      need := True;
  if need then EmitLayoutRTTI;
end;

{ Does a NilPy program make names at run time, so that any method of a built-in
  class may be asked for: eval and exec, getattr with a name that is no literal? }
function PyProgramMakesNames: Boolean;
var rIdx, lo, hi, j, k, d: Integer; nm: AnsiString;
begin
  Result := False;
{$ifndef PXX_NO_NILPY}
  rIdx := 0;
  while PyPyRangeAt(rIdx, lo, hi) do
  begin
    Inc(rIdx);
    for j := lo to hi - 3 do
      { `exec(..)` is `_pxxexec.run_exec(..)` by now (PySubExec), and other
        modules call the interpreter themselves }
      if (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkDot) and (GetTokenStr(j) = '_pxxexec') then
      begin
        Result := True;
        Exit;
      end
      else if (Tokens[j].Kind = tkIdent) and (Tokens[j + 1].Kind = tkLParen) then
      begin
        nm := GetTokenStr(j);
        if (nm = 'eval') or (nm = 'exec') then begin Result := True; Exit; end;
        if (nm = 'getattr') or (nm = 'methodcaller') then
        begin
          k := j + 2;
          if nm = 'getattr' then
          begin
            d := 0;
            while (k < hi) and ((d > 0) or (Tokens[k].Kind <> tkComma)) and (d >= 0) do
            begin
              if Tokens[k].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
              else if Tokens[k].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d);
              Inc(k);
            end;
            Inc(k);
          end;
          if (k + 1 < hi) and not ((Tokens[k].Kind = tkString) and (Tokens[k + 1].Kind in [tkComma, tkRParen])) then
          begin
            if PxxDbgEnabled('a.rttirows') then WriteLn('PXXDBG a.rttirows computed name, line ', Tokens[j].Line, ' range ', rIdx - 1);
            Result := True;
            Exit;
          end;
        end;
      end;
  end;
{$endif}
end;

{ Can a by-name lookup ask for method row mi of a built-in class? Every such
  lookup has the name as a string, the program's and the runtime's own: the
  code of `x.rotate(1)` carries 'rotate'. A row kept its body, and with 280 of
  them `print("hi")` had most of the runtime. }
const
  { what pylib and pyeval call by name themselves, on a file or a mapping of any class }
  PY_RUNTIME_ASKS = ':close:items:keys:read:readline:seek:write:fileno:index:format:';

function PyMethRowNamed(mi: Integer): Boolean;
var nm: AnsiString;
begin
  nm := TokSliceStr(UMthNOff[mi], UMthNLen[mi]);
  if (Copy(nm, 1, 11) = '__prop_get_') or (Copy(nm, 1, 11) = '__prop_set_') then nm := Copy(nm, 12, Length(nm))
  else if (Copy(nm, 1, 2) = '__') or UMthIsCtor[mi] then begin Result := True; Exit; end;
  Result := StrIsNamed(nm) or StrIsNamed(LowerCase(nm)) or
            (Pos(':' + LowerCase(nm) + ':', PY_RUNTIME_ASKS) > 0);
end;

procedure EmitRTTI;
var ci, i, j, k, base, cnt, hdr, strIdx, etid, dtorPi: Integer;
    propCount, methCount, fieldCount, ifaceCount, firstOff, entryOff: Integer;
    regEntries, entryPos, tobjCi, udi: Integer;
    flatFlags: Int64;
    pubOnly, namedOnly: Boolean;
    rowOut: array of Boolean;      { method rows left out }
    nm: AnsiString;
begin
  { Rows for methods and fields that are not published serve the by-name lookups
    of typinfo, and pylib's, which uses it. Without that unit in a whole program
    nobody reads them, and a method's row kept its body: 40 KB of code in a
    program with one TStringList. MethodAddress and unit rtti only answer for
    published ones. An object keeps them all, another object may ask. }
  pubOnly := not EmitObjMode;
  for i := 0 to ProcCount - 1 do
    if pubOnly and CaseEqual(Procs[i].Name, 'GetMethInfoByName') then pubOnly := False;
  { asked before the rows put their own names in the string table }
  SetLength(rowOut, UMthCount + 1);
  for i := 0 to UMthCount do rowOut[i] := False;
  namedOnly := isNilPy and not pubOnly;
  if namedOnly then namedOnly := not PyProgramMakesNames;
  if namedOnly then
    for ci := 0 to UClsCount - 1 do
      if PyRecIsPylibOwnClass(REC_UCLASS_BASE + ci) then
        for i := UClsMBase[ci] to UClsMBase[ci] + UClsMCount[ci] - 1 do
        begin
          rowOut[i] := not PyMethRowNamed(i);
          if PxxDbgEnabled('a.rttirows') then
            WriteLn('PXXDBG a.rttirows ', TokSliceStr(UClsNOff[ci], UClsNLen[ci]), '.', TokSliceStr(UMthNOff[i], UMthNLen[i]), ' ', not rowOut[i]);
        end;
  RTTIRegistryOff := -1;
  RTTIRegistryCount := 0;
  MethSigFixCount := 0;
  for ci := 0 to MAX_UCLASS - 1 do UClsRTTIOff[ci] := -1;
  for ci := 0 to MAX_UCLASS - 1 do UClsLayoutOff[ci] := -1;
  for ci := 0 to MAX_UCLASS - 1 do UClsRttiBodyS[ci] := -1;

  { Enum type RTTI first, so prop typeRefs can point at it. }
  for etid := 0 to EnumTypeCount - 1 do
    EnumTypeRTTIOff[etid] := EmitEnumRTTI(etid);

  if UClsCount > 0 then
  begin
    { Pass 1: reserve a header per class so forward type refs resolve.

      EVERY class gets one, not just the published/guided ones. The header is where
      the class NAME lives, and ClassName has to answer for any class at all --
      fpcunit's `GetN(C: TClass)` is handed classes that publish nothing. The
      published-only gate used to make ClassName a coin flip: it worked on a class
      that happened to publish something and returned '' on one that did not.

      Unpublished classes just get zero counts and no prop/meth arrays, so the cost
      is one RTTI_CLS_SIZE header plus an interned name per class. }
    for ci := 0 to UClsCount - 1 do
    begin
      if not UClsIsRecord[ci] then
      begin
        UClsRTTIOff[ci] := DataLen;
        DataPutZeros(RTTI_CLS_SIZE);
        RttiRoMark(UClsRTTIOff[ci], DataLen);
        { a.datamap — OUTSIDE the RoRttiWanted guard on purpose: on --emit-obj
          that guard is false and the census would report zero for the
          structure it exists to price. }
        Inc(DataMapRttiHdr, DataLen - UClsRTTIOff[ci]);
      end;
    end;

    { Pass 2: fill headers + emit prop/meth arrays. }
    for ci := 0 to UClsCount - 1 do
    begin
      if UClsRTTIOff[ci] < 0 then continue;
      UClsRttiBodyS[ci] := DataLen;
      hdr := UClsRTTIOff[ci];
      tobjCi := FindUClass('TObject');   { the implicit root -- parent link and UnitName both ask }

      { name -- canonical for a specialization alias, see ClassRttiName above }
      nm := ClassRttiName(ci);
      strIdx := InternStr(nm);
      AddDataPtrFix(hdr + 0, Strs[strIdx].Offset);

      { parent RTTI. A ROOT class (`class ... end`, or the explicit
        `class(TObject)` spelling, which RegisterBuiltinTObject deliberately
        leaves at parentCi = -1 so no VMT relocates) still descends from TObject
        in the LANGUAGE, and this chain is what answers that question at run
        time. Leaving it nil made `b is TObject` and `TBase.InheritsFrom(TObject)`
        answer FALSE — silently, and for every class in the program — while
        `TDer.InheritsFrom(TBase)` was right, because only the implicit root link
        was missing. Linking it HERE costs nothing: the blob's parent word is
        RTTI, not layout, so the implicit-root VMT model is untouched.
        Interfaces are excluded (an interface does not descend from TObject),
        and TObject itself keeps a nil parent, which is what terminates the walk.
        bug-p-a-class-does-not-inherit-from-tobject-at-run-time }
      if (UClsParent[ci] >= 0) and (UClsRTTIOff[UClsParent[ci]] >= 0) then
        AddDataPtrFix(hdr + 8, UClsRTTIOff[UClsParent[ci]])
      else if (UClsParent[ci] < 0) and (not UClsIsInterface[ci]) then
      begin
        if (tobjCi >= 0) and (tobjCi <> ci) and (UClsRTTIOff[tobjCi] >= 0) then
          AddDataPtrFix(hdr + 8, UClsRTTIOff[tobjCi]);
      end;

      { declaring unit's name -- TObject.UnitName. UClsUnitIdx is the Strs[]
        index of the unit that declared the class, and -1 means the MAIN
        PROGRAM, for which FPC answers the program's own name (measured: a
        class declared in `program unmain` answers 'unmain'). DbgProgName is
        where the parsed `program X;` name already lives; this is its second
        consumer, and it is the program name whatever it is called.
        FPC measured: `unit un` -> 'un'; a class in `program unmain` -> 'unmain';
        TObject -> 'System'. }
      if UClsUnitIdx[ci] >= 0 then nm := Strs[UClsUnitIdx[ci]].Text
      else nm := DbgProgName;
      { `unit MyUnit;` in myunit.pas: FPC answers the header's spelling
        bug-p-unitname-answers-the-file-name-instead-of-the-units }
      if not isNilPy and (UClsUnitIdx[ci] >= 0) then
        for udi := 0 to High(UnitDeclIdx) do
          if UnitDeclIdx[udi] = UClsUnitIdx[ci] then nm := UnitDeclName[udi];
      { `K.__module__` of a class in a package: its dotted name }
      if isNilPy and (UClsUnitIdx[ci] >= 0) and (Copy(nm, 1, 6) <> 'mimic_') and (Pos('.', PyUnitModName(UClsUnitIdx[ci])) > 0) then
        nm := PyUnitModName(UClsUnitIdx[ci]);
      { TObject is minted by RegisterBuiltinTObject with no declaring unit, and
        FPC answers 'System' for it -- said here rather than by faking a
        UClsUnitIdx, because that field is the VISIBILITY scope and a fake unit
        index would quietly change who may touch a private member. }
      if (tobjCi >= 0) and (ci = tobjCi) then nm := 'System';
      if nm <> '' then
      begin
        strIdx := InternStr(nm);
        AddDataPtrFix(hdr + 96, Strs[strIdx].Offset);
      end;

      { instance size }
      PatchDataU64(hdr + 16, UClsSize_[ci]);

      { VMT pointer }
      if UClsVMTOffset[ci] >= 0 then
        AddDataPtrFix(hdr + 24, UClsVMTOffset[ci]);

      { ...and the BACKLINK: the word reserved immediately before the VMT points at
        this blob, so an INSTANCE can reach its class RTTI as [[instance+0] - 8].
        The blob->VMT pointer above only goes one way, which is no use to code
        holding an object. This is what published-method reflection dispatches on. }
      if UClsVMTOffset[ci] >= 8 then
        AddDataPtrFix(UClsVMTOffset[ci] - 8, hdr);

      { +128: the destructor the NilPy refcount runs at the last reference
        (RTTI_CLS_SIZE). Interfaces have none. The HAS_DTOR bit in flatCount is
        set on EVERY class header, slot filled or not: it says the slot exists. }
      dtorPi := -1;
      if not UClsIsInterface[ci] then
      begin
        dtorPi := RttiClassDestructor(ci);
        if ClassHookProc(ci, True) >= 0 then dtorPi := VmtSlotTarget(ci, ROOT_VMT_DESTROY, dtorPi);
      end;
      if dtorPi >= 0 then AddMethodFix(hdr + 128, dtorPi, MFK_RTTIMETH);
      { bit 25: an extended class data block sits below the VMT (a
        FreeInstance override here or in an ancestor; pasparser_decl) }
      flatFlags := RTTI_FLAT_HAS_DTOR;
      if (not UClsIsInterface[ci]) and ClassHasExt(ci) then
        flatFlags := flatFlags or RTTI_FLAT_HAS_EXT;
      PatchDataU64(hdr + 112, flatFlags);

      { published properties (own). Reserve the whole array contiguously BEFORE
        filling: EmitPropInfo interns names (which append to Data[]), so records
        must be laid out first or the runtime's props[i] stride breaks. }
      base := UClsPBase[ci]; cnt := UClsPCount[ci];
      propCount := 0;
      for i := 0 to cnt - 1 do
        if UPropPub[base + i] = 1 then Inc(propCount);
      firstOff := -1;
      if propCount > 0 then
      begin
        firstOff := DataLen;
        DataPutZeros(propCount * RTTI_PROP_SIZE);
        RttiRoMark(firstOff, DataLen);   { before EmitPropInfo interns names: ranges ascend }
        Inc(DataMapRttiArr, propCount * RTTI_PROP_SIZE);   { a.datamap }
        k := 0;
        for i := 0 to cnt - 1 do
          if UPropPub[base + i] = 1 then
          begin
            EmitPropInfo(ci, base + i, firstOff + k * RTTI_PROP_SIZE);
            Inc(k);
          end;
      end;
      PatchDataU64(hdr + 32, propCount);
      if propCount > 0 then AddDataPtrFix(hdr + 40, firstOff);

      { ALL methods (own) — same contiguous-reserve-then-fill rule. Every method
        is emitted (not just published) so invoke-by-name reaches any class,
        including NilPy-lowered ones whose methods publish nothing, and the
        trampoline gets each method's signature (feature-lib-pyexec host bridge). }
      base := UClsMBase[ci]; cnt := UClsMCount[ci];
      methCount := cnt;
      if pubOnly or namedOnly then
      begin
        methCount := 0;
        for i := 0 to cnt - 1 do
          if ((not pubOnly) or (UMthPub[base + i] = 1)) and not rowOut[base + i] then Inc(methCount);
      end;
      firstOff := -1;
      if methCount > 0 then
      begin
        firstOff := DataLen;
        DataPutZeros(methCount * RTTI_METH_SIZE);
        RttiRoMark(firstOff, DataLen);
        Inc(DataMapRttiArr, methCount * RTTI_METH_SIZE);   { a.datamap }
        k := 0;
        for i := 0 to cnt - 1 do
          if ((not pubOnly) or (UMthPub[base + i] = 1)) and not rowOut[base + i] then
          begin
            EmitMethInfo(base + i, firstOff + k * RTTI_METH_SIZE);
            Inc(k);
          end;
      end;
      PatchDataU64(hdr + 48, methCount);
      if methCount > 0 then AddDataPtrFix(hdr + 56, firstOff);

      { ALL fields (own) — same contiguous-reserve-then-fill rule. Every field
        is emitted (not just published) so field get/set by name reflects any
        class, including NilPy-lowered ones whose fields publish nothing
        (feature-rtti-field-reflection). The per-field flags word keeps the
        published bit, so the streamer still filters to published fields. }
      base := UClsFBase[ci]; cnt := UClsFCount[ci];
      fieldCount := cnt;
      if pubOnly then
      begin
        fieldCount := 0;
        for i := 0 to cnt - 1 do
          if UFldPub[base + i] = 1 then Inc(fieldCount);
      end;
      firstOff := -1;
      if fieldCount > 0 then
      begin
        firstOff := DataLen;
        DataPutZeros(fieldCount * RTTI_FIELD_SIZE);
        RttiRoMark(firstOff, DataLen);
        Inc(DataMapRttiArr, fieldCount * RTTI_FIELD_SIZE);   { a.datamap }
        k := 0;
        for i := 0 to cnt - 1 do
          if (not pubOnly) or (UFldPub[base + i] = 1) then
          begin
            EmitFieldInfo(base + i, firstOff + k * RTTI_FIELD_SIZE);
            Inc(k);
          end;
      end;
      PatchDataU64(hdr + 64, fieldCount);
      if fieldCount > 0 then AddDataPtrFix(hdr + 72, firstOff);

      { Interface table (OWN entries; GetInterface walks the parent chain itself, as
        it does for methods). One 24-byte entry per implemented interface that
        carries a GUID: the 16 raw GUID bytes inline, then a pointer to that
        (class, interface) IMT. This is what makes a GUID lookup possible at all —
        the IMTs already existed, but nothing keyed them by GUID.

        Same contiguous-reserve-then-fill discipline as the prop/meth/field arrays:
        the entries must be laid out before anything else appends to Data[], or the
        runtime's entry[i] stride breaks. }
      { EVERY implemented interface gets an entry, not just the GUID'd ones: the
        interface-call path resolves an interface value's IMT from this table by
        interface ID at run time, which is what lets an interface value be a
        single instance pointer. A GUID-less (CORBA) interface stores a zero GUID
        — it simply never matches a GetInterface lookup, which only ever runs
        with a real IID. }
      ifaceCount := 0;
      for i := 0 to IMTCount - 1 do
        if IMTClass[i] = ci then Inc(ifaceCount);
      firstOff := -1;
      if ifaceCount > 0 then
      begin
        firstOff := DataLen;
        DataPutZeros(ifaceCount * RTTI_IFACE_SIZE);
        Inc(DataMapRttiArr, ifaceCount * RTTI_IFACE_SIZE);   { a.datamap }
        k := 0;
        for i := 0 to IMTCount - 1 do
          if IMTClass[i] = ci then
          begin
            entryOff := firstOff + k * RTTI_IFACE_SIZE;
            if UClsHasGuid[IMTIntf[i]] then
              for j := 0 to 15 do
                Data[entryOff + j] := UClsGuidB[IMTIntf[i] * 16 + j];
            AddDataPtrFix(entryOff + 16, IMTOff[i]);
            { interface id = its class index, plus RTTI_IF_ID_COM when the
              interface is refcounted. The flag is the only thing that lets a
              runtime holding just an INSTANCE find a releasable IMT -- see the
              measurement at RTTI_IF_ID_COM in defs.inc. It is written from
              UClsIsComInterface of the INTERFACE, not of the implementing
              class, because that is the property that decides whether slot 2
              is _Release or a user method. }
            if UClsIsComInterface[IMTIntf[i]] then
              cnt := IMTIntf[i] or RTTI_IF_ID_COM
            else
              cnt := IMTIntf[i];
            if IMTDeleg[i] > 0 then cnt := cnt or RTTI_IF_ID_DELEG;
            PatchDataU64(entryOff + 24, cnt);
            Inc(k);
          end;
      end;
      PatchDataU64(hdr + 80, ifaceCount);
      if ifaceCount > 0 then AddDataPtrFix(hdr + 88, firstOff);

      { FLATTENED BASES (UClsFlatOwner, defs.inc): a count at +112 and, at
        +120, an array of that many RTTI blob pointers, laid out in full here --
        RTTI is read-only by default in a hosted executable, so nothing may fill
        it in at run time. __pxxInheritsFrom follows these, which is how
        is/as/except see a NilPy base that was flattened rather than made the
        parent. A class with none has a zero COUNT; the word still carries
        RTTI_FLAT_HAS_DTOR (written above), so readers mask. }
      cnt := 0;
      for i := 0 to UClsFlatN - 1 do
        if (UClsFlatOwner[i] = ci) and (UClsRTTIOff[UClsFlatBase[i]] >= 0) then Inc(cnt);
      if cnt > 0 then
      begin
        firstOff := DataLen;
        DataPutZeros(cnt * 8);
        k := 0;
        for i := 0 to UClsFlatN - 1 do
          if (UClsFlatOwner[i] = ci) and (UClsRTTIOff[UClsFlatBase[i]] >= 0) then
          begin
            AddDataPtrFix(firstOff + k * 8, UClsRTTIOff[UClsFlatBase[i]]);
            Inc(k);
          end;
        { a base without RTTI: not known }
        if cnt >= ((UClsBaseIx[ci] shr 3) and 7) + ((UClsBaseIx[ci] shr 8) shl 3) - Ord(UClsBaseIx[ci] and $C7 > 0) then flatFlags := flatFlags or (Int64(UClsBaseIx[ci]) shl RTTI_FLAT_BASEIX_SHL)
        else flatFlags := flatFlags or (Int64(7) shl RTTI_FLAT_BASEIX_SHL);
        PatchDataU64(hdr + 112, cnt or flatFlags);
        AddDataPtrFix(hdr + 120, firstOff);
      end;
    end;
  end;

  RttiBodiesEnd := DataLen;
  EmitLayoutRTTI;

  if UClsCount > 0 then
  begin
    { Registry: count slot followed by (name ptr, rtti ptr) pairs. Only published
      CLASSES belong here — managed value records also carry a UClsRTTIOff (their
      layout descriptor from EmitLayoutRTTI), but that header begins with a Kind
      word, not a name pointer, so including a record would both inflate the
      count and make the runtime read a garbage name. Exclude records, matching
      the class-RTTI Pass-1 predicate above. }
    regEntries := 0;
    for ci := 0 to UClsCount - 1 do
      if (UClsRTTIOff[ci] >= 0) and ClassIsRegistered(ci) then Inc(regEntries);

    { THE REGISTRY IS EMITTED ONLY IF THIS PROGRAM CONTAINS A READER FOR IT.

      Its sole consumer is IR_RTTI_REG, which comes from exactly one AST node,
      AN_RTTI_REG, which comes from exactly one place: the `__rttireg()`
      intrinsic. Inside lib/ that is called from three files -- rtl/typinfo.pas
      (GetClass), pcl/controls.pas and pcl/gtk3widgets.pas. A program that does
      not reach any of them was emitting a name->blob table that nothing could
      ever look at, SILENTLY: emit.inc sets DATAREF_DROP when a registry
      reference finds no table, so a registry with no reader gives no
      diagnostic and a reader with no registry gives no refusal. That pairing is
      why this went unnoticed for so long.

      GATED ON THE NODE, NEVER ON `uses typinfo`. __rttireg() is a PUBLIC
      intrinsic a user program may call directly, so a hand-maintained union of
      unit names would be wrong for that program and would rot besides -- the
      same failure bug-a-the-frontend-cannot-see-which-units-a-builtin-needs
      records from the other side.

      IT IS ALSO THE ROOT THIS TICKET HAS TO REMOVE. Every ordinary class is
      streamable (no visibility keyword defaults to `published`), so while the
      registry is emitted unconditionally it roots every class blob by NAME and
      no reachability-gated drop can move anything. This does not itself drop a
      blob -- Pass 1 still reserves a header per class, because ClassName and
      the `is`/`as` backlink chain need one -- so the DIRECT saving here is only
      the table: 8 bytes of count slot plus 16 per streamable class. Measured on
      a `WriteLn` hello, 24 bytes. The point is the root, not the 24 bytes, and
      this comment says so rather than letting the number travel as the win.

      CONSERVATIVE BY CONSTRUCTION: RTTIRegRequested is a PARSE-time fact and
      EmitRTTI runs before any IR lowering, so a `__rttireg()` in code that is
      never lowered still emits the registry. Wrong in the direction that keeps
      working. }
    if (regEntries > 0) and RTTIRegRequested then
    begin
      RTTIRegistryOff := DataLen;
      RTTIRegistryCount := regEntries;
      DataPutZeros(8);                       { count slot }
      PatchDataU64(RTTIRegistryOff, regEntries);
      for ci := 0 to UClsCount - 1 do
      begin
        if (UClsRTTIOff[ci] < 0) or (not ClassIsRegistered(ci)) then continue;
        entryPos := DataLen;
        DataPutZeros(16);
        { ClassRttiName, NOT the raw TokSlice spelling. The blob's own name word
          (Pass 2) holds ClassRttiName, and that is what ClassName reads back --
          so keying the registry on the raw name breaks the ONE round trip the
          registry exists for, GetClass(X.ClassName). Measured 2026-09-18 on a
          specialization alias, where the two spellings diverge: ClassName gave
          `TBox<System.LongInt>`, GetClass('TIntBox') FOUND and
          GetClass(b.ClassName) MISSING. For every non-specialized class the two
          strings are identical and nothing moves.
          There is a second reason to prefer the already-interned spelling and it
          is about LAYOUT: this loop reads entries at a fixed 16-byte stride from
          the count slot, and InternStr APPENDS to Data[] (emit.inc), so a name
          not already interned would land BETWEEN two entries and push the rest
          off-stride. Pass 2 interns ClassRttiName for every class with a header,
          so asking for that string here can never append -- the raw spelling
          had no such guarantee. That hazard is the one frankh-3f hit in .dynstr
          at 1cdb560f4; it did not reproduce here, and this removes the route to
          it rather than leaving it resting on an ordering nobody states. }
        nm := ClassRttiName(ci);
        strIdx := InternStr(nm);
        AddDataPtrFix(entryPos + 0, Strs[strIdx].Offset);
        AddDataPtrFix(entryPos + 8, UClsRTTIOff[ci]);
      end;
    end;
  end;
end;

procedure ReportRTTIWeight;
{ What each class's RTTI costs, in the two currencies it is paid in.

  feature-a-unreferenced-class-rtti-keeps-every-method-alive proposes dropping
  the blob of a class nothing can reach, which frees the blob's DATA bytes and,
  because every VMT slot is a MethodFixups root, the method BODIES behind them.
  It has been open since 2026-08-21 with the flash half quoted (~3.2 KB) and the
  data half named but never measured.

  AN INSTRUMENT, NOT THE PASS. Nothing here decides reachability and nothing is
  dropped; this only prices what a drop WOULD free, per class, so the pass can
  be justified or declined on a number. The same order the extern-only ticket
  was settled in: measure the prize, then decide.

  THE TWO CURRENCIES ARE NOT INTERCHANGEABLE AND THE PROFILE DECIDES WHICH
  MATTERS. Under --esp-profile=bare the whole image loads into one RWX IRAM
  region (defs.inc's map), so code AND data are SRAM and the two columns add.
  Under --platform=esp the code can be flash-mapped and only the data column is
  SRAM. Hosted, neither is. They are printed separately for that reason and must
  not be summed without naming the profile.

  `streamable=1` marks a class in the RTTI registry, reachable BY NAME at run
  time. Those can never be dropped, and printing the flag is what stops a reader
  quoting the total as if they could. }
var ci, k, vmtBytes, methBytes, nMeth, blobBytes: Integer;
    totData, totCode, dropData, dropCode: Int64;
    nCls, nStream, regBytes: Integer;
    nm: AnsiString;
begin
  if not PxxDbgEnabled('a.rttiweight') then Exit;
  totData := 0; totCode := 0; dropData := 0; dropCode := 0;
  nCls := 0; nStream := 0;
  { The table as EMITTED: an 8-byte count slot plus 16 per entry, or nothing at
    all. Derived from RTTIRegistryOff rather than from the class walk, so it
    reports what the emitter DID and not what the predicate would have said --
    the whole point of the gate is that those two can now differ. }
  if RTTIRegistryOff >= 0 then regBytes := 8 + 16 * RTTIRegistryCount
  else regBytes := 0;
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsRTTIOff[ci] < 0 then continue;
    Inc(nCls);
    nm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
    if UClsIsRecord[ci] then blobBytes := 0 else blobBytes := RTTI_CLS_SIZE;
    vmtBytes := 0;
    if UClsVMTOffset[ci] >= 0 then
    begin
      if UClsVirtCount[ci] > 0 then vmtBytes := UClsVirtCount[ci] * 8
      else vmtBytes := 8;
      vmtBytes := vmtBytes + 16;   { the header this VMT sits behind }
    end;
    { The bodies this class's VMT slots hold alive. Counted through MethodFixups
      rather than through the class's own method list, because that IS the edge
      the pass would cut -- a fixup into this VMT is exactly what makes the body
      a root.

      IT IS NEITHER BOUND CLEANLY, AND BOTH DIRECTIONS ARE NAMED SO NOBODY
      QUOTES IT AS ONE. It OVER-counts where a subclass inherits a slot, because
      a body reached from two VMTs is counted once per VMT. And it UNDER-counts
      far more, because it is the DIRECT edge only: the ticket's own ~3.2 KB
      figure is dominated by PXXTIOGetInterface, PXXIntfIMTOf, PXXVarStrAppend
      and PXXVarClear, which are runtime routines the methods REACH rather than
      methods in any VMT. The transitive closure is not computed here; dropping
      a class frees this number plus whatever becomes unreachable behind it,
      which only the code-side walk in dce.inc can answer. }
    methBytes := 0; nMeth := 0;
    if UClsVMTOffset[ci] >= 0 then
      for k := 0 to MethodFixCount - 1 do
        if (MethodFixups[k].DataPos >= UClsVMTOffset[ci]) and
           (MethodFixups[k].DataPos < UClsVMTOffset[ci] + vmtBytes) and
           (MethodFixups[k].ProcIdx >= 0) and (MethodFixups[k].ProcIdx < ProcCount) then
        begin
          Inc(nMeth);
          if ProcBodyEnd[MethodFixups[k].ProcIdx] > Procs[MethodFixups[k].ProcIdx].BodyAddr then
            methBytes := methBytes +
              (ProcBodyEnd[MethodFixups[k].ProcIdx] - Procs[MethodFixups[k].ProcIdx].BodyAddr);
        end;
    totData := totData + blobBytes + vmtBytes;
    totCode := totCode + methBytes;
    if ClassIsStreamable(ci) then Inc(nStream)
    else
    begin
      dropData := dropData + blobBytes + vmtBytes;
      dropCode := dropCode + methBytes;
    end;
    WriteLn('PXXDBG a.rttiweight cls ', nm,
            ' blob=', blobBytes, ' vmt=', vmtBytes,
            ' vmtslotprocs=', nMeth, ' directmethbytes=', methBytes,
            ' streamable=', Ord(ClassIsStreamable(ci)),
            ' iface=', Ord(UClsIsInterface[ci]),
            ' record=', Ord(UClsIsRecord[ci]));
  end;
  { `reader=` is the PARSE-time fact (a `__rttireg()` node exists) and
    `registry=` is what EmitRTTI actually did with it. They are printed as two
    separate columns ON PURPOSE: collapsing them into one "registry: yes/no"
    would make a gate that never fires and a program that never asks read
    identically, which is the pair this gate exists to separate. registry=0
    with reader=1 is the legitimate third state -- a program that calls
    GetClass but declares no streamable class -- and it is not a defect. }
  WriteLn('PXXDBG a.rttiweight total classes=', nCls, ' streamable=', nStream,
          '  data=', totData, ' directmeth=', totCode,
          '  NOT-streamable data=', dropData, ' directmeth=', dropCode,
          '  reader=', Ord(RTTIRegRequested),
          ' registry=', RTTIRegistryCount,
          ' registrybytes=', regBytes,
          '  DataLen=', DataLen, ' CodeLen=', CodeLen);
end;

{ Map pxx's internal TTypeKind onto FPC's TTypeKind ORDINAL (typinfo.pas
  declares the same 30-member enum, in FPC's own declared order, purely so a
  vendor source doing `array[TTypeKind] of X` or a stray numeric comparison
  keeps working -- feature-pascal-corpus-generics settled that no BYTE-LAYOUT
  parity is needed, but the ordinal values cost nothing to keep faithful and
  the project default is FPC-faithful where it's free (see
  devdocs/progress: FPC-faithful, lax behind --strict-*). Widening this table
  to Extended-precision floats or Unicode variants can wait for a real corpus
  need. }
{ Read-side twin: `PxxKindToTypeKind` in lib/rtl/typinfo.pas, which every
  compiled program links. Deliberately two copies -- this one runs in the
  compiler, that one in the program, and there is no source they can share.
  Change either and change both. NOTE this is used for the TypeInfo() HEADER's
  Kind word only: PMethInfo.RetKind/ParamKinds, PFieldInfo.TypeKind and
  PPropInfo.OrdType keep the compiler's own numbering, because they select
  calling shapes and store widths that FPC's coarser kinds cannot express
  (devdocs/progress/decided/decide-rtti-kind-numbering.md). }
function PxxTkToFPCKind(tk: Integer): Integer;
begin
  case tk of
    Ord(tyInteger), Ord(tyInt8), Ord(tyUInt8), Ord(tyInt16), Ord(tyUInt16),
    Ord(tyInt32), Ord(tyUInt32), Ord(tyPromoInt32):
      Result := 1;                                        { tkInteger }
    Ord(tyChar): Result := 2;                              { tkChar }
    Ord(tySingle), Ord(tyDouble), Ord(tyExtended),
    Ord(tyCurrency),
    TYPEINFO_KEY_DATETIME, TYPEINFO_KEY_DATE, TYPEINFO_KEY_TIME: Result := 4; { tkFloat }
    Ord(tySet): Result := 5;                               { tkSet }
    Ord(tyShortString), Ord(tyFixedString), Ord(tyString): Result := 7; { tkSString }
    Ord(tyAnsiString): Result := 9;                        { tkAString }
    Ord(tyVariant): Result := 11;                          { tkVariant }
    Ord(tyRecord): Result := 13;                           { tkRecord }
    Ord(tyClass): Result := 15;                            { tkClass }
    Ord(tyBoolean): Result := 18;                          { tkBool }
    Ord(tyInt64), Ord(tyPromoInt64): Result := 19;         { tkInt64 }
    Ord(tyUInt64): Result := 20;                           { tkQWord }
    Ord(tyNativeInt): if TARGET_PTR_SIZE = 8 then Result := 19 else Result := 1;
    Ord(tyNativeUInt): if TARGET_PTR_SIZE = 8 then Result := 20 else Result := 1;
    Ord(tyPointer): Result := 29;                          { tkPointer }
    TYPEINFO_KEY_CLASSREF: Result := 28;                   { tkClassRef }
    TYPEINFO_KEY_WIDESTR: Result := 24;                    { tkUString }
    TYPEINFO_KEY_WIDECHAR: Result := 17;                   { tkWChar }
    else Result := 0;                                      { tkUnknown }
  end;
end;

{ Display name for an ordinal/scalar TypeInfoReq -- purely cosmetic (GetTypeName
  in the facade), so one canonical spelling per pxx tk is fine even though
  several source names alias to it (Integer/LongInt both -> tyInteger, etc). }
function TypeInfoOrdName(tk: Integer): AnsiString;
begin
  case tk of
    TYPEINFO_KEY_CLASSREF: Result := 'TClass';
    TYPEINFO_KEY_WIDESTR: Result := 'UnicodeString';
    TYPEINFO_KEY_WIDECHAR: Result := 'WideChar';
    TYPEINFO_KEY_DATETIME: Result := 'TDateTime';
    TYPEINFO_KEY_DATE: Result := 'TDate';
    TYPEINFO_KEY_TIME: Result := 'TTime';
    Ord(tyInteger):     Result := 'LongInt';
    Ord(tyInt8):        Result := 'ShortInt';
    Ord(tyUInt8):       Result := 'Byte';
    Ord(tyInt16):       Result := 'SmallInt';
    Ord(tyUInt16):      Result := 'Word';
    Ord(tyInt32):       Result := 'LongInt';
    Ord(tyUInt32):      Result := 'LongWord';
    Ord(tyNativeInt):   Result := 'NativeInt';
    Ord(tyNativeUInt):  Result := 'NativeUInt';
    Ord(tyInt64):       Result := 'Int64';
    Ord(tyUInt64):      Result := 'QWord';
    Ord(tyBoolean):     Result := 'Boolean';
    Ord(tyChar):        Result := 'Char';
    Ord(tySingle):      Result := 'Single';
    Ord(tyDouble):      Result := 'Double';
    Ord(tyExtended):    Result := 'Extended';
    Ord(tyCurrency):    Result := 'Currency';
    Ord(tySet):         Result := 'Set';
    Ord(tyVariant):     Result := 'Variant';
    Ord(tyAnsiString):  Result := 'AnsiString';
    Ord(tyShortString), Ord(tyFixedString), Ord(tyString): Result := 'ShortString';
    Ord(tyPointer):     Result := 'Pointer';
    Ord(tyPromoInt32), Ord(tyPromoInt64): Result := 'Integer';
    else Result := '';
  end;
end;

{ ===== TTypeData ==========================================================

  The payload DataPtr points at. Layout and the reasoning behind ONE fixed
  shape (rather than FPC's variant record) are documented at TYPEDATA_SIZE in
  defs.inc; typinfo.pas declares the reader side.

  TOrdType is FPC's ordinal-width code, same declared order as rtl/inc/rttih.inc:
  otSByte otUByte otSWord otUWord otSLong otULong otSQWord otUQWord. Every row
  below was diffed against an FPC 3.2.2 oracle, not recalled.

  ONE deliberate divergence, and it is the honest answer rather than the parity
  one: we report the width PXX ACTUALLY STORES THE VALUE IN. For all thirteen
  builtin ordinals that is also FPC's answer (measured). It differs for a
  SUBRANGE, because pxx does not narrow a subrange's storage the way FPC does --
  `TSub = 1..10` is 4 bytes here and 1 byte there, so we say otSLong where FPC
  says otSByte, while MinValue/MaxValue still carry the declared bounds and match
  FPC exactly. The consumer this ticket exists for (Generics.Defaults picking a
  comparer by ordinal width) uses OrdType to decide HOW MANY BYTES TO COMPARE, so
  handing it FPC's narrower answer would make it read one byte of a four-byte
  value. Parity would be a bug here, not a feature. }
function OrdTypeCode(size: Integer; signed: Boolean): Integer;
begin
  if size <= 1 then Result := 0
  else if size <= 2 then Result := 2
  else if size <= 4 then Result := 4
  else Result := 6;
  if not signed then Result := Result + 1;
end;

{ The ordinal/float TTypeData fields for a plain scalar tk. False = this tk has
  no payload at all (strings, variants, pointers, records...), and its DataPtr
  stays nil. A float returns True with fltTy = Ord(TFloatType), ordTy 0 and a
  zero range. }
function ScalarTypeData(tk: Integer; var ordTy, fltTy, loV, hiV: Int64): Boolean;
var sz: Integer; signed: Boolean;
begin
  ordTy := 0; fltTy := 0; loV := 0; hiV := 0; Result := False;
  case tk of
    Ord(tySingle):   begin fltTy := 0; Result := True; Exit; end;  { ftSingle }
    Ord(tyDouble), TYPEINFO_KEY_DATETIME, TYPEINFO_KEY_DATE, TYPEINFO_KEY_TIME:
                     begin fltTy := 1; Result := True; Exit; end;  { ftDouble }
    Ord(tyExtended): begin fltTy := 2; Result := True; Exit; end;  { ftExtended }
    Ord(tyCurrency): begin fltTy := 4; Result := True; Exit; end;  { ftCurr }
    { MaxLength. bug-p-a-published-short-string-property-is-read-as-an-ansistring }
    Ord(tyShortString), Ord(tyFixedString), Ord(tyString):
                     begin hiV := 255; Result := True; Exit; end;
    { Boolean is not "an unsigned byte 0..255": FPC reports 0..1 and so do we. }
    Ord(tyBoolean), Ord(tyBool8):
      begin ordTy := 1; loV := 0; hiV := 1; Result := True; Exit; end;
    Ord(tyInteger), Ord(tyInt8), Ord(tyUInt8), Ord(tyInt16), Ord(tyUInt16),
    Ord(tyInt32), Ord(tyUInt32), Ord(tyInt64), Ord(tyUInt64),
    Ord(tyNativeInt), Ord(tyNativeUInt), Ord(tyChar), Ord(tyWideChar),
    Ord(tyUCS4Char), Ord(tyPromoInt32), Ord(tyPromoInt64):
      Result := True;
    else Exit;
  end;
  { A promotable int is a {tag,payload} struct, so TypeSlotSize would report the
    struct; report the PAYLOAD's width, which is what the value ranges over. }
  if tk = Ord(tyPromoInt32) then sz := 4
  else if tk = Ord(tyPromoInt64) then sz := 8
  else sz := TypeSlotSize(IntToTypeKind(tk));
  signed := TypeSigned(IntToTypeKind(tk)) or (tk = Ord(tyPromoInt32)) or
            (tk = Ord(tyPromoInt64));
  ordTy := OrdTypeCode(sz, signed);
  if signed then
  begin
    case sz of
      1: begin loV := -128; hiV := 127; end;
      2: begin loV := -32768; hiV := 32767; end;
      4: begin loV := -2147483648; hiV := 2147483647; end;
      else begin loV := -9223372036854775807 - 1; hiV := 9223372036854775807; end;
    end;
  end
  else
  begin
    loV := 0;
    case sz of
      1: hiV := 255;
      2: hiV := 65535;
      4: hiV := 4294967295;
      else hiV := -1;   { 2^64-1 as a bit pattern -- see TYPEDATA_SIZE }
    end;
  end;
end;

{ Emit one TTypeData blob and point hdrOff's DataPtr at it. It takes every slot
  rather than growing a per-kind overload precisely because the shape is uniform:
  a category with nothing to say for a slot passes 0 / -1 and the slot stays
  zero. elemRefOff < 0 = the element type has no RTTI blob, so ElemRef stays nil.
  Returns the blob's Data[] offset so the caller can append a dims table. }
function EmitTypeData(hdrOff: Integer; ordTy, fltTy, minV, maxV, elemKind,
                      elemSize, elemCount, dimCount: Int64;
                      elemRefOff: Integer): Integer;
var td: Integer;
begin
  td := DataLen;
  DataPutZeros(TYPEDATA_SIZE);
  PatchDataU64(td + 0,  ordTy);
  PatchDataU64(td + 8,  fltTy);
  PatchDataU64(td + 16, minV);
  PatchDataU64(td + 24, maxV);
  PatchDataU64(td + 32, elemKind);
  if elemRefOff >= 0 then AddDataPtrFix(td + 40, elemRefOff);
  PatchDataU64(td + 48, elemSize);
  PatchDataU64(td + 56, elemCount);
  PatchDataU64(td + 64, dimCount);
  AddDataPtrFix(hdrOff + 16, td);
  Result := td;
end;

{ How many dimensions a named fixed-array type has. ArrTypeNDims is 0, not 1,
  for a ONE-dimensional array: the ArrTypeDimLo/Span table is only filled from
  two dimensions up (pasparser_decl.inc), and a 1-D array's single pair of
  bounds lives in ArrTypeLo/ArrTypeHi instead. Reading NDims raw is how a 1-D
  array would report DimCount=0 and a nil-looking bounds table. }
function ArrTypeDimCount(ai: Integer): Integer;
begin
  Result := ArrTypeNDims[ai];
  if Result < 2 then Result := 1
  else if Result > MAX_ARR_DIMS then Result := MAX_ARR_DIMS;
end;

{ The static-array bounds table DimsPtr points at: DimCount {Lo,Hi} Int64 pairs,
  appended straight after the TTypeData so one contiguous run covers the type.
  ArrTypeDimSpan holds the element COUNT of a dimension, so its high bound is
  lo + span - 1. Both array shapes are normalised into the SAME table here (see
  ArrTypeDimCount) so the reader never has to know which one it has. }
procedure EmitTypeDataDims(tdOff, ai: Integer);
var d, dims, nd, lo, span: Integer;
begin
  nd := ArrTypeDimCount(ai);
  dims := DataLen;
  DataPutZeros(nd * TYPEDATA_DIM_SIZE);
  if ArrTypeNDims[ai] < 2 then
  begin
    PatchDataU64(dims + 0, ArrTypeLo[ai]);
    PatchDataU64(dims + 8, ArrTypeHi[ai]);
  end
  else
    for d := 0 to nd - 1 do
    begin
      lo   := ArrTypeDimLo[ai * MAX_ARR_DIMS + d];
      span := ArrTypeDimSpan[ai * MAX_ARR_DIMS + d];
      PatchDataU64(dims + d * TYPEDATA_DIM_SIZE + 0, lo);
      PatchDataU64(dims + d * TYPEDATA_DIM_SIZE + 8, lo + span - 1);
    end;
  AddDataPtrFix(tdOff + 72, dims);
end;

{ Ord(TTypeKind) for an element/component type, given the pxx tk and the enum
  type id an enum element carries. An enum is tyInteger + an enum id in pxx, so
  PxxTkToFPCKind alone would report tkInteger for it -- the one place the two
  inputs are not interchangeable. }
function ElemFPCKind(elemTk, elemEnumId: Integer): Integer;
begin
  if elemEnumId >= 0 then Result := 3   { tkEnumeration }
  else Result := PxxTkToFPCKind(elemTk);
end;

{ The element type's own RTTI blob offset, or -1 when it has none: an enum's
  PEnumRTTI, a class/record's TClassRTTI. Same idiom as TPropInfo.TypeRef. }
function ElemRTTIOff(elemEnumId, elemRec: Integer): Integer;
begin
  Result := -1;
  if (elemEnumId >= 0) and (elemEnumId < EnumTypeCount) then
    Result := EnumTypeRTTIOff[elemEnumId]
  else if elemRec >= REC_UCLASS_BASE then
    Result := UClsRTTIOff[elemRec - REC_UCLASS_BASE];
end;

{ Build the uniform "PTypeInfo" header -- {Kind:Int64; NamePtr:PString;
  DataPtr:Pointer}, 24 bytes on every target -- for every widened TypeInfo(T)
  request collected during parsing (RegisterTypeInfoReq). Runs right after
  EmitRTTI so class/record requests can point DataPtr at the ALREADY-emitted
  UClsRTTIOff[ci] blob (the same TClassRTTI/layout-descriptor typinfo.pas
  already reads). Pascal's TypeInfo(TEnum) comes through here too since
  2026-11-19 (TYPEINFO_REQ_CAT_ENUM); NilPy's still takes the legacy blob
  path, which typinfo.pas's enum readers also accept. }
procedure EmitTypeInfoHeaders;
var i, hdr, strIdx, ci, kind, enLo, enHi: Integer; nm: AnsiString; enumTd: Boolean;
    tdOff, elemTk, elemEnum, elemRec, elemSz: Integer;
    ordTy, fltTy, loV, hiV: Int64;
    reqIdx: Integer; propsToo: Boolean;
begin
  { EVERY class with a blob gets a header, whether or not the program ever
    wrote TypeInfo() for it -- because `x.ClassInfo` is a RUNTIME member on a
    possibly-dynamic receiver. `o: TObject` holding a TDer must answer TDer's
    header, and nothing in the token stream says which classes a program will
    ask about, so the answer has to be reachable from the blob rather than
    minted per compile-time use.
    RegisterTypeInfoReq dedups on (cat, key), so a class the program DOES write
    TypeInfo() for gets ONE header shared with the ClassInfo path -- which is
    exactly what `o.ClassInfo = TypeInfo(TFoo)` asserts, and why the dedup is
    load-bearing here rather than merely thrifty.
    Registering happens in its own loop because the emit loop below walks
    TypeInfoReqCount, and growing that array while iterating it would emit some
    headers and silently skip others.
    feature-a-classinfo-returns-the-typinfo-header }
  for ci := 0 to UClsCount - 1 do
    if (not UClsIsRecord[ci]) and (UClsRTTIOff[ci] >= 0) then
      reqIdx := RegisterTypeInfoReq(TYPEINFO_REQ_CAT_CLASS, ci);
  { the types of published properties, for PPropInfo^.PropType }
  propsToo := FindCompiledUnit('typinfo') >= 0;
  if propsToo then
    for i := 0 to UPropCount - 1 do
      if (UPropRttiOff[i] > 0) and (UPropTiCat[i] > 0) then
        reqIdx := RegisterTypeInfoReq(UPropTiCat[i], UPropTiKey[i]);

  for i := 0 to TypeInfoReqCount - 1 do
  begin
    hdr := DataLen;
    { an enumeration has a fourth word, its TTypeData: DataPtr is its names }
    enumTd := (TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_ENUM) and (propsToo or EmitObjMode);
    if enumTd then DataPutZeros(32) else DataPutZeros(24);
    { Never written at run time (kind, name and DataPtr are filled here and by
      the backlink pass below), so it is RTTI for placement purposes: read-only
      on an executable, a flash candidate on an ESP object. Marked before the
      name is interned so ranges ascend. 83 headers, 1,992 B of SRAM on the
      NilPy C3 demo. feature-a-a-table-filled-at-startup-is-sram-that-could-have-been-flash }
    RttiRoMark(hdr, DataLen);
    if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_ORD then
    begin
      kind := PxxTkToFPCKind(TypeInfoReqKey[i]);
      PatchDataU64(hdr + 0, kind);
      nm := TypeInfoOrdName(TypeInfoReqKey[i]);
      if nm <> '' then
      begin
        strIdx := InternStr(nm);
        AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      end;
      { DataPtr -> a TTypeData for every kind that has something to put in one:
        the ordinals (OrdType + the type's full value range) and the floats
        (FloatType). Strings, Variant and Pointer keep a nil DataPtr, because a
        uniform payload of all-zeros says nothing a reader could use, and
        "nil = no descriptor" is the cheaper contract. }
      if ScalarTypeData(TypeInfoReqKey[i], ordTy, fltTy, loV, hiV) then
        tdOff := EmitTypeData(hdr, ordTy, fltTy, loV, hiV, 0, 0, 0, 0, -1);
    end
    else if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_CLASS then
    begin
      ci := TypeInfoReqKey[i];
      { tkClass, tkInterface, and tkInterfaceRaw for a CORBA one }
      if not UClsIsInterface[ci] then kind := 15
      else if UClsIsComInterface[ci] then kind := 14
      else kind := 22;
      PatchDataU64(hdr + 0, kind);
      nm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
      strIdx := InternStr(nm);
      AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      if UClsRTTIOff[ci] >= 0 then
        AddDataPtrFix(hdr + 16, UClsRTTIOff[ci]);   { -> TClassRTTI, same blob AN_CLASSREF points at }
    end
    else if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_ALIAS then
    begin
      { A named type from the alias table. Kind comes from what the alias
        DEFINES, because AliasTk alone cannot say it: a subrange and a
        string[N] both carry an ordinary scalar tk, and only AliasIsSub /
        AliasStrCap distinguish them from the plain rename that shares it.
        Measured against FPC 3.2.2 — see TYPEINFO_REQ_CAT_ALIAS in defs.inc
        for the name rule and why a plain rename does NOT keep its own name. }
      ci := TypeInfoReqKey[i];
      if AliasProcSig[ci] >= 0 then
      begin
        { Both shapes carry a signature; only AliasTk separates them. A method
          pointer is a 16-byte {Code,Data} record (RegisterMethodPtrTypeAlias
          sets tyRecord), a plain procedural type is a bare code address
          (tyPointer). Measured: FPC 3.2.2 says 6 for `procedure(x: Integer) of
          object` and 23 for `procedure(x: Integer)` / `function(x): Integer`. }
        if AliasTk[ci] = Ord(tyRecord) then kind := 6  { tkMethod }
        else kind := 23;                               { tkProcVar }
      end
      else if AliasStrCap[ci] > 0 then kind := 7      { tkSString }
      else kind := PxxTkToFPCKind(AliasTk[ci]);       { subrange -> 1, set -> 5, … }
      PatchDataU64(hdr + 0, kind);
      if (AliasProcSig[ci] >= 0) or (AliasStrCap[ci] > 0) or AliasIsSub[ci] or AliasIsDistinct[ci] or
         (AliasTk[ci] = Ord(tySet)) then
        nm := GetSliceName(AliasNOff[ci], AliasNLen[ci])   { defines a type: own name }
      else
        nm := TypeInfoOrdName(AliasTk[ci]);                { plain rename: pass through }
      if nm <> '' then
      begin
        strIdx := InternStr(nm);
        AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      end;
      { DataPtr -> TTypeData, one arm per thing an alias can DEFINE:
          * string[N]  -> the length range 0..N (FPC's MaxLength)
          * subrange   -> its DECLARED bounds, with the OrdType of the width pxx
                          actually stores it in (see OrdTypeCode's note on why
                          that is deliberately not FPC's narrower answer)
          * set        -> the ELEMENT's kind, ord width, value range and RTTI
                          blob. FPC's tkSet TTypeData is (OrdType, CompType) and
                          this is the same two facts plus the range they imply.
          * plain rename -> the base type's own scalar payload, which is what
                          FPC does too: TypeInfo(TMyInt = Integer) reports
                          LongInt's full range, measured.
        A procedural type / method pointer gets none: its signature is a Procs[]
        row, and inventing a shape for it before a consumer exists is exactly
        what this ticket was held back to avoid. It needs no guard of its own --
        its AliasTk is tyPointer or tyRecord, and ScalarTypeData answers False
        for both. }
      if AliasStrCap[ci] > 0 then
        tdOff := EmitTypeData(hdr, 0, 0, 0, AliasStrCap[ci], 0, 0, 0, 0, -1)
      else if AliasIsSub[ci] then
      begin
        if ScalarTypeData(AliasTk[ci], ordTy, fltTy, loV, hiV) then
          tdOff := EmitTypeData(hdr, ordTy, fltTy, AliasSubLo[ci],
                                AliasSubHi[ci], 0, 0, 0, 0, -1);
      end
      else if AliasTk[ci] = Ord(tySet) then
      begin
        elemTk   := AliasSetElemTk[ci];
        elemEnum := AliasElemTk[ci];   { for a SET alias this slot is the element ENUM id, or -1 }
        if (elemEnum >= 0) and (elemEnum < EnumTypeCount) then
        begin
          { pxx stores an enum in a 4-byte UNSIGNED slot -> otULong, which is
            also what FPC 3.2.2 answers for `set of TEnum` (measured: ord=5). }
          ordTy  := OrdTypeCode(4, False);
          loV    := 0;
          hiV    := EnumTypeValCount[elemEnum] - 1;
          elemSz := 4;
        end
        else
        begin
          if not ScalarTypeData(elemTk, ordTy, fltTy, loV, hiV) then
          begin ordTy := 0; loV := 0; hiV := 0; end;
          elemSz := TypeSlotSize(IntToTypeKind(elemTk));
        end;
        tdOff := EmitTypeData(hdr, ordTy, 0, loV, hiV,
                              ElemFPCKind(elemTk, elemEnum), elemSz, 0, 0,
                              ElemRTTIOff(elemEnum, REC_NONE));
      end
      else if ScalarTypeData(AliasTk[ci], ordTy, fltTy, loV, hiV) then
        tdOff := EmitTypeData(hdr, ordTy, fltTy, loV, hiV, 0, 0, 0, 0, -1);
    end
    else if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_ARRAY then
    begin
      { A named array type. ArrTypeIsDyn is the whole decision — measured
        against FPC 3.2.2: `TArr = array[0..3] of Integer` is 12 tkArray,
        `TDyn = array of Integer` is 21 tkDynArray, and both report their own
        name. }
      ci := TypeInfoReqKey[i];
      if ArrTypeIsDyn[ci] then kind := 21 else kind := 12;
      PatchDataU64(hdr + 0, kind);
      nm := ArrTypeName[ci];
      if nm <> '' then
      begin
        strIdx := InternStr(nm);
        AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      end;
      { DataPtr -> TTypeData: the element's kind, size and RTTI blob for both
        shapes, plus — for a STATIC array — the total element count and the
        per-dimension bounds table. A dynamic array reports its nesting depth in
        DimCount (`array of array of T` is 2) and a nil DimsPtr, because its
        bounds are a runtime property of the value, not of the type. }
      elemTk   := ArrTypeElemTk[ci];
      elemEnum := ArrTypeElemEnumId[ci];
      elemRec  := ArrTypeElemRec[ci];
      if (elemRec >= REC_UCLASS_BASE) and (elemTk = Ord(tyRecord)) then
        elemSz := RecSize(elemRec)
      else
        elemSz := TypeSlotSize(IntToTypeKind(elemTk));
      if ArrTypeIsDyn[ci] then
        tdOff := EmitTypeData(hdr, 0, 0, 0, 0, ElemFPCKind(elemTk, elemEnum),
                              elemSz, 0, ArrTypeDynDepth[ci],
                              ElemRTTIOff(elemEnum, elemRec))
      else
      begin
        tdOff := EmitTypeData(hdr, 0, 0, 0, 0, ElemFPCKind(elemTk, elemEnum),
                              elemSz, ArrTypeHi[ci] - ArrTypeLo[ci] + 1,
                              ArrTypeDimCount(ci),
                              ElemRTTIOff(elemEnum, elemRec));
        EmitTypeDataDims(tdOff, ci);
      end;
    end
    else if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_ENUM then
    begin
      { TYPEINFO_REQ_CAT_ENUM: the one-shape contract. DataPtr is the blob
        EmitRTTI has already emitted for every enum. }
      ci := TypeInfoReqKey[i];
      PatchDataU64(hdr + 0, 3); { tkEnumeration }
      nm := GetSliceName(EnumTypeNOff[ci], EnumTypeNLen[ci]);
      if nm <> '' then
      begin
        strIdx := InternStr(nm);
        AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      end;
      if EnumTypeRTTIOff[ci] >= 0 then
        AddDataPtrFix(hdr + 16, EnumTypeRTTIOff[ci]);
      { bug-p-the-type-data-of-an-enumeration-has-no-bounds }
      if enumTd then
      begin
        EnumTypeOrdRange(ci, enLo, enHi);
        tdOff := EmitTypeData(hdr + 8, OrdTypeCode(EnumTypeSize[ci], enLo < 0), 0,
                              enLo, enHi, 0, 0, 0, 0, -1);
      end;
    end
    else if TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_RECORD then
    begin
      ci := TypeInfoReqKey[i];
      PatchDataU64(hdr + 0, 13); { tkRecord }
      nm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
      strIdx := InternStr(nm);
      AddDataPtrFix(hdr + 8, Strs[strIdx].Offset);
      if UClsRTTIOff[ci] >= 0 then
        AddDataPtrFix(hdr + 16, UClsRTTIOff[ci]);   { -> the record's layout descriptor, if it has one }
    end;
    TypeInfoReqOff[i] := hdr;
  end;

  { The BACKLINK, and it can only be written now: the blob is emitted by
    EmitRTTI, the header by the loop above, so the blob's +104 word is the one
    field whose target does not exist when the blob is filled. Same two-phase
    shape as the VMT backlink at -8, for the same reason.
    A second lookup rather than a remembered index: RegisterTypeInfoReq is a
    dedup, so asking it again returns the request the loop above just emitted,
    and there is no third state where the two disagree. }
  for i := 0 to TypeInfoReqCount - 1 do
    if (TypeInfoReqCat[i] = TYPEINFO_REQ_CAT_CLASS) and (TypeInfoReqOff[i] >= 0) then
    begin
      ci := TypeInfoReqKey[i];
      if (ci >= 0) and (ci < UClsCount) and (UClsRTTIOff[ci] >= 0) then
        AddDataPtrFix(UClsRTTIOff[ci] + 104, TypeInfoReqOff[i]);
    end;
  if propsToo then
    for i := 0 to UPropCount - 1 do
      if (UPropRttiOff[i] > 0) and (UPropTiCat[i] > 0) then
        AddDataPtrFix(UPropRttiOff[i] + 64, TypeInfoReqOff[RegisterTypeInfoReq(UPropTiCat[i], UPropTiKey[i])]);
end;

{ One kind-8 member and its side block: `cnt` consecutive instances of record
  `rec` at instance offset `off`, run with rec's own Initialize/Finalize.
  Layout in EmitLayoutRTTI's pass 2b comment. feature-pascal-management-operators-on-a-class-field }
procedure MgmtEmitMember(off, cnt, rec, depth, hdr, side: Integer; var k, sIdx: Integer);
var mHdr, sb, mp: Integer;
begin
  mHdr := hdr + REC_DESC_HDR_SIZE + k * 16;
  sb := side + sIdx * 24;
  PatchDataI32(mHdr + 0, off);
  PatchDataI32(mHdr + 4, 8);
  DescKindSeen[8] := True;   { DceCutDeadKindArms }
  PatchDataI32(mHdr + 8, cnt);
  PatchDataI32(mHdr + 12, sb - (mHdr + 12));
  AddDataRelFix(mHdr + 12, sb);
  mp := FindOpOverload(OPK_INITIALIZE, Ord(tyRecord), rec);
  if mp >= 0 then AddMethodFix(sb + 0, mp, MFK_MGMTOP);
  mp := FindOpOverload(OPK_FINALIZE, Ord(tyRecord), rec);
  if mp >= 0 then AddMethodFix(sb + 8, mp, MFK_MGMTOP);
  PatchDataI32(sb + 16, UClsSize_[rec - REC_UCLASS_BASE]);
  PatchDataI32(sb + 20, depth);
  Inc(sIdx);
  Inc(k);
end;

{ Flatten one instance of record `r` at instance offset `off`, PRE-ORDER: r's
  own operators first, then each participating field in declaration order.
  That is fpc 3.2.2's order for a record inside a CLASS, for BOTH operators
  (measured: the outer Initialize runs before its fields', and so does the
  outer Finalize) -- not the post-order Initialize a LOCAL gets from the
  scope desugar. A leaf (declares operators, holds none deeper) is one member
  for any array length; a record holding more is flattened per element.
  Member for member what RecMgmtFlatCount counts. feature-pascal-management-operators-on-a-class-field }
procedure MgmtEmitRec(r, off, depth, nest, hdr, side: Integer; var k, sIdx: Integer);
var ci, i, fi, fr, n, e: Integer;
begin
  if nest > 8 then Exit;
  if RecHasScopeManagementOp(r) then
    MgmtEmitMember(off, 1, r, depth, hdr, side, k, sIdx);
  ci := r - REC_UCLASS_BASE;
  for i := 0 to UClsFCount[ci] - 1 do
  begin
    fi := UClsFBase[ci] + i;
    fr := FieldMgmtOpRec(fi);
    if fr < 0 then Continue;
    if UFldIsArray[fi] then n := UFldArrLen[fi] else n := 1;
    if RecContainsManagementOp(fr, 0) then
    begin
      for e := 0 to n - 1 do
        MgmtEmitRec(fr, off + UFldOff_[fi] + e * UClsSize_[fr - REC_UCLASS_BASE],
                    depth, nest + 1, hdr, side, k, sIdx);
    end
    else
      MgmtEmitMember(off + UFldOff_[fi], n, fr, depth, hdr, side, k, sIdx);
  end;
end;

procedure EmitLayoutRTTI;
var
  ci, i, fi, base, cnt, mCount, dCount, mHdr, dynDescOff: Integer;
  hdr, subCi, arrCount, mKind, typeRef: Integer;
  depth, baseKind, elSize, baseTypeRef, k, dynIdx, cCi: Integer;
  targetPtrSize, layStart: Integer;
  mm, side, sIdx, sb, mp: Integer;   { kind-8 members }



begin
  targetPtrSize := TARGET_PTR_SIZE;
  layStart := DataLen;

  { Pass 1: pre-allocate RTTI offsets in Data[] }
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsIsRecord[ci] and RecordHasManagedFields(ci + REC_UCLASS_BASE) then
    begin
      UClsRTTIOff[ci] := DataLen;
      mCount := 0;
      dCount := 0;
      base := UClsFBase[ci];
      cnt := UClsFCount[ci];
      for i := 0 to cnt - 1 do
      begin
        fi := base + i;
        if RecordDescMember(fi) then
        begin
          Inc(mCount);
          if FieldIsDynHandleSlots(fi) then
            Inc(dCount);
        end;
      end;
      DataPutZeros(REC_DESC_HDR_SIZE + mCount * 16 + dCount * 20);
    end;
  end;

  { Pass 1b: CLASS layout descriptors — same record-descriptor format (so
    PXXRecordRelease consumes it for kinds 1-3) plus member kind 4 = COM
    interface field. Fields are collected over the WHOLE parent chain (UFldOff_
    is the absolute instance offset, so one flat descriptor covers inherited
    members). Backlinked at [VMT-16]; PXXClassFinalize dispatches on the
    instance's RUNTIME class (bug-a-class-managed-fields-not-finalized). }
  for ci := 0 to UClsCount - 1 do
  begin
    if (not UClsIsRecord[ci]) and (not UClsIsInterface[ci]) then
    begin
      mCount := 0;
      dCount := 0;
      cCi := ci;
      while cCi >= 0 do
      begin
        base := UClsFBase[cCi];
        cnt := UClsFCount[cCi];
        for i := 0 to cnt - 1 do
        begin
          fi := base + i;
          if ClassFieldNeedsFinal(fi) then
          begin
            Inc(mCount);
            if FieldIsDynHandleSlots(fi) then
              Inc(dCount);
          end;
          { a kind-8 member is ADDITIONAL to whatever kind the same field
            already has (a TBar with a string is kind 3 for the string AND
            kind 8 for its operators) }
          mCount := mCount + FieldMgmtFlatCount(fi);
        end;
        cCi := UClsParent[cCi];
      end;
      if mCount > 0 then
      begin
        UClsLayoutOff[ci] := DataLen;
        DataPutZeros(REC_DESC_HDR_SIZE + mCount * 16 + dCount * 20);
      end;
    end;
  end;
  { Passes 1 and 1b lay the descriptors down back to back with nothing
    interned between them, and pass 2 only patches them: never written at run
    time, so RTTI for placement (read-only in an executable, a flash candidate
    in an ESP object). feature-a-a-table-filled-at-startup-is-sram-that-could-have-been-flash }
  RttiRoMark(layStart, DataLen);

  { Pass 2: fill descriptors }
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsIsRecord[ci] and RecordHasManagedFields(ci + REC_UCLASS_BASE) then
    begin
      hdr := UClsRTTIOff[ci];
      PatchDataI32(hdr + 0, 1); { Kind = 1 (Record) }
      PatchDataI32(hdr + 4, UClsSize_[ci]); { Size }

      base := UClsFBase[ci];
      cnt := UClsFCount[ci];
      mCount := RecordManagedFieldCount(ci);

      k := 0;
      dynIdx := 0;
      for i := 0 to cnt - 1 do
      begin
        fi := base + i;
        if RecordDescMember(fi) then
        begin
          mHdr := hdr + REC_DESC_HDR_SIZE + k * 16;
          PatchDataI32(mHdr + 0, UFldOff_[fi]); { Offset }

          { ARRAY-NESS FIRST. UFldTk of an array field is its ELEMENT type, so
            asking `= tyAnsiString` before asking `is this a dyn array` claims
            `v: array of AnsiString` is a plain String member. The descriptor
            then describes the array HANDLE as a string, and PXXRecordRelease's
            kind-1 arm runs PXXStrDecRef on it: that decrements the word at the
            array's refcount offset and frees the array BLOCK, so it looks like
            it worked -- exactly one free per record -- while the elements are
            never walked and every string in the array leaks.

            Measured: a record local holding `array of AnsiString`, 1500 trips,
            allocs=3000 frees=1499 live=1501 -- one free per iteration, the
            array, never the string. The leaked count scales with the ELEMENT
            count (3 elements per array leaked 3 per trip), which is what
            identifies the elements rather than the array as the survivors.

            `array of TE` where TE is a record with a string was always FINE,
            and that inversion is the tell: tyRecord does not match the string
            test, so it fell through to the dyn-array arm and got a correct
            kind-3 element walk. One element kind was broken because one element
            kind collided with an earlier branch.

            This is the ORDER hazard ManagedElemKind's own header warns about
            for interface-before-record, in a second pair. A FIXED-length array
            of strings still lands on the string arm below and is still correct:
            arrCount carries its length and the walk strides by pointer size. }
          if FieldIsDynHandleSlots(fi) then
            mKind := 2
          else if UFldTk[fi] = Ord(tyAnsiString) then
            mKind := 1
          else if FieldIsComInterface(fi) then
            mKind := 4
          else if UFldTk[fi] = Ord(tyVariant) then
            mKind := 5                 { Variant slot (PXXVarClear / PXXVarRetain) }
          else if TypeIsPromoInt(IntToTypeKind(UFldTk[fi])) then
            mKind := 7                 { promo slot: [tag][payload], stride in typeRef }
          else
            mKind := 3;
          PatchDataI32(mHdr + 4, mKind);
          DescKindSeen[mKind] := True;   { DceCutDeadKindArms }

          if UFldIsArray[fi] then
          begin
            if UFldArrLen[fi] = -1 then
              arrCount := 1
            else
              arrCount := UFldArrLen[fi];
          end
          else
            arrCount := 1;
          PatchDataI32(mHdr + 8, arrCount);

          typeRef := 0;
          { A kind-7 member carries its STRIDE here rather than a descriptor offset
            or an id -- the same discriminated slot kinds 4/5/6 use in an ARRAY
            descriptor. It has to: PromoInt is a 16-byte slot on a 64-bit target and
            8 on a 32-bit one, so unlike every other kind the ACTION is one thing and
            the SIZE is not, and a constant in the runtime walk would be wrong on half
            the targets. Sending the compiler's own TypeSlotSize answer means the
            runtime cannot disagree with the compiler about the layout -- the argument
            ManagedElemRef makes for the array case, in the record/class case. }
          if mKind = 7 then
            typeRef := TypeSlotSize(IntToTypeKind(UFldTk[fi]));
          if mKind = 2 then
          begin
            dynDescOff := hdr + REC_DESC_HDR_SIZE + mCount * 16 + dynIdx * 20;
            typeRef := dynDescOff - (mHdr + 12);

            PatchDataI32(dynDescOff + 0, 2); { Kind = 2 (DynArray) }

            depth := FieldHandleDynDepth(fi);
            { ASK ManagedElemKind, do not respell it. This spelled out kinds 1
              and 3 only, so a FIELD holding `array of Variant` or `array of
              <interface>` got baseKind 0 and its elements were never walked:
              measured 1500 trips over a record local with a 2-element array,
              allocs=4274 frees=1424 live=2850 for both, i.e. two leaked per
              trip. That is the exact failure ManagedElemKind's own header
              predicts for anyone who writes the policy down a tenth time.
              ManagedElemKindLocked, matching the anonymous-array site below:
              it degrades kinds 4 and 6 ONLY under --threadsafe, where releasing
              one would re-enter the non-reentrant heap lock and hang. }
            baseKind := ManagedElemKindLocked(UFldTk[fi], UFldRec_[fi]);

            if depth > 1 then
              elSize := targetPtrSize
            else
            begin
              if (baseKind = 1) or (baseKind = 4) then
                elSize := targetPtrSize
              else if baseKind = 3 then
                elSize := UClsSize_[UFldRec_[fi] - REC_UCLASS_BASE]
              else
                elSize := TypeStorageSize(IntToTypeKind(UFldTk[fi]), UFldRec_[fi]);
            end;
            PatchDataI32(dynDescOff + 4, elSize);
            PatchDataI32(dynDescOff + 8, depth);
            PatchDataI32(dynDescOff + 12, baseKind);

            baseTypeRef := 0;
            if baseKind = 3 then
            begin
              subCi := UFldRec_[fi] - REC_UCLASS_BASE;
              if (subCi >= 0) and (subCi < UClsCount) and (UClsRTTIOff[subCi] >= 0) then
              begin
                baseTypeRef := UClsRTTIOff[subCi] - (dynDescOff + 16);
                AddDataRelFix(dynDescOff + 16, UClsRTTIOff[subCi]);
              end
            end
            else if (baseKind = 4) or (baseKind = 5) or (baseKind = 6) then
              { kind 4 carries the interface ID in this slot, kinds 5/6 the
                element STRIDE — ManagedElemRef is the one place that knows
                which, and its header says so. }
              baseTypeRef := ManagedElemRef(UFldTk[fi], UFldRec_[fi]);
            PatchDataI32(dynDescOff + 16, baseTypeRef);

            Inc(dynIdx);
          end
          else if mKind = 3 then
          begin
            subCi := UFldRec_[fi] - REC_UCLASS_BASE;
            if (subCi >= 0) and (subCi < UClsCount) and (UClsRTTIOff[subCi] >= 0) then
            begin
              typeRef := UClsRTTIOff[subCi] - (mHdr + 12);
              AddDataRelFix(mHdr + 12, UClsRTTIOff[subCi]);
            end
          end
          else if mKind = 4 then
            { COM interface member: typeRef carries the interface id, the key
              PXXIntfAddRef/PXXIntfRelease dispatch on — the same discriminated
              slot the CLASS layout descriptor uses. }
            typeRef := UFldRec_[fi] - REC_UCLASS_BASE;
          PatchDataI32(mHdr + 12, typeRef);

          Inc(k);
        end;
      end;
      PatchDataI32(hdr + 8, k); { MemberCount }
    end;
  end;

  { Pass 2b: fill CLASS layout descriptors and patch the [VMT-16] backlink. }
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsLayoutOff[ci] >= 0 then
    begin
      hdr := UClsLayoutOff[ci];
      PatchDataI32(hdr + 0, 1); { Kind = 1 (Record-format layout) }
      PatchDataI32(hdr + 4, UClsSize_[ci]); { Size }

      { first count managed members over the chain (dyn sub-desc area base) }
      mCount := 0;
      cCi := ci;
      while cCi >= 0 do
      begin
        base := UClsFBase[cCi];
        cnt := UClsFCount[cCi];
        for i := 0 to cnt - 1 do
        begin
          if ClassFieldNeedsFinal(base + i) then Inc(mCount);
          mCount := mCount + FieldMgmtFlatCount(base + i);   { kind 8 }
        end;
        cCi := UClsParent[cCi];
      end;

      k := 0;
      dynIdx := 0;
      cCi := ci;
      while cCi >= 0 do
      begin
        base := UClsFBase[cCi];
        cnt := UClsFCount[cCi];
        for i := 0 to cnt - 1 do
        begin
          fi := base + i;
          if ClassFieldNeedsFinal(fi) then
          begin
            mHdr := hdr + REC_DESC_HDR_SIZE + k * 16;
            PatchDataI32(mHdr + 0, UFldOff_[fi]); { Offset (absolute in instance) }

            { Array-ness FIRST -- the class-layout twin of the record-layout
              ordering above, same reason, same bug. Grepped for it rather than
              fixing one arm: `array of AnsiString` was misdescribed as a String
              member in BOTH descriptor writers. }
            if FieldIsDynHandleSlots(fi) then
              mKind := 2
            else if UFldTk[fi] = Ord(tyAnsiString) then
              mKind := 1
            else if FieldIsComInterface(fi) then
              mKind := 4
            else if UFldTk[fi] = Ord(tyVariant) then
              mKind := 5                 { Variant slot (PXXVarClear on finalize) }
            else if UFldTk[fi] = Ord(tyClass) then
              mKind := 6                 { object binding (PXXObjRelease on finalize) }
            else if TypeIsPromoInt(IntToTypeKind(UFldTk[fi])) then
              mKind := 7                 { promo slot: [tag][payload], stride in typeRef }
            else
              mKind := 3;
            PatchDataI32(mHdr + 4, mKind);
            DescKindSeen[mKind] := True;   { DceCutDeadKindArms }

            if UFldIsArray[fi] then
            begin
              if UFldArrLen[fi] = -1 then
                arrCount := 1
              else
                arrCount := UFldArrLen[fi];
            end
            else
              arrCount := 1;
            PatchDataI32(mHdr + 8, arrCount);

            typeRef := 0;
            { A kind-7 member carries its STRIDE here rather than a descriptor offset
              or an id -- the same discriminated slot kinds 4/5/6 use in an ARRAY
              descriptor. It has to: PromoInt is a 16-byte slot on a 64-bit target and
              8 on a 32-bit one, so unlike every other kind the ACTION is one thing and
              the SIZE is not, and a constant in the runtime walk would be wrong on half
              the targets. Sending the compiler's own TypeSlotSize answer means the
              runtime cannot disagree with the compiler about the layout -- the argument
              ManagedElemRef makes for the array case, in the record/class case. }
            if mKind = 7 then
              typeRef := TypeSlotSize(IntToTypeKind(UFldTk[fi]));
            if mKind = 2 then
            begin
              dynDescOff := hdr + REC_DESC_HDR_SIZE + mCount * 16 + dynIdx * 20;
              typeRef := dynDescOff - (mHdr + 12);

              PatchDataI32(dynDescOff + 0, 2); { Kind = 2 (DynArray) }

              depth := FieldHandleDynDepth(fi);
              { The class-layout twin of the record-layout site above: ask
                ManagedElemKind rather than respelling kinds 1 and 3, so an
                `array of Variant` or `array of <interface>` FIELD gets its
                elements walked instead of silently getting baseKind 0. }
              baseKind := ManagedElemKindLocked(UFldTk[fi], UFldRec_[fi]);

              if depth > 1 then
                elSize := targetPtrSize
              else
              begin
                if (baseKind = 1) or (baseKind = 4) then
                  elSize := targetPtrSize
                else if baseKind = 3 then
                  elSize := UClsSize_[UFldRec_[fi] - REC_UCLASS_BASE]
                else
                  elSize := TypeStorageSize(IntToTypeKind(UFldTk[fi]), UFldRec_[fi]);
              end;
              PatchDataI32(dynDescOff + 4, elSize);
              PatchDataI32(dynDescOff + 8, depth);
              PatchDataI32(dynDescOff + 12, baseKind);

              baseTypeRef := 0;
              if baseKind = 3 then
              begin
                subCi := UFldRec_[fi] - REC_UCLASS_BASE;
                if (subCi >= 0) and (subCi < UClsCount) and (UClsRTTIOff[subCi] >= 0) then
                begin
                  baseTypeRef := UClsRTTIOff[subCi] - (dynDescOff + 16);
                  AddDataRelFix(dynDescOff + 16, UClsRTTIOff[subCi]);
                end
              end
              else if (baseKind = 4) or (baseKind = 5) or (baseKind = 6) then
                baseTypeRef := ManagedElemRef(UFldTk[fi], UFldRec_[fi]);
              PatchDataI32(dynDescOff + 16, baseTypeRef);

              Inc(dynIdx);
            end
            else if mKind = 3 then
            begin
              subCi := UFldRec_[fi] - REC_UCLASS_BASE;
              if (subCi >= 0) and (subCi < UClsCount) and (UClsRTTIOff[subCi] >= 0) then
              begin
                typeRef := UClsRTTIOff[subCi] - (mHdr + 12);
                AddDataRelFix(mHdr + 12, UClsRTTIOff[subCi]);
              end
            end
            else if mKind = 4 then
              { COM interface member: typeRef carries the interface id (its UCls
                index), the runtime key PXXIntfRelease dispatches on. }
              typeRef := UFldRec_[fi] - REC_UCLASS_BASE;
            PatchDataI32(mHdr + 12, typeRef);

            Inc(k);
          end;
        end;
        cCi := UClsParent[cCi];
      end;
      { KIND 8: a field whose record declares Initialize/Finalize. +0 offset,
        +4 kind, +8 element count (a fixed array's flat length, else 1), +12 a
        self-relative reference to a 24-byte side block {Initialize code
        pointer: 8, Finalize code pointer: 8, stride: 4, class depth: 4}.
        +8..+15 are NOT free in a member (arrCount and typeRef), so the two code
        pointers cannot live in the member itself; the side block is placed
        8-aligned after the descriptor because a code-pointer relocation must
        be (xtensa/riscv32 fault on a misaligned word load). Members are written
        derived class first, declaration order within a class, and a nested
        record flattened PRE-ORDER (MgmtEmitRec) -- which IS fpc 3.2.2's
        Finalize order; Initialize runs the classes the other way round, which
        the depth word lets the runtime do.
        Inert to every other walk: each is a `case kind of` with no else arm.
        feature-pascal-management-operators-on-a-class-field }
      mm := ClassMgmtFieldCount(ci);
      if mm > 0 then
      begin
        while (DataLen and 7) <> 0 do DataPutZeros(1);
        side := DataLen;
        DataPutZeros(mm * 24);
        RttiRoMark(side, DataLen);
        sIdx := 0;
        depth := 0;
        cCi := ci;
        while cCi >= 0 do
        begin
          base := UClsFBase[cCi];
          cnt := UClsFCount[cCi];
          for i := 0 to cnt - 1 do
          begin
            fi := base + i;
            subCi := FieldMgmtOpRec(fi);
            if subCi < 0 then Continue;
            if UFldIsArray[fi] then mm := UFldArrLen[fi] else mm := 1;
            if RecContainsManagementOp(subCi, 0) then
            begin
              for mp := 0 to mm - 1 do
                MgmtEmitRec(subCi, UFldOff_[fi] + mp * UClsSize_[subCi - REC_UCLASS_BASE],
                            depth, 1, hdr, side, k, sIdx);
            end
            else
              MgmtEmitMember(UFldOff_[fi], mm, subCi, depth, hdr, side, k, sIdx);
          end;
          Inc(depth);
          cCi := UClsParent[cCi];
        end;
      end;
      PatchDataI32(hdr + 8, k); { MemberCount }

      { backlink: [VMT-16] -> this descriptor }
      if UClsVMTOffset[ci] >= 16 then
        AddDataPtrFix(UClsVMTOffset[ci] - 16, hdr);
    end;
  end;

  for i := 0 to AnonDynArrayCount - 1 do
  begin
    hdr := AnonDynArrayOff[i];
    PatchDataI32(hdr + 0, 2); { Kind = 2 (DynArray) }

    depth := AnonDynArrayDepth[i];
    baseKind := ManagedElemKindLocked(AnonDynArrayBaseTk[i], AnonDynArrayBaseRec[i]);

    if depth > 1 then
      elSize := targetPtrSize
    else
    begin
      if (baseKind = 1) or (baseKind = 4) then
        elSize := targetPtrSize
      else if baseKind = 3 then
        elSize := UClsSize_[AnonDynArrayBaseRec[i] - REC_UCLASS_BASE]
      else
        elSize := AnonDynArrayElSize[i];
    end;
    PatchDataI32(hdr + 4, elSize);
    PatchDataI32(hdr + 8, depth);
    PatchDataI32(hdr + 12, baseKind);

    baseTypeRef := 0;
    if baseKind = 3 then
    begin
      subCi := AnonDynArrayBaseRec[i] - REC_UCLASS_BASE;
      if (subCi >= 0) and (subCi < UClsCount) and (UClsRTTIOff[subCi] >= 0) then
      begin
        baseTypeRef := UClsRTTIOff[subCi] - (hdr + 16);
        AddDataRelFix(hdr + 16, UClsRTTIOff[subCi]);
      end
    end
    else if (baseKind = 4) or (baseKind = 5) or (baseKind = 6) then
      { COM interface elements: the SAME word carries the interface id rather
        than a relative offset to a sub-descriptor — the discriminated slot a
        class layout descriptor's kind-4 member already uses (see mKind = 4
        above). builtinheap's walks read it back through baseRecDesc.

        KINDS 5 AND 6 RIDE THE SAME SLOT TOO, carrying the element STRIDE
        (ManagedElemRef, which is the compiler's own TypeSlotSize, so the
        runtime cannot disagree with the compiler about the layout).

        THIS ARM WAS `= 4` ALONE UNTIL 2026-09-01 AND THE REASON WAS NOT IN
        THIS FILE — it is worth keeping, because it is what makes this a pair
        rather than a one-line widening. x86-64 does not call PXXDynSetLen; it
        inlines SetLength, and both of those lowerings' retain chains had arms
        for depth>1, kind 1 and kind 4 and then an unguarded `else` assuming
        RECORD. Kinds 5 and 6 fell into that else and reached
        EmitManagedRecordRetain, which returns immediately for a non-UCls
        recId — so they were retained by nothing, while the release emitted
        right after (PXXDynArrayRelease) does have kind 5 and 6 arms.

        With baseTypeRef 0 BOTH halves declined and it was merely a leak
        (1500 trips: allocs=4274 frees=1424 live=2850 for Variant). Widening
        this arm alone woke the release half by itself and turned that leak
        into a DOUBLE FREE — test_promoint_array_cleanup segfaulted (9cb079528,
        reverted a584e8fef).

        Both retain arms now exist (ir_codegen.inc, kinds 5/6 -> a single
        runtime call each), so the pair is complete and this arm is correct.
        THE TWO HALVES REMAIN CORRECT ONLY TOGETHER: if you ever narrow those
        arms, narrow this back in the same commit.
        bug-a-x86-64-inline-setlength-never-retains-promo-or-variant-elements }
      baseTypeRef := ManagedElemRef(AnonDynArrayBaseTk[i], AnonDynArrayBaseRec[i]);
    PatchDataI32(hdr + 16, baseTypeRef);
  end;
end;

{ Compile-time structural dump (--dump-rtti). Proves names/kinds/offsets and
  resolved proc indices; runtime method *addresses* are validated in Phase 2. }
procedure DumpRTTITables;
var ci, i, base, cnt, pri, tk, mi, fIdx, procIdx, etid, vb: Integer;
    nm: AnsiString;
begin
  writeln('RTTI: registryOff=', RTTIRegistryOff, ' classes=', RTTIRegistryCount);
  for etid := 0 to EnumTypeCount - 1 do
  begin
    nm := TokSliceStr(EnumTypeNOff[etid], EnumTypeNLen[etid]);
    write('enum ', nm, ' count=', EnumTypeValCount[etid], ' rttiOff=', EnumTypeRTTIOff[etid]);
    vb := EnumTypeValBase[etid];
    for i := 0 to EnumTypeValCount[etid] - 1 do
      write(' ', TokSliceStr(EnumValNOff[vb + i], EnumValNLen[vb + i]));
    writeln;
  end;
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsRTTIOff[ci] < 0 then continue;
    nm := TokSliceStr(UClsNOff[ci], UClsNLen[ci]);
    writeln('class ', nm, ' rttiOff=', UClsRTTIOff[ci],
            ' size=', UClsSize_[ci], ' vmtOff=', UClsVMTOffset[ci]);
    base := UClsPBase[ci]; cnt := UClsPCount[ci];
    for i := 0 to cnt - 1 do
    begin
      pri := base + i;
      if UPropPub[pri] <> 1 then continue;
      nm := TokSliceStr(UPropNOff[pri], UPropNLen[pri]);
      tk := UPropTk[pri];
      write('  prop ', nm, ' tk=', tk);
      if UPropEnumId[pri] >= 0 then
        write(' enum=', TokSliceStr(EnumTypeNOff[UPropEnumId[pri]], EnumTypeNLen[UPropEnumId[pri]]));
      if UPropReadFLen[pri] > 0 then
      begin
        fIdx := FindUField(PropAccessorClass(ci, pri), TokSliceStr(UPropReadFOff[pri], UPropReadFLen[pri]));
        if fIdx >= 0 then write(' getField@', UFldOff_[fIdx]);
      end
      else if UPropReadMLen[pri] > 0 then
      begin
        mi := FindUMeth(PropAccessorClass(ci, pri), TokSliceStr(UPropReadMOff[pri], UPropReadMLen[pri]));
        if mi >= 0 then write(' getMethProc=', UMthProc_[mi]);
      end;
      if UPropWriteFLen[pri] > 0 then
      begin
        fIdx := FindUField(PropAccessorClass(ci, pri), TokSliceStr(UPropWriteFOff[pri], UPropWriteFLen[pri]));
        if fIdx >= 0 then write(' setField@', UFldOff_[fIdx]);
      end
      else if UPropWriteMLen[pri] > 0 then
      begin
        mi := FindUMeth(PropAccessorClass(ci, pri), TokSliceStr(UPropWriteMOff[pri], UPropWriteMLen[pri]));
        if mi >= 0 then write(' setMethProc=', UMthProc_[mi]);
      end;
      writeln;
    end;
    base := UClsMBase[ci]; cnt := UClsMCount[ci];
    for i := 0 to cnt - 1 do
    begin
      mi := base + i;
      if UMthPub[mi] <> 1 then continue;
      nm := TokSliceStr(UMthNOff[mi], UMthNLen[mi]);
      procIdx := UMthProc_[mi];
      writeln('  meth ', nm, ' proc=', procIdx);
    end;
  end;
end;
