{ SPDX-License-Identifier: Zlib }
unit builtinheap;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ BARE ESP (either ISA) has no mmap and no OS heap of its own here; back the
  allocator with a fixed static arena instead. One marker for both ESP ISAs.
  HOSTED riscv32 (qemu-user linux) DOES have mmap and the linux syscall ABI (its
  read/write already use syscalls 63/64), so it must NOT take the static-arena
  path — a 64 KiB arena OOMs on any real workload (e.g. sqlite) and PXXAlloc then
  stores through a NULL base. Only a BARE boot (PXX_ESP_BARE) is ESP for this
  purpose — under IDF, FreeRTOS supplies the heap, on xtensa as on riscv32. }
{ PROFILE, not ISA — the unit-side twin of util.inc's TargetIsEspClass, and it
  had the same defect: `{$ifdef CPU_XTENSA}{$define PXX_ESP}` unconditionally,
  so every {$ifndef PXX_ESP} body below was excluded on xtensa even under the
  IDF profile, where FreeRTOS supplies a heap and VFS supplies files. riscv32
  under IDF compiled all of them, which is the proof the bodies are fine on an
  ESP target. feature-a-complete-the-builtin-unit-on-the-esp-class-targets }
{$ifdef PXX_ESP_BARE}{$define PXX_ESP}{$endif}
{ Big blocks mapped and unmapped one by one (HEAP_DIRECT_MIN): x86-64 hosted,
  not under the heap debugger, whose quarantine holds freed blocks. }
{$ifdef CPUX86_64}{$ifndef PXX_ESP}{$ifndef PXX_HEAP_DEBUG}{$define HEAP_DIRECT}{$endif}{$endif}{$endif}

{ Heap allocator + managed-string runtime helpers, split out of `builtin` so a
  program that only needs the heap (New/Dispose/GetMem) or the managed-string
  runtime does not drag in the Str/Val/Variant conversion routines (which use
  features not yet available on every target). Pure raw-pointer / Int64 /
  __pxxrawsyscall code, so it compiles on all targets.

  - PXXAlloc/PXXFree/PXXRealloc back GetMem/New, FreeMem/Dispose, ReallocMem
    (see EmitHeapAllocLocked / EmitHeapFreeLocked in ir_codegen.inc). One
    mmap-backed pool; an 8-byte size header precedes each payload; freed blocks
    thread a singly linked free list through the first 8 bytes of their payload.
  - PXXStrFromLit/PXXStrConcat/PXXStrLoadFile are the bodies behind the emitted
    managed-string runtime shims (AnsiStr*Addr in EmitAnsiStringRuntime). }

interface

type
  { `array of const` element record, matching FPC's system.TVarRec on every
    target: a pointer-sized VType tag (8 bytes on 64-bit, 4 on i386) followed by
    the value union. The parser overlaps VAnsiString onto VInteger at the union
    offset (see FixupTVarRecLayout) and right-sizes the record, so a string
    element and an integer element share the 8-/4-byte value slot exactly as FPC
    lays them out. Only the two tags the asm emitter needs are wired today. }
  { Typed pointers for TVarRec's BOXED members. The union slot is pointer-sized, so a value
    wider than a pointer (a Double, an Int64, a ShortString) is stored BY ADDRESS -- and the
    field must be a typed pointer, not a bare Pointer, or `VExtended^` derefs to tyUnknown and
    every overload of the thing it is passed to fails to match. (That is exactly how fpjson's
    VarRecToJSON failed: "Mismatch in MatchProcCall: CreateJSON, arg[0] = 0".) }
  PVarRecInt64  = ^Int64;
  PVarRecQWord  = ^QWord;
  PVarRecDouble = ^Double;
  PVarRecVariant = ^Variant;
  TPXXVarRecProc = procedure(p: Pointer; what: Integer; var s: AnsiString; var i: Int64; var d: Double);
  PVarRecStr    = ^string;

  TVarRec = record
    VType: NativeInt;
    { LONGINT, exactly as FPC declares it — not NativeInt, which is what this
      was. The union slot is pointer-sized either way (FixupTVarRecLayout
      right-sizes the record), so the width here buys no storage; what it
      decides is OVERLOAD BINDING at the reader. fpjson's VarRecToJSON does
      `vtInteger: Result := CreateJSON(VInteger)` against a set of four
      overloads — Integer, Int64, QWord, NativeInt — so a NativeInt-typed field
      bound the wrong one and `CreateJSONArray([1])[0]` came back a
      TJSONInt64Number where FPC gives a TJSONIntegerNumber. Silent, and in a
      real library's public factory.
      The tag side of the same agreement is in ir.inc's AN_VARREC_ARRAY: a
      pointer-wide native int now goes in as vtInt64, which is what FPC does on
      a 64-bit target (there NativeInt IS Int64), so nothing that used to fit
      this slot loses its top half.
      bug-p-array-of-const-integer-arm-picks-the-int64-overload }
    VInteger: Longint;
    VAnsiString: Pointer;
    VBoolean: Boolean;
    VChar: Char;
    VPointer: Pointer;
    { PChar, not a bare Pointer — for the reason the boxed-member note above
      already gives, one field further on. `writeln(Args[i].VPChar)` on a
      Pointer prints the ADDRESS; on a PChar it prints the text, which is what
      FPC does and what fpc-testsuite tarray2 asserts. Every existing reader
      already writes `PChar(v.VPChar)`, so typing it costs nothing and removes
      three casts' worth of opportunity to forget one. }
    VPChar: PChar;
    VInt64: PVarRecInt64;      { boxed: the union slot is only pointer-sized }
    VExtended: PVarRecDouble;  { likewise }
    { The rest of FPC's union. Adding a field here is SAFE and costs nothing:
      FixupTVarRecLayout overlays EVERY field after VType onto the single value slot, so the
      record stays a tag plus one pointer regardless of how many names are listed -- which is
      exactly what FPC's variant record is. These exist so code that reads an element BY TAG
      (fpjson's VarRecToJSON does, exhaustively) compiles; a tag this compiler never emits is
      simply a branch that never runs. }
    { Likewise TObject / TClass rather than Pointer: `Args[i].VObject.ClassName`
      is what a reader writes, and a Pointer has no members, so it answered the
      empty string instead of the class name. Nothing outside this record reads
      either field today, so the typing is free. }
    VObject: TObject;
    VClass: TClass;
    VString: PVarRecStr;       { FPC's PShortString; a string pointer here }
    VCurrency: PVarRecDouble;  { FPC's PCurrency; this RTL models Currency as Double }
    VVariant: PVarRecVariant;
    VInterface: Pointer;
    VWideChar: WideChar;
    VPWideChar: Pointer;
    VWideString: Pointer;
    VUnicodeString: Pointer;
    { PQWord, not PInt64 -- the tag exists precisely to say the slot is
      UNSIGNED, and reading it through a PInt64 gives back a negative number
      for every value above High(Int64), which is the whole population the
      separate tag is for. }
    VQWord: PVarRecQWord;      { boxed }
  end;

const
  vtInteger    = 0;
  vtBoolean    = 1;
  vtChar       = 2;
  vtExtended   = 3;
  vtString     = 4;   { shortstring; unused with ansistrings }
  vtPointer    = 5;
  vtPChar      = 6;
  vtObject     = 7;
  vtClass      = 8;
  vtWideChar   = 9;
  vtPWideChar  = 10;
  vtAnsiString = 11;
  vtCurrency   = 12;
  vtVariant    = 13;
  vtInterface  = 14;
  vtWideString = 15;
  vtInt64      = 16;
  vtQWord      = 17;
  vtUnicodeString = 18;

function PXXAlloc(size: NativeInt; align: Integer): Pointer;
procedure PXXFree(p: Pointer);
function PXXRealloc(p: Pointer; newSize: NativeInt; align: Integer): Pointer;
const
  { OR'd into PXXAlloc/PXXRealloc's align, like PXX_ALLOC_NOZERO (the unused
    high bits of a parameter no allocator body reads as an alignment): when
    the heap cannot grow, return nil instead of ending the process. C's
    malloc/calloc/realloc pass it (pxxcio), because C promises the caller a
    NULL -- a C++ operator new turns that NULL into std::bad_alloc, which a
    program catches. Pascal's GetMem keeps the abort (FPC's runtime error 203).
    Honoured where the heap can report failure: the native arena allocator and
    the -dPXX_LIBC_HEAP profile; ESP-IDF's still aborts. }
  PXX_ALLOC_MAYFAIL = $20000000;
{ Target-independent runtime: managed-string ARC helpers, mem copy/zero, and the
  dynamic-array SetLength. These use only PXXAlloc/PXXFree, so they build on
  every target including ESP. (PXXDynSetLen has an ESP-lean body that skips
  managed-element retain/release; same signature.) }
function PXXStrFromLit(len: NativeInt; src: Pointer): Pointer;
function PXXPCharOf(p: Pointer): Pointer;
{ The META word of a managed handle — BlockKind in the low byte, flags above.
  PXX_KIND_LEGACY (0) for nil and for any block whose creator did not stamp one,
  which every consumer must treat as "no information", never as an assertion.
  PXX_FLAG_ASCII is the one that pays: set, it means no byte is >= $80, so
  character positions equal byte positions and NilPy indexing stays O(1). Its
  ABSENCE means "unknown", not "non-ASCII" — a consumer must scan. }
function PXXHdrMeta(p: Pointer): Int64;
{ The cached ASCII answer: 1 yes, 0 no, -1 not looked yet. See PXX_FLAG_ASCII_KNOWN. }
function PXXStrAsciiCached(p: Pointer): Int64;
procedure PXXStrSetAscii(p: Pointer; isAscii: Boolean);
procedure PXXStrForgetAscii(p: Pointer);
function PXXStrConcat(lenA: NativeInt; srcA: Pointer; srcB: Pointer; lenB: NativeInt): Pointer;
function PXXStrConcatN(pairs: Pointer; count: NativeInt): Pointer;
{ ---- UTF-16 (WideString/UnicodeString) ----
  Storage is 2-byte code units and the header length is their BYTE count, which
  is what lets concat/compare/copy stay the byte-level routines above. The
  terminator is a 2-byte NUL, not a 1-byte one, so a PWideChar handed to a C
  API terminates where that API expects.

  These four are the whole runtime half: allocation with the wider terminator,
  and the two transcoders. Everything else a wide string needs -- refcounting,
  freeing, in-place append, block copy -- is byte-shaped and already exists.
  feature-unicodestring-model }
{ APPEND lenB bytes onto the managed string held in strSlot, in place when it
  can be. This is the destination-aware form PXXStrConcat cannot be: concat
  returns a fresh handle and never learns where the result is going, so it must
  copy the whole accumulation every time and `s += c` in a loop is O(n^2).
  Given the SLOT, the owner is known, so the bytes can be appended to the
  existing block when nothing else shares it and the block has room -- which is
  what makes the loop amortised O(1) per append, as CPython's is.
  Deciding this from the left operand's refcount ALONE would be a
  silent-wrong-value bug (`t := s + 'x'` with a refcount-1 s would grow s); the
  slot is what removes the guess. }
procedure PXXStrAppend(strSlot: Pointer; srcB: Pointer; lenB: NativeInt);
{ The two shapes a backend actually needs for `s := s + x`, so that the work of
  unpacking the right operand lives HERE, in Pascal, once -- rather than being
  hand-encoded into each instruction set. x86-64 open-codes that unpacking in
  EmitAnsiStrAppendToSym and predates these; every other backend calls these.
  Both are plain 2-argument registered procedures, which is the whole point:
  emitting a call is the one thing every backend already does. }
procedure PXXStrAppendStr(strSlot: Pointer; srcH: Pointer);
procedure PXXStrAppendChar(strSlot: Pointer; chCode: NativeInt);
{ `X := X + a + b` for a destination that is not a plain variable, and for one
  whose added part is more than a variable or a literal: see
  IRStrAppendRewrite. }
procedure PXXStrAddStr(var s: AnsiString; const x: AnsiString);
procedure PXXStrAddHeld(var s, old: AnsiString; const x: AnsiString);
procedure PXXStrAddChar(var s: AnsiString; c: Char);
{ Word-at-a-time forward block copy; answers $80 if any byte copied had its high
  bit set (the one bit PXXStrMeta reads), else 0. Word loop only when both ends
  are machine-word aligned — ARM32 faults otherwise. }
function PXXBlockCopy(d: Int64; s: Int64; n: Int64): Int64;
procedure PXXStrIncRef(p: Pointer);
procedure PXXStrDecRef(p: Pointer);
procedure PXXStrAssign(p: Pointer; slot: Pointer);
procedure PXXStrDecRefMask(top: Pointer; mask: LongWord);
procedure PXXVarClearMask(top: Pointer; mask: LongWord);
{ NilPy object reclamation (devdocs/dev/nilpy-object-reclamation.md): class
  instances created by NilPy code paths are refcounted like AnsiString handles.
  The instance pointer is base+PXX_HDR_SIZE of its own heap block, rc at [inst-16] — the
  same protocol as the string handles above. Pascal-created instances are NOT
  in this scheme; only allocations routed through PXXObjAlloc are. A headered
  instance is recognized at runtime by PXX_OBJ_MAGIC in the word at [inst-8]:
  a plain-GetMem instance has its allocator SIZE word there, always a multiple
  of 8, and the magic has low bits set — so the two populations cannot be
  confused, retain/release no-op on unheadered instances instead of corrupting
  a neighbour block, and PXXObjFree frees correctly either way. }
const
  { ---- managed-block header layout (devdocs/dev/managed-block-header.md) ----

      [kind:8][refcount:8][length:8][data...]      handle = block + PXX_HDR_SIZE

    From the HANDLE: length at -8, refcount at -16, **block base at -24**.
    Strings, dynamic arrays and objects all share this protocol (an object's
    third slot is the spare holding PXX_OBJ_MAGIC rather than a length).

    The kind word sits BELOW the refcount deliberately: length and refcount keep
    their handle-relative offsets, so the ~73 length reads and every
    retain/release blob across six backends are untouched, and only the free
    base moves. Use these constants rather than literals — the two `- 16`s that
    used to mean "refcount" and "block base" are now different addresses, and
    that is exactly the mistake this change can make silently.

    PHASE 1 writes PXX_KIND_LEGACY and never reads the word. Kinds arrive in
    phase 2 (feature-nilpy-text-string-kind), after this is pinned. }
  PXX_HDR_SIZE    = 24;   { total header bytes before the handle }
  PXX_HDR_META    = 0;    { offsets from the BLOCK BASE }
  PXX_HDR_RC      = 8;
  PXX_HDR_LEN     = 16;

  { ---- the META word ----
    BlockKind(8) | Flags(8) | KindData0(8) | KindData1(8), bits 32-63 RESERVED.

    Everything meaningful lives in the LOW 32 BITS on purpose: a packed ILP32
    header would make this word 32 bits wide, and spending the upper half would
    foreclose that (feature-a-shrink-managed-header-on-32-bit). Do not widen a
    field past bit 31. }

  { BlockKind, bits 0-7. 0 = untagged: treat exactly as pre-phase-1 behaviour,
    which is what the x86-64 INLINE allocation paths still emit. An unknown
    kind must degrade to this, never assert. }
  PXX_KIND_LEGACY  = 0;
  PXX_KIND_BYTESTR = 1;   { Pascal AnsiString — Length counts BYTES (FPC-exact) }
  PXX_KIND_TEXTSTR = 2;   { NilPy str — public positions count CHARACTERS }
  PXX_KIND_DYNARRAY= 3;
  PXX_KIND_OBJECT  = 4;
  { Pascal WideString/UnicodeString -- fixed-width UTF-16. Length in the header
    stays a BYTE count exactly as for BYTESTR, so every existing memcpy,
    compare, retain/release and free path works on it unchanged; only the
    PUBLIC Length() halves it, and that lowers statically off the string's
    ELEMENT type (tyChar vs tyWideChar) rather than by consulting this tag.
    See feature-unicodestring-model. }
  PXX_KIND_WIDESTR = 5;
  PXX_KIND_MAX     = 5;
  PXX_KIND_MASK    = $FF;

  { Flags, bits 8-15 }
  { Built by the COMPILER, not by this allocator: the block lives in the data
    section in front of a pooled string literal (InternStr, emit.inc), its
    refcount is born saturated so no PXXStrDecRef can reach the free, and it
    carries no PXX_FLAG_APPENDABLE and no allocator size word worth trusting.
    Nothing here BRANCHES on it — every in-place path already refuses a shared
    block on its own terms (rc <= 1, plus APPENDABLE for the append). The flag
    is what makes such a block identifiable in a dump or a debugger, and the
    reason a `p` that never came from PXXAlloc can be sitting in this heap's
    protocol at all. bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython }
  PXX_FLAG_STATIC   = $0100;
  PXX_FLAG_INTERNED = $0200;   { reserved, unused }
  PXX_FLAG_ASCII    = $0400;   { verified: no byte >= $80 }
  { The ASCII bit ANSWERED. Without this, 0 means both "scanned, has high bytes"
    and "nobody looked", so a consumer had to rescan every time and NilPy's
    s[i] was O(n) per index — a plain indexing loop O(n^2), measured 2476x
    CPython at n=160k (bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-
    cpython). With it, PXX_FLAG_ASCII is authoritative and the scan happens once
    per string. Anything that MUTATES bytes must clear both bits; PXXStrUnique
    is the one place that can, because byte writes go through its COW. }
  PXX_FLAG_ASCII_KNOWN = $1000;
  PXX_FLAG_EXTENDED = $0800;   { a side-table entry exists — the escape hatch }
  { This block was allocated by PXXStrAppend with DELIBERATE spare capacity, so
    the allocator's size word below it is a capacity this code put there. Only
    then may an append write past the current length in place.

    The flag is what makes the append sound, and it is not belt-and-braces: the
    size word exists under every PXXAlloc block, but "the word below the base"
    is only meaningful for blocks this runtime allocated through that path. A
    handle that reached us some other way would answer with whatever bytes
    precede it, and a garbage-large answer passes `cap >= need` and writes off
    the end of the block. Trusting rc<=1 alone is not enough for the same
    reason. See bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython. }
  PXX_FLAG_APPENDABLE = $2000;

  { The refcount a compiler-built static block is born with, and the floor that
    identifies one at runtime. MUST equal MSTR_STATIC_RC in compiler/defs.inc —
    the same deliberate duplication as the header constants above (that file is
    included into the compiler; this one is COMPILED by it), pinned by
    test_static_string_literals asserting a runtime VALUE rather than the
    constants themselves, so a drift shows up as a wrong answer and not as a
    silent agreement.

    Read as a FLOOR, not as an equality, and the difference is what makes the
    guard safe to roll out one site at a time. x86-64 hand-emits its retain and
    release sequences and does not go through the two routines below, so for a
    while some operations on a static block are guarded and some are not. That
    cannot run away, because the guard un-arms itself: an unguarded decrement
    takes rc to FLOOR-1, at which point every guarded increment stops being
    skipped and behaves exactly as it does today. rc therefore oscillates just
    under the floor instead of drifting toward zero — bounded by the number of
    simultaneously live references, never by elapsed time.

    That distinction is worth stating because this ticket's own motivation says
    2^30 IS reachable: 2.5M literal stores a second for 400 seconds. True, and
    it is about *removing the increment unconditionally*, which nets -1 per
    store/overwrite cycle forever. A floor test is not that change. }
  PXX_STATIC_RC_FLOOR = $40000000;

  { KindData0, bits 16-23: text encoding. A small enum, NOT a codepage —
    CP_UTF8 (65001) would not fit, and this is the field pxx actually wants. }
  PXX_ENC_BYTES = 0;
  PXX_ENC_UTF8  = 1;
  PXX_ENC_UCS2  = 2;
  PXX_ENC_UCS4  = 3;
  PXX_ENC_SHIFT = 16;

  { MIRRORS compiler/defs.inc's VT_OBJ_FIRST / VT_OBJ_LAST — which variant tags
    carry a refcounted object. A builtin unit cannot see defs.inc, so the two
    numbers are written twice and MUST be changed together; the range exists so
    that is TWO numbers to keep in step instead of a list of four equality
    tests, which is what silently drifted (see the note in defs.inc, and
    PXXVarClear below for what the drift cost). }
  VT_OBJ_FIRST = 7;
  VT_OBJ_LAST  = 10;
  VT_STRING_TAG = 6;
  { MIRRORS defs.inc's VT_INTF_TAG. Deliberately OUTSIDE the object range: an
    interface payload is released through `_Release` in the IMT, not through the
    heap-block protocol that range uses -- and PXXObjRelease would be a silent
    NO-OP on it, because a manual-lifetime Pascal instance fails the [p-8]
    population-tag guard. Its own arm, one line below each range test. }
  VT_INTF_TAG   = 14;
  VT_EMPTY_TAG  = 0;    { MIRRORS defs.inc's VT_EMPTY -- an unassigned slot }
  VT_PROMO_FIRST = 8192;   { promo-block tags ride as a managed AnsiString of the decimal }
  VT_PROMO_LAST  = 8199;

  { A PROMO SLOT (not a variant holding one) is {tag, payload}, two NATIVE
    words, and its heap-tier payload is a managed AnsiString of the decimal --
    the same representation the variant tags above already ride. promocore.pas
    owns this constant; it is repeated here because a builtin unit cannot use
    another one, and a drift would show up as the element walks below silently
    releasing nothing. test_promoint_array_cleanup.pas is what makes that loud:
    it asserts the array does not leak, so a wrong tag fails it rather than
    quietly restoring the leak this was written to fix. }
  PROMO_TAG_HEAP = 1;

  { Header size of the RECORD LAYOUT DESCRIPTOR -- the blob the six walks below
    consume. The format is written down once, in compiler/defs.inc beside
    REC_DESC_HDR_SIZE, which MUST hold the same number: the writer is in the
    compiler and the reader is here, a builtin unit that cannot `use` the
    compiler's own constants, so the two copies are checked by the Makefile row
    `record layout descriptor header size` instead of by the type system.

    Spelled as a constant because the literal it replaces means two different
    things in this one file: `Int64(desc) + 12` is this header size at the six
    member walks, and is BaseKind's own offset in the DYN-ARRAY descriptor
    (kind 2) that PXXDynArrayRelease and PXXDynSetLen walk. A blind
    sed over the literal corrupts every dynamic-array release in the RTL and
    nothing about it looks wrong. }
  PXX_REC_DESC_HDR = 12;

  PXX_OBJ_MAGIC = $505942F1;   { low bits 001 — never an allocator size word }
  { RAW variant of the tag: a refcounted heap block that is NOT a class
    instance (no VMT at +0) — today only pybound_new's {code,recv} pairs.
    Release runs the finalize hook with raw=1 so the hook won't VMT-dispatch. }
  PXX_OBJ_MAGIC_RAW = $505942F9;
  { second RAW flavor: a pyeval closure object — finalized through the same
    hook with rawKind=2 (pylib forwards to pyeval's registry free) }
  PXX_OBJ_MAGIC_RAW2 = $505942E1;
  { A class instance whose DESTRUCTOR HAS ALREADY RUN -- an explicit `.Free`
    (the desugar's Destroy chain, then PXXObjFree), or the rc=0 path below
    starting one. Still a live refcounted instance in every other respect, so
    Retain/Release treat it exactly like PXX_OBJ_MAGIC; the only difference is
    that the finalize hook is told (rawKind 3) not to run the destructor again.
    Without it, Pascal code that frees an object Python also holds would have
    its Destroy run twice: once by Free, once when the last reference drops. }
  PXX_OBJ_MAGIC_DONE = $505942D1;
  { The runtime data layout THIS RTL implements. Twin of defs.inc's
    PXX_RTL_LAYOUT_VERSION — the compiler compares the two when it links this
    unit and refuses a mismatch. Bump BOTH together when a layout changes.
    bug-a-self-host-seed-has-no-versioned-rtl }
  PXX_RTL_LAYOUT_VERSION = 1;
type
  { Finalizer for a dying refcounted object, installed by pylib (which knows
    the container types). p = the object, raw = 1 for a RAW (VMT-less) block.
    Runs after rc hits 0 and before the block is freed; it releases the
    object's children recursively. nil = no finalizer (plain free). }
  TPXXObjFinalize = procedure(objp: Pointer; rawKind: NativeInt);
{$ifdef PXX_CYCLE_GC}
  { The cycle collector's per-type TRAVERSE, installed by pylib beside the
    finalizer (which knows the same container layouts). It visits exactly the
    references the finalizer RELEASES -- through PXXGcVisitObj / PXXGcVisitVar /
    PXXGcWalkFields -- in one of three modes: 0 subtract (read-only), 1 mark
    reachable (read-only), 2 clear (release the child and empty the slot).
    See PXXGcCollect. }
  TPXXGcTraverse = procedure(objp: Pointer; rawKind: NativeInt; mode: NativeInt);
{$endif}

  { System.TFPCHeapStatus -- FPC 3.2.2's exact field list and order
    (rtl/inc/heaph.inc:18), because a record laid out differently is worse than
    an absent one: it compiles and reads the wrong member. FPC types these
    `ptruint`; NativeUInt is our spelling of the same width. }
  TFPCHeapStatus = record
    MaxHeapSize,
    MaxHeapUsed,
    CurrHeapSize,
    CurrHeapUsed,
    CurrHeapFree  : NativeUInt;
  end;
  { System.THeapStatus, Delphi's older record, in fpc's order and widths }
  THeapStatus = record
    TotalAddrSpace, TotalUncommitted, TotalCommitted, TotalAllocated,
    TotalFree, FreeSmall, FreeBig, Unused, Overhead, HeapErrorCode: LongWord;
  end;
var
  { System.ExitCode. FPC declares it in System scope, so it is spelled without
    a unit qualifier anywhere in a program; builtinheap is linked into every
    binary and its interface names resolve bare, which makes this the cheapest
    honest home for it. Semantics, all four measured against FPC 3.2.2
    (feature-pascal-exitcode-finalization-halt):

      Halt(n)          ExitCode := n, then finalizations, then exit(ExitCode)
      Halt             ExitCode := 0 — it is Halt(0), NOT "exit with the
                       current ExitCode". The ticket asserted the latter;
                       `ExitCode := 9; Halt;` proves otherwise.
      falling off main finalizations, then exit(ExitCode)
      a finalization writing ExitCode CHANGES the process exit status — that
                       is the whole erroru.pp idiom: check the recorded code,
                       then zero it so an expected halt(100) exits 0. }
  ExitCode: Longint;

  { System.ErrorAddr -- FPC declares it `ErrorAddr: codepointer = nil`
    (rtl/inc/systemh.inc:680), a writable typed constant in System scope. Same
    reasoning as ExitCode above for living here: builtinheap is linked into
    every binary and its interface names resolve bare.

    We do not yet SET it (no runtime-error path records the faulting address),
    and that is deliberate rather than pending: the erroru.pp idiom the pair
    exists for only ever WRITES it -- `exitcode := 0; erroraddr := nil` -- to
    clear an expected error before the finalization check reads exitcode. A
    reader that wanted a real faulting address would need the runtime-error
    machinery to record one, which is a separate piece of work and is filed as
    such. Declaring it nil-and-writable is honest; declaring it and quietly
    filling it with a plausible-looking value would not be. }
  ErrorAddr: Pointer;

  { Set by pylib's INITIALIZATION section, so it is live for the whole run of
    any NilPy program. Do not go back to installing it from a constructor: it
    used to be set only by pylib/pyeval's CONTAINER constructors (pylist_new,
    pydict_new, pybound_new, bytes, the iterators), and the name is what hid
    that — "object finalize" reads as covering every object, while the
    installation covered lists, dicts, bytes and iterators. A program that
    built user-class instances and never a container therefore ran with this
    nil, and PXXObjRelease freed each instance BLOCK at rc=0 without releasing
    one managed field: 410 MB over 200k constructions, flat at 980 kB the
    moment an unrelated `dummy = [1]` was added. The per-constructor installs
    are kept as a belt on any profile whose unit initialization does not run.
    feature-nilpy-object-reclamation }
  PXXObjFinalizeHook: TPXXObjFinalize;
  PXXObjRevived: Boolean;   { the finalizer found the object alive again: keep it }
{$ifdef PXX_CYCLE_GC}
  PXXGcTraverseHook: TPXXGcTraverse;
{$endif}
{$ifdef PXX_CYCLE_GC}
{ -dPXX_CYCLE_GC: collect REFERENCE CYCLES, the one garbage refcounting cannot
  free (devdocs/developer/garbage-collection-thoughts.md point 4,
  feature-nilpy-cycle-collector). Every object block carries a 24-byte prefix
  linking it into one tracked list; gc.collect() runs CPython's trial deletion
  over that list. Visitors for the traverse hook, by slot shape: }
procedure PXXGcVisitObj(slot: Pointer; mode: NativeInt);   { a word holding an object pointer }
procedure PXXGcVisitVar(slot: Pointer; mode: NativeInt);   { a 16-byte variant slot }
procedure PXXGcWalkFields(inst: Pointer; mode: NativeInt); { a class instance's described fields }
{ Collect unreachable cycles now; answers how many objects were freed. }
function PXXGcCollect: NativeInt;
{ How many objects are tracked (live) right now. }
function PXXGcTracked: NativeInt;
{ gc.enable()/gc.disable(): switch the automatic runs (see PXXGcTick). }
procedure PXXGcEnable(onOff: Boolean);
function PXXGcEnabled: Boolean;
{$endif}
{ System.GetFPCHeapStatus. Reports what this runtime actually knows and
  nothing more -- see the body for which fields are exact on which allocator
  profile, and why the calloc-backed profiles report no reserve rather than a
  plausible-looking one. }
function GetFPCHeapStatus: TFPCHeapStatus;
function GetHeapStatus: THeapStatus;
function PXXObjAlloc(size: NativeInt): Pointer;
function PXXObjAllocRaw(size: NativeInt): Pointer;
function PXXObjAllocRaw2(size: NativeInt): Pointer;
procedure PXXObjRetain(p: Pointer);
{ The result of a Pascal call that returns EITHER one of its arguments OR a
  fresh object (ProcResultFreshOrArg): retain it when it IS that argument, so
  the caller owns exactly one reference either way. }
function PXXObjRetainIfSame(r, a: Pointer): Pointer;
procedure PXXObjRelease(p: Pointer);
procedure PXXObjFree(p: Pointer);
{ Run the Pascal DESTRUCTOR of a class instance whose last NilPy reference just
  dropped -- the one its class RTTI names at +128 (defs.inc RTTI_CLS_SIZE).
  Called by pylib's PyObjFinalize before the managed fields are finalized,
  which is Pascal's own Free order. No-op for a class with no destructor, and
  for a header written by a compiler that predates the slot. }
procedure PXXClassRunDestructor(inst: Pointer);
{ TRUE iff p is a live PXX_OBJ_MAGIC_RAW block -- today that means exactly one
  thing, a pybound_new {code,recv} pair (see the constant's own comment) --
  so this doubles as "is this bare POINTER a bound-method/def-value object",
  usable anywhere only the unwrapped pointer survives (a callable-typed
  parameter boxed as Pointer, not Variant, loses the VType=8 tag that would
  normally answer this question).
  feature-nilpy-callable-value-unified-dispatch }
function PXXObjIsBoundPair(p: Pointer): Boolean;
{ ...and one of the closure objects pyeval makes }
function PXXObjIsClosure(p: Pointer): Boolean;
function PXXObjIsInstance(p: Pointer): Boolean;
{ COM/ARC interface ARC helpers dispatch through the IMT via an indirect call,
  which the ESP (xtensa/riscv32) backends cannot lower yet; ESP has no COM
  interfaces anyway, so exclude them there (their RegisterProc is likewise
  gated in pasparser_*.inc). }
{$ifndef PXX_ESP}
{ An interface VALUE is ONE pointer: the instance (FPC's ABI). The IMT — and so
  the _AddRef/_Release slots — is recovered from the instance's class RTTI blob
  by INTERFACE ID, which every call site knows statically. `p` is the address of
  the interface SLOT (the variable/field), `inst` a bare instance. }
function PXXIntfIMTOf(inst: Pointer; ifaceId: NativeInt): Pointer;
function PXXIntfAddRef(p: Pointer; ifaceId: NativeInt): NativeInt;
function PXXIntfRelease(p: Pointer; ifaceId: NativeInt): NativeInt;
function PXXIntfAddRefRaw(inst: Pointer; ifaceId: NativeInt): NativeInt;
function PXXIntfComIMTOf(inst: Pointer): Pointer;
function PXXIntfAddRefAny(inst: Pointer): NativeInt;
function PXXIntfReleaseAny(inst: Pointer): NativeInt;
procedure PXXIntfAssign(dest, src: Pointer; ifaceId: NativeInt);

{ ---- IInterface / TInterfacedObject: the COM root pair (FPC declares them in
  System) ----
  Declared HERE because builtinheap is pulled for every class-using program and
  is parsed before user declarations — so `TFoo = class(TInterfacedObject, IFoo)`,
  the single most-written FPC/Delphi interface idiom, resolves out of the box
  instead of silently building a parentless class whose ARC dispatch walks a
  garbage IMT slot (bug-pascal-tinterfacedobject-missing-silent-segfault).
  A COM-mode interface with no explicit parent implicitly derives IInterface
  (pasparser_*.inc), which is what reserves IMT slots 0..2 for QueryInterface /
  _AddRef / _Release — ARC releases through slot 2.
  NOTE: a user declaration of either name lands on a LATER UCls row and is
  shadowed by this one (FindUClass is first-match); the shapes are identical to
  FPC's, so that only matters if the user's version diverges from the FPC ABI. }
type
  HResult = LongInt;

  IInterface = interface
    ['{00000000-0000-0000-C000-000000000046}']   { the canonical IUnknown GUID }
    function QueryInterface(constref IID: TGuid; out Obj): HResult;
    function _AddRef: Integer;
    function _Release: Integer;
  end;
  IUnknown = IInterface;

  { ---- IEnumerator / IEnumerable, the NON-GENERIC TObject-based pair ----
    FPC declares these in the System unit (rtl/inc/objpash.inc:273/280), so a
    program sees them with NO `uses` at all -- which is the whole reason they are
    here and not in Classes beside the generic pair. tforin8.pp of the FPC
    testsuite has no uses clause and writes
    `TMyList = class(TInterfacedObject, IEnumerable)`; from Classes it would
    still fail. The generic `IEnumerator<T>` / `IEnumerable<T>` stay in
    lib/rtl/classes.pas and their own note there explains that placement.
    Shapes copied from objpash.inc, including `Reset` and Current typed TObject.

    Trigger for this addition was written down in advance: classes.pas's note
    said "nothing in the corpus references it. Add it when something does."
    Something does. }
  IEnumerator = interface(IInterface)
    function GetCurrent: TObject;
    function MoveNext: Boolean;
    procedure Reset;
    property Current: TObject read GetCurrent;
  end;

  IEnumerable = interface(IInterface)
    function GetEnumerator: IEnumerator;
  end;

  TInterfacedObject = class(TObject, IInterface)
    FRefCount: Integer;
    function QueryInterface(constref IID: TGuid; out Obj): HResult;
    function _AddRef: Integer;
    function _Release: Integer;
    { TObject's Destroy slot, so a descendant's destructor also runs when the
      object is freed through a TObject reference; `virtual` made a new slot }
    destructor Destroy; override;
    property RefCount: Integer read FRefCount;
  end;
{$endif}
function PXXStrUnique(strSlot: Pointer): Pointer;
function PXXStrEq(lenA: NativeInt; srcA: Pointer; lenB: NativeInt; srcB: Pointer): Int64;
function PXXStrCmp3(lenA: NativeInt; srcA: Pointer; lenB: NativeInt; srcB: Pointer): Int64;
procedure PXXStrSetLen(strSlot: Pointer; newLen: NativeInt);
procedure PXXMemMove(dst: Pointer; src: Pointer; n: NativeInt);
procedure PXXMemZero(dst: Pointer; n: NativeInt);
procedure PXXDynSetLen(arrSlot: Pointer; newLen: NativeInt; desc: Pointer);
{$ifdef CPU_XTENSA}
{ Xtensa software integer divide, written for ESP32 classic (LX6) on the
  belief that it "lacks the hardware divide option". It does NOT lack it --
  Espressif's gcc emits quos/rems for esp32 and its assembler accepts them
  (measured 2026-09-28) -- and nothing currently reaches these routines: the
  flag that selects them is a no-op. Correct, unused, and kept pending the
  ticket. bug-a-xtensa-cpu-lx6-is-a-no-op-and-its-premise-is-wrong
  Built from shift/sub/add/
  branch (+ mull for the modulo fixup) — none use the div/mod operators, so they
  cannot recurse into themselves. }
function __pxx_udivsi3(n: LongWord; d: LongWord): LongWord;
function __pxx_divsi3(a: Integer; b: Integer): Integer;
function __pxx_modsi3(a: Integer; b: Integer): Integer;
function __pxx_umodsi3(n: LongWord; d: LongWord): LongWord;
{$endif}
{ Not on BARE ESP: file I/O, managed-element dynarray/record retain/release,
  variant, float formatting. Bare metal, hence PXX_ESP, is now the only profile
  that excludes them — under IDF both ESP ISAs get FreeRTOS's heap and VFS's
  files and compile every body below, which riscv32 has done all along and
  xtensa was wrongly locked out of until 2026-08-27.

  So this is a PROFILE statement, not a platform one: none of these bodies is
  unimplementable on an ESP chip. `file I/O` here means there is no filesystem
  under a bare boot to open. Do not read the list as "ESP cannot do this". }
{$ifndef PXX_ESP}
function PXXStrLoadFile(path: Pointer): Pointer;
procedure PXXRecordRetain(recAddr: Pointer; desc: Pointer);
procedure PXXRecordRelease(recAddr: Pointer; desc: Pointer);
{ The COM-interface half of the same walk, split out because of LOCK DISCIPLINE,
  not because interfaces are a different kind of member: releasing one runs the
  object's destructor chain and a self-locking FreeMem, so it must happen with
  NO heap lock held, while the string/dynarray/record half is emitted under it.
  Codegen therefore calls these two BEFORE EmitAcquireHeapLock and
  PXXRecordRetain/Release inside — the shape PXXClassFinalize already uses for a
  class instance. bug-a-a-record-copy-does-not-retain-an-interface-field }
procedure PXXRecordRetainIntf(recAddr: Pointer; desc: Pointer);
procedure PXXRecordReleaseIntf(recAddr: Pointer; desc: Pointer);
{ Initialize(x) / Finalize(x) over the SAME layout descriptor the scope-exit
  release already walks. The pair exists because scope-exit cleanup only covers
  variables the compiler declared: a record conjured from GetMem is just bytes
  to it, so its AnsiString field holds garbage until something puts it in a
  valid empty state. }
procedure PXXRecordInitialize(recAddr: Pointer; desc: Pointer);
procedure PXXRecordFinalize(recAddr: Pointer; desc: Pointer);
{ ...and the ELEMENT-COUNT form, `Initialize(x, n)` / `Finalize(x, n)`: x is the
  FIRST of n consecutive elements, which is how FPC's own RTL spells it wherever
  the count is not a compile-time constant (cclasses.pas's TFPHashList.Clear is
  `Finalize(FItems^, FCount)`). `elemSize` is the compiler's RecSize for the
  element type, passed in rather than read from the descriptor because the
  descriptor describes the MANAGED MEMBERS and not the record's stride -- an
  unmanaged tail contributes to the stride and appears nowhere in the walk. }
procedure PXXRecordInitializeN(recAddr: Pointer; desc: Pointer; count: NativeInt; elemSize: NativeInt);
procedure PXXRecordFinalizeN(recAddr: Pointer; desc: Pointer; count: NativeInt; elemSize: NativeInt);
procedure PXXDynArrayRelease(arrData: Pointer; desc: Pointer);
function PXXVarBinOp(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt; isCompare: NativeInt): Int64;
function PXXVarNot(dest: Pointer; src: Pointer): Int64;
function PXXVarStrAppend(dest: Pointer; right: Pointer): Int64;
function PXXVarStrAugAdd(dest: Pointer; right: Pointer): Int64;
procedure PXXVarClear(v: Pointer);
{ A variant just filled from a CLASS pointer: a nil one is Python's None and
  retags as VT_EMPTY. Called by every backend's variant fill except x86-64's,
  which does the same test inline. }
procedure PXXVarNilObjIsNone(v: Pointer);
procedure PXXVarReleasePayload(v: Pointer);
procedure PXXVarRetain(v: Pointer);
procedure PXXVarSetIntf(v: Pointer; inst: Pointer);
procedure PXXIntfFromVariant(dest: Pointer; v: Pointer);
procedure PXXPromoRetainOne(p: Pointer);
procedure PXXWriteVariant(v: Pointer);
procedure PXXWriteVariantPy(v: Pointer);
{ Exact 17-significant-digit decimal expansion of a finite non-zero |Double|.
  Exposed so builtin.pas's `Str(F, S)` shares the ONE correct implementation
  rather than carrying its own normalise loop (which disagreed with writeln's
  by a digit). See PxxSciDigits17's own header. }
procedure PxxSciDigits17(value: Double; var mant17: Int64; var decExp: Integer);
{$endif}
{ The program's normal exit path: run the unit finalizations and terminate with
  whatever ExitCode holds AFTERWARDS. Written as Pascal, and called from the
  main body's epilogue instead of a raw exit-syscall emission, so that
  "terminate with the value of a global" needs NO new per-arch emitter — the
  AN_HALT lowering already terminates with a computed value on all six
  backends, and this routine is just a Halt. The finalization runner is
  run-once guarded, so a Halt reached from inside a finalization does not
  re-enter it; it simply exits with the newer code, which is what FPC does. }
procedure PXXExitProcess;
procedure PXXUnhandledExit;
{ TObject.Destroy's DEFAULT body: nothing to do. It exists so slot
  ROOT_VMT_DESTROY is never nil, which is what lets `Free` dispatch Destroy
  VIRTUALLY for every class instead of deciding at parse time from the
  receiver's STATIC type — `b.Free` through a `TBase` reference skipped the
  descendant's Destroy entirely when TBase declared none
  (bug-p-free-through-base-reference-skips-destroy).

  It lives in builtinHEAP rather than in `builtin` because tkClass already pulls
  builtinheap into every class-bearing program, so this costs nothing; putting it
  in `builtin` would have dragged that unit's ~43 KB into every program that
  calls Free. The receiver is spelled `Inst`, not `Self` — it is a plain
  procedure, and the VMT slot is what makes it a method (same convention as
  __pxxTObjectEquals and friends). }
procedure __pxxTObjectDestroy(Inst: Pointer);
{ ===== The code generator's own entry points, and the trap hooks sysutils
  installs =====

  These are builtinheap's ABI with the COMPILER and with sysutils, not private
  helpers: the backend emits calls to PXXDivZero/PXXNilRef/PXXRangeChkI64/... by
  name, and sysutils assigns the *Hook variables to turn each trap into a
  catchable exception. They sat in the implementation section only because
  nothing enforced the boundary -- every importer could see the whole section,
  so an export and a private looked identical from outside. Closing that
  boundary (bug-p-a-units-implementation-section-is-visible-to-its-importers)
  made the difference observable, and every name here is one the unit really
  does export. `__pxxTObjectDestroy` and `PXXExitProcess` above are the same
  kind of name and were already declared correctly; this is the rest of the
  family catching up.

  Safe to export precisely because of the prefix: `PXX`/`__pxx` is not a
  spelling user code writes, so adding these to an AMBIENT unit's interface
  cannot shadow a user's own name -- which is the hazard that keeps the pointer
  aliases (PByte, PInt32, ...) private and unexported. }
type
  TPXXDivZeroProc = procedure;
var
  { Installed at startup by an exception-providing unit (future sysutils-style
    hook) to convert division by zero into a raised, catchable exception —
    mirrors FPC's System.ErrorProc design. Default nil = FPC-without-sysutils
    behavior below. BSS, so nil without any initialization code. }
  PXXDivZeroHook: TPXXDivZeroProc;

type
  TPXXVariantErrorProc = procedure(const msg: AnsiString);
var
  { Installed by sysutils' initialization to turn a failed Variant conversion
    into a raised, catchable EVariantError — the same hook design as
    PXXDivZeroHook, for the same reason: the conversion helpers live in the
    builtin units, which have no exception class to raise, while the unit that
    HAS one cannot be assumed present. Default nil = print-and-halt, which is
    what every one of those sites did unconditionally before. }
  PXXVariantErrorHook: TPXXVariantErrorProc;

var
  { Installed by sysutils' initialization to convert a FAILED `as` DOWNCAST into
    a raised, catchable EInvalidCast — same design as PXXDivZeroHook above.
    Default nil = print-and-halt below.

    The `as` trap used to be a bare Halt(1) emitted inline by the AN_AS_CAST
    lowering: no message, no exit code anyone could read, and — unlike every
    other checked operation in this family — nothing a `try ... except` could
    intercept. A failed safe downcast is the one shape `as` exists FOR, so the
    program that wrote the handler was the program that died silently.
    bug-a-a-failed-as-downcast-dies-silently-and-uncatchably }
  PXXInvalidCastHook: TPXXDivZeroProc;

var
  { Installed by sysutils' initialization to convert a {$Q+} arithmetic
    overflow into a raised, catchable EIntOverflow — same design as
    PXXDivZeroHook above. Default nil = FPC-without-sysutils behavior. }
  PXXOverflowHook: TPXXDivZeroProc;
  { Converts the Variant at p for a reader of an array of const: what = 0 to
    text, 1 to an integer, 2 to a float. Set by PXXVarRecUse, which the compiler
    calls where a Variant goes into such an array: a program that has none keeps
    the conversions out (40 KB on riscv32). }
  PXXVarRecHook: TPXXVarRecProc;

var
  { Installed by sysutils' initialization to convert a {$R+} range violation
    into a raised, catchable ERangeError — third of the hook family. }
  PXXRangeErrorHook: TPXXDivZeroProc;
  { 4th of the family: installed by sysutils to convert a {$I+} Text-I/O
    failure into a raised EInOutError (feature-pascal-io-checks-i-plus). }
  PXXIoErrorHook: TPXXDivZeroProc;

var
  { 5th of the family: installed by sysutils' initialization to turn a nil
    dereference CAUGHT AT THE CALL SITE into a catchable EAccessViolation.
    feature-a-emitted-nil-checks }
  PXXNilRefHook: TPXXDivZeroProc;
  PXXVarTrueIsOne: Boolean;   { set by pylib: True is 1 in Variant arithmetic, as in Python; -1 for Pascal }

procedure PXXDivZero;
procedure PXXVariantError(const msg: AnsiString);
function PXXVarNoValueCmp(left: Pointer; right: Pointer; opTk: NativeInt): Int64;
{$ifndef PXX_ESP}
function PXXVarNoValueOp(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt): Int64;
{$endif}
procedure PXXInvalidCast;
procedure PXXOverflow;
{ {$Q+} checked 64x64 multiply for the 32-bit targets, where the IR lowers the
  operator to a call instead of an inline 128-bit high-half test. }
function PXXMulOvfS64(a, b: Int64): Int64;
function PXXMulOvfU64(a, b: QWord): QWord;
procedure PXXNilRef;
function PXXRangeChkI64(v, lo, hi: Int64): Int64;
function PXXDynIdxChkI64(dataPtr: Pointer; idx: Int64): Int64;
function PXXDynElemChk(dataPtr: Pointer; idx, size: Int64): Pointer;
function PXXStrIdxChkI64(dataPtr: Pointer; idx: Int64): Int64;
function PXXDynLen(srcData: Pointer): NativeInt;
function PXXDynDelNewLen(srcData: Pointer; index: NativeInt; count: NativeInt): NativeInt;
function PXXDynDelFill(destData: Pointer; srcData: Pointer; index: NativeInt; count: NativeInt; elemSize: NativeInt): Pointer;
function PXXDynInsFill(destData: Pointer; srcData: Pointer; index: NativeInt; elemSize: NativeInt): Pointer;
function PXXDynInsArrFill(destData: Pointer; srcData: Pointer; insData: Pointer;
                          index: NativeInt; elemSize: NativeInt): Pointer;
procedure PXXArrayReleaseImmediate(arrData: Pointer; len: NativeInt; baseKind: Integer; baseRecDesc: Pointer);
procedure PXXDynArrayRetainImmediate(arrData: Pointer; len: NativeInt; depth: Integer; baseKind: Integer; baseRecDesc: Pointer);
{$ifndef PXX_ESP}
{ GUARDED TO MATCH THE BODY, which lives inside the {$ifndef PXX_ESP} block
  opened further down -- an unconditional declaration here left it unresolved
  on the ESP profile and NO PROGRAM DECLARING A CLASS would build for
  --esp-profile=bare, on either chip:
    pascal26:2: error: unresolved forward: PXXClassFinalize
  This is the exact failure the comment above PXXRecordZeroManaged warns about
  ("Forward only where the BODY exists"). Moving the forward into the interface
  re-introduced it, because the interface list is not inside the guard. Every
  CALLER is already guarded, so nothing under PXX_ESP loses a symbol it uses. }
procedure PXXClassFinalize(inst: Pointer);
{$endif}
{$ifdef PXX_FREEINSTANCE}
{ TObject.FreeInstance and its dispatch on the RUNTIME class: the tail of
  Free/Destroy in a program where some class overrides FreeInstance. }
procedure PXXFreeInstanceDefault(inst: Pointer);
procedure PXXFreeInstance(inst: Pointer);
{$endif}
{ TObject.AfterConstruction for an object made through a class reference, and
  the VMT's Destroy of a class with a BeforeDestruction }
procedure PXXDispatch(inst: Pointer; var msg);
procedure PXXDispatchDefault(inst: Pointer; var msg);
procedure PXXDispatchStr(inst: Pointer; var msg);
procedure PXXDefaultHandler(inst: Pointer; var msg);
procedure PXXNoHandler(inst: Pointer; var msg);
procedure PXXAfterConstruction(inst: Pointer);
procedure PXXDestroyOuter(inst: Pointer);
{ Run the record Initialize operators of a fresh instance's kind-8 fields
  (base class first), between the VMT stamp and the constructor body. feature-pascal-management-operators-on-a-class-field }
procedure PXXClassInitialize(inst: Pointer);

implementation


type
  { NOT `PWord`. This block is not private -- pxx has no interface/implementation
    visibility boundary (measured 2026-09-02; FPC has one), so every type here is
    visible to every importer, and builtinheap reaches essentially every program.
    Spelled `PWord`, it shadowed the builtin `PWord = ^UInt16` in USER code:
    `PWord(p)^` read eight bytes instead of two and `PWord(p)^ := x` WROTE eight,
    silently, at every -O level. `builtin.pas` already spelled it `PMachineWord`
    for the same reason. See
    bug-p-a-units-implementation-section-is-visible-to-its-importers. }
  PMachineWord = ^NativeInt;  { pointer-sized machine-word access at an arbitrary
                         address: 8 bytes on 64-bit targets, 4 on 32-bit. Must
                         not be ^Int64 — on i386 that writes 8 bytes into a
                         4-byte handle/pointer slot and corrupts its neighbour. }
  PByte = ^Byte;    { byte access at an arbitrary address }
  PInt64 = ^Int64;  { qword access (dyn-array count header at [data-8]) }
  PInt32 = ^Integer; { 32-bit integer access }
  PU16   = ^Word;   { 2-byte access, for UTF-16 code units. NOT `PMachineWord` -- that
                      name is taken above and means ^NativeInt (8 bytes on
                      64-bit), which is the single easiest mistake to make in
                      this file: `PMachineWord(d)^ := unit` compiles, writes eight
                      bytes, and silently clobbers the next three code units. }
  TPXXIntfMethod = function(AInst: Pointer): NativeInt;  { COM/ARC interface IMT
                       slot signature: _AddRef/_Release take only the implicit
                       Self in arg0 and return the new refcount. }

const
  { IMT slots are a fixed 8 bytes wide on every target (the parser lays out
    8-byte slots and the dispatch reads [[iface]+slot*8]); a 32-bit target stores
    its 4-byte code address in the low half. This is NOT SizeOf(Pointer). The fat
    pointer's own fields, by contrast, ARE pointer-sized. }
  IMT_ADDREF_OFF  = 8;    { slot 1 = _AddRef }
  IMT_RELEASE_OFF = 16;   { slot 2 = _Release }

{ Stamp a freshly allocated managed block's KIND word. Phase 1 writes
  "untagged", which every consumer must treat as today's behaviour; the debug
  build writes a witness instead so a free at the wrong base is caught at the
  free rather than as heap corruption later. Defined here, above every
  allocation site, because FPC requires declaration before use where pxx is lax
  — the seed build is the only way this change can be compiled at all. }
procedure PXXHdrInit(base: Int64);
begin
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_LEGACY;
end;

{ Stamp a block's meta word outright. Callers that know what they are building
  use this instead of PXXHdrInit; everything else stays untagged and behaves
  exactly as before. }
procedure PXXHdrSetMeta(base: Int64; meta: Int64);
begin
  PMachineWord(base + PXX_HDR_META)^ := meta;
end;

{ The meta word for a freshly built managed STRING, given the OR of all its
  bytes. Kind stays LEGACY here: a byte string and a NilPy str are the same
  bytes and the same block, and which one it IS depends on the frontend that
  created it — the ASCII flag, by contrast, is a property of the bytes alone and
  is what makes character indexing O(1) for the overwhelmingly common string.
  Computing it costs one OR per byte in a loop that already touches every byte.
  (feature-nilpy-text-string-kind) }
function PXXStrMeta(orAll: Int64): Int64;
begin
  { KNOWN either way: this ran over every byte, so the answer is authoritative
    whichever way it came out. }
  if (orAll and $80) = 0 then
    PXXStrMeta := PXX_KIND_LEGACY or PXX_FLAG_ASCII_KNOWN or PXX_FLAG_ASCII
  else
    PXXStrMeta := PXX_KIND_LEGACY or PXX_FLAG_ASCII_KNOWN;
end;

{ The cached ASCII answer for a managed string handle: 1 = ASCII, 0 = has a byte
  >= $80, -1 = nobody has looked (the caller must scan, and should call
  PXXStrSetAscii with what it finds so the next caller does not).
  Every AnsiString handle in this runtime is a PXXAlloc'd block whose meta word
  PXXHdrInit zeroes, so the read is always of defined memory and an unstamped
  block answers -1 rather than garbage. }
function PXXStrAsciiCached(p: Pointer): Int64;
var meta: Int64;
begin
  if p = nil then begin PXXStrAsciiCached := 1; Exit; end;   { '' is ASCII, CPython's rule }
  meta := PXXHdrMeta(p);
  if (meta and PXX_FLAG_ASCII_KNOWN) = 0 then
  begin
    PXXStrAsciiCached := -1;
    Exit;
  end;
  if (meta and PXX_FLAG_ASCII) <> 0 then PXXStrAsciiCached := 1
  else PXXStrAsciiCached := 0;
end;

{ Record what a scan found, so it happens once per string rather than once per
  index. Safe to call on any managed handle; a nil handle has no header. }
procedure PXXStrSetAscii(p: Pointer; isAscii: Boolean);
var base, meta: Int64;
begin
  if p = nil then Exit;
  base := Int64(p) - PXX_HDR_SIZE;
  meta := PMachineWord(base + PXX_HDR_META)^;
  meta := meta or PXX_FLAG_ASCII_KNOWN;
  if isAscii then meta := meta or PXX_FLAG_ASCII
  else meta := meta and (not PXX_FLAG_ASCII);
  PMachineWord(base + PXX_HDR_META)^ := meta;
end;

{ Forget the cached ASCII answer — the bytes are about to change. }
procedure PXXStrForgetAscii(p: Pointer);
var base, meta: Int64;
begin
  if p = nil then Exit;
  base := Int64(p) - PXX_HDR_SIZE;
  meta := PMachineWord(base + PXX_HDR_META)^;
  PMachineWord(base + PXX_HDR_META)^ :=
    meta and (not (PXX_FLAG_ASCII_KNOWN or PXX_FLAG_ASCII));
end;

{ The meta word of a live handle, or PXX_KIND_LEGACY for nil. }
function PXXHdrMeta(p: Pointer): Int64;
begin
  if p = nil then PXXHdrMeta := PXX_KIND_LEGACY
  else PXXHdrMeta := PMachineWord(Int64(p) - PXX_HDR_SIZE + PXX_HDR_META)^;
end;

{ Block base for a managed handle, and the ONLY thing that may be passed to
  PXXFree for one. Distinct from the refcount address at [p-16], which is a
  different slot now — conflating them is the mistake this change can make
  silently, so both have names. }
function PXXHdrBase(p: Pointer): NativeInt;
{$ifdef PXX_HEAP_DEBUG}
var hdrKind: Int64;
{$endif}
begin
{$ifdef PXX_HEAP_DEBUG}
  { 204 = invalid pointer operation. A bare Halt keeps this free of any I/O
    dependency at this depth in the heap; the halt SITE is the diagnosis —
    whoever called PXXHdrBase computed a handle whose block never came from a
    header initialiser, i.e. an offset is wrong.

    Phase 1 stamped a dedicated magic here; the meta word now carries real data,
    so the check became "is the kind byte a kind we know". Weaker against a wild
    pointer into live data, stronger where it matters: freed memory is $DD
    poison ($DD = 221 > PXX_KIND_MAX), so use-after-free is still caught. }
  if p <> nil then
  begin
    hdrKind := PMachineWord(Int64(p) - PXX_HDR_SIZE + PXX_HDR_META)^ and PXX_KIND_MASK;
    if hdrKind > PXX_KIND_MAX then Halt(204);
  end;
{$endif}
  PXXHdrBase := NativeInt(p) - PXX_HDR_SIZE;
end;

function PXXHdrRC(p: Pointer): NativeInt;
begin
  PXXHdrRC := NativeInt(p) - PXX_HDR_SIZE + PXX_HDR_RC;   { = p - 16, unchanged }
end;

const
{$if defined(PXX_ESP)}
  { THE BARE ESP HEAP SIZE, AND IT IS A KNOB: pass one of
      -dPXX_ESP_HEAP_8K  -dPXX_ESP_HEAP_16K  -dPXX_ESP_HEAP_32K
      -dPXX_ESP_HEAP_128K
    to move it; the default with none of them is 64 KiB. A command-line -d
    DOES reach this unit -- verified 2026-09-18, not assumed, because a
    source-level {$define} does NOT cross unit boundaries and builtin.pas:62
    records a {$ifndef} there that never ran for exactly that reason. The
    measurement: the same bare hello is bss=70,936 plain and bss=21,784 with a
    -d selecting 16 KiB.

    QUANTISED TO POWERS OF TWO ON PURPOSE rather than taking a byte count. A
    define carries no VALUE usable in a const expression -- {$IF} can compare
    one but a Pascal const cannot be a term of it -- so an arbitrary size would
    need a new compiler option and a parser change to inject. Five rungs cost
    nothing and need neither, and a heap arena is not a quantity anyone tunes
    to the byte.

    IT IS A LEVER, NOT THE ANSWER. The arena exists at all because the program
    pulls the heap, and every Pascal program pulls it unconditionally --
    PasInitDefines (paslexer.inc) defines PXX_MANAGED_STRING,
    pasparser_prog.inc:104 turns
    that into needsAnsiRuntime and :199 into needsHeap, which {$H-} cannot
    reach. A program that never allocates should not pay 64 KiB at ALL, and
    that is bug-a-a-pascal-hello-world-is-63kb-after-emission-size-dce, which
    is upstream of this knob rather than competing with it.

    SHRINKING THIS IS SAFE TO GET WRONG, AND ONLY SINCE TODAY. Exhaustion used
    to hang a bare chip silently; PXXHeapExhausted now reports through the
    UART and halts 203. CheckBareImageFitsSram does NOT cover this -- it bounds
    image+stack FIT, not heap ADEQUACY -- so the runtime report is the only
    thing that makes a too-small arena loud. Verified at 8 KiB.
    umbrella-an-esp32-image-is-as-small-as-it-can-be }
  { NOT to be confused with SocNilPyArenaSize. Not to be confused with the
    compiler-side SocNilPyArenaSize (defs.inc), which is a different 64 KiB,
    reserved by the NilPy driver only and zero in a Pascal or C build -- that
    name said "BareArena" until 2026-09-18 and cost a seat a wrong diagnosis.
    This one is the RTL buffer every bare program links. EspArena below is
    sized FROM this constant; do not restate it. }
  {$if defined(PXX_ESP_HEAP_8K)}
  HEAP_ARENA = 8192;
  {$elseif defined(PXX_ESP_HEAP_16K)}
  HEAP_ARENA = 16384;
  {$elseif defined(PXX_ESP_HEAP_32K)}
  HEAP_ARENA = 32768;
  {$elseif defined(PXX_ESP_HEAP_128K)}
  HEAP_ARENA = 131072;
  {$else}
  HEAP_ARENA = 65536;       { default: single 64 KiB static arena }
  {$endif}
{$elseif defined(CPU_WASM32)}
  { MUST equal the WasmArena byte size below. PXXAlloc rounds any request up to
    HEAP_ARENA and then sets HeapEnd := HeapPtr + arena, so a HEAP_ARENA larger
    than the real buffer would hand out a HeapEnd past its end and bump straight
    through it — the 256 MiB default would have done exactly that on a 1 MiB
    arena, reintroducing the corruption this arm exists to remove.
    1 MiB, not "a few": BSS feeds the module's declared minimum memory
    (WasmFinishMemory), builtinheap links into every program, and the wasm32
    lane measured hello-world at (memory 2) = 128 KiB today. 16 pages is
    headroom without taxing every module for space nobody is using. }
  HEAP_ARENA = 1048576;     { 1 MiB static arena; see WasmArena }
{$elseif defined(CPU_XTENSA)}
  { HOSTED XTENSA IS A NO-MMU KERNEL (Gibux on the ESP32-S3): nothing faults
    in lazily, a mapping IS the memory. The 256 MiB chunk below was refused and
    halved to whatever PSRAM was left -- 2 MiB per process, so a shell and a
    three-stage pipeline took the board's 8 MiB. 64 KiB arenas, a further one
    as each fills (they need not be contiguous), and a request over half an
    arena gets its own mapping (PXXAlloc) rather than abandoning the current
    arena's tail. feature-xtensa-heap-grows-in-small-arenas-on-no-mmu }
  HEAP_ARENA = 65536;
{$else}
  HEAP_ARENA = 268435456;   { 256 MiB mmap chunk; anon pages fault in lazily }
{$endif}
{ THE ESP-IDF PROFILE LANDS ON THAT 256 MiB ARM AND IT IS DEAD THERE -- checked
  2026-09-18, because it reads alarmingly and someone will read it again.
  PXX_ESP is defined only from PXX_ESP_BARE (line 18), so an IDF build takes
  neither ESP arm and falls through to the value above. That does NOT mean an
  IDF program asks a chip with no mmap for 256 MiB: the IDF profile redefines
  PXXAlloc to use calloc/free and never calls HeapMmap at all (see :1330), and
  calloc/free resolve to newlib/heap_caps at IDF link time. VERIFIED END TO END
  rather than read: examples/esp32/hello-c3 with a GetMem(p, 1024) added,
  built against ESP-IDF v6.0.1 and booted under the Espressif qemu, printed
  `PXX GetMem returned 0x3fc92f20` -- a real address inside the C3's DRAM heap
  region -- and then ran to completion. A p75 ticket was drafted on the source
  reading alone and withdrawn when that one boot refuted it. }

const
  { Segregated free lists. Every allocation is already rounded up to a multiple of
    8, and the header at [p-8] stores that exact rounded size — so a freed block's
    size class is recoverable on free, and a bin holds blocks of EXACTLY one size.

    That is what makes alloc O(1): pop the head of bin[size], no walk, no
    size-mismatch reuse (first-fit used to hand a 200-byte block to a 16-byte
    request and never split it). Blocks of the same size also end up clustered,
    so locality comes for free — no profiling needed, the size is known at the
    call site.

    Sizes above the cap keep the old single first-fit list, whose walk is now over
    the RARE big blocks only. 64 bins x one word = 512 bytes of BSS, which the
    ESP static-arena build can afford too. }
  HEAP_BIN_MAX   = 512;                     { largest size with its own bin }
  HEAP_LCLASS_COUNT = 48;                   { large size classes (LargeBins) }
  { A request this big (payload) gets a mapping of its own, and free unmaps it:
    the memory goes back to the kernel instead of waiting in a size class for
    a request of its size. x86-64 hosted only (HEAP_DIRECT below), where
    syscall 11 is munmap on every port's translator. }
  HEAP_DIRECT_MIN = 1048576;
  CEN_BIG_MIN    = 65536;                   { -dPXX_ALLOC_BIG traces at or above this }
  { Span at which `rep stosb` starts beating the word loop in PXXMemZero. Swept
    on x86-64 (see the note there); a wrong value costs throughput, never
    correctness -- both arms zero the same bytes. }
  MEMZERO_REP_MIN = 64;
  { Span below which PXXAlloc's bin path zeroes INLINE rather than calling
    PXXMemZero. Not a rival implementation -- purely the call boundary; above it
    PXXMemZero decides everything. Swept on x86-64. }
  ALLOC_INLINE_ZERO_MAX = 64;
  { OR-ed into PXXAlloc's `align` by a caller that writes every byte it will
    ever read, so the reuse paths skip their zeroing. It rides in `align`
    because no allocator body reads that parameter, which makes the flag free:
    a third parameter or a no-zero twin of the body would put a call layer or
    a second copy of the allocator on every allocation. Honoured by the native
    allocator only -- the calloc profiles (ESP-IDF, -dPXX_LIBC_HEAP) zero
    regardless, which is correct, only slower. A caller that sets it owns the
    WHOLE block: on a 32-bit target that includes the high half of every 8-byte
    header field, which PMachineWord does not reach. Callers: PXXStrConcat,
    PXXStrSetLen. }
  PXX_ALLOC_NOZERO = $40000000;
  HEAP_BIN_COUNT = HEAP_BIN_MAX div 8;      { 64: classes 8,16,...,512 }
  { -dPXX_HEAP_DEBUG only: how many freed blocks are held out of the free list
    before one is really reused. Big enough that a dangling read almost always
    lands on poison rather than on a recycled block; small enough that the ring
    is 8 KiB of BSS. }
  HEAP_QUAR_MAX  = 1024;
  HEAP_POISON    = $DD;                     { freed-payload fill byte }

var
  HeapPtr  : Int64;   { next free byte in the current arena (0 = none yet) }
  HeapEnd  : Int64;   { end address of the current arena }
  HeapLow  : Int64;   { lowest arena base ever mapped (0 = none yet) — with
                        HeapHigh, a conservative "is this plausibly one of our
                        heap payloads" range for the PXXObj* guards, which must
                        not deref header words of arbitrary values (a NilPy
                        None sentinel or boxed int reaching a retain would
                        otherwise fault reading [p-8]) }
  HeapHigh : Int64;   { highest arena end ever mapped }
  { Live heap accounting, UNCONDITIONAL -- the census counters above it are
    cumulative (bytes ever handed out) and behind -dPXX_ALLOC_CENSUS, so
    neither could answer `how much is in use right now`, which is what
    System.GetFPCHeapStatus reports. BSS-zeroed, so no initialiser.
    Maintained at ONE site per allocator profile: PXXAlloc rounds `size` at the
    top before any path branches, so a single add there covers bin reuse, the
    large first-fit list and the bump path alike, and PXXFree has the same
    chokepoint after its nil guard. That is why this is six small sites and not
    an accounting layer -- the rounding already funnels every path.
    PXXRealloc needs none: it routes through both, and its shrink case KEEPS
    the block, which is correctly no change. }
  HeapLiveBytes   : Int64;   { payload bytes currently handed out, 8-rounded }
  HeapPeakBytes   : Int64;   { high-water mark of HeapLiveBytes }
  HeapMappedBytes : Int64;   { arena bytes mapped, native profile only (0 elsewhere: a
                               calloc-backed profile does not own the reserve and must
                               not invent a figure for it) }
{$ifndef PXX_ESP_IDF}
  { The native allocator's free lists. Not on the IDF profile, whose PXXAlloc
    and PXXFree are heap_caps calls: there these were 520 bytes of SRAM that
    nothing read, and DCE drops code, not globals (owner 2026-10-12: RAM
    outranks flash on ESP). }
  { The LARGE (> HEAP_BIN_MAX) free blocks, by size class: class c holds
    sizes 512 shl c .. (1024 shl c) - 1 (HeapLClass). One list for all of
    them handed a 600-byte request a 2 MB block whole and walked every large
    block on every miss (perf-heap-large-blocks-first-fit-without-split-or-
    coalesce). 0 = empty. }
  LargeBins : array[0..HEAP_LCLASS_COUNT-1] of Int64;
  { bin[i] holds blocks of exactly (i+1)*8 bytes. BSS-zeroed = all empty. }
  FreeBins : array[0..HEAP_BIN_COUNT-1] of Int64;
{$endif}
{$ifdef PXX_ALLOC_CENSUS}
  { ---- allocation census (-dPXX_ALLOC_CENSUS) ------------------------------
    How much does this program allocate, and of what size? This runtime could
    answer "was it read after free" (-dPXX_HEAP_DEBUG), "who retained it"
    (-dPXX_OBJTRACE) and "what did the compiler infer" (PXXDBG), and could not
    answer that one — so three sessions of
    bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython reached for
    callgrind instead, which is not installed on the box the work happens on
    (and perf is blocked there too: perf_event_paranoid = 4). A share quoted
    from an instrument nobody present can re-run is how that ticket ended up
    ranking its own follow-ups on numbers it could not reproduce.

    BSS-zeroed, so no initialiser and no startup hook. Counters only — there is
    deliberately NO call-site attribution: that needs either a caller tag
    threaded through every entry point or a stack walk, and both change what
    they measure. Sizes plus rates answer the question this was built for. }
  CensusAllocs : Int64;   { PXXAlloc calls }
  CensusFrees  : Int64;   { PXXFree calls }
  CensusBytes  : Int64;   { payload bytes handed out, after 8-rounding }
  CensusReuse  : Int64;   { served from a size bin — the O(1) path }
  CensusList   : Int64;   { served from the large first-fit list }
  CensusBump   : Int64;   { served by bumping the arena (never yet freed) }
  CensusArenas : Int64;   { HeapMmap calls }
  CensusNext   : Int64;   { allocs at which the next report fires; 0 = first }
  CensusBins   : array[0..HEAP_BIN_COUNT-1] of Int64;
{$endif}
{$ifdef PXX_THREADSAFE}
  { A userspace spinlock guarding the allocator state (FreeList/HeapPtr/
    HeapEnd), taken INSIDE PXXAlloc/PXXFree so every entry — a codegen'd call
    site or another helper's internal allocation — is covered. Refcount ops
    use __pxxatomic_* instead of the lock (see PXXStrIncRef & friends).
    BSS-zeroed = free.

    PXX_THREADSAFE, NOT PXX_TS_SOFTLOCK, AND THAT WAS THE BUG — the same
    mis-gating PXXObjRetain's header describes, one layer down and far more
    expensive, because here the unprotected state is the FREE LIST itself.
    x86-64 --threadsafe selects PXX_TS_HARDLOCK, so on the ONE target
    everything is built for these nine sites compiled out and the allocator
    ran with no mutual exclusion at all. The hard lock does not cover the gap:
    it is emitted by the CODEGEN around the tkGetMem/tkFreeMem sites
    (EmitAcquireHeapLock, ir_codegen.inc) and PXXAlloc does not take it — so
    an allocation reached from a Pascal HELPER (PXXObjAlloc -> PXXAlloc, which
    is how every TPyList/TPyDict/tuple is born) held nothing.

    MEASURED 2026-09-14, two threads each building their own container per
    iteration, three runs per row, `--threadsafe` against
    `--threadsafe -dPXX_TS_SOFTLOCK` on the same source:

      list   217 217 139  ->  0 0 0
      tuple  139 217 139  ->  0 0 0
      dict   217 217 217  ->  0 0 0
      int      0   0   0  ->  0 0 0
      str      0   0   0  ->  0 0 0

    int and str are the control and they are clean for a reason that names the
    mechanism: a NilPy int is unboxed and a managed string is allocated by the
    CODEGEN's own emitter, which does hold the hard lock. Only the helper route
    was exposed. rc=217 is `IndexError: list index out of range` on a list
    built three elements long one statement earlier — two threads handed the
    same block — and rc=139 is the free list itself.

    Deadlock: none. Nothing acquires the hard lock while holding this spin
    (this spin lives only in PXXAlloc/PXXFree, which never take the hard lock),
    so the two locks cannot cycle. The nesting hard-then-spin is one-way.
    The magazine fast path (EmitHeapMagTakeGuard) bypasses PXXAlloc entirely
    and is thread-local, so the hot path pays nothing new; -dPXX_NO_HEAP_MAG
    was measured and does NOT change the failure, which is what ruled the
    magazine out as the cause. }
  PXXHeapSpin : Integer;
{$endif}
{$ifdef PXX_HEAP_DEBUG}
  { ===== Debug heap: poison-on-free + quarantine =====
    Build with -dPXX_HEAP_DEBUG. Off by default and entirely inside ifdefs, so
    the shipped allocator is byte-identical without it.

    Why it exists: a use-after-free in this runtime presents as a PLAUSIBLE
    value, never as a fault. PXXAlloc zeroes a reused block, so a dangling read
    sees either zeros or whatever the block's new owner wrote — e.g. a freed
    TPyList whose header words had been recycled into a string, giving
    len() = 1751084129 (ASCII bytes read as an integer). Nothing in that number
    says "freed", which is what made
    bug-nilpy-slice-of-variant-local-returned-is-unusable cost three sessions.

    With this on, a freed payload is filled with $DD and held OUT of the free
    list for HEAP_QUAR_MAX further frees, so the dangling reader sees $DDDD...
    — an obviously absurd value at the point of the read rather than a plausible
    one far away. Two more bugs fall out of the same bookkeeping for free:
    a WRITE after free (the poison is verified when a block leaves quarantine)
    and a DOUBLE free (the payload is already fully poisoned on the way in). }
  HeapQuar      : array[0..HEAP_QUAR_MAX-1] of Int64;   { payload addrs }
  HeapQuarHead  : Integer;                 { index of the OLDEST entry }
  HeapQuarCount : Integer;
  { A report is RECORDED under the allocator lock and EMITTED after it is
    released — formatting a message can touch the heap, and doing that while
    holding the spinlock would deadlock any --threadsafe build. }
  HeapDbgPend   : Integer;                 { 0 none, 1 double free, 2 write-after-free }
  HeapDbgAddr   : Int64;
  { Provenance for a WRITE AFTER FREE, all of it already known at detection and
    formerly discarded. The OFFSET is the useful one: it is relative to the
    payload address, which for a managed block IS the block base, so it reads
    straight off the header map -- 0 is PXX_HDR_META (and the free-list next
    link, which share that word), 8 is PXX_HDR_RC, 16 is PXX_HDR_LEN, and
    >= PXX_HDR_SIZE is the string/array payload. "Someone wrote here" and
    "someone wrote the LENGTH of a freed string" are different bugs. }
  HeapDbgSize   : Int64;                   { the victim's block size }
  HeapDbgOff    : Int64;                   { first byte that was not poison }
  HeapDbgVal    : Int64;                   { the machine word written there }
  { A window of the victim's bytes from the first broken one. The single most
    identifying field measured on this bug so far was a corrupt bin head that
    decoded to `Char` -- the WRITER'S DATA, naming the compiler's own token
    stream in one step. A freer PC says who let go; the payload says who
    scribbled, and the scribbler is the one being hunted. Static storage: this
    path may allocate nothing. }
  HeapDbgBytes  : array[0..15] of Byte;
  HeapDbgNBytes : Integer;
  HeapDbgStack  : array[0..31] of Int64;
  HeapDbgNStack : Integer;
{$endif}
  { A single shared, read-only NUL byte. PChar of an empty managed string (a nil
    handle) returns its address so the C boundary sees a valid empty C string, as
    FPC guarantees — never a nil dereference. BSS-zeroed, so it is always #0. }
  PXXEmptyChar : Char;
{$ifdef PXX_ESP}
  { Static arena as Int64 cells so its base is 8-aligned (payloads sit at
    base+8, also 8-aligned). Handed out once; HeapMmap returns 0 after.

    SIZED FROM HEAP_ARENA, not spelled again. It was `array[0..8191]`, i.e.
    the same 65,536 written a second time in a second unit of measure, with
    nothing tying the two together -- change one and PXXAlloc hands out a
    HeapEnd past the end of the buffer, which is the exact corruption the
    wasm arm's own HEAP_ARENA comment exists to prevent. That arm at least
    carried a hand-checked `{ 131072 * 8 = HEAP_ARENA }`; this one carried no
    note at all. Measured 2026-09-18 while probing the ESP SRAM floor:
    halving the arena needed BOTH lines edited by hand, and editing one is
    silent. Positive control for the derivation: changing HEAP_ARENA alone
    from 65536 to 16384 moves a bare hello's bss 70,936 -> 21,784, exactly
    -49,152. umbrella-an-esp32-image-is-as-small-as-it-can-be }
  EspArena     : array[0..(HEAP_ARENA div 8) - 1] of Int64;
  EspArenaUsed : Integer;
{$endif}
{$ifdef CPU_WASM32}
  { 1 MiB static arena, Int64 cells so the base is 8-aligned. Same shape as the
    ESP arena above, for a different reason: wasm has no mmap to fail, and
    linear memory has NO PAGE PROTECTION -- address 0 is legal and reads as
    zero -- so an unassigned Result here does not fault, it hands out 8, 32,
    56... and silently overwrites the globals at WASM_BSS_BASE once ~1 KB has
    been allocated. The arena must be real storage, not a syscall result.
    Declaring it in BSS is also what makes the memory exist: the backend derives
    the module's declared page count from BSSSize (WasmFinishMemory), and BSS is
    never emitted into the file, so this costs declared address space at
    instantiation and not one byte of .wasm.
    bug-a-heapmmap-has-no-wasm32-arm-so-the-heap-starts-at-address-zero }
  { Sized from HEAP_ARENA rather than restating it -- see the ESP twin above.
    The hand-checked `131072 * 8 = HEAP_ARENA` this replaces was correct, and
    correct-by-inspection is exactly what HEAP_ARENA's own comment says must
    not be relied on for this arm. }
  WasmArena     : array[0..(HEAP_ARENA div 8) - 1] of Int64;
  WasmArenaUsed : Integer;
{$endif}

{$ifdef CPU_WASM32}
{ `external 'wasm'` is not a host module -- the wasm32 backend reads that
  reserved module name as THIS MACHINE and emits the instruction inline instead
  of declaring an import (ir_codegen_wasm32.inc, WasmInstrExtern). So this
  declaration costs no import, and a host that supplies nothing still runs it.

  memory.grow takes a PAGE count and returns the previous SIZE IN PAGES, or -1
  if it could not grow -- not the new size, and not a byte address. Getting
  that backwards yields a heap based inside the memory that was already in use,
  which is the failure this comment exists to prevent. }
function WasmMemoryGrow(pages: Integer): Integer;
  external 'wasm' name 'memory.grow';

{ The wasm arena's base, as one named thing -- the single expression HeapMmap's
  arm goes through. Defined ABOVE its caller, not merely somewhere in the file:
  FPC resolves in source order and the bootstrap seed build is the only thing
  that checks.

  It now grows linear memory rather than handing out the fixed BSS arena. The
  arena stays as the FIRST block, so a program that allocates less than a
  megabyte still never calls memory.grow -- and, more to the point, a host or a
  toolchain that refuses to grow keeps exactly the behaviour it had. Past that,
  each call takes fresh pages.

  Pages are 64 KiB and memory.grow returns the previous size in pages, so the
  base of what it just added is prev * 65536. New pages are ZERO by
  specification, which is what lets PXXAlloc's bump path keep its zero-init
  contract with no memset -- the same reasoning the BSS arena relied on, for
  the same reason.

  -1 on failure is passed straight through, because it is out of bounds on the
  first touch. Returning 0 here would be the bug the note below describes:
  address 0 is legal in linear memory, reads as zero, and has no page
  protection, so an out-of-memory heap would silently overwrite the globals and
  only trap thousands of allocations later. }
function WasmArenaBase(len: Int64): Int64;
var pages, prev: Integer;
begin
  if WasmArenaUsed = 0 then
  begin
    WasmArenaUsed := 1;
    if len <= 1048576 then
    begin
      Result := Int64(@WasmArena[0]);
      Exit;
    end;
  end;
  pages := Integer((len + 65535) div 65536);
  prev := WasmMemoryGrow(pages);
  if prev < 0 then Result := -1
  else Result := Int64(prev) * 65536;
end;
{$endif}

{ Anonymous mmap of len bytes; returns the base address (or the kernel's
  negative errno, which a subsequent access would fault on). }
{ Subtract a block from the live-bytes counter, given its PAYLOAD address.

  One helper rather than three copies because all three allocator profiles
  (native arena, ESP-IDF calloc, -dPXX_LIBC_HEAP calloc) use the identical
  8-byte size header, so the arithmetic is genuinely one thing; duplicating it
  is how the three would drift.

  AND THE NATIVE PROFILE DOES NOT CALL IT -- it carries these four lines inline,
  which is the one deliberate duplication here and it is MEASURED, not assumed.
  8,000,000 alloc/free pairs of 64 bytes, interleaved min-of-5:

      no accounting at all   0.52 s
      inline at the free site 0.55 s   (+5.8%)
      through this helper     0.60 s   (+15.4%)

  So the CALL was roughly two thirds of the whole cost of live accounting, on a
  path whose entire body is a bin pop and a 64-byte zero. The two calloc-backed
  profiles keep the call because a libc/IDF `free()` dwarfs it there and one
  copy is worth more than 3 ns. If you change the arithmetic, change BOTH, and
  re-run the churn row in test_fpc_heap_status.pas -- it is what catches an add
  and a subtract that are not the same quantity.

  The plausibility guard is not defensive padding. PXXFree's own large-block
  arm already carries the comment "or a header we cannot trust", so an
  implausible size is a state this code path expects to see -- and subtracting a
  garbage value would not merely lose the figure, it would make HeapLiveBytes
  negative and every later reading meaningless. Skipping leaves the counter
  reading HIGH, which is the conservative direction for a number whose main
  consumer is a leak check: a missed subtraction shows as a leak that is not
  there, never as a leak concealed. }
procedure HeapDecLive(payloadAddr: Int64);
var sz: Int64;
begin
  if payloadAddr = 0 then Exit;
  sz := PMachineWord(payloadAddr - 8)^;
  if (sz >= 8) and ((sz and 7) = 0) then
    HeapLiveBytes := HeapLiveBytes - sz;
end;

function HeapMmap(len: Int64): Int64;
{$ifdef PXX_ESP}
var
  espZ: Int64;
{$endif}
begin
  { mmap(NULL, len, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0)
    via the raw-syscall intrinsic so every target lowers it natively.
    32-bit targets use mmap2 (offset in pages; 0 either way).

    ONE exhaustive chain with a terminal arm, not a run of independent
    {$ifdef}/{$endif} blocks: as separate blocks a target matching none of them
    fell through to whatever the pre-chain default was -- here nothing at all,
    so Result was NEVER ASSIGNED and the function returned the return slot's
    leftover contents, which on wasm32 read as 0. Same defect and same fix as
    the five PXXSys* chains below (1ea3bdb85); this one is the instance with the
    largest blast radius, because its wrong answer is the base of the heap.

    PXX_ESP is tested FIRST: bare riscv32 defines both PXX_ESP and CPU_RISCV32,
    and the static arena is the arm it wants. }
{$if defined(PXX_ESP)}
  { Static arena: hand out the fixed buffer once (len is HEAP_ARENA here, so
    HeapEnd lines up). A second request means the arena is exhausted -> 0,
    which faults on the next access, signalling out-of-memory.
    Zero it on hand-out: an arena must be zero when PXXAlloc starts bumping
    through it (see the zero-init contract on PXXAlloc). The Linux path gets
    that free from MAP_ANONYMOUS; a static BSS buffer only gets it if startup
    zeroed .bss, which is not this unit's to assume. Once per boot. }
  if EspArenaUsed <> 0 then
    Result := 0
  else
  begin
    EspArenaUsed := 1;
    Result := Int64(@EspArena[0]);
    espZ := 0;
    while espZ < len do
    begin
      PMachineWord(Result + espZ)^ := 0;
      espZ := espZ + SizeOf(NativeInt);
    end;
  end;
{$elseif defined(CPU_WASM32)}
  { wasm32: BSS arena, same shape as PXX_ESP above, with two deliberate
    differences -- both of which are the whole reason this arm exists.

    NO ZEROING. wasm linear memory is zero at instantiation, so PXXAlloc's
    zero-init contract is satisfied for free. The ESP arm cannot assume that
    (it does not know whether startup zeroed .bss); we can. This is the one
    line that differs from the ESP shape and would otherwise read as an
    omission, so: it is deliberate.

    EXHAUSTION RETURNS -1, NOT 0. The ESP arm returns 0 because on that target
    0 faults on the next access and so reports out-of-memory for free. On wasm
    that idiom is precisely the bug -- 0 is a legal address, reads as zero, and
    has no page protection, so returning it hands out a heap that overwrites
    the globals and only traps thousands of allocations later, once the bump
    pointer leaves the declared memory. -1 is out of bounds on the first touch,
    which is the loud failure this target has no other way to produce.

    IT GROWS. WasmArenaBase hands out the fixed BSS arena for the first request
    that fits in it and calls memory.grow for everything after, so this arm is
    no longer a one-megabyte ceiling. That was the half this note reserved for
    the wasm32 lane: the module declaration never blocked growth (the backend
    already writes the no-maximum limits form), only the lack of a way to reach
    memory.grow from Pascal did, and `external 'wasm' name 'memory.grow'` is
    that way. Measured: compiler.pas under WASI trapped in PXXAlloc, three
    frames under EnsureTokCapacity, before this. }
  Result := WasmArenaBase(len);
{$elseif defined(CPUX86_64)}
  { flags = MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE = $4022. NORESERVE because
    the arena is a reservation, not usage: without it Linux's overcommit
    heuristic accounts the whole 256 MiB at map time, and a small guest or a
    swapless router refuses it (the halving retry in PXXAlloc then catches
    it, at the cost of smaller arenas). The BSD, Minix and Windows
    translators drop the bit. bug-a-the-heap-arena-reserves-256-mib-... }
  Result := __pxxrawsyscall(9, 0, len, 3, $4022, -1, 0);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(222, 0, len, 3, $4022, -1, 0);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(192, 0, len, 3, $4022, -1, 0);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(192, 0, len, 3, $4022, -1, 0);
{$elseif defined(CPU_RISCV32)}
  { hosted linux (qemu-user): generic syscall ABI mmap = 222 (byte offset, 0 here).
    prot=PROT_READ|PROT_WRITE=3, flags=MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE. }
  Result := __pxxrawsyscall(222, 0, len, 3, $4022, -1, 0);
{$elseif defined(CPU_XTENSA)}
  { hosted linux (qemu-user). TWO numbers differ from every arm above and BOTH
    were measured under qemu-xtensa 10.2.1, not read off a table:

      mmap2 = 80.  Xtensa has its OWN syscall numbering, the same one that puts
      read at 12 and write at 13 rather than the generic 63/64. Generic 222 --
      the number the riscv32 arm three lines up uses -- is `Unknown syscall 222`
      here; qemu names 80 as mmap2.

      MAP_ANONYMOUS = $800, so flags = MAP_PRIVATE|MAP_ANONYMOUS = $802 = 2050,
      NOT the 34 every other arm passes. Xtensa is one of the architectures with
      non-standard MAP_* values. This is the half that fails QUIETLY-ish: with
      34 the kernel sees MAP_PRIVATE|0x20 with no ANONYMOUS bit, tries to map
      fd -1, and returns EBADF -- a negative errno that PXXAlloc deliberately
      does not check, so it becomes the heap base and faults later.

    Until this arm existed xtensa fell through to the terminal `Result := -1`
    below, which is exactly what it looks like: SIGBUS at $FFFFFFFF on the first
    allocation. No hosted xtensa program that allocated anything had ever run.
    feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle }
  Result := __pxxrawsyscall(80, 0, len, 3, 2050, -1, 0);
{$else}
  { No arm for this target. -1, not 0: every caller reaches this through
    PXXAlloc, which does NOT check the result (deliberately -- on a hosted
    target a failed mmap returns a negative errno and the next access faults),
    so the returned value IS the base of the heap. 0 is the one value that
    fails silently on a target with no page protection, which is how wasm32
    shipped a heap at address zero.

    NOT {$error}, and this was measured rather than assumed: HeapMmap is
    compiled unconditionally -- it is NOT inside {$ifndef PXX_ESP_IDF} -- while
    the ESP-IDF profile redefines PXXAlloc to use calloc/free and never calls
    it. A compile-time refusal here would therefore break every xtensa and
    riscv32 IDF build over a function they do not use, and Track S is a live
    campaign. Terminal arms are chosen by reachability: {$error} where a
    missing arm cannot be reached at run time, a defined failure value where
    the routine is compiled into everything and called by almost nothing. }
  Result := -1;
{$endif}
end;{$ifdef PXX_ESP_IDF}
{ ESP-IDF profile (relocatable .o linked by idf.py): the pxx heap is backed by
  the IDF heap — calloc/free externals resolve to newlib/heap_caps at IDF link
  time. The hosted branch's linux mmap is an ecall that panics FreeRTOS
  (bug-esp-idf-heap-linux-mmap-ecall: any string literal passed to a `string`
  parameter allocates and died in HeapMmap); the bare-metal static arena is
  both tiny and redundant next to the SoC's real heap. calloc keeps PXXAlloc's
  zero-init contract; the same 8-byte size header as the native allocator
  preserves PXXRealloc's copy length.

  TWO THINGS PXXObjPlausible NEEDS, and this branch supplied neither until
  2026-09-24: a HeapLow/HeapHigh envelope, and an 8-aligned handle. With
  HeapLow left at 0, PXXObjPlausible was FALSE FOR EVERY POINTER on ESP, so
  PXXObjRetain/Release were no-ops (no NilPy object was ever reclaimed) and
  PXXObjFree took its unheadered arm and freed handle-8, 24 bytes inside a
  live block. IDF's heap then asserted (tlsf block_next /
  "CORRUPT HEAP: Bad head") on real S3 silicon and under qemu, first seen on
  test/lib_mimic_string_template.npy. Hence the envelope, maintained as the
  PXX_LIBC_HEAP branch does. And heap_caps_aligned_calloc(8, ...) instead of
  calloc: IDF's calloc asks the heap for alignment 4, and the handle is
  base+32, so a 4-aligned block would still fail the (p and 7) test. Plain
  free() releases an aligned block (heap_caps_free; heap_caps_aligned_free
  is deprecated). }
function heap_caps_aligned_calloc(alignment: NativeUInt; n: NativeUInt;
  size: NativeUInt; caps: LongWord): Pointer; external;
procedure free(p: Pointer); external;
{ IDF's own fatal-error door: prints the text, a backtrace, and resets. Used
  for an exhausted heap, which otherwise stored the size header through NIL
  and reported only `StoreProhibited` at address 0 -- a fault with no cause
  attached (test_nilpy_exception_no_leak ran the S3 out of memory that way). }
procedure esp_system_abort(details: PChar); external;

const
  MALLOC_CAP_DEFAULT = $1000;   { esp_heap_caps.h: (1<<12), what calloc uses }

{ No size header on this profile. The native allocator stores the block size
  in 8 bytes below the payload; the IDF heap already records it, and
  heap_caps_get_allocated_size reads it back, so the header was RAM paid twice
  -- 8 bytes on every live pxx block (owner 2026-10-12: RAM outranks flash on
  ESP). The block comes back 8-aligned from heap_caps_aligned_calloc, so the
  payload IS the block. Only this unit ever read the header (HeapDecLive and
  PXXRealloc's copy length); both arms below ask the heap instead. }
function heap_caps_get_allocated_size(p: Pointer): NativeUInt; external;

function PXXAlloc(size: NativeInt; align: Integer): Pointer;
var p: Int64; blk: NativeInt;
begin
  { `(size + 7) and not 7`, not `((size + 7) div 8) * 8`: `div` by a literal is
    strength-reduced only at -O3, so at the -O2 DEFAULT every one of these
    lowered to a 64-bit `idiv` preceded by a zero-check on the constant 8. A
    sampling profile of the real -O2 compiler compiling a zero-byte .npy put
    11.4% of all in-.text samples on the three idivs in this file
    (perf-a-every-npy-compile-still-rebuilds-the-whole-nilpy-runtime). Every
    site is guarded non-negative just above, so mask and shift are exact --
    checked against `div` over 40,001 consecutive values and near 2^63, under
    both pxx and FPC. }
  if size <= 0 then size := 8;
  size := (size + 7) and (not NativeInt(7));
  p := Int64(heap_caps_aligned_calloc(8, 1, NativeUInt(size),
                                      MALLOC_CAP_DEFAULT));   { zeroed: keeps the contract }
  if p = 0 then
    esp_system_abort('pxx: out of memory (ESP-IDF heap exhausted)');
  Result := Pointer(p);
  { The envelope's low end sits 8 below the real block. PXXObjPlausible asks
    for HeapLow + 24 -- the size header plus the 16-byte object header -- and
    with no size header the lowest object's handle is block + 16. Without the
    -8 that one object would fail the test and its retain/release would be
    no-ops, the 2026-09-24 leak again. }
  if (HeapLow = 0) or (p - 8 < HeapLow) then HeapLow := p - 8;
  if p + size > HeapHigh then HeapHigh := p + size;
  { The heap's own block size, the same figure PXXFree subtracts, so both
    sides of HeapLiveBytes are one quantity. }
  blk := NativeInt(heap_caps_get_allocated_size(Pointer(p)));
  { calloc zeroes only what was asked for, and PXXRealloc copies the whole
    block, so slack beyond `size` would carry garbage into the grown block
    where growth code (SetLength) expects zeros. }
  if blk > size then PXXMemZero(Pointer(p + size), blk - size);
  HeapLiveBytes := HeapLiveBytes + blk;
  if HeapLiveBytes > HeapPeakBytes then HeapPeakBytes := HeapLiveBytes;
end;

procedure PXXFree(p: Pointer);
begin
  if p = nil then Exit;
  HeapLiveBytes := HeapLiveBytes - NativeInt(heap_caps_get_allocated_size(p));
  free(p);
end;

function PXXRealloc(p: Pointer; newSize: NativeInt; align: Integer): Pointer;
var np: Pointer; oldSize: NativeInt;
begin
  np := PXXAlloc(newSize, align);
  if p <> nil then
  begin
    { At least the size asked for; the tail beyond it is calloc-zeroed. }
    oldSize := NativeInt(heap_caps_get_allocated_size(p));
    if oldSize > newSize then oldSize := newSize;
    PXXMemMove(np, p, oldSize);
    PXXFree(p);
  end;
  Result := np;
end;
{$else}
{$ifdef PXX_LIBC_HEAP}
{ Debug/diagnosis profile (-dPXX_LIBC_HEAP): back the pxx heap with dynamic
  libc malloc so VALGRIND (memcheck/massif) sees every allocation with its
  stack — the native arena/freelist allocator is invisible to it. Emitting the
  externals flips the ELF writer into dynamic mode (PT_INTERP + DT_NEEDED)
  automatically. Same 8-byte size header as the native allocator, calloc for
  the zero-init contract. HeapLow/HeapHigh become a coarse min/max envelope so
  PXXObjPlausible keeps working. NOT for production: no size-class bins, libc
  lock discipline instead of the pxx one. }
function pxx_libc_calloc(n: NativeUInt; size: NativeUInt): Pointer; cdecl; external 'libc.so.6' name 'calloc';
procedure pxx_libc_free(p: Pointer); cdecl; external 'libc.so.6' name 'free';

function PXXAlloc(size: NativeInt; align: Integer): Pointer;
var p: Int64;
begin
  if size <= 0 then size := 8;
  size := (size + 7) and (not NativeInt(7));
  p := Int64(pxx_libc_calloc(1, NativeUInt(size + 8)));
  if (p = 0) and ((align and PXX_ALLOC_MAYFAIL) <> 0) then
  begin
    Result := nil;
    Exit;
  end;
  PMachineWord(p)^ := size;                             { 8-byte size header }
  Result := Pointer(p + 8);                      { payload }
  if (HeapLow = 0) or (p < HeapLow) then HeapLow := p;
  if p + size + 8 > HeapHigh then HeapHigh := p + size + 8;
  HeapLiveBytes := HeapLiveBytes + size;
  if HeapLiveBytes > HeapPeakBytes then HeapPeakBytes := HeapLiveBytes;
end;

procedure PXXFree(p: Pointer);
begin
  if p = nil then Exit;
  HeapDecLive(Int64(p));
  pxx_libc_free(Pointer(Int64(p) - 8));
end;

function PXXRealloc(p: Pointer; newSize: NativeInt; align: Integer): Pointer;
var np: Pointer; oldSize: NativeInt;
begin
  np := PXXAlloc(newSize, align);
  if np = nil then
  begin
    Result := nil;                          { PXX_ALLOC_MAYFAIL: p is untouched }
    Exit;
  end;
  if p <> nil then
  begin
    oldSize := NativeInt(PMachineWord(Pointer(Int64(p) - 8))^);
    if oldSize > newSize then oldSize := newSize;
    PXXMemMove(np, p, oldSize);
    PXXFree(p);
  end;
  Result := np;
end;
{$else}
{$ifdef PXX_ALLOC_CENSUS}
{ Defined after PXXSysWrite, which is what it writes through. Forward here
  because the trigger is inside PXXAlloc and the printer cannot be. }
procedure PXXCensusReport; forward;
{$ifdef PXX_ALLOC_BIG}
procedure PXXCensusBig(size: NativeInt); forward;
{$endif}
{$endif}

{ ---- out of memory, reported rather than faulted ----

  A DELIBERATE REVERSAL of the decision stated at HeapMmap's terminal arm, and
  it is narrower than that decision was. The comment there says PXXAlloc "does
  NOT check the result (deliberately -- on a hosted target a failed mmap returns
  a negative errno and the next access faults), so the returned value IS the
  base of the heap". That rationale is about targets with NO PAGE PROTECTION,
  where 0 is the value that fails silently -- which is how wasm32 shipped a heap
  at address zero. It does not apply to a hosted target that has a real errno to
  report, and there the cost was two sessions spent on an anonymous SIGSEGV:
  pc in PXXAlloc, `STR r1,[r0]`, r0 = 0xfffffff4 = -12 = -ENOMEM, no diagnostic.
  The terminal `Result := -1` arm keeps its meaning; it now reaches a message
  instead of a fault. }

function PXXSysWrite(fd, buf, count: NativeInt): Int64; forward;

function HeapMmapFailed(p: Int64): Boolean;
{ TEST THE ERRNO RANGE, NEVER THE SIGN, and this is the whole subtlety of the
  fix. The kernel reserves [-4095,-1] for -errno and no successful call may
  land there, but the 32-bit backends widen a syscall return to Int64 by two
  DIFFERENT conventions:

    i386   (ir_codegen386.inc)      errno range sign-extends NEGATIVE; every
                                    other value, INCLUDING a high address with
                                    bit31 set, zero-extends POSITIVE.
    arm32  (ir_codegen_arm32.inc)   `mov r1, r0, asr #31` -- unconditional
                                    sign-extend, so an address >= $80000000
                                    also arrives NEGATIVE.

  So `p < 0` would report out-of-memory for a perfectly good mapping on arm32 --
  the exact target this bug was measured on, in the exact 3.5 GB address space
  where high mappings are ordinary. The range test is correct under both
  conventions, because a sign-extended high address is far BELOW -4095.

  Zero is the other failure and it is not hosted-specific: the wasm/bare arena
  is handed out once and HeapMmap returns 0 afterwards, and 0 is the value the
  terminal arm's comment calls out as the one that fails silently where there is
  no page protection. }
begin
  HeapMmapFailed := (p = 0) or ((p < 0) and (p >= -4095));
end;

const
{$ifdef PXX_ESP}
  { BARE METAL HAS NO mmap, so it must not be named. This arm's arena is the
    fixed EspArena buffer handed out once by HeapMmap's PXX_ESP arm; when it is
    gone there is no second source, and telling a bare user an "mmap failed"
    sends them looking for a syscall their chip does not have. Names the knob
    that actually governs it instead. }
  OOM_MSG = 'pxx: out of memory (bare static heap arena exhausted; HEAP_ARENA)';
{$else}
  OOM_MSG = 'pxx: out of memory (heap arena mmap failed)';
{$endif}

procedure PXXHeapExhausted;
{ Never returns. Writes BYTE AT A TIME through the raw syscall, exactly as
  PXXDbgFlush's reporter does, because the one thing this path must not do is
  allocate: it runs when the allocator has just failed, so `writeln` -- which
  builds a string -- would re-enter PXXAlloc. Any spinlock still held is moot,
  the process is ending.

  203 is FPC's heap-overflow runtime error, so a caller testing ExitCode sees
  the code it would see from FPC rather than a pxx invention. }
var i: Integer; b: Byte; r: Int64;
begin
  r := 0;
{$ifdef PXX_ESP}
  { BARE METAL: the UART0 TX FIFO, not a syscall. PXX_ESP is defined only from
    PXX_ESP_BARE (line 18), so this arm IS the bare profile.

    MEASURED 2026-09-18, and the syscall version produced NOTHING: a bare C3
    program allocating 4 KiB at a time printed `start`, fifteen dots, and then
    stopped dead. 15 * 4096 = 61,440; the sixteenth request exhausted the
    65,536-byte arena, HeapMmap returned 0, and this procedure ran -- writing
    OOM_MSG through PXXSysWrite, which on bare metal reaches no kernel, and
    then halting into the self-loop `Halt` emits on this profile. A chip that
    hangs with no output, on the one failure the allocator is built to report.

    THE SAME DEFECT AND THE SAME FIX AS espassert.pas, whose own comment is
    the precedent: it "COMPILED on both chips and printed NOTHING when the
    assertion fired -- a silent Halt(227), which is the worst possible outcome
    for an assertion", and it resolved to write the FIFO directly because that
    is "what the docs tell every bare user to do and what the RTL should
    therefore do on their behalf". A heap exhaustion is that case exactly.

    $60000000 on both esp32c3 and esp32s3 -- defs.inc says UART0 FIFO is MMIO
    at the same address on both, which is why this needs no per-SoC table. }
  for i := 1 to Length(OOM_MSG) do
    PByte(Int64($60000000))^ := Byte(OOM_MSG[i]);
  PByte(Int64($60000000))^ := 10;
{$else}
  for i := 1 to Length(OOM_MSG) do
  begin
    b := Byte(OOM_MSG[i]);
    r := PXXSysWrite(2, Int64(@b), 1);
  end;
  b := 10;
  r := PXXSysWrite(2, Int64(@b), 1);
{$endif}
  Halt(203);
end;

{ The large size class of a block of sz bytes (sz > HEAP_BIN_MAX): 0 for
  513..1023, 1 for 1024..2047, and so on, the last class taking the rest. }
function HeapLClass(sz: Int64): Integer;
var c: Integer; v: Int64;
begin
  c := 0;
  v := sz shr 10;
  while (v > 0) and (c < HEAP_LCLASS_COUNT - 1) do
  begin
    c := c + 1;
    v := v shr 1;
  end;
  Result := c;
end;

{$ifndef PXX_ESP}
{ A large request rounded up to one of eight sizes per power of two. Kept
  exact, a block that grows step by step (`t := s + x; s := t`) never fits the
  one freed before it: 20000 steps to 380 KB took 3.7 GB, and take a few MB so.
  At most an eighth is lost, on requests of 0.5 KB to 1 MB; ESP keeps them exact. }
function HeapRoundLarge(sz: NativeInt): NativeInt;
var step: NativeInt;
begin
  step := HEAP_BIN_MAX div 8;
  while sz > step * 16 do step := step * 2;
  Result := (sz + step - 1) and (not (step - 1));
end;
{$endif}

function PXXAlloc(size: NativeInt; align: Integer): Pointer;
var
  cur, prev, base, need, arena, i, oldPtr, oldEnd: Int64;
  bin: Integer;
  cls, top: Integer;
{$ifdef PXX_THREADSAFE}
  tsIgnore: Int64;
{$endif}
begin
{$ifdef PXX_THREADSAFE}
  tsIgnore := 0;
  while Integer(__pxxatomic_xchg(@PXXHeapSpin, 1)) <> 0 do
    tsIgnore := tsIgnore + 1;
{$endif}
  if size <= 0 then size := 8;
  size := (size + 7) and (not NativeInt(7));   { round up to 8 -- see the note at PXXAlloc }
{$ifndef PXX_ESP}
  if (size > HEAP_BIN_MAX) and (size < HEAP_DIRECT_MIN) then size := HeapRoundLarge(size);
{$endif}
  HeapLiveBytes := HeapLiveBytes + size;
  if HeapLiveBytes > HeapPeakBytes then HeapPeakBytes := HeapLiveBytes;
{$ifdef PXX_ALLOC_CENSUS}
  CensusAllocs := CensusAllocs + 1;
  CensusBytes := CensusBytes + size;
  if size <= HEAP_BIN_MAX then
    CensusBins[Integer(size shr 3) - 1] := CensusBins[Integer(size shr 3) - 1] + 1;
{$ifdef PXX_ALLOC_BIG}
  { The census's bins stop at HEAP_BIN_MAX, so the allocations that actually
    consume the arenas are the ones it cannot see: on a 32-bit host building
    compiler.pas, 5931 of 19780 allocations are above the top bin and carry
    essentially all of the 4.4 GB. This prints those individually, which turns
    a total into a SEQUENCE -- a doubling series, a repeated constant and a
    slow ramp are three different bugs and the total cannot tell them apart. }
  if size >= CEN_BIG_MIN then PXXCensusBig(size);
{$endif}
{$endif}

  { Free-list nodes are payload addresses; the size header is at [cur-8] and the
    next link is parked in the payload at [cur]. A reused block holds stale bytes,
    so zero the span before handing it back — callers (managed refcount/length
    headers, zeroed dynarray/instance slots) assume fresh memory is zero, exactly
    like a bump block off a fresh mmap page. }

  { O(1) reuse for the common sizes: bin[class] holds blocks of EXACTLY this size,
    so the head is always an exact fit and there is nothing to walk. }
  if size <= HEAP_BIN_MAX then
  begin
    bin := Integer(size shr 3) - 1;
    cur := FreeBins[bin];
    if cur <> 0 then
    begin
      FreeBins[bin] := PMachineWord(cur)^;        { pop }
{$ifdef PXX_ALLOC_CENSUS}
      CensusReuse := CensusReuse + 1;
{$endif}
      { Two arms, and the split is a CALL boundary, not a second zeroing
        algorithm: PXXMemZero owns the policy (it picks word loop vs `rep
        stosb` at MEMZERO_REP_MIN), and this arm exists only because a call to
        it costs more than the whole job for a span of one or two words. The
        loop that used to stand here unconditionally was the real defect --
        it never reached `rep stosb` at ANY size, so the reuse path paid a
        per-byte price that grew without bound. Measured, 3M allocs:
        call-always is 0.91x at 8 bytes and 0.92x at 32 (a real regression,
        old faster in 9 of 9 interleaved rounds) but 1.75x at 256 and 4.53x
        at 2048. }
      if (align and PXX_ALLOC_NOZERO) <> 0 then
      begin
        { the caller writes the block in full -- see PXX_ALLOC_NOZERO }
      end
      else if size <= ALLOC_INLINE_ZERO_MAX then
      begin
        { Four 8-byte stores per turn, by a moving address and a count down:
          the one-word loop with an index re-added per store was ~11
          instructions a word, and every reused instance (a 56-byte Vec3)
          paid it. `size` is a multiple of 8 (rounded above), so PInt64
          stores tile it exactly on 32-bit targets too. }
        i := size;
        while i >= 32 do
        begin
          PInt64(cur)^ := 0;
          PInt64(cur + 8)^ := 0;
          PInt64(cur + 16)^ := 0;
          PInt64(cur + 24)^ := 0;
          cur := cur + 32;
          i := i - 32;
        end;
        while i > 0 do
        begin
          PInt64(cur)^ := 0;
          cur := cur + 8;
          i := i - 8;
        end;
        cur := cur - size;
      end
      else PXXMemZero(Pointer(cur), size);
      Result := Pointer(cur);
{$ifdef PXX_THREADSAFE}
      PXXHeapSpin := 0;
{$endif}
{$ifdef PXX_ALLOC_CENSUS}
      if CensusAllocs >= CensusNext then PXXCensusReport;
{$endif}
      Exit;
    end;
  end
  else
  begin
{$ifdef HEAP_DIRECT}
    if size >= HEAP_DIRECT_MIN then
    begin
      { its own mapping: [size header][payload], page-rounded. Zero, like
        the arena. Freed by munmap in PXXFree. }
      need := (size + 8 + 4095) and (not Int64(4095));
      base := HeapMmap(need);
      if HeapMmapFailed(base) and ((align and PXX_ALLOC_MAYFAIL) <> 0) then
      begin
        HeapLiveBytes := HeapLiveBytes - size;
{$ifdef PXX_THREADSAFE}
        PXXHeapSpin := 0;
{$endif}
        Result := nil;
        Exit;
      end;
      if HeapMmapFailed(base) then PXXHeapExhausted;
      HeapMappedBytes := HeapMappedBytes + need;
      if (HeapLow = 0) or (base < HeapLow) then HeapLow := base;
      if base + need > HeapHigh then HeapHigh := base + need;
      PMachineWord(base)^ := size;
      Result := Pointer(base + 8);
{$ifdef PXX_ALLOC_CENSUS}
      CensusArenas := CensusArenas + 1;
{$endif}
{$ifdef PXX_THREADSAFE}
      PXXHeapSpin := 0;
{$endif}
{$ifdef PXX_ALLOC_CENSUS}
      if CensusAllocs >= CensusNext then PXXCensusReport;
{$endif}
      Exit;
    end;
{$endif}
    { Large blocks: first fit within the request's own size class, then the
      class above, whose every block fits. No further: a block from higher
      up would be handed out WHOLE (nothing splits it), so a request takes
      at most 4x its size and otherwise bumps fresh memory, leaving the big
      block for a big request. }
    cls := HeapLClass(size);
    top := cls + 1;
    if top > HEAP_LCLASS_COUNT - 1 then top := HEAP_LCLASS_COUNT - 1;
    while cls <= top do
    begin
    prev := 0;
    cur := LargeBins[cls];
    while cur <> 0 do
    begin
      if PMachineWord(cur - 8)^ >= size then
      begin
        if prev = 0 then LargeBins[cls] := PMachineWord(cur)^
        else PMachineWord(prev)^ := PMachineWord(cur)^;
{$ifdef PXX_ALLOC_CENSUS}
        CensusList := CensusList + 1;
{$endif}
        { First fit hands out the WHOLE block, which may be larger than asked,
          and PXXFree will subtract its header size -- so count that, not
          `size`. Counting `size` drifted HeapLiveBytes LOW on every oversized
          reuse, past zero after a few (GetFPCHeapStatus then clamps to 0), and
          low is the direction that hides a leak from a mem_alloc check: 50
          kept 1000-byte strings read as 27440 bytes, and 50 forty-byte ones
          as 0, after a phase that had freed larger blocks. }
        HeapLiveBytes := HeapLiveBytes + (PMachineWord(cur - 8)^ - size);
        if HeapLiveBytes > HeapPeakBytes then HeapPeakBytes := HeapLiveBytes;
        { PXXMemZero, not a hand-rolled word loop. The loop that used to be here
          (and in the bin path above) is the SECOND spelling of a primitive this
          unit already exports: PXXMemZero is `rep stosb` on x86-64 and falls
          back to the same word/byte pair everywhere else, so the loop bought
          nothing and cost the reuse path its whole per-byte budget. Measured:
          the pxx/FPC ratio on `b := nil; SetLength(b, N)` grew with N --
          1.32x at 32 bytes, 2.29x at 256, 4.62x at 2048 -- which is the
          signature of a per-BYTE cost, not per-call overhead. }
        if (align and PXX_ALLOC_NOZERO) = 0 then
          PXXMemZero(Pointer(cur), size);
        Result := Pointer(cur);
{$ifdef PXX_THREADSAFE}
        PXXHeapSpin := 0;
{$endif}
{$ifdef PXX_ALLOC_CENSUS}
        if CensusAllocs >= CensusNext then PXXCensusReport;
{$endif}
        Exit;
      end;
      prev := cur;
      cur := PMachineWord(cur)^;
    end;
    cls := cls + 1;
    end;
  end;

  { Bump from the current arena, mapping a new one when it can't fit.

    Zero-init contract — PXXAlloc returns a ZEROED payload on BOTH paths, so a
    caller states one precondition and no more:
      - free-list reuse: explicitly zeroed above (the block holds stale bytes);
      - bump: the payload is virgin arena memory. HeapMmap *produces* a zeroed
        arena (MAP_ANONYMOUS on Linux; the ESP static arena is zeroed on
        hand-out), HeapPtr only ever moves forward, and a freed block never
        comes back this way — it returns through FreeList, which zeroes.
    Anything that changes the bump path (arena reuse, guard bytes, an arena from
    a source that is not zero) must re-produce the guarantee here, not push it
    back onto callers. }
  need := size + 8;                         { 8-byte size header + payload }
{$if defined(CPU_XTENSA) and not defined(PXX_ESP)}
  { A big request gets a mapping of its own and leaves the current arena's
    tail for the small ones (see HEAP_ARENA's xtensa arm). The block is an
    ordinary sized block: free puts it on the free list like any other. }
  if need > HEAP_ARENA div 2 then
  begin
    base := HeapMmap(need);
    if HeapMmapFailed(base) and ((align and PXX_ALLOC_MAYFAIL) <> 0) then
    begin
      HeapLiveBytes := HeapLiveBytes - size;
{$ifdef PXX_THREADSAFE}
      PXXHeapSpin := 0;
{$endif}
      Result := nil;
      Exit;
    end;
    if HeapMmapFailed(base) then PXXHeapExhausted;
    HeapMappedBytes := HeapMappedBytes + need;
    if (HeapLow = 0) or (base < HeapLow) then HeapLow := base;
    if base + need > HeapHigh then HeapHigh := base + need;
    PMachineWord(base)^ := size;
    Result := Pointer(base + 8);
{$ifdef PXX_THREADSAFE}
    PXXHeapSpin := 0;
{$endif}
    Exit;
  end;
{$endif}
  if (HeapPtr = 0) or (HeapEnd - HeapPtr < need) then
  begin
    arena := need;
    if arena < HEAP_ARENA then arena := HEAP_ARENA;
    oldPtr := HeapPtr;
    oldEnd := HeapEnd;
    HeapPtr := HeapMmap(arena);
    { A refused map is retried at half the size, down to 64 KiB and never
      below `need`. Linux's default overcommit heuristic refuses one mapping
      larger than RAM + swap, so on a 256 MB OpenWrt router (no swap) the
      first 256 MiB chunk failed and every program died at its first
      allocation, with nearly all memory free (measured 2026-11-12, OpenWrt
      25.12.6 x86-64 in QEMU). A machine that maps the full chunk never
      enters the loop. }
    while HeapMmapFailed(HeapPtr) and (arena div 2 >= need) and (arena div 2 >= 65536) do
    begin
      arena := arena div 2;
      HeapPtr := HeapMmap(arena);
    end;
    { The check the ticket is about. Without it the -errno BECOMES the heap base
      and the `PMachineWord(base)^ := size` below faults on it. }
    if HeapMmapFailed(HeapPtr) and ((align and PXX_ALLOC_MAYFAIL) <> 0) then
    begin
      { refused, and the caller takes a nil: the current arena's tail stays
        in use for the requests that do fit, and the live count forgets this
        one (it was added above, before anything could fail) }
      HeapPtr := oldPtr;
      HeapEnd := oldEnd;
      HeapLiveBytes := HeapLiveBytes - size;
{$ifdef PXX_THREADSAFE}
      PXXHeapSpin := 0;
{$endif}
      Result := nil;
      Exit;
    end;
    if HeapMmapFailed(HeapPtr) then PXXHeapExhausted;
    HeapEnd := HeapPtr + arena;
    HeapMappedBytes := HeapMappedBytes + arena;   { cold path: once per arena }
{$ifdef PXX_ALLOC_CENSUS}
    CensusArenas := CensusArenas + 1;
{$endif}
    if (HeapLow = 0) or (HeapPtr < HeapLow) then HeapLow := HeapPtr;
    if HeapEnd > HeapHigh then HeapHigh := HeapEnd;
  end;
  base := HeapPtr;
  HeapPtr := HeapPtr + need;
  PMachineWord(base)^ := size;                     { size header }
  Result := Pointer(base + 8);              { payload }
{$ifdef PXX_ALLOC_CENSUS}
  CensusBump := CensusBump + 1;
{$endif}
{$ifdef PXX_THREADSAFE}
  PXXHeapSpin := 0;
{$endif}
{$ifdef PXX_ALLOC_CENSUS}
  { Reported here and not on the reuse paths purely because this one already
    ends the routine; the trigger reads CensusAllocs, which every path bumped.
    Deliberately AFTER the spinlock is released: the printer takes no lock and
    must not run inside one — the same rule PXXDbgFlush's header states, and
    for the same reason (bug-a-threadsafe-plus-heap-debug-hangs-at-runtime). }
  if CensusAllocs >= CensusNext then PXXCensusReport;
{$endif}
end;

{$ifdef PXX_HEAP_DEBUG}
function PXXSysWrite(fd, buf, count: NativeInt): Int64; forward;

{ Emit a pending report. Called with the allocator lock RELEASED — reporting
  formats a message and may itself touch the heap, and doing that under the
  spinlock would deadlock any --threadsafe build against itself. }
const
  { The four report texts as CONSTANTS, indexed in place. They used to be
    assigned into a `msg: string` local, and that local is what hung the
    `--threadsafe -dPXX_HEAP_DEBUG` build: a managed local is finalized on the
    way out, the finalize enters the emitted string-release blob, and that blob
    takes the heap spinlock — which the caller is ALREADY holding, because
    EmitHeapFreeLocked calls PXXFree from inside the locked region and PXXFree
    ends here. One thread, one lock, taken twice: `lock xchg` spins forever.
    The routine's own header already says it must be callable with the
    allocator lock released; on x86-64 the lock is the hand-emitted one, which
    PXXFree cannot see, so the only safe rule is that this routine allocates
    NOTHING. Keep it that way — no managed local, no string temp.
    bug-a-threadsafe-plus-heap-debug-hangs-at-runtime }
  DBG_M1 = 'pxx-heap: DOUBLE FREE of 0x';
  DBG_M2 = 'pxx-heap: WRITE AFTER FREE in 0x';
  DBG_M3 = 'pxx-heap: RETAIN of a FREED object 0x';
  DBG_M4 = 'pxx-heap: RELEASE of a FREED object 0x';
  { Suffix labels for the write-after-free report. Separate constants rather
    than one formatted line for the same reason the four above are: this path
    may allocate NOTHING, so there is no string to build. }
  { A DECREF whose target refcount still reads as poison: the block was freed
    and something is still releasing a handle into it. Caught AT THE WRITE,
    where the HANDLE is known -- the eviction check can only report the victim
    long afterwards, by which time the handle that did it is gone. The object
    path has had this since DBG_M3/M4; strings never did, which is why 26 of
    these were reported as anonymous write-after-frees. }
  DBG_M8 = 'pxx-heap: DECREF of a FREED string 0x';
  { The other direction. No RETAIN of a freed string has been OBSERVED -- every
    one of the 26 arm32 reports was a decrement -- but the two guards in
    PXXStrIncRef/PXXStrDecRef already carry a comment saying they must move
    together, and guarding one arm while leaving the other to prose is how a
    sibling stays broken. It also makes an absence meaningful: with both armed,
    "only decrefs were reported" is a measurement rather than the shape of the
    instrument. }
  DBG_M9 = 'pxx-heap: RETAIN of a FREED string 0x';
  { Kinds 10/11: the dynamic-array half of the same protocol. PXXDynArrayIncRef
    and PXXDynArrayReleaseDepth decrement/increment the SAME [handle-16] slot
    as the string routines and carried NO poison check and no static-floor
    guard, which left them the only unguarded writer of a managed refcount
    once the string and object paths were both instrumented and both silent. }
  { Poor-man's backtrace: gdb on this box has no arm target and the guest
    carries no unwind info anyway, so the report emits RAW STACK WORDS and the
    resolving happens offline against the --map file. A word landing inside the
    code segment is a return address; the rest is noise and is meant to be. }
  DBG_M12 = ' stack=';
  DBG_M13 = '????????';   { the size word is not a plausible block size -- see PXXDbgFlush }
  DBG_M10 = 'pxx-heap: RELEASE of a FREED dynarray 0x';
  DBG_M11 = 'pxx-heap: RETAIN of a FREED dynarray 0x';
  DBG_M5 = '  size=0x';
  DBG_M6 = ' off=0x';
  DBG_M7 = ' val=0x';

procedure PXXDbgPutConst(kind: Integer);
{ One byte at a time out of a string CONSTANT — no managed temp anywhere. }
var i: NativeInt; b: Byte; r: Int64;
begin
  if kind = 1 then
    for i := 1 to Length(DBG_M1) do
    begin b := Byte(DBG_M1[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 2 then
    for i := 1 to Length(DBG_M2) do
    begin b := Byte(DBG_M2[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 3 then
    for i := 1 to Length(DBG_M3) do
    begin b := Byte(DBG_M3[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 5 then
    for i := 1 to Length(DBG_M5) do
    begin b := Byte(DBG_M5[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 6 then
    for i := 1 to Length(DBG_M6) do
    begin b := Byte(DBG_M6[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 7 then
    for i := 1 to Length(DBG_M7) do
    begin b := Byte(DBG_M7[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 8 then
    for i := 1 to Length(DBG_M8) do
    begin b := Byte(DBG_M8[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 9 then
    for i := 1 to Length(DBG_M9) do
    begin b := Byte(DBG_M9[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 10 then
    for i := 1 to Length(DBG_M10) do
    begin b := Byte(DBG_M10[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 11 then
    for i := 1 to Length(DBG_M11) do
    begin b := Byte(DBG_M11[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 12 then
    for i := 1 to Length(DBG_M12) do
    begin b := Byte(DBG_M12[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 13 then
    for i := 1 to Length(DBG_M13) do
    begin b := Byte(DBG_M13[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else
    for i := 1 to Length(DBG_M4) do
    begin b := Byte(DBG_M4[i]); r := PXXSysWrite(2, Int64(@b), 1); end;
end;

{ Hex, high nibble first, no leading-zero suppression so the width is constant
  and greppable. `digits` is how many nibbles to emit. Factored out of
  PXXDbgFlush, which had this loop inline and now needs it four times -- one
  spelling, not five. }
procedure PXXDbgPutHex(v: Int64; digits: Integer);
var i: NativeInt; b: Byte; r: Int64; d: Integer;
begin
  i := (digits - 1) * 4;
  while i >= 0 do
  begin
    d := Integer((v shr i) and 15);
    if d < 10 then b := Byte(48 + d) else b := Byte(87 + d);
    r := PXXSysWrite(2, Int64(@b), 1);
    i := i - 4;
  end;
end;

procedure PXXDbgGrabStack(anchor: Int64);
{ Copy raw words upward from a local's address. The stack grows down, so higher
  addresses are older frames. No unwind is attempted and none is needed: a
  return address is recognised offline by falling inside the code segment. }
var i: Integer;
begin
  HeapDbgNStack := 32;
  for i := 0 to HeapDbgNStack - 1 do
    HeapDbgStack[i] := PMachineWord(anchor + i * SizeOf(Pointer))^;
end;

procedure PXXDbgFlush;
var i: NativeInt; b: Byte; r: Int64; kind: Integer;
begin
  if HeapDbgPend = 0 then Exit;
  kind := Integer(HeapDbgPend);
  HeapDbgPend := 0;
  PXXDbgPutConst(kind);
  PXXDbgPutHex(HeapDbgAddr, SizeOf(Pointer) * 2);
  { A WRITE AFTER FREE carries its provenance; the other three kinds have none
    to carry, and printing empty fields for them would make a grep for `off=`
    match reports that never measured one. }
  { The stale-handle reports carry the victim's SIZE CLASS and nothing else:
    it is the field that JOINS them to the write-after-free rows above, which
    is the tie that was missing between a report naming a handle and a report
    naming a victim. Free to obtain -- the caller is already at the block. }
  if (kind = 8) or (kind = 9) or (kind = 10) or (kind = 11) then
  begin
    { The size word only MEANS anything if the thing we were handed is a real
      block. It is, for a genuinely stale handle whose block is still poisoned
      in quarantine -- that is the case this field exists for, because it JOINS
      these rows to the write-after-free rows by size class. It is NOT, for a
      FABRICATED pointer, and that turned out to be the arm32 case: the reported
      size read 0xdddddddd (the poison itself) and 0x44d95128. Printing those as
      a size class invites exactly the reading they cannot support, so an
      implausible word is reported as unknown instead of as a number.
      Plausible = nonzero, 8-aligned, and not larger than any block this
      allocator hands out in one piece. }
    PXXDbgPutConst(5);
    if (HeapDbgSize > 0) and (HeapDbgSize < $10000000) and
       ((HeapDbgSize and 7) = 0) and (not PXXDbgIsPoisonWord(HeapDbgSize)) then
      PXXDbgPutHex(HeapDbgSize, 8)
    else
      PXXDbgPutConst(13);
  end;
  if ((kind = 10) or (kind = 11)) and (HeapDbgNStack > 0) then
  begin
    PXXDbgPutConst(12);
    for i := 0 to HeapDbgNStack - 1 do
    begin
      if i > 0 then begin b := 32; r := PXXSysWrite(2, Int64(@b), 1); end;
      PXXDbgPutHex(HeapDbgStack[i], SizeOf(Pointer) * 2);
    end;
  end;
  if kind = 2 then
  begin
    PXXDbgPutConst(5); PXXDbgPutHex(HeapDbgSize, 8);
    PXXDbgPutConst(6); PXXDbgPutHex(HeapDbgOff, 8);
    PXXDbgPutConst(7); PXXDbgPutHex(HeapDbgVal, SizeOf(Pointer) * 2);
    { The bytes, hex then ASCII. This is the field that names the WRITER rather
      than the victim: printable text here is the scribbler's own data. }
    if HeapDbgNBytes > 0 then
    begin
      b := 32; r := PXXSysWrite(2, Int64(@b), 1);
      b := 91; r := PXXSysWrite(2, Int64(@b), 1);          { '[' }
      for i := 0 to HeapDbgNBytes - 1 do
      begin
        if i > 0 then begin b := 32; r := PXXSysWrite(2, Int64(@b), 1); end;
        PXXDbgPutHex(Int64(HeapDbgBytes[i]), 2);
      end;
      b := 93; r := PXXSysWrite(2, Int64(@b), 1);          { ']' }
      b := 32; r := PXXSysWrite(2, Int64(@b), 1);
      b := 34; r := PXXSysWrite(2, Int64(@b), 1);          { '"' }
      for i := 0 to HeapDbgNBytes - 1 do
      begin
        b := HeapDbgBytes[i];
        if (b < 32) or (b > 126) then b := 46;             { '.' }
        r := PXXSysWrite(2, Int64(@b), 1);
      end;
      b := 34; r := PXXSysWrite(2, Int64(@b), 1);
    end;
  end;
  b := 10;
  r := PXXSysWrite(2, Int64(@b), 1);
end;

{ TRUE when a whole machine word reads as poison — i.e. the block it came from
  is in quarantine. Used on the object MAGIC word, which is never $DDDD... for
  a live object. }
function PXXDbgIsPoisonWord(w: Int64): Boolean;
var i: Integer; ok: Boolean;
begin
  ok := True;
  for i := 0 to SizeOf(Pointer) - 1 do
    if ((w shr (i * 8)) and 255) <> HEAP_POISON then ok := False;
  PXXDbgIsPoisonWord := ok;
end;

{ The offset of the first byte that is no longer poison, or -1 when the whole
  payload is intact. The offset is the diagnostic: relative to the payload
  address, which for a managed block is the block base, it names the FIELD that
  was written (0 = META and the free-list link, 8 = refcount, 16 = length,
  >= PXX_HDR_SIZE = the data). }
function PXXDbgPoisonFirstBad(addr, sz: Int64): Int64;
var i: Int64;
begin
  i := 0;
  while i < sz do
  begin
    if PByte(addr + i)^ <> HEAP_POISON then
    begin
      PXXDbgPoisonFirstBad := i;
      Exit;
    end;
    i := i + 1;
  end;
  PXXDbgPoisonFirstBad := -1;
end;

{ TRUE when the whole payload still reads as poison. One scan, not two
  spellings of it. }
function PXXDbgPoisonIntact(addr, sz: Int64): Boolean;
begin
  PXXDbgPoisonIntact := PXXDbgPoisonFirstBad(addr, sz) < 0;
end;

{ Poison `addr` and put it in quarantine. Returns the block EVICTED by that
  push (which the caller must really free), or 0 while the ring is filling.
  The caller holds the allocator lock. }
function PXXDbgQuarantine(addr: Int64): Int64;
var sz, vic, vsz, i, bad: Int64; slot: Integer;
begin
  sz := PMachineWord(addr - 8)^;
  { A header we cannot trust (never allocated here, or already corrupted):
    poison only the one word the free list would overwrite anyway. }
  if (sz < 8) or (sz > (HeapHigh - HeapLow)) then sz := 8;

  { Freeing a block that is ALREADY entirely poison means it is still in
    quarantine — i.e. a double free. Report it and drop the second free, which
    is also what stops the ring holding one address twice. }
  if PXXDbgPoisonIntact(addr, sz) then
  begin
    HeapDbgPend := 1;
    HeapDbgAddr := addr;
    PXXDbgQuarantine := 0;
    Exit;
  end;

  vic := 0;
  if HeapQuarCount >= HEAP_QUAR_MAX then
  begin
    vic := HeapQuar[HeapQuarHead];
    { The victim has sat poisoned since it was freed. Anything that changed it
      wrote through a dangling pointer. }
    vsz := PMachineWord(vic - 8)^;
    if (vsz < 8) or (vsz > (HeapHigh - HeapLow)) then vsz := 8;
    bad := PXXDbgPoisonFirstBad(vic, vsz);
    if bad >= 0 then
    begin
      HeapDbgPend := 2;
      HeapDbgAddr := vic;
      { Everything below was already known here and was being discarded. }
      HeapDbgSize := vsz;
      HeapDbgOff  := bad;
      HeapDbgVal  := PMachineWord(vic + bad)^;
      HeapDbgNBytes := 0;
      i := bad;
      while (i < vsz) and (HeapDbgNBytes < 16) do
      begin
        HeapDbgBytes[HeapDbgNBytes] := PByte(vic + i)^;
        HeapDbgNBytes := HeapDbgNBytes + 1;
        i := i + 1;
      end;
    end;
    HeapQuar[HeapQuarHead] := addr;
    HeapQuarHead := HeapQuarHead + 1;
    if HeapQuarHead >= HEAP_QUAR_MAX then HeapQuarHead := 0;
  end
  else
  begin
    slot := HeapQuarHead + HeapQuarCount;
    if slot >= HEAP_QUAR_MAX then slot := slot - HEAP_QUAR_MAX;
    HeapQuar[slot] := addr;
    HeapQuarCount := HeapQuarCount + 1;
  end;

  { Poison AFTER the victim was read out — the two blocks are distinct, but
    doing it in this order keeps the "in quarantine == fully poison" invariant
    the double-free check above relies on. }
  i := 0;
  while i < sz do
  begin
    PByte(addr + i)^ := HEAP_POISON;
    i := i + 1;
  end;
  PXXDbgQuarantine := vic;
end;
{$endif}

{$ifdef PXX_HEAP_DEBUG}
{ The free-list push, WITHOUT the lock — the caller holds it. Exists only for
  the debug heap, which runs a block through quarantine first and then releases
  the EVICTED victim through exactly this code. The default build keeps the
  push inline in PXXFree: a call per free is not worth paying for a facility
  that is off. }
procedure PXXFreePush(addr: Int64);
var
  sz: Int64;
  bin: Integer;
begin
  { The header carries the block's exact (already 8-rounded) size, so its size
    class is recoverable here — that is what lets alloc skip the walk entirely.
    Both pushes are O(1); the next link lives in the payload at [addr]. }
  sz := PMachineWord(addr - 8)^;
  if (sz >= 8) and (sz <= HEAP_BIN_MAX) then
  begin
    bin := Integer(sz shr 3) - 1;
    PMachineWord(addr)^ := FreeBins[bin];
    FreeBins[bin] := addr;
  end
  else if (sz > HEAP_BIN_MAX) and ((sz and 7) = 0) then
  begin
    bin := HeapLClass(sz);                         { large: its size class }
    PMachineWord(addr)^ := LargeBins[bin];
    LargeBins[bin] := addr;
  end;
  { else a header we cannot trust: the block is dropped, not reused. On the
    old single list such a block could never match a request anyway (a size
    below 8) or could hand out memory it does not own (garbage above). }
end;
{$endif}

procedure PXXFree(p: Pointer);
var
  addr, liveSz: Int64;
{$ifdef PXX_HEAP_DEBUG}
  victim: Int64;
{$else}
  sz: Int64;
  bin: Integer;
{$endif}
{$ifdef PXX_THREADSAFE}
  tsIgnore: Int64;
{$endif}
begin
  addr := Int64(p);
  if addr = 0 then Exit;
  { Live accounting, same placement argument as the census line below and one
    more besides: the header is read here rather than in the {$else} arm below,
    because under -dPXX_HEAP_DEBUG that arm does not run (the block goes to
    quarantine instead) and the block is nonetheless no longer the program's.
    Guarded on a PLAUSIBLE header -- the free path already distrusts it, and a
    garbage size must not be allowed to corrupt the counter. Skipping an
    implausible one drifts the figure HIGH, which is the safe direction for a
    number a leak check reads. }
  liveSz := PMachineWord(addr - 8)^;
  if (liveSz >= 8) and ((liveSz and 7) = 0) then
    HeapLiveBytes := HeapLiveBytes - liveSz;
{$ifdef PXX_ALLOC_CENSUS}
  { Counted after the nil guard, so `frees` is comparable with `allocs`: a nil
    free is not a free, and counting it would make live look negative. }
  CensusFrees := CensusFrees + 1;
{$endif}
{$ifdef PXX_THREADSAFE}
  tsIgnore := 0;
  while Integer(__pxxatomic_xchg(@PXXHeapSpin, 1)) <> 0 do
    tsIgnore := tsIgnore + 1;
{$endif}
{$ifdef PXX_HEAP_DEBUG}
  { Poison and quarantine; only the EVICTED block (if any) really goes back on
    the free list. Returns 0 while the ring is still filling. }
  victim := PXXDbgQuarantine(addr);
  if victim <> 0 then PXXFreePush(victim);
{$else}
  { The header carries the block's exact (already 8-rounded) size, so its size
    class is recoverable here — that is what lets alloc skip the walk entirely.
    Both pushes are O(1); the next link lives in the payload at [addr]. }
  sz := PMachineWord(addr - 8)^;
  if (sz >= 8) and (sz <= HEAP_BIN_MAX) then
  begin
    bin := Integer(sz shr 3) - 1;
    PMachineWord(addr)^ := FreeBins[bin];
    FreeBins[bin] := addr;
  end
{$ifdef HEAP_DIRECT}
  else if (sz >= HEAP_DIRECT_MIN) and ((sz and 7) = 0) then
  begin
    { a block with its own mapping (PXXAlloc's HEAP_DIRECT arm; nothing
      else makes a block this big): back to the kernel }
    sz := (sz + 8 + 4095) and (not Int64(4095));
    HeapMappedBytes := HeapMappedBytes - sz;
    sz := __pxxrawsyscall(11, addr - 8, sz, 0, 0, 0, 0);   { munmap; nothing to do if it refuses }
  end
{$endif}
  else if (sz > HEAP_BIN_MAX) and ((sz and 7) = 0) then
  begin
    bin := HeapLClass(sz);                         { large: its size class }
    PMachineWord(addr)^ := LargeBins[bin];
    LargeBins[bin] := addr;
  end;
  { else a header we cannot trust: the block is dropped, not reused. On the
    old single list such a block could never match a request anyway (a size
    below 8) or could hand out memory it does not own (garbage above). }
{$endif}
{$ifdef PXX_THREADSAFE}
  PXXHeapSpin := 0;
{$endif}
{$ifdef PXX_HEAP_DEBUG}
  PXXDbgFlush;                              { lock released — see PXXDbgFlush }
{$endif}
end;

function PXXRealloc(p: Pointer; newSize: NativeInt; align: Integer): Pointer;
var
  addr, oldSize, i, src, dst: Int64;
  np: Pointer;
{$ifdef PXX_THREADSAFE}
  tsIgnore: Int64;
{$endif}
begin
  addr := Int64(p);
  if addr = 0 then
  begin
    Result := PXXAlloc(newSize, align);
    Exit;
  end;
  if newSize <= 0 then newSize := 8;
  newSize := (newSize + 7) and (not NativeInt(7));
  oldSize := PMachineWord(addr - 8)^;
  if newSize <= oldSize then
  begin
    Result := p;                            { shrink/no-op: keep the block }
    Exit;
  end;
  { The block that ends at the bump pointer grows where it is: the bytes
    after it are virgin arena (zero, as PXXAlloc promises), so a buffer that
    keeps growing at the end of the heap -- a string built by appending, a
    vector doubling -- is neither copied nor left behind as a free block
    nothing that size will ask for again. Not under PXX_HEAP_DEBUG, whose
    quarantine and poisoning see a block only through alloc and free. }
{$ifndef PXX_HEAP_DEBUG}
{$ifdef PXX_THREADSAFE}
  tsIgnore := 0;
  while Integer(__pxxatomic_xchg(@PXXHeapSpin, 1)) <> 0 do
    tsIgnore := tsIgnore + 1;
{$endif}
  if (addr + oldSize = HeapPtr) and (HeapEnd - HeapPtr >= newSize - oldSize)
{$ifdef HEAP_DIRECT}
     and (newSize < HEAP_DIRECT_MIN)      { past it, the block must be its own mapping }
{$endif}
     then
  begin
    HeapPtr := HeapPtr + (newSize - oldSize);
    PMachineWord(addr - 8)^ := newSize;
    HeapLiveBytes := HeapLiveBytes + (newSize - oldSize);
    if HeapLiveBytes > HeapPeakBytes then HeapPeakBytes := HeapLiveBytes;
{$ifdef PXX_THREADSAFE}
    PXXHeapSpin := 0;
{$endif}
    Result := p;
    Exit;
  end;
{$ifdef PXX_THREADSAFE}
  PXXHeapSpin := 0;
{$endif}
{$endif}
  np := PXXAlloc(newSize, align);
  if np = nil then
  begin
    Result := nil;                          { PXX_ALLOC_MAYFAIL: p is untouched }
    Exit;
  end;
  dst := Int64(np);
  src := addr;
  i := 0;
  while i < oldSize do                       { oldSize is a multiple of 8 }
  begin
    PMachineWord(dst + i)^ := PMachineWord(src + i)^;
    i := i + SizeOf(NativeInt);              { one machine word per PMachineWord copy —
                                               step 8 dropped every other word on
                                               32-bit (NativeInt=4) }
  end;
  PXXFree(p);
  Result := np;
end;
{$endif}
{$endif}  { PXX_ESP_IDF else: native allocator bodies }

{ System.GetFPCHeapStatus -- FPC's field names, our honest numbers.

  WHAT IS EXACT, AND ON WHICH PROFILE. HeapLiveBytes and HeapPeakBytes are
  maintained at the alloc/free chokepoints on ALL THREE profiles, so
  CurrHeapUsed and MaxHeapUsed are exact everywhere. HeapMappedBytes counts
  arena bytes and is native-only: a calloc-backed profile (ESP-IDF,
  -dPXX_LIBC_HEAP) does not own the reserve and cannot see it.

  SO THE CALLOC PROFILES REPORT NO RESERVE RATHER THAN A GUESS. There,
  CurrHeapSize comes out equal to CurrHeapUsed and CurrHeapFree is 0 -- which
  reads as "this allocator holds exactly what it handed out", the true statement
  available to us. The alternative was to report the process's RSS or some
  arena estimate as though it were our heap, and a number that LOOKS like a
  reserve is worse than an obviously-absent one: it cannot be told from a real
  measurement by anyone reading the record.

  MaxHeapSize is CurrHeapSize because arenas are never unmapped -- the peak
  reserve IS the current reserve. That is a property of this allocator, not a
  simplification, and it stops being true the day an arena is returned. }
function GetFPCHeapStatus: TFPCHeapStatus;
var live, mapped: Int64;
begin
  live := HeapLiveBytes;
  if live < 0 then live := 0;      { a distrusted header skipped a subtraction }
  mapped := HeapMappedBytes;
  if mapped < live then mapped := live;   { calloc profiles: no reserve known }
  Result.CurrHeapUsed := NativeUInt(live);
  Result.MaxHeapUsed  := NativeUInt(HeapPeakBytes);
  Result.CurrHeapSize := NativeUInt(mapped);
  Result.MaxHeapSize  := NativeUInt(mapped);
  Result.CurrHeapFree := NativeUInt(mapped - live);
end;

function GetHeapStatus: THeapStatus;
var f: TFPCHeapStatus;
begin
  f := GetFPCHeapStatus;
  Result.TotalAddrSpace := LongWord(f.CurrHeapSize);
  Result.TotalUncommitted := 0;
  Result.TotalCommitted := 0;
  Result.FreeSmall := 0;
  Result.FreeBig := 0;
  Result.Unused := 0;
  Result.Overhead := 0;
  Result.HeapErrorCode := 0;
  Result.TotalAllocated := LongWord(f.CurrHeapUsed);
  Result.TotalFree := LongWord(f.CurrHeapFree);
end;

{ THE ESP LEAN DYNAMIC-ARRAY ARM WAS DELETED HERE, 2026-09-21, AND IT WAS NEVER
  BOUND. It declared a second PXXDynSetLen with the same signature as the shared
  one below, so on any build with PXX_ESP defined two were visible at once and
  the compiler's own `duplicate definition ... the later body wins` warning
  fired. The later body is the shared one below, so ESP has been using the
  shared implementation since June and this arm bound nothing.

  IT WAS NOT FREE, AND THE COST WAS NOT THE AMBIGUITY. A losing duplicate is
  still EMITTED but never REGISTERED as a proc body, so DceOwnerOf answers < 0
  for every call site inside it and the DCE pass classifies those calls as
  `called from unowned code` -- a root. DCE drops only REGISTERED bodies, so the
  orphan could never be dropped AND it rooted everything it called, which was
  the whole allocator core via PXXDynArrayReleaseEsp. Measured on an empty bare
  program at pin v414: code 11348 -> 848 B on xtensa and 14044 -> 336 B on
  riscv32, live bodies 12 (8872 B) -> 2 (150 B).

  SRAM IS UNCHANGED -- data+bss is 67464 B either way, on both chips. The win is
  flash, not memory, and that is the lesser resource here; the SRAM floor is
  HEAP_ARENA and is filed separately.

  Deleting rather than guarding, because the shared body is a strict superset:
  for unmanaged elements its baseKind falls through to baseRecDesc := nil and
  the retain/release become no-ops, so it does what this arm did, plus the
  managed elements this arm's own comment said ESP could not do.
  bug-s-three-different-pxxdynsetlen-bodies-are-visible-at-once-on-every-esp-isa }

{ Managed-string constructor: allocate a [refcount:8][length:8][data][nul]
  block and copy len bytes from src. Returns the data pointer (base+PXX_HDR_SIZE) or
  nil for an empty string. Called from the emitted runtime shim
  (AnsiStrFromLiteralAddr); the shim holds the heap lock in threadsafe mode.
  Raw pointers only — this code IS the string runtime, so it must not use
  managed strings itself. }
function PXXStrFromLit(len: NativeInt; src: Pointer): Pointer;
var
  base, s, d, i, orAll, b: Int64;
begin
{$ifdef PXX_NILPY_STR}
  { NilPy string model (decide-nilpy-none-str-representation): a zero-length
    NilPy string is a REAL block, so nil goes back to meaning only None and
    `"" is None` stops answering True. The define is set only for a NilPy
    compilation, so a Pascal program -- the self-host binary included --
    compiles the `len <= 0` arm below and keeps FPC's collapse untouched BY
    CONSTRUCTION rather than by audit. }
  if len < 0 then
{$else}
  if len <= 0 then
{$endif}
  begin
    Result := nil;
    Exit;
  end;
  base := Int64(PXXAlloc(len + PXX_HDR_SIZE + 1, 8));   { +1 = nul terminator }
  PMachineWord(base + PXX_HDR_RC)^ := 1;      { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := len;   { length }
  d := base + PXX_HDR_SIZE;
  s := Int64(src);
  i := 0;
  orAll := 0;
  while i < len do
  begin
    b := PByte(s + i)^;
    PByte(d + i)^ := b;
    orAll := orAll or b;         { free: this loop already touches every byte }
    i := i + 1;
  end;
  PByte(d + len)^ := 0;         { nul terminator }
  PXXHdrSetMeta(base, PXXStrMeta(orAll));
  Result := Pointer(d);
end;

{ The bytes PXXAlloc actually handed out for a block, which is where the spare
  capacity for an in-place append comes from: PXXAlloc stores its (8-rounded)
  size in a word immediately below the payload it returns, and a string's block
  base IS that payload. No header change -- adding a capacity field would move
  PXX_HDR_SIZE and therefore every codegen offset for length and refcount. }
function PXXStrAllocSize(h: Pointer): Int64;
begin
  if h = nil then PXXStrAllocSize := 0
{$ifdef PXX_ESP_IDF}
  { No size word on the IDF profile (see its PXXAlloc): the heap holds the
    block size. Missing this reader was a heap corruption on real C3 silicon
    (rv32-f, 2026-10-13): an in-place append trusted the TLSF header word as
    its capacity and wrote string bytes over the next block's metadata. The
    caller must only ask for an APPENDABLE block, i.e. a real heap block. }
  else PXXStrAllocSize := Int64(heap_caps_get_allocated_size(Pointer(Int64(h) - PXX_HDR_SIZE)));
{$else}
  else PXXStrAllocSize := PMachineWord(Int64(h) - PXX_HDR_SIZE - 8)^;
{$endif}
end;

{ The ASCII answer for the RESULT of an append, given what the destination
  block already knew and the OR of the appended bytes. The append loop touches
  every appended byte anyway, so the cached answer can be MAINTAINED across a
  growth instead of dropped — which is the whole reason PXX_FLAG_ASCII_KNOWN
  exists, and dropping it made an accumulated all-ASCII string report
  IsAscii=false (bug-a-in-place-append-loses-the-ascii-kind-flag-on-growth).

  The truth table, and why each row is the only sound one:
  - an appended byte >= $80 makes the result definitely non-ASCII whatever the
    old block said, so the answer is KNOWN and the ASCII bit clear;
  - otherwise the result's ASCII-ness is exactly the old block's, INCLUDING
    "unknown" (both bits clear). Unknown must stay unknown: inventing ASCII for
    a block nobody scanned is the wrong-and-fast error test_managed_block_meta
    pins. }
{ ---- word-at-a-time block copy ------------------------------------------
  Every copy loop in this runtime moved ONE BYTE per iteration. Measured on
  uforth's core.fr suite (callgrind, 12.1e9 Ir): PXXAlloc + PXXStrFromLit +
  PXXFree = 28.5% and the pure copy routines another ~13%, on a workload whose
  remaining 2.28x-vs-CPython the ticket had already established is allocation
  and copy churn rather than any one pole.
  bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython

  ALIGNMENT IS NOT OPTIONAL HERE. ARM32 faults on an unaligned word access and
  the 32-bit targets generally may; so the word loop runs only when BOTH ends
  are machine-word aligned, and the byte loop is the tail and the fallback. In
  practice the aligned case is the common one: a string's data sits at
  base + PXX_HDR_SIZE with PXX_HDR_SIZE = 24 and base 8-aligned, so string-to-
  string copies qualify — but `d + lenA` in a two-segment concat does not
  unless lenA happens to be a multiple of the word size, which is exactly why
  each segment asks for itself rather than the routine asking once.
  Steps by SizeOf(NativeInt), never a literal 8: a hardcoded step copied every
  other word on 32-bit once already. }
function PXXWordStep: Int64;
begin
  PXXWordStep := SizeOf(NativeInt);
end;

{ Are both ends word-aligned, and is there enough to be worth the setup? }
function PXXWordCopyOk(d: Int64; s: Int64; n: Int64): Boolean;
begin
{$ifdef CPUX86_64}
  { x86 loads and stores a word at any address, so the alignment question does
    not arise -- only whether a whole word is left to move. Refusing the word
    loop on a misaligned pair here cost every Copy() of a byte array at an odd
    offset an 8x slower byte loop, for nothing. }
  PXXWordCopyOk := n >= SizeOf(NativeInt);
{$else}
{$ifdef CPU_I386}
  PXXWordCopyOk := n >= SizeOf(NativeInt);
{$else}
  PXXWordCopyOk := (n >= SizeOf(NativeInt)) and
                   (((d or s) and (SizeOf(NativeInt) - 1)) = 0);
{$endif}
{$endif}
end;

{ The high bit of every byte in a machine word — the word-wise form of the
  `orAll and $80` test PXXStrMeta does, so an ASCII scan folded into a word
  copy answers exactly what the byte loop answered.

  A CONST, not a function, and the difference was measured: this was an
  eight-iteration `m := (m shl 8) or $80` loop in a function called once per
  PXXBlockCopy, and a gdb-sampled profile of uforth put 5.1% of the program's
  ENTIRE runtime inside it — the fifth-hottest routine in a 134-routine profile,
  more than the whole compiled body of uforth.py. The loop was not folded and
  could not be: it loads and stores `m` and `i` through memory eight times, and
  our IR does not constant-fold a loop. bug-a-pxxhighbits-recomputes-a-compile-
  time-constant-in-a-loop.

  Keyed on CPU64/CPU32, which the lexer predefines for every target, rather than
  on a list of target names — the ENUMERATION is what goes stale, and a mask one
  word too wide is a silently wrong ASCII verdict rather than a build error. The
  32-bit value is deliberately only 4 bytes: PMachineWord on a 32-bit target reads 4
  bytes, and a hardcoded 8-byte step in this same routine already copied every
  other word once. }
const
{$ifdef CPU64}
  PXX_HIGH_BITS = Int64($8080808080808080);
{$else}
  PXX_HIGH_BITS = Int64($80808080);
{$endif}

{ Copy n bytes forward, words first. Returns the OR of every byte COLLAPSED to
  the one bit PXXStrMeta looks at: $80 when any byte had its high bit set, else
  0. Callers that do not want the scan simply ignore the result. }
function PXXBlockCopy(d: Int64; s: Int64; n: Int64): Int64;
{ The loop runs on MACHINE-WORD locals. The parameters stay Int64 (a dozen
  callers pass Int64 addresses), but a loop counted, compared and OR-ed in Int64
  on a 32-bit target pays a register pair and a carry for every step of a copy
  whose every address and length fits a word -- measured on i386 in the
  commit that introduced this comment.
  The loop bound is a machine-word limit, not `i + w <= nn`: integer + is
  typed Int64, so that test was a 64-bit add and compare per word on a 32-bit
  target (riscv32: ~25 instructions of a ~40-instruction iteration). Each
  word is read once into v, stored and OR-ed from there. }
var dd, ss, nn, i, w, lim, v, acc: NativeInt;
begin
  dd := NativeInt(d);
  ss := NativeInt(s);
  nn := NativeInt(n);
  acc := 0;
  i := 0;
  w := SizeOf(NativeInt);
{$ifdef CPUX86_64}
  { a long one: the processor's own block move, and the words OR-ed four at a
    time; what is left goes through the loops below }
  if nn >= 256 then
  begin
    v := NativeInt(__pxxblockmove(dd, ss, nn));
    lim := nn - 32;
    while i <= lim do
    begin
      acc := acc or PMachineWord(ss + i)^ or PMachineWord(ss + i + 8)^ or
             PMachineWord(ss + i + 16)^ or PMachineWord(ss + i + 24)^;
      i := i + 32;
    end;
  end;
{$endif}
  if PXXWordCopyOk(d, s, n) then
  begin
    lim := nn - w;
    while i <= lim do
    begin
      v := PMachineWord(ss + i)^;
      PMachineWord(dd + i)^ := v;
      acc := acc or v;
      i := i + w;
    end;
  end;
  if (Int64(acc) and PXX_HIGH_BITS) <> 0 then acc := $80 else acc := 0;
  while i < nn do
  begin
    v := PByte(ss + i)^;
    PByte(dd + i)^ := v;
    acc := acc or v;
    i := i + 1;
  end;
  if (acc and $80) <> 0 then PXXBlockCopy := $80 else PXXBlockCopy := 0;
end;

function PXXStrAppendAsciiBits(oldMeta: Int64; orAll: Int64): Int64;
begin
  if (orAll and $80) <> 0 then
    PXXStrAppendAsciiBits := PXX_FLAG_ASCII_KNOWN
  else
    PXXStrAppendAsciiBits := oldMeta and (PXX_FLAG_ASCII_KNOWN or PXX_FLAG_ASCII);
end;


procedure PXXStrAppend(strSlot: Pointer; srcB: Pointer; lenB: NativeInt);
var
  h, oldLen, newLen, rc, need, want, base, d, s2, i: Int64;
  orAll, oldMeta: Int64;
  newH: Pointer;
begin
  if strSlot = nil then Exit;
  if lenB <= 0 then Exit;
  h := PMachineWord(strSlot)^;
  if h = 0 then
  begin
    PMachineWord(strSlot)^ := Int64(PXXStrFromLit(lenB, srcB));
    Exit;
  end;
  oldLen := PMachineWord(h - 8)^;
  rc := PMachineWord(h - 16)^;
  newLen := oldLen + lenB;
  need := PXX_HDR_SIZE + newLen + 1;          { +1 = nul terminator }
  oldMeta := PXXHdrMeta(Pointer(h));
  orAll := 0;

  { IN PLACE: sole owner, this code allocated the block's spare capacity (so
    the size word below it means what we think), and that capacity is enough.
    The capacity is read LAST, only for an APPENDABLE block: a static literal
    has no allocator size at all, and on the IDF profile asking the heap about
    one is asking about a .rodata address. }
  if (rc <= 1) and ((oldMeta and PXX_FLAG_APPENDABLE) <> 0) and
     (PXXStrAllocSize(Pointer(h)) >= need) then
  begin
    d := h + oldLen;
    orAll := PXXBlockCopy(d, Int64(srcB), lenB);
    PByte(h + newLen)^ := 0;
    PMachineWord(h - 8)^ := newLen;
    { The bytes changed, but not unknowably: carry the answer forward rather
      than forgetting it. }
    PMachineWord(h - PXX_HDR_SIZE + PXX_HDR_META)^ :=
      (oldMeta and (not (PXX_FLAG_ASCII_KNOWN or PXX_FLAG_ASCII))) or
      PXXStrAppendAsciiBits(oldMeta, orAll);
    Exit;
  end;

  { GROW: ask for double what is needed, so a loop of appends reallocates a
    logarithmic number of times instead of every iteration. That doubling is
    the whole difference between O(n) and O(n^2) for `s += c`; without it an
    exact-fit block is full again on the very next append. }
  want := need * 2;
{$if defined(PXX_ESP_BARE) or defined(PXX_ESP_IDF)}
  { ESP (either profile; PXX_ESP here means bare only): the slack is capped at 16 KB. Doubling a 100 KB string asked for
    200 KB of a ~200 KB heap. Below the cap a string still doubles, so a
    short string never carries more slack than its own size (a flat 16 KB
    would cost every short string appended once and kept in a list). A PC
    keeps doubling: untouched capacity is virtual memory there. }
  if need > 16384 then want := need + 16384;
{$endif}
  base := Int64(PXXAlloc(want, 8));
  PXXHdrInit(base);
  { Stamp APPENDABLE: this block, and only a block from here, carries spare
    capacity the size word describes. The ASCII bits are filled in below, once
    the appended bytes have been OR'd — the old half's answer comes from
    oldMeta, so the copy does not have to rescan what was already known. }
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_LEGACY or PXX_FLAG_APPENDABLE;
  PMachineWord(base + PXX_HDR_RC)^ := 1;
  PMachineWord(base + PXX_HDR_LEN)^ := newLen;
  d := base + PXX_HDR_SIZE;
  { the old half's ASCII answer comes from oldMeta, so its copy discards the
    scan; only the appended half's bytes are new information }
  PXXBlockCopy(d, h, oldLen);
  orAll := PXXBlockCopy(d + oldLen, Int64(srcB), lenB);
  PByte(d + newLen)^ := 0;
  PMachineWord(base + PXX_HDR_META)^ := PXX_KIND_LEGACY or PXX_FLAG_APPENDABLE or
                                 PXXStrAppendAsciiBits(oldMeta, orAll);
  newH := Pointer(d);
  PMachineWord(strSlot)^ := Int64(newH);
  PXXStrDecRef(Pointer(h));
end;

{ Append another managed string. The length is in the source's own header, so
  the caller only has to produce the handle. A nil or empty source is a no-op,
  which is what makes `s := s + t` safe for an unset t without the backend
  emitting a branch for it. }
procedure PXXStrAppendStr(strSlot: Pointer; srcH: Pointer);
var len: Int64;
begin
  if srcH = nil then Exit;
  len := PMachineWord(Int64(srcH) - 8)^;
  if len <= 0 then Exit;
  PXXStrAppend(strSlot, srcH, len);
end;

{ Append one character, passed by CODE rather than by address: a backend has the
  char in a register and would otherwise have to spill it somewhere addressable
  to hand over a pointer. The byte to copy is this routine's own local. }
procedure PXXStrAddStr(var s: AnsiString; const x: AnsiString);
begin
  PXXStrAppend(@s, Pointer(x), Length(x));
end;

{ s := old + x, where old holds the string s had before x was computed: when s
  still has it, old lets go and s is appended to in place. }
procedure PXXStrAddHeld(var s, old: AnsiString; const x: AnsiString);
begin
  if Pointer(s) <> Pointer(old) then s := old;
  old := '';
  PXXStrAppend(@s, Pointer(x), Length(x));
end;

procedure PXXStrAddChar(var s: AnsiString; c: Char);
var b: Byte;
begin
  b := Ord(c);
  PXXStrAppend(@s, @b, 1);
end;

procedure PXXStrAppendChar(strSlot: Pointer; chCode: NativeInt);
var b: Byte;
begin
  b := Byte(chCode and 255);
  PXXStrAppend(strSlot, @b, 1);
end;

{ PChar/PAnsiChar of a managed string: the handle is already the NUL-terminated
  data pointer when non-empty, but an empty managed string is a nil handle. FPC
  guarantees PChar('') is a valid pointer to a static #0 byte (never nil), so a
  C/PAL call f(PChar(s)) on an empty s must not dereference nil. Substitute the
  shared empty #0 byte's address in that case. }
function PXXPCharOf(p: Pointer): Pointer;
begin
  if p = nil then
    Result := @PXXEmptyChar
  else
    Result := p;
end;

{ Managed-string concatenation: allocate a fresh block holding srcA[0..lenA)
  followed by srcB[0..lenB), nul-terminated. Returns the data pointer or nil
  for an empty result. Called from the AnsiStrConcatAddr shim under the heap
  lock. Raw pointers only. }
function PXXStrConcat(lenA: NativeInt; srcA: Pointer; srcB: Pointer; lenB: NativeInt): Pointer;
{ Machine-word locals: lengths and addresses, for the reason PXXBlockCopy's
  header gives. }
var
  total, base, d, s, i, orAll, b: NativeInt;
begin
  total := lenA + lenB;
  if total <= 0 then
  begin
    Result := nil;
    Exit;
  end;
  { Unzeroed: every byte of the block is written below, so zeroing it first
    was pure cost -- on i386 it was a third of `t = s + "!"` with a 2000-byte
    s. What "every byte" takes: the header's high halves on a 32-bit target,
    and the payload's LAST 8 bytes (terminator plus round-up padding) stored
    before the copy lands on the front of them. The payload is
    roundup8(total + 1) bytes, so that word starts at total rounded down. }
  base := Int64(PXXAlloc(total + PXX_HDR_SIZE + 1, 8 or PXX_ALLOC_NOZERO));   { +1 = nul terminator }
{$ifdef CPU32}
  PInt32(base + PXX_HDR_META + 4)^ := 0;
  PInt32(base + PXX_HDR_RC + 4)^ := 0;
  PInt32(base + PXX_HDR_LEN + 4)^ := 0;
{$endif}
  PMachineWord(base + PXX_HDR_RC)^ := 1;        { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := total;   { length }
  d := base + PXX_HDR_SIZE;
  PInt32(d + (total and not Int64(7)))^ := 0;
  PInt32(d + (total and not Int64(7)) + 4)^ := 0;
  { one word per iteration where the ends allow it, byte tail otherwise, and
    the ASCII scan folded in — see PXXBlockCopy. Each segment asks for itself:
    `d + lenA` is only word-aligned when lenA happens to be a multiple of the
    word size. }
  orAll := PXXBlockCopy(d, Int64(srcA), lenA);
  orAll := orAll or PXXBlockCopy(d + lenA, Int64(srcB), lenB);
  PByte(d + total)^ := 0;       { nul terminator }
  PXXHdrSetMeta(base, PXXStrMeta(orAll));
  Result := Pointer(d);
end;

function PXXStrConcatN(pairs: Pointer; count: NativeInt): Pointer;
{ A whole `a + b + c ...` chain in one allocation (the riscv32 codegen
  flattens it): `pairs` is count (len, src) word pairs, each term already
  decomposed the way PXXStrConcat's operands are. The block is exact-size --
  the same allocation and header as PXXStrConcat -- so a result stored in a
  long-lived string holds no spare capacity. Machine-word locals, for the
  reason PXXBlockCopy's header gives. }
var
  total, base, d, orAll, n, pp, pe: NativeInt;
begin
  total := 0;
  pp := Int64(pairs);
  pe := pp + count * 2 * SizeOf(Pointer);
  while pp < pe do
  begin
    total := total + PMachineWord(pp)^;
    pp := pp + 2 * SizeOf(Pointer);
  end;
  if total <= 0 then
  begin
    Result := nil;
    Exit;
  end;
  base := Int64(PXXAlloc(total + PXX_HDR_SIZE + 1, 8));   { zeroed: header high halves, padding }
  PMachineWord(base + PXX_HDR_RC)^ := 1;
  PMachineWord(base + PXX_HDR_LEN)^ := total;
  d := base + PXX_HDR_SIZE;
  orAll := 0;
  pp := Int64(pairs);
  while pp < pe do
  begin
    n := PMachineWord(pp)^;
    orAll := orAll or PXXBlockCopy(d, PMachineWord(pp + SizeOf(Pointer))^, n);
    d := d + n;
    pp := pp + 2 * SizeOf(Pointer);
  end;
  { the nul terminator is the zeroed byte at d }
  PXXHdrSetMeta(base, PXXStrMeta(orAll));
  Result := Pointer(base + PXX_HDR_SIZE);
end;

{ ---- UTF-16 string runtime (feature-unicodestring-model) ----

  A wide string is the SAME managed block as an AnsiString: 24-byte header,
  refcount at -16, byte length at -8, handle = block + PXX_HDR_SIZE. Only two
  things differ, and both are here rather than spread through the ARC paths:
  the data is 2-byte code units, and the terminator is a 2-byte NUL.

  The header length stays a BYTE count on purpose. It is what makes
  PXXStrIncRef/DecRef, PXXBlockCopy, the free path and every backend's
  retain/release blob work on a wide string with no second arm -- the exact
  "sibling arm" cost the stride objection predicted and that keeping bytes in
  the header avoids. Length() halving it is a FRONTEND lowering off the
  string's ELEMENT type, not a runtime tag lookup.

  No ASCII flag is stamped. PXX_FLAG_ASCII means "no byte >= $80", which for
  UTF-16 is true of any ASCII text and says nothing useful, while
  PXXStrAsciiCached's contract is about BYTE positions equalling CHARACTER
  positions -- false here for every string. Leaving it unset means "unknown",
  which is the honest answer and the one every consumer already handles. }

{ ESP-IDF: the byte I/O primitives go through newlib's POSIX read/write, which
  IDF's VFS services (fd 0/1/2 are the console UART). There is no kernel under
  FreeRTOS, so the raw-syscall arms below would be an `ecall`/`syscall` trap
  there -- a Guru Meditation, not an error return. BARE has neither newlib nor
  a VFS and keeps its own story (no stdout; UART is MMIO in user code).
  The Pascal names are prefixed so they cannot shadow the Read/Write intrinsics.
  bug-a-nilpy-on-cross-targets-four-remaining-walls (a Python `print` on an
  ESP32 printed nothing: it lowers to IR_WRITE, which ended here). }
{ PXX_ESP_IDF, NOT `PXX_PLATFORM_ESP and not bare`. Those two read alike and
  differ on exactly one configuration: `--platform=esp` on a HOSTED target,
  which test_platform_defines builds on x86-64 to check the define set. There
  is no IDF there to resolve `putchar`, so the spelling below decided whether
  that program ran or died at startup with `undefined symbol: putchar`.
  PXX_ESP_IDF is defined only for the ESP ISAs (paslexer.inc) and exists
  because the HEAP arm made this identical mistake with `calloc` (tstate
  test-core regression at b358) -- the guard was already written, in the right
  place, and this arm used the other spelling. }
{$ifdef PXX_ESP_IDF}{$define PXX_IDF_STDIO}{$endif}
{$ifdef PXX_IDF_STDIO}
function PXXIdfPosixRead(fd: Integer; buf: Pointer; count: Integer): Integer; cdecl; external name 'read';
function PXXIdfPosixWrite(fd: Integer; buf: Pointer; count: Integer): Integer; cdecl; external name 'write';
function PXXIdfPutchar(c: Integer): Integer; cdecl; external name 'putchar';
function PXXIdfGetchar: Integer; cdecl; external name 'getchar';

{ pxx's own 64-bit divide for riscv32 on IDF, one out-of-line copy of each,
  called by name by the codegen for an Int64/QWord div or mod instead of
  inlining its ~55-instruction long division at every site (IREmitNodeRISCV32's
  64-bit pair path). NOT libgcc's __divdi3 family, which every IDF image
  happens to link: pxx does not depend on libgcc (owner ruling 2026-10-13).
  The codegen's zero check runs first, so b <> 0 here, and the arguments come
  in the word order the codegen already sets up: a in a0:a1, b in a2:a3,
  wantMod in a4 (one routine per signedness, so no wrapper per operator).
  Both operands fitting 32 bits -- the common case -- is one divu/remu; the
  rest is the codegen's own restoring long division in inline asm (~20
  instructions a bit; the same loop written in Pascal took ~150, because
  every 64-bit shift and compare goes through the frame), so nothing in
  here reaches back into a 64-bit divide. riscv32 only: no other target's
  codegen calls these. }
{$ifdef CPU_RISCV32}
function PXXUDivMod64(a, b: QWord; wantMod: Boolean): QWord;
var alo, ahi, blo, bhi, rlo, rhi: LongWord;
begin
  alo := LongWord(a); ahi := LongWord(a shr 32);
  blo := LongWord(b); bhi := LongWord(b shr 32);
  { ALL the dividing is in asm. A Pascal `LongWord(a) div LongWord(b)` here
    would be typed 64-bit and call this routine again -- on IDF it recursed
    until the task watchdog fired. Both operands within 32 bits: one
    divu/remu. Otherwise the codegen's inline core (EmitUDivMod64RISCV32):
    the dividend t0:t1 doubles as the quotient, the remainder builds in
    t2:t3. }
  asm
    lw t0, alo
    lw t1, ahi
    lw a0, blo
    lw a1, bhi
    or t5, t1, a1
    bne t5, zero, udm_long
    remu t2, t0, a0
    divu t0, t0, a0
    addi t3, zero, 0
    j udm_done
  udm_long:
    addi t2, zero, 0
    addi t3, zero, 0
    addi t4, zero, 64
  udm_loop:
    srli t5, t0, 31
    add t0, t0, t0
    srli t6, t1, 31
    add t1, t1, t1
    or t1, t1, t5
    srli t5, t2, 31
    add t2, t2, t2
    or t2, t2, t6
    add t3, t3, t3
    or t3, t3, t5
    bltu t3, a1, udm_nosub
    bne t3, a1, udm_sub
    bltu t2, a0, udm_nosub
  udm_sub:
    sltu t5, t2, a0
    sub t2, t2, a0
    sub t3, t3, a1
    sub t3, t3, t5
    ori t0, t0, 1
  udm_nosub:
    addi t4, t4, -1
    bne t4, zero, udm_loop
  udm_done:
    sw t0, alo
    sw t1, ahi
    sw t2, rlo
    sw t3, rhi
  end;
  if wantMod then Result := (QWord(rhi) shl 32) or rlo
  else Result := (QWord(ahi) shl 32) or alo;
end;

{ Signed: divide the magnitudes; the quotient is negative when the signs
  differ, the remainder takes the dividend's sign (Pascal truncates toward
  zero). Low(Int64) has no positive counterpart, but its QWord negation is
  the right magnitude, 2^63. }
function PXXIDivMod64(a, b: Int64; wantMod: Boolean): Int64;
var ua, ub: QWord; neg: Boolean;
begin
  if a < 0 then ua := QWord(0) - QWord(a) else ua := QWord(a);
  if b < 0 then ub := QWord(0) - QWord(b) else ub := QWord(b);
  Result := Int64(PXXUDivMod64(ua, ub, wantMod));
  if wantMod then neg := a < 0 else neg := (a < 0) <> (b < 0);
  if neg then Result := -Result;
end;
{$endif}

{ fd 0/1/2 ARE NOT POSIX FDS UNDER IDF. esp_libc's picolibc_init opens the
  console and stores WHATEVER fd open() returned in its stdin/stdout streams,
  so `write(1, ...)` finds no VFS entry and answers EBADF -- measured
  2026-09-19 under gdb: esp_vfs_write(fd=1, "Aurora", 6) = -1 while IDF's own
  log flushed to fd 0. So the standard streams go through the libc STREAMS,
  by function only: putchar per byte. stdout is LINE-buffered, so a newline
  flushes it. NOT fflush(NULL): this picolibc takes the lock of the NULL
  stream (__flockfile) and load-faults -- measured the same evening. The one
  gap is a final line with no newline, which stays in the buffer when the task
  ends. Any other fd is a real VFS fd from open(). }
function PXXIdfStdWrite(buf: Pointer; count: Integer): Integer;
var i, r: Integer; p: PByte;
begin
  p := PByte(buf);
  for i := 0 to count - 1 do
  begin
    r := PXXIdfPutchar(p[i]);
    if r < 0 then begin Result := -1; Exit; end;
  end;
  Result := count;
end;

procedure PXXIdfVTaskDelete(task: Pointer); cdecl; external name 'vTaskDelete';

{ The END of a program under IDF. app_main is a FreeRTOS task, not a process:
  there is nothing to exit to, and the old ending -- a busy self-loop --
  starves the idle task until the task watchdog and then the interrupt
  watchdog fire and the chip REBOOTS, replaying the program (measured
  2026-09-19). Deleting the calling task is exactly what IDF's own main_task
  does when app_main returns. The codegen calls this by name, after the
  finalizers and before its park, so the park stays as the fallback if this
  unit is absent. (No flush: see PXXIdfStdWrite for why fflush(NULL) cannot
  be used here.) }
procedure PXXIdfTaskEnd;
begin
  PXXIdfVTaskDelete(nil);
end;

function PXXIdfStdRead(buf: Pointer; count: Integer): Integer;
var n, c: Integer; p: PByte;
begin
  p := PByte(buf);
  n := 0;
  while n < count do
  begin
    c := PXXIdfGetchar;
    if c < 0 then Break;            { EOF: what was read so far, 0 = EOF }
    p[n] := Byte(c);
    Inc(n);
    if c = 10 then Break;           { a line at a time, as a tty read returns }
  end;
  Result := n;
end;
{$endif}

function PXXSysRead(fd, buf, count: NativeInt): Int64;
begin
{$if defined(PXX_IDF_STDIO)}
  if fd = 0 then Result := PXXIdfStdRead(Pointer(buf), Integer(count))
  else Result := PXXIdfPosixRead(Integer(fd), Pointer(buf), Integer(count));
{$elseif defined(CPUX86_64)}
  Result := __pxxrawsyscall(0, fd, buf, count);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(3, fd, buf, count);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(3, fd, buf, count);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(63, fd, buf, count);
{$elseif defined(CPU_RISCV32)}
  Result := __pxxrawsyscall(63, fd, buf, count);   { hosted linux (qemu-user) }
{$elseif defined(CPU_XTENSA)}
  { Track S's call, made 2026-08-29: 12 is __NR_read in XTENSA'S OWN table,
    measured under qemu-xtensa — not the generic numbering riscv32 uses two
    arms up, where read is 63. The previous `Result := 0` was the pre-chain
    default inherited by every unnamed target, and as that comment warned, 0
    here reads as EOF: a hosted xtensa program saw every file as empty and no
    error was raised. Bare/IDF xtensa never reaches this — the ESP PAL owns
    file I/O there.
    feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle }
  Result := __pxxrawsyscall(12, fd, buf, count);
{$else}
  { No arm. -1 is the POSIX failure value; a fall-through 0 would report EOF. }
  Result := -1;
{$endif}
end;


{$ifdef CPU_WASM32}
{ wasm has no syscall instruction, so the host is reached through an IMPORT —
  and `external 'lib' name 'sym'` already carries exactly the module/field pair
  a wasm import needs (ProcLibrary / ProcExtName). The wasm32 backend lowers
  this declaration to `(import "wasi_snapshot_preview1" "fd_write" ...)`. }
function __wasi_fd_write(fd: NativeInt; iovs: Pointer; iovsLen: NativeInt;
                         nwritten: Pointer): NativeInt;
  external 'wasi_snapshot_preview1' name 'fd_write';
{$endif}

function PXXSysWrite(fd, buf, count: NativeInt): Int64;
{$ifdef CPU_WASM32}
var iov: array[0..1] of Integer; nw: Integer;
{$endif}
begin
{$if defined(PXX_IDF_STDIO)}
  if (fd = 1) or (fd = 2) then Result := PXXIdfStdWrite(Pointer(buf), Integer(count))
  else Result := PXXIdfPosixWrite(Integer(fd), Pointer(buf), Integer(count));
{$elseif defined(CPU_WASM32)}
  { One iovec: [ptr, len]. WASI returns an ERRNO, not a byte count — the count
    is written to *nwritten — so the two are not interchangeable and a caller
    reading the return value as a length would get 0 on success. }
  iov[0] := Integer(buf);
  iov[1] := Integer(count);
  nw := 0;
  if __wasi_fd_write(fd, @iov[0], 1, @nw) = 0 then Result := nw
  else Result := -1;
{$elseif defined(CPUX86_64)}
  Result := __pxxrawsyscall(1, fd, buf, count);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(4, fd, buf, count);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(4, fd, buf, count);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(64, fd, buf, count);
{$elseif defined(CPU_RISCV32)}
  Result := __pxxrawsyscall(64, fd, buf, count);   { hosted linux (qemu-user) }
{$elseif defined(CPU_XTENSA)}
  { As in PXXSysRead, and the same call: 13 is __NR_write in xtensa's own
    table (measured), NOT the 64 riscv32 uses two arms up. The previous
    `Result := 0` meant "wrote nothing, successfully", which is why a hosted
    WriteLn emitted its string through the inline syscall in codegen and then
    silently dropped the newline PXXWriteNL sends through here. }
  Result := __pxxrawsyscall(13, fd, buf, count);
{$else}
  { No arm. See PXXSysOpenRO. }
  Result := -1;
{$endif}
end;

{$ifdef PXX_ALLOC_CENSUS}
{ ---- allocation census report (-dPXX_ALLOC_CENSUS) -------------------------
  One block to stderr each time the allocation count reaches the next power of
  two. Geometric and not a fixed stride on purpose, and the reason is that
  there is no exit hook to report from: the program's last line is emitted by
  CODEGEN (EmitExit), not by this runtime, so a census that only printed at the
  end would need a change outside this file. Doubling thresholds mean the last
  report is always within 2x of the true total, a short program still gets one,
  a long one gets a growth CURVE rather than a single number — and a program
  that segfaults leaves its census behind, which a report-at-exit would not.

  Read it as: `live` is allocs minus frees, so a flat live with a climbing
  allocs is churn and a climbing live is retention. `reuse` versus `bump` says
  whether the free lists are doing their job. The size histogram is where the
  churn actually is.

  ALLOCATES NOTHING, and that is a hard requirement rather than tidiness: this
  runs from inside PXXAlloc, so an allocation here would re-enter the allocator,
  and a managed string temp would be finalized on the way out into the release
  blob which takes the heap lock. That is the hang PXXDbgFlush's header
  documents (bug-a-threadsafe-plus-heap-debug-hangs-at-runtime); the rules are
  the same here. Digits go out one byte at a time out of a local, and the label
  text is indexed in place out of constants.

  Cost when the define is OFF is zero — every counter and every trigger is
  inside the ifdef, so the shipped allocator is unchanged.
  bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython }
const
  CEN_HDR   = 'pxx-census: allocs=';
  CEN_FREE  = ' frees=';
  CEN_LIVE  = ' live=';
  CEN_BYTES = ' bytes=';
  CEN_REUSE = ' reuse=';
  CEN_LIST  = ' list=';
  CEN_BUMP  = ' bump=';
  CEN_AREN  = ' arenas=';
  CEN_SIZES = 'pxx-census: sizes';
  CEN_BIG   = 'pxx-big: ';
  CEN_BIGAT = ' at alloc ';

procedure PXXCensusPut(kind: Integer);
{ One byte at a time out of a string CONSTANT — no managed temp anywhere. }
var i: NativeInt; b: Byte; r: Int64;
begin
  if kind = 1 then
    for i := 1 to Length(CEN_HDR) do begin b := Byte(CEN_HDR[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 2 then
    for i := 1 to Length(CEN_FREE) do begin b := Byte(CEN_FREE[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 3 then
    for i := 1 to Length(CEN_LIVE) do begin b := Byte(CEN_LIVE[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 4 then
    for i := 1 to Length(CEN_BYTES) do begin b := Byte(CEN_BYTES[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 5 then
    for i := 1 to Length(CEN_REUSE) do begin b := Byte(CEN_REUSE[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 6 then
    for i := 1 to Length(CEN_LIST) do begin b := Byte(CEN_LIST[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 7 then
    for i := 1 to Length(CEN_BUMP) do begin b := Byte(CEN_BUMP[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 8 then
    for i := 1 to Length(CEN_AREN) do begin b := Byte(CEN_AREN[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 10 then
    for i := 1 to Length(CEN_BIG) do begin b := Byte(CEN_BIG[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else if kind = 11 then
    for i := 1 to Length(CEN_BIGAT) do begin b := Byte(CEN_BIGAT[i]); r := PXXSysWrite(2, Int64(@b), 1); end
  else
    for i := 1 to Length(CEN_SIZES) do begin b := Byte(CEN_SIZES[i]); r := PXXSysWrite(2, Int64(@b), 1); end;
end;

procedure PXXCensusNum(v: Int64);
{ Decimal, no padding. Built high digit first into a local byte array so the
  common case is one write; negatives cannot occur here but are printed rather
  than hidden, because a negative `live` is exactly the bug this would be used
  to find. }
var buf: array[0..23] of Byte; n, i: Integer; d: Int64; r: Int64; neg: Boolean;
begin
  neg := v < 0;
  if neg then v := -v;
  n := 0;
  if v = 0 then begin buf[0] := 48; n := 1; end
  else
    while v > 0 do
    begin
      d := v mod 10;
      buf[n] := Byte(48 + d);
      n := n + 1;
      v := v div 10;
    end;
  if neg then begin buf[n] := 45; n := n + 1; end;
  { buf holds the digits reversed; emit backwards. }
  i := n - 1;
  while i >= 0 do
  begin
    r := PXXSysWrite(2, Int64(@buf[i]), 1);
    i := i - 1;
  end;
end;

{$ifdef PXX_ALLOC_BIG}
procedure PXXCensusBig(size: NativeInt);
{ One line per allocation at or above CEN_BIG_MIN. Allocates nothing, for the
  same reason PXXCensusReport does not -- it runs from inside PXXAlloc. }
var b: Byte; r: Int64;
begin
  PXXCensusPut(10); PXXCensusNum(size);
  PXXCensusPut(11); PXXCensusNum(CensusAllocs);
  b := 10; r := PXXSysWrite(2, Int64(@b), 1);
end;
{$endif}

procedure PXXCensusReport;
var i: Integer; b: Byte; r: Int64;
begin
  { Advance the threshold FIRST. If anything below ever allocated, the trigger
    would otherwise still be armed and the report would recurse forever.

    Geometric at 1.125 rather than doubling, and the ratio is the whole
    usability of the tool. There is no exit hook, so the LAST report is the
    closest thing to a total and its error is the step size: doubling leaves it
    anywhere within 2x, which was measured to be too loose to A/B on — two runs
    of the same program differing by half their allocations produced last-report
    ranges that OVERLAPPED, so the honest reading was "no conclusion". At
    +1/8 the tail is within 12.5% and about 180 lines cover 1e9 allocations.
    Integer arithmetic throughout, and the +1 is what makes it move at all
    below 8. }
  if CensusNext = 0 then CensusNext := 1;
  while CensusAllocs >= CensusNext do
    CensusNext := CensusNext + (CensusNext div 8) + 1;

  PXXCensusPut(1); PXXCensusNum(CensusAllocs);
  PXXCensusPut(2); PXXCensusNum(CensusFrees);
  PXXCensusPut(3); PXXCensusNum(CensusAllocs - CensusFrees);
  PXXCensusPut(4); PXXCensusNum(CensusBytes);
  PXXCensusPut(5); PXXCensusNum(CensusReuse);
  PXXCensusPut(6); PXXCensusNum(CensusList);
  PXXCensusPut(7); PXXCensusNum(CensusBump);
  PXXCensusPut(8); PXXCensusNum(CensusArenas);
  b := 10; r := PXXSysWrite(2, Int64(@b), 1);

  PXXCensusPut(9);
  for i := 0 to HEAP_BIN_COUNT - 1 do
    if CensusBins[i] <> 0 then
    begin
      b := 32; r := PXXSysWrite(2, Int64(@b), 1);
      PXXCensusNum((i + 1) * 8);
      b := 58; r := PXXSysWrite(2, Int64(@b), 1);   { ':' }
      PXXCensusNum(CensusBins[i]);
    end;
  b := 10; r := PXXSysWrite(2, Int64(@b), 1);
end;
{$endif}



{$ifndef PXX_ESP_BARE}
{ ===== Console input (read/readln) — ONE line buffer for every backend =====
  i386 / arm32 / aarch64 / riscv32 / xtensa lower IR_READLINE / IR_READ_VAR /
  IR_READ_DISCARD straight to these helpers. x86-64 keeps its hand-rolled asm
  for the PARSING (EmitReadVarParse over the BSS_LINE_* scratch) but takes its
  STORAGE from here, via PXXLineEnsure — so the two spellings cannot disagree
  about capacity, which they did: the asm stopped at LINE_BUF_SIZE-1 and this
  loop at 4096, so one program read the same 5000-byte line as 4095 bytes on
  x86-64 and 4096 on riscv32.

  DEMAND-ALLOCATED AND GROWABLE, and both halves of that are the fix:
  - a program that never touches stdin reserves NO line buffer at all. This was
    4096 bytes of bss in every image, ESP included, where the PAL refuses fd 0
    and the buffer could never be read into;
  - a line longer than the buffer is read WHOLE. It used to be truncated AND
    the tail left in the fd, so the NEXT readln returned the remainder of the
    previous line — a wrong value in a later, unrelated read, which is the
    failure you cannot see from the statement that caused it.
  See feature-cross-readln-console-input. }
const
  PXX_LINE_BUF_INIT = 256;   { first chunk; doubles on demand, no ceiling }
var
  PXXLineBuf: Pointer;
  PXXLineCap: Int64;
  PXXLineLen: Int64;      { bytes held, THE #10 TERMINATOR INCLUDED }
  PXXLineTextLen: Int64;  { ...and the same count WITHOUT it — see PXXReadLine }
  PXXLinePos: Int64;
  PXXPeekByte: Byte;      { pushed-back stdin byte held by PXXStdinEof }
  PXXPeekValid: Int64;

{ Grow the shared line buffer to hold at least `need` bytes and return its base.
  The base MOVES on growth, so never cache it across a call. }
function PXXLineEnsure(need: NativeInt): Pointer;
var ncap: Int64;
begin
  if need > PXXLineCap then
  begin
    ncap := PXXLineCap;
    if ncap < PXX_LINE_BUF_INIT then ncap := PXX_LINE_BUF_INIT;
    while ncap < need do ncap := ncap * 2;
    PXXLineBuf := PXXRealloc(PXXLineBuf, ncap, 8);
    PXXLineCap := ncap;
  end;
  Result := PXXLineBuf;
end;

{ Byte `i` of the line buffer, recomputed from PXXLineBuf every time on purpose
  (see PXXLineEnsure). }
function PXXLineAt(i: Int64): Byte;
begin
  Result := PByte(Int64(PXXLineBuf) + i)^;
end;

type
  TPXXStdinTake = function: Int64;
var
  { ONE STDIN, TWO READERS. The console reader here (bare read/readln/Eof) and
    textfile's `Input` (Eof(Input), ReadLn(Input, s)) both read fd 0, and each
    may hold a byte the other has not seen: this side a peeked byte or the rest
    of a line, textfile a byte Eof(Input) peeked. Each used to read fd 0 behind
    the other's back, so `while not Eof(Input) do ReadLn(s)` lost the first byte
    of the input and then looped for ever on the byte stuck in Input (fpc reads
    a b c). textfile installs this hook to hand over the byte it holds, and
    takes ours through PXXStdinTakeConsole before it reads fd 0. nil without
    textfile, which reads exactly as before.
    bug-p-eof-of-input-on-a-pipe-loses-the-first-line-and-never-ends }
  PXXStdinTakeHook: TPXXStdinTake;

const
  PXX_IN_BUF_SIZE = 4096;
var
  { Bytes read from fd 0 and seen by nobody, the newest of all that are held.
    Only PXXStdinNextByte, that is textfile's Input, reads more than one byte at
    a time, as FPC's Input does; everybody else takes from here first. }
  PXXInBuf: Pointer;
  PXXInPos: Int64;
  PXXInEnd: Int64;

{ One byte of stdin for the console reader: textfile's held byte first, then
  the chunk, then fd 0. Same answer shape as PXXSysRead(0, @b, 1). }
function PXXStdinReadByte(var b: Byte): Int64;
var v: Int64;
begin
  if PXXStdinTakeHook <> nil then
  begin
    v := PXXStdinTakeHook();
    if v >= 0 then
    begin
      b := Byte(v);
      Result := 1;
      Exit;
    end;
  end;
  if PXXInPos < PXXInEnd then
  begin
    b := PByte(Int64(PXXInBuf) + PXXInPos)^;
    PXXInPos := PXXInPos + 1;
    Result := 1;
    Exit;
  end;
  Result := PXXSysRead(0, Int64(@b), 1);
end;

{ The console reader's pending byte (the rest of the current line, else the
  byte Eof peeked), consumed, or -1 when it holds none. textfile asks this
  before reading fd 0 for Input. }
function PXXStdinTakeConsole: Int64;
begin
  if PXXLinePos < PXXLineLen then
  begin
    Result := PXXLineAt(PXXLinePos);
    PXXLinePos := PXXLinePos + 1;
  end
  else if PXXPeekValid <> 0 then
  begin
    Result := PXXPeekByte;
    PXXPeekValid := 0;
  end
  else if PXXInPos < PXXInEnd then
  begin
    Result := PByte(Int64(PXXInBuf) + PXXInPos)^;
    PXXInPos := PXXInPos + 1;
  end
  else
    Result := -1;
end;

{$ifndef PXX_ESP}
{ The next byte of stdin for textfile: what is held, else a new chunk. -2 at the
  end of the input, -1 when it cannot be read. }
function PXXStdinNextByte: Int64;
begin
  Result := PXXStdinTakeConsole;
  if Result >= 0 then Exit;
  { a hook may hold keys, or has to give the terminal its line editor back }
  if PXXStdinTakeHook <> nil then
  begin
    Result := PXXStdinTakeHook();
    if Result >= 0 then Exit;
  end;
  if PXXInBuf = nil then PXXInBuf := PXXAlloc(PXX_IN_BUF_SIZE, 8);
  PXXInPos := 0;
  PXXInEnd := PXXSysRead(0, Int64(PXXInBuf), PXX_IN_BUF_SIZE);
  if PXXInEnd <= 0 then
  begin
    if PXXInEnd = 0 then Result := -2;
    PXXInEnd := 0;
    Exit;
  end;
  Result := PByte(PXXInBuf)^;
  PXXInPos := 1;
end;
{$endif}

{ Take back the byte textfile holds BEFORE reading our own pending bytes. That
  byte is always the OLDEST unread one: textfile only holds a byte it took from
  us (the front of what we hold) or read from fd 0 while we held nothing. So it
  goes back in front: into the slot it came from when it came out of the middle
  of a line, else into the peek slot. Measured on `Read(c)` / `Eoln(Input)`
  alternating over 'ab': without this the console read the line's #10 ahead of
  the 'b' textfile had peeked. }
procedure PXXStdinReclaim;
var v: Int64;
begin
  if PXXStdinTakeHook = nil then Exit;
  v := PXXStdinTakeHook();
  if v < 0 then Exit;
  if (PXXLinePos > 0) and (PXXLinePos < PXXLineLen) then
  begin
    PXXLinePos := PXXLinePos - 1;
    PByte(Int64(PXXLineBuf) + PXXLinePos)^ := Byte(v);
  end
  else
  begin
    PXXPeekByte := Byte(v);
    PXXPeekValid := 1;
  end;
end;

{ C's ungetc(c, stdin), through pxxcio: put c in FRONT of every pending stdin
  byte, so the next reader -- C's getchar, the console's ReadLn, textfile's
  Eof(Input) -- sees it first. textfile's held byte is reclaimed first (it is
  newer than c only if Pascal peeked after C read, and then it must follow c).
  Room: the peek slot when the line is spent and the slot is free, else the
  slot just consumed in a line still being read. NOT a spent line's slot:
  that is the #10 terminator, past PXXLineTextLen, and ReadLn returned ''
  with the byte left behind (measured). False when neither is free (a spent
  line AND a held peek byte); crtl then keeps c on its own pushback stack, so
  C still reads it first and only a Pascal reader misses it. bug-c-crtl-stdin-and-pascal-input-do-not-share-a-peeked-byte }
function PXXStdinUngetConsole(b: Int64): Boolean;
begin
  PXXStdinReclaim;
  Result := True;
  if (PXXLinePos >= PXXLineLen) and (PXXPeekValid = 0) then
  begin
    PXXPeekByte := Byte(b);
    PXXPeekValid := 1;
  end
  else if (PXXLinePos > 0) and (PXXLinePos < PXXLineLen) then
  begin
    PXXLinePos := PXXLinePos - 1;
    PByte(Int64(PXXLineBuf) + PXXLinePos)^ := Byte(b);
  end
  else
    Result := False;
end;

procedure PXXReadLine;
{ THE #10 TERMINATOR IS STORED IN THE BUFFER, and that is a fix and not a
  detail. Stripping it made `read(c: Char)` — the canonical Pascal text-scan
  loop, `while not Eof do read(c)` — skip silently from the last character of
  one line to the first of the next, so copying stdin produced ONE LONG LINE.
  Measured 2026-09-18 on 'ab\ncd\n': FPC 3.2.2 yields 97 98 10 99 100 10 and
  we yielded 97 98 99 100. Same family as the over-long line: the reader merges
  two lines and the wrong value surfaces in a LATER, innocent-looking read.

  Everything downstream falls out of the invariant rather than being special-
  cased. `PXXLinePos < PXXLineLen` (not-eof, and "do not refill") is still
  exactly right, because the terminator IS unconsumed input. IR_READ_DISCARD's
  `pos := len` still means readln's "skip the rest of the line", and now
  genuinely consumes the newline. The integer parser stops at #10 because it is
  not a digit and not one of the two blanks it skips. Only the STRING readers
  need to know the difference, and they read PXXLineTextLen.

  A line ended by EOF rather than by \n stores no terminator, so TextLen = Len
  there and `read(c)` past it still yields #0. }
var n: Int64; b: Byte; more: Boolean;
begin
  PXXStdinReclaim;
  if PXXLinePos < PXXLineLen then Exit;   { unconsumed input on the line }
  PXXLinePos := 0;
  PXXLineLen := 0;
  PXXLineTextLen := 0;
  more := True;
  while more do
  begin
    { consume the byte Eof peeked (else it would be lost) before reading }
    if PXXPeekValid <> 0 then
    begin
      b := PXXPeekByte;
      PXXPeekValid := 0;
      n := 1;
    end
    else
      n := PXXStdinReadByte(b);
    if n <= 0 then
    begin
      more := False;                      { EOF / error: no terminator to store }
      PXXLineTextLen := PXXLineLen;
    end
    else if b <> 13 then                  { \r skipped }
    begin
      if b = 10 then
      begin
        more := False;
        PXXLineTextLen := PXXLineLen;     { text ends here; the #10 follows it }
      end;
      PXXLineEnsure(PXXLineLen + 1);
      PByte(Int64(PXXLineBuf) + PXXLineLen)^ := b;
      PXXLineLen := PXXLineLen + 1;
    end;
  end;
end;

{ Bare `Eof` (stdin): not-eof while the line buffer holds unparsed content or a
  pushed-back byte; otherwise peek one byte (stashed for the next PXXReadLine).
  Mirrors the x86-64 EmitEof asm. }
function PXXStdinEof: Boolean;
var n: Int64;
begin
  PXXStdinReclaim;
  if PXXLinePos < PXXLineLen then begin Result := False; Exit; end;
  if PXXPeekValid <> 0 then begin Result := False; Exit; end;
  n := PXXStdinReadByte(PXXPeekByte);
  if n <= 0 then
    Result := True
  else
  begin
    PXXPeekValid := 1;
    Result := False;
  end;
end;

procedure PXXReadDiscard;
begin
  PXXStdinReclaim;
  PXXLinePos := PXXLineLen;
end;

{ readln(s: AnsiString): rest of the line -> fresh managed string, published
  into the target slot (releases the old handle, nil-safe). }
procedure PXXReadVarStrM(slot: Pointer);
var len: Int64; oldp, newp: Pointer;
begin
  len := PXXLineTextLen - PXXLinePos;   { TEXT length: never the #10 terminator }
  if len < 0 then len := 0;
  newp := PXXStrFromLit(len, Pointer(Int64(PXXLineBuf) + PXXLinePos));
  PXXLinePos := PXXLineLen;
  oldp := Pointer(PMachineWord(slot)^);
  PMachineWord(slot)^ := Int64(newp);
  PXXStrDecRef(oldp);
end;

{ readln(c: Char): one byte from the cursor, #0 when the line is exhausted. }
procedure PXXReadVarChar(dst: Pointer);
begin
  if PXXLinePos < PXXLineLen then
  begin
    PByte(dst)^ := PXXLineAt(PXXLinePos);
    PXXLinePos := PXXLinePos + 1;
  end
  else
    PByte(dst)^ := 0;
end;

{ readln(i: <integer family>): skip blanks/tabs, optional '-', digits; store
  into dst at the target's width (sz = 1/2/4/8 bytes). }
procedure PXXReadVarInt(dst: Pointer; sz: NativeInt);
var v: Int64; neg: Boolean; b: Byte; d: Int64;
begin
  while (PXXLinePos < PXXLineLen) and
        ((PXXLineAt(PXXLinePos) = 32) or (PXXLineAt(PXXLinePos) = 9)) do
    PXXLinePos := PXXLinePos + 1;
  neg := False;
  if (PXXLinePos < PXXLineLen) and (PXXLineAt(PXXLinePos) = 45) then
  begin
    neg := True;
    PXXLinePos := PXXLinePos + 1;
  end;
  v := 0;
  while PXXLinePos < PXXLineLen do
  begin
    b := PXXLineAt(PXXLinePos);
    if (b < 48) or (b > 57) then Break;
    v := v * 10 + (b - 48);
    PXXLinePos := PXXLinePos + 1;
  end;
  if neg then v := -v;
  if sz = 1 then PByte(dst)^ := Byte(v)
  else if sz = 2 then
  begin
    PByte(dst)^ := Byte(v);
    PByte(Int64(dst) + 1)^ := Byte(v shr 8);
  end
  else if sz = 4 then
  begin
    d := Int64(dst);
    PByte(d)^ := Byte(v);
    PByte(d + 1)^ := Byte(v shr 8);
    PByte(d + 2)^ := Byte(v shr 16);
    PByte(d + 3)^ := Byte(v shr 24);
  end
  else
  begin
    d := Int64(dst);
    PByte(d)^ := Byte(v);
    PByte(d + 1)^ := Byte(v shr 8);
    PByte(d + 2)^ := Byte(v shr 16);
    PByte(d + 3)^ := Byte(v shr 24);
    PByte(d + 4)^ := Byte(v shr 32);
    PByte(d + 5)^ := Byte(v shr 40);
    PByte(d + 6)^ := Byte(v shr 48);
    PByte(d + 7)^ := Byte(v shr 56);
  end;
end;


{ ===== Console output helpers (hosted riscv32; portable) =====
  The riscv32 backend has no inline write codegen (its bare-metal ESP profile
  makes write/writeln a no-op); the HOSTED riscv32 leg lowers IR_WRITE /
  IR_WRITELN to these buffer-based helpers instead. Self-contained: they format
  into a local buffer and emit ONE PXXSysWrite — no write()-statement recursion
  (which would lower right back to the backend paths being implemented).
  Any backend could adopt them; see bug-riscv32-hosted-writeln-hello-hangs. }

{ The fd these helpers write to. 0 means stdout, so the zeroed BSS is already
  right on every target and nothing has to initialise it. Codegen sets it for
  ONE write statement that targets StdErr (PXXOutToStdErr before, PXXOutToStdOut
  after) and never touches it otherwise, so a stdout write costs nothing.
  Under --threadsafe the statement is inside the I/O lock (x86-64, i386,
  aarch64 and arm32 emit it), so no other thread can see the swapped value.

  Every helper here wrote fd 1 literally. Only x86-64 inlined its own
  syscalls with the statement's fd, so on i386, arm32, aarch64, riscv32 and
  xtensa every StdErr write reached stdout, and on x86-64 so did every
  formatted float, whose writer is a shim onto this file.
  bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
var
  PXXOutFd: NativeInt;

function PXXOutFdNow: NativeInt;
begin
  if PXXOutFd = 0 then Result := 1 else Result := PXXOutFd;
end;

procedure PXXOutToStdErr;
begin
  PXXOutFd := 2;
end;

procedure PXXOutToStdOut;
begin
  PXXOutFd := 0;
end;

procedure PXXWritePad(n: NativeInt);
var sp: Byte; r: Int64;
begin
  sp := 32;
  while n > 0 do
  begin
    r := PXXSysWrite(PXXOutFdNow, Int64(@sp), 1);
    n := n - 1;
  end;
end;

procedure PXXWriteCharW(c: NativeInt; wid: NativeInt);
var b: Byte; r: Int64;
begin
  if wid > 1 then PXXWritePad(wid - 1);
  b := Byte(c);
  r := PXXSysWrite(PXXOutFdNow, Int64(@b), 1);
end;

procedure PXXWriteNL;
var b: Byte; r: Int64;
begin
  b := 10;
  r := PXXSysWrite(PXXOutFdNow, Int64(@b), 1);
end;

{ [-]decimal of v (uns<>0: treat the 64-bit pattern as unsigned), right-aligned
  to wid (0 = none). }
procedure PXXWriteDecW(v: Int64; uns: NativeInt; wid: NativeInt);
var buf: array[0..23] of Byte; i, n: Integer; neg: Boolean; u: UInt64; t, d: Int64; r: Int64;
begin
  neg := False;
  if (uns = 0) and (v < 0) then
  begin
    neg := True;
    u := UInt64(-v);          { INT_MIN-safe: two's-complement negate }
  end
  else
    u := UInt64(v);
  i := 24;
  repeat
    { u div 10 without an unsigned 64-bit divide (the 32-bit backends only
      have SIGNED Int64 div): floor(u/10) = floor((u shr 1)/5) exactly, and
      u shr 1 < 2^63 makes the signed divide safe for the full u64 range. }
    t := Int64(u shr 1) div 5;
    d := Int64(u) - t * 10;   { 0..9 (wrap-consistent) }
    i := i - 1;
    buf[i] := 48 + Byte(d);
    u := UInt64(t);
  until u = 0;
  if neg then
  begin
    i := i - 1;
    buf[i] := 45;             { '-' }
  end;
  n := 24 - i;
  if wid > n then PXXWritePad(wid - n);
  r := PXXSysWrite(PXXOutFdNow, Int64(@buf[i]), n);
end;

{ TRUE/FALSE (FPC console form), right-aligned to wid. }
procedure PXXWriteBoolW(v: NativeInt; wid: NativeInt);
var buf: array[0..4] of Byte; n: Integer; r: Int64;
begin
  if v <> 0 then
  begin
    buf[0] := 84; buf[1] := 82; buf[2] := 85; buf[3] := 69;            { TRUE }
    n := 4;
  end
  else
  begin
    buf[0] := 70; buf[1] := 65; buf[2] := 76; buf[3] := 83; buf[4] := 69; { FALSE }
    n := 5;
  end;
  if wid > n then PXXWritePad(wid - n);
  r := PXXSysWrite(PXXOutFdNow, Int64(@buf[0]), n);
end;

{ Managed AnsiString handle (nil = empty), right-aligned to wid. }
procedure PXXWriteStrMW(p: Pointer; wid: NativeInt);
var len: Int64; r: Int64;
begin
  len := 0;
  if p <> nil then len := PMachineWord(Int64(p) - 8)^;
  if wid > len then PXXWritePad(wid - len);
  if len > 0 then r := PXXSysWrite(PXXOutFdNow, Int64(p), len);
end;

{ PXXWriteStrMW for a handle the WRITE owns -- a concat or a fresh call result,
  as IRNodeOwnsManagedStr decides -- releasing it afterwards. The helper-call
  backends (xtensa, riscv32, wasm32) pick this at compile time; the inline
  writers release in place. Without it every `print(<float/int/container>)`
  leaked the string its conversion built. }
procedure PXXWriteStrMWOwned(p: Pointer; wid: NativeInt);
begin
  PXXWriteStrMW(p, wid);
  PXXStrDecRef(p);
end;

{ Copy a NUL-terminated C string into a FROZEN string buffer (8-byte length
  prefix + chars), capped at 255 chars. ParamStr's hidden temp dest. }
procedure PXXCStrToFrozen(dst: Pointer; src: Pointer);
var len, i: Int64;
begin
  len := 0;
  if src <> nil then
    while (PByte(Int64(src) + len)^ <> 0) and (len < 255) do len := len + 1;
  PMachineWord(dst)^ := len;
  PMachineWord(Int64(dst) + 4)^ := 0;     { high half of the 8-byte length prefix }
  PXXBlockCopy(Int64(dst) + 8, Int64(src), len);
end;

{ Publish a managed handle into a string slot, releasing the old one. }
procedure PXXStrPublish(slot: Pointer; h: Pointer);
var oldp: Pointer;
begin
  oldp := Pointer(PMachineWord(slot)^);
  PMachineWord(slot)^ := Int64(h);
  PXXStrDecRef(oldp);
end;

{ Frozen string buffer (8-byte length prefix + chars), right-aligned to wid. }
procedure PXXWriteFrozenW(p: Pointer; wid: NativeInt);
var len: Int64; r: Int64;
begin
  len := PMachineWord(p)^;
  if wid > len then PXXWritePad(wid - len);
  if len > 0 then r := PXXSysWrite(PXXOutFdNow, Int64(p) + 8, len);
end;

{ The same, for a frozen string with a ONE-BYTE length prefix (tyShortString).

  TWO PROCEDURES RATHER THAN A WIDTH PARAMETER, because the caller knows the
  prefix width at COMPILE time. Passing it would put a runtime branch inside
  every single write, and a wrong value would not be a slightly wrong number —
  reading a 1-byte prefix as a machine word gives a length in the billions,
  which is a write() of the whole address space rather than a misformatted
  field.

  Both survive phase 4: bare `string` stays tyString with its machine-word
  prefix, so the wide form is not scaffolding.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
procedure PXXWriteFrozenBW(p: Pointer; wid: NativeInt);
var len: Int64; r: Int64;
begin
  len := PByte(p)^;
  if wid > len then PXXWritePad(wid - len);
  if len > 0 then r := PXXSysWrite(PXXOutFdNow, Int64(p) + 1, len);
end;

{ NUL-terminated C string (PChar), nil-safe. }
procedure PXXWriteCStr(p: Pointer);
var len: Int64; r: Int64;
begin
  if p = nil then Exit;
  len := 0;
  while PByte(Int64(p) + len)^ <> 0 do len := len + 1;
  if len > 0 then r := PXXSysWrite(PXXOutFdNow, Int64(p), len);
end;


{$endif}

{ A single char / a literal through the helpers above, so the text follows
  PXXOutFd. The float writers below printed their digits with `write(...)`
  statements, which compile once with fd 1 and so ignored StdErr on every
  target, x86-64 included. Outside the ifndef so the float writers still build
  on the bare ESP profile, where they do nothing, as `write` did there.
  bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
procedure PXXPutC(c: Char);
begin
{$ifndef PXX_ESP_BARE}
  PXXWriteCharW(Ord(c), 0);
{$endif}
end;

procedure PXXPutLit(p: PChar);
begin
{$ifndef PXX_ESP_BARE}
  PXXWriteCStr(p);
{$endif}
end;

{$ifndef PXX_ESP}
{ Per-target syscall wrappers for the file-load helper. AArch64 has no plain
  open/lseek/read/close in the legacy slots, so it uses openat(AT_FDCWD=-100).
  i386/arm32 use 32-bit lseek (files < 2 GiB); good enough for source loads.
  ESP has no filesystem here, so the whole group is excluded. }
function PXXSysOpenRO(path: Pointer): Int64;
begin
{$if defined(CPUX86_64)}
  Result := __pxxrawsyscall(2, Int64(path), 0, 0);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(5, Int64(path), 0, 0);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(5, Int64(path), 0, 0);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(56, -100, Int64(path), 0, 0);
{$elseif defined(CPU_RISCV32)}
  { asm-generic, like aarch64 above: there is NO plain `open` in that table, so
    this is openat(AT_FDCWD = -100, path, O_RDONLY, 0). }
  Result := __pxxrawsyscall(56, -100, Int64(path), 0, 0);
{$elseif defined(CPU_XTENSA)}
  { xtensa's OWN table, measured under qemu-xtensa -strace: openat is 288, not
    the 56 riscv32 and aarch64 use. xtensa DOES still carry a legacy open (8),
    and this deliberately does not use it -- openat is what the other generic
    targets here issue, and the matching SysOpen builtin in
    ir_codegen_xtensa.inc lowers to openat for the same reason, so the two
    routes to a file descriptor on this target cannot drift apart. }
  Result := __pxxrawsyscall(288, -100, Int64(path), 0, 0);
{$else}
  { NO ARM FOR THIS TARGET — see the group comment above. Returning the POSIX
    failure value is the whole point: before this was one chain it was four
    separate {$ifdef}/{$endif} blocks with no terminal else and no pre-chain
    default, so an armless target left `Result` NEVER ASSIGNED and
    PXXStrLoadFile's `if fd < 0 then Exit` tested the return slot's leftover
    contents. }
  Result := -1;
{$endif}
end;

function PXXSysLseek(fd, offset, whence: NativeInt): Int64;
{$if defined(CPU_RISCV32)}
var res, r: Int64;   { STACK locals -- this group runs under the heap lock and
                       must allocate nothing (see the group comment). }
{$endif}
begin
{$if defined(CPUX86_64)}
  Result := __pxxrawsyscall(8, fd, offset, whence);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(19, fd, offset, whence);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(19, fd, offset, whence);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(62, fd, offset, whence);
{$elseif defined(CPU_RISCV32)}
  { rv32's 62 is _llseek(fd, off_hi, off_lo, loff_t *result, whence), NOT plain
    lseek -- rv32 has no plain lseek at all. The 3-arg form leaves the result
    pointer NULL and the kernel returns EINVAL, which is not a hypothesis:
    qemu-riscv32 -strace on test_cross_loadfile printed

      openat(AT_FDCWD,"test/hello.pas",O_RDONLY) = 3
      llseek(3,0,2,NULL,UNKNOWN)                 = -1 errno=22
      read(3,0x2b2ad050,-22)                     = -1 errno=14

    -- a size of -1 flowing into read as a count, and LoadFile publishing an
    EMPTY string with no error anywhere. This mirrors PalBackendSeek in
    lib/rtl/platform/posix/platform_backend.pas, which already carries the
    identical split and the identical reason; the two must not drift. }
  res := 0;
  r := __pxxrawsyscall(62, fd, (offset shr 32) and $FFFFFFFF,
                       offset and $FFFFFFFF, Int64(@res), whence);
  if r < 0 then Result := r else Result := res;
{$elseif defined(CPU_XTENSA)}
  { xtensa's own table again: lseek is 15. Same small-offset caveat as rv32. }
  Result := __pxxrawsyscall(15, fd, offset, whence);
{$else}
  { No arm — see PXXSysOpenRO. A garbage size here is the worse half of the
    defect: PXXStrLoadFile feeds it straight to PXXAlloc(size + hdr + 1). }
  Result := -1;
{$endif}
end;

function PXXSysClose(fd: NativeInt): Int64;
begin
{$if defined(CPUX86_64)}
  Result := __pxxrawsyscall(3, fd);
{$elseif defined(CPU_I386)}
  Result := __pxxrawsyscall(6, fd);
{$elseif defined(CPU_ARM32)}
  Result := __pxxrawsyscall(6, fd);
{$elseif defined(CPUAARCH64)}
  Result := __pxxrawsyscall(57, fd);
{$elseif defined(CPU_RISCV32)}
  Result := __pxxrawsyscall(57, fd);                { asm-generic }
{$elseif defined(CPU_XTENSA)}
  Result := __pxxrawsyscall(9, fd);                 { xtensa's own table }
{$else}
  { No arm — see PXXSysOpenRO. }
  Result := -1;
{$endif}
end;

{ Read an entire file into a fresh managed string. path = nul-terminated
  managed-string data pointer (or nil). Returns the data pointer (refcount 1,
  length = bytes read, nul-terminated) or nil on open failure. Called from the
  AnsiStrLoadFileAddr shim under the heap lock. Raw pointers only. }
function PXXStrLoadFile(path: Pointer): Pointer;
var
  fd, size, base, d, n: Int64;
begin
  Result := nil;
  if path = nil then Exit;
  fd := PXXSysOpenRO(path);
  if fd < 0 then Exit;
  size := PXXSysLseek(fd, 0, 2);          { SEEK_END }
  PXXSysLseek(fd, 0, 0);                   { SEEK_SET }
  base := Int64(PXXAlloc(size + PXX_HDR_SIZE + 1, 8));
  PXXHdrInit(base);
  PMachineWord(base + PXX_HDR_RC)^ := 1;          { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := size;      { length (corrected below) }
  d := base + PXX_HDR_SIZE;
  n := PXXSysRead(fd, d, size);
  if n < 0 then n := 0;
  PMachineWord(base + PXX_HDR_LEN)^ := n;         { actual bytes read }
  PByte(d + n)^ := 0;                      { nul terminator }
  PXXSysClose(fd);
  Result := Pointer(d);
end;

{$endif}

{ Managed-string refcount retain/release for targets without the hand-emitted
  atomic blob (i386 and other cross targets). p = data pointer; refcount lives
  at [p-16], length at [p-8]. PXXStrDecRef frees the block (base = p-16) when
  the count reaches zero. nil is ignored.

  Non-atomic in the DEFAULT build; under --threadsafe (PXX_TS_SOFTLOCK) the
  increments below use __pxxatomic_add. Corrected 2026-08-30: this said
  "NON-atomic — threadsafe mode is x86-64 only", and both halves had stopped
  being true — the ifdef'd body twelve lines down is atomic, and --threadsafe
  covers more than x86-64. For WHICH targets, see the gate in compiler.pas
  (the ThreadSafeMode target check); that condition is the authority and this
  comment deliberately does not repeat the list. }
procedure PXXStrIncRef(p: Pointer);
var rcAddr: NativeInt;
{$ifdef PXX_THREADSAFE}
    tsIgnore: Int64;
{$endif}
begin
  if p = nil then Exit;
  rcAddr := PXXHdrRC(p);
{$ifdef PXX_HEAP_DEBUG}
  { Mirror of the check in PXXStrDecRef -- see DBG_M9 for why this arm exists
    with nothing yet observed on it. }
  if PXXDbgIsPoisonWord(PMachineWord(rcAddr)^) then
  begin
    HeapDbgPend := 9;
    HeapDbgAddr := Int64(p);
    { The allocator's size word sits immediately below the block it handed out,
      and a managed block's base IS that payload -- so this is the same size
      class the write-after-free rows report.
      RAW arithmetic, NOT PXXHdrBase: under PXX_HEAP_DEBUG that helper Halt(204)s
      on exactly the input we are here to report (a poisoned kind byte is > 
      PXX_KIND_MAX), so routing through it killed the process one line before
      PXXDbgFlush and this check read as SILENT on every target that calls the
      routine at all. }
    HeapDbgSize := PMachineWord(Int64(p) - PXX_HDR_SIZE - 8)^;
    PXXDbgFlush;
    Exit;
  end;
{$endif}
  { A static literal block must never be WRITTEN, not merely never freed: it
    lives in the data section, so a store to it dirties a page shared with code
    (1600x under qemu — see the parent ticket) and defeats ever placing these
    blocks in a non-writable segment. The read below is already on this path;
    the guard costs a compare and a branch and removes a store. }
  if PMachineWord(rcAddr)^ >= PXX_STATIC_RC_FLOOR then Exit;
{$ifdef PXX_THREADSAFE}
  { threadsafe: atomic increment of the low refcount word (the count never
    approaches 2^32, so the 8-byte header's high dword stays zero). The plain
    read above is sound under contention for the one thing it decides: a
    saturated block's count is immutable, and a real one cannot reach 2^30.

    PXX_THREADSAFE, NOT PXX_TS_SOFTLOCK, AND THAT WAS THE BUG. The two lock
    defines say WHICH ALLOCATOR LOCK is in use, and --threadsafe on the command
    line selects HARDLOCK -- so every refcount site spelled `{$ifdef
    PXX_TS_SOFTLOCK}` took the NON-ATOMIC arm in exactly the builds that need
    the atomic. PXXObjRetain/PXXObjRelease were corrected on 2026-09-13 and its
    header says in its own words why the guard has to be PXX_THREADSAFE; these
    three helpers were the sibling sites and were left behind.
    bug-a-container-refcounts-are-non-atomic-under-cli-threadsafe }
  tsIgnore := __pxxatomic_add(Pointer(rcAddr), 1);
{$else}
  PMachineWord(rcAddr)^ := PMachineWord(rcAddr)^ + 1;
{$endif}
end;

procedure PXXStrDecRef(p: Pointer);
var rcAddr, rc: NativeInt;
begin
  if p = nil then Exit;
  rcAddr := PXXHdrRC(p);
{$ifdef PXX_HEAP_DEBUG}
  { The refcount still reads as poison, so this block is in quarantine and this
    handle is stale. Report and DROP the write: decrementing would corrupt the
    poison and turn a precise finding into an anonymous write-after-free found
    much later, which is exactly how these first showed up.
    Note the static guard below cannot catch this: poison is $DDDD..., which is
    NEGATIVE as a signed machine word and so never >= PXX_STATIC_RC_FLOOR. }
  if PXXDbgIsPoisonWord(PMachineWord(rcAddr)^) then
  begin
    HeapDbgPend := 8;
    HeapDbgAddr := Int64(p);
    { The allocator's size word sits immediately below the block it handed out,
      and a managed block's base IS that payload -- so this is the same size
      class the write-after-free rows report.
      RAW arithmetic, NOT PXXHdrBase: under PXX_HEAP_DEBUG that helper Halt(204)s
      on exactly the input we are here to report (a poisoned kind byte is > 
      PXX_KIND_MAX), so routing through it killed the process one line before
      PXXDbgFlush and this check read as SILENT on every target that calls the
      routine at all. }
    HeapDbgSize := PMachineWord(Int64(p) - PXX_HDR_SIZE - 8)^;
    PXXDbgFlush;
    Exit;
  end;
{$endif}
  { Saturated: no write, and no free to consider. Same guard as PXXStrIncRef —
    they must move together, because suppressing one direction only is what
    would let a static block's count drift. PXXStrAssign carries a copy of
    this release; it moves with them too. }
  if PMachineWord(rcAddr)^ >= PXX_STATIC_RC_FLOOR then Exit;
{$ifdef PXX_THREADSAFE}
  rc := __pxxatomic_add(Pointer(rcAddr), -1) - 1;   { returns the OLD value }
{$else}
  rc := PMachineWord(rcAddr)^ - 1;
  PMachineWord(rcAddr)^ := rc;
{$endif}
  { NOT Pointer(rcAddr): the refcount no longer sits at the block base — see
    the header note. This was one address before the kind word and is two now. }
  if rc = 0 then PXXFree(Pointer(PXXHdrBase(p)));
end;

{ Release the string handles in up to 32 machine-word slots at once: bit i
  of mask names the slot at top - i * SizeOf(Pointer). riscv32 on ESP releases
  a proc's string locals at scope exit with one call to this per 32-slot
  window instead of a load and a PXXStrDecRef call per local -- size over
  speed, so a few loop turns per return replace eight bytes per local. }
procedure PXXStrDecRefMask(top: Pointer; mask: LongWord);
var a: NativeInt;
begin
  a := NativeInt(top);
  while mask <> 0 do
  begin
    if (mask and 1) <> 0 then PXXStrDecRef(Pointer(PMachineWord(a)^));
    mask := mask shr 1;
    a := a - SizeOf(Pointer);
  end;
end;

{ slot^ := p, then release the handle the slot held. p already carries its
  own +1, so the store-first order is safe for p = old. riscv32's string
  assignment calls this with the slot address instead of emitting the
  load/store/move before a PXXStrDecRef call at every site. It is
  PXXStrPublish with the arguments the other way round: the new handle is
  already in the first argument register at the call.
  The release is PXXStrDecRef's own body, so an assignment stays one call;
  it must move together with PXXStrDecRef. Under PXX_HEAP_DEBUG it calls
  PXXStrDecRef instead, which keeps the quarantine checks in one place. }
procedure PXXStrAssign(p: Pointer; slot: Pointer);
var oldp: Pointer;
{$ifndef PXX_HEAP_DEBUG}
    rcAddr, rc: NativeInt;
{$endif}
begin
  oldp := Pointer(PMachineWord(slot)^);
  PMachineWord(slot)^ := NativeInt(p);
{$ifdef PXX_HEAP_DEBUG}
  PXXStrDecRef(oldp);
{$else}
  if oldp = nil then Exit;
  rcAddr := PXXHdrRC(oldp);
  if PMachineWord(rcAddr)^ >= PXX_STATIC_RC_FLOOR then Exit;
{$ifdef PXX_THREADSAFE}
  rc := __pxxatomic_add(Pointer(rcAddr), -1) - 1;
{$else}
  rc := PMachineWord(rcAddr)^ - 1;
  PMachineWord(rcAddr)^ := rc;
{$endif}
  if rc = 0 then PXXFree(Pointer(PXXHdrBase(oldp)));
{$endif}
end;

{ NilPy object-reclamation primitives. An instance allocated here lives at
  base+PXX_HDR_SIZE of its own heap block: [kind:8][rc:8][spare:8][instance data...], so the
  refcount sits at [inst-16] exactly like a managed string's — the same
  retain/release idiom (and the same threadsafe atomic) applies. The spare
  word at [inst-8] is reserved (zero); note it is NOT the RTTI backlink —
  that one lives before the VMT table, not before the instance.
  PXXObjRelease at rc=0 currently just frees the block; the recursive
  per-type finalizer (VMT `__finalize__` slot) is a later slice of
  feature-nilpy-object-reclamation and hooks in right before the free. }
{$ifdef PXX_OBJTRACE}
{ One line per refcount event, to stderr:  `objtrace <op> <hex addr> <rc>`.
  Ops: A alloc, R retain, r release, F free (rc reached 0).

  Build with -dPXX_OBJTRACE. Every bug in the NilPy object-reclamation family
  is the same question — who took a reference and who dropped it — and today
  that is answered by inferring backwards from a corrupted value. This answers
  it by reading the log:  `./prog 2>&1 | grep '<the address>'` gives the whole
  life of one object in order.

  Allocation-free on purpose: the line is built in a local byte buffer from
  character constants and emitted with ONE raw write. A trace that allocated
  would perturb the very heap it is reporting on, and would re-enter the
  allocator from inside PXXObjRelease -> PXXFree. }
procedure PXXObjTrace(op: NativeInt; p: Pointer; rc: Int64; extra: Int64);
var buf: array[0..63] of Byte; n, i, d: Integer; v, r: Int64; neg: Boolean;
begin
  buf[0] := Ord('o'); buf[1] := Ord('b'); buf[2] := Ord('j');
  buf[3] := Ord('t'); buf[4] := Ord('r'); buf[5] := Ord('a');
  buf[6] := Ord('c'); buf[7] := Ord('e'); buf[8] := 32;
  buf[9] := Byte(op); buf[10] := 32;
  n := 11;
  buf[n] := Ord('0'); n := n + 1;
  buf[n] := Ord('x'); n := n + 1;
  i := (SizeOf(Pointer) * 8) - 4;
  v := Int64(p);
  while i >= 0 do
  begin
    d := Integer((v shr i) and 15);
    if d < 10 then buf[n] := Byte(48 + d) else buf[n] := Byte(87 + d);
    n := n + 1;
    i := i - 4;
  end;
  buf[n] := 32; n := n + 1;
  neg := rc < 0;
  if neg then rc := -rc;
  d := n;                                  { remember where the digits start }
  if rc = 0 then
  begin
    buf[n] := Ord('0'); n := n + 1;
  end
  else
    while rc > 0 do
    begin
      buf[n] := Byte(48 + Integer(rc mod 10));
      n := n + 1;
      rc := rc div 10;
    end;
  { the digits went out backwards — reverse them in place }
  i := n - 1;
  while d < i do
  begin
    v := buf[d]; buf[d] := buf[i]; buf[i] := Byte(v);
    d := d + 1; i := i - 1;
  end;
  if neg then
  begin
    buf[n] := Ord('-'); n := n + 1;        { sign trails; an rc below 0 is a bug anyway }
  end;
  { FOURTH COLUMN, on the A lines only: the requested SIZE. A leaked object is
    an A with no matching F, so a size here turns "4220 objects a second are
    never freed" into a size HISTOGRAM of exactly those objects, which names
    the class. It is a SEPARATE column rather than the rc slot -- rc is always
    1 on an A line and the slot was free, but a column labelled rc carrying a
    size is how a reader gets a confident wrong answer. Callers that have
    nothing to add pass -1 and the column is omitted. }
  if extra >= 0 then
  begin
    buf[n] := 32; n := n + 1;
    d := n;
    if extra = 0 then
    begin
      buf[n] := Ord('0'); n := n + 1;
    end
    else
      while extra > 0 do
      begin
        buf[n] := Byte(48 + Integer(extra mod 10));
        n := n + 1;
        extra := extra div 10;
      end;
    i := n - 1;
    while d < i do
    begin
      v := buf[d]; buf[d] := buf[i]; buf[i] := Byte(v);
      d := d + 1; i := i - 1;
    end;
  end;
  buf[n] := 10; n := n + 1;
  r := PXXSysWrite(2, Int64(@buf[0]), n);
end;
{$endif}

{$ifdef PXX_CYCLE_GC}
{ ---- the cycle collector (-dPXX_CYCLE_GC) ----

  THE TRACKED SET is an intrusive doubly-linked list through a 24-byte PREFIX
  in front of every object block -- [prev][next][gcrefs] -- so an object's
  handle h has its prefix at h-48 (PXX_HDR_SIZE 24 below the handle, then 24
  more). Linked by the three PXXObjAlloc* routines, unlinked by the one place
  an object block is freed (PXXObjRelease at rc=0). Nothing is guessed from
  heap bytes: there is no arena list to walk, and a freed block keeps its
  magic word, so a heap walk could not tell live from dead.

  THE ALGORITHM is CPython's trial deletion, which needs no roots:
    1. gcrefs := rc for every tracked object;
    2. for every object, subtract 1 from each child it holds (traverse mode 0)
       -- what is left over is held from OUTSIDE the tracked set: a local, a
       global, a Pascal structure;
    3. everything with gcrefs <> 0 is reachable, and so is everything reachable
       from it (traverse mode 1, a worklist);
    4. the rest is garbage held only by itself: hold a reference on each, CLEAR
       each one's children (traverse mode 2 releases them and empties the
       slot), then drop the held references -- every count reaches zero and
       the ordinary release path frees the block.

  SAFE BY CONSTRUCTION IN ONE DIRECTION. The traverse visits exactly what the
  finalizer releases, i.e. COUNTED references. An edge it does not see (a
  generator's locals, a closure's side-table captures, a cell) only makes its
  target look externally held: a cycle through it is not collected, and
  nothing live is freed. What must never happen is visiting a reference that
  is not counted -- that would free a live object -- which is why every arm
  mirrors PyObjFinalize instead of guessing.

  NOT IN A THREADSAFE BUILD (yet): trial deletion reads every container's
  internals and refcounts, which another thread mutates without a lock, and
  there is no way to stop the other threads. PXXGcCollect answers 0 there. }
const
  PXX_GC_PREFIX  = 24;
  { -(2^30): never a refcount, and it fits the 32-bit machine word i386
    stores it in -- -(2^62) truncated to 0 there, the mark never held and
    the mode-1 worklist never drained. }
  PXX_GC_REACHED = -1073741824;
var
  PXXGcHead: Int64;          { raw address of the first prefix; 0 = empty }
  PXXGcCount: NativeInt;
  PXXGcBusy: Boolean;
  PXXGcWork: Int64;          { worklist buffer (handles) for mode 1 }
  PXXGcWorkLen: NativeInt;
{$ifdef PXX_THREADSAFE}
  PXXGcSpin: Integer;
{$endif}

procedure PXXGcLock;
{$ifdef PXX_THREADSAFE}
var spins: Integer;
{$endif}
begin
{$ifdef PXX_THREADSAFE}
  spins := 0;
  while Integer(__pxxatomic_xchg(@PXXGcSpin, 1)) <> 0 do
    spins := spins + 1;
{$endif}
end;

procedure PXXGcUnlock;
begin
{$ifdef PXX_THREADSAFE}
  PXXGcSpin := 0;
{$endif}
end;

{ Link a fresh block's prefix at raw; answers the block BASE (raw + prefix),
  which is what the header code expects. }
{ When a collection runs. Automatically, from the allocators, once the tracked
  count reaches PXXGcNextAt; after each run the mark is set to twice what
  SURVIVED plus a floor, so the work is amortised O(1) per allocation however
  large the live heap grows (a run costs O(tracked), and at least as many
  allocations as survived must happen before the next). The floor keeps a
  small program from collecting every few allocations. gc.disable() stops the
  automatic runs; gc.collect() runs regardless, as CPython's does.
  The check sits BEFORE the new block is linked, so a run never sees a
  half-built object of its own allocator; it does run in the middle of pylib
  routines and constructors, which is exactly what PXX_GC_STRESS proves safe. }
const
  PXX_GC_FLOOR = 10000;
var
  PXXGcNextAt: NativeInt;
  PXXGcOff: Boolean;         { gc.disable(); False (enabled) at startup }
{$ifdef PXX_GC_STRESS}
{ -dPXX_GC_STRESS (a TEST tool, never a shipping mode): collect every 97th
  object allocation, so the collector runs at arbitrary points inside every
  program -- inside pylib routines, mid-construction -- and a traverse that
  visits an uncounted reference shows up as a crash or a wrong answer in the
  ordinary test corpus instead of in someone's program. }
var PXXGcStressN: NativeInt;
{$endif}
procedure PXXGcTick;
begin
{$ifdef PXX_GC_STRESS}
  PXXGcStressN := PXXGcStressN + 1;
  if PXXGcStressN >= 97 then
  begin
    PXXGcStressN := 0;
    PXXGcCollect;
  end;
{$else}
  if PXXGcOff then Exit;
  if PXXGcNextAt = 0 then PXXGcNextAt := PXX_GC_FLOOR;
  if PXXGcCount < PXXGcNextAt then Exit;
  PXXGcCollect;
  PXXGcNextAt := 2 * PXXGcCount + PXX_GC_FLOOR;
{$endif}
end;

procedure PXXGcEnable(onOff: Boolean);
begin
  PXXGcOff := not onOff;
end;

function PXXGcEnabled: Boolean;
begin
  PXXGcEnabled := not PXXGcOff;
end;

function PXXGcLinkNew(raw: Int64): Int64;
begin
  PXXGcLock;
  PMachineWord(raw)^ := 0;                     { prev }
  PMachineWord(raw + 8)^ := PXXGcHead;          { next }
  PMachineWord(raw + 16)^ := 0;                 { gcrefs, scratch }
  if PXXGcHead <> 0 then PMachineWord(PXXGcHead)^ := raw;
  PXXGcHead := raw;
  PXXGcCount := PXXGcCount + 1;
  PXXGcUnlock;
  PXXGcLinkNew := raw + PXX_GC_PREFIX;
end;

procedure PXXGcUnlink(raw: Int64);
var prv, nxt: Int64;
begin
  PXXGcLock;
  prv := PMachineWord(raw)^;
  nxt := PMachineWord(raw + 8)^;
  if prv <> 0 then PMachineWord(prv + 8)^ := nxt else PXXGcHead := nxt;
  if nxt <> 0 then PMachineWord(nxt)^ := prv;
  PXXGcCount := PXXGcCount - 1;
  PXXGcUnlock;
end;

{$endif}

function PXXObjAlloc(size: NativeInt): Pointer;
var base: Int64;
begin
  if size < 8 then size := 8;
{$ifdef PXX_CYCLE_GC}
  PXXGcTick;
  base := PXXGcLinkNew(Int64(PXXAlloc(size + PXX_HDR_SIZE + PXX_GC_PREFIX, 8)));
{$else}
  base := Int64(PXXAlloc(size + PXX_HDR_SIZE, 8));
{$endif}
  PXXHdrInit(base);
  PMachineWord(base + PXX_HDR_RC)^ := 1;                    { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := PXX_OBJ_MAGIC;    { population tag, see the interface }
  Result := Pointer(base + PXX_HDR_SIZE);
{$ifdef PXX_OBJTRACE}
  PXXObjTrace(Ord('A'), Result, 1, size);
{$endif}
end;

function PXXObjAllocRaw(size: NativeInt): Pointer;
var base: Int64;
begin
  if size < 8 then size := 8;
{$ifdef PXX_CYCLE_GC}
  PXXGcTick;
  base := PXXGcLinkNew(Int64(PXXAlloc(size + PXX_HDR_SIZE + PXX_GC_PREFIX, 8)));
{$else}
  base := Int64(PXXAlloc(size + PXX_HDR_SIZE, 8));
{$endif}
  PXXHdrInit(base);
  PMachineWord(base + PXX_HDR_RC)^ := 1;                        { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := PXX_OBJ_MAGIC_RAW;    { VMT-less block (bound pairs) }
  Result := Pointer(base + PXX_HDR_SIZE);
{$ifdef PXX_OBJTRACE}
  PXXObjTrace(Ord('A'), Result, 1, size);
{$endif}
end;

{ TRUE iff p can be one of our headered payloads: 8-aligned and inside the
  mapped-arena envelope with room for the 16-byte header below it. Values that
  fail are ints/sentinels/foreign pointers — the guards must not even READ
  their header words. }
function PXXObjPlausible(p: Pointer): Boolean;
begin
  PXXObjPlausible := (HeapLow <> 0) and ((Int64(p) and 7) = 0) and
                     (Int64(p) >= HeapLow + 24) and (Int64(p) < HeapHigh);
end;

function PXXObjIsClosure(p: Pointer): Boolean;
begin
  PXXObjIsClosure := (p <> nil) and PXXObjPlausible(p) and
                     (PMachineWord(Int64(p) - 8)^ = PXX_OBJ_MAGIC_RAW2);
end;
function PXXObjIsBoundPair(p: Pointer): Boolean;
begin
  PXXObjIsBoundPair := (p <> nil) and PXXObjPlausible(p) and
                       (PMachineWord(Int64(p) - 8)^ = PXX_OBJ_MAGIC_RAW);
end;

function PXXObjIsInstance(p: Pointer): Boolean;
begin
  PXXObjIsInstance := (p <> nil) and PXXObjPlausible(p) and
                      (PMachineWord(Int64(p) - 8)^ = PXX_OBJ_MAGIC);
end;

function PXXObjAllocRaw2(size: NativeInt): Pointer;
var base: Int64;
begin
  if size < 8 then size := 8;
{$ifdef PXX_CYCLE_GC}
  PXXGcTick;
  base := PXXGcLinkNew(Int64(PXXAlloc(size + PXX_HDR_SIZE + PXX_GC_PREFIX, 8)));
{$else}
  base := Int64(PXXAlloc(size + PXX_HDR_SIZE, 8));
{$endif}
  PXXHdrInit(base);
  PMachineWord(base + PXX_HDR_RC)^ := 1;                         { refcount }
  PMachineWord(base + PXX_HDR_LEN)^ := PXX_OBJ_MAGIC_RAW2;    { pyeval closure object }
  Result := Pointer(base + PXX_HDR_SIZE);
{$ifdef PXX_OBJTRACE}
  PXXObjTrace(Ord('A'), Result, 1, size);
{$endif}
end;

function PXXObjRetainIfSame(r, a: Pointer): Pointer;
begin
  if (r <> nil) and (r = a) then PXXObjRetain(r);
  Result := r;
end;

procedure PXXObjRetain(p: Pointer);
var base, t: Int64;
{$ifdef PXX_THREADSAFE}
    tsIgnore: Int64;
{$endif}
begin
  if p = nil then Exit;
  { PXXObjPlausible and PXXHdrRC spelled out: this pair is called for every
    container held in a variant slot, and the two calls were a measurable
    share of lekkerzeilen's profile (~5.5%) on their own. }
  if (HeapLow = 0) or ((Int64(p) and 7) <> 0) or (Int64(p) < HeapLow + 24) or
     (Int64(p) >= HeapHigh) then Exit;
  base := Int64(p) - PXX_HDR_SIZE + PXX_HDR_RC;   { refcount slot; the spare/magic is at base+8 }
  t := PMachineWord(base + 8)^;
  if (t <> PXX_OBJ_MAGIC) and (t <> PXX_OBJ_MAGIC_RAW) and
     (t <> PXX_OBJ_MAGIC_RAW2) and (t <> PXX_OBJ_MAGIC_DONE) then
  begin
{$ifdef PXX_HEAP_DEBUG}
    { The magic reads as poison: this object is in quarantine, so somebody is
      retaining a pointer they already dropped. Without the debug heap this
      block would have been recycled and the magic would be whatever its new
      owner wrote — which is exactly why the ownership bugs in this runtime are
      invisible. Reported here rather than silently no-oped. }
    if PXXDbgIsPoisonWord(t) then
    begin
      HeapDbgPend := 3;
      HeapDbgAddr := Int64(p);
      PXXDbgFlush;
    end;
{$endif}
    Exit;                                  { not ours }
  end;
{ PXX_THREADSAFE AND NOT PXX_TS_SOFTLOCK: the refcount is not the heap, and
  x86-64's lock model does not cover it. The SOFTLOCK guard that used to be
  here is the i386/aarch64/arm32 spelling of "--threadsafe", so on x86-64 --
  which gets PXX_TS_HARDLOCK instead -- this fell to the plain
  read-modify-write below and OBJECT REFCOUNTS WERE RACY in every threadsafe
  x86-64 build. The hand-emitted lock blobs the design credits x86-64 with are
  real and cover the two paths the CODEGEN owns (`lock incq -0x10(%rax)` for a
  managed string, the inline class ARC); they do not reach a Pascal helper that
  pylib CALLS, and PyVarSlotSet/PyVarSlotClear call this one for every variant
  slot holding a list, dict or tuple.

  MEASURED 2026-09-13, five runs each, one thread allocating against another:
  two threads each building their OWN `[1, 2, 3]` per iteration segfaulted 5/5
  (dict 5/5, tuple 5/5) while a NilPy STRING was 0/5 and a user-class instance
  0/5 -- exactly the split between "reaches this helper" and "the codegen emits
  its own atomic". The Pascal spelling of the same probe (two threads growing
  dynamic arrays of strings through palthreadobj.TThread) is 0/5, so the
  threadsafe HEAP was never the defect. The fault lands in PyListGrow's copy
  loop reading `l.FItems` as nil with FLen > 0 -- a use-after-free from a lost
  decrement -- and `objdump` on a -g build counted 142 lock prefixes in the
  binary and ZERO inside PXXObjRetain/PXXObjRelease.

  The guard is PXX_THREADSAFE and not `SOFTLOCK or HARDLOCK` on purpose:
  paslexer.inc says in its own words that those two "say WHICH LOCK
  IMPLEMENTATION is in use ... gating on one keys off a correlated
  implementation detail rather than the thing meant". The thing meant is
  --threadsafe, and compiler.pas refuses --threadsafe on every target that
  cannot lower IR_ATOMIC, so __pxxatomic_add is available wherever this arm can
  be taken (verified on x86-64: `lock xadd %eax,(%rcx)`).
  The default build defines neither, so it stays byte-identical. }
{$ifdef PXX_THREADSAFE}
  tsIgnore := __pxxatomic_add(Pointer(base), 1);
{$else}
  PMachineWord(base)^ := PMachineWord(base)^ + 1;
{$endif}
{$ifdef PXX_OBJTRACE}
  PXXObjTrace(Ord('R'), p, PMachineWord(base)^, -1);
{$endif}
end;

procedure PXXObjRelease(p: Pointer);
var base, rc, t: Int64;
begin
  if p = nil then Exit;
  { PXXObjPlausible and PXXHdrRC spelled out: this pair is called for every
    container held in a variant slot, and the two calls were a measurable
    share of lekkerzeilen's profile (~5.5%) on their own. }
  if (HeapLow = 0) or ((Int64(p) and 7) <> 0) or (Int64(p) < HeapLow + 24) or
     (Int64(p) >= HeapHigh) then Exit;
  base := Int64(p) - PXX_HDR_SIZE + PXX_HDR_RC;   { refcount slot; the spare/magic is at base+8 }
  t := PMachineWord(base + 8)^;
  if (t <> PXX_OBJ_MAGIC) and (t <> PXX_OBJ_MAGIC_RAW) and
     (t <> PXX_OBJ_MAGIC_RAW2) and (t <> PXX_OBJ_MAGIC_DONE) then
  begin
{$ifdef PXX_HEAP_DEBUG}
    { Releasing an object that is already in quarantine — a double release, the
      other half of the retain case above. }
    if PXXDbgIsPoisonWord(t) then
    begin
      HeapDbgPend := 4;
      HeapDbgAddr := Int64(p);
      PXXDbgFlush;
    end;
{$endif}
    Exit;                                  { not ours }
  end;
{ The release half of the retain above, and the half that actually corrupts:
  a lost DECREMENT frees a live object, and exactly one thread must see the
  count reach zero. PXX_THREADSAFE, not PXX_TS_SOFTLOCK -- see PXXObjRetain. }
{$ifdef PXX_THREADSAFE}
  rc := __pxxatomic_add(Pointer(base), -1) - 1;   { returns the OLD value }
{$else}
  rc := PMachineWord(base)^ - 1;
  PMachineWord(base)^ := rc;
{$endif}
{$ifdef PXX_OBJTRACE}
  PXXObjTrace(Ord('r'), p, rc, -1);
{$endif}
  if rc = 0 then
  begin
{$ifdef PXX_OBJTRACE}
    PXXObjTrace(Ord('F'), p, 0, -1);
{$endif}
    { Run the type finalizer (releases children, recursing back through here)
      before the block goes away. Installed by pylib; nil in programs that
      never construct a refcounted object. }
    if PXXObjFinalizeHook <> nil then
    begin
      if t = PXX_OBJ_MAGIC_RAW then
        PXXObjFinalizeHook(p, 1)
      else if t = PXX_OBJ_MAGIC_RAW2 then
        PXXObjFinalizeHook(p, 2)
      else if t = PXX_OBJ_MAGIC_DONE then
        PXXObjFinalizeHook(p, 3)
      else
        PXXObjFinalizeHook(p, 0);
      if PXXObjRevived then
      begin
        PXXObjRevived := False;
        Exit;
      end;
    end;
{$ifdef PXX_CYCLE_GC}
    PXXGcUnlink(PXXHdrBase(p) - PXX_GC_PREFIX);
    PXXFree(Pointer(PXXHdrBase(p) - PXX_GC_PREFIX));
{$else}
    PXXFree(Pointer(PXXHdrBase(p)));
{$endif}
  end;
end;

{$ifdef PXX_CYCLE_GC}
function PXXGcTracked: NativeInt;
begin
  PXXGcTracked := PXXGcCount;
end;

{ Is c a tracked object? Under this define every block carrying one of the
  object magics came from PXXObjAlloc*, so the magic IS membership; the
  plausibility test keeps a code address, an int or a static block from being
  read at all. }
function PXXGcIsObj(c: Pointer): Boolean;
var t: Int64;
begin
  PXXGcIsObj := False;
  if c = nil then Exit;
  if not PXXObjPlausible(c) then Exit;
  if Int64(c) - PXX_HDR_SIZE - PXX_GC_PREFIX < HeapLow then Exit;
  t := PMachineWord(Int64(c) - 8)^;
  PXXGcIsObj := (t = PXX_OBJ_MAGIC) or (t = PXX_OBJ_MAGIC_RAW) or
                (t = PXX_OBJ_MAGIC_RAW2) or (t = PXX_OBJ_MAGIC_DONE);
end;

function PXXGcRefsAt(h: Pointer): Int64;      { address of h's gcrefs word }
begin
  PXXGcRefsAt := Int64(h) - PXX_HDR_SIZE - PXX_GC_PREFIX + 16;
end;

function PXXGcKindOf(h: Pointer): NativeInt;  { the finalizer's rawKind }
var t: Int64;
begin
  t := PMachineWord(Int64(h) - 8)^;
  if t = PXX_OBJ_MAGIC_RAW then PXXGcKindOf := 1
  else if t = PXX_OBJ_MAGIC_RAW2 then PXXGcKindOf := 2
  else if t = PXX_OBJ_MAGIC_DONE then PXXGcKindOf := 3
  else PXXGcKindOf := 0;
end;

procedure PXXGcVisitObj(slot: Pointer; mode: NativeInt);
var c: Pointer; g: Int64;
begin
  if slot = nil then Exit;
  c := Pointer(PMachineWord(slot)^);
  if not PXXGcIsObj(c) then Exit;
  g := PXXGcRefsAt(c);
  if mode = 0 then
    PMachineWord(g)^ := PMachineWord(g)^ - 1
  else if mode = 1 then
  begin
    if PMachineWord(g)^ <> PXX_GC_REACHED then
    begin
      PMachineWord(g)^ := PXX_GC_REACHED;
      PMachineWord(PXXGcWork + PXXGcWorkLen * 8)^ := Int64(c);
      PXXGcWorkLen := PXXGcWorkLen + 1;
    end;
  end
  else
  begin
    PMachineWord(slot)^ := 0;
    PXXObjRelease(c);
  end;
end;

procedure PXXGcVisitVar(slot: Pointer; mode: NativeInt);
begin
  if slot = nil then Exit;
  if (PMachineWord(slot)^ < VT_OBJ_FIRST) or (PMachineWord(slot)^ > VT_OBJ_LAST) then Exit;
  if mode = 2 then
  begin
    if PXXGcIsObj(Pointer(PMachineWord(Int64(slot) + 8)^)) then
      PXXVarClear(slot);
  end
  else
    PXXGcVisitObj(Pointer(Int64(slot) + 8), mode);
end;

{ The descriptor walk PXXRecordRelease does, with the leaf action swapped for a
  visit: kind 5 (variant) and kind 6 (NilPy class field) are the object
  holders, kind 3 (a nested record) recurses. Strings, dynarrays and promo
  ints own no object a cycle can run through -- a dynarray of records holding
  objects is the one shape skipped that could, and skipping it is the SAFE
  direction (see the header). }
procedure PXXGcWalkRecord(recAddr: Pointer; desc: Pointer; mode: NativeInt);
var memberCount, i, j, offset, kind, arrayCount, typeRef: Integer;
    memberPtr, memberSize: Int64;
    memberAddr, itemAddr, subDesc: Pointer;
begin
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;
    memberAddr := Pointer(Int64(recAddr) + offset);
    subDesc := nil;
    if kind = 3 then
    begin
      subDesc := Pointer(memberPtr + 12 + typeRef);
      memberSize := PInt32(Int64(subDesc) + 4)^;
    end
    else if kind = 5 then
      memberSize := 16
    else
      memberSize := SizeOf(Pointer);
    if (kind = 3) or (kind = 5) or (kind = 6) then
    begin
      j := 0;
      while j < arrayCount do
      begin
        itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
        if kind = 3 then PXXGcWalkRecord(itemAddr, subDesc, mode)
        else if kind = 5 then PXXGcVisitVar(itemAddr, mode)
        else PXXGcVisitObj(itemAddr, mode);
        j := j + 1;
      end;
    end;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
end;

procedure PXXGcWalkFields(inst: Pointer; mode: NativeInt);
var vmt, desc: Pointer;
begin
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  desc := Pointer(PMachineWord(Pointer(Int64(vmt) - 16))^);
  if desc = nil then Exit;
  PXXGcWalkRecord(inst, desc, mode);
end;

function PXXGcCollect: NativeInt;
var r: Int64; h: Pointer; g, t: Int64;
    n, i, nGarbage: NativeInt;
begin
  PXXGcCollect := 0;
{$ifdef PXX_THREADSAFE}
  Exit;                      { see the header: no stopping the other threads }
{$endif}
  if PXXGcTraverseHook = nil then Exit;
  if PXXGcBusy then Exit;    { a destructor run by phase 4 calling collect() }
  if PXXGcCount = 0 then Exit;
  PXXGcBusy := True;
  n := PXXGcCount;
  PXXGcWork := Int64(PXXAlloc(n * 8 + 8, 8));
  PXXGcWorkLen := 0;

  { 1. copy the counts. A DONE object (its destructor ran, an explicit Free)
       is never collected: it is pinned as a root. }
  r := PXXGcHead;
  while r <> 0 do
  begin
    h := Pointer(r + PXX_GC_PREFIX + PXX_HDR_SIZE);
    t := PMachineWord(Int64(h) - 8)^;
    if t = PXX_OBJ_MAGIC_DONE then PMachineWord(r + 16)^ := 1000000000
    else PMachineWord(r + 16)^ := PMachineWord(PXXHdrRC(h))^;
    r := PMachineWord(r + 8)^;
  end;
  { 2. subtract the internal references }
  r := PXXGcHead;
  while r <> 0 do
  begin
    h := Pointer(r + PXX_GC_PREFIX + PXX_HDR_SIZE);
    PXXGcTraverseHook(h, PXXGcKindOf(h), 0);
    r := PMachineWord(r + 8)^;
  end;
  { 3. what is still counted is held from outside: mark it and everything it
       reaches. A NEGATIVE leftover would mean the traverse saw a reference
       the count does not hold; it is treated as a root, never as garbage. }
  r := PXXGcHead;
  while r <> 0 do
  begin
    g := PMachineWord(r + 16)^;
    if (g <> 0) and (g <> PXX_GC_REACHED) then
    begin
      PMachineWord(r + 16)^ := PXX_GC_REACHED;
      PMachineWord(PXXGcWork + PXXGcWorkLen * 8)^ := r + PXX_GC_PREFIX + PXX_HDR_SIZE;
      PXXGcWorkLen := PXXGcWorkLen + 1;
    end;
    r := PMachineWord(r + 8)^;
  end;
  while PXXGcWorkLen > 0 do
  begin
    PXXGcWorkLen := PXXGcWorkLen - 1;
    h := Pointer(PMachineWord(PXXGcWork + PXXGcWorkLen * 8)^);
    PXXGcTraverseHook(h, PXXGcKindOf(h), 1);
  end;
  { 4. the garbage: gcrefs still 0. Gathered first (the list changes under
       the clear), each held by one reference so that no clear frees a block
       another garbage object still points at. }
  nGarbage := 0;
  r := PXXGcHead;
  while r <> 0 do
  begin
    if PMachineWord(r + 16)^ = 0 then
    begin
      h := Pointer(r + PXX_GC_PREFIX + PXX_HDR_SIZE);
      PMachineWord(PXXGcWork + nGarbage * 8)^ := Int64(h);
      nGarbage := nGarbage + 1;
    end;
    r := PMachineWord(r + 8)^;
  end;
  i := 0;
  while i < nGarbage do
  begin
    PXXObjRetain(Pointer(PMachineWord(PXXGcWork + i * 8)^));
    i := i + 1;
  end;
  i := 0;
  while i < nGarbage do
  begin
    h := Pointer(PMachineWord(PXXGcWork + i * 8)^);
    PXXGcTraverseHook(h, PXXGcKindOf(h), 2);
    i := i + 1;
  end;
  i := 0;
  while i < nGarbage do
  begin
    PXXObjRelease(Pointer(PMachineWord(PXXGcWork + i * 8)^));
    i := i + 1;
  end;
  PXXFree(Pointer(PXXGcWork));
  PXXGcWork := 0;
  PXXGcBusy := False;
  PXXGcCollect := nGarbage;
end;
{$endif}

{ NO LONGER GATED ON THE PROFILE -- these bodies are pure pointer/memory code.
  The individual arms that reach a COM interface, a variant or a NilPy promo
  field ARE still profile-gated, because those SURFACES are excluded on an ESP
  target; the walk that visits them is not. The unit header already states the
  principle: none of these bodies is unimplementable on an ESP chip.
  feature-a-one-guard-excludes-both-the-unimplementable-and-the-merely-adjacent }
{ Forward only where the BODY exists — PXXClassFinalize is itself inside
  {$ifndef PXX_ESP}, so an unconditional forward left it unresolved on the
  ESP profile (test-emit-obj: "unresolved forward: PXXClassFinalize"). }
procedure PXXRecordZeroManaged(recAddr: Pointer; desc: Pointer);
{ Store a valid EMPTY state into every managed member, releasing nothing.

  Two callers with opposite reasons for wanting it, which is why it is its own
  walk rather than folded into either:
  - Initialize: the incoming bytes are NOT references. Releasing them would
    decrement a refcount through whatever GetMem last left there.
  - Finalize, after PXXRecordRelease: what makes a second Finalize decrement
    nothing. Losing that turns the obvious double-Finalize into a heap
    corruption instead of a no-op.

  A zeroed slot IS the empty state for every managed kind here: a nil string
  handle is '' , a nil dyn-array handle is length 0, a nil interface/object
  reference is nil, and varEmpty is 0. Variants are zeroed as bytes rather than
  PXXVarClear'd for the Initialize reason above -- PXXVarClear reads the tag
  first, and on garbage that is a deref of a garbage pointer. }
var
  memberCount, i, j: Integer;
  memberPtr: Int64;
  offset, kind, arrayCount, typeRef: Integer;
  memberAddr, itemAddr: Pointer;
  subDesc: Pointer;
  memberSize, k: Int64;
begin
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;
    memberAddr := Pointer(Int64(recAddr) + offset);
    subDesc := Pointer(memberPtr + 12 + typeRef);
    if kind = 3 then memberSize := PInt32(Int64(subDesc) + 4)^
    else if kind = 5 then memberSize := 16   { Variant slot: [tag:8][payload:8] }
    else if kind = 7 then memberSize := typeRef  { promo: width is per-target }
    else memberSize := SizeOf(Pointer);
    j := 0;
    while j < arrayCount do
    begin
      itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
      case kind of
        1: PMachineWord(itemAddr)^ := 0;                     { String handle }
        2: PMachineWord(itemAddr)^ := 0;                     { DynArray handle }
        3: PXXRecordZeroManaged(itemAddr, subDesc);   { nested record }
        4: PMachineWord(itemAddr)^ := 0;                     { COM interface }
        5: begin                                      { Variant: varEmpty = all zero }
             k := 0;
             while k < memberSize do
             begin
               PByte(Int64(itemAddr) + k)^ := 0;
               k := k + 1;
             end;
           end;
        6: PMachineWord(itemAddr)^ := 0;                     { NilPy class reference }
        7: begin                                      { promo: all-zero = inline 0 }
             k := 0;
             while k < memberSize do
             begin
               PByte(Int64(itemAddr) + k)^ := 0;
               k := k + 1;
             end;
           end;
      end;
      j := j + 1;
    end;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
end;

procedure PXXRecordInitialize(recAddr: Pointer; desc: Pointer);
{ Initialize(x): put the managed members into a valid empty state WITHOUT
  releasing -- the incoming bytes are not references, which is the whole point.
  Unmanaged members are left alone (FPC does the same); a caller who wants the
  whole record cleared has FillChar, and FillChar over managed fields is the
  hazard this intrinsic exists to replace. }
begin
  PXXRecordZeroManaged(recAddr, desc);
end;

procedure PXXRecordFinalize(recAddr: Pointer; desc: Pointer);
{ Finalize(x): release each managed member's REFERENCE, then nil it.

  Releases a reference, not the object: a string at refcount 3 because copies
  exist goes to 2 and the copies stay valid. And it nils, so a second Finalize
  on the same storage decrements nothing. }
begin
  { the interfaces have a walk of their own; without it they were blanked and
    their objects never freed
    bug-p-finalize-of-interfaces-and-of-arrays-of-two-dimensions }
  PXXRecordReleaseIntf(recAddr, desc);
  PXXRecordRelease(recAddr, desc);
  PXXRecordZeroManaged(recAddr, desc);
end;

procedure PXXRecordInitializeN(recAddr: Pointer; desc: Pointer; count: NativeInt; elemSize: NativeInt);
{ The count form, as a loop over the one-element helper rather than a second
  descriptor walk: one implementation of what Initialize MEANS, n times.

  A non-positive count is a no-op and not an error. FPC's own callers reach this
  with a freshly-emptied container (`Finalize(FItems^, FCount)` right after
  FCount became 0), so refusing 0 would refuse the commonest legal call. }
var i: NativeInt;
begin
  if elemSize <= 0 then Exit;
  i := 0;
  while i < count do
  begin
    PXXRecordInitialize(Pointer(Int64(recAddr) + i * elemSize), desc);
    i := i + 1;
  end;
end;

procedure PXXRecordFinalizeN(recAddr: Pointer; desc: Pointer; count: NativeInt; elemSize: NativeInt);
{ Finalize's twin of the above, and idempotent for the same reason the
  one-element form is: each element is released and then nil'd, so a second
  Finalize over the same range decrements nothing. }
var i: NativeInt;
begin
  if elemSize <= 0 then Exit;
  i := 0;
  while i < count do
  begin
    PXXRecordFinalize(Pointer(Int64(recAddr) + i * elemSize), desc);
    i := i + 1;
  end;
end;

{ PXXClassFinalize's forward used to sit here; it is declared in the
  interface now, with the rest of the code generator's entry points. }
{ (end of the formerly profile-gated span) }

{ Free an instance whichever population it belongs to: headered -> release
  (rc discipline), plain GetMem -> ordinary free. This is what the FreeMem
  tail of a `.Free` desugar lowers to in a NilPy compilation, so hand-written
  Pascal units (pyeval's TPyList arg lists, a user unit's obj.Free) stay
  correct when construction is rerouted through PXXObjAlloc.

  It owns the managed-field finalization for BOTH populations, and that is
  not a detail: the desugar used to emit PXXClassFinalize itself and then
  call here, so a headered instance was finalized twice — once inline, once
  again through PXXObjRelease's rc=0 hook (PyObjFinalize -> PXXClassFinalize).
  Every AnsiString field was released twice, so a string the CALLER still
  owned died at the second release (bug-heap-dict-literal-then-two-parses-
  corrupts: json.pas's `rd.FSrc := src` dropped the caller's own reference,
  and the freed block came back from the allocator while still in use).
  One destruction, one finalize:
    - headered -> PXXObjRelease only; it finalizes at rc=0 and NOT before, so
      an instance still referenced elsewhere also stops being finalized early;
    - plain GetMem -> finalize here, then free, exactly the old inline order. }
{$ifdef PXX_FREEINSTANCE}
{ TObject.FreeInstance: the managed fields by the runtime class, then the
  memory -- exactly the inline tail Free has in a program without an
  override. `inherited FreeInstance` at the root lands here. }
procedure PXXFreeInstanceDefault(inst: Pointer);
begin
  if inst = nil then Exit;
{$ifndef PXX_ESP}
  PXXClassFinalize(inst);
{$endif}
  FreeMem(inst);
end;

type
  TPXXFreeInstProc = procedure(inst: Pointer);

{ Free's tail when some class overrides FreeInstance (FreeInstDispatch):
  [inst] = VMT, [VMT-8] = the class RTTI. Its flatCount word's bit 25
  (RTTI_FLAT_HAS_EXT) says an EXTENDED CLASS DATA block sits below the VMT;
  ext slot 1 (VMT-32) is the effective FreeInstance, called with the
  instance as Self. Owner's design, 2026-12-10;
  decide-a-tobject-freeinstance-needs-a-root-slot }
procedure PXXFreeInstance(inst: Pointer);
var vmt, rtti: Int64; fi: Pointer;
begin
  if inst = nil then Exit;
  vmt := Int64(PMachineWord(inst)^);
  rtti := Int64(PMachineWord(vmt - 8)^);
  if (rtti <> 0) and ((PMachineWord(rtti + 112)^ and $2000000) <> 0) then
  begin
    fi := Pointer(PMachineWord(vmt - 24 - 8 * 1)^);
    if fi <> nil then begin TPXXFreeInstProc(fi)(inst); Exit; end;
  end;
  PXXFreeInstanceDefault(inst);
end;
{$endif}

type
  TPXXHookProc = procedure(inst: Pointer);

function PXXExtSlot(inst: Pointer; slot: Integer): Pointer;
{ word `slot` of the extended class data (EXT_SLOT_* in defs.inc) of inst's
  class, nil if it has none; see PXXFreeInstance }
var vmt, rtti: Int64;
begin
  Result := nil;
  vmt := Int64(PMachineWord(inst)^);
  rtti := Int64(PMachineWord(vmt - 8)^);
  if (rtti <> 0) and ((PMachineWord(rtti + 112)^ and $2000000) <> 0) then
    Result := Pointer(PMachineWord(vmt - 24 - 8 * slot)^);
end;

procedure PXXAfterConstruction(inst: Pointer);
var p: Pointer;
begin
  p := PXXExtSlot(inst, 2);
  if p <> nil then TPXXHookProc(p)(inst);
end;

type
  TPXXMsgProc = procedure(inst, msg: Pointer);

{ TObject.DefaultHandler: a class's override, else nothing }
procedure PXXDefaultHandler(inst: Pointer; var msg);
var p: Pointer;
begin
  p := PXXExtSlot(inst, 5);
  if p <> nil then TPXXMsgProc(p)(inst, @msg);
end;

{ TObject.Dispatch: the message starts with its number. The class's
  (number, code) pairs follow the fixed slots of its extended data, a
  descendant's before its ancestors', so the first match is the one. }
procedure PXXDispatchDefault(inst: Pointer; var msg);
var n, i: Integer; id: LongWord; p: Pointer;
begin
  n := Integer(PtrInt(PXXExtSlot(inst, 0)));
  id := PLongWord(@msg)^;
  i := 7;
  while i < n do
  begin
    p := PXXExtSlot(inst, i + 1);
    if p = nil then i := n   { the texts follow, see PXXDispatchStr }
    else if LongWord(PtrInt(PXXExtSlot(inst, i))) = id then
    begin
      TPXXMsgProc(p)(inst, @msg);
      Exit;
    end;
    i := i + 2;
  end;
  PXXDefaultHandler(inst, msg);
end;

{ TObject.DispatchStr: the message starts with its text, a ShortString. The
  pairs of the methods with a text follow the (0, nil) one; the id word holds
  the distance from itself to the text. DefaultHandlerStr does nothing. }
procedure PXXDispatchStr(inst: Pointer; var msg);
var n, i, j: Integer; p: Pointer; w: Int64; a, b: PByte; texts, same: Boolean;
begin
  n := Integer(PtrInt(PXXExtSlot(inst, 0)));
  a := PByte(@msg);
  i := 7;
  texts := False;
  while i < n do
  begin
    p := PXXExtSlot(inst, i + 1);
    if p = nil then texts := True
    else if texts then
    begin
      w := Int64(PMachineWord(inst)^) - 24 - 8 * i;
      b := PByte(w + PMachineWord(w)^);
      same := a^ = b^;
      j := a^;
      while same and (j > 0) do
      begin
        same := PByte(Int64(a) + j)^ = PByte(Int64(b) + j)^;
        Dec(j);
      end;
      if same then
      begin
        TPXXMsgProc(p)(inst, @msg);
        Exit;
      end;
    end;
    i := i + 2;
  end;
end;

{ `inherited DefaultHandler(m)` at the root }
procedure PXXNoHandler(inst: Pointer; var msg);
begin
end;

procedure PXXDispatch(inst: Pointer; var msg);
var p: Pointer;
begin
  p := PXXExtSlot(inst, 6);
  if p <> nil then TPXXMsgProc(p)(inst, @msg)
  else PXXDispatchDefault(inst, msg);
end;

procedure PXXDestroyOuter(inst: Pointer);
var p: Pointer;
begin
  p := PXXExtSlot(inst, 3);
  if p <> nil then TPXXHookProc(p)(inst);
  p := PXXExtSlot(inst, 4);
  if p <> nil then TPXXHookProc(p)(inst);
end;

procedure PXXObjFree(p: Pointer);
begin
  if p = nil then Exit;
  if PXXObjPlausible(p) and ((PMachineWord(Int64(p) - 8)^ = PXX_OBJ_MAGIC) or
                             (PMachineWord(Int64(p) - 8)^ = PXX_OBJ_MAGIC_DONE)) then
  begin
    { The desugar has just run the Destroy chain: say so in the header, so the
      last release (now, or later if Python still holds it) does not run it a
      second time. }
    PMachineWord(Int64(p) - 8)^ := PXX_OBJ_MAGIC_DONE;
    PXXObjRelease(p);
  end
  else
  begin
{ NO LONGER GATED ON THE PROFILE -- these bodies are pure pointer/memory code.
  The individual arms that reach a COM interface, a variant or a NilPy promo
  field ARE still profile-gated, because those SURFACES are excluded on an ESP
  target; the walk that visits them is not. The unit header already states the
  principle: none of these bodies is unimplementable on an ESP chip.
  feature-a-one-guard-excludes-both-the-unimplementable-and-the-merely-adjacent }
    PXXClassFinalize(p);   { ESP has no class-layout finalizer to run }
{ (end of the formerly profile-gated span) }
    PXXFree(p);
  end;
end;

procedure PXXClassRunDestructor(inst: Pointer);
type TPXXDtor = procedure(Inst: Pointer);
const
  RTTI_FLATWORD = 112;          { defs.inc: flatCount, with RTTI_FLAT_HAS_DTOR }
  RTTI_DTOR     = 128;          { defs.inc: RTTI_CLS_SIZE's destructor slot }
  FLAT_HAS_DTOR = $1000000;
var vmt, rtti, code: Pointer;
    d: TPXXDtor;
begin
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  rtti := Pointer(PMachineWord(Pointer(Int64(vmt) - 8))^);
  if rtti = nil then Exit;
  if (PMachineWord(Pointer(Int64(rtti) + RTTI_FLATWORD))^ and FLAT_HAS_DTOR) = 0 then Exit;
  code := Pointer(PMachineWord(Pointer(Int64(rtti) + RTTI_DTOR))^);
  if code = nil then Exit;
  { Mark it destroyed and hold a reference for the destructor's duration. The
    count is already 0 here; a destructor that passes Self somewhere which
    retains and releases it would otherwise take it back to 0 and finalize the
    instance a second time from inside its own destructor. The caller frees
    the block afterwards whatever the count reads. }
  PMachineWord(Int64(inst) - 8)^ := PXX_OBJ_MAGIC_DONE;
  PMachineWord(PXXHdrRC(inst))^ := 1;
  d := TPXXDtor(code);
  d(inst);
end;

{ COM/ARC interface refcount helpers. `p` is the ADDRESS OF THE SLOT holding an
  interface value, and that value is ONE WORD -- the instance pointer. The IMT
  is not in it and never was passed in: it is recovered from the instance's RTTI
  by PXXIntfIMTOf(inst, ifaceId), which is exactly what lets the value stay a
  single pointer. (This paragraph described a 16-byte fat pointer {IMT@0,
  instance@8} until 2026-09-09; the bodies below have read `PMachineWord(p)^` as
  the instance for longer than that.) The IMT is the
  implementing class's Interface Method Table: a vector of code addresses,
  slot 1 = _AddRef, slot 2 = _Release (slot 0 = QueryInterface), so the call
  dispatches polymorphically into the concrete TInterfacedObject-derived method.
  Both are nil-safe (an uninitialised interface var is all-zero); _Release at
  zero frees the instance inside the dispatched method. }
{$ifndef PXX_ESP}
{ Blob offsets (see rtti_emit.inc / defs.inc RTTI_*): the class RTTI blob is at
  [[inst] - 8] (the backlink word before the VMT); its interface table is
  {GUID:16, IMT:8, id:8} entries. The parent chain is walked so an inherited
  implementation resolves. }
const
  PXXH_RTTI_PARENT  = 8;
  PXXH_RTTI_IFCOUNT = 80;
  PXXH_RTTI_IFACES  = 88;
  PXXH_RTTI_IFSIZE  = 32;
  PXXH_RTTI_IF_IMT  = 16;
  PXXH_RTTI_IF_ID   = 24;
  { The ID word is {com-flag: bit 24, class index: low 24} -- defs.inc
    RTTI_IF_ID_COM. Masked before every compare, so an entry an OLDER emitter
    wrote (plain index, flag clear) still matches and the encoding change costs
    nothing across a bootstrap.
    BIT 24 BECAUSE THIS WORD IS READ THROUGH PMachineWord, WHICH IS FOUR BYTES
    ON A 32-BIT TARGET. At bit 32 the flag was invisible on i386 and the Any
    helpers silently became no-ops -- measured, not anticipated. }
  PXXH_IF_ID_MASK   = $FFFFFF;
  PXXH_IF_ID_COM    = $1000000;
  { a property implements it: slot 0 is the routine that hands the interface out }
  PXXH_IF_ID_DELEG  = $2000000;

type
  TPXXIntfGetter = procedure(inst, slot: Pointer);

function PXXIntfIMTOf(inst: Pointer; ifaceId: NativeInt): Pointer;
var rtti, ifaces, e, vmt: Pointer; cnt, i: NativeInt;
begin
  Result := nil;
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  rtti := Pointer(PMachineWord(Pointer(Int64(vmt) - 8))^);
  while rtti <> nil do
  begin
    cnt := NativeInt(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFCOUNT))^);
    ifaces := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFACES))^);
    if (cnt > 0) and (ifaces <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(Int64(ifaces) + i * PXXH_RTTI_IFSIZE);
        if (NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^) and PXXH_IF_ID_MASK) = ifaceId then
        begin
          Result := Pointer(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_IMT))^);
          Exit;
        end;
      end;
    rtti := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_PARENT))^);
  end;
end;

function PXXIntfComIMTOf(inst: Pointer): Pointer;
{ The IMT of the first REFERENCE-COUNTED interface this instance implements, or
  nil when it implements none. For a caller that holds only the INSTANCE -- a
  variant slot, say, which has 16 bytes for {tag, payload} and nowhere to put an
  interface id.

  WHY NOT SIMPLY THE FIRST ENTRY. Measured 2026-09-09: for a COM class every IMT
  carries the SAME _AddRef/_Release pair -- three entries on one class, one of
  them a GUID-less interface, all three identical -- so any entry would do. But
  under {$interfaces corba} on a plain TObject descendant, IMT slots 0/1/2 are
  the interface's OWN first three methods (measured: the addresses of A1, A2 and
  A3), so the same walk would call a user method as if it were _Release, with
  the right argument count and no diagnostic. Nothing else in the entry
  separates the two populations: a CORBA interface may carry a GUID and a COM
  one may not, which is why the flag is in the ID word rather than inferred.

  nil is a REFUSAL, not a miss -- a caller must do nothing rather than guess,
  which is why this is its own function and not a sentinel ifaceId. }
var rtti, ifaces, e, vmt: Pointer; cnt, i: NativeInt;
begin
  Result := nil;
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  rtti := Pointer(PMachineWord(Pointer(Int64(vmt) - 8))^);
  while rtti <> nil do
  begin
    cnt := NativeInt(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFCOUNT))^);
    ifaces := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFACES))^);
    if (cnt > 0) and (ifaces <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(Int64(ifaces) + i * PXXH_RTTI_IFSIZE);
        if (NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^) and (PXXH_IF_ID_COM or PXXH_IF_ID_DELEG)) = PXXH_IF_ID_COM then
        begin
          Result := Pointer(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_IMT))^);
          Exit;
        end;
      end;
    rtti := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_PARENT))^);
  end;
end;

function PXXIntfAddRefAny(inst: Pointer): NativeInt;
{ _AddRef through any refcounted IMT the instance carries; a no-op returning 0
  when it carries none. }
var imt: Pointer; fn: TPXXIntfMethod;
begin
  Result := 0;
  if inst = nil then Exit;
  imt := PXXIntfComIMTOf(inst);
  if imt = nil then Exit;
  fn := TPXXIntfMethod(Pointer(PMachineWord(Pointer(Int64(imt) + IMT_ADDREF_OFF))^));
  Result := fn(inst);
end;

function PXXIntfReleaseAny(inst: Pointer): NativeInt;
{ _Release through any refcounted IMT the instance carries; a no-op returning 0
  when it carries none. }
var imt: Pointer; fn: TPXXIntfMethod;
begin
  Result := 0;
  if inst = nil then Exit;
  imt := PXXIntfComIMTOf(inst);
  if imt = nil then Exit;
  fn := TPXXIntfMethod(Pointer(PMachineWord(Pointer(Int64(imt) + IMT_RELEASE_OFF))^));
  Result := fn(inst);
end;

function PXXIntfAddRefRaw(inst: Pointer; ifaceId: NativeInt): NativeInt;
var imt: Pointer; fn: TPXXIntfMethod;
begin
  Result := 0;
  if inst = nil then Exit;
  imt := PXXIntfIMTOf(inst, ifaceId);
  if imt = nil then Exit;
  fn := TPXXIntfMethod(Pointer(PMachineWord(Pointer(Int64(imt) + IMT_ADDREF_OFF))^));
  Result := fn(inst);
end;

function PXXIntfAddRef(p: Pointer; ifaceId: NativeInt): NativeInt;
var inst: Pointer;
begin
  Result := 0;
  if p = nil then Exit;
  inst := Pointer(PMachineWord(p)^);
  Result := PXXIntfAddRefRaw(inst, ifaceId);
end;

function PXXIntfRelease(p: Pointer; ifaceId: NativeInt): NativeInt;
var imt, inst: Pointer; fn: TPXXIntfMethod;
begin
  Result := 0;
  if p = nil then Exit;
  inst := Pointer(PMachineWord(p)^);
  if inst = nil then Exit;
  imt := PXXIntfIMTOf(inst, ifaceId);
  if imt = nil then Exit;
  fn := TPXXIntfMethod(Pointer(PMachineWord(Pointer(Int64(imt) + IMT_RELEASE_OFF))^));
  Result := fn(inst);
end;

{ ARC-correct interface->interface assignment: retain the source, then release
  the old destination (this order is safe when dest and src alias), then copy the
  single-word value. }
procedure PXXIntfAssign(dest, src: Pointer; ifaceId: NativeInt);
begin
  PXXIntfAddRef(src, ifaceId);
  PXXIntfRelease(dest, ifaceId);
  PMachineWord(dest)^ := PMachineWord(src)^;
end;

procedure PXXIntfCast(inst, slot: Pointer; ifaceId: NativeInt);
{ slot := inst as interface ifaceId, counted; for an interface that some class
  hands out by a property (RTTI_IF_ID_DELEG) }
var rtti, ifaces, e: Pointer; cnt, i, id: NativeInt;
begin
  PMachineWord(slot)^ := 0;
  if inst = nil then Exit;
  rtti := Pointer(PMachineWord(Pointer(Int64(PMachineWord(inst)^) - 8))^);
  while rtti <> nil do
  begin
    cnt := NativeInt(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFCOUNT))^);
    ifaces := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFACES))^);
    if ifaces <> nil then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(Int64(ifaces) + i * PXXH_RTTI_IFSIZE);
        id := NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^);
        if (id and PXXH_IF_ID_MASK) = ifaceId then
        begin
          if (id and PXXH_IF_ID_DELEG) <> 0 then
            TPXXIntfGetter(Pointer(PMachineWord(Pointer(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_IMT))^))^))(inst, slot)
          else
          begin
            PMachineWord(slot)^ := NativeInt(inst);
            if (id and PXXH_IF_ID_COM) <> 0 then PXXIntfAddRefRaw(inst, ifaceId);
          end;
          Exit;
        end;
      end;
    rtti := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_PARENT))^);
  end;
end;

{ GUID-keyed interface lookup for TInterfacedObject.QueryInterface — the same
  RTTI-blob walk as PXXIntfIMTOf, but matched on the 16-byte GUID at entry
  offset 0 instead of the interface id (a duplicate of builtin's
  __pxxGetInterface, which lives in a unit builtinheap must not depend on).
  Writes the instance pointer (an interface value IS the instance — FPC ABI)
  through objOut on a hit. }
function PXXTIOGetInterface(inst: Pointer; iid: Pointer; objOut: Pointer): NativeInt;
var
  vmt, rtti, ifaces, e: Pointer;
  cnt, i, j: NativeInt;
  pa, pb: PByte;
  same: Boolean;
begin
  Result := 0;
  if (inst = nil) or (iid = nil) then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  rtti := Pointer(PMachineWord(Pointer(Int64(vmt) - 8))^);
  while rtti <> nil do
  begin
    cnt := NativeInt(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFCOUNT))^);
    ifaces := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_IFACES))^);
    if (cnt > 0) and (ifaces <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(Int64(ifaces) + i * PXXH_RTTI_IFSIZE);
        same := True;
        for j := 0 to 15 do
        begin
          pa := PByte(Int64(e) + j);
          pb := PByte(Int64(iid) + j);
          if pa^ <> pb^ then begin same := False; Break; end;
        end;
        if same then
        begin
          if (objOut <> nil) and ((NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^) and PXXH_IF_ID_DELEG) <> 0) then
          begin
            PMachineWord(objOut)^ := 0;
            TPXXIntfGetter(Pointer(PMachineWord(Pointer(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_IMT))^))^))(inst, objOut);
          end
          else if objOut <> nil then
          begin
            PMachineWord(objOut)^ := NativeInt(inst);
            { the caller owns what it is handed }
            if (NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^) and PXXH_IF_ID_COM) <> 0 then
              PXXIntfAddRefRaw(inst, NativeInt(PMachineWord(Pointer(Int64(e) + PXXH_RTTI_IF_ID))^) and PXXH_IF_ID_MASK);
          end;
          Result := 1;
          Exit;
        end;
      end;
    rtti := Pointer(PMachineWord(Pointer(Int64(rtti) + PXXH_RTTI_PARENT))^);
  end;
end;

function TInterfacedObject.QueryInterface(constref IID: TGuid; out Obj): HResult;
begin
  if PXXTIOGetInterface(Pointer(Self), @IID, @Obj) <> 0 then
    Result := 0
  else
    Result := HResult($80004002);   { E_NOINTERFACE }
end;

function TInterfacedObject._AddRef: Integer;
begin
  Self.FRefCount := Self.FRefCount + 1;
  Result := Self.FRefCount;
end;

function TInterfacedObject._Release: Integer;
begin
  Self.FRefCount := Self.FRefCount - 1;
  Result := Self.FRefCount;
  if Result = 0 then
    Self.Free;   { nil-guarded [virtual Destroy;] FreeMem — the Free desugar }
end;

destructor TInterfacedObject.Destroy;
begin
end;
{$endif}

{ Ensure the managed AnsiString handle stored at strSlot is uniquely owned.
  Returns the data pointer to index/write. }
function PXXStrUnique(strSlot: Pointer): Pointer;
var slotAddr, oldHandle, newHandle, rc, len: Int64;
begin
  if strSlot = nil then
  begin
    Result := nil;
    Exit;
  end;
  slotAddr := Int64(strSlot);
  oldHandle := PMachineWord(slotAddr)^;
  if oldHandle = 0 then
  begin
    Result := nil;
    Exit;
  end;
  { Whichever path runs, the caller is about to WRITE bytes through the handle
    we return, so any cached ASCII answer stops being true. rc<=1 hands back the
    same block (mutated in place); the COW path copies through PXXStrFromLit,
    which stamps the flag from the OLD bytes. Both must forget it.

    This is ONE of several sites that mutate bytes, not the only one — the
    sentence that used to stand here said "the single choke point for byte
    mutation, which is what makes the cache sound", and on 2026-08-29 three
    separate bugs were fixed that had all been caused by believing it
    (8be3c6d06, df19c72a7, b71690c40). The invariant is per-site, so state it
    that way: EVERY site that mutates bytes in place must forget the answer.
    The current list is `grep PXXStrForgetAscii` plus the two hand-emitted
    x86-64 paths in ir_codegen.inc — the AnsiStrUniqueAddr blob, and the
    in-place SetLength resize that clears both bits itself. Run the grep; do not
    trust a count in a comment, this one's included.

    A note on the clause that also used to stand here, because it is the subtler
    trap: "PXXStrSetLen needs no such call: it always allocates a fresh block."
    That is TRUE of this Pascal routine — every non-collapsing path really does
    PXXAlloc + PXXHdrInit — and it was still the premise of a real bug, because
    x86-64 does not CALL PXXStrSetLen: it inlines the symbol-target resize, and
    that inline has an in-place arm (df19c72a7). A reader who checked the claim
    against PXXStrSetLen confirmed it and stopped. **The thing that gets checked
    was not the thing that was load-bearing** — so when a comment justifies an
    invariant by naming a routine, check the OPERATION's other implementations,
    not the routine.
    bug-a-the-comment-that-caused-three-bugs-survived-all-three-fixes }
  rc := PMachineWord(oldHandle - 16)^;
  if rc <= 1 then
  begin
    PXXStrForgetAscii(Pointer(oldHandle));
    Result := Pointer(oldHandle);
    Exit;
  end;
  len := PMachineWord(oldHandle - 8)^;
  newHandle := Int64(PXXStrFromLit(len, Pointer(oldHandle)));
  PMachineWord(slotAddr)^ := newHandle;
  PXXStrDecRef(Pointer(oldHandle));
  PXXStrForgetAscii(Pointer(newHandle));
  Result := Pointer(newHandle);
end;

{ Byte-wise string equality for the cross targets' compare codegen. Operands are
  pre-decomposed into (length, data pointer) so it works uniformly for managed
  handles and inline strings. Returns 1 when equal, 0 otherwise. }
function PXXStrEq(lenA: NativeInt; srcA: Pointer; lenB: NativeInt; srcB: Pointer): Int64;
var i, a, b: Int64;
begin
  if lenA <> lenB then
  begin
    Result := 0;
    Exit;
  end;
  a := Int64(srcA);
  b := Int64(srcB);
  i := 0;
  while i < lenA do
  begin
    if PByte(a + i)^ <> PByte(b + i)^ then
    begin
      Result := 0;
      Exit;
    end;
    i := i + 1;
  end;
  Result := 1;
end;

{ Three-way LEXICOGRAPHIC ordering for the cross targets' compare codegen —
  the `<` `<=` `>` `>=` counterpart of PXXStrEq above, same pre-decomposed
  (length, data) operand shape so managed handles and inline strings share it.
  Returns -1, 0 or +1.

  It exists because the cross backends that do not call it have NO
  ordered-string arm at all: only `=` / `<>` were special-cased, so `a < b`
  fell through to the ordinary integer compare and compared the two heap
  HANDLES — a silent wrong answer, `'zzz' < 'aaa'` reported by allocation
  order.
  bug-a-ordered-string-comparison-of-a-parameter-compares-handles-on-every-cross-target

  THE COUNT USED TO BE IN THIS SENTENCE AND THE COUNT WAS WRONG. It said "the
  four cross backends", meaning i386, arm32, aarch64 and riscv32 — and there
  were five. **Xtensa was never visited**, kept the bug for months, and was
  found only once a hosted xtensa profile could run a program and print the
  wrong answer. The count is deliberately gone rather than corrected to five:
  a number in a comment is a claim that goes stale silently, and the next
  target to land would have made "five" wrong the same way. Say which backends
  by the property that matters — whether they call this helper — so the
  sentence stays true as the set changes.
  bug-a-xtensa-has-no-ordered-string-compare-and-sorts-by-heap-handle

  Bytes are compared UNSIGNED (x86-64's inline sequence uses repe cmpsb + the
  unsigned setcc family), and the shorter string sorts first when one is a
  prefix of the other. A nil handle arrives here as len 0, which is what makes
  '' the least element without a special case. }
function PXXStrCmp3(lenA: NativeInt; srcA: Pointer; lenB: NativeInt; srcB: Pointer): Int64;
var i, n, a, b, ca, cb: Int64;
begin
  n := lenA;
  if lenB < n then n := lenB;
  a := Int64(srcA);
  b := Int64(srcB);
  i := 0;
  while i < n do
  begin
    ca := PByte(a + i)^;
    cb := PByte(b + i)^;
    if ca <> cb then
    begin
      if ca < cb then Result := -1 else Result := 1;
      Exit;
    end;
    i := i + 1;
  end;
  if lenA < lenB then Result := -1
  else if lenA > lenB then Result := 1
  else Result := 0;
end;

{ NO LONGER GATED ON THE PROFILE -- these bodies are pure pointer/memory code.
  The individual arms that reach a COM interface, a variant or a NilPy promo
  field ARE still profile-gated, because those SURFACES are excluded on an ESP
  target; the walk that visits them is not. The unit header already states the
  principle: none of these bodies is unimplementable on an ESP chip.
  feature-a-one-guard-excludes-both-the-unimplementable-and-the-merely-adjacent }
{ Managed-element dynarray + record retain/release (strings/records/nested
  arrays). Not on ESP yet -- the ESP dynarray (above) is unmanaged-element only. }
procedure PXXDynArrayIncRef(p: Pointer);
var rcAddr: Int64;
{$ifdef PXX_THREADSAFE}
    tsIgnore: Int64;
{$endif}
begin
  if p = nil then Exit;
  rcAddr := PXXHdrRC(p);
{$ifdef PXX_HEAP_DEBUG}
  { Same stale-handle check as PXXStrDecRef's. RAW arithmetic for the size word:
    PXXHdrBase Halt(204)s on a poisoned kind byte, which is this input exactly. }
  if PXXDbgIsPoisonWord(PMachineWord(rcAddr)^) then
  begin
    HeapDbgPend := 11;
    HeapDbgAddr := Int64(p);
    HeapDbgSize := PMachineWord(Int64(p) - PXX_HDR_SIZE - 8)^;
    PXXDbgGrabStack(Int64(@rcAddr));
    PXXDbgFlush;
    Exit;
  end;
{$endif}
{$ifdef PXX_THREADSAFE}
  { A NILPY LIST, TUPLE OR DICT IS A TPyList WHOSE ITEM BUFFER IS A DYNAMIC
    ARRAY, so this counter -- not the object's -- is the one two threads race
    on. Measured 2026-09-14, two threads each building their OWN container per
    iteration, 20000 iterations, five runs each: list 5/5 dead, tuple 5/5, dict
    5/5, while an int and a str were 0/5 -- exactly the split between "the
    codegen inlines its own `lock` prefix" and "a Pascal helper does it". Under
    -dPXX_LIBC_HEAP the same program aborts inside glibc, which is what rules
    out the allocator and names this as a genuine lost decrement.
    bug-a-container-refcounts-are-non-atomic-under-cli-threadsafe }
  tsIgnore := __pxxatomic_add(Pointer(rcAddr), 1);
{$else}
  PMachineWord(rcAddr)^ := PMachineWord(rcAddr)^ + 1;
{$endif}
end;

procedure PXXDynArrayReleaseDepth(arrData: Pointer; depth: Integer; baseKind: Integer; baseRecDesc: Pointer);
var
  rcAddr, rc, len: Int64;
  i: Int64;
  itemAddr: Pointer;
  elSize: Int64;
begin
  if arrData = nil then Exit;
  rcAddr := PXXHdrRC(arrData);            { refcount — NOT the block base }
{$ifdef PXX_HEAP_DEBUG}
  { Same stale-handle check as PXXStrDecRef's. RAW arithmetic for the size word:
    PXXHdrBase Halt(204)s on a poisoned kind byte, which is this input exactly. }
  if PXXDbgIsPoisonWord(PMachineWord(rcAddr)^) then
  begin
    HeapDbgPend := 10;
    HeapDbgAddr := Int64(arrData);
    HeapDbgSize := PMachineWord(Int64(arrData) - PXX_HDR_SIZE - 8)^;
    PXXDbgGrabStack(Int64(@rcAddr));
    PXXDbgFlush;
    Exit;
  end;
{$endif}
{$ifdef PXX_THREADSAFE}
  rc := __pxxatomic_add(Pointer(rcAddr), -1) - 1;   { returns the OLD value }
{$else}
  rc := PMachineWord(rcAddr)^ - 1;
  PMachineWord(rcAddr)^ := rc;
{$endif}
  if rc = 0 then
  begin
    len := PMachineWord(Int64(arrData) - 8)^;
    if depth > 1 then
    begin
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
        PXXDynArrayReleaseDepth(Pointer(PMachineWord(itemAddr)^), depth - 1, baseKind, baseRecDesc);
        i := i + 1;
      end;
    end
    else
    begin
      if baseKind = 1 then
      begin
        i := 0;
        while i < len do
        begin
          itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
          PXXStrDecRef(Pointer(PMachineWord(itemAddr)^));
          i := i + 1;
        end;
      end
      else if baseKind = 3 then
      begin
        if baseRecDesc <> nil then
        begin
          elSize := PInt32(Int64(baseRecDesc) + 4)^;
          i := 0;
          while i < len do
          begin
            itemAddr := Pointer(Int64(arrData) + i * elSize);
            { The record element's interface members. NO LONGER GATED on
              x86-64 --threadsafe. It was, because IR_SETLEN_DYN and
              IR_DYNUNIQUE hold the codegen spinlock across this walk and
              _Release re-enters it through FreeMem -- and the lock is
              reentrant since feature-a-make-the-heap-lock-reentrant, which is
              the condition this ticket's own resolution named for lifting it.
              The scalar record path hoists its interface pass OUT of the
              locked region instead (decide-interface-members-in-aggregates-
              lock-strategy); that option does not exist here, because this
              walk's callers are already inside the lock when they reach it.
              bug-a-array-of-records-with-interface-fields-leaks-the-interfaces }
            PXXRecordReleaseIntf(itemAddr, baseRecDesc);
            PXXRecordRelease(itemAddr, baseRecDesc);
            i := i + 1;
          end;
        end;
      end
      else if baseKind = 4 then
      begin
        { COM interface elements: _Release each slot. Nil-safe per element, so a
          partly-filled array is fine, and UNLOCKED — _Release runs Destroy and
          the self-locking FreeMem, so no heap lock may be held here. Every
          caller of this walk is already outside the lock (scope-exit cleanup
          and PXXDynSetLen both call it unwrapped), which is what let the array
          family be fixed without the record/class lock-strategy decision. }
        i := 0;
        while i < len do
        begin
          itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
{$ifndef PXX_ESP}
          PXXIntfRelease(itemAddr, Int64(baseRecDesc));
{$endif}
          i := i + 1;
        end;
      end
      else if baseKind = 5 then
      begin
        { Promotable-int elements: release the heap-tier AnsiString payload of
          each. Stride in baseRecDesc -- see PXXArrayReleaseImmediate. }
        elSize := Int64(baseRecDesc);
        if elSize > 0 then
        begin
          i := 0;
          while i < len do
          begin
            itemAddr := Pointer(Int64(arrData) + i * elSize);
            if PMachineWord(itemAddr)^ = PROMO_TAG_HEAP then
              PXXStrDecRef(Pointer(PMachineWord(Int64(itemAddr) + SizeOf(NativeInt))^));
            i := i + 1;
          end;
        end;
      end
      else if baseKind = 6 then
      begin
        { Variant elements. Like kind 4 this may run a Destroy (a variant can
          hold an object), which is why ManagedElemKindLocked refuses kind 6
          under --threadsafe; this walk itself is always called unlocked. }
        elSize := Int64(baseRecDesc);
        if elSize > 0 then
        begin
          i := 0;
          while i < len do
          begin
            itemAddr := Pointer(Int64(arrData) + i * elSize);
{$ifndef PXX_ESP}
            PXXVarClear(itemAddr);
{$endif}
            i := i + 1;
          end;
        end;
      end;
    end;
    PXXFree(Pointer(PXXHdrBase(arrData)));
  end;
end;

procedure PXXDynArrayRetainImmediate(arrData: Pointer; len: NativeInt; depth: Integer; baseKind: Integer; baseRecDesc: Pointer);
var
  i: Int64;
  itemAddr: Pointer;
  elSize: Int64;
begin
  if arrData = nil then Exit;
  if depth > 1 then
  begin
    i := 0;
    while i < len do
    begin
      itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
      PXXDynArrayIncRef(Pointer(PMachineWord(itemAddr)^));
      i := i + 1;
    end;
  end
  else
  begin
    if baseKind = 1 then
    begin
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
        PXXStrIncRef(Pointer(PMachineWord(itemAddr)^));
        i := i + 1;
      end;
    end
    else if baseKind = 3 then
    begin
      if baseRecDesc <> nil then
      begin
        elSize := PInt32(Int64(baseRecDesc) + 4)^;
        i := 0;
        while i < len do
        begin
          itemAddr := Pointer(Int64(arrData) + i * elSize);
          { A record ELEMENT's own COM interface members: the same split the
            scalar record copy uses. AddRef frees nothing, so the retain half
            needs no lock guard.
            bug-a-array-of-records-with-interface-fields-leaks-the-interfaces }
          PXXRecordRetainIntf(itemAddr, baseRecDesc);
          PXXRecordRetain(itemAddr, baseRecDesc);
          i := i + 1;
        end;
      end;
    end
    else if baseKind = 4 then
    begin
      { COM interface elements: _AddRef each slot. This is the half that makes
        SetLength SHRINK release exactly the dropped tail — the survivors are
        retained here, then the whole old array is released, so the net effect
        on an element that survived is zero and on a dropped one is one release. }
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
{$ifndef PXX_ESP}
        PXXIntfAddRef(itemAddr, Int64(baseRecDesc));
{$endif}
        i := i + 1;
      end;
    end
    else if baseKind = 5 then
    begin
      { The retain half of the promo element walk -- the mirror of the arm in
        PXXArrayReleaseImmediate. A heap-tier payload is a managed AnsiString,
        so retaining an element is an incref of that handle and nothing else.
        Both halves exist in the SAME change on purpose: a release without its
        retain turns SetLength shrink from a leak into a double free, which is
        strictly worse than the bug being fixed. }
      elSize := Int64(baseRecDesc);
      if elSize > 0 then
      begin
        i := 0;
        while i < len do
        begin
{$ifndef PXX_ESP}
          PXXPromoRetainOne(Pointer(Int64(arrData) + i * elSize));
{$endif}
          i := i + 1;
        end;
      end;
    end
    else if baseKind = 6 then
    begin
      { Variant elements. PXXVarRetain is the declared mirror of PXXVarClear, so
        SetLength SHRINK nets to zero on a survivor and one release on a dropped
        element, exactly as for kinds 1, 3 and 4. }
      elSize := Int64(baseRecDesc);
      if elSize > 0 then
      begin
        i := 0;
        while i < len do
        begin
          itemAddr := Pointer(Int64(arrData) + i * elSize);
{$ifndef PXX_ESP}
          PXXVarRetain(itemAddr);
{$endif}
          i := i + 1;
        end;
      end;
    end;
  end;
end;

{ Element-aware release over a RAW element buffer of `len` elements — the exact
  mirror of PXXDynArrayRetainImmediate, and deliberately header-free: a STATIC
  array has no [refcount][length] prefix, so PXXDynArrayReleaseDepth (which
  decrements a header and may free the block) cannot serve it. Used by whole
  static-array assignment `b := a` to release the destination's old element
  handles before the bulk byte copy overwrites them.
  baseKind: 1 = AnsiString, 3 = record (walked via desc), 4 = COM interface
  (baseRecDesc carries the interface id, not a pointer). }
procedure PXXArrayReleaseImmediate(arrData: Pointer; len: NativeInt; baseKind: Integer; baseRecDesc: Pointer);
var
  i: Int64;
  itemAddr: Pointer;
  elSize: Int64;
begin
  if arrData = nil then Exit;
  if baseKind = 1 then
  begin
    i := 0;
    while i < len do
    begin
      itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
      PXXStrDecRef(Pointer(PMachineWord(itemAddr)^));
      i := i + 1;
    end;
  end
  else if baseKind = 3 then
  begin
    if baseRecDesc <> nil then
    begin
      elSize := PInt32(Int64(baseRecDesc) + 4)^;
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * elSize);
        { The record element's interface members -- see PXXDynArrayReleaseDepth
          for why this arm is no longer gated on x86-64 --threadsafe. }
        PXXRecordReleaseIntf(itemAddr, baseRecDesc);
        PXXRecordRelease(itemAddr, baseRecDesc);
        i := i + 1;
      end;
    end;
  end
  else if baseKind = 4 then
  begin
    { COM interface elements — the STATIC-array case: `keep: array[0..N] of IFoo`
      at scope exit, and the destination side of a whole-array assignment. }
    i := 0;
    while i < len do
    begin
      itemAddr := Pointer(Int64(arrData) + i * SizeOf(Pointer));
{$ifndef PXX_ESP}
      PXXIntfRelease(itemAddr, Int64(baseRecDesc));
{$endif}
      i := i + 1;
    end;
  end
  else if baseKind = 5 then
  begin
    { Promotable-int elements. The stride arrives in baseRecDesc as a plain
      integer -- promoint32 is an 8-byte slot and promoint64 a 16-byte one, so
      this is the one kind whose element size is not implied by the kind, and
      the compiler's own TypeSlotSize is what it sends (ManagedElemRef). }
    elSize := Int64(baseRecDesc);
    if elSize > 0 then
    begin
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * elSize);
        if PMachineWord(itemAddr)^ = PROMO_TAG_HEAP then
          PXXStrDecRef(Pointer(PMachineWord(Int64(itemAddr) + SizeOf(NativeInt))^));
        i := i + 1;
      end;
    end;
  end
  else if baseKind = 6 then
  begin
    { Variant elements: the payload only, as every kind above. A cleared slot
      would be what `a := a` copies next
      bug-p-assigning-an-array-of-variants-to-itself-empties-it }
    elSize := Int64(baseRecDesc);
    if elSize > 0 then
    begin
      i := 0;
      while i < len do
      begin
        itemAddr := Pointer(Int64(arrData) + i * elSize);
{$ifndef PXX_ESP}
        PXXVarReleasePayload(itemAddr);
{$endif}
        i := i + 1;
      end;
    end;
  end;
end;

procedure PXXRecordRetain(recAddr: Pointer; desc: Pointer);
var
  memberCount, i, j: Integer;
  memberPtr: Int64;
  offset, kind, arrayCount, typeRef: Integer;
  memberAddr, itemAddr: Pointer;
  subDesc: Pointer;
  memberSize: Int64;
begin
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;

  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;

    memberAddr := Pointer(Int64(recAddr) + offset);

    if kind = 3 then
    begin
      subDesc := Pointer(memberPtr + 12 + typeRef);
      memberSize := PInt32(Int64(subDesc) + 4)^;
    end
    else if kind = 5 then
      memberSize := 16                   { Variant slot: [tag:8][payload:8] }
    else if kind = 7 then
      { Promo slot, and its width is the one thing a constant cannot express
        here: 16 bytes on a 64-bit target, 8 on a 32-bit one. The descriptor
        carries the compiler's own TypeSlotSize answer in typeRef for exactly
        this reason, so the runtime cannot disagree with the compiler about a
        layout -- the argument ManagedElemRef makes for the array case. }
      memberSize := typeRef
    else
    begin
      memberSize := SizeOf(Pointer);
    end;

    j := 0;
    while j < arrayCount do
    begin
      itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
      case kind of
        1: { String }
          PXXStrIncRef(Pointer(PMachineWord(itemAddr)^));
        2: { DynArray }
          PXXDynArrayIncRef(Pointer(PMachineWord(itemAddr)^));
        3: { Record }
          PXXRecordRetain(itemAddr, subDesc);
        5: { Variant member — the mirror of PXXRecordRelease's PXXVarClear arm.
             There was no arm here while the release side had one, survivable
             only because nothing emitted kind 5 for a RECORD member: a class
             carries variant fields, but a class is FINALIZED and never copied
             by value, so this side was never reached for one. The moment record
             descriptors emit kind 5 that asymmetry becomes a double free on the
             SetLength survivor path — the same release-without-retain shape that
             made 9cb079528 segfault — so both halves land in one change. }
{$ifndef PXX_ESP}
          PXXVarRetain(itemAddr);
{$else}
          itemAddr := itemAddr   { ESP: no variants; see the decl guard }
{$endif}
        7: { Promo field — the mirror of the release arm's PXXStrDecRef, landing
             with it because a release without its retain destroys SetLength
             survivors instead of merely leaking them. }
          if PMachineWord(itemAddr)^ = PROMO_TAG_HEAP then
            PXXStrIncRef(Pointer(PMachineWord(Int64(itemAddr) + SizeOf(NativeInt))^));
      end;
      j := j + 1;
    end;

    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
end;

procedure PXXRecordRetainIntf(recAddr: Pointer; desc: Pointer);
{ Kind-4 (COM interface) members only, recursing through kind-3 sub-records so a
  record holding a record holding an interface is counted once per copy. Runs
  UNLOCKED — see the interface declaration. AddRef cannot free anything, so this
  half is harmless in any order; it is split out to mirror the release side. }
var
  memberCount, i, j: Integer;
  memberPtr: Int64;
  offset, kind, arrayCount, typeRef: Integer;
  memberAddr, itemAddr: Pointer;
  subDesc: Pointer;
  memberSize: Int64;
begin
{ ESP: a no-op walk; see PXXRecordReleaseIntf. }
{$ifndef PXX_ESP}
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;
    memberAddr := Pointer(Int64(recAddr) + offset);
    if kind = 4 then
    begin
      { a fixed array of them is one member with its length in arrayCount }
      j := 0;
      while j < arrayCount do
      begin
        PXXIntfAddRef(Pointer(Int64(memberAddr) + j * SizeOf(Pointer)), typeRef);
        j := j + 1;
      end;
    end
    else if kind = 3 then
    begin
      subDesc := Pointer(memberPtr + 12 + typeRef);
      memberSize := PInt32(Int64(subDesc) + 4)^;
      j := 0;
      while j < arrayCount do
      begin
        itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
        PXXRecordRetainIntf(itemAddr, subDesc);
        j := j + 1;
      end;
    end;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
{$endif}
end;

procedure PXXRecordReleaseIntf(recAddr: Pointer; desc: Pointer);
{ The release half. Deliberately does NOT nil the slot: the copy path calls this
  on the DESTINATION before the bulk copy, and for `a := a` the source is the
  same memory — zeroing here would copy a nil over a live value. The caller
  either overwrites the slot (copy) or is discarding the storage (scope exit). }
var
  memberCount, i, j: Integer;
  memberPtr: Int64;
  offset, kind, arrayCount, typeRef: Integer;
  memberAddr, itemAddr: Pointer;
  subDesc: Pointer;
  memberSize: Int64;
begin
{ A bare ESP build (PXX_ESP) has no COM interfaces -- the kind-4 arm is
  compiled out below -- so the whole walk is a no-op there. (On IDF it is
  real; the DCE drops its calls when no descriptor has a kind-4 member.) }
{$ifndef PXX_ESP}
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;
    memberAddr := Pointer(Int64(recAddr) + offset);
    if kind = 4 then
    begin
      { a fixed array of them is one member with its length in arrayCount }
      j := 0;
      while j < arrayCount do
      begin
        PXXIntfRelease(Pointer(Int64(memberAddr) + j * SizeOf(Pointer)), typeRef);
        j := j + 1;
      end;
    end
    else if kind = 3 then
    begin
      subDesc := Pointer(memberPtr + 12 + typeRef);
      memberSize := PInt32(Int64(subDesc) + 4)^;
      j := 0;
      while j < arrayCount do
      begin
        itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
        PXXRecordReleaseIntf(itemAddr, subDesc);
        j := j + 1;
      end;
    end;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
{$endif}
end;

procedure PXXDceNoCall(p: Pointer);
{ The target the DCE re-aims a call at when the dispatch arm holding it can
  never be selected (DceCutDeadKindArms, dce.inc): PXXRecordRelease's kind-6
  call to PXXObjRelease, in a program whose descriptors carry no kind 6. Never
  reached; it exists so that the call site keeps a valid target. }
begin
end;

procedure PXXRecordRelease(recAddr: Pointer; desc: Pointer);
var
  memberCount, i, j: Integer;
  memberPtr: Int64;
  offset, kind, arrayCount, typeRef: Integer;
  memberAddr, itemAddr: Pointer;
  subDesc: Pointer;
  memberSize, w0, w1: Int64;
begin
  if (recAddr = nil) or (desc = nil) then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;

  i := 0;
  while i < memberCount do
  begin
    offset := PInt32(memberPtr)^;
    kind := PInt32(memberPtr + 4)^;
    arrayCount := PInt32(memberPtr + 8)^;
    typeRef := PInt32(memberPtr + 12)^;

    memberAddr := Pointer(Int64(recAddr) + offset);

    if kind = 3 then
    begin
      subDesc := Pointer(memberPtr + 12 + typeRef);
      memberSize := PInt32(Int64(subDesc) + 4)^;
    end
    else if kind = 5 then
      memberSize := 16                   { Variant slot: [tag:8][payload:8] }
    else if kind = 7 then
      { Promo slot, and its width is the one thing a constant cannot express
        here: 16 bytes on a 64-bit target, 8 on a 32-bit one. The descriptor
        carries the compiler's own TypeSlotSize answer in typeRef for exactly
        this reason, so the runtime cannot disagree with the compiler about a
        layout -- the argument ManagedElemRef makes for the array case. }
      memberSize := typeRef
    else
    begin
      memberSize := SizeOf(Pointer);
    end;

    j := 0;
    while j < arrayCount do
    begin
      itemAddr := Pointer(Int64(memberAddr) + j * memberSize);
      case kind of
        1: { String }
          PXXStrDecRef(Pointer(PMachineWord(itemAddr)^));
        2: { DynArray }
          begin
            subDesc := Pointer(memberPtr + 12 + typeRef);
            PXXDynArrayRelease(Pointer(PMachineWord(itemAddr)^), subDesc);
          end;
        3: { Record }
          PXXRecordRelease(itemAddr, subDesc);
        5: { Variant field: release any managed/object payload, recursing
             through PXXObjRelease's finalizer for a held container
             (feature-nilpy-object-reclamation) }
{$ifndef PXX_ESP}
          begin
            { the slot keeps its bytes, as every other kind's does: for `a := a`
              the copy that follows reads them
              bug-p-assigning-a-record-to-itself-empties-its-variants }
            w0 := PInt64(itemAddr)^;
            w1 := PInt64(Int64(itemAddr) + 8)^;
            PXXVarClear(itemAddr);
            PInt64(itemAddr)^ := w0;
            PInt64(Int64(itemAddr) + 8)^ := w1;
          end;
{$else}
          itemAddr := itemAddr   { ESP: no variants; see the decl guard }
{$endif}
        6: { NilPy class-typed field: drop the instance's ref on its child
             (magic-guarded — a Pascal instance stored here no-ops) }
          PXXObjRelease(Pointer(PMachineWord(itemAddr)^));
        7: { Promotable-int field. Only the HEAP tier owns anything: its payload
             word is a managed AnsiString handle, and every other tag holds an
             inline value that must not be touched. }
          if PMachineWord(itemAddr)^ = PROMO_TAG_HEAP then
            PXXStrDecRef(Pointer(PMachineWord(Int64(itemAddr) + SizeOf(NativeInt))^));
      end;
      j := j + 1;
    end;

    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
end;

procedure __pxxTObjectDestroy(Inst: Pointer);
{ See the interface comment: TObject.Destroy's default body is empty. The
  managed-field sweep is NOT done here — PXXClassFinalize is injected by the
  Free desugar after the whole Destroy chain has run, which is FPC's
  FreeInstance timing. }
begin
end;

procedure PXXClassFinalizeManaged(inst: Pointer);
{ The kinds-1/2/3/5/6 half of PXXClassFinalize: string, dynarray, record,
  variant and NilPy-object fields. The kind-4 half (COM interfaces) stays in
  PXXClassFinalize.

  NO LOCK AROUND IT. The x86-64 --threadsafe call used to be emitted under the
  heap lock, from before PXXAlloc and PXXFree took that lock themselves and the
  counts were atomic. A NilPy field's release can run a __del__, which may wait
  for a list whose holder waits for the heap: a deadlock (Runtime error 212).

  It re-derives the descriptor from [inst] rather than taking it as a parameter
  because it once had a call site with only the instance pointer. Two loads.
  bug-a-threadsafe-on-x86-64-leaks-every-managed-class-field-and-it-is-not-benign }
var
  vmt, desc: Pointer;
begin
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  desc := Pointer(PMachineWord(Pointer(Int64(vmt) - 16))^);
  if desc = nil then Exit;
  PXXRecordRelease(inst, desc);
end;

type
  TPXXMgmtOp = procedure(rec: Pointer);

procedure PXXClassMgmtRun(inst: Pointer; doInit: Boolean);
{ Walk a class layout descriptor's KIND-8 members: fields whose record type
  declares Initialize/Finalize. Member: +0 offset, +8 element count, +12 a
  self-relative reference to a side block {Initialize code: ptr @0, Finalize
  code: ptr @8, stride: i32 @16, class depth: i32 @20} (rtti_emit.inc pass 2b).

  ORDER, measured against fpc 3.2.2: Finalize runs the members as written --
  derived class first, declaration order within a class; Initialize runs the
  CLASSES the other way round (base first) but still in declaration order
  within each, so it walks one depth at a time from the deepest.

  This runs USER code, which may allocate, so it must never be reached from
  PXXRecordRelease / PXXClassFinalizeManaged, whose callers may hold the heap
  lock: it is called from PXXClassFinalize's unlocked part and from the
  construction site. feature-pascal-management-operators-on-a-class-field }
var
  vmt, desc, side, code: Pointer;
  memberCount, i, j, kind, cnt, stride, dep, maxDep, d: Integer;
  memberPtr: Int64;
  op: TPXXMgmtOp;
begin
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  desc := Pointer(PMachineWord(Pointer(Int64(vmt) - 16))^);
  if desc = nil then Exit;
  memberCount := PInt32(Int64(desc) + 8)^;
  maxDep := -1;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    if PInt32(memberPtr + 4)^ = 8 then
    begin
      side := Pointer(memberPtr + 12 + PInt32(memberPtr + 12)^);
      dep := PInt32(Int64(side) + 20)^;
      if dep > maxDep then maxDep := dep;
    end;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;
  if maxDep < 0 then Exit;
  if doInit then d := maxDep else d := 0;
  while (d >= 0) and (d <= maxDep) do
  begin
    memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
    i := 0;
    while i < memberCount do
    begin
      kind := PInt32(memberPtr + 4)^;
      if kind = 8 then
      begin
        side := Pointer(memberPtr + 12 + PInt32(memberPtr + 12)^);
        if PInt32(Int64(side) + 20)^ = d then
        begin
          if doInit then
            code := Pointer(PMachineWord(side)^)
          else
            code := Pointer(PMachineWord(Pointer(Int64(side) + 8))^);
          if code <> nil then
          begin
            op := TPXXMgmtOp(code);
            cnt := PInt32(memberPtr + 8)^;
            stride := PInt32(Int64(side) + 16)^;
            j := 0;
            while j < cnt do
            begin
              op(Pointer(Int64(inst) + PInt32(memberPtr)^ + Int64(j) * stride));
              j := j + 1;
            end;
          end;
        end;
      end;
      memberPtr := memberPtr + 16;
      i := i + 1;
    end;
    if doInit then d := d - 1 else d := d + 1;
  end;
end;

procedure PXXClassInitialize(inst: Pointer);
begin
  PXXClassMgmtRun(inst, True);
end;

procedure PXXClassFinalize(inst: Pointer);
{ Release a CLASS instance's managed fields on destruction, by its RUNTIME
  class: [inst] = VMT, [VMT-16] = the layout descriptor EmitLayoutRTTI emitted
  (nil = nothing to finalize). Runs between the user Destroy chain and FreeMem
  (the Free desugar inserts the call), matching FPC's FreeInstance timing.

  Two passes, split by lock discipline
  (bug-a-class-managed-fields-not-finalized-on-destroy):
  - kind 4 (COM interface): released FIRST, with NO heap lock held — the release
    runs the referenced object's destructor chain and self-locking FreeMem, so
    doing it under a lock would deadlock (the reverted cb2ed843 hit exactly
    that on the record path).
  - kinds 1-3 (string/dynarray/record): PXXClassFinalizeManaged, whose inner
    frees are self-locking on softlock targets and lock-free single-threaded. On
    x86-64 --threadsafe the heap lock is the codegen BSS spinlock, unreachable
    from Pascal, so it is NOT reached from here — the Free desugar emits it as
    a SECOND call, under the emitted lock, instead (ir.inc; and see that proc's
    own comment). PXXRecordRelease has no kind-4 case, so interfaces are not
    double-released. }
var
  vmt, desc: Pointer;
  memberCount, i, j, offset, kind, typeRef: Integer;
  memberPtr: Int64;
begin
  if inst = nil then Exit;
  vmt := Pointer(PMachineWord(inst)^);
  if vmt = nil then Exit;
  desc := Pointer(PMachineWord(Pointer(Int64(vmt) - 16))^);
  if desc = nil then Exit;

  memberCount := PInt32(Int64(desc) + 8)^;
  memberPtr := Int64(desc) + PXX_REC_DESC_HDR;
  i := 0;
  while i < memberCount do
  begin
    kind := PInt32(memberPtr + 4)^;
    if kind = 4 then
    begin
      offset := PInt32(memberPtr)^;
      typeRef := PInt32(memberPtr + 12)^;
      { a fixed array of them: one member, its length beside the kind }
      for j := 0 to PInt32(memberPtr + 8)^ - 1 do
      begin
{$ifndef PXX_ESP}
        PXXIntfRelease(Pointer(Int64(inst) + offset + j * SizeOf(Pointer)), typeRef);
{$endif}
        PMachineWord(Pointer(Int64(inst) + offset + j * SizeOf(Pointer)))^ := 0;
      end;
    end
{$ifndef PXX_ESP}
    else if kind = 3 then
    begin
      { the interfaces inside a record field
        bug-p-an-interface-in-a-record-field-of-an-object-is-never-released }
      desc := Pointer(memberPtr + 12 + PInt32(memberPtr + 12)^);
      for j := 0 to PInt32(memberPtr + 8)^ - 1 do
        PXXRecordReleaseIntf(Pointer(Int64(inst) + PInt32(memberPtr)^ +
          Int64(j) * PInt32(Int64(desc) + 4)^), desc);
    end
{$endif}
    ;
    memberPtr := memberPtr + 16;
    i := i + 1;
  end;

  { Kind 8: the fields' record Finalize operators. AFTER the Destroy chain
    (the desugar ran it before this call) and BEFORE the managed members are
    released, which is fpc's order: the operator still sees its record's
    strings. User code, so here in the unlocked part and never in
    PXXClassFinalizeManaged. feature-pascal-management-operators-on-a-class-field }
  PXXClassMgmtRun(inst, False);

  { NO {$ifndef PXX_TS_HARDLOCK} ANY MORE. It was here because on x86-64
    --threadsafe the heap lock is the codegen spinlock and this call's own
    FreeMem re-enters it; the compensation was for the `Free` desugar to
    emit a SECOND, lock-wrapped call, which every OTHER route to
    PXXClassFinalize did not do -- so every managed field of an instance
    finalized any other way leaked. The lock is reentrant since
    feature-a-make-the-heap-lock-reentrant, so the call belongs here, once,
    for every route. }
  PXXClassFinalizeManaged(inst);
end;

procedure PXXDynArrayRelease(arrData: Pointer; desc: Pointer);
var
  depth, baseKind, baseTypeRef: Integer;
  baseRecDesc: Pointer;
begin
  if (arrData = nil) or (desc = nil) then Exit;
  depth := PInt32(Int64(desc) + 8)^;
  baseKind := PInt32(Int64(desc) + 12)^;
  baseTypeRef := PInt32(Int64(desc) + 16)^;
  if baseKind = 3 then
    baseRecDesc := Pointer(Int64(desc) + 16 + baseTypeRef)
  else if baseKind = 4 then
    { Kind 4 = COM INTERFACE elements. There is no sub-descriptor to point at,
      so the descriptor's typeRef word carries the INTERFACE ID instead — the
      same discriminated slot a CLASS layout descriptor already uses for its
      kind-4 members (rtti_emit.inc). It rides here in the baseRecDesc argument
      so the four element-walk helpers keep the arity every backend's codegen
      already emits.
      NEVER nil-guard a kind-4 arm on baseRecDesc: interface id 0 is a real id
      and would nil-check as "no descriptor". The kind-3 arms guard, kind 4
      must not. }
    baseRecDesc := Pointer(baseTypeRef)
  else if (baseKind = 5) or (baseKind = 6) then
    { Kinds 5/6 ride the same slot, carrying the element STRIDE rather than an
      id (ManagedElemRef). Unlike kind 4 these DO guard, and may: a stride of
      zero is not a legal value for any element type, so `elSize > 0` in the
      walks rejects a mis-emitted descriptor instead of walking with stride 0
      and releasing element zero N times. }
    baseRecDesc := Pointer(baseTypeRef)
  else
    baseRecDesc := nil;

  PXXDynArrayReleaseDepth(arrData, depth, baseKind, baseRecDesc);
end;
{ (end of the formerly profile-gated span) }

{ Forward byte copy (non-overlapping or dst < src). Used by cross backends that
  lack a single-instruction block move (e.g. ARM32) for whole-record copies. }
procedure PXXMemMove(dst: Pointer; src: Pointer; n: NativeInt);
{$ifdef CPUX86_64}
var bmR: Int64;
{$endif}
begin
{$ifdef CPUX86_64}
  bmR := __pxxblockmove(Int64(dst), Int64(src), n);   { rep movsb }
{$else}
  PXXBlockCopy(Int64(dst), Int64(src), n);   { the ASCII answer is not wanted here }
{$endif}
end;

{ Zero n bytes at dst. }
procedure PXXMemZero(dst: Pointer; n: NativeInt);
{ Machine-word locals, for the reason PXXBlockCopy's header gives. }
var d, i, w, lim: NativeInt;
{$ifdef CPUX86_64}
    bmR: Int64;
{$endif}
begin
  d := NativeInt(dst);
{$ifdef CPUX86_64}
  { `rep stosb` pays a fixed microcode startup of tens of cycles before it moves
    a byte, so a SHORT span never earns it back -- the word loop below beats it
    outright until the span is long enough to amortise the start. Measured on
    `b := nil; SetLength(b, N)`, 3M iterations, rep-always against this
    threshold: 8B 0.88x, 32B 0.91x (i.e. rep-always was SLOWER), 256B 1.69x,
    2048B 4.59x. The dispatch lives HERE, in the one routine, rather than in
    each caller -- PXXAlloc's reuse paths used to hand-roll their own word loop
    for exactly this reason and thereby missed the large-span win entirely. }
  if n > MEMZERO_REP_MIN then
  begin
    bmR := __pxxblockfill(d, n, 0);   { rep stosb; a count <= 0 writes nothing }
    Exit;
  end;
{$endif}
  i := 0;
  w := SizeOf(NativeInt);
  { same alignment rule as PXXBlockCopy, with no source to agree with, and
    the same machine-word limit in place of an Int64 `i + w <= n` }
  if (n >= w) and ((d and (w - 1)) = 0) then
  begin
    lim := n - w;
    while i <= lim do
    begin
      PMachineWord(d + i)^ := 0;
      i := i + w;
    end;
  end;
  while i < n do
  begin
    PByte(d + i)^ := 0;
    i := i + 1;
  end;
end;

{ NO LONGER GATED ON THE PROFILE -- these bodies are pure pointer/memory code.
  The individual arms that reach a COM interface, a variant or a NilPy promo
  field ARE still profile-gated, because those SURFACES are excluded on an ESP
  target; the walk that visits them is not. The unit header already states the
  principle: none of these bodies is unimplementable on an ESP chip.
  feature-a-one-guard-excludes-both-the-unimplementable-and-the-merely-adjacent }
{ SetLength for a depth-1 dynamic array. arrSlot = address of the handle slot;
  newLen = requested element count; desc = the array's layout descriptor
  (+4 elSize, +8 depth, +12 baseKind, +16 baseTypeRef). Allocates a fresh
  [refcount:8][length:8][data] block, zeroes it, copies min(old,new) elements,
  retains the copied managed elements, publishes the new handle, and releases
  the old one. newLen <= 0 publishes nil. Target-independent — replaces the
  per-arch inline SetLength so i386/ARM32/AArch64 share one implementation.
  ESP uses this body too -- the lean ESP arm that used to sit above was never
  bound and was deleted 2026-09-21; see the note there. }
procedure PXXDynSetLen(arrSlot: Pointer; newLen: NativeInt; desc: Pointer);
var
  oldData, newBlock, newArrData: Pointer;
  oldLen, elSize, copyLen, i: Int64;
  depth, baseKind, baseTypeRef: Integer;
  baseRecDesc: Pointer;
begin
  if (arrSlot = nil) or (desc = nil) then Exit;
  oldData := Pointer(PMachineWord(arrSlot)^);
  elSize := PInt32(Int64(desc) + 4)^;
  depth := PInt32(Int64(desc) + 8)^;
  baseKind := PInt32(Int64(desc) + 12)^;
  baseTypeRef := PInt32(Int64(desc) + 16)^;
  if baseKind = 3 then
    baseRecDesc := Pointer(Int64(desc) + 16 + baseTypeRef)
  else if baseKind = 4 then
    baseRecDesc := Pointer(baseTypeRef)   { interface id, see PXXDynArrayRelease }
  else if (baseKind = 5) or (baseKind = 6) then
    baseRecDesc := Pointer(baseTypeRef)   { element STRIDE, see ManagedElemRef }
  else
    baseRecDesc := nil;

  if newLen <= 0 then
  begin
    PMachineWord(arrSlot)^ := 0;
    PXXDynArrayRelease(oldData, desc);
    Exit;
  end;

  newBlock := PXXAlloc(PXX_HDR_SIZE + newLen * elSize, 8);
  PXXHdrInit(Int64(newBlock));
  PMachineWord(Int64(newBlock) + PXX_HDR_RC)^ := 1;
  PMachineWord(Int64(newBlock) + PXX_HDR_LEN)^ := newLen;
  newArrData := Pointer(Int64(newBlock) + PXX_HDR_SIZE);

  { PXXMemZero / PXXBlockCopy, not a byte loop. Both are defined above and both
    already move a machine word at a time (PXXMemZero is `rep stosb` on x86-64),
    so this is one call replacing a loop, not a new primitive.

    The old loops were worse than "one byte per iteration": each recomputed
    `newLen * elSize` in its own condition, so every byte cost a multiply as well
    as a load, a store and a compare. This is on the `Copy(arr)` path -- Copy
    lowers to SetLength-then-PXXMemCopy, so the zero-fill here ran byte-by-byte
    immediately before a `rep movsb` overwrote every byte of it.
    feature-opt-bulk-copy-is-byte-at-a-time }
  PXXMemZero(newArrData, newLen * elSize);

  if oldData <> nil then
  begin
    oldLen := PMachineWord(Int64(oldData) - 8)^;
    copyLen := oldLen;
    if newLen < copyLen then copyLen := newLen;
    PXXBlockCopy(Int64(newArrData), Int64(oldData), copyLen * elSize);
    PXXDynArrayRetainImmediate(newArrData, copyLen, depth, baseKind, baseRecDesc);
  end;

  PMachineWord(arrSlot)^ := Int64(newArrData);
  PXXDynArrayRelease(oldData, desc);
end;
{ (end of the formerly profile-gated span) }

{ SetLength for a managed AnsiString. strSlot = address of the handle slot
  (holds the data pointer or nil); newLen = requested character count. Allocates
  a fresh [refcount:8][length:8][data][nul] block, copies min(old,new) chars,
  zero-fills the growth, nul-terminates, publishes the new handle, and releases
  the old one. newLen <= 0 publishes nil. Target-independent — lets the cross
  backends route SetLength(ansistring, n) through one shared implementation
  instead of the x86-64 inline resize. }
procedure PXXStrSetLen(strSlot: Pointer; newLen: NativeInt);
var
  oldData, newBase, newData: Pointer;
  oldLen, copyLen, i, want: Int64;
begin
  if strSlot = nil then Exit;
  oldLen := 0;   { read below only when oldData <> nil; do not rely on short-circuit }
  oldData := Pointer(PMachineWord(strSlot)^);

{$ifdef PXX_NILPY_STR}
  { see PXXStrFromLit: NilPy zero-length strings do not collapse to nil. }
  if newLen < 0 then
{$else}
  if newLen <= 0 then
{$endif}
  begin
    PMachineWord(strSlot)^ := 0;
    PXXStrDecRef(oldData);
    Exit;
  end;

  { IN PLACE, on exactly the terms PXXStrAppend uses: sole owner, a block THIS
    code allocated with spare capacity (so the allocator's size word means what
    we think it means), and that capacity is enough. Both guards are load-bearing
    and neither is redundant -- a static literal fails the refcount test on
    PXX_STATIC_RC_FLOOR and the flag test on not being APPENDABLE.

    Without this, `SetLength(s, Length(s) + 1)` reallocated and copied the WHOLE
    string on every call, which is what AppendChar in lexer.inc does per
    character on the self-hosted build. That made the compiler's own string
    building O(n^2) on every backend that routes here -- i.e. every backend
    except x86-64, which has an inline resize. The 32-bit hosted compiler wanted
    4.4 GB and 13 arenas of 256 MiB to build compiler.pas and died at ENOMEM.
    bug-o-the-in-place-string-append-is-x86-64-only-so-every-other-backend-is-quadratic

    The meta ends up EXACTLY as the realloc path below leaves it -- LEGACY plus
    APPENDABLE, both ASCII bits clear, i.e. "unknown". That is deliberate rather
    than lazy: on a SHRINK a known-non-ASCII string can become all-ASCII, so
    carrying the old answer forward would be wrong in a way no test would catch
    quickly. Unknown is the state the old code already produced. }
  if oldData <> nil then
  begin
    oldLen := PMachineWord(Int64(oldData) - 8)^;
    if (PMachineWord(Int64(oldData) - 16)^ <= 1) and
       ((PXXHdrMeta(oldData) and PXX_FLAG_APPENDABLE) <> 0) and
       (PXXStrAllocSize(oldData) >= newLen + PXX_HDR_SIZE + 1) then
    begin
      if newLen > oldLen then
        PXXMemZero(Pointer(Int64(oldData) + oldLen), newLen - oldLen);
      PMachineWord(Int64(oldData) - 8)^ := newLen;
      PByte(Int64(oldData) + newLen)^ := 0;
      PMachineWord(Int64(oldData) - PXX_HDR_SIZE + PXX_HDR_META)^ :=
        PXX_KIND_LEGACY or PXX_FLAG_APPENDABLE;
      Exit;
    end;
  end;

  { GROW GEOMETRICALLY, but only when this is an existing string getting BIGGER
    -- the append-loop signature. A first SetLength (oldData = nil) and a shrink
    allocate exactly, so a one-shot `SetLength(buf, FileSize)` does not quietly
    ask for twice the file. }
  { Doubling by ADDITION rather than `* 2`, and the reason is NOT a defect --
    an earlier version of this comment said it was and that was wrong. On a
    32-bit target an Int64 multiply is a helper call where an add is inline, so
    `want + want` is strictly cheaper on exactly the targets this path was made
    geometric for, and the two forms are identical in value.
    (The SIGILL that first sent me looking was qemu-xtensa, not us: no
    qemu-xtensa core implements MUL32HIGH, so ANY 64-bit multiply -- and
    therefore any numeric output, whose div-by-10 strength-reduces into one --
    needs --xtensa-soft-mulhigh. tools/run_target.sh has carried that for
    longer than this bug has existed. Real xtensa hardware has the instruction.) }
  { `oldLen > 0` because an EMPTY string is not an append loop: a NilPy '' is
    a real block rather than nil (see PXXStrFromLit), so without it the first
    sizing of `Result := ''; SetLength(Result, n)` -- str repeat, and every
    other builder that starts from '' -- asked for twice what it wrote. }
  want := newLen + PXX_HDR_SIZE + 1;
  if (oldData <> nil) and (oldLen > 0) and (newLen > oldLen) then want := want + want;
  { Unzeroed, for PXXStrConcat's reason: the header is written below in full
    and the payload is copied, then zeroed from the copy's end through the
    word that holds the terminator. Spare capacity past that is never read --
    the in-place path above zeroes what it grows into. }
  newBase := PXXAlloc(want, 8 or PXX_ALLOC_NOZERO);
{$ifdef CPU32}
  PInt32(Int64(newBase) + PXX_HDR_META + 4)^ := 0;
  PInt32(Int64(newBase) + PXX_HDR_RC + 4)^ := 0;
  PInt32(Int64(newBase) + PXX_HDR_LEN + 4)^ := 0;
{$endif}
  PXXHdrInit(Int64(newBase));
  PMachineWord(Int64(newBase) + PXX_HDR_META)^ := PXX_KIND_LEGACY or PXX_FLAG_APPENDABLE;
  PMachineWord(Int64(newBase) + PXX_HDR_RC)^ := 1;        { refcount }
  PMachineWord(Int64(newBase) + PXX_HDR_LEN)^ := newLen;  { length }
  newData := Pointer(Int64(newBase) + PXX_HDR_SIZE);

  copyLen := 0;
  if oldData <> nil then
  begin
    copyLen := oldLen;
    if newLen < copyLen then copyLen := newLen;
    { SetLength(s, n) on a string, on every target — the site this ticket's
      original list missed entirely, and plausibly the hottest of them.
      feature-opt-bulk-copy-is-byte-at-a-time }
    PXXBlockCopy(Int64(newData), Int64(oldData), copyLen);
  end;

  { through the end of the terminator's 8-byte word, not just to newLen: the
    block came back unzeroed. roundup8(newLen + 1) lies inside the payload
    because want >= newLen + PXX_HDR_SIZE + 1 and the header is 8-aligned. }
  PXXMemZero(Pointer(Int64(newData) + copyLen),
             ((newLen + 8) and not Int64(7)) - copyLen);

  PMachineWord(strSlot)^ := Int64(newData);
  PXXStrDecRef(oldData);
end;

{ Generic dynamic-array Copy support. The compiler can't express Copy(arr, ...)
  as one non-generic routine (element type varies), so it lowers Copy into a
  SetLength + raw byte copy of the element bytes, and these two helpers do the
  element-type-agnostic parts. Raw pointers only. }

{ Clamp a Copy element count to the source array's bounds. srcData = the dyn
  array's data pointer (or nil for an empty array); index/count are 0-based.
  Returns how many elements are actually available from `index` (0 if the
  index is past the end or the array is empty). }
function PXXClampLen(srcData: Pointer; index: NativeInt; count: NativeInt): NativeInt;
var len, avail: Int64;
begin
  if srcData = nil then len := 0 else len := PMachineWord(Int64(srcData) - 8)^;
  if index < 0 then index := 0;
  if index >= len then begin Result := 0; Exit; end;
  avail := len - index;
  if count > avail then count := avail;
  if count < 0 then count := 0;
  Result := count;
end;

{ PXXClampLen for a source whose length is known: Copy of a fixed array. }
function PXXClampCount(len, index, count: NativeInt): NativeInt;
begin
  if index < 0 then index := 0;
  if index >= len then begin Result := 0; Exit; end;
  if count > len - index then count := len - index;
  if count < 0 then count := 0;
  Result := count;
end;

{ Raw forward byte copy. Copy always writes into a freshly allocated block, so
  source and destination never overlap. }
function PXXMemCopy(dest: Pointer; src: Pointer; n: NativeInt): Pointer;
begin
  { One forward block copy in this unit, not two: on x86-64 that is the
    machine's own, and everywhere else PXXBlockCopy already moves a word at a
    time with a byte tail. PXXBlockCopy's return value is the ASCII scan the
    string paths ask for; nothing here wants it. }
{$ifdef CPUX86_64}
  Result := Pointer(__pxxblockmove(Int64(dest), Int64(src), n));
{$else}
  PXXBlockCopy(Int64(dest), Int64(src), n);
  Result := dest;
{$endif}
end;

{ Dynamic-array Delete/Insert support. The compiler lowers Delete/Insert on a
  dynamic array into a fresh SetLength'd temp filled from the (still intact)
  old buffer via these helpers, then assigns the temp back — see
  AN_DYN_DELETE / AN_DYN_INSERT in ir.inc. Copying old-buffer -> new-buffer is
  never self-overlapping, so the forward-only PXXMemCopy applies in both
  directions of the shift. }

{ Element count of a dyn-array data block (0 for a nil/empty handle). }
function PXXDynLen(srcData: Pointer): NativeInt;
begin
  if srcData = nil then Result := 0
  else Result := PMachineWord(Int64(srcData) - 8)^;
end;

{ Length after Delete(arr, index, count). FPC clamp semantics: index < 0 or
  >= len removes nothing; count is clamped to [0 .. len-index]. }
function PXXDynDelNewLen(srcData: Pointer; index: NativeInt; count: NativeInt): NativeInt;
var len, removed: Int64;
begin
  len := PXXDynLen(srcData);
  if (index < 0) or (index >= len) then removed := 0
  else
  begin
    removed := count;
    if removed > len - index then removed := len - index;
    if removed < 0 then removed := 0;
  end;
  Result := len - removed;
end;

{ Fill the fresh Delete destination (PXXDynDelNewLen elements): head
  [0..index) then tail [index+removed .. len), same clamping as above.
  Returns destData (a function so the lowering can store the result to link
  the call into the statement stream, like PXXMemCopy in AN_DYN_COPY). }
function PXXDynDelFill(destData: Pointer; srcData: Pointer; index: NativeInt; count: NativeInt; elemSize: NativeInt): Pointer;
var len, removed, headB, tailB: Int64; dummy: Pointer;
begin
  len := PXXDynLen(srcData);
  if (index < 0) or (index >= len) then removed := 0
  else
  begin
    removed := count;
    if removed > len - index then removed := len - index;
    if removed < 0 then removed := 0;
  end;
  Result := destData;
  if removed = 0 then
  begin
    if len > 0 then dummy := PXXMemCopy(destData, srcData, len * elemSize);
    Exit;
  end;
  headB := index * elemSize;
  tailB := (len - index - removed) * elemSize;
  if headB > 0 then dummy := PXXMemCopy(destData, srcData, headB);
  if tailB > 0 then
    dummy := PXXMemCopy(Pointer(Int64(destData) + headB),
                        Pointer(Int64(srcData) + headB + removed * elemSize), tailB);
end;

{ Fill the fresh Insert destination (len+1 elements): head [0..pos), a
  one-element gap at pos, tail [pos..len). pos = index clamped to [0..len]
  (FPC semantics). Returns the gap's address for the element store. }
function PXXDynInsFill(destData: Pointer; srcData: Pointer; index: NativeInt; elemSize: NativeInt): Pointer;
var len, headB, tailB: Int64; dummy: Pointer;
begin
  len := PXXDynLen(srcData);
  if index < 0 then index := 0;
  if index > len then index := len;
  headB := index * elemSize;
  tailB := (len - index) * elemSize;
  if headB > 0 then dummy := PXXMemCopy(destData, srcData, headB);
  if tailB > 0 then
    dummy := PXXMemCopy(Pointer(Int64(destData) + headB + elemSize),
                        Pointer(Int64(srcData) + headB), tailB);
  Result := Pointer(Int64(destData) + headB);
end;

{ Fill the fresh destination for FPC's array-SPLICE Insert(srcArr, arr, index):
  head [0..pos) from the old buffer, then EVERY element of insData, then the
  tail [pos..len). pos = index clamped to [0..len], same as the one-element
  form. Returns destData -- there is no gap address to hand back, because the
  inserted elements are already in place when this returns; the caller's
  element retain then covers them along with the kept ones. }
function PXXDynInsArrFill(destData: Pointer; srcData: Pointer; insData: Pointer;
                          index: NativeInt; elemSize: NativeInt): Pointer;
var len, insLen, headB, insB, tailB: Int64; dummy: Pointer;
begin
  len := PXXDynLen(srcData);
  insLen := PXXDynLen(insData);
  if index < 0 then index := 0;
  if index > len then index := len;
  headB := index * elemSize;
  insB := insLen * elemSize;
  tailB := (len - index) * elemSize;
  if headB > 0 then dummy := PXXMemCopy(destData, srcData, headB);
  if insB > 0 then
    dummy := PXXMemCopy(Pointer(Int64(destData) + headB), insData, insB);
  if tailB > 0 then
    dummy := PXXMemCopy(Pointer(Int64(destData) + headB + insB),
                        Pointer(Int64(srcData) + headB), tailB);
  Result := destData;
end;

{ Integer div/mod by zero. The backend's pre-divide check calls this instead of
  letting the divide execute (x86 would raw-SIGFPE; ARM would silently yield 0).
  FPC behavior: "Runtime error 200" + exit code 200. Never returns unless a
  hook raises past it. }
procedure PXXDivZero;
begin
  if PXXDivZeroHook <> nil then PXXDivZeroHook();
  writeln('Runtime error 200 (division by zero)');
  Halt(200);
end;

{ The one exit for "this Variant conversion cannot be done". Eight sites in
  builtin.pas each did `writeln(...); Halt(219)` inline, so a program doing the
  ordinary `try i := v; except on E: Exception do ... end` DIED instead of
  taking its handler — FPC catches it there, and the whole point of that try is
  that the text may not be numeric.

  msg is the text AFTER "EVariantError, " so both paths can shape it: the hook
  raises it as the exception message, and the fallback prints the line the
  sites used to print themselves. Never returns when a hook is installed —
  the raise leaves through the exception machinery. }
procedure PXXVariantError(const msg: AnsiString);
begin
  if PXXVariantErrorHook <> nil then PXXVariantErrorHook(msg);
  writeln('Runtime error: EVariantError, ', msg);
  Halt(219);
end;

{ ORDERING when either side holds no value: Unassigned < Null < every value,
  numbers and strings alike, and each no-value equals only itself -- fpc 3.2.2,
  measured (`Null < -5`, `Unassigned < Null`, `Null >= Null` all True). The
  payload of a no-value slot is never read. Pascal only; x86-64's EmitVarBinOp
  and PXXVarBinOpPas both call here, so the two cannot drift.
  feature-a-a-variant-has-no-null-tag }
function PXXVarNoValueCmp(left: Pointer; right: Pointer; opTk: NativeInt): Int64;
var lr, rr: Int64;
begin
  lr := PMachineWord(left)^;
  if lr = 0 then lr := 0 else if lr = 16 then lr := 1 else lr := 2;
  rr := PMachineWord(right)^;
  if rr = 0 then rr := 0 else if rr = 16 then rr := 1 else rr := 2;
  if opTk = 64 then Result := Int64(lr = rr)            { = }
  else if opTk = 65 then Result := Int64(lr <> rr)      { <> }
  else if opTk = 66 then Result := Int64(lr < rr)       { < }
  else if opTk = 67 then Result := Int64(lr <= rr)      { <= }
  else if opTk = 68 then Result := Int64(lr > rr)       { > }
  else Result := Int64(lr >= rr);                       { >= }
end;

{ An OPERATOR with a no-value operand. Unassigned wins over Null and over any
  value (`Unassigned + Null` is Unassigned). Otherwise a Null makes the result
  Null -- except that FPC's `or` and `and` are three-valued: `Null or x` is x
  when x is non-zero (True, 1, 1.5, -1) and `Null and x` is x when x is zero or
  False, in either operand order, keeping x's own type. fpc 3.2.2, measured.
  Writes the result into dest (a scratch slot whose old payload is released
  AFTER the operands are read: dest may be one of them) and returns dest.
  feature-a-a-variant-has-no-null-tag }
{$ifndef PXX_ESP}   { calls PXXVarReleasePayload, which ESP compiles out }
function PXXVarNoValueOp(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt): Int64;
var lt, rt, ot, op, rtag: Int64; otherZero, keepOther: Boolean;
begin
  lt := PMachineWord(left)^;
  rt := PMachineWord(right)^;
  rtag := 16;
  op := 0;
  if (lt = 0) or (rt = 0) then rtag := 0
  else if ((opTk = 30) or (opTk = 31)) and ((lt = 16) <> (rt = 16)) then
  begin
    { exactly one Null, under `and` / `or`: the other operand may decide it }
    if lt = 16 then
    begin
      ot := rt; op := PInt64(Int64(right) + 8)^;
    end
    else
    begin
      ot := lt; op := PInt64(Int64(left) + 8)^;
    end;
    keepOther := False;
    if (ot = 1) or (ot = 2) or (ot = 15) or (ot = 4) then
    begin
      otherZero := op = 0;
      keepOther := True;
    end
    else if ot = 3 then
    begin
      otherZero := PDouble(@op)^ = 0.0;
      keepOther := True;
    end;
    if keepOther then
    begin
      if opTk = 31 then keepOther := not otherZero    { or: a non-zero decides }
      else keepOther := otherZero;                    { and: a zero decides }
    end;
    if keepOther then rtag := ot;
  end;
  PXXVarReleasePayload(dest);
  PMachineWord(dest)^ := rtag;
  if rtag = 0 then op := 0
  else if rtag = 16 then op := 0;
  PInt64(Int64(dest) + 8)^ := op;
  Result := Int64(dest);
end;
{$endif}

{ Failed `as` downcast: the instance is not of the requested class. FPC raises
  EInvalidCast (Runtime error 219 without sysutils). Never returns unless a
  hook raises past it. }
procedure PXXInvalidCast;
begin
  if PXXInvalidCastHook <> nil then PXXInvalidCastHook();
  writeln('Runtime error 219 (invalid typecast)');
  Halt(219);
end;

{ {$Q+} overflow trap target: the checked add/sub/mul codegen branches here
  when the operation wrapped. FPC behavior: "Runtime error 215" + exit code
  215. Never returns unless a hook raises past it.
  feature-pascal-overflow-checks-q-plus. }
procedure PXXOverflow;
begin
  if PXXOverflowHook <> nil then PXXOverflowHook();
  writeln('Runtime error 215 (arithmetic overflow)');
  Halt(215);
end;

{ The checked 64x64 multiply, for the 32-bit targets (ir.inc lowers a
  {$Q+} `*` with a 64-bit operand to these there). The product is computed
  WRAPPED and then tested by dividing it back: for b <> 0, the multiply
  overflowed exactly when r div b <> a. If it did not overflow, r = a*b and the
  division is exact. If it did, r and a*b are congruent mod 2^64 but unequal,
  so they differ by at least 2^64 > |b|, and r div b cannot land back on a.
  The one signed pair the division cannot test is b = -1, where r div b is
  itself -Low(Int64); that pair (and its mirror a = -1) overflows exactly when
  the other operand is Low(Int64).
  bug-a-64-bit-multiply-overflow-is-unchecked-under-q-plus-on-riscv32-and-xtensa }
function PXXMulOvfS64(a, b: Int64): Int64;
var r, lo: Int64;
begin
  r := a * b;
  lo := -9223372036854775807 - 1;
  if (a = 0) or (b = 0) then
  begin
    PXXMulOvfS64 := 0;
    Exit;
  end;
  if b = -1 then
  begin
    if a = lo then PXXOverflow;
  end
  else if a = -1 then
  begin
    if b = lo then PXXOverflow;
  end
  else if r div b <> a then
    PXXOverflow;
  PXXMulOvfS64 := r;
end;

function PXXMulOvfU64(a, b: QWord): QWord;
var r: QWord;
begin
  r := a * b;
  if (b <> 0) and (r div b <> a) then PXXOverflow;
  PXXMulOvfU64 := r;
end;

{ {$R+} range trap: FPC behavior 'Runtime error 201' + exit code 201.
  feature-pascal-range-checks-r-plus. }
procedure PXXRangeError;
begin
  if PXXRangeErrorHook <> nil then PXXRangeErrorHook();
  writeln('Runtime error 201 (range check error)');
  Halt(201);
end;

{ {$R+} narrowing-assignment guard: the parser wraps the assigned value in
  this call when the destination's ordinal range is narrower than the
  computed width. Pure Pascal, so every target gets range checks for free. }
function PXXRangeChkI64(v, lo, hi: Int64): Int64;
begin
  if (v < lo) or (v > hi) then PXXRangeError;
  Result := v;
end;

{ Nil-reference trap. 216 is FPC's code for a memory fault, and it is what
  --fpc-mem-errors reports for a real SIGSEGV, so the emitted check and the
  signal path agree on the number a program exits with — the difference is that
  this one fires BEFORE the fault, from ordinary call context, so a hook can
  raise past it and `try..except` runs.

  A hook slot rather than a hardwired writeln+Halt, and that is not decoration:
  on an MCU halting is usually wrong, and printing is usually fine but NOT
  always — a program driving a protocol-sensitive serial link has to be able to
  say "not on my UART". Default nil keeps FPC-without-sysutils behaviour. }
procedure PXXExitProcess;
begin
  Halt(ExitCode);
end;

{ the end of a raise nobody handles, called by the exception runtime }
procedure PXXUnhandledExit;
begin
  Halt(217);
end;

procedure PXXNilRef;
begin
  if PXXNilRefHook <> nil then PXXNilRefHook();
  writeln('Runtime error 216 (nil reference)');
  Halt(216);
end;

{ NOTE there is no PXXNilChkPtr guard FUNCTION, and there was for one commit.
  Wrapping the pointer in a call — the shape PXXRangeChkI64 uses, and much the
  nicer code — costs a call on every checked site, which on a loop of 60M method
  calls measured 0.44s -> 0.65s. `inline` does not rescue it: inline v1 retains
  only single-expression bodies with no call in them, and the call is this body's
  entire purpose. So the compare and branch are built as IR at the call site
  (IRWrapNilChk in ir.inc) and only the cold arm lands here — 0.42s -> 0.43s.
  feature-a-emitted-nil-checks }

{ {$R+} dynamic-array index guard: count lives at [data-8] (the dyn-array
  header), nil = length 0. Returns the index unchanged when in range. }
{ the address of an element, checked: for a base that may be computed only once }
function PXXDynElemChk(dataPtr: Pointer; idx, size: Int64): Pointer;
begin
  Result := Pointer(NativeInt(dataPtr) + NativeInt(PXXDynIdxChkI64(dataPtr, idx) * size));
end;

function PXXDynIdxChkI64(dataPtr: Pointer; idx: Int64): Int64;
var cnt: Int64;
begin
  if dataPtr = nil then cnt := 0
  else cnt := PInt64(Int64(dataPtr) - 8)^;
  if (idx < 0) or (idx >= cnt) then PXXRangeError;
  Result := idx;
end;

function PXXStrIdxChkI64(dataPtr: Pointer; idx: Int64): Int64;
{ s[idx] under R+: 1..Length }
var cnt: Int64;
begin
  if dataPtr = nil then cnt := 0
  else cnt := PInt64(Int64(dataPtr) - 8)^;
  if (idx < 1) or (idx > cnt) then PXXRangeError;
  Result := idx;
end;

{$ifdef CPU_XTENSA}
{ Unsigned 32-bit divide: restoring shift-subtract. No div/mod operator used. }
function __pxx_udivsi3(n: LongWord; d: LongWord): LongWord;
var q, r, bit: LongWord; i: Integer;
begin
  q := 0;
  r := 0;
  if d = 0 then
  begin
    Result := 0;   { HW would trap; return 0 rather than loop forever }
    Exit;
  end;
  i := 31;
  while i >= 0 do
  begin
    r := r shl 1;
    bit := (n shr i) and 1;
    r := r or bit;
    if r >= d then
    begin
      r := r - d;
      q := q or (LongWord(1) shl i);
    end;
    i := i - 1;
  end;
  Result := q;
end;

{ Signed 32-bit divide: magnitude divide + sign fixup. }
function __pxx_divsi3(a: Integer; b: Integer): Integer;
var na, nb, q: LongWord; neg: Boolean;
begin
  neg := (a < 0) <> (b < 0);
  if a < 0 then na := LongWord(-a) else na := LongWord(a);
  if b < 0 then nb := LongWord(-b) else nb := LongWord(b);
  q := __pxx_udivsi3(na, nb);
  if neg then Result := -Integer(q) else Result := Integer(q);
end;

{ Signed 32-bit modulo: a - (a div b) * b. The multiply (mull) is present on
  LX6; only the divide option is missing. }
function __pxx_modsi3(a: Integer; b: Integer): Integer;
begin
  Result := a - __pxx_divsi3(a, b) * b;
end;

{ Unsigned 32-bit modulo, for an unsigned `mod` / C `%` on LX6. }
function __pxx_umodsi3(n: LongWord; d: LongWord): LongWord;
begin
  Result := n - __pxx_udivsi3(n, d) * d;
end;
{$endif}

{$ifndef PXX_ESP}
{ Variant + float-formatting runtime (not on ESP yet). }
type
  PDouble = ^Double;

{ The bitwise operator set, named once. tkAnd = 30, tkOr = 31, tkShl = 103,
  tkXor = 117, tkShr = 119 — the TTokenKind ordinals from defs.inc, which the
  runtime cannot see.

  1119 is not a token: it is the out-of-band opcode PXXVarBinOpPas substitutes
  for tkShr, spelling "shift right, LOGICALLY". The runtime cannot see
  PyProgramMode, so the language split is made by the CALLER — Pascal enters
  through PXXVarBinOpPas and rewrites the opcode, NilPy enters PXXVarBinOp
  directly and keeps 119. Same seam, same reason, as the string rule that
  wrapper already carries. }
function VarOpIsBitwise(opTk: NativeInt): Boolean;
begin
  VarOpIsBitwise := (opTk = 30) or (opTk = 31) or (opTk = 103) or
                    (opTk = 117) or (opTk = 119) or (opTk = 1119);
end;

{ Apply one of them to two already-integral operands. Kept apart from its two
  call sites so the INTEGER arm and the FLOAT arm of PXXVarBinOp cannot drift
  the way this function and x86-64's EmitVarBinOp did.
  119 (`shr`) is ARITHMETIC (sign-extending), matching the `sar` x86-64 emits
  for NilPy and Python's `>>`; 1119 is LOGICAL, which is what Pascal's own
  `shr` does on a static Integer or Int64, so a Variant answers the same. FPC's
  Variant `shr` is a third thing — it narrows to 32 bits first, so
  `v(-12) shr 1` is 2147483642 there — and that narrowing is a behaviour we do
  not copy (decide-variant-bitwise-width, decided 2026-08-25, option 2).
  All of them agree on non-negative operands.
  bug-a-variant-shr-is-arithmetic-where-static-shr-is-logical }
function VarBitwiseInt(lVal, rVal: Int64; opTk: NativeInt): Int64;
var r: Int64;
begin
  if opTk = 30 then r := lVal and rVal
  else if opTk = 31 then r := lVal or rVal
  else if opTk = 117 then r := lVal xor rVal
  else if opTk = 103 then r := lVal shl rVal
  else if opTk = 1119 then r := lVal shr rVal             { Pascal: logical shr }
  else if lVal < 0 then r := not ((not lVal) shr rVal)    { NilPy: arithmetic shr }
  else r := lVal shr rVal;
  VarBitwiseInt := r;
end;

function PXXVarBinOp(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt; isCompare: NativeInt): Int64;
var
  lTag, rTag, lVal, rVal, resVal: Int64;
  lDbl, rDbl, resDbl: Double;
  lStr, rStr, resStr: Pointer;
  lLen, rLen: Int64;
  lStrPtr, rStrPtr: Pointer;
begin
  lTag := PMachineWord(left)^;
  rTag := PMachineWord(right)^;
  lVal := PMachineWord(Int64(left) + 8)^;
  rVal := PMachineWord(Int64(right) + 8)^;

  { 0. None (VT_EMPTY) equality, ahead of every other dispatch -- the twin of
    x86-64's inline arm in EmitVarBinOp, which is the only place this rule
    lived. None equals None and nothing else; the numeric path below reads a
    None slot's 0 payload, so on every other backend `0 == None`,
    `0.0 == None` and `False == None` answered True (and `!=` False).
    bug-nilpy-none-equals-zero-is-true, the half only x86-64 got. }
  if (isCompare = 1) and ((opTk = 64) or (opTk = 65)) and
     ((lTag = 0) or (rTag = 0)) then
  begin
    if opTk = 64 then Result := Int64(lTag = rTag)     { tkEq }
    else Result := Int64(lTag <> rTag);                { tkNeq }
    Exit;
  end;

  { 1. String check }
  if (isCompare = 1) or (opTk = 70) then { tkPlus = 70 }
  begin
    if (lTag = 6) or (lTag = 5) or (rTag = 6) or (rTag = 5) then
    begin
      if isCompare = 1 then
      begin
        { A side whose tag is neither string nor char (mixed string/number)
          compares unequal, unordered. }
        if not (((lTag = 5) or (lTag = 6)) and ((rTag = 5) or (rTag = 6))) then
        begin
          if opTk = 65 then Result := 1 else Result := 0; { tkNeq = 65 }
          Exit;
        end;

        if (lTag = 5) and (rTag = 5) then
        begin
          { Char comparison }
          if opTk = 64 then Result := Int64(lVal = rVal)
          else if opTk = 65 then Result := Int64(lVal <> rVal)
          else if opTk = 66 then Result := Int64(lVal < rVal)
          else if opTk = 67 then Result := Int64(lVal <= rVal)
          else if opTk = 68 then Result := Int64(lVal > rVal)
          else if opTk = 69 then Result := Int64(lVal >= rVal);
          Exit;
        end
        else
        begin
          { String (or char-vs-string) comparison, lexicographic. A char side
            reads its payload as a 1-byte buffer at the slot, mirroring the
            concat arm below. }
          if lTag = 5 then
          begin
            lStr := Pointer(Int64(left) + 8);
            lLen := 1;
          end
          else
          begin
            lStr := Pointer(lVal);
            if lStr = nil then lLen := 0 else lLen := PMachineWord(Int64(lStr) - 8)^;
          end;
          if rTag = 5 then
          begin
            rStr := Pointer(Int64(right) + 8);
            rLen := 1;
          end
          else
          begin
            rStr := Pointer(rVal);
            if rStr = nil then rLen := 0 else rLen := PMachineWord(Int64(rStr) - 8)^;
          end;

          { resVal = -1 / 0 / +1 ordering: byte compare over the common
            prefix, then the shorter string orders first. }
          resVal := 0;
          lVal := 0;                      { reused as the byte index }
          while (resVal = 0) and (lVal < lLen) and (lVal < rLen) do
          begin
            rVal := Int64(PByte(Int64(lStr) + lVal)^) - Int64(PByte(Int64(rStr) + lVal)^);
            if rVal < 0 then resVal := -1
            else if rVal > 0 then resVal := 1;
            lVal := lVal + 1;
          end;
          if resVal = 0 then
          begin
            if lLen < rLen then resVal := -1
            else if lLen > rLen then resVal := 1;
          end;

          if opTk = 64 then Result := Int64(resVal = 0)
          else if opTk = 65 then Result := Int64(resVal <> 0)
          else if opTk = 66 then Result := Int64(resVal < 0)
          else if opTk = 67 then Result := Int64(resVal <= 0)
          else if opTk = 68 then Result := Int64(resVal > 0)
          else if opTk = 69 then Result := Int64(resVal >= 0)
          else Result := 0;
          Exit;
        end;
      end
      else
      begin
        { tkPlus: string concatenation }
        if lTag = 5 then
        begin
          lStrPtr := Pointer(Int64(left) + 8);
          lLen := 1;
        end
        else
        begin
          lStrPtr := Pointer(lVal);
          if lStrPtr = nil then lLen := 0 else lLen := PMachineWord(Int64(lStrPtr) - 8)^;
        end;

        if rTag = 5 then
        begin
          rStrPtr := Pointer(Int64(right) + 8);
          rLen := 1;
        end
        else
        begin
          rStrPtr := Pointer(rVal);
          if rStrPtr = nil then rLen := 0 else rLen := PMachineWord(Int64(rStrPtr) - 8)^;
        end;

        resStr := PXXStrConcat(lLen, lStrPtr, rStrPtr, rLen);
        if PMachineWord(dest)^ = 6 then
          PXXStrDecRef(Pointer(PMachineWord(Int64(dest) + 8)^));
        PMachineWord(dest)^ := 6;
        PMachineWord(Int64(dest) + 8)^ := Int64(resStr);
        Result := Int64(dest);
        Exit;
      end;
    end;
  end;

  { 2. Numeric path.
    Re-read both payloads as the full 8 bytes of the slot. The reads at the top
    of this function go through PMachineWord, which is pointer-sized — exactly right
    for the string arms above, where the payload IS a handle, and exactly wrong
    here: on a 32-bit target it takes 4 bytes, so -2 arrives as 4294967294 and
    every negative operand or result comes back zero-extended. The double arm
    already knew this (it reads through PDouble); the integer arm did not. }
  lVal := PInt64(Int64(left) + 8)^;
  rVal := PInt64(Int64(right) + 8)^;

  if (lTag = 3) or (rTag = 3) or (opTk = 73) then { VT_DOUBLE = 3, tkSlash = 73 }
  begin
    { Read double payloads straight from the slot: on 32-bit targets lVal
      holds only the low machine word, so a bounce through @lVal would
      truncate the double. }
    if lTag = 3 then
      lDbl := PDouble(Int64(left) + 8)^
    else
      lDbl := lVal;

    if rTag = 3 then
      rDbl := PDouble(Int64(right) + 8)^
    else
      rDbl := rVal;

    if isCompare = 1 then
    begin
      if opTk = 64 then Result := Int64(lDbl = rDbl)
      else if opTk = 65 then Result := Int64(lDbl <> rDbl)
      else if opTk = 66 then Result := Int64(lDbl < rDbl)
      else if opTk = 67 then Result := Int64(lDbl <= rDbl)
      else if opTk = 68 then Result := Int64(lDbl > rDbl)
      else if opTk = 69 then Result := Int64(lDbl >= rDbl);
      Exit;
    end
    else if (opTk = 33) or (opTk = 34) or VarOpIsBitwise(opTk) then
    begin
      if VarOpIsBitwise(opTk) then
      begin
        { A BITWISE op with a float operand: FPC ROUNDS it to an integer first
          — `v(1.5) and v(10)` is 2, not the 0 that truncating gives. Same
          Round-not-Trunc rule VariantToInt64 already follows. div/mod below
          keep Pascal's truncation, which is a different operator rather than
          an inconsistency. }
        lVal := Round(lDbl);
        rVal := Round(rDbl);
        resVal := VarBitwiseInt(lVal, rVal, opTk);
      end
      else
      begin
        lVal := Trunc(lDbl);
        rVal := Trunc(rDbl);
        { The same pre-divide check an ordinary integer divide gets. Without it a
          variant `1 div 0` answered GARBAGE here (-1 on i386/arm32, 0 on aarch64
          -- whatever the target's divide instruction does with a zero divisor)
          while the identical program on plain Integers raised EDivByZero. FPC
          raises for both. bug-a-a-variant-div-by-zero-sigfpes-or-answers-garbage }
        if rVal = 0 then PXXDivZero;
        if opTk = 33 then resVal := lVal div rVal else resVal := lVal mod rVal;
      end;
      if PMachineWord(dest)^ = 6 then
        PXXStrDecRef(Pointer(PMachineWord(Int64(dest) + 8)^));
      PMachineWord(dest)^ := 1;
      PInt64(Int64(dest) + 8)^ := resVal;   { full 8 bytes — see the note above }
      Result := Int64(dest);
      Exit;
    end
    else
    begin
      if opTk = 70 then resDbl := lDbl + rDbl
      else if opTk = 71 then resDbl := lDbl - rDbl
      else if opTk = 72 then resDbl := lDbl * rDbl
      else if opTk = 73 then resDbl := lDbl / rDbl;

      if PMachineWord(dest)^ = 6 then
        PXXStrDecRef(Pointer(PMachineWord(Int64(dest) + 8)^));
      PMachineWord(dest)^ := 3;
      PDouble(Int64(dest) + 8)^ := resDbl;
      Result := Int64(dest);
      Exit;
    end;
  end
  else
  begin
    { Both are integer-class }
    if isCompare = 1 then
    begin
      if opTk = 64 then Result := Int64(lVal = rVal)
      else if opTk = 65 then Result := Int64(lVal <> rVal)
      else if opTk = 66 then Result := Int64(lVal < rVal)
      else if opTk = 67 then Result := Int64(lVal <= rVal)
      else if opTk = 68 then Result := Int64(lVal > rVal)
      else if opTk = 69 then Result := Int64(lVal >= rVal);
      Exit;
    end
    else
    begin
      { Pre-divide check -- see the note in the double arm above. }
      if ((opTk = 33) or (opTk = 34)) and (rVal = 0) then PXXDivZero;
      if opTk = 70 then resVal := lVal + rVal
      else if opTk = 71 then resVal := lVal - rVal
      else if opTk = 72 then resVal := lVal * rVal
      else if opTk = 33 then resVal := lVal div rVal
      else if opTk = 34 then resVal := lVal mod rVal
      { The BITWISE ops. x86-64's inline EmitVarBinOp has had them for as long
        as NilPy has needed machine-word masking; this function — the dispatch
        every OTHER target uses — did not, so the if-chain ran off its end and
        stored whatever resVal happened to hold. `v(12) and v(10)` answered
        -524095488 on i386, 4358436 on aarch64 and 1082138624 on arm32, for the
        source that gives 8 on x86-64 and under FPC. One concept, two
        implementations, and only one of them was ever finished.
        bug-a-not-on-an-integer-variant-answers-a-boolean }
      else if VarOpIsBitwise(opTk) then resVal := VarBitwiseInt(lVal, rVal, opTk)
      else
      begin
        { and no silent fall-through ever again: an operator this function does
          not implement now SAYS so rather than returning the stack. }
        PXXVariantError('unsupported operator on a Variant');
        resVal := 0;
      end;

      if PMachineWord(dest)^ = 6 then
        PXXStrDecRef(Pointer(PMachineWord(Int64(dest) + 8)^));
      PMachineWord(dest)^ := 1;
      PInt64(Int64(dest) + 8)^ := resVal;   { full 8 bytes — see the note above }
      Result := Int64(dest);
      Exit;
    end;
  end;
end;

{ Pascal's UNARY `not` on a Variant. Bitwise on an integer, logical on a
  Boolean — Pascal picks between the two from the operand's type, and on a
  Variant only the runtime TAG knows it. FPC dispatches exactly this way:
  `not v` is -13 for v=12 and False for v=True.

  Before this, `not v` was lowered as Python TRUTHINESS for every tag, so
  `not v` with v=12 answered False. Wrong twice over — the VALUE, and the
  result's TYPE, so `mask := not flags` handed a Boolean to everything
  downstream and nothing afterwards mentioned `not`. The Boolean rows agreeing
  is what hid it. NilPy keeps the truthiness lowering (Python's `not 12` IS
  False) and never calls this.
  bug-a-not-on-an-integer-variant-answers-a-boolean }
function PXXVarNot(dest: Pointer; src: Pointer): Int64;
var tag, v: Int64;
begin
  tag := PMachineWord(src)^;
  { the destination may be a reused temp still holding a string handle }
  if PMachineWord(dest)^ = 6 then
    PXXStrDecRef(Pointer(PMachineWord(Int64(dest) + 8)^));
  if tag = 16 then                      { VT_NULL: `not Null` is Null }
  begin
    PMachineWord(dest)^ := 16;
    PInt64(Int64(dest) + 8)^ := 0;
  end
  else if tag = 4 then                  { VT_BOOL }
  begin
    v := PInt64(Int64(src) + 8)^;
    PMachineWord(dest)^ := 4;
    PInt64(Int64(dest) + 8)^ := Int64(v = 0);
  end
  else if (tag = 1) or (tag = 2) or (tag = 15) then   { VT_INT, VT_INT64, VT_QWORD }
  begin
    v := PInt64(Int64(src) + 8)^;
    PMachineWord(dest)^ := 1;
    PInt64(Int64(dest) + 8)^ := not v;
  end
  else if tag = 3 then                  { VT_DOUBLE }
  begin
    { round, then complement: FPC's `not v(1.5)` is -3, not -2. Same
      Round-not-Trunc rule as the bitwise binops above. Written directly now
      that `not Round(..)` is bitwise -- the local this used to round through
      was a workaround for
      bug-p-not-of-a-builtin-round-or-trunc-call-is-logical, since fixed. }
    PMachineWord(dest)^ := 1;
    PInt64(Int64(dest) + 8)^ := not Round(PDouble(Int64(src) + 8)^);
  end
  else if tag = 0 then                  { VT_EMPTY / Null propagates }
  begin
    PMachineWord(dest)^ := 0;
    PInt64(Int64(dest) + 8)^ := 0;
  end
  else
    PXXVariantError('`not` needs an ordinal Variant');
  Result := Int64(dest);
end;

{ `v := v + x` on a VARIANT slot, appended in place. Returns 1 when it handled
  the operation and 0 when the caller must fall back to the general
  PXXVarBinOp path.

  This is the variant twin of PXXStrAppend, and it is the one that matters for
  Nil-Python: a loop-carried `s` infers tyVariant, not tyAnsiString, so the
  typed-store append never sees it and every `s = s + c` went through
  PXXVarBinOp -> PXXStrConcat, allocating and copying the whole accumulation
  per iteration (bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-
  cpython, cause B — 62.5% of uforth's instructions).

  The payload word of a VT_STRING slot IS a managed handle slot, so appending
  into `dest + 8` is exactly the typed case with a tag word in front of it.

  Only string-into-string and char-into-string are taken; everything else —
  numbers, objects, an unset dest — answers 0 and keeps the general path, which
  stays the single definition of what `+` means on variants. }
function PXXVarStrAugAdd(dest: Pointer; right: Pointer): Int64;
{ PXXVarStrAppend for a string that nobody else holds; 0 when somebody does,
  and dest is as it was. }
var h: Int64;
begin
  Result := 0;
  if PMachineWord(dest)^ <> 6 then Exit;
  h := PMachineWord(Int64(dest) + 8)^;
  if h = 0 then Exit;
  if PMachineWord(h - 16)^ <> 1 then Exit;
  if (PXXHdrMeta(Pointer(h)) and PXX_FLAG_STATIC) <> 0 then Exit;
  Result := PXXVarStrAppend(dest, right);
end;

function PXXVarStrAppend(dest: Pointer; right: Pointer): Int64;
var dTag, rTag: Int64; rp: Pointer; rLen: Int64;
begin
  Result := 0;
  if (dest = nil) or (right = nil) then Exit;
  dTag := PMachineWord(dest)^;
  if dTag <> 6 then Exit;                        { VT_STRING }
  rTag := PMachineWord(right)^;
  if rTag = 6 then
  begin
    rp := Pointer(PMachineWord(Int64(right) + 8)^);
    if rp = nil then begin Result := 1; Exit; end;   { appending '' }
    rLen := PMachineWord(Int64(rp) - 8)^;
  end
  else if rTag = 5 then                          { VT_CHAR: the byte is the
                                                   low end of the payload word }
  begin
    rp := Pointer(Int64(right) + 8);
    rLen := 1;
  end
  else Exit;
  PXXStrAppend(Pointer(Int64(dest) + 8), rp, rLen);
  Result := 1;
end;

procedure PXXVarNilObjIsNone(v: Pointer);
{ A nil object boxed into a variant must read as None: `f() if c else None`
  with f() returning None, `[f()]`, an Optional passed through a variant
  parameter. The fill stored the class tag with a 0 payload, so on every
  backend but x86-64 (whose inline VAR_STORE/VAR_BOX already made this test)
  `w is None` answered False and the None guard after it was ENTERED.
  bug-nilpy-conditional-expression-loses-none-identity, the half that only
  x86-64 ever got. }
begin
  if PMachineWord(NativeInt(v) + 8)^ = 0 then
    PMachineWord(v)^ := 0;                   { VT_EMPTY }
end;

procedure PXXVarClear(v: Pointer);
{ Release a string payload and zero the 16-byte slot (both words fully, so
  32-bit targets leave no stale high halves behind). Object payloads ride
  PXXObjRelease, whose PXX_OBJ_MAGIC guard makes it a no-op on manual-lifetime
  Pascal instances. A promo-block tag rides in a variant as a managed
  AnsiString of its decimal — same release as VT_STRING (this portable body
  once missed that, a cross-target leak).

  This is the PORTABLE half of a pair: x86-64 emits the same test inline
  (EmitVariantClear, compiler/ir_codegen.inc) and every other target calls
  here. So the two must agree, and they agree by both reading a RANGE whose
  bounds are two named numbers rather than a list of tags.

  What the old shape cost, since it is the reason for the range: the list used
  to be spelled out in four places, and a tag added to the emitters but not
  here does not fail loudly — the slot is simply never released and the only
  symptom is RSS. Tag 10 was missed here exactly that way, which is what made
  an ESCAPING closure keep leaking after the object itself had been given a
  refcount: the caller's hidden-destination temp for a variant-returning call
  is re-prepared through this routine once per loop iteration
  (bug-nilpy-bound-fn-closure-objects-are-never-freed,
  refactor-a-variant-object-tag-list-lives-in-four-places). }
var a: NativeInt;
begin
  PXXVarReleasePayload(v);
  { The 16 bytes stored inline, not through PXXMemZero: this is the hottest
    zeroing site in a NilPy program (every variant temp re-prepared per loop
    iteration), and a call plus a counted loop for a span that is always
    exactly two or four words cost more than the whole store. A slot that is
    not word-aligned (a packed record) still takes the call, which asks its own
    alignment question. }
  a := NativeInt(v);
  if (a and (SizeOf(NativeInt) - 1)) = 0 then
  begin
    PMachineWord(a)^ := 0;
    PMachineWord(a + SizeOf(NativeInt))^ := 0;
{$ifdef CPU32}
    PMachineWord(a + 8)^ := 0;
    PMachineWord(a + 12)^ := 0;
{$endif}
  end
  else
    PXXMemZero(v, 16);
end;

{ Clear the variants at up to 32 eight-byte steps below top at once: bit i of
  mask names the variant at top - i * 8. riscv32 on ESP clears a proc's variant
  locals at scope exit with one call to this per window instead of an address
  and a PXXVarClear call per local -- PXXStrDecRefMask's reason, for the
  16-byte slots NilPy fills with every boxed argument. }
procedure PXXVarClearMask(top: Pointer; mask: LongWord);
var a: NativeInt;
begin
  a := NativeInt(top);
  while mask <> 0 do
  begin
    if (mask and 1) <> 0 then PXXVarClear(Pointer(a));
    mask := mask shr 1;
    a := a - 8;
  end;
end;

procedure PXXVarReleasePayload(v: Pointer);
{ PXXVarClear WITHOUT the zeroing — release the managed payload and leave the
  16 slot bytes alone.

  This is the half a variant-to-variant ASSIGNMENT wants, and calling the full
  PXXVarClear there was a real bug: the emitters do

      PXXVarRetain(src); PXXVarClear(dest); copy 16 bytes src -> dest

  and the retain-before-release makes the ALIASED case safe for the payload's
  REFCOUNT — which is what the comment at every one of those sites claimed was
  the whole story. It is not: when src and dest are the same slot, PXXMemZero
  wipes the bytes the copy is about to read, so `v := v` copied sixteen zeroes
  over itself and the variant came back Empty, on every target, where FPC leaves
  the value. It leaked too: the retain took the payload to +2, the release put
  it back to +1, and then nothing referenced it.

  Splitting the routine rather than branching on `src = dest` in six emitters:
  the zeroing was never wanted on this path in the FIRST place — the bytes are
  overwritten by the copy on the very next instruction — so removing it is the
  fix and a self-assignment then falls out as the degenerate case (retain +1,
  release -1, copy a slot onto itself) with no test to get wrong and no branch
  in the hot path. bug-a-a-variant-assigned-to-itself-becomes-empty }
begin
  if (PMachineWord(v)^ = VT_STRING_TAG) or
     ((PMachineWord(v)^ >= VT_PROMO_FIRST) and (PMachineWord(v)^ <= VT_PROMO_LAST)) then
    PXXStrDecRef(Pointer(PMachineWord(Int64(v) + 8)^))
  else if (PMachineWord(v)^ >= VT_OBJ_FIRST) and (PMachineWord(v)^ <= VT_OBJ_LAST) then
    PXXObjRelease(Pointer(PMachineWord(Int64(v) + 8)^))
  else if PMachineWord(v)^ = VT_INTF_TAG then
    PXXIntfReleaseAny(Pointer(PMachineWord(Int64(v) + 8)^));
end;

{ Retain ONE promo-int element in place: an inline-tier slot owns nothing, a
  heap-tier slot's payload is a managed AnsiString and needs exactly one incref.

  Exists because x86-64 INLINES SetLength rather than calling PXXDynSetLen, so
  its element walk is emitted as machine code and cannot express this two-line
  conditional without hand-emitting a branch at each of the two lowering sites.
  A call it can make instead keeps the tag test in one place, which is the same
  argument ManagedElemKind's own header makes about the policy it answers.
  bug-a-x86-64-inline-setlength-never-retains-promo-or-variant-elements }
procedure PXXPromoRetainOne(p: Pointer);
begin
  if p = nil then Exit;
  if PMachineWord(p)^ = PROMO_TAG_HEAP then
    PXXStrIncRef(Pointer(PMachineWord(Int64(p) + SizeOf(NativeInt))^));
end;

procedure PXXVarRetain(v: Pointer);
{ The exact mirror of PXXVarClear — see the note there. }
begin
  if (PMachineWord(v)^ = VT_STRING_TAG) or
     ((PMachineWord(v)^ >= VT_PROMO_FIRST) and (PMachineWord(v)^ <= VT_PROMO_LAST)) then
    PXXStrIncRef(Pointer(PMachineWord(Int64(v) + 8)^))
  else if (PMachineWord(v)^ >= VT_OBJ_FIRST) and (PMachineWord(v)^ <= VT_OBJ_LAST) then
    PXXObjRetain(Pointer(PMachineWord(Int64(v) + 8)^))
  else if PMachineWord(v)^ = VT_INTF_TAG then
    PXXIntfAddRefAny(Pointer(PMachineWord(Int64(v) + 8)^));
end;

procedure PXXVarSetIntf(v: Pointer; inst: Pointer);
{ Box an interface value into a variant slot: release whatever the slot held,
  write {VT_INTF_TAG, instance}, and take the +1.

  A CALL rather than an inline boxing arm in seven backends, and that is the
  point: the interface case cannot be recognised from a TTypeKind (an interface
  is tyRecord there, indistinguishable from a plain record, which must keep
  refusing), so it is recognised in ir.inc's assignment lowering where the AST
  node is still in hand -- and lowering it to this call means no backend needs a
  boxing edit at all. The CLEAR side still needs its arm in each inline emitter,
  because those emitters test the tag themselves.

  Retain AFTER the clear is safe here in the way the variant-to-variant copy's
  retain-before-release is not: `inst` is a bare instance pointer already held
  by the source interface variable, so it cannot be freed by clearing v -- v's
  old payload is a different value, or the same one holding a reference the
  clear brings from 2 to 1. Self-assignment through a variant goes through
  PXXVarRetain/PXXVarReleasePayload, not here. }
begin
  if v = nil then Exit;
  PXXVarReleasePayload(v);
  PMachineWord(v)^ := VT_INTF_TAG;
  PMachineWord(Int64(v) + 8)^ := PtrUInt(inst);
  if inst <> nil then PXXIntfAddRefAny(inst);
end;

procedure PXXIntfFromVariant(dest: Pointer; v: Pointer);
{ `g := v` where g is an interface and v a Variant: ARC-correct assignment of a
  boxed interface out of a variant slot.

  RETAIN THE SOURCE BEFORE RELEASING THE DESTINATION, which is the same order
  PXXIntfAssign uses and for the same reason: dest may already hold the very
  object v does, and releasing first can take it to zero and free it before the
  store. The order costs one extra pair of calls on the aliased case and is the
  only one that is correct.

  AN EMPTY SLOT IS NIL AND ANY OTHER PAYLOAD IS A RUNTIME ERROR, which is where
  this stopped being "return nil and be honest". Measured against fpc 3.2.2,
  2026-09-09, on `h := v` for an interface h:

      v := Unassigned   ->  h = nil, no exception
      v := Null         ->  EVariantTypeCastError (Null into Unknown)
      v := 'abc' / 5    ->  EVariantTypeCastError

  So FPC splits the population, and it splits it the way CLAUDE.md's "ask what
  the source MEANT" argues for: an unset variant read into an interface is a
  program saying "nothing here", and a variant holding a STRING read into an
  interface is a program that is already wrong. Returning nil for the second
  half is the silent answer -- the mistake surfaces later, as a nil dereference
  at the first method call, arbitrarily far from the assignment that caused it.
  Halt(220) is FPC's own "invalid variant typecast" code and it names the
  ACTUAL error at the ACTUAL line. This unit is a leaf with no exception
  machinery (see PXXHdrKindCheck's Halt(204) for the same shape), so the halt is
  the diagnostic rather than a raise; a raise belongs here the day builtinheap
  can reach one.

  RETAINING NIL AND RELEASING THE OLD VALUE STILL HAPPENS FIRST on the empty
  path -- `h := Unassigned` must drop h's reference, not leak it.
  bug-p-a-variant-cannot-hold-an-interface }
var inst, old: Pointer;
    tag: PtrUInt;
begin
  if dest = nil then Exit;
  inst := nil;
  if v <> nil then
  begin
    tag := PMachineWord(v)^;
    if tag = VT_INTF_TAG then
      inst := Pointer(PMachineWord(Int64(v) + 8)^)
    else if tag <> VT_EMPTY_TAG then
      Halt(220);   { invalid variant typecast -- see the header }
  end;
  if inst <> nil then PXXIntfAddRefAny(inst);
  old := Pointer(PMachineWord(dest)^);
  if old <> nil then PXXIntfReleaseAny(old);
  PMachineWord(dest)^ := PtrUInt(inst);
end;


{ ---- Float -> text writers (portable bodies for the cross targets, used in
  place of the per-arch EmitWriteFloat* emitters; x86-64 keeps its native
  ones and this code must match their output byte for byte).

  32-bit targets have no 64-bit integer registers, so all the scaling and
  digit extraction here stays in Double: every intermediate is an integral
  double below 2^53 (exactly representable), and each per-digit quotient is
  provably more than half an ulp below the next integer, so Trunc of the
  rounded quotient equals the exact integer digit.

  The i386/ARM32 internal call ABI passes every argument as one pointer-sized
  slot, so no helper here may take or return a Double; values cross procedure
  boundaries by address. Round-to-nearest-even (the cvtsd2si / fcvtns
  semantics) is done with the 2^52 add/sub trick, written as separate
  statements so no constant folding can collapse it. }

function PxxIntDDigits(pv: Pointer; emit: NativeInt): NativeInt; forward;
function PxxFracDigits(pv: Pointer; decimals: NativeInt; emit: NativeInt): NativeInt; forward;

procedure PXXWriteUIntD(pv: Pointer);
{ Print a non-negative integral double in decimal (writeUInt, double domain).

  Past 2^53 the divide-down loop below cannot work: consecutive integers are no
  longer distinct doubles there, so `v / p` recovers the value's BINARY
  granularity rather than its decimal digits — 1e25 printed
  10000000000000002147483648, where the tail is 2^31 and no part of the number.
  Above that threshold the value is an exact integer of the form mant * 2^exp2
  with exp2 >= 0, so PxxIntDDigits expands it exactly in base-10^9 integer limbs
  and every digit emitted is a real digit.
  bug-a-write-fixed-emits-false-digits-past-1e22 }
var v, p, two53: Double; d, i: Integer; ch: Char; nd: NativeInt;
begin
  v := PDouble(pv)^;
  two53 := 1;
  for i := 1 to 53 do two53 := two53 * 2;
  if v >= two53 then
  begin
    nd := PxxIntDDigits(pv, 1);
    Exit;
  end;
  p := 1;
  while p * 10 <= v do p := p * 10;
  while p >= 1 do
  begin
    d := Trunc(v / p);
    ch := Chr(48 + d);
    PXXPutC(ch);
    v := v - d * p;
    p := p / 10;
  end;
end;

procedure PXXWriteFloatNat(p: Pointer);
{ Natural decimal: [-]int.frac, trailing zeros trimmed, at least one
  fractional digit. Mirrors EmitWriteFloatNat (x86-64). }
var x, ip, m, dv, r, two52, scale15: Double; d, i: Integer; ch: Char;
begin
  two52 := 1;
  for i := 1 to 52 do two52 := two52 * 2;
  scale15 := 1;
  for i := 1 to 15 do scale15 := scale15 * 10;
  x := PDouble(p)^;
  if PByte(Int64(p) + 7)^ >= 128 then  { sign bit (handles -0.0 too) }
  begin
    PXXPutLit('-');
    x := -x;
  end;
  { ip := trunc(x): round-even, then correct down }
  if x >= two52 then
    r := x
  else
  begin
    r := x + two52;
    r := r - two52;
  end;
  if r > x then r := r - 1;
  ip := r;
  { m := round-even((x - ip) * 1e15); the product is < 2^52 }
  m := (x - ip) * scale15;
  r := m + two52;
  m := r - two52;
  if m = scale15 then  { frac rounded up to 1.0: carry }
  begin
    m := 0;
    ip := ip + 1;
  end;
  PXXWriteUIntD(@ip);
  PXXPutLit('.');
  dv := scale15 / 10;  { 10^14 }
  for i := 0 to 14 do
  begin
    d := Trunc(m / dv);
    m := m - d * dv;
    ch := Chr(48 + d);
    PXXPutC(ch);
    if (i < 14) and (m = 0) then Exit;
    dv := dv / 10;
  end;
end;

procedure PXXWriteFloatFixed(p: Pointer; decimals: NativeInt; width: NativeInt);
{ [-]intpart.frac with exactly 'decimals' fractional digits (0 -> rounded
  integer, no point), right-justified in `width` columns.

  Both halves are now EXACT. The integer part expands in base-10^9 limbs
  (PXXWriteUIntD -> PxxIntDDigits) and the fraction likewise (PxxFracDigits):
  a double is mant * 2^exp2 with both parts integral, so its decimal form is
  finite and every digit of it is a real digit of the value. Nothing is scaled
  through a Double any more, which is what used to bound the answer at ~16
  fraction digits and then pad with zeros — 1/3 at :0:30 printed
  0.333333333333333312 and twelve zeros where the value continues
  ...314829616256247 (bug-a-write-fixed-fraction-digits-past-16-are-invented,
  and bug-a-write-fixed-emits-false-digits-past-1e22 for the integer half).

  x86-64's EmitWriteFloatFixed is a shim onto this routine, and i386 / arm32 /
  aarch64 / riscv32 all call it, so there is ONE implementation and a program's
  text cannot depend on which backend built it. }
var x, ip, r, two52, ipc: Double; i: Int64; neg: Boolean; ndig, total: Int64;
begin
  { NON-FINITE first — see PXXWriteFloatSci. A fixed-decimals request cannot be
    honoured for a value with no digits, so the spelling wins over the field
    (bug-a-writeln-of-a-non-finite-double-hangs). }
  x := PDouble(p)^;
  if x <> x then
  begin
    PXXPutLit(' Nan');
    Exit;
  end;
  if x > 1.7976931348623157e308 then
  begin
    PXXPutLit(' Inf');
    Exit;
  end;
  if x < -1.7976931348623157e308 then
  begin
    PXXPutLit('-Inf');
    Exit;
  end;
  two52 := 1;
  i := 1;
  while i <= 52 do
  begin
    two52 := two52 * 2;
    i := i + 1;
  end;
  x := PDouble(p)^;
  neg := PByte(Int64(p) + 7)^ >= 128;
  if neg then x := -x;
  { ip := trunc(x), by round-even-then-correct-down }
  if x >= two52 then
    ip := x
  else
  begin
    r := x + two52;
    r := r - two52;
    if r > x then r := r - 1;
    ip := r;
  end;
  { Ask the fraction whether ROUNDING carries into the integer, before printing
    anything: a carry changes both the integer digits and the column count
    (9.96:0:1 -> 10.0). decimals <= 0 asks for zero fraction digits, which makes
    this exactly "round the integer half-away-from-zero". }
  if decimals > 0 then
  begin
    if PxxFracDigits(@x, decimals, 0) <> 0 then ip := ip + 1;
  end
  else
    if PxxFracDigits(@x, 0, 0) <> 0 then ip := ip + 1;
  { FIELD WIDTH, counted after that rounding. ip is a non-negative integral
    Double here, possibly past 2^63, so the digit count is taken exactly rather
    than through Int64. bug-a-aarch64-float-field-width-ignored }
  if width > 0 then
  begin
    if ip >= two52 * 2 then
      ndig := PxxIntDDigits(@ip, 0)      { exact, and it is what will be printed }
    else
    begin
      ndig := 1; ipc := ip;
      while ipc >= 10 do begin ipc := ipc / 10; ndig := ndig + 1; end;
    end;
    total := ndig;
    if neg then total := total + 1;
    if decimals > 0 then total := total + 1 + decimals;
    while total < width do
    begin
      PXXPutLit(' ');
      total := total + 1;
    end;
  end;
  if neg then PXXPutLit('-');
  PXXWriteUIntD(@ip);
  if decimals <= 0 then Exit;
  PXXPutLit('.');
  ndig := PxxFracDigits(@x, decimals, 1);
end;

{ ---- exact decimal expansion of a Double, string-free -------------------

  Every finite double IS a finite decimal, exactly: value = mant * 2^exp2 with
  mant a 53-bit integer, and 2^-k = 5^k * 10^-k, so the exact decimal form is
  the integer mant*5^k with the point pushed k places left (k = -exp2), or the
  plain integer mant*2^exp2 when exp2 >= 0. No approximation enters, so every
  digit produced is a real digit of the value.

  This is the same algorithm as `ExDecDigits`/`ExDecRound` in
  `lib/rtl/sysutils.pas` (and its `Py`-prefixed twin in
  `compiler/builtin/pylib.pas`), but it does NOT build a digit STRING: this
  layer is the allocator and has no IntToStr or AnsiString concat to lean on.
  Since the caller only ever wants 17 significant digits, and 17 digits max out
  at 99999999999999999 < 9.2e18, the answer fits an Int64 and the whole thing
  stays integer arithmetic. That also makes it usable from the write path
  without touching the heap.

  Replaces the repeated `x := x / 10` normalise loop that every float writer
  used to carry (four copies: the two native emitters, this one, and
  builtin.pas's Str). One rounding per iteration, ~100 of them for 1e100, put
  the error inside the 17 digits being printed — and for 1e200 it moved the
  EXPONENT, printing E+200 for a value just under it. FloatToExpStr's own
  comment already recorded that scaling the double first is a dead end and that
  "any real fix has to round the DIGITS from an integer representation".
  bug-a-writeln-float-exponent-form-not-correctly-rounded }
const
  PXX_SCI_LIMBS = 96;             { 9 digits each; the 767-digit worst case needs 86 }
  PXX_SCI_BASE  = 1000000000;     { 10^9 }
  PXX_SCI_P5_13 = 1220703125;     { 5^13  — largest 5^k with limb*5^k inside Int64 }
  PXX_SCI_P2_30 = 1073741824;     { 2^30 }
type
  TPxxSciBuf = array[0..PXX_SCI_LIMBS - 1] of Int64;

{ buf := buf * f, f small enough that limb*f + carry cannot leave Int64. }
procedure PxxSciMul(var buf: TPxxSciBuf; var n: Integer; f: Int64);
var i: Integer; t, carry: Int64;
begin
  { One division per limb, not two: a 64-bit div is ~30-90 cycles and this is
    the inner loop of the whole expansion (~10 passes over ~12 limbs for 1e100).
    q := t div BASE then t - q*BASE costs a multiply instead of a second div. }
  carry := 0;
  for i := 0 to n - 1 do
  begin
    t := buf[i] * f + carry;
    carry := t div PXX_SCI_BASE;
    buf[i] := t - carry * PXX_SCI_BASE;
  end;
  while (carry > 0) and (n < PXX_SCI_LIMBS) do
  begin
    t := carry div PXX_SCI_BASE;
    buf[n] := carry - t * PXX_SCI_BASE;
    carry := t;
    n := n + 1;
  end;
end;

{ Split a finite non-zero |value| into mant * 2^exp2, mant an integer. }
procedure PxxSciSplit(value: Double; var mant: Int64; var exp2: Integer);
var bits, frac: Int64; be: Integer;
begin
  bits := PInt64(@value)^;
  be := Integer((bits shr 52) and 2047);
  frac := bits and $000FFFFFFFFFFFFF;
  if be = 0 then
  begin
    mant := frac;                 { subnormal: no implicit leading 1 }
    exp2 := -1074;
  end
  else
  begin
    mant := frac or $0010000000000000;
    exp2 := be - 1075;
  end;
end;

{ The 17 leading significant digits of |value| as an integer, plus the decimal
  exponent of the FIRST digit (so value ~ d.dddd... * 10^decExp). Rounded
  half-to-EVEN on the exact remainder — the remainder here really is exact, so
  a tie is a genuine tie rather than an artifact of scaling. value must be
  finite and non-zero. }
procedure PxxSciDigits17(value: Double; var mant17: Int64; var decExp: Integer);
var
  buf: TPxxSciBuf;
  n, i, k, fracDigits, total, topLen, idx, dpos: Integer;
  mant, t, scale, rem, half: Int64;
  exp2: Integer;
  up, sawNonZero: Boolean;
begin
  PxxSciSplit(value, mant, exp2);
  for i := 0 to PXX_SCI_LIMBS - 1 do buf[i] := 0;
  buf[0] := mant mod PXX_SCI_BASE;
  buf[1] := mant div PXX_SCI_BASE;
  n := 2;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;
  fracDigits := 0;
  if exp2 >= 0 then
  begin
    k := exp2;
    while k >= 30 do begin PxxSciMul(buf, n, PXX_SCI_P2_30); k := k - 30; end;
    while k > 0 do begin PxxSciMul(buf, n, 2); k := k - 1; end;
  end
  else
  begin
    k := -exp2;
    fracDigits := k;
    while k >= 13 do begin PxxSciMul(buf, n, PXX_SCI_P5_13); k := k - 13; end;
    while k > 0 do begin PxxSciMul(buf, n, 5); k := k - 1; end;
  end;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;

  { total decimal digits: the top limb unpadded, the rest nine each }
  topLen := 1; t := buf[n - 1];
  while t >= 10 do begin t := t div 10; topLen := topLen + 1; end;
  total := topLen + (n - 1) * 9;
  decExp := total - 1 - fracDigits;

  { Take the leading 17 digits. dpos counts digits already consumed from the
    most significant end; digit i of the whole number is read out of its limb. }
  mant17 := 0;
  dpos := 0;
  while dpos < 17 do
  begin
    if dpos < total then
    begin
      idx := total - 1 - dpos;          { 0-based index from the LOW end }
      scale := 1;
      for k := 1 to (idx mod 9) do scale := scale * 10;
      mant17 := mant17 * 10 + ((buf[idx div 9] div scale) mod 10);
    end
    else
      mant17 := mant17 * 10;            { value has fewer digits than 17 }
    dpos := dpos + 1;
  end;

  { Round on digit 18 and the exact tail beyond it. }
  if total > 17 then
  begin
    idx := total - 1 - 17;
    scale := 1;
    for k := 1 to (idx mod 9) do scale := scale * 10;
    rem := (buf[idx div 9] div scale) mod 10;
    up := False;
    if rem > 5 then up := True
    else if rem = 5 then
    begin
      sawNonZero := False;
      for i := 0 to total - 19 do
      begin
        idx := i;                       { every digit BELOW the round digit }
        scale := 1;
        for k := 1 to (idx mod 9) do scale := scale * 10;
        if ((buf[idx div 9] div scale) mod 10) <> 0 then
        begin sawNonZero := True; break; end;
      end;
      if sawNonZero then up := True
      else up := (mant17 mod 2) = 1;    { exact tie -> half to EVEN }
    end;
    if up then mant17 := mant17 + 1;
  end;

  { A carry out of the leading digit (99999... -> 100000...) drops one digit
    and moves the exponent. }
  half := 1;
  for k := 1 to 17 do half := half * 10;    { 10^17 }
  if mant17 >= half then
  begin
    mant17 := mant17 div 10;
    decExp := decExp + 1;
  end;
end;

function PxxIntDDigits(pv: Pointer; emit: NativeInt): NativeInt;
{ The EXACT decimal digits of a non-negative integral Double at or above 2^53:
  their count, and — when emit <> 0 — the digits themselves, most significant
  first. Same base-10^9 limb expansion as PxxSciDigits17, minus the rounding:
  nothing is dropped, so the answer is the whole number.

  Only the exp2 >= 0 half of the expansion is needed. A double is
  mant * 2^exp2 with mant 53 bits, so any value at or above 2^53 has exp2 >= 1
  — it is a plain integer times a power of two, and multiplying the limbs by
  two is all the conversion there is. Below 2^53 a caller must use the
  divide-down loop instead (this routine would be correct but pays a multiply
  per bit of a negative exp2 for a fraction that is all zeros).

  The count is what the field-width computation needs, and it cannot come from
  `while ipc >= 10 do ipc := ipc / 10` either: those divisions are inexact and
  can land the count one column off. }
var
  buf: TPxxSciBuf;
  n, i, k, topLen, idx, total, dpos, d: Integer;
  mant, t, scale: Int64;
  exp2: Integer;
  ch: Char;
begin
  PxxSciSplit(PDouble(pv)^, mant, exp2);
  for i := 0 to PXX_SCI_LIMBS - 1 do buf[i] := 0;
  buf[0] := mant mod PXX_SCI_BASE;
  buf[1] := mant div PXX_SCI_BASE;
  n := 2;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;
  k := exp2;
  while k >= 30 do begin PxxSciMul(buf, n, PXX_SCI_P2_30); k := k - 30; end;
  while k > 0 do begin PxxSciMul(buf, n, 2); k := k - 1; end;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;
  topLen := 1; t := buf[n - 1];
  while t >= 10 do begin t := t div 10; topLen := topLen + 1; end;
  total := topLen + (n - 1) * 9;
  if emit <> 0 then
  begin
    dpos := 0;
    while dpos < total do
    begin
      idx := total - 1 - dpos;            { 0-based index from the LOW end }
      scale := 1;
      for k := 1 to (idx mod 9) do scale := scale * 10;
      d := Integer((buf[idx div 9] div scale) mod 10);
      ch := Chr(48 + d);
      PXXPutC(ch);
      dpos := dpos + 1;
    end;
  end;
  PxxIntDDigits := total;
end;

function PxxFracDigits(pv: Pointer; decimals: NativeInt; emit: NativeInt): NativeInt;
{ The EXACT fraction digits of a finite non-negative Double, `decimals` of them,
  rounded HALF-AWAY-FROM-ZERO at the cut. Returns 1 when that rounding carried
  into the INTEGER part (9.96 at :0:1 -> 10.0), else 0. With emit <> 0 the
  digits are written; with emit = 0 nothing is written and only the carry is
  computed, which is what lets the caller fix up the integer part and the field
  width before printing anything.

  A double is mant * 2^exp2 exactly, and 2^-k = 5^k * 10^-k, so for exp2 < 0 the
  value is the INTEGER mant*5^k with the point pushed k places left — a finite
  decimal, every digit of it real. exp2 >= 0 means the value is an integer and
  the fraction is genuinely all zeros.

  This replaces `(x - ip) * 10^d` scaling, which could only ever be right for
  about 16 digits: 1/3 at :0:30 printed ...333333312 where the double's exact
  tail is ...333333314829616256247, and 0.1 at :0:25 printed twenty-four zeros
  where the value has 55511151... The old routine called that padding "past what
  a double knows", which was the false premise — the expansion below is what it
  knows.
  bug-a-write-fixed-fraction-digits-past-16-are-invented }
const
  PXX_FRAC_MAX = 1080;      { a subnormal's fraction is 1074 digits; nothing is longer }
var
  buf: TPxxSciBuf;
  dig: array[0..PXX_FRAC_MAX] of Byte;
  n, i, k, topLen, idx, total, keep, j, d: Integer;
  mant, t, scale: Int64;
  exp2: Integer;
  roundUp: Boolean;
  ch: Char;
begin
  PxxFracDigits := 0;
  PxxSciSplit(PDouble(pv)^, mant, exp2);
  if (exp2 >= 0) or (mant = 0) then
  begin
    { an integral (or zero) value: the fraction is all zeros, exactly }
    if emit <> 0 then
      for i := 1 to decimals do PXXPutLit('0');
    Exit;
  end;
  k := -exp2;                        { value = mant / 2^k = mant*5^k / 10^k }
  for i := 0 to PXX_SCI_LIMBS - 1 do buf[i] := 0;
  buf[0] := mant mod PXX_SCI_BASE;
  buf[1] := mant div PXX_SCI_BASE;
  n := 2;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;
  i := k;
  while i >= 13 do begin PxxSciMul(buf, n, PXX_SCI_P5_13); i := i - 13; end;
  while i > 0 do begin PxxSciMul(buf, n, 5); i := i - 1; end;
  while (n > 1) and (buf[n - 1] = 0) do n := n - 1;
  topLen := 1; t := buf[n - 1];
  while t >= 10 do begin t := t div 10; topLen := topLen + 1; end;
  total := topLen + (n - 1) * 9;     { digits of mant*5^k; the low k are the fraction }

  { fraction digit j (1-based, just right of the point) is the digit at 0-based
    index k-j from the LOW end; j > k has none, and j > total means the value's
    leading fraction digits are zeros. }
  keep := decimals;
  if keep > k then keep := k;
  if keep > PXX_FRAC_MAX then keep := PXX_FRAC_MAX;
  for j := 1 to keep do
  begin
    idx := k - j;
    if idx >= total then d := 0
    else
    begin
      scale := 1;
      for i := 1 to (idx mod 9) do scale := scale * 10;
      d := Integer((buf[idx div 9] div scale) mod 10);
    end;
    dig[j] := Byte(d);
  end;

  { half-away-from-zero: the first DROPPED digit decides. >= 5 means the dropped
    tail is >= one half of the last kept place, and an exact 0.5 tie rounds away
    from zero — so the single digit answers both cases. }
  roundUp := False;
  j := keep + 1;
  if (j <= k) and (decimals >= keep) then
  begin
    idx := k - j;
    if idx < total then
    begin
      scale := 1;
      for i := 1 to (idx mod 9) do scale := scale * 10;
      if Integer((buf[idx div 9] div scale) mod 10) >= 5 then roundUp := True;
    end;
  end;
  if roundUp then
  begin
    j := keep;
    while j >= 1 do
    begin
      if dig[j] < 9 then begin dig[j] := dig[j] + 1; Break; end;
      dig[j] := 0;
      j := j - 1;
    end;
    if j = 0 then PxxFracDigits := 1;     { carried out of the fraction }
  end;

  if emit <> 0 then
  begin
    for j := 1 to keep do
    begin
      ch := Chr(48 + dig[j]);
      PXXPutC(ch);
    end;
    for j := keep + 1 to decimals do PXXPutLit('0');   { the value really does end }
  end;
end;

procedure PXXWriteFloatSci(p: Pointer; fracdigits: NativeInt; expdigits: NativeInt);
{ Pascal scientific notation <' '|'-'>d.<frac digits>E<'+'|'-'><exp digits>.

  `fracdigits` = digits after the point (16 -> FPC's 17-significant-digit Double
  form); `expdigits` = 3 for Double, 2 for Single, matching FPC.

  Both were HARDCODED at 16/3 until 2026-08-19, which made every "format this
  differently" request unrepresentable and was one bug with two faces:
  `write(d:W)` could not narrow the mantissa to the field, and a Single could not
  ask for its own 10-significant-digit, 2-digit-exponent form. The sibling
  PXXWriteFloatFixed already took (decimals, width); this one took neither, and
  that asymmetry WAS the defect
  ([[compat-pascal-writeln-of-a-single-uses-double-width]],
  [[bug-b-write-of-a-real-ignores-the-field-width-without-decimals]]).

  The mantissa is extracted MSD-first into a 17-digit integer so each step only
  truncates a value in [0,10) — preserves ~17 accurate digits, unlike one
  (x*1e16) multiply which overflows the 53-bit mantissa. One guard digit rounds
  half-up. Includes the leading-space positive sign. }
var x: Double; e, d, k, keep, drop: Integer; m, divisor, rem, limit: Int64; ch: Char;
begin
  { Clamp before use. FPC's own minimum is ONE fractional digit and it overflows
    the field rather than dropping below that (write(d:8) prints ' 3.3E-001',
    nine characters into a field of eight), so a narrow width widens the output
    instead of truncating the number. }
  if fracdigits < 1 then fracdigits := 1;
  if fracdigits > 16 then fracdigits := 16;
  if expdigits < 2 then expdigits := 2;
  if expdigits > 3 then expdigits := 3;
  x := PDouble(p)^;
  { NON-FINITE first — the normalise loops below never terminate on one:
    `Inf / 10` is still Inf, and a NaN compares false against both bounds so it
    escapes the loops only to format garbage. This is the portable twin of
    EmitWriteFloatSci (x86-64), which had the same hang and the same fix; every
    target that does NOT have a native emitter reaches this one, so i386 kept
    hanging after x86-64 was fixed.

    Checked before the sign write so NaN prints unsigned, as FPC does — a
    0.0/0.0 NaN carries a set sign bit and would otherwise render '-Nan'.
    Spelling matches sysutils' FloatToStr and the native emitter
    (bug-a-writeln-of-a-non-finite-double-hangs). }
  if x <> x then
  begin
    PXXPutLit(' Nan');
    Exit;
  end;
  if x > 1.7976931348623157e308 then
  begin
    PXXPutLit(' Inf');
    Exit;
  end;
  if x < -1.7976931348623157e308 then
  begin
    PXXPutLit('-Inf');
    Exit;
  end;
  if PByte(Int64(p) + 7)^ >= 128 then
  begin
    PXXPutLit('-');
    x := -x;
  end
  else
    PXXPutLit(' ');
  if x = 0 then
  begin
    PXXPutLit('0.');
    for k := 1 to fracdigits do PXXPutLit('0');
    PXXPutLit('E+');
    for k := 1 to expdigits do PXXPutLit('0');
    Exit;
  end;
  { EXACT digits — see PxxSciDigits17. The normalise-by-repeated-division loop
    that used to live here was wrong from the 16th digit (one rounding per
    iteration, ~100 of them for 1e100) and for 1e200 produced the wrong
    EXPONENT. }
  PxxSciDigits17(x, m, e);
  { Round the 17-digit mantissa to the requested significant-digit count. Done
    on the INTEGER rather than by scaling x, for the same reason the extraction
    is MSD-first: a second float rounding would lose the digits this routine
    exists to preserve. }
  keep := fracdigits + 1;
  drop := 17 - keep;
  if drop > 0 then
  begin
    divisor := 1;
    for d := 1 to drop do divisor := divisor * 10;
    rem := m mod divisor;
    m := m div divisor;
    if rem >= (divisor div 2) then m := m + 1;
    { Half-up can carry out of the kept width (9.99 -> 10.0), which is one digit
      too many AND one exponent too low; both must move together or the value
      changes by a factor of ten. }
    limit := 1;
    for d := 1 to keep do limit := limit * 10;
    if m >= limit then
    begin
      m := m div 10;
      e := e + 1;
    end;
  end;
  for k := keep - 1 downto 0 do
  begin
    divisor := 1;
    for d := 1 to k do divisor := divisor * 10;
    ch := Chr(48 + ((m div divisor) mod 10));
    PXXPutC(ch);
    if k = keep - 1 then PXXPutLit('.');
  end;
  PXXPutLit('E');
  if e < 0 then
  begin
    PXXPutLit('-');
    e := -e;
  end
  else
    PXXPutLit('+');
  divisor := 1;
  for d := 1 to expdigits - 1 do divisor := divisor * 10;
  while divisor > 0 do
  begin
    ch := Chr(48 + ((e div divisor) mod 10));
    PXXPutC(ch);
    divisor := divisor div 10;
  end;
end;

procedure PXXWriteVariant(v: Pointer);
{ Tag-dispatched write of a 16-byte variant slot; the runtime twin of
  x86-64's inline EmitWriteVariant: bool as True/False, int/int64 as a signed
  integer, double natural, char raw, string payload bytes.

  The two arms that were once x86-64's alone now match it, since
  bug-a-a-null-variant-renders-as-none-in-pascal settled the question there:
  an OBJECT slot prints `<object>` in either language (a blank is worse than a
  visible placeholder), and an EMPTY slot prints nothing here -- FPC's answer
  -- and `None` through PXXWriteVariantPy, which the backends call instead
  when the main program is Nil Python (the runtime cannot see PyProgramMode;
  the caller makes the split, as with PXXVarBinOpPas). Until then every other
  target printed both as nothing, so a tuple passed to a Pascal `const v:
  Variant` parameter and written from there vanished on the ESP chips:
  bug-n-an-object-or-none-variant-writes-as-nothing-off-x86-64. }
var tag, iv, len, i, s: Int64; ch: Char;
begin
  tag := PMachineWord(v)^;
  if tag = 4 then                              { VT_BOOL }
  begin
    { Not as an integer. `writeln(v)` with v a Boolean Variant printed True and
      False on x86-64 and 1 and 0 on i386, arm32 and aarch64 — same source,
      same program, output that depends on the target, and the 1/0 form is not
      what FPC prints either. The Python spelling is the same word, so one arm
      serves both frontends.
      bug-a-a-boolean-variant-writes-as-1-or-0-off-x86-64 }
    iv := PMachineWord(Int64(v) + 8)^;
    if iv <> 0 then PXXPutLit('True') else PXXPutLit('False');
  end
  else if (tag = 1) or (tag = 2) then          { VT_INT / VT_INT64 }
  begin
    { PInt64, NOT PMachineWord. The payload of BOTH integer tags is a full Int64 (see
      defs.inc: VT_INT is "payload = sign-extended Int64"), and PMachineWord is a
      MACHINE word — four bytes on i386 and arm32. Reading it as PMachineWord threw
      away the high half of every integer variant on those two targets, so
      `v := 3000000000; v := v * 2` wrote 1705032704 and `v(1) shl 40` wrote 0,
      while x86-64 and aarch64 — where a machine word happens to BE eight bytes
      — printed both correctly. Silent, target-dependent, and invisible until a
      variant carried a value that did not fit 32 bits. The other three PMachineWord
      reads in this routine are right as they are: a tag, a Boolean's 0/1, and a
      string HANDLE really are machine words.
      bug-a-variant-shr-is-arithmetic-where-static-shr-is-logical }
    iv := PInt64(Int64(v) + 8)^;
    PXXWriteDecW(iv, 0, 0);
  end
  else if tag = 16 then                        { VT_NULL prints as '' (converts quietly, owner 2026-12-10) }
    begin end
  else if tag = 15 then                        { VT_QWORD: the payload, unsigned }
    PXXWriteDecW(PInt64(Int64(v) + 8)^, 1, 0)
  else if tag = 3 then  { VT_DOUBLE }
    PXXWriteFloatNat(Pointer(Int64(v) + 8))
  else if tag = 5 then  { VT_CHAR }
  begin
    ch := Chr(PByte(Int64(v) + 8)^);
    PXXPutC(ch);
  end
  else if tag = 7 then  { VT_OBJECT -- x86-64's EmitWriteVariant spells it the same }
    PXXPutLit('<object>')
  else if (tag = 6) or ((tag >= 8192) and (tag <= 8199)) then
  { VT_STRING, or any tag in the promotable-int block: a promo too large for
    the inline tier rides in a variant as a managed AnsiString of its exact
    decimal, so it PRINTS through the same path. An inline-tier promo is stored
    as an ordinary VT_INT64 and never reaches here. }
  begin
    s := PMachineWord(Int64(v) + 8)^;
    if s <> 0 then
    begin
      len := PMachineWord(s - 8)^;
      i := 0;
      while i < len do
      begin
        ch := Chr(PByte(s + i)^);
        PXXPutC(ch);
        i := i + 1;
      end;
    end;
  end;
end;

{ PXXWriteVariant with Python's spelling of an EMPTY slot, `None`; the
  backends call this one when the main program is Nil Python (x86-64 makes the
  same split inline on PyProgramMode). }
procedure PXXWriteVariantPy(v: Pointer);
begin
  if PMachineWord(v)^ = 0 then PXXPutLit('None')
  else PXXWriteVariant(v);
end;
{$endif}

end.
