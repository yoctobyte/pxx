{ SPDX-License-Identifier: Zlib }
unit TypInfo;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
interface

const
  { TFieldInfo.Flags bit0: the field is published (the streamer binds named
    children only into published fields; reflection reaches any field). }
  RTTI_FIELD_FLAG_PUBLISHED = 1;

  { TMethInfo.Flags bit1: the ParamKinds block carries ONE EXTRA WORD after the
    `Arity` name pointers, holding this method's PYSIG record address. Mirrors
    RTTI_METH_FLAG_HASSIG in compiler/defs.inc, which emits it. }
  RTTI_METH_FLAG_HASSIG = 2;

  { A PYSIG defaults slot that the compiler never filled. Deliberately NOT 0:
    0 is VT_EMPTY is None, so zero would make "unfilled" and a legitimate
    `x=None` indistinguishable. Mirrors PYSIG_DFLT_UNSET in compiler/defs.inc. }
  PYSIG_DFLT_UNSET = -1;

type
  { RTTI metadata name strings are emitted into the static blob as frozen,
    word-length-prefixed strings (rtti_emit.inc points NamePtr at Strs[].Offset).
    Under the managed-string default `string` is a refcounted handle, so a name
    pointer must be a FROZEN string pointer to read the inline [len][chars] blob
    correctly — `^string` would misread the length word as a managed handle and
    crash.

    THE CAP IS 256 AND THAT IS THE WHOLE POINT: it is not a length, it is a
    KIND SELECTOR. This type is never instantiated -- only `^TRttiStr` exists,
    so no slot is ever allocated and the number bounds nothing. What it does is
    name the WORD-prefixed kind. `string[N]` for N <= 255 is on course to bind
    to the byte-prefixed tyShortString (the FPC ABI layout), while N > 255 can
    only ever be tyFixedString, because a 1-byte length prefix cannot count past
    255. `string[255]` sat exactly on that boundary -- the one value where the
    re-type would reach this declaration and silently change what it reads.

    It would have changed it in the WORST WAY. The blob prefix is written
    little-endian (emit.inc: the length low dword, then an explicit zero high
    dword), so a byte-prefix reader takes byte 0 -- the LOW BYTE of the true
    length -- and is CORRECT for every name under 256 characters, while the
    chars it then reads at offset 1 are the prefix's own remaining zero bytes.
    Length right, name empty, no crash. Measured on the sibling shape at
    bug-p-a-pshortstring-deref-reads-chars-at-the-wrong-prefix-offset.

    Moving to 256 NOW, while both spellings are still tyFixedString, is a
    provable no-op and it takes lib/rtl out of the re-type commit entirely: the
    emitter and this reader no longer have to change together. Do not "tidy"
    this back to 255.
    feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
  TRttiStr = string[256];
  { NOT called PString: a program with `uses TypInfo` and `PString(@s)^` read
    its string through this internal layout.
    bug-p-uses-typinfo-replaces-pstring }
  PRttiStr = ^TRttiStr;
  { Managed-string pointer for live instance string FIELDS (Get/SetStrProp): a
    `string` property field holds a managed handle under the default model. }
  PAnsiStr = ^string;

  { TMethod itself is NOT redeclared here: the compiler mints System.TMethod
    unconditionally (RegisterBuiltinTMethod), exactly as FPC declares it in
    `system` and typinfo does not. A local copy would be a DIFFERENT record with
    an identical layout, and record parameters are matched NOMINALLY -- so a
    caller's `var m: TMethod` (the builtin) could not be passed to
    SetMethodProp/GetMethodProp declared against the copy, and the diagnostic
    printed the argument list and the only candidate as the same text
    (`(Pointer, Pointer, record)` against `SetMethodProp(Pointer, Pointer,
    record)`), which reads as the compiler refusing an exact match.
    The builtin is unpadded on every target -- two pointers, so 8 bytes on i386
    -- which is what the CPU32 note below says this record wants and what the
    blob records deliberately do not.
    feature-p-tmethod-record-for-method-pointers }
  PMethod = ^TMethod;

  { The RTTI blob (rtti_emit.inc) is emitted with uniform 8-byte field slots on
    every target (pointers and Int64 counts alike). To keep these reader records
    byte-compatible on 32-bit targets, a 4-byte stub follows each Pointer field
    under {$ifdef CPU32} so the pointer occupies a full 8-byte slot (the low 4
    bytes hold the 32-bit address, the stub is the zeroed high half). This is
    plain conditional compilation — no compiler/dialect change. TMethod is left
    unpadded: it is a runtime method-pointer value (8 bytes = 2 ptrs on i386),
    not a blob record. }
  TMethInfo = record
    NamePtr: PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    Code:    Pointer;
    {$ifdef CPU32} _pad_code: LongInt; {$endif}
    Arity:      Int64;    { param count, incl. Self at index 0 for a method }
    RetKind:    Int64;    { the COMPILER's kind tag for the return type -- a
                            `pxxTk*` constant, NOT Ord(TTypeKind); 0 = a
                            procedure. It selects the native-call trampoline's
                            return shape, so it carries pxx's finer numbering
                            on purpose. PxxKindToTypeKind() converts. }
    ParamKinds: Pointer;  { ^block of 2*Arity words: `Arity` Int64 `pxxTk*`
                            words (the COMPILER's numbering, not
                            Ord(TTypeKind) -- same reason as RetKind above),
                            THEN `Arity` param-NAME pointers. nil if
                            Arity is 0. Reading only the kinds is the original
                            contract and still correct; the names are what let a
                            reflected caller bind a KEYWORD argument by name. }
    {$ifdef CPU32} _pad_pk: LongInt; {$endif}
    Flags:      Int64;    { bit0 = published (RTTI_METH_FLAG_PUBLISHED)
                            bit1 = the ParamKinds block carries ONE EXTRA WORD
                            after the `Arity` name pointers, holding this
                            method's PYSIG record address -- ReqN/TotN and a
                            populated defaults array, which is what a by-name
                            caller needs to fill a parameter the call omitted.
                            (RTTI_METH_FLAG_HASSIG.) The block has no length
                            word, so this record and every stride consumer are
                            unchanged; a reader taking `Arity` kinds and `Arity`
                            names cannot see it.
                            bits 8..15 = a NilPy `*args` index PLUS ONE. }
  end;
  PMethInfo = ^TMethInfo;

  TFieldInfo = record
    NamePtr: PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    Offset:   Int64;      { byte offset of the field within the instance }
    TypeKind: Int64;      { the field's COMPILER kind tag -- a `pxxTk*`
                            constant, NOT Ord(TTypeKind) }
    RecId:    Int64;      { record/class id for aggregates, else REC_NONE }
    Flags:    Int64;      { bit0 = published (RTTI_FIELD_FLAG_PUBLISHED) }
  end;
  PFieldInfo = ^TFieldInfo;

  TClassRTTI = record
    NamePtr:      PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    ParentRTTI:   Pointer; { actually PClassRTTI }
    {$ifdef CPU32} _pad_parent: LongInt; {$endif}
    InstanceSize: Int64;
    VMTPtr:       Pointer;
    {$ifdef CPU32} _pad_vmt: LongInt; {$endif}
    PropCount:    Int64;
    PropsPtr:     Pointer; { actually PPropInfo }
    {$ifdef CPU32} _pad_props: LongInt; {$endif}
    MethCount:    Int64;
    MethsPtr:     PMethInfo;
    {$ifdef CPU32} _pad_meths: LongInt; {$endif}
    FieldCount:   Int64;
    FieldsPtr:    PFieldInfo;
    {$ifdef CPU32} _pad_fields: LongInt; {$endif}
  end;
  PClassRTTI = ^TClassRTTI;

  PPRttiStr = ^PRttiStr;   { indexable array of PRttiStr (enum value-name table) }

  { The enum value-name table is emitted in the blob with the same uniform
    8-byte slots as every other RTTI pointer (see rtti_emit.inc EmitEnumRTTI:
    `cnt * 8` reservation, `i * 8` fixups). Read it through an 8-byte-padded
    slot so the stride matches on 32-bit too — a plain `array of PRttiStr` would
    step the native 4-byte pointer size on i386 and read every other slot as the
    zeroed high half (nil). Mirrors the TClassRTTI/TPropInfo padding. }
  TEnumValSlot = record
    P: PRttiStr;
    {$ifdef CPU32} _pad: LongInt; {$endif}
  end;
  PEnumValArr = ^TEnumValSlot;

  { Enum type RTTI blob (see rtti_emit.inc EmitEnumRTTI):
      +0  NamePtr   -> enum type name
      +8  Count     : Int64
      +16 ValuesPtr -> array[Count] of PRttiStr (member names, by ordinal) }
  TEnumRTTI = record
    NamePtr:   PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    Count:     Int64;
    ValuesPtr: Pointer; { actually PStringArr }
    {$ifdef CPU32} _pad_values: LongInt; {$endif}
  end;
  PEnumRTTI = ^TEnumRTTI;

  { FPC's own TTypeKind, same declared order (rtl/inc/rttih.inc) -- no byte-layout
    parity is needed anywhere in this unit (see feature-pascal-corpus-generics'
    "NO DECISION NEEDED" recon note: nothing outside typinfo reads our RTTI bytes
    directly), but keeping the ORDINAL values faithful costs nothing and is the
    project default (FPC-faithful, lax only behind --strict-* flags) -- a vendor
    unit doing `array[TTypeKind] of X` or comparing a raw Ord() against a literal
    then just works unmodified. }
  TTypeKind = (tkUnknown, tkInteger, tkChar, tkEnumeration, tkFloat,
               tkSet, tkMethod, tkSString, tkLString, tkAString,
               tkWString, tkVariant, tkArray, tkRecord, tkInterface,
               tkClass, tkObject, tkWChar, tkBool, tkInt64, tkQWord,
               tkDynArray, tkInterfaceRaw, tkProcVar, tkUString, tkUChar,
               tkHelper, tkFile, tkClassRef, tkPointer);

  { FPC's `TTypeKinds`, the set GetPropList filters on. }
  TTypeKinds = set of TTypeKind;

const
  tkAny = [Low(TTypeKind)..High(TTypeKind)];
  tkMethods = [tkMethod];
  tkProperties = tkAny - tkMethods - [tkUnknown];
  tkString = tkSString;

type

  { The uniform "PTypeInfo" header TypeInfo(T) now yields for anything OTHER
    than an enum type (compiler/rtti_emit.inc EmitTypeInfoHeaders) — scalars,
    strings, classes, records, and (the case this rung of the OOP corpus
    actually needs) GENERIC PARAMETERS at specialization time, since pxx
    generics substitute the type parameter's token textually before this ever
    runs, so `TypeInfo(T)` inside a specialized body is just `TypeInfo(Integer)`
    etc by the time the parser sees it — no separate generic-param path needed.
    DataPtr is category-specific: a TTypeData (below) for the ordinals, floats,
    subranges, sets, string[N] and arrays; the existing TClassRTTI blob for a
    class (Kind=tkClass); the existing record LAYOUT descriptor for a record
    with managed fields, else nil (Kind=tkRecord); nil for a plain string,
    Variant, Pointer or procedural type, which have nothing to put in one.
    Enum TypeInfo() does NOT go through this header -- it still yields a bare
    PEnumRTTI, unchanged, so GetEnumName/GetEnumNameCount below keep working
    exactly as they did before this widening (fpjson's RTTI streaming gate). }
  TTypeInfoHdr = record
    Kind:    TTypeKind;  { a word of eight bytes }
    _pad_kind: LongInt;
    NamePtr: PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    DataPtr: Pointer;    { category-specific, see above; nil if none }
    {$ifdef CPU32} _pad_data: LongInt; {$endif}
    function Name: string;   { FPC: the type's name }
  end;
  PTypeInfo = ^TTypeInfoHdr;

  { FPC's TOrdType and TFloatType, same declared order (rtl/inc/rttih.inc), so
    `case GetTypeData(ti)^.OrdType of otSByte: ...` — the idiom Generics.Defaults
    selects a comparer with — compiles and means the same thing unmodified. }
  TOrdType   = (otSByte, otUByte, otSWord, otUWord,
                otSLong, otULong, otSQWord, otUQWord);
  TFloatType = (ftSingle, ftDouble, ftExtended, ftComp, ftCurr);

  { What DataPtr points at for every kind that has more to say than a name
    (compiler/rtti_emit.inc EmitTypeData; layout documented at TYPEDATA_SIZE in
    compiler/defs.inc). FPC's TTypeData is a VARIANT record keyed on TTypeKind;
    this one is a single fixed shape, and that is a deliberate choice we are free
    to make because real code reaches RTTI through THIS unit's declarations,
    which we supply — no byte-layout parity with FPC is owed. Only the VALUES
    are FPC's, and every one of them was diffed against an FPC 3.2.2 oracle.

    A kind with nothing to say for a field leaves it zero. Read the fields your
    Kind defines and ignore the rest — that is the whole contract, and it is why
    there is no variant part to get wrong.

    ONE deliberate value divergence, and it is the honest answer rather than the
    parity one: OrdType reports the width PXX ACTUALLY STORES THE VALUE IN. For
    all thirteen builtin ordinals that is also FPC's answer. It differs for a
    SUBRANGE, because pxx does not narrow a subrange's storage the way FPC does
    — `TSub = 1..10` is 4 bytes here and 1 byte there, so OrdType is otSLong
    where FPC says otSByte, while MinValue/MaxValue still carry the declared
    bounds 1..10 and match FPC exactly. A comparer picked from OrdType reads
    that many bytes, so FPC's narrower answer would make it read one byte of a
    four-byte value: parity would be the bug here. }
  TTypeData = record
    function PropCount: Integer;   { of a class: its published properties, the inherited too }
    { of a class: the class, its ancestor's type info, and its unit's name }
    function ClassType: TClass;
    function ParentInfo: PTypeInfo;
    function UnitName: string;
    function MaxLength: Integer;   { of a string[N] }
    { tkInteger/tkInt64/tkQWord/tkChar/tkWChar/tkBool: the value's width.
      tkSet: the ELEMENT's width. Everything else: otSByte (0), meaning
      "not applicable" — check Kind before you believe this field. }
    OrdType:   TOrdType;
    _pad_ord:  LongInt;   { the blob's slots are a uniform 8 bytes on every target }
    { tkFloat: which float. ftSingle (0) otherwise, so check Kind first. It gets
      its OWN slot rather than sharing OrdType's, because a fixed-shape record
      has no variant part through which one slot could carry both names, and
      `td^.FloatType` is how the calling code already spells it. }
    FloatType: TFloatType;
    _pad_flt:  LongInt;
    { A VARIANT PART CARRYING FPC'S OWN FIELD SPELLINGS AT THE SAME OFFSETS.
      Both arms describe identical storage — nothing is keyed on a tag and no
      byte moves — so this is NOT the kind-keyed variance the comment above
      declines. It exists because vendored FPC code writes `td^.elSize` and
      `td^.MinInt64Value` where this unit had grown `ElemSize` and `MinValue`,
      and a facade whose field NAMES differ from FPC's is not a facade: the
      consumer would need editing, which is the one thing this design promised
      to avoid. Measured requirement, not anticipated — Generics.Defaults reaches
      exactly five TTypeData fields at nine sites (`OrdType`, `FloatType`,
      `elSize`, `MinInt64Value`, `MaxInt64Value`), and three of those five were
      unspellable here before this arm existed.

      Arm 0 is this unit's own vocabulary and what the code below reads; arm 1 is
      FPC's. Add to BOTH when you add a field, or the record's arms drift apart
      and the second one silently addresses the wrong bytes. }
    case Integer of
    0: (
      { The ordinal range. tkSet: the ELEMENT's range. tkSString: 0..N, i.e.
        MaxValue is FPC's MaxLength. A QWord's 2^64-1 does not fit a signed slot,
        so for otUQWord these are BIT PATTERNS — read QWord(td^.MaxValue). FPC has
        the same problem one size down and answers -1 for LongWord's MaxValue;
        ours is honest at 32 bits and only casts at 64. }
      MinValue:  Int64;
      MaxValue:  Int64;
      { The element/component type of a set or an array: Ord(TTypeKind), 0 = none. }
      ElemKind:  Int64;
      { The element type's OWN RTTI blob — PEnumRTTI for an enum element,
        PClassRTTI for a class one — or nil. Same idiom as TPropInfo.TypeRef, and
        deliberately not a nested PTypeInfo: a nested header would mean the
        compiler emitting type info for types the program never named. }
      ElemRef:   Pointer;
      {$ifdef CPU32} _pad_elemref: LongInt; {$endif}
      ElemSize:  Int64;     { bytes per element (arrays, sets); 0 for a scalar }
      ElemCount: Int64;     { tkArray: total element count, all dimensions flattened }
      DimCount:  Int64;     { tkArray: dimension count. tkDynArray: nesting depth }
      { tkArray: -> DimCount TTypeDataDim records, one per dimension. nil for a
        dynamic array, whose bounds belong to the value and not to the type. }
      DimsPtr:   Pointer;
      {$ifdef CPU32} _pad_dims: LongInt; {$endif}
    );
    1: (
      { FPC's spellings of the same bytes. MinInt64Value/MaxInt64Value are FPC's
        names for the tkInt64/tkQWord arm of ITS variant record; ours is one
        Int64 pair for every ordinal, so these two are always readable and are
        the same values MinValue/MaxValue give. }
      MinInt64Value: Int64;
      MaxInt64Value: Int64;
      _fpc_elemkind: Int64;
      _fpc_elemref:  Pointer;
      {$ifdef CPU32} _fpc_pad_elemref: LongInt; {$endif}
      elSize:        Int64;
      _fpc_elemcount: Int64;
      _fpc_dimcount:  Int64;
      _fpc_dimsptr:   Pointer;
      {$ifdef CPU32} _fpc_pad_dims: LongInt; {$endif}
    );
  end;
  PTypeData = ^TTypeData;

  TTypeDataDim = record
    Lo: Int64;
    Hi: Int64;
  end;
  PTypeDataDim = ^TTypeDataDim;
  TTypeDataDims = array[0..5] of TTypeDataDim;   { MAX_ARR_DIMS }
  PTypeDataDims = ^TTypeDataDims;

  TPropInfo = record
    NamePtr: PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    Kind:    Int64;      { 0=int, 1=string, 2=class, 3=enum, 4=set, 5=method }
    TypeRef: Pointer;    { pointer to EnumRTTI or ClassRTTI or nil }
    {$ifdef CPU32} _pad_typeref: LongInt; {$endif}
    GetKind: Int64;      { 0=field, 1=method }
    GetRef:  Int64;      { field offset or method code ptr }
    SetKind: Int64;      { 0=field, 1=method }
    SetRef:  Int64;      { field offset or method code ptr }
    OrdType: Int64;      { the property's COMPILER kind tag -- a `pxxTk*`
                           constant, NOT Ord(TTypeKind) and NOT a TOrdType
                           despite the name. GetOrdProp/SetOrdProp read the
                           ordinal's WIDTH and SIGN out of it (TypeKindSize /
                           TypeKindSigned), which is why it cannot be FPC's
                           coarser numbering: tkInteger spans 1, 2 and 4 bytes. }
    {$ifdef PXX_PROPINFO_PROPTYPE}
    PropType: PTypeInfo; { TypeInfo() of the property's type }
    {$ifdef CPU32} _pad_proptype: LongInt; {$endif}
    {$endif}
    {$ifdef PXX_PROPINFO_STORED}
    StoredProc: Pointer; { `stored`: a field offset, a method or 0/1; see PropProcs }
    {$ifdef CPU32} _pad_stored: LongInt; {$endif}
    Index:   LongInt;    { of `index N` }
    Default: LongInt;    { of `default N`; Low(LongInt) for none }
    PropProcs: Byte;     { as in FPC: bits 0-1 getter, 2-3 setter, 4-5 StoredProc, 6 has an index }
    _pad_procs: array[0..6] of Byte;
    {$endif}
    function GetName: string;
    property Name: string read GetName;
  end;
  PPropInfo = ^TPropInfo;

const
  { the two-bit parts of TPropInfo.PropProcs }
  ptField   = 0;
  ptStatic  = 1;
  ptVirtual = 2;
  ptConst   = 3;

type
  TRTTIEntry = record
    NamePtr: PRttiStr;
    {$ifdef CPU32} _pad_name: LongInt; {$endif}
    RTTIPtr: PClassRTTI;
    {$ifdef CPU32} _pad_rtti: LongInt; {$endif}
  end;
  PRTTIEntry = ^TRTTIEntry;

  TRegistry = record
    Count: Int64;
    Dummy: TRTTIEntry;
  end;
  PRegistry = ^TRegistry;

  TPropList = array[0..511] of PPropInfo;
  PPropList = ^TPropList;
  PPPropInfo = ^PPropInfo;

  PSingle = ^Single;
  PDouble = ^Double;
  PInt8   = ^ShortInt;
  PUInt8  = ^Byte;
  PInt16  = ^SmallInt;
  PUInt16 = ^Word;
  PInt32  = ^Integer;
  PInt64  = ^Int64;
  PPointer = ^Pointer;

const
  { ---- The COMPILER's OWN type-kind numbering, which is what the RTTI BLOB
    carries, and which is NOT the TTypeKind declared above ----

    Two numberings meet in this unit and they are not the same one:

      * `TTypeKind` (above) is FPC's public enum, in FPC's order. It is the
        numbering of the FACADE — `TypeInfo(T)^.Kind` and everything reached
        through `GetTypeData`. FPC-written code comparing against `tkInt64` or
        indexing `array[TTypeKind] of X` is talking about this one.

      * `pxxTk*` below is `compiler/defs.inc`'s `TTypeKind`, the compiler's
        private tag. It is what `TMethInfo.RetKind`, `TMethInfo.ParamKinds`,
        `TFieldInfo.TypeKind` and `TPropInfo.OrdType` actually contain.

    They OVERLAP with different meanings — 1, 2, 11, 15, 18 and 19 are all
    valid in both and mean different things in each — so `mi^.RetKind =
    Ord(tkInt64)` is not merely wrong, it is quietly wrong. Compare against a
    `pxxTk*` constant, or convert with `PxxKindToTypeKind` below.

    Why the blob does not simply carry FPC's numbering (decided twice, see
    devdocs/progress/decided/decide-rtti-kind-numbering.md): these four fields
    are not type-identity, they are ABI SELECTION. `RetKind`/`ParamKinds` pick
    the native-call trampoline's calling shape, and `OrdType` decides how many
    bytes `SetOrdProp` STORES. FPC's kind space is deliberately coarser — it
    keeps width in `TOrdType` and float precision in `TFloatType`, so `tkFloat`
    cannot separate Single from Double and `tkInteger` cannot separate Byte from
    LongInt. Numbering these fields FPC's way would erase exactly the
    distinctions they exist to make. }
  pxxTkUnknown      = 0;
  pxxTkInteger      = 1;    { Integer — 4-byte signed, the bootstrap ordinal }
  pxxTkBoolean      = 2;
  pxxTkChar         = 3;
  pxxTkString       = 4;    { legacy alias, see defs.inc }
  pxxTkRecord       = 5;    { also how a COM interface is spelled }
  pxxTkClass        = 6;
  pxxTkInt8         = 7;
  pxxTkUInt8        = 8;
  pxxTkInt16        = 9;
  pxxTkUInt16       = 10;
  pxxTkInt32        = 11;
  pxxTkUInt32       = 12;
  pxxTkInt64        = 13;
  pxxTkUInt64       = 14;
  pxxTkNativeInt    = 15;
  pxxTkNativeUInt   = 16;
  pxxTkPointer      = 17;
  pxxTkSingle       = 18;
  pxxTkDouble       = 19;
  pxxTkCurrency     = 34;
  pxxTkExtended     = 20;
  pxxTkSet          = 21;
  pxxTkVariant      = 22;
  pxxTkAnsiString   = 23;
  pxxTkAuto         = 24;
  pxxTkShortString  = 25;
  pxxTkFixedString  = 26;

function GetClass(const name: string): PClassRTTI;
function GetClassName(cls: PClassRTTI): string;
function CreateInstance(cls: PClassRTTI): Pointer;
{ the TClass forms first: a bare class name goes to the first that fits }
function GetPropList(cls: TClass; out list: PPropList): Integer; overload;
function GetPropInfo(cls: TClass; const name: string): PPropInfo; overload;
function IsPublishedProp(cls: TClass; const name: string): Boolean; overload;
function PropType(cls: TClass; const name: string): TTypeKind; overload;
function GetPropInfo(cls: PClassRTTI; const name: string): PPropInfo; overload;
{ into the caller's own TPropList; not FPC's, whose GetPropList allocates }
function GetClassPropList(cls: PClassRTTI; list: PPropList): Integer; overload;
function GetOrdProp(instance: Pointer; p: PPropInfo): Int64; overload;
procedure SetOrdProp(instance: Pointer; p: PPropInfo; v: Int64); overload;
function GetStrProp(instance: Pointer; p: PPropInfo): string; overload;
procedure SetStrProp(instance: Pointer; p: PPropInfo; const v: string); overload;
function GetMethodProp(instance: Pointer; p: PPropInfo): TMethod; overload;
procedure SetMethodProp(instance: Pointer; p: PPropInfo; const v: TMethod); overload;
function GetMethodAddr(cls: PClassRTTI; const name: string): Pointer;
function SetFieldByName(instance: Pointer; cls: PClassRTTI; const name: string; value: Pointer): Boolean;
{ Field reflection over ANY field (published or not). GetFieldInfoByName walks
  the class hierarchy for the descriptor; GetInstanceRTTI recovers a live
  object's class RTTI from the VMT backlink ([[instance] - 8]); GetFieldPtr
  returns the field's address inside `instance` (nil if absent) and, via `kind`,
  its `pxxTk*` kind tag (the compiler's numbering -- see the pxxTk block).
  Foundation for the exec()/getattr host bridge. }
function GetFieldInfoByName(cls: PClassRTTI; const name: string): PFieldInfo;
function GetInstanceRTTI(instance: Pointer): PClassRTTI;
function GetFieldPtr(instance: Pointer; cls: PClassRTTI; const name: string; var kind: Int64): Pointer;
{ Full method descriptor by name (any method, walks the hierarchy) — Code +
  Arity + RetKind + ParamKinds, what the generic native-call trampoline needs.
  RetKind and the ParamKinds words are `pxxTk*` tags, not Ord(TTypeKind): the
  trampoline picks a CALLING SHAPE from them, which needs pxx's finer
  numbering. See the pxxTk constant block. }
function GetMethInfoByName(cls: PClassRTTI; const name: string): PMethInfo;
function GetEnumValue(et: PEnumRTTI; const name: string): Integer;
procedure SetSetProp(instance: Pointer; p: PPropInfo; ordinal: Integer);

{ Bridge the two numberings this unit carries: take a `pxxTk*` value out of the
  RTTI blob (`RetKind`, a `ParamKinds` word, `TFieldInfo.TypeKind`,
  `TPropInfo.OrdType`) and return the matching `Ord(TTypeKind)` — FPC's public
  numbering, the same one `TypeInfo(T)^.Kind` speaks. So the comparison the blob
  invites but does not satisfy,

      if mi^.RetKind = Ord(tkInt64) then          { WRONG: 13 vs 19 }

  is spelled either of these instead:

      if mi^.RetKind = pxxTkInt64 then                       { exact }
      if PxxKindToTypeKind(mi^.RetKind) = Ord(tkInt64) then  { FPC-shaped }

  MANY-TO-ONE, on purpose and irreversibly: Single/Double/Extended all answer
  tkFloat, and the six sub-word integer kinds all answer tkInteger, because that
  is what FPC's enum says. Use it to ASK WHAT FAMILY a kind is in; never to
  re-derive a width or a calling shape — go back to the `pxxTk*` value for that.
  Unmapped kinds answer tkUnknown (0), which is also what a procedure's RetKind
  reads as, so test `RetKind = 0` BEFORE converting if that distinction matters.

  This table is the read-side twin of `PxxTkToFPCKind` in
  `compiler/rtti_emit.inc`; the two are deliberately separate copies because one
  lives in the compiler binary and one in every compiled program, with no source
  they can share. Change either and change both. }
function PxxKindToTypeKind(tk: Int64): Int64;

{ ---- The FPC TypInfo enum surface, over the same blob ----
  `TypeInfo(TEnum)` is a compiler intrinsic yielding the enum's RTTI blob address -- which
  IS a PEnumRTTI. These are the names FPC code calls (fpjson prints its JSON type names with
  GetEnumName), spelled with FPC's PTypeInfo parameter so those sources compile unchanged. }
function GetEnumName(TypeInfo: PEnumRTTI; Value: Integer): string;
function GetEnumNameCount(TypeInfo: PEnumRTTI): Integer;

{ The TTypeData behind a PTypeInfo, spelled the way FPC code spells it —
  `GetTypeData(TypeInfo(T))^.OrdType`. In FPC this has to skip a variable-length
  inline name (`pointer(ti)+2+Length(ti^.Name)`); our header stores the payload
  behind a pointer instead, so it is one load. nil when the kind has no
  descriptor — check it, because a plain string or a Variant genuinely has none. }
function GetTypeData(TypeInfo: PTypeInfo): PTypeData;

{ ---------------------------------------------------------------------------
  THE FPC `typinfo` FACADE

  Everything above is the reader for OUR blob. Everything below is the API real
  FPC code calls, expressed over it — the point of [[feature-typinfo-facade-unit]]:
  consumers do not read RTTI bytes, they call these names, and since we supply
  the unit we owe FPC's SHAPES, not FPC's byte layout.

  ONE OMISSION, NAMED RATHER THAN FAKED. FPC's `FindPropInfo` is `GetPropInfo`
  that raises `EPropertyError` instead of returning nil. It is absent here
  because raising needs an `Exception` class, `Exception` needs a `uses`, and
  this unit deliberately has none — `streams`, `classes_lite`, `lfm` and all of
  `lib/pcl` sit on top of it, so a dependency here is a dependency for the whole
  stack. Test `GetPropInfo(...) = nil`; that is the same information without the
  cost. If a corpus target actually calls FindPropInfo, revisit the dependency
  then, deliberately.
  --------------------------------------------------------------------------- }

{ The property's kind in FPC's vocabulary. Reads `Kind` first for the categories
  the blob tags directly (class/enum/set/method) and falls back to translating
  `OrdType`, because the blob's coarse `Kind` says 0 for an integer, a float, a
  string and a boolean alike — it is `OrdType` that separates them. }
function PropType(p: PPropInfo): TTypeKind; overload;
function PropType(cls: PClassRTTI; const name: string): TTypeKind; overload;

{ FPC's PropIsType: does the named property have this kind? False when there is
  no such property, which is why it is not spelled `PropType(...) = kind` at
  every call site (that answers tkUnknown = kind for a missing name). }
function PropIsType(cls: PClassRTTI; const name: string; kind: TTypeKind): Boolean; overload;

{ Is there a published property of this name on the class or an ancestor? }
function IsPublishedProp(cls: PClassRTTI; const name: string): Boolean; overload;

{ What the property's `stored` clause says; True without one. }
function IsStoredProp(instance: Pointer; p: PPropInfo): Boolean; overload;

{ GetPropList filtered by kind — FPC's three-argument form. The unfiltered
  two-argument one above stays exactly as it was. }
function GetClassPropList(cls: PClassRTTI; kinds: TTypeKinds; list: PPropList): Integer; overload;

{ The typed accessors. Each one dispatches through a field or a getter/setter
  METHOD depending on GetKind/SetKind, exactly as GetOrdProp does — a property
  written `read GetFoo` is not a special case, it is the other half of the
  ordinary case. }
function GetInt64Prop(instance: Pointer; p: PPropInfo): Int64; overload;
procedure SetInt64Prop(instance: Pointer; p: PPropInfo; v: Int64); overload;

{ Float properties. Single and Double are distinguished by OrdType, since a
  float read at the wrong width is garbage rather than an approximation.
  Extended is read as Double: pxx's Extended IS a Double, so this is the honest
  answer and not a narrowing. }
function GetFloatProp(instance: Pointer; p: PPropInfo): Double; overload;
procedure SetFloatProp(instance: Pointer; p: PPropInfo; v: Double); overload;

{ Object-valued properties. Returns an untyped Pointer rather than TObject so
  this unit keeps its empty `uses`; cast at the call site. }
function GetObjectProp(instance: Pointer; p: PPropInfo): TObject; overload;
procedure SetObjectProp(instance: Pointer; p: PPropInfo; v: Pointer); overload;

{ Enum properties by NAME, which is what a streamer reads and writes.
  GetEnumProp answers '' for a value with no name in the type (an out-of-range
  ordinal), and SetEnumProp leaves the property untouched for a name the type
  does not have — neither invents an ordinal. }
function GetEnumProp(instance: Pointer; p: PPropInfo): string; overload;
procedure SetEnumProp(instance: Pointer; p: PPropInfo; const v: string); overload;

{ INSTANCE-TAKING OVERLOADS. FPC code writes `GetPropInfo(AnObject, 'Caption')`,
  not `GetPropInfo(GetInstanceRTTI(...), 'Caption')`, and a facade that forces
  the second spelling is not one. Only the LOOKUP functions need these: the
  accessors declare `instance: Pointer` and an object converts to it implicitly,
  so `GetOrdProp(obj, p)` — FPC's own spelling — already compiles unchanged
  (measured 2026-08-28). The class each resolves through is the RUNTIME one, so
  a property introduced by a descendant is found.

  THESE ARE REACHABLE NOW. Until 2026-09-05 this note said the opposite, in
  capitals: [[bug-p-a-class-instance-converts-implicitly-to-any-typed-pointer]]
  made the `PClassRTTI` arm a viable and PREFERRED candidate for an object
  argument, so `GetPropInfo(obj, 'Num')` bound to the pointer arm, read the
  object as an RTTI blob, and segfaulted. That ticket is `done`; its fix is the
  pointee narrowing in `MatchParamCompatible`. Re-measured 2026-09-05 against a
  published `Name`/`Count`, under BOTH `compiler/pascal26` at HEAD and the
  PINNED stable, which is the one that matters for a Track B consumer: the
  instance spelling binds, `GetOrdProp` answers 42 and `GetStrProp` answers
  'zaphod'. No workaround spelling is needed any more, and the direction to use
  `GetPropInfo(GetInstanceRTTI(Pointer(obj)), name)` is withdrawn — it still
  works and is no longer required. `test/lib_typinfo_props.pas` used it under a
  note pointing here; that note now points at this paragraph.

  The correction is kept rather than deleted because the warning was true when
  written and a reader who remembers it needs to see it retracted, not vanish. }
function GetPropInfo(instance: TObject; const name: string): PPropInfo; overload;
{ FPC's two-argument forms allocate the list; the caller frees it. Ancestors'
  properties first, as in FPC. }
function GetPropList(instance: TObject; out list: PPropList): Integer; overload;
function GetPropList(TypeInfo: PTypeInfo; out list: PPropList): Integer; overload;
function GetPropList(TypeInfo: PTypeInfo; kinds: TTypeKinds; list: PPropList; Sorted: Boolean = True): Integer; overload;
procedure GetPropInfos(TypeInfo: PTypeInfo; list: PPropList);
function GetPropInfo(TypeInfo: PTypeInfo; const name: string): PPropInfo; overload;
{ TypeInfo(T) is a plain Pointer, which every typed form above takes }
function GetPropInfo(TypeInfo: Pointer; const name: string): PPropInfo; overload;
function GetPropList(instance: TObject; kinds: TTypeKinds; list: PPropList): Integer; overload;
function PropType(instance: TObject; const name: string): TTypeKind; overload;
function IsPublishedProp(instance: TObject; const name: string): Boolean; overload;
function PropIsType(instance: TObject; const name: string; kind: TTypeKind): Boolean; overload;

{ Set properties as FPC renders them, INCLUDING the default: measured against
  FPC 3.2.2, `GetSetProp` returns 'clRed,clBlue' with NO brackets, and only
  `brackets=True` gives '[clRed,clBlue]'. An empty set is therefore '' by
  default and '[]' with brackets. That default is easy to get wrong in the
  memorable direction — the bracketed form is what an .lfm shows — so it is
  stated here rather than left to a reader's recollection.

  Only members the element enum names are scanned: a bit set past the enum's
  range is not reported, and could not be spelled back in either.

  CANNOT-ANSWER CASES answer '' — a nil TypeRef (a set whose element type has no
  enum RTTI) and a set-valued GETTER METHOD, which would return the set by value
  and is not a shape this unit can call through. Under the default brackets=False
  that is indistinguishable from a legitimately empty set; pass brackets=True
  when the difference matters, where '' and '[]' separate cleanly. }
function GetSetProp(instance: Pointer; p: PPropInfo; brackets: Boolean = False): string; overload;
procedure SetSetProp(instance: Pointer; p: PPropInfo; const v: string); overload;

{ The same rendering and parsing, decoupled from an instance: `value` is the set
  as a bitmask, which is how a set of up to 32 members is held in an ordinal.
  StringToSet ignores names the element enum does not have rather than failing —
  FPC's behaviour, and the one that lets a newer file load into an older type. }
function SetToString(TypeInfo: PTypeInfo; Value: Integer; Brackets: Boolean = False): string; overload;
function StringToSet(TypeInfo: PTypeInfo; const Value: string): Integer; overload;
function SetToString(p: PPropInfo; value: Integer; brackets: Boolean = False): string; overload;
function StringToSet(p: PPropInfo; const v: string): Integer; overload;

{ Decode the COMPILER's type-kind numbering (`pxxTk*`) into an ordinal's WIDTH
  and SIGN -- the pair the doc comment at the top of this interface already
  points callers at. They were declared in the implementation section, so that
  comment described a surface the unit did not actually export; it worked only
  through the visibility leak
  (bug-p-a-units-implementation-section-is-visible-to-its-importers). }
function TypeKindSize(tk: Int64): Integer;
function TypeKindSigned(tk: Int64): Boolean;

{ THE FPC BY-NAME SPELLING. Every arm above takes a `PPropInfo` the caller had
  to look up; FPC's typinfo also exposes each one taking the PROPERTY NAME, and
  that is the spelling vendored FPC consumers actually write -- dwsRTTIExposer,
  Lazarus' LCL, and anything reading a form file. Absent until 2026-09-05, so
  `GetStrProp(obj, 'Name')` had no viable by-name candidate and fell to
  `(instance: Pointer; p: PPropInfo)` with a STRING LITERAL in the PPropInfo
  slot, which the compiler accepted and then dereferenced: a segfault, not a
  diagnostic. HEAD refuses that call outright since
  bug-p-a-string-literal-binds-to-any-typed-pointer-parameter-and-segfaults,
  and these arms are what makes the refused spelling work instead of merely
  stopping. Both halves are needed: the compiler fix alone converts a crash into
  a compile error, which is better and is still a wall.

  A NAME THAT NAMES NO PUBLISHED PROPERTY IS NOT AN ERROR HERE -- it reads as
  nil, and every accessor already answers its zero for a nil PPropInfo (0, '',
  nil, an empty TMethod). FPC raises EPropertyError instead. That divergence is
  deliberate: this unit does not `uses sysutils` (see TiCompareText above, and
  the Exception-collision it exists to avoid), so it has no exception class to
  raise, and answering the zero keeps a misspelled name a visible wrong VALUE
  rather than an unhandled trap in a scripting host. Call IsPublishedProp first
  where the distinction matters. }
function GetOrdProp(instance: TObject; const name: string): Int64; overload;
procedure SetOrdProp(instance: TObject; const name: string; v: Int64); overload;
function GetInt64Prop(instance: TObject; const name: string): Int64; overload;
procedure SetInt64Prop(instance: TObject; const name: string; v: Int64); overload;
function GetStrProp(instance: TObject; const name: string): string; overload;
procedure SetStrProp(instance: TObject; const name: string; const v: string); overload;
{ a WideString is a string here }
function GetWideStrProp(instance: TObject; p: PPropInfo): WideString; overload;
function GetWideStrProp(instance: TObject; const name: string): WideString; overload;
procedure SetWideStrProp(instance: TObject; p: PPropInfo; const v: WideString); overload;
procedure SetWideStrProp(instance: TObject; const name: string; const v: WideString); overload;
function GetUnicodeStrProp(instance: TObject; p: PPropInfo): UnicodeString; overload;
function GetUnicodeStrProp(instance: TObject; const name: string): UnicodeString; overload;
procedure SetUnicodeStrProp(instance: TObject; p: PPropInfo; const v: UnicodeString); overload;
procedure SetUnicodeStrProp(instance: TObject; const name: string; const v: UnicodeString); overload;
function GetFloatProp(instance: TObject; const name: string): Double; overload;
procedure SetFloatProp(instance: TObject; const name: string; v: Double); overload;
function GetObjectProp(instance: TObject; const name: string): TObject; overload;
procedure SetObjectProp(instance: TObject; const name: string; v: TObject); overload;
function GetEnumProp(instance: TObject; const name: string): string; overload;
procedure SetEnumProp(instance: TObject; const name: string; const v: string); overload;
function GetSetProp(instance: TObject; const name: string; brackets: Boolean = False): string; overload;
procedure SetSetProp(instance: TObject; const name: string; const v: string); overload;
function GetMethodProp(instance: TObject; const name: string): TMethod; overload;
procedure SetMethodProp(instance: TObject; const name: string; const v: TMethod); overload;
function IsStoredProp(instance: TObject; const name: string): Boolean; overload;

{ A property's value as a Variant, and back. Enumerations and sets read as their
  names unless PreferStrings is False; a string is accepted for both on writing.
  A missing property reads as Unassigned and is not written (fpc raises
  EPropertyError; see the note above). }
function GetVariantProp(instance: TObject; p: PPropInfo): Variant; overload;
function GetVariantProp(instance: TObject; const name: string): Variant; overload;
procedure SetVariantProp(instance: TObject; p: PPropInfo; const v: Variant); overload;
procedure SetVariantProp(instance: TObject; const name: string; const v: Variant); overload;
function GetPropValue(instance: TObject; p: PPropInfo; PreferStrings: Boolean = True): Variant; overload;
function GetPropValue(instance: TObject; const name: string; PreferStrings: Boolean = True): Variant; overload;
procedure SetPropValue(instance: TObject; p: PPropInfo; const v: Variant); overload;
procedure SetPropValue(instance: TObject; const name: string; const v: Variant); overload;

implementation

{ CompareText inlined (was `uses sysutils`) so a program can use typinfo
  ALONGSIDE a unit that defines its OWN `Exception` class (e.g. pylib's Python
  hierarchy). sysutils and pylib both declare `Exception`, and pulling both into
  scope makes the compiler resolve inherited constructors (EConvertError.CreateFmt)
  against the wrong one — see feature-lib-pyexec / the same-named-class collision
  Track A ticket. typinfo needed sysutils for this ONE case-insensitive compare
  in GetEnumValue; nothing else. }
function TPropInfo.GetName: string;
begin
  Result := NamePtr^;
end;

function TiCompareText(const a, b: string): Integer;
var i, n: Integer; ca, cb: Char;
begin
  n := Length(a);
  if Length(b) < n then n := Length(b);
  for i := 1 to n do
  begin
    ca := a[i]; cb := b[i];
    if (ca >= 'a') and (ca <= 'z') then ca := Chr(Ord(ca) - 32);
    if (cb >= 'a') and (cb <= 'z') then cb := Chr(Ord(cb) - 32);
    if ca <> cb then
    begin
      if ca < cb then TiCompareText := -1 else TiCompareText := 1;
      Exit;
    end;
  end;
  if Length(a) < Length(b) then TiCompareText := -1
  else if Length(a) > Length(b) then TiCompareText := 1
  else TiCompareText := 0;
end;

function PxxKindToTypeKind(tk: Int64): Int64;
begin
  if (tk = pxxTkInteger) or (tk = pxxTkInt8) or (tk = pxxTkUInt8) or
     (tk = pxxTkInt16) or (tk = pxxTkUInt16) or (tk = pxxTkInt32) or
     (tk = pxxTkUInt32) or (tk = pxxTkNativeInt) or (tk = pxxTkNativeUInt) then
    PxxKindToTypeKind := Ord(tkInteger)
  else if tk = pxxTkChar then PxxKindToTypeKind := Ord(tkChar)
  else if (tk = pxxTkSingle) or (tk = pxxTkDouble) or (tk = pxxTkExtended) or (tk = pxxTkCurrency) then
    PxxKindToTypeKind := Ord(tkFloat)
  else if tk = pxxTkSet then PxxKindToTypeKind := Ord(tkSet)
  else if (tk = pxxTkShortString) or (tk = pxxTkFixedString) or
          (tk = pxxTkString) then PxxKindToTypeKind := Ord(tkSString)
  else if tk = pxxTkAnsiString then PxxKindToTypeKind := Ord(tkAString)
  else if tk = pxxTkVariant then PxxKindToTypeKind := Ord(tkVariant)
  else if tk = pxxTkRecord then PxxKindToTypeKind := Ord(tkRecord)
  else if tk = pxxTkClass then PxxKindToTypeKind := Ord(tkClass)
  else if tk = pxxTkBoolean then PxxKindToTypeKind := Ord(tkBool)
  else if tk = pxxTkInt64 then PxxKindToTypeKind := Ord(tkInt64)
  else if tk = pxxTkUInt64 then PxxKindToTypeKind := Ord(tkQWord)
  else if tk = pxxTkPointer then PxxKindToTypeKind := Ord(tkPointer)
  else PxxKindToTypeKind := Ord(tkUnknown);
end;

{ TypeKindSize and TypeKindSigned decode the COMPILER's numbering (`pxxTk*`),
  not `TTypeKind`, and that is deliberate rather than an oversight: their whole
  job is to answer a WIDTH and a SIGN, and only the compiler's numbering carries
  those — FPC's `tkInteger` covers ShortInt through LongWord at once. Their
  callers are GetOrdProp/SetOrdProp over `TPropInfo.OrdType`, which is a
  `pxxTk*` value, and SetOrdProp uses the width to choose the STORE size, so
  getting this wrong corrupts the fields next door. Do not "fix" these to
  TTypeKind; see devdocs/progress/decided/decide-rtti-kind-numbering.md. }
function TypeKindSize(tk: Int64): Integer;
begin
  if (tk = 2) or (tk = 3) or (tk = 7) or (tk = 8) then TypeKindSize := 1
  else if (tk = 9) or (tk = 10) then TypeKindSize := 2
  else if (tk = 1) or (tk = 11) or (tk = 12) then TypeKindSize := 4
  else TypeKindSize := 8;
end;

function TypeKindSigned(tk: Int64): Boolean;
begin
  if (tk = 7) or (tk = 9) or (tk = 1) or (tk = 11) or (tk = 13) or (tk = 15) then
    TypeKindSigned := True
  else
    TypeKindSigned := False;
end;

function GetClass(const name: string): PClassRTTI;
var
  reg: PRegistry;
  entries: PRTTIEntry;
  i: Integer;
begin
  GetClass := nil;
  reg := __rttireg();
  if reg = nil then Exit;
  entries := @reg^.Dummy;
  for i := 0 to Integer(reg^.Count) - 1 do
  begin
    if entries[i].NamePtr^ = name then
    begin
      GetClass := entries[i].RTTIPtr;
      Exit;
    end;
  end;
end;

function GetClassName(cls: PClassRTTI): string;
var ps: PRttiStr;
begin
  GetClassName := '';
  if cls = nil then Exit;
  ps := cls^.NamePtr;          { copy ptr field to local before deref }
  GetClassName := ps^;
end;

{ Allocate + zero an instance from RTTI, WITHOUT running its constructor.

  The .lfm child streamer no longer uses this — it constructs components through
  the metaclass virtual ctor (TComponentClass(cref).Create(owner)) now that
  done/bug-metaclass-new-getclass-vmt is fixed, so child components run their real
  constructors. CreateInstance remains for the root-form load path
  (TApplication.CreateForm, which then streams via InitInheritedComponent) and for
  metaclass/RTTI tests that deliberately skip the ctor. Callers of this raw
  allocator must not assume any constructor side effects ran. }
function CreateInstance(cls: PClassRTTI): Pointer;
var
  obj, addr: Pointer;
  i, sz: Integer;
begin
  CreateInstance := nil;
  if cls = nil then Exit;
  sz := Integer(cls^.InstanceSize);
  obj := GetMem(sz);
  { Zero the instance: GetMem may hand back reused (non-zero) heap, so fields —
    notably FHandle — would otherwise be garbage and a pre-Realize FHandle<>nil
    check would dereference junk. Mirror normal .Create (all fields cleared,
    string fields empty). }
  i := 0;
  while i < sz do
  begin
    addr := @PUInt8(obj)[i];
    PUInt8(addr)^ := 0;
    Inc(i);
  end;
  PPointer(obj)^ := cls^.VMTPtr;
  CreateInstance := obj;
end;

function GetPropInfo(cls: PClassRTTI; const name: string): PPropInfo;
var
  curr: PClassRTTI;
  props: PPropInfo;
  i: Integer;
  other: PPropInfo;
begin
  other := nil;
  GetPropInfo := nil;
  curr := cls;
  while curr <> nil do
  begin
    if curr^.PropCount > 0 then
    begin
      props := PPropInfo(curr^.PropsPtr);
      for i := 0 to Integer(curr^.PropCount) - 1 do
      begin
        if props[i].NamePtr^ = name then
        begin
          GetPropInfo := @props[i];
          Exit;
        end;
        { in any case, as in FPC; an exact one goes first }
        if (other = nil) and (TiCompareText(props[i].NamePtr^, name) = 0) then other := @props[i];
      end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
  GetPropInfo := other;
end;

function PropIndexIn(plist: PPPropInfo; n: Integer; const nm: string): Integer;
{ where the first n entries of the list have the property nm; -1 = nowhere }
var i: Integer; p: PPropInfo;
begin
  PropIndexIn := -1;
  for i := 0 to n - 1 do
  begin
    p := plist[i];   { the pinned compiler refuses plist[i]^.NamePtr^ }
    if TiCompareText(p^.NamePtr^, nm) = 0 then
    begin
      PropIndexIn := i;
      Exit;
    end;
  end;
end;

function GetClassPropList(cls: PClassRTTI; list: PPropList): Integer;
{ a property a descendant declares again is listed once }
var
  curr: PClassRTTI;
  props: PPropInfo;
  plist: PPPropInfo;
  i, count: Integer;
begin
  count := 0;
  curr := cls;
  plist := PPPropInfo(list);
  while curr <> nil do
  begin
    if curr^.PropCount > 0 then
    begin
      props := PPropInfo(curr^.PropsPtr);
      for i := 0 to Integer(curr^.PropCount) - 1 do
        if PropIndexIn(plist, count, props[i].NamePtr^) < 0 then
        begin
          plist[count] := @props[i];
          Inc(count);
        end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
  GetClassPropList := count;
end;

type
  { Property accessor ABI: Self in the first slot (rdi), the value in the second
    (rsi) — the same convention the GTK trampolines call methods with.

    WIDTH IS DECLARED, NOT CAST. There is a trampoline per width rather than one
    Int64-shaped pair, because a procedural type is how the ABI is told what to
    read and write: calling an Integer-returning getter through an Int64 one
    reads whatever the callee left in the high half of the return register, and
    passing an Int64 through an Integer-shaped setter truncates it. The single
    `procedure(Self: Pointer; v: Integer)` this replaced did exactly that to
    every Int64 property with a setter method
    ([[bug-b-rtti-read-of-a-getter-method-property-answers-zero]]). }
  TOrdGetter8s  = function(Self: Pointer): ShortInt;
  TOrdGetter8u  = function(Self: Pointer): Byte;
  TOrdGetter16s = function(Self: Pointer): SmallInt;
  TOrdGetter16u = function(Self: Pointer): Word;
  TOrdGetter32s = function(Self: Pointer): LongInt;
  TOrdGetter32u = function(Self: Pointer): LongWord;
  TOrdGetter64  = function(Self: Pointer): Int64;
  TOrdSetter8   = procedure(Self: Pointer; v: Byte);
  TOrdSetter16  = procedure(Self: Pointer; v: Word);
  TOrdSetter32  = procedure(Self: Pointer; v: LongInt);
  TOrdSetter64  = procedure(Self: Pointer; v: Int64);
  TStrGetter    = function(Self: Pointer): string;
  TStrSetter    = procedure(Self: Pointer; const v: string);
  PShortStr     = ^ShortString;
  TShortGetter    = function(Self: Pointer): ShortString;
  TShortSetter    = procedure(Self: Pointer; const v: ShortString);
  TIdxShortGetter = function(Self: Pointer; i: LongInt): ShortString;
  TIdxShortSetter = procedure(Self: Pointer; i: LongInt; const v: ShortString);
  TSingleGetter = function(Self: Pointer): Single;
  TDoubleGetter = function(Self: Pointer): Double;
  TCurrencyGetter = function(Self: Pointer): Currency;
  TCurrencySetter = procedure(Self: Pointer; v: Currency);
  TIdxCurrencyGetter = function(Self: Pointer; i: LongInt): Currency;
  TIdxCurrencySetter = procedure(Self: Pointer; i: LongInt; v: Currency);
  TSingleSetter = procedure(Self: Pointer; v: Single);
  TDoubleSetter = procedure(Self: Pointer; v: Double);
  TObjGetter    = function(Self: Pointer): Pointer;
  TObjSetter    = procedure(Self: Pointer; v: Pointer);
{$ifdef PXX_PROPINFO_STORED}
  { the same for `property P: T index N`: N comes first }
  TIdxGetter32     = function(Self: Pointer; i: LongInt): LongInt;
  TIdxGetter64     = function(Self: Pointer; i: LongInt): Int64;
  TIdxSetter8      = procedure(Self: Pointer; i: LongInt; v: Byte);
  TIdxSetter16     = procedure(Self: Pointer; i: LongInt; v: Word);
  TIdxSetter32     = procedure(Self: Pointer; i: LongInt; v: LongInt);
  TIdxSetter64     = procedure(Self: Pointer; i: LongInt; v: Int64);
  TIdxStrGetter    = function(Self: Pointer; i: LongInt): string;
  TIdxStrSetter    = procedure(Self: Pointer; i: LongInt; const v: string);
  TIdxSingleGetter = function(Self: Pointer; i: LongInt): Single;
  TIdxDoubleGetter = function(Self: Pointer; i: LongInt): Double;
  TIdxSingleSetter = procedure(Self: Pointer; i: LongInt; v: Single);
  TIdxDoubleSetter = procedure(Self: Pointer; i: LongInt; v: Double);
  TIdxObjGetter    = function(Self: Pointer; i: LongInt): Pointer;
  TIdxObjSetter    = procedure(Self: Pointer; i: LongInt; v: Pointer);

function PropCode(instance: Pointer; ref: Int64; kind: Integer): Pointer;
{ the method: ref itself, or what the VMT of the instance has at offset ref }
var vmt: PUInt8;
begin
  if (kind and 3) = ptVirtual then
  begin
    vmt := PPointer(instance)^;
    Result := PPointer(@vmt[ref])^;
  end
  else Result := Pointer(ref);
end;

function HasIndex(p: PPropInfo): Boolean;
begin
  Result := (p^.PropProcs and 64) <> 0;
end;
{$endif}

function GetterCode(instance: Pointer; p: PPropInfo): Pointer;
begin
{$ifdef PXX_PROPINFO_STORED}
  Result := PropCode(instance, p^.GetRef, p^.PropProcs);
{$else}
  Result := Pointer(p^.GetRef);
{$endif}
end;

function SetterCode(instance: Pointer; p: PPropInfo): Pointer;
begin
{$ifdef PXX_PROPINFO_STORED}
  Result := PropCode(instance, p^.SetRef, p^.PropProcs shr 2);
{$else}
  Result := Pointer(p^.SetRef);
{$endif}
end;

function NoGetter(p: PPropInfo): Boolean;
begin
  Result := (p = nil){$ifdef PXX_PROPINFO_STORED} or ((p^.PropProcs and 3) = ptConst){$endif};
end;

function NoSetter(p: PPropInfo): Boolean;
begin
  Result := (p = nil){$ifdef PXX_PROPINFO_STORED} or (((p^.PropProcs shr 2) and 3) = ptConst){$endif};
end;

type
  TEvtGetter    = function: TMethod of object;
  TEvtSetter    = procedure(v: TMethod) of object;
  TIdxEvtGetter = function(i: LongInt): TMethod of object;
  TIdxEvtSetter = procedure(i: LongInt; v: TMethod) of object;

function GetOrdProp(instance: Pointer; p: PPropInfo): Int64;
var
  addr: Pointer;
  code: Pointer;
  sz, tk: Integer;
  r: LongInt;
  sgn: Boolean;
begin
  GetOrdProp := 0;
  if NoGetter(p) then Exit;
  tk := Integer(p^.OrdType);
  sz := TypeKindSize(tk);
  sgn := TypeKindSigned(tk);

  if p^.GetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.GetRef];
    if sz = 1 then
    begin
      if sgn then GetOrdProp := PInt8(addr)^
      else GetOrdProp := PUInt8(addr)^;
    end
    else if sz = 2 then
    begin
      if sgn then GetOrdProp := PInt16(addr)^
      else GetOrdProp := PUInt16(addr)^;
    end
    else if sz = 4 then
    begin
      if sgn then GetOrdProp := PInt32(addr)^
      else GetOrdProp := Int64(PUInt32(addr)^);
    end
    else
    begin
      GetOrdProp := PInt64(addr)^;
    end;
  end
  else
  begin
    { GetKind=1: GetRef is the getter method's code pointer. Called through a
      trampoline of the property's OWN width — see the type block above for why
      one Int64-shaped getter would not do. Until 2026-08-28 this branch did not
      exist and every read-method property answered 0. }
    code := GetterCode(instance, p);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then
    begin
      if sz > 4 then GetOrdProp := TIdxGetter64(code)(instance, p^.Index)
      else
      begin
        r := TIdxGetter32(code)(instance, p^.Index);
        case sz of
          1: if sgn then GetOrdProp := ShortInt(r) else GetOrdProp := Byte(r);
          2: if sgn then GetOrdProp := SmallInt(r) else GetOrdProp := Word(r);
        else if sgn then GetOrdProp := r else GetOrdProp := LongWord(r);
        end;
      end;
      Exit;
    end;
{$endif}
    if sz = 1 then
    begin
      if sgn then GetOrdProp := TOrdGetter8s(code)(instance)
      else GetOrdProp := TOrdGetter8u(code)(instance);
    end
    else if sz = 2 then
    begin
      if sgn then GetOrdProp := TOrdGetter16s(code)(instance)
      else GetOrdProp := TOrdGetter16u(code)(instance);
    end
    else if sz = 4 then
    begin
      if sgn then GetOrdProp := TOrdGetter32s(code)(instance)
      else GetOrdProp := Int64(TOrdGetter32u(code)(instance));
    end
    else
      GetOrdProp := TOrdGetter64(code)(instance);
  end;
end;

procedure SetOrdProp(instance: Pointer; p: PPropInfo; v: Int64);
var
  addr: Pointer;
  code: Pointer;
  sz, tk: Integer;
begin
  if NoSetter(p) then Exit;
  tk := Integer(p^.OrdType);
  sz := TypeKindSize(tk);

  if p^.SetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.SetRef];
    if sz = 1 then
      PUInt8(addr)^ := Byte(v)
    else if sz = 2 then
      PUInt16(addr)^ := Word(v)
    else if sz = 4 then
      PInt32(addr)^ := Integer(v)
    else
      PInt64(addr)^ := v;
  end
  else
  begin
    { SetKind=1: SetRef is the setter method's code pointer. Invoke it so the
      property's side effects run (e.g. TControl.SetLeft updating the widget).
      Through a trampoline of the property's own width: this call used to be
      `procedure(Self; v: Integer)` for every width, which truncated an Int64
      property's value on the way in. }
    code := SetterCode(instance, p);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then
    begin
      case sz of
        1: TIdxSetter8(code)(instance, p^.Index, Byte(v));
        2: TIdxSetter16(code)(instance, p^.Index, Word(v));
        4: TIdxSetter32(code)(instance, p^.Index, LongInt(v));
      else TIdxSetter64(code)(instance, p^.Index, v);
      end;
      Exit;
    end;
{$endif}
    if sz = 1 then
      TOrdSetter8(code)(instance, Byte(v))
    else if sz = 2 then
      TOrdSetter16(code)(instance, Word(v))
    else if sz = 4 then
      TOrdSetter32(code)(instance, LongInt(v))
    else
      TOrdSetter64(code)(instance, v);
  end;
end;

{ N of a string[N] property, 0 for any other: its text lies in the object, and
  an accessor takes the address of one.
  bug-p-a-published-short-string-property-is-read-as-an-ansistring }
function ShortPropMax(p: PPropInfo): Integer;
begin
  ShortPropMax := 0;
  if p^.PropType = nil then Exit;
  if p^.PropType^.Kind = tkSString then
    ShortPropMax := GetTypeData(p^.PropType)^.MaxLength;
end;

function GetStrProp(instance: Pointer; p: PPropInfo): string;
var
  addr: Pointer;
begin
  GetStrProp := '';
  if NoGetter(p) then Exit;
  if ShortPropMax(p) > 0 then
  begin
    if p^.GetKind = 0 then
      GetStrProp := PShortStr(@PUInt8(instance)[p^.GetRef])^
{$ifdef PXX_PROPINFO_STORED}
    else if HasIndex(p) then
      GetStrProp := TIdxShortGetter(GetterCode(instance, p))(instance, p^.Index)
{$endif}
    else
      GetStrProp := TShortGetter(GetterCode(instance, p))(instance);
    Exit;
  end;
  if p^.GetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.GetRef];
    GetStrProp := PAnsiStr(addr)^;
  end
{$ifdef PXX_PROPINFO_STORED}
  else if HasIndex(p) then
    GetStrProp := TIdxStrGetter(GetterCode(instance, p))(instance, p^.Index)
{$endif}
  else
    { GetKind=1: a read METHOD. Absent until 2026-08-28, so every
      `property S: string read GetS` answered '' through RTTI. }
    GetStrProp := TStrGetter(GetterCode(instance, p))(instance);
end;

procedure SetStrProp(instance: Pointer; p: PPropInfo; const v: string);
var
  addr: Pointer;
  setter: TStrSetter;
  sh: ShortString;
  n: Integer;
begin
  { Every sibling accessor guards this and this one did not, which was
    unreachable while a PPropInfo could only come from a lookup the caller
    checked. The by-name arm below makes a nil p reachable from a typo. }
  if NoSetter(p) then Exit;
  n := ShortPropMax(p);
  if n > 0 then
  begin
    sh := v;
    if Length(sh) > n then SetLength(sh, n);
    if p^.SetKind = 0 then
      PShortStr(@PUInt8(instance)[p^.SetRef])^ := sh
{$ifdef PXX_PROPINFO_STORED}
    else if HasIndex(p) then
      TIdxShortSetter(SetterCode(instance, p))(instance, p^.Index, sh)
{$endif}
    else
      TShortSetter(SetterCode(instance, p))(instance, sh);
    Exit;
  end;
  if p^.SetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.SetRef];
    PAnsiStr(addr)^ := v;
  end
{$ifdef PXX_PROPINFO_STORED}
  else if HasIndex(p) then
    TIdxStrSetter(SetterCode(instance, p))(instance, p^.Index, v)
{$endif}
  else
  begin
    { SetKind=1: SetRef is the setter method's code pointer (e.g. SetCaption). }
    setter := TStrSetter(SetterCode(instance, p));
    setter(instance, v);
  end;
end;

// Event Support

function GetMethodProp(instance: Pointer; p: PPropInfo): TMethod;
var
  addr: Pointer;
  m, g: TMethod;
begin
  m.Code := nil;
  m.Data := nil;
  if NoGetter(p) then Exit;
  if p^.GetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.GetRef];
    { Copy the two pointers explicitly: a whole-record assignment through a
      casted-pointer deref currently moves only 8 bytes (drops Data). }
    m.Code := PMethod(addr)^.Code;
    m.Data := PMethod(addr)^.Data;
  end
  else
  begin
    g.Code := GetterCode(instance, p);
    g.Data := instance;
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then m := TIdxEvtGetter(g)(p^.Index) else
{$endif}
    m := TEvtGetter(g)();
  end;
  GetMethodProp := m;
end;

procedure SetMethodProp(instance: Pointer; p: PPropInfo; const v: TMethod);
var
  addr: Pointer;
  g: TMethod;
begin
  if NoSetter(p) then Exit;
  if p^.SetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.SetRef];
    { Store the two pointers explicitly: a whole-record assignment through a
      casted-pointer deref currently moves only 8 bytes (drops Data). }
    PMethod(addr)^.Code := v.Code;
    PMethod(addr)^.Data := v.Data;
  end
  else
  begin
    g.Code := SetterCode(instance, p);
    g.Data := instance;
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then TIdxEvtSetter(g)(p^.Index, v) else
{$endif}
    TEvtSetter(g)(v);
  end;
end;

function TTypeInfoHdr.Name: string;
begin
  if NamePtr = nil then Result := '' else Result := NamePtr^;
end;

function GetTypeData(TypeInfo: PTypeInfo): PTypeData;
begin
  if TypeInfo = nil then
    GetTypeData := nil
  {$ifdef PXX_ENUM_TYPEDATA}
  { an enumeration's DataPtr is its names; its numbers are in a fourth word }
  else if TypeInfo^.Kind = tkEnumeration then
    GetTypeData := PTypeData(PPointer(PAnsiChar(TypeInfo) + 24)^)
  {$endif}
  else
    GetTypeData := PTypeData(TypeInfo^.DataPtr);
end;

{ The enum blob behind EITHER shape a caller may hold. TypeInfo(TEnum) is a
  TTypeInfoHdr since 2026-11-19 (Kind 3, DataPtr = the blob); a published
  property's TypeRef and NilPy's TypeInfo still hand over the blob itself. The
  first word tells them apart: a header starts with Kind, a small ordinal, and a
  blob starts with NamePtr, an address, which is never below 64.
  bug-a-typeinfo-does-not-return-one-shape-of-pointer }
function EnumBlobOf(p: Pointer): PEnumRTTI;
var k: Int64;
begin
  EnumBlobOf := PEnumRTTI(p);
  if p = nil then Exit;
  k := PInt64(p)^;
  if (k >= 0) and (k < 64) then
    EnumBlobOf := PEnumRTTI(PTypeInfo(p)^.DataPtr);
end;

{ Map an enum member name to its ordinal via the enum RTTI. -1 if not found. }
function IsBooleanInfo(p: Pointer): Boolean;
{ Boolean has no names of its own in its type information }
begin
  IsBooleanInfo := (p <> nil) and (PTypeInfo(p)^.Kind = tkBool);
end;

function GetEnumNameCount(TypeInfo: PEnumRTTI): Integer;
begin
  if IsBooleanInfo(TypeInfo) then begin GetEnumNameCount := 2; Exit; end;
  TypeInfo := EnumBlobOf(TypeInfo);
  if TypeInfo = nil then
    GetEnumNameCount := 0
  else
    GetEnumNameCount := Integer(TypeInfo^.Count);
end;

function GetEnumName(TypeInfo: PEnumRTTI; Value: Integer): string;
var
  arr: PEnumValArr;
  sp: PRttiStr;
begin
  GetEnumName := '';
  if IsBooleanInfo(TypeInfo) then
  begin
    if Value = 0 then GetEnumName := 'False' else GetEnumName := 'True';
    Exit;
  end;
  TypeInfo := EnumBlobOf(TypeInfo);
  if TypeInfo = nil then Exit;
  if (Value < 0) or (Value >= Integer(TypeInfo^.Count)) then Exit;
  arr := PEnumValArr(TypeInfo^.ValuesPtr);
  if arr = nil then Exit;
  { copy the element pointer to a local before deref -- see GetEnumValue below }
  sp := arr[Value].P;
  if sp <> nil then GetEnumName := sp^;
end;

function GetEnumValue(et: PEnumRTTI; const name: string): Integer;
var
  arr: PEnumValArr;
  sp: PRttiStr;
  i: Integer;
begin
  GetEnumValue := -1;
  if IsBooleanInfo(et) then
  begin
    if TiCompareText(name, 'False') = 0 then GetEnumValue := 0
    else if TiCompareText(name, 'True') = 0 then GetEnumValue := 1;
    Exit;
  end;
  et := EnumBlobOf(et);
  if et = nil then Exit;
  arr := PEnumValArr(et^.ValuesPtr);
  if arr = nil then Exit;
  for i := 0 to Integer(et^.Count) - 1 do
  begin
    { copy the element pointer to a local before deref: inline index-then-deref
      (arr[i]^) of a pointer-array miscompiles in this dialect. The 8-byte-padded
      slot keeps the array stride uniform across targets (see PEnumValArr). }
    sp := arr[i].P;
    { case-INSENSITIVE, as in FPC. It was an exact match, which is a silent compat gap:
      FPC's GetEnumValue('green') finds Green. Loosening it can only ever match MORE, so the
      streaming path (which passes exact names) is unaffected. }
    if TiCompareText(sp^, name) = 0 then
    begin
      GetEnumValue := i;
      Exit;
    end;
  end;
end;

{ Set one member bit in a field-backed set property. Sets are 32-byte little-
  endian bitsets: member n lives at byte (n div 8), bit (n mod 8). No `shl` in
  this dialect, so build the mask by doubling. }
procedure SetSetProp(instance: Pointer; p: PPropInfo; ordinal: Integer);
var
  addr: PUInt8;
  byteIdx, bitIdx, mask, k: Integer;
begin
  if NoSetter(p) then Exit;
  if p^.SetKind = 0 then
  begin
    if (ordinal < 0) or (ordinal > 255) then Exit;
    addr := @PUInt8(instance)[p^.SetRef];
    byteIdx := ordinal div 8;
    bitIdx := ordinal - byteIdx * 8;
    mask := 1;
    for k := 1 to bitIdx do mask := mask * 2;
    addr[byteIdx] := Byte(Integer(addr[byteIdx]) or mask);
  end;
end;

function GetMethodAddr(cls: PClassRTTI; const name: string): Pointer;
var
  curr: PClassRTTI;
  meths: PMethInfo;
  i: Integer;
begin
  GetMethodAddr := nil;
  curr := cls;
  while curr <> nil do
  begin
    if curr^.MethCount > 0 then
    begin
      meths := curr^.MethsPtr;
      for i := 0 to Integer(curr^.MethCount) - 1 do
      begin
        if meths[i].NamePtr^ = name then
        begin
          GetMethodAddr := meths[i].Code;
          Exit;
        end;
      end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
end;

{ Store a pointer (a child component) into the published field named `name` of
  `instance`, walking the class hierarchy. Returns False if no such field. Used
  by the streamer to bind a named child into e.g. TForm1.Button1. }
function SetFieldByName(instance: Pointer; cls: PClassRTTI; const name: string; value: Pointer): Boolean;
var
  curr: PClassRTTI;
  fields: PFieldInfo;
  ps: PRttiStr;
  addr: Pointer;
  i: Integer;
begin
  SetFieldByName := False;
  curr := cls;
  while curr <> nil do
  begin
    if curr^.FieldCount > 0 then
    begin
      fields := curr^.FieldsPtr;
      for i := 0 to Integer(curr^.FieldCount) - 1 do
      begin
        { The field table now holds EVERY field; the streamer only ever binds a
          child into a PUBLISHED one, so skip the rest (matches Delphi). }
        if (fields[i].Flags and RTTI_FIELD_FLAG_PUBLISHED) = 0 then Continue;
        ps := fields[i].NamePtr;
        if ps^ = name then
        begin
          addr := @PUInt8(instance)[fields[i].Offset];
          PPointer(addr)^ := value;
          SetFieldByName := True;
          Exit;
        end;
      end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
end;

{ The descriptor for field `name`, searched across the whole class hierarchy and
  over EVERY field (not just published). nil if the class declares none. }
function GetFieldInfoByName(cls: PClassRTTI; const name: string): PFieldInfo;
var
  curr: PClassRTTI;
  fields: PFieldInfo;
  i: Integer;
begin
  GetFieldInfoByName := nil;
  curr := cls;
  while curr <> nil do
  begin
    if curr^.FieldCount > 0 then
    begin
      fields := curr^.FieldsPtr;
      for i := 0 to Integer(curr^.FieldCount) - 1 do
        if fields[i].NamePtr^ = name then
        begin
          GetFieldInfoByName := @fields[i];
          Exit;
        end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
end;

{ The full method descriptor for `name`, over every method in the hierarchy. }
function GetMethInfoByName(cls: PClassRTTI; const name: string): PMethInfo;
var
  curr: PClassRTTI;
  meths: PMethInfo;
  i: Integer;
begin
  GetMethInfoByName := nil;
  curr := cls;
  while curr <> nil do
  begin
    if curr^.MethCount > 0 then
    begin
      meths := curr^.MethsPtr;
      for i := 0 to Integer(curr^.MethCount) - 1 do
        if meths[i].NamePtr^ = name then
        begin
          GetMethInfoByName := @meths[i];
          Exit;
        end;
    end;
    curr := PClassRTTI(curr^.ParentRTTI);
  end;
end;

{ A live object reaches its class RTTI through the word reserved just before the
  VMT: instance+0 holds the VMT pointer, and [VMT - 8] is the RTTI backlink the
  emitter stamps (see rtti_emit.inc). nil if the object has no VMT. }
function GetInstanceRTTI(instance: Pointer): PClassRTTI;
var vmt: Pointer;
begin
  GetInstanceRTTI := nil;
  if instance = nil then Exit;
  vmt := PPointer(instance)^;
  if vmt = nil then Exit;
  GetInstanceRTTI := PClassRTTI(PPointer(PUInt8(vmt) - 8)^);
end;

{ Address of field `name` within `instance` (nil if absent); `kind` receives its
  a `pxxTk*` tag. The caller boxes/unboxes the pointed-to storage per kind. }
function GetFieldPtr(instance: Pointer; cls: PClassRTTI; const name: string; var kind: Int64): Pointer;
var fi: PFieldInfo;
begin
  GetFieldPtr := nil;
  kind := 0;
  fi := GetFieldInfoByName(cls, name);
  if fi = nil then Exit;
  kind := fi^.TypeKind;
  GetFieldPtr := @PUInt8(instance)[fi^.Offset];
end;

{ ---------------------------------------------------------------------------
  THE FPC `typinfo` FACADE — implementations. See the interface for the shapes
  and for the one omission (FindPropInfo).
  --------------------------------------------------------------------------- }

function PropType(p: PPropInfo): TTypeKind;
begin
  PropType := tkUnknown;
  if p = nil then Exit;
  { The blob's `Kind` is coarse — 0 covers integer, float, string and boolean
    alike — so it is authoritative only for the categories it tags, and OrdType
    answers the rest. Measured 2026-08-28: a `string` property reports Kind=0
    with OrdType=pxxTkAnsiString, NOT the Kind=1 the field's own comment
    suggests, which is why this reads OrdType rather than trusting Kind. }
  if p^.Kind = 2 then PropType := tkClass
  else if p^.Kind = 3 then PropType := tkEnumeration
  else if p^.Kind = 4 then PropType := tkSet
  else if p^.Kind = 5 then PropType := tkMethod
  else PropType := TTypeKind(PxxKindToTypeKind(p^.OrdType));
end;

function PropType(cls: PClassRTTI; const name: string): TTypeKind;
begin
  PropType := PropType(GetPropInfo(cls, name));
end;

function PropIsType(cls: PClassRTTI; const name: string; kind: TTypeKind): Boolean;
var p: PPropInfo;
begin
  p := GetPropInfo(cls, name);
  PropIsType := (p <> nil) and (PropType(p) = kind);
end;

function IsPublishedProp(cls: PClassRTTI; const name: string): Boolean;
begin
  IsPublishedProp := GetPropInfo(cls, name) <> nil;
end;

{$ifdef PXX_PROPINFO_STORED}
type
  TStoredFunc    = function: Boolean of object;
  TIdxStoredFunc = function(i: LongInt): Boolean of object;

function IsStoredProp(instance: Pointer; p: PPropInfo): Boolean;
var m: TMethod;
begin
  Result := False;
  if p = nil then Exit;
  case (p^.PropProcs shr 4) and 3 of
    ptField: Result := PUInt8(instance)[PtrUInt(p^.StoredProc)] <> 0;
    ptConst: Result := p^.StoredProc <> nil;
  else
    m.Code := PropCode(instance, PtrUInt(p^.StoredProc), p^.PropProcs shr 4);
    m.Data := instance;
    if HasIndex(p) then Result := TIdxStoredFunc(m)(p^.Index)
    else Result := TStoredFunc(m)();
  end;
end;
{$else}
function IsStoredProp(instance: Pointer; p: PPropInfo): Boolean;
begin
  IsStoredProp := p <> nil;
end;
{$endif}

function GetClassPropList(cls: PClassRTTI; kinds: TTypeKinds; list: PPropList): Integer;
var
  all: TPropList;
  plist: PPPropInfo;
  n, i, count: Integer;
begin
  n := GetClassPropList(cls, @all);
  plist := PPPropInfo(list);
  count := 0;
  for i := 0 to n - 1 do
    if PropType(all[i]) in kinds then
    begin
      plist[count] := all[i];
      Inc(count);
    end;
  GetClassPropList := count;
end;

{ Int64 properties are ordinals, so these are GetOrdProp/SetOrdProp under FPC's
  name. Declared separately rather than aliased because consumers spell them
  this way and the width dispatch already lives one level down. }
function GetInt64Prop(instance: Pointer; p: PPropInfo): Int64;
begin
  GetInt64Prop := GetOrdProp(instance, p);
end;

procedure SetInt64Prop(instance: Pointer; p: PPropInfo; v: Int64);
begin
  SetOrdProp(instance, p, v);
end;

function GetFloatProp(instance: Pointer; p: PPropInfo): Double;
var
  addr: Pointer;
  code: Pointer;
begin
  GetFloatProp := 0.0;
  if NoGetter(p) then Exit;
  if p^.GetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.GetRef];
    if p^.OrdType = pxxTkSingle then GetFloatProp := PSingle(addr)^
    else if p^.OrdType = pxxTkCurrency then GetFloatProp := PCurrency(addr)^
    else GetFloatProp := PDouble(addr)^;
  end
  else
  begin
    code := GetterCode(instance, p);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then
    begin
      if p^.OrdType = pxxTkSingle then GetFloatProp := TIdxSingleGetter(code)(instance, p^.Index)
      else if p^.OrdType = pxxTkCurrency then GetFloatProp := TIdxCurrencyGetter(code)(instance, p^.Index)
      else GetFloatProp := TIdxDoubleGetter(code)(instance, p^.Index);
      Exit;
    end;
{$endif}
    if p^.OrdType = pxxTkSingle then GetFloatProp := TSingleGetter(code)(instance)
    else if p^.OrdType = pxxTkCurrency then GetFloatProp := TCurrencyGetter(code)(instance)
    else GetFloatProp := TDoubleGetter(code)(instance);
  end;
end;

procedure SetFloatProp(instance: Pointer; p: PPropInfo; v: Double);
var
  addr: Pointer;
  code: Pointer;
begin
  if NoSetter(p) then Exit;
  if p^.SetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.SetRef];
    if p^.OrdType = pxxTkSingle then PSingle(addr)^ := v
    else if p^.OrdType = pxxTkCurrency then PCurrency(addr)^ := v
    else PDouble(addr)^ := v;
  end
  else
  begin
    code := SetterCode(instance, p);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then
    begin
      if p^.OrdType = pxxTkSingle then TIdxSingleSetter(code)(instance, p^.Index, v)
      else if p^.OrdType = pxxTkCurrency then TIdxCurrencySetter(code)(instance, p^.Index, v)
      else TIdxDoubleSetter(code)(instance, p^.Index, v);
      Exit;
    end;
{$endif}
    if p^.OrdType = pxxTkSingle then TSingleSetter(code)(instance, v)
    else if p^.OrdType = pxxTkCurrency then TCurrencySetter(code)(instance, v)
    else TDoubleSetter(code)(instance, v);
  end;
end;

function GetObjectProp(instance: Pointer; p: PPropInfo): TObject;
var addr: Pointer;
begin
  GetObjectProp := nil;
  if NoGetter(p) then Exit;
  if p^.GetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.GetRef];
    GetObjectProp := TObject(PPointer(addr)^);
  end
{$ifdef PXX_PROPINFO_STORED}
  else if HasIndex(p) then
    GetObjectProp := TObject(TIdxObjGetter(GetterCode(instance, p))(instance, p^.Index))
{$endif}
  else
    GetObjectProp := TObject(TObjGetter(GetterCode(instance, p))(instance));
end;

procedure SetObjectProp(instance: Pointer; p: PPropInfo; v: Pointer);
var addr: Pointer;
begin
  if NoSetter(p) then Exit;
  if p^.SetKind = 0 then
  begin
    addr := @PUInt8(instance)[p^.SetRef];
    PPointer(addr)^ := v;
  end
{$ifdef PXX_PROPINFO_STORED}
  else if HasIndex(p) then
    TIdxObjSetter(SetterCode(instance, p))(instance, p^.Index, v)
{$endif}
  else
    TObjSetter(SetterCode(instance, p))(instance, v);
end;

function GetEnumProp(instance: Pointer; p: PPropInfo): string;
var et: PEnumRTTI;
begin
  GetEnumProp := '';
  if p = nil then Exit;
  if PropType(p) = tkBool then
  begin
    if GetOrdProp(instance, p) <> 0 then GetEnumProp := 'True' else GetEnumProp := 'False';
    Exit;
  end;
  et := PEnumRTTI(p^.TypeRef);
  if et = nil then Exit;
  GetEnumProp := GetEnumName(et, Integer(GetOrdProp(instance, p)));
end;

procedure SetEnumProp(instance: Pointer; p: PPropInfo; const v: string);
var
  et: PEnumRTTI;
  ord_: Integer;
begin
  if p = nil then Exit;
  if PropType(p) = tkBool then
  begin
    if TiCompareText(v, 'True') = 0 then SetOrdProp(instance, p, 1)
    else if TiCompareText(v, 'False') = 0 then SetOrdProp(instance, p, 0);
    Exit;
  end;
  et := PEnumRTTI(p^.TypeRef);
  if et = nil then Exit;
  ord_ := GetEnumValue(et, v);
  { -1 is "this type has no such member": leave the property alone rather than
    storing a sentinel that would read back as a real member. }
  if ord_ >= 0 then SetOrdProp(instance, p, ord_);
end;

{ A set property's storage is a BIT ARRAY at the field, one bit per element
  ordinal (measured: `[clRed, clBlue]` of a 4-member enum is the single byte 5).
  Only ordinals the element enum names are scanned — see the declaration. }
function SetPropBitsToString(et: PEnumRTTI; addr: PUInt8; brackets: Boolean): string;
var
  i, byteIdx, bitIdx, mask, k: Integer;
  s: string;
begin
  s := '';
  for i := 0 to Integer(et^.Count) - 1 do
  begin
    byteIdx := i div 8;
    bitIdx := i - byteIdx * 8;
    mask := 1;
    for k := 1 to bitIdx do mask := mask * 2;
    if (Integer(addr[byteIdx]) and mask) <> 0 then
    begin
      if s <> '' then s := s + ',';
      s := s + GetEnumName(et, i);
    end;
  end;
  if brackets then SetPropBitsToString := '[' + s + ']'
  else SetPropBitsToString := s;
end;

function GetSetProp(instance: Pointer; p: PPropInfo; brackets: Boolean = False): string;
var et: PEnumRTTI;
begin
  GetSetProp := '';
  if NoGetter(p) then Exit;
  et := PEnumRTTI(p^.TypeRef);
  { See the declaration for why these answer '' rather than an empty set. }
  if (et = nil) or (p^.GetKind <> 0) then Exit;
  GetSetProp := SetPropBitsToString(et, @PUInt8(instance)[p^.GetRef], brackets);
end;

{ Split '[a,b]' (brackets optional, spaces tolerated) and call back per name. }
function SetNamesFold(et: PEnumRTTI; const v: string; var bits: Integer): Boolean;
var
  i, n, ord_, k, mask: Integer;
  tok: string;
  ch: Char;
begin
  bits := 0;
  SetNamesFold := True;
  tok := '';
  n := Length(v);
  for i := 1 to n + 1 do
  begin
    if i <= n then ch := v[i] else ch := ',';
    if (ch = '[') or (ch = ']') or (ch = ' ') then Continue;
    if ch = ',' then
    begin
      if tok <> '' then
      begin
        ord_ := GetEnumValue(et, tok);
        if ord_ >= 0 then
        begin
          mask := 1;
          for k := 1 to ord_ do mask := mask * 2;
          bits := bits or mask;
        end;
        tok := '';
      end;
    end
    else
      tok := tok + ch;
  end;
end;

function StringToSet(p: PPropInfo; const v: string): Integer;
var
  et: PEnumRTTI;
  bits: Integer;
begin
  StringToSet := 0;
  if p = nil then Exit;
  et := PEnumRTTI(p^.TypeRef);
  if et = nil then Exit;
  SetNamesFold(et, v, bits);
  StringToSet := bits;
end;

function SetToString(TypeInfo: PTypeInfo; Value: Integer; Brackets: Boolean = False): string;
var
  bytes: array[0..3] of Byte;
  i: Integer;
begin
  SetToString := '';
  if TypeInfo = nil then Exit;
  if (TypeInfo^.Kind <> tkSet) or (GetTypeData(TypeInfo)^.ElemRef = nil) then Exit;
  for i := 0 to 3 do bytes[i] := Byte((Value shr (8 * i)) and 255);
  SetToString := SetPropBitsToString(PEnumRTTI(GetTypeData(TypeInfo)^.ElemRef), @bytes[0], Brackets);
end;

function StringToSet(TypeInfo: PTypeInfo; const Value: string): Integer;
var bits: Integer;
begin
  StringToSet := 0;
  if TypeInfo = nil then Exit;
  if (TypeInfo^.Kind <> tkSet) or (GetTypeData(TypeInfo)^.ElemRef = nil) then Exit;
  SetNamesFold(PEnumRTTI(GetTypeData(TypeInfo)^.ElemRef), Value, bits);
  StringToSet := bits;
end;

function SetToString(p: PPropInfo; value: Integer; brackets: Boolean = False): string;
var
  et: PEnumRTTI;
  bytes: array[0..3] of Byte;
begin
  SetToString := '';
  if p = nil then Exit;
  et := PEnumRTTI(p^.TypeRef);
  if et = nil then Exit;
  bytes[0] := Byte(value and 255);
  bytes[1] := Byte((value shr 8) and 255);
  bytes[2] := Byte((value shr 16) and 255);
  bytes[3] := Byte((value shr 24) and 255);
  SetToString := SetPropBitsToString(et, @bytes[0], brackets);
end;

procedure SetSetProp(instance: Pointer; p: PPropInfo; const v: string);
var
  et: PEnumRTTI;
  addr: PUInt8;
  bits, i, byteIdx, bitIdx, mask, k: Integer;
begin
  if NoSetter(p) then Exit;
  et := PEnumRTTI(p^.TypeRef);
  if (et = nil) or (p^.SetKind <> 0) then Exit;
  SetNamesFold(et, v, bits);
  addr := @PUInt8(instance)[p^.SetRef];
  { Assign the WHOLE set, clearing members the string omits — the ordinal-taking
    SetSetProp above only ever ORs a bit in, which is `Include`, not `:=`. Both
    spellings are wanted (classes_lite streams one member at a time), so they are
    overloads rather than one having replaced the other. }
  for i := 0 to Integer(et^.Count) - 1 do
  begin
    byteIdx := i div 8;
    bitIdx := i - byteIdx * 8;
    mask := 1;
    for k := 1 to bitIdx do mask := mask * 2;
    if (bits and mask) <> 0 then
      addr[byteIdx] := Byte(Integer(addr[byteIdx]) or mask)
    else
      addr[byteIdx] := Byte(Integer(addr[byteIdx]) and (255 - mask));
  end;
end;


function GetPropInfo(instance: TObject; const name: string): PPropInfo;
begin
  GetPropInfo := GetPropInfo(GetInstanceRTTI(Pointer(instance)), name);
end;

function ClassRttiOf(TypeInfo: PTypeInfo): PClassRTTI;
begin
  ClassRttiOf := nil;
  if TypeInfo = nil then Exit;
  if TypeInfo^.Kind = tkClass then ClassRttiOf := PClassRTTI(TypeInfo^.DataPtr);
end;

function ClassRttiOfRef(cls: TClass): PClassRTTI;
begin
  ClassRttiOfRef := nil;
  if cls <> nil then ClassRttiOfRef := ClassRttiOf(PTypeInfo(cls.ClassInfo));
end;

function FillPropList(cls: PClassRTTI; list: PPPropInfo): Integer; forward;

function TTypeData.PropCount: Integer;
begin
  Result := FillPropList(PClassRTTI(@Self), nil);
end;

function TTypeData.ClassType: TClass;
begin
  Result := TClass(Pointer(@Self));
end;

function TTypeData.ParentInfo: PTypeInfo;
begin
  Result := PTypeInfo(__pxxClassInfo(__pxxClassParent(@Self)));
end;

function TTypeData.UnitName: string;
begin
  Result := __pxxUnitName(@Self);
end;

function TTypeData.MaxLength: Integer;
begin
  Result := MaxValue;
end;

function FillPropList(cls: PClassRTTI; list: PPPropInfo): Integer;
{ the ancestors' first; without a list only the number. A property declared
  again takes the place of the inherited one. }
var n, i: Integer; props: PPropInfo;
begin
  FillPropList := 0;
  if cls = nil then Exit;
  n := FillPropList(PClassRTTI(cls^.ParentRTTI), list);
  props := PPropInfo(cls^.PropsPtr);
  for i := 0 to Integer(cls^.PropCount) - 1 do
    if (cls^.ParentRTTI <> nil) and
       (GetPropInfo(PClassRTTI(cls^.ParentRTTI), props[i].NamePtr^) <> nil) then
    begin
      if list <> nil then list[PropIndexIn(list, n, props[i].NamePtr^)] := @props[i];
    end
    else
    begin
      if list <> nil then list[n] := @props[i];
      Inc(n);
    end;
  FillPropList := n;
end;

function NewPropList(cls: PClassRTTI; out list: PPropList): Integer;
var n: Integer; p: Pointer;
begin
  list := nil;
  n := FillPropList(cls, nil);
  if n > 0 then
  begin
    GetMem(p, n * SizeOf(Pointer));
    FillPropList(cls, PPPropInfo(p));
    list := PPropList(p);
  end;
  NewPropList := n;
end;

function GetPropList(instance: TObject; out list: PPropList): Integer;
begin
  GetPropList := NewPropList(GetInstanceRTTI(Pointer(instance)), list);
end;

function GetPropList(cls: TClass; out list: PPropList): Integer;
begin
  GetPropList := NewPropList(ClassRttiOfRef(cls), list);
end;

function GetPropList(TypeInfo: PTypeInfo; out list: PPropList): Integer;
begin
  GetPropList := NewPropList(ClassRttiOf(TypeInfo), list);
end;

procedure GetPropInfos(TypeInfo: PTypeInfo; list: PPropList);
begin
  FillPropList(ClassRttiOf(TypeInfo), PPPropInfo(list));
end;

function GetPropList(TypeInfo: PTypeInfo; kinds: TTypeKinds; list: PPropList; Sorted: Boolean): Integer;
var all: PPropList; src, dst: PPPropInfo; n, i, j, count: Integer; p, before: PPropInfo;
begin
  n := NewPropList(ClassRttiOf(TypeInfo), all);
  src := PPPropInfo(all);
  dst := PPPropInfo(list);
  count := 0;
  for i := 0 to n - 1 do
  begin
    p := src[i];
    if not (PropType(p) in kinds) then continue;
    j := count;
    if Sorted and (dst <> nil) then
      while j > 0 do
      begin
        before := dst[j - 1];
        if TiCompareText(before^.NamePtr^, p^.NamePtr^) <= 0 then break;
        dst[j] := before;
        j := j - 1;
      end;
    if dst <> nil then dst[j] := p;
    count := count + 1;
  end;
  if all <> nil then FreeMem(all);
  GetPropList := count;
end;

function GetPropInfo(TypeInfo: PTypeInfo; const name: string): PPropInfo;
begin
  GetPropInfo := GetPropInfo(ClassRttiOf(TypeInfo), name);
end;

function GetPropInfo(TypeInfo: Pointer; const name: string): PPropInfo;
begin
  GetPropInfo := GetPropInfo(ClassRttiOf(PTypeInfo(TypeInfo)), name);
end;

function GetPropInfo(cls: TClass; const name: string): PPropInfo;
begin
  GetPropInfo := GetPropInfo(ClassRttiOfRef(cls), name);
end;

function IsPublishedProp(cls: TClass; const name: string): Boolean;
begin
  IsPublishedProp := GetPropInfo(ClassRttiOfRef(cls), name) <> nil;
end;

function PropType(cls: TClass; const name: string): TTypeKind;
begin
  PropType := PropType(GetPropInfo(ClassRttiOfRef(cls), name));
end;

function GetPropList(instance: TObject; kinds: TTypeKinds; list: PPropList): Integer;
begin
  GetPropList := GetClassPropList(GetInstanceRTTI(Pointer(instance)), kinds, list);
end;

function PropType(instance: TObject; const name: string): TTypeKind;
begin
  PropType := PropType(GetInstanceRTTI(Pointer(instance)), name);
end;

function IsPublishedProp(instance: TObject; const name: string): Boolean;
begin
  IsPublishedProp := IsPublishedProp(GetInstanceRTTI(Pointer(instance)), name);
end;

function PropIsType(instance: TObject; const name: string; kind: TTypeKind): Boolean;
begin
  PropIsType := PropIsType(GetInstanceRTTI(Pointer(instance)), name, kind);
end;

{ The FPC by-name arms. Each is the PPropInfo arm with the lookup folded in;
  the lookup answers nil for an unpublished name and every arm below tolerates
  that -- see the interface note. }
function GetOrdProp(instance: TObject; const name: string): Int64;
begin
  GetOrdProp := GetOrdProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetOrdProp(instance: TObject; const name: string; v: Int64);
begin
  SetOrdProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetInt64Prop(instance: TObject; const name: string): Int64;
begin
  GetInt64Prop := GetInt64Prop(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetInt64Prop(instance: TObject; const name: string; v: Int64);
begin
  SetInt64Prop(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetStrProp(instance: TObject; const name: string): string;
begin
  GetStrProp := GetStrProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetStrProp(instance: TObject; const name: string; const v: string);
begin
  SetStrProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetFloatProp(instance: TObject; const name: string): Double;
begin
  GetFloatProp := GetFloatProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetFloatProp(instance: TObject; const name: string; v: Double);
begin
  SetFloatProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetObjectProp(instance: TObject; const name: string): TObject;
begin
  GetObjectProp := TObject(GetObjectProp(Pointer(instance), GetPropInfo(instance, name)));
end;

procedure SetObjectProp(instance: TObject; const name: string; v: TObject);
begin
  SetObjectProp(Pointer(instance), GetPropInfo(instance, name), Pointer(v));
end;

function GetEnumProp(instance: TObject; const name: string): string;
begin
  GetEnumProp := GetEnumProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetEnumProp(instance: TObject; const name: string; const v: string);
begin
  SetEnumProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetSetProp(instance: TObject; const name: string; brackets: Boolean = False): string;
begin
  GetSetProp := GetSetProp(Pointer(instance), GetPropInfo(instance, name), brackets);
end;

procedure SetSetProp(instance: TObject; const name: string; const v: string);
begin
  SetSetProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetMethodProp(instance: TObject; const name: string): TMethod;
begin
  GetMethodProp := GetMethodProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetMethodProp(instance: TObject; const name: string; const v: TMethod);
begin
  SetMethodProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function IsStoredProp(instance: TObject; const name: string): Boolean;
begin
  IsStoredProp := IsStoredProp(Pointer(instance), GetPropInfo(instance, name));
end;

type
  TVariantGetter = function: Variant of object;
  TVariantSetter = procedure(const v: Variant) of object;
  TIdxVariantGetter = function(i: LongInt): Variant of object;
  TIdxVariantSetter = procedure(i: LongInt; const v: Variant) of object;
  PVariantSlot = ^Variant;

{ a compiler text tag: VT_CHAR or VT_STRING (see variants.pas) }
function VariantHoldsText(const v: Variant): Boolean;
var t: Int64;
begin
  t := PInt64(@v)^;
  VariantHoldsText := (t = 5) or (t = 6);
end;

function GetVariantProp(instance: TObject; p: PPropInfo): Variant;
var m: TMethod; g: TVariantGetter; none: Variant;
begin
  Result := none;
  if NoGetter(p) then Exit;
  if p^.GetKind = 0 then
    Result := PVariantSlot(@PUInt8(Pointer(instance))[p^.GetRef])^
  else
  begin
    m.Code := GetterCode(instance, p);
    m.Data := Pointer(instance);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then begin Result := TIdxVariantGetter(m)(p^.Index); Exit; end;
{$endif}
    g := TVariantGetter(m);
    Result := g();
  end;
end;

function GetVariantProp(instance: TObject; const name: string): Variant;
begin
  Result := GetVariantProp(instance, GetPropInfo(instance, name));
end;

procedure SetVariantProp(instance: TObject; p: PPropInfo; const v: Variant);
var m: TMethod; g: TVariantSetter;
begin
  if NoSetter(p) then Exit;
  if p^.SetKind = 0 then
    PVariantSlot(@PUInt8(Pointer(instance))[p^.SetRef])^ := v
  else
  begin
    m.Code := SetterCode(instance, p);
    m.Data := Pointer(instance);
{$ifdef PXX_PROPINFO_STORED}
    if HasIndex(p) then begin TIdxVariantSetter(m)(p^.Index, v); Exit; end;
{$endif}
    g := TVariantSetter(m);
    g(v);
  end;
end;

procedure SetVariantProp(instance: TObject; const name: string; const v: Variant);
begin
  SetVariantProp(instance, GetPropInfo(instance, name), v);
end;

function GetWideStrProp(instance: TObject; p: PPropInfo): WideString;
begin
  Result := GetStrProp(Pointer(instance), p);
end;

procedure SetWideStrProp(instance: TObject; p: PPropInfo; const v: WideString);
begin
  SetStrProp(Pointer(instance), p, v);
end;

function GetWideStrProp(instance: TObject; const name: string): WideString;
begin
  Result := GetStrProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetWideStrProp(instance: TObject; const name: string; const v: WideString);
begin
  SetStrProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetUnicodeStrProp(instance: TObject; p: PPropInfo): UnicodeString;
begin
  Result := GetStrProp(Pointer(instance), p);
end;

procedure SetUnicodeStrProp(instance: TObject; p: PPropInfo; const v: UnicodeString);
begin
  SetStrProp(Pointer(instance), p, v);
end;

function GetUnicodeStrProp(instance: TObject; const name: string): UnicodeString;
begin
  Result := GetStrProp(Pointer(instance), GetPropInfo(instance, name));
end;

procedure SetUnicodeStrProp(instance: TObject; const name: string; const v: UnicodeString);
begin
  SetStrProp(Pointer(instance), GetPropInfo(instance, name), v);
end;

function GetPropValue(instance: TObject; p: PPropInfo; PreferStrings: Boolean = True): Variant;
var none: Variant; k: TTypeKind;
begin
  Result := none;
  if p = nil then Exit;
  k := PropType(p);
  if (k = tkEnumeration) and PreferStrings then Result := GetEnumProp(Pointer(instance), p)
  else if (k = tkSet) and PreferStrings then Result := GetSetProp(Pointer(instance), p, False)
  else if k = tkFloat then Result := GetFloatProp(Pointer(instance), p)
  else if k in [tkSString, tkLString, tkAString, tkWString, tkUString] then
    Result := GetStrProp(Pointer(instance), p)
  else if k = tkVariant then Result := GetVariantProp(instance, p)
  else if k = tkQWord then Result := QWord(GetInt64Prop(Pointer(instance), p))
  else if k in [tkInteger, tkChar, tkWChar, tkClass, tkBool, tkInt64, tkEnumeration, tkSet] then
    Result := GetOrdProp(Pointer(instance), p);
end;

function GetPropValue(instance: TObject; const name: string; PreferStrings: Boolean = True): Variant;
begin
  Result := GetPropValue(instance, GetPropInfo(instance, name), PreferStrings);
end;

procedure SetPropValue(instance: TObject; p: PPropInfo; const v: Variant);
var k: TTypeKind; b: Boolean; q: Int64; u: QWord; d: Double; s: string;
begin
  if p = nil then Exit;
  k := PropType(p);
  if k = tkVariant then SetVariantProp(instance, p, v)
  else if k in [tkSString, tkLString, tkAString, tkWString, tkUString] then
  begin
    s := v;
    SetStrProp(Pointer(instance), p, s);
  end
  else if k = tkFloat then
  begin
    d := v;
    SetFloatProp(Pointer(instance), p, d);
  end
  else if (k in [tkEnumeration, tkSet]) and VariantHoldsText(v) then
  begin
    s := v;
    if k = tkSet then SetSetProp(Pointer(instance), p, s)
    else SetEnumProp(Pointer(instance), p, s);
  end
  else if k = tkBool then
  begin
    b := v;
    SetOrdProp(Pointer(instance), p, Ord(b));
  end
  else if k = tkQWord then
  begin
    u := v;
    SetInt64Prop(Pointer(instance), p, Int64(u));
  end
  else if k in [tkInteger, tkChar, tkWChar, tkInt64, tkEnumeration, tkSet, tkClass] then
  begin
    q := v;
    SetOrdProp(Pointer(instance), p, q);
  end;
end;

procedure SetPropValue(instance: TObject; const name: string; const v: Variant);
begin
  SetPropValue(instance, GetPropInfo(instance, name), v);
end;

end.
