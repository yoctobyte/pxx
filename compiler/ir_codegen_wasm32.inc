{ SPDX-License-Identifier: MPL-2.0 }
{ ir_codegen_wasm32.inc — the wasm32 backend. Phase 2: straight-line codegen.

  IREmitMachineCode dispatches here when TargetArch = TARGET_WASM32. It is
  called ONCE PER BODY with CurProc in scope (ir_codegen.inc:10053), which is
  the fact the whole design rests on: **one call = one wasm function.** The
  register backends append to a flat Code[] and fix up label positions; there is
  no such thing here, so this file builds into the module model in wasmenc.inc
  instead and every body becomes its own (func ...).

  Design notes live in devdocs/dev/wasm/phase2-shadow-stack.md. The two that
  shape this file:

  * TWO STACKS. Expression temporaries live on wasm's own operand stack — free,
    typed, validated — and the register backends' push/pop dance around a binop
    is DELETED, not translated. The shadow stack in linear memory holds named
    slots only: locals, params, Result. A value moves to a slot the moment it
    must survive a branch, a call's exception check, or an `&`.
  * NATIVE i64/f64. wasm32 has 4-byte pointers AND single-opcode 64-bit
    arithmetic, a combination none of the six register targets has. Do not port
    riscv32's lo:hi pair model or its soft-float call-outs.

  Frame layout. Pascal allocates locals downward and records Syms[i].Offset as
  NEGATIVE (symtab.inc:4115, `Offset := -FrameSize`), the [rbp-N] shape. $fp
  here points at the BOTTOM of the frame, so a slot at Pascal offset -N sits at
  $fp + (FrameSize - N). That conversion happens in WasmSlotAddr and nowhere
  else. Globals are not on the frame at all; the memory map is documented at
  WASM_BSS_BASE below. }

{ ===== incremental bringup =====

  Phase 2 cannot compile "a small program" in isolation: even a trivial one
  pulls compiler/builtin/builtinheap.pas, whose bodies use IR_STORE_MEM, calls
  and control flow long before anything the user wrote does. Measured on the
  backend's first ever run — it stopped at IR op 21 in builtinheap, not in the
  test program. So "handle the ops my test needs" is not a reachable milestone;
  the reachable one is "handle the ops the builtins need", which is most of
  Phases 2-4 at once.

  Rather than block all verification behind that, a body the backend cannot yet
  lower is emitted as a single `unreachable` and RECORDED. The module still
  builds, the bodies that ARE lowered can be called and diffed against the
  native build, and an unlowered body fails loudly at run time instead of
  quietly computing something.

  This is scaffolding, and it is safe only because it reports itself: the
  summary below prints unconditionally, so a module with holes can never be
  mistaken for a complete one. It comes out when the op coverage is complete —
  at which point the counter reads zero and the mechanism is inert. }

var
  WasmModuleStarted : Boolean = False;
  WasmBodyBroken    : Boolean = False;  { current body hit an unlowered op }
  WasmBrokenReason  : AnsiString = '';
  WasmBrokenCount   : Integer = 0;
  WasmEntryBroken   : Boolean = False;  { ...one of them runs at program start }
  WasmLoweredCount  : Integer = 0;
  WasmBrokenNames   : AnsiString = '';
  WasmBrokenUnlisted: Integer = 0;   { broken bodies past the listing cap }
  { The argument being walked binds a `const` BY-REFERENCE parameter (Move's
    untyped source, say): an address, so InLValueWrite is set for it, but no
    write -- WasmEmitIndex reads it to hand `s[i]`'s address without the
    copy-on-write clone. Saved and restored with InLValueWrite at both
    argument loops. }
  WasmConstRefArg   : Boolean = False;
{ Every DISTINCT reason the body being lowered has refused for, LF-separated
  with a leading LF so a membership test is a substring test. `WasmBrokenReason`
  is the first of them and stays, because it is the one a body is named by.

  A body is not a unit of coverage -- a whole program's `main` is one body --
  so one reason per body made `N of M bodies lowered` read as a gap census when
  it is a body census. Now the gaps are counted too. }
  WasmBodyReasons   : AnsiString = '';
  WasmBodyReasonCnt : Integer = 0;
  WasmGapCount      : Integer = 0;   { distinct (body, reason) pairs, module-wide }
  WasmBodyReasonsOver: Integer = 0;  { reasons past the per-body cap }
  WasmStubCount     : Integer = 0;   { declaration-only stubs — NOT a coverage gap }
  WasmStubNames     : AnsiString = '';
  WasmGSp           : Integer = -1;   { the $sp global's index }
  WasmCurSlot       : Integer = -1;   { function slot being emitted }
  WasmCurFrame      : Integer = 0;    { this body's frame size, bytes }
  WasmLocalFp       : Integer = 0;    { local index of $fp }
  WasmLocalPc       : Integer = -1;   { local index of $pc, -1 if no dispatch }
  WasmBlockCount    : Integer = 0;    { basic blocks in the current body }
  WasmBodySerial    : Integer = 0;    { stamps WasmLabelStamp, see below }
  WasmHasTerminate  : Boolean = False;{ body contains an early Exit }
  WasmNeedDispatch  : Boolean = False;{ ... so the dispatch must exist }
  WasmCurBlk        : Integer = 0;    { basic block being emitted, for the
                                        post-call exception check, which is
                                        needed in VALUE position where the
                                        emitters take no block argument }
  WasmGExcPend      : Integer = -1;   { the $exc_pending global, allocated on
                                        first use so a program without a raise
                                        emits a module without it }
  WasmExcSites      : Integer = 0;    { IR_EXC_ENTER sites in this body }
  { The PROC CLEANUP FRAME: a handler frame this body pushes for itself, whose
    pad releases the managed locals and re-raises. It is what runs when an
    exception unwinds THROUGH this frame rather than being caught in it --
    neither the epilogue nor the eventual handler's frame releases them, so
    without it every managed local a raising call sees is leaked, silently.
    -1 in both when this body does not need one, which is most of them.
    bug-a-managed-locals-leak-on-an-unwind-on-wasm32-and-xtensa }
  WasmCleanupSlot   : Integer = -1;   { its exception-frame slot, or -1 }
  WasmCleanupBlk    : Integer = -1;   { its basic block number, or -1 }
  WasmExcHasHandler : Boolean = False;{ ... any at all }
  WasmExcTopLocal   : Integer = -1;   { scratch i32 holding the chain head }
{ ONE reusable spill local per value type per body, not one per call site. A
  call result's life here is three instructions — set, check, get — and the
  check cannot itself contain a call, so nested calls cannot overlap. Per-site
  locals would add one to the locals vector for every call in the program. }
  WasmCRLocal       : array[0..3] of Integer;
  WasmStrDepth      : Integer = 0;    { string-expression nesting depth }
  WasmStrLocN       : Integer = -1;   { scratch: the handle being published }
  WasmStrLocS       : Integer = -1;   { scratch: the slot's address }
  WasmStrLocO       : Integer = -1;   { scratch: the handle being replaced }
  WasmStrLocZ       : Integer = -1;   { scratch: a materialised source value }
  { The `in` operand, held while every member is tested against it. Two, because
    the comparison happens at the value's own width and a body may contain both
    an i32 and an i64 `in`. Reused across every `in` in a body for the same
    reason the string scratch slots are: the value is fully materialised before
    the first test, and no `in` can be nested inside another one's operand. }
  WasmSetInLoc      : Integer = -1;
  WasmVarLocA       : Integer = -1;   { i32 -- a variant slot address, per body }
  WasmVarLocS       : Integer = -1;   { i32 -- the SOURCE slot of a variant-to-variant copy }
  WasmVarLocP       : Integer = -1;   { i64 -- the 8 payload bytes of a boxing store }
  WasmSetLocL       : Integer = -1;   { i32 -- a set binop/compare's LEFT mask address }
  WasmSetLocR       : Integer = -1;   { i32 -- its RIGHT mask address }
  WasmSetLocD       : Integer = -1;   { i64 -- bits where two masks DIFFER }
  WasmSetLocV       : Integer = -1;   { i64 -- bits violating the subset direction }
  WasmSetLocE       : Integer = -1;   { i32 -- `x in s`: the in-range flag }
  WasmSetInLoc64    : Integer = -1;
  WasmCurNRes       : Integer = 0;    { this body's result count (0 or 1) }
  WasmCurResVt      : Byte = 0;       { ... and its wasm type when 1 }

{ Pascal proc index -> the wasm function slot it was given, or -1. A call may
  name a proc whose body has not been emitted yet, so the slot is reserved on
  first mention and filled in when the body arrives. Any slot still unfilled
  when the module is written gets an `unreachable` body and is REPORTED — a
  declared wasm function with no body is not a module. }
  WasmProcSlot      : array[0..MAX_PROCS-1] of Integer;

{ Label id -> the basic block it starts, stamped with the body that defined it.
  The stamp is not defensive clutter: these arrays outlive a body, Pascal has no
  cross-procedure goto, so a jump whose target was not defined by THIS body can
  only be a compiler bug — and without the stamp it would silently read another
  function's block number and branch to whatever is there. A jump to the wrong
  code is the exact failure this backend's structure otherwise makes
  impossible, so it is worth two arrays to keep it that way. }
  WasmLabelBlock    : array[0..MAX_IR-1] of Integer;
  WasmLabelStamp    : array[0..MAX_IR-1] of Integer;

{ IR_EXC_ENTER node -> which handler frame in this body's shadow frame it owns.
  One frame per SITE rather than per dynamic entry, which is correct for the
  same reason a Pascal local is: a site cannot be active twice in one
  invocation without being lexically nested inside itself, and recursion gets a
  new $fp. }
  WasmExcSlot       : array[0..MAX_IR-1] of Integer;

{ Locals for string EXPRESSIONS, pooled by nesting DEPTH rather than per site.
  A fresh local per site is what makes nesting safe, and it is also what ran a
  body out of them: the encoder allows 288 params+locals per body and a
  program with two dozen string operators in `main` wants eight apiece, which
  is `wasm: too many params+locals` — a loud failure, but a needless one.

  Depth is the real bound. An operand's three parts are live only from the
  moment it is split until the RTL call a few instructions later, and anything
  nested inside that operand has already finished by then, so SIBLINGS can
  share slots and only LEVELS need distinct ones. Lazily allocated, so a body
  that never nests pays for one level. }
  WasmStrPool       : array[0..15, 0..7] of Integer;
  { THE VARIADIC-AREA SCRATCH LOCALS, one per nesting depth, and the depth is
    real rather than defensive: a variadic argument may itself be a variadic
    call (`printf("%d", snprintf(...))` places one inside the other's SECOND
    pass), and a single shared local would have the inner call overwrite the
    outer's area pointer between the outer's push and its pop. A named-argument
    position does NOT nest -- that inner call completes before the outer pushes
    anything -- so the depth only counts the tail. }
  WasmVaPool        : array[0..7] of Integer;
  WasmVaDepth       : Integer;
  { DATA-REF SENTINEL -> the Data[] offset of the cell that will hold its
    address; see WasmLateDataCellFor. Module-lifetime, not per body.

    KEYED ON THE SENTINEL and not on a record id, which is what lets one table
    serve every family emit.inc's ResolveDataRefSentinel knows: record
    descriptors, metaclass values, TypeInfo headers, enum RTTI blobs, NilPy
    signature records and defaults slots, and the two whole-module tables. It
    held record ids until 2026-09-04, when IR_CONST_DATA arrived and needed
    five more families -- five parallel tables, or one key that already
    distinguishes them. The sentinel IS that key: the register backends use the
    same value as a relocation immediate. }
  WasmLateDataSent  : array[0..511] of Integer;
  WasmLateDataCell  : array[0..511] of Integer;
  WasmLateDataCount : Integer;

{ The current body's refusals as report lines: the first on the body's own
  line, any further ones indented under it. One reason per line rather than a
  joined string, because these get grepped -- a `grep <op>` over the report
  must find a shadowed gap, which is the whole point of keeping more than one. }
function WasmBodyReasonList: AnsiString;
var i: Integer; r: AnsiString;
begin
  { Result, not the bare own name. The accumulate below READS this function's own
    name, which pxx resolves to the result and FPC resolves to a recursive call --
    so under the seed compiler this line is unbounded recursion, surviving only
    because the path runs when a wasm body is already broken. Same repair as
    EmitObjTargetList (defs.inc) and TargetDisplayName beside it. }
  Result := WasmBrokenReason + Chr(10);
  if WasmBodyReasonCnt <= 1 then Exit;
  r := '';
  i := 2;   { skip the leading LF }
  while i <= Length(WasmBodyReasons) do
  begin
    if WasmBodyReasons[i] = Chr(10) then
    begin
      if (r <> '') and (r <> WasmBrokenReason) then
        Result := Result + '        and also — ' + r + Chr(10);
      r := '';
    end
    else
      r := r + WasmBodyReasons[i];
    Inc(i);
  end;
end;

{ Mark the body being emitted as not-yet-lowerable. Deliberately NOT Error:
  Error aborts the compile, and one unimplemented op in a builtin would then
  block every test of every op that IS implemented. }
procedure WasmUnsupported(const why: AnsiString);
begin
  { Every distinct reason is kept, not just the first -- but READ THE CAVEAT
    THE REPORT PRINTS: this collects the refusals that are REACHED, and the
    latch below short-circuits most of the walk, so a second reason arrives
    only down a path that does not guard on it. Measured 2026-09-03 over 300
    sources: 14 had a broken body at all, and 5 OF THOSE 14 had a body with a
    second distinct gap. So the list is a real improvement on the ceiling and
    NOT a complete gap census; it cannot be one without letting the walk
    continue past a refusal, which is a codegen-robustness change and is not
    this.

    THE DENOMINATOR IS PROGRAMS WITH A GAP, NOT PROGRAMS THAT COMPILED. The
    first version of this comment said "91 of 300 reached the report, 86 of
    them recorded one reason", which was measured with a probe that printed
    UNCONDITIONALLY -- so 77 of that 91 had nothing broken and could not have
    recorded a second reason. 5-in-91 reads as a rarity and 5-in-14 does not.
    The zero was vacuous for most of the population it was counted over. }
  if WasmBodyReasonCnt < 8 then
  begin
    if Pos(Chr(10) + why + Chr(10), WasmBodyReasons) = 0 then
    begin
      if WasmBodyReasons = '' then WasmBodyReasons := Chr(10);
      WasmBodyReasons := WasmBodyReasons + why + Chr(10);
      Inc(WasmBodyReasonCnt);
      Inc(WasmGapCount);
    end;
  end
  else
    Inc(WasmBodyReasonsOver);
  if WasmBodyBroken then Exit;     { keep the FIRST reason as the body's name }
  WasmBodyBroken := True;
  WasmBrokenReason := why;
end;

{ ===== the type model =====

  A Pascal type has TWO wasm-facing widths and they are not the same number:

    * its VALUE type — what a signature, a local and the operand stack see.
      wasm has exactly four (i32, i64, f32, f64), so a Byte, a Char and a
      Pointer all arrive as i32.
    * its MEMORY width — how many bytes its frame slot actually occupies.
      symtab packs a frame by TypeSlotSize with no padding to a machine word
      (symtab.inc:4113, `FrameSize := AlignTo(FrameSize + sz, align)`), so a
      Boolean local is ONE byte and another local starts immediately after it.

  Conflating them is not a missing feature, it is a live wrong-value bug in
  both directions: an i32.store into a 1-byte slot writes four bytes and
  destroys the neighbour, and an i32.load out of it reads three bytes of the
  neighbour into the high bits. So the width is carried all the way to the
  opcode — i32.store8 for a Boolean, i32.load16_s for a SmallInt — and the sign
  of a narrow load comes from TypeSigned, because zero- and sign-extension are
  different instructions in wasm rather than a property of the register.

  The DEFAULT IS REFUSE, not i32. A type this function does not recognise
  becoming i32 by falling off the end of an if-chain is exactly the
  silent-wrong-value class this target exists to convert into a hard failure
  (CHARTER.md), so an unclassified type returns False and the body is recorded
  as unlowered instead of being guessed at. }

{ A type kind by NAME. `type 4` is a number the reader has to go look up, and
  a refusal message is read precisely when nobody has the enum in front of
  them. Unknown ordinals still print as a number, which is the honest answer
  for one this list has not been taught. }
function WasmTypeKindName(tk: TTypeKind): AnsiString;
begin
  case tk of
    tyUnknown: WasmTypeKindName := 'tyUnknown';
    tyInteger: WasmTypeKindName := 'Integer';
    tyBoolean: WasmTypeKindName := 'Boolean';
    tyChar:    WasmTypeKindName := 'Char';
    tyString:  WasmTypeKindName := 'String (frozen, inline length prefix)';
    tyRecord:  WasmTypeKindName := 'record';
    tyClass:   WasmTypeKindName := 'class';
    tyPointer: WasmTypeKindName := 'Pointer';
    tySingle:  WasmTypeKindName := 'Single';
    tyDouble:  WasmTypeKindName := 'Double';
    tyVariant: WasmTypeKindName := 'Variant';
    tyAnsiString: WasmTypeKindName := 'AnsiString';
    tyInt8:    WasmTypeKindName := 'ShortInt';
    tyUInt8:   WasmTypeKindName := 'Byte';
    tyInt16:   WasmTypeKindName := 'SmallInt';
    tyUInt16:  WasmTypeKindName := 'Word';
    tyInt32:   WasmTypeKindName := 'LongInt';
    tyUInt32:  WasmTypeKindName := 'LongWord';
    tyInt64:   WasmTypeKindName := 'Int64';
    tyCurrency: WasmTypeKindName := 'Currency';
    tyUInt64:  WasmTypeKindName := 'QWord';
    tyNativeInt:  WasmTypeKindName := 'NativeInt';
    tyNativeUInt: WasmTypeKindName := 'NativeUInt';
    tyExtended: WasmTypeKindName := 'Extended';
    tySet:     WasmTypeKindName := 'set';
    tyAuto:    WasmTypeKindName := 'an inferred type';
    { The two kinds tyString was split into. A message that says `type kind 26`
      sends the reader to the enum; one that says ShortString sends them to the
      code. Both are frozen — the distinction is the width of the length
      prefix, which is why the store path treats them alike. }
    tyShortString: WasmTypeKindName := 'ShortString (frozen)';
    tyFixedString: WasmTypeKindName := 'string[N] (frozen)';
  else
    WasmTypeKindName := 'type kind ' + WasmIntStr(Ord(tk));
  end;
end;

{ An operator's SPELLING, for a message. The refusal used to read
  `binary operator 70`, which is a token ordinal — the same thing
  WasmTypeKindName was written to stop doing for types, and for the same
  reason: an ordinal is read precisely when nobody has the enum in front of
  them. Only the operators this backend can emit are listed; anything else is
  already a compiler bug and its number is the useful thing to see. }
function WasmBinopName(op: TTokenKind): AnsiString;
begin
  case op of
    tkPlus:  WasmBinopName := '+';
    tkMinus: WasmBinopName := '-';
    tkStar:  WasmBinopName := '*';
    tkDiv:   WasmBinopName := 'div';
    tkMod:   WasmBinopName := 'mod';
    tkAnd:   WasmBinopName := 'and';
    tkOr:    WasmBinopName := 'or';
    tkXor:   WasmBinopName := 'xor';
    tkShl:   WasmBinopName := 'shl';
    tkShr:   WasmBinopName := 'shr';
    tkEq:    WasmBinopName := '=';
    tkNeq:   WasmBinopName := '<>';
    tkLt:    WasmBinopName := '<';
    tkGt:    WasmBinopName := '>';
    tkLe:    WasmBinopName := '<=';
    tkGe:    WasmBinopName := '>=';
  else
    WasmBinopName := 'operator ' + WasmIntStr(Ord(op));
  end;
end;

{ A symbol for a message. Compiler temporaries have no name, and 'assignment
  to ' followed by nothing is a message that has lost the only thing it was
  carrying — met exactly once, in the refusal that named the variant engine. }
function WasmSymLabel(si: Integer): AnsiString;
begin
  if (si >= 0) and (Syms[si].Name <> '') then WasmSymLabel := Syms[si].Name
  else WasmSymLabel := 'an unnamed temporary (symbol ' + WasmIntStr(si) + ')';
end;

function WasmScalarType(tk: TTypeKind; var vt: Byte): Boolean;
begin
  WasmScalarType := True;
  if TypeIsFloat(tk) then
  begin
    { tyExtended only comes from a C long double here (Pascal's Extended is a
      double on every non-x86 target): binary128 in memory, a double as a
      value -- the precision is the ticket's stage 2, and the memory boundary
      converts (WasmTypeLoad / WasmTypeStore).
      bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc }
    if tk = tySingle then vt := WT_F32
    else if (tk = tyDouble) or (tk = tyExtended) then vt := WT_F64
    else WasmScalarType := False;
  end
  else if KindIsWord(tk) or TypeIsPointerSized(tk) then
  begin
    { Both predicates are the symbol table's own, so tyNativeInt follows
      TARGET_PTR_SIZE (4 here) without this file restating the rule, and the
      promotable-int family stays out by construction: symtab deliberately
      keeps it out of TypeIsOrdinal so that integer codegen cannot operate on
      its tag (symtab.inc TypeIsPromoInt). }
    if TypeSlotSize(tk) = 8 then vt := WT_I64 else vt := WT_I32;
  end
  else
    WasmScalarType := False;   { records, sets, variants, frozen strings }
end;

{ A constant's 32-bit interpretation. IRIVal is an Int64 and carries a mask
  like $FFFFFFFF as 4294967295, but the Pascal value is 32 bits wide and its
  32-bit reading is -1. Every register backend gets this for free by moving the
  low half of a register; here the immediate is ENCODED, so the reading has to
  be taken explicitly — and an i32.const of 4294967295 is not merely wrong, it
  is unencodable, so the whole module stops decoding at that byte.

  Another member of the class named in
  bug-a-function-result-assignment-does-not-narrow: a declared width that only
  has to be enforced where something cannot hold the wider value. This one is
  ours rather than the native build's, and it is the friendly end of the class
  — it cannot be encoded, so it cannot ship. }
function WasmWrap32(v: Int64): Int64;
var w: Int64;
begin
  w := v and $FFFFFFFF;
  if w > 2147483647 then w := w - 4294967296;
  WasmWrap32 := w;
end;

{ The value type of an IR node, from the type the lowering recorded on it. }
function WasmNodeType(node: Integer; var vt: Byte): Boolean;
begin
  WasmNodeType := WasmScalarType(IntToTypeKind(IRTk[node]), vt);
end;

{ Declared here, above its first user (WasmTypeLoad's long double arm); FPC
  compiles this file top to bottom during the seed build. }
function WasmCallRtl(const nm: AnsiString): Boolean; forward;

{ Emit the load for a value of type tk; the address is already on the operand
  stack. Narrow ordinals extend on the way in, per the note above. }
procedure WasmTypeLoad(tk: TTypeKind; vt: Byte);
begin
  { A C long double is binary128 in memory (clang's 16/16) and an f64 as a
    value: the 16 bytes convert through softfloat's q->d kernel. }
  if tk = tyExtended then
  begin
    WasmCallRtl('__pxx_q2d_ld');
    WasmOp($BF, 'f64.reinterpret_i64');
  end
  else if vt = WT_F32 then WasmMemOp($2A, 'f32.load', 2, 0)
  else if vt = WT_F64 then WasmMemOp($2B, 'f64.load', 3, 0)
  else if vt = WT_I64 then WasmMemOp($29, 'i64.load', 3, 0)
  else if TypeSlotSize(tk) = 1 then
  begin
    if TypeSigned(tk) then WasmMemOp($2C, 'i32.load8_s', 0, 0)
    else WasmMemOp($2D, 'i32.load8_u', 0, 0);
  end
  else if TypeSlotSize(tk) = 2 then
  begin
    if TypeSigned(tk) then WasmMemOp($2E, 'i32.load16_s', 1, 0)
    else WasmMemOp($2F, 'i32.load16_u', 1, 0);
  end
  else WasmMemOp($28, 'i32.load', 2, 0);
end;

{ Emit the store for a value of type tk; address then value are on the stack.
  The narrow forms write exactly the slot's width and nothing beyond it. }
procedure WasmTypeStore(tk: TTypeKind; vt: Byte);
begin
  { long double: the f64 becomes the 16 binary128 bytes (address first, as
    the stack already has it) }
  if tk = tyExtended then
  begin
    WasmOp($BD, 'i64.reinterpret_f64');
    WasmCallRtl('__pxx_d2q_st_pa');
  end
  else if vt = WT_F32 then WasmMemOp($38, 'f32.store', 2, 0)
  else if vt = WT_F64 then WasmMemOp($39, 'f64.store', 3, 0)
  else if vt = WT_I64 then WasmMemOp($37, 'i64.store', 3, 0)
  else if TypeSlotSize(tk) = 1 then WasmMemOp($3A, 'i32.store8', 0, 0)
  else if TypeSlotSize(tk) = 2 then WasmMemOp($3B, 'i32.store16', 1, 0)
  else WasmMemOp($36, 'i32.store', 2, 0);
end;

{ ===== the linear-memory map =====

    0 .. WASM_NULL_GUARD-1 null guard.
    WASM_NULL_GUARD ..     the shadow stack, growing DOWN from WASM_BSS_BASE.
    WASM_BSS_BASE ..       globals: BSSSize bytes at Syms[].Offset, which for
                           an skGlobal is a positive offset from the start of
                           BSS. Zero-initialised for free — wasm linear memory
                           starts zeroed, so a .bss needs no data segment.
    WasmDataBase ..        the initialised blob: DataLen bytes of Data[],
                           loaded by one active data segment.
    ... the heap           PXXAlloc's BSS arena, then pages from memory.grow.

  WHY THE STACK IS AT THE BOTTOM, AND WHY THAT IS THE WHOLE POINT. It used to
  sit at the TOP, above the data blob, growing down into it — so an overflow
  did not fault, it OVERWROTE the initialised blob and then the globals, and
  the program carried on with a plausible wrong value somewhere else entirely.
  Measured: compiler.pas under WASI, with 64 KB of stack, faulted inside
  CaseEqual on a garbage AnsiString handle that a deep parse had written over
  a global thousands of instructions earlier. That is the single most expensive
  bug shape this repo has, and this target had it by construction.

  Down here an overflow runs into the null guard (a kilobyte of slack that
  nothing else uses), then past address 0, where the i32 address wraps to
  ~4 GB and the very next load or store is OUT OF BOUNDS and TRAPS. Linear
  memory has no page protection to give us a guard page, so running off the
  BOTTOM of the address space is the only loud failure this target can
  produce — the same reasoning HeapMmap's wasm arm uses when it returns -1
  rather than 0 for an exhausted heap.

  The cost is that an overflow scribbles on the null-guard kilobyte before it
  traps. That is acceptable precisely because nothing lives there, and it is
  paid only on the path that was already fatal.

  WHY BSS COMES FIRST, AND WHY THAT DECIDES WHICH BASE IS A CONSTANT. Both
  region sizes are unknown while bodies are being emitted — BSSSize and DataLen
  are still growing — so whichever region sits second has a base that cannot be
  written as an `i32.const` at the point the reference is emitted. One of the
  two therefore costs an indirection, and it should be the rarer one: every
  global variable is a BSS reference, while a Data[]-resident global is only a
  typed const. So BSS keeps the fixed base and its addressing is unchanged, and
  a data-resident reference goes through the `$data` global — whose initialiser
  is written in the global section at module-write time, when the layout is
  finally known. That is the same late-binding `sp` already uses.

  The alternative was to emit a padded 5-byte LEB placeholder and patch it, the
  way the ELF writers patch code. It is faster and it is worse here: the WAT
  oracle is generated alongside the bytes, and a patched constant is invisible
  in a text stream that was already written. Two instructions on the rare path
  buys an oracle that cannot drift from the binary.

  The null guard is a CONVENTION and nothing more, which is a genuine
  difference from every other target here. Address 0 is a perfectly legal wasm
  address: a load from it returns zero rather than faulting, and linear memory
  has no page protection to give it. So a nil dereference on this target reads
  zeros and keeps going where on x86-64 it segfaults. Reserving the low
  kilobyte does not fix that; it only means a nil-plus-small-field-offset
  deref stays inside the region nothing else uses, so it cannot silently
  corrupt a real global. Making nil actually fault would need an explicit
  compare before every dereference — a real cost, and a Phase 7 decision, not
  something to slip in here. }
const
  { Nothing lives here. See the null-guard note above for what it does and does
    not buy on a target with no page protection. }
  WASM_NULL_GUARD  = 1024;
  { 1 MiB, and it is DECLARED address space rather than file size — BSS is
    never emitted into the module, so this costs nothing in the .wasm and only
    pages the host would have had to provide anyway.

    64 KB (wasm-ld's default, and what this backend shipped) is fine for the
    programs a wasm module usually holds and is not a judgement call for a
    recursive-descent compiler. MEASURED, in compiler.pas's own wasm module:
    ParseUsesUnitBody's frame is 11216 bytes and it recurses once per nested
    `uses`, so SIX levels of unit nesting exhausted the old stack — and
    exhausted it by scribbling on the data blob, because the stack was above it.
    1 MiB is ~93 levels of that same frame.

    Not a number to tune by feel: if this ever needs raising, raise it because a
    trap said so. That is now possible, which is the other half of this change. }
  WASM_STACK_BYTES = 1048576;
  WASM_BSS_BASE    = WASM_NULL_GUARD + WASM_STACK_BYTES;

{ A HANDLER FRAME — one per `try` in the body, living in the shadow frame below
  the Pascal slots. Three words, and the third is the one the register backends
  do not need:

    +0  prev   the BSS_EXC_TOP this frame displaced
    +4  pad    the BASIC BLOCK the landing pad starts, not a code address —
               there are no code addresses in a wasm module
    +8  fp     the $fp of the invocation that pushed it

  `fp` is what answers "is the innermost handler MINE?" at a raise. A register
  target answers that with a longjmp, which simply lands wherever the setjmp
  buffer says; wasm cannot jump into another frame at all, so the question has
  to be asked explicitly and answered two ways — branch to the pad if the
  handler is ours, set the pending flag and return if it is not. See
  devdocs/dev/wasm/phase5-exceptions.md, "the landing pad is DYNAMIC". }
  WASM_EXCF_PREV   = 0;
  WASM_EXCF_PAD    = 4;
  WASM_EXCF_FP     = 8;
  WASM_EXCF_SIZE   = 12;
  { Eight slots is one string binop's worth: the Char scratch, three parts for
    each operand, and the spilled result. Sixteen levels is far past what a
    parser produces for `a + b + c + ...`, which nests LEFT and reuses one
    level; depth here is what explicit parentheses buy. Exceeding it is
    refused by name, never silently reused. }
  WASM_STR_DEPTH   = 16;
  { Distinct data-ref sentinels needing a late-filled cell in one module. One
    cell per SENTINEL, not per use site, so this counts declared types (and
    NilPy defs) rather than code. }
  WASM_MAX_LATEDATA = 512;
  WASM_STR_SLOTS   = 8;
  { How deep variadic calls may nest in one body. Eight is not a measured
    ceiling, it is a refusal point: exceeding it reports a gap by name instead
    of reusing a live area, which is the failure that would validate and then
    read the wrong arguments. }
  WASM_VA_DEPTH    = 8;
  WASM_PAGE        = 65536;

const
  { Program-body chunks. See WasmMainChunk below — 10 for a program with three
    typed const records, so the headroom is not theoretical. }
  MAX_WASM_MAIN_CHUNKS = 4096;

var
  WasmGData   : Integer;   { global index of $data, the blob's base address }
  WasmDataBase: Integer;   { its value — resolved in WasmFinishMemory }

  { THE PROGRAM BODY ARRIVES IN PIECES, and this is the one place a wasm module
    cannot mirror a register target for free.

    A frontend emits top-level code by calling the per-body entry point with
    CurProc = -1, and it does so more than once: every typed const that is
    built by startup code rather than stored in the blob — a record, an array
    of records — emits its stores as another such call. On a register target
    those pieces land in Code[] one after another and ARE one function; there
    is no seam, because a function is a range of bytes. A wasm function is a
    closed structure with its own locals vector and its own `end`, so the same
    sequence produces N functions, all named `main`, none of them called.

    That failed as `duplicate export "main"`, which is a validator complaint
    about the SYMPTOM. The bodies being unreachable is the defect, and it is
    silent: the module validates the moment the names are made unique, and
    every global those chunks were supposed to initialise reads zero.

    So each chunk keeps its own slot and `main` is synthesised at write time as
    a call to each in order. Concatenation and sequential calls are equivalent
    here because a chunk balances its own $sp — it allocates a frame, does its
    work and frees it — so there is nothing to carry across the seam. }
  WasmMainChunk     : array[0..MAX_WASM_MAIN_CHUNKS-1] of Integer;
  { WasmMainChunkCount is in defs.inc: the Pascal driver reads it too }

  { A proc's index in the function table, or -1 if its address has never been
    taken. Memoised because BOTH consumers must agree: the IR_PROCADDR arm,
    which emits it as a value, and the MethodFixups loop, which writes it into a
    VMT slot. Two sites deriving the same index separately is the shape that
    produced the IRTk planner/emitter split — one function, asked twice. }
  WasmProcTabIdx    : array[0..MAX_PROCS-1] of Integer;

  { A proc's wasm IMPORT index, or -1 if it is not an external routine this
    module has called. Memoised for the same reason WasmProcTabIdx is: an
    import must be declared exactly once, and two sites deciding independently
    would declare it twice. }
  WasmProcImpIdx    : array[0..MAX_PROCS-1] of Integer;

  { Host imports the BACKEND declares, as opposed to the ones a Pascal
    `external` declaration names. There is exactly one today — WASI's
    proc_exit, because `Halt` is a process-level operation with no wasm
    instruction behind it — and the table exists so the second one cannot be
    declared twice by two call sites. Keyed on the field name, which is unique
    within the one module namespace this backend uses. }
  WasmHostImpName   : array[0..15] of AnsiString;
  WasmHostImpIdx    : array[0..15] of Integer;
  WasmHostImpCount  : Integer;

  { Scratch i32 local for virtual dispatch, allocated on first use per body:
    Self is needed twice (as argument 0 and to load the VMT) and the operand
    stack only yields it once. -1 = not allocated in this body. }
  WasmLocalSelf     : Integer;

{ The C driver's entry request. -1 means "no C program asked for an entry",
  which is every Pascal build and every --emit-obj/--shared C build.

  Set by ParseCProgram (cparser.inc) at the END of its run, and read by
  WasmEmitCEntry below at module-write time. That direction is forced by the
  include order -- ir_codegen_wasm32.inc is pulled at compiler.pas:250 and
  cparser.inc at :261 -- so the backend cannot ask the C driver anything and
  the C driver must leave the answer here.

  Not reset in WasmBeginModuleOnce: that runs on the FIRST BODY emitted, which
  is long before ParseCProgram's tail, so a reset there would be harmless
  today and would silently discard the request if the two ever reordered. An
  initialiser says the same thing without depending on when anything runs. }
  WasmCEntryMain    : Integer = -1;   { proc index of C's `main` }
  WasmCEntryFini    : Integer = -1;   { ... and of __pxx_run_finalizers }
  WasmCEntryEnvp    : Integer = -1;   { ... and of __pxx_set_environ, if the program needs environ }

procedure WasmBeginModuleOnce;
var i: Integer;
begin
  if WasmModuleStarted then Exit;
  WasmModuleStarted := True;
  WasmReset;
  { One page to start; the module grows it via memory.grow when the heap
    arrived in Phase 6. Exported so a test harness can inspect linear memory. }
  WasmSetMemory(1, -1);
  WasmAddExport('memory', WEK_MEM, 0);
  { The shadow-stack pointer. Exported so a harness can assert it balances —
    the property the Phase 5 prototype leans on. }
  for i := 0 to MAX_PROCS - 1 do
  begin
    WasmProcSlot[i] := -1;
    WasmProcTabIdx[i] := -1;
    WasmProcImpIdx[i] := -1;
  end;
  WasmHostImpCount := 0;
  WasmLateDataCount := 0;
  WasmGSp := WasmAddGlobal('sp', WT_I32, True, 65536);
  WasmAddExport('sp', WEK_GLOBAL, WasmGSp);
  { Immutable, and its initialiser is back-filled by WasmFinishMemory once
    BSSSize has stopped growing. Declared here rather than on first use so its
    global index is stable no matter which body happens to touch Data[] first. }
  WasmDataBase := 0;
  WasmMainChunkCount := 0;
  WasmGData := WasmAddGlobal('data', WT_I32, False, 0);
end;

{ Load the address of a slot onto the operand stack. A global's address is a
  constant; a local's is $fp plus a displacement, and this is the ONE place the
  sign convention is converted — Pascal records a local's Offset as NEGATIVE
  from the frame top (symtab.inc, `Offset := -FrameSize`) and $fp points at the
  frame BOTTOM, so the slot sits at $fp + (FrameSize - N). }
procedure WasmSlotAddr(si: Integer);
begin
  if Syms[si].Kind = skGlobal then
  begin
    { A global whose STORAGE is in the initialised blob rather than in BSS
      carries DATA_SYM_BIAS + dataOffset, so that offset ARITHMETIC downstream
      (`+ 8` for a field, an array element) survives the tag — defs.inc:1682.
      Every backend has to decode it; the ELF writers do it in their fixup
      loops, and this is where wasm does it. Missing it does not produce a
      wrong address so much as an address near 0x20000400, which is past the
      end of linear memory and traps — the good failure mode, but still a
      failure, and it arrives the first time a program declares a typed const
      array. }
    if SymOffIsData(Syms[si].Offset) then
    begin
      WasmGlobalGet(WasmGData);
      WasmI32Const(SymOffDataPart(Syms[si].Offset));
      WasmOp($6A, 'i32.add');
    end
    else
      WasmI32Const(WASM_BSS_BASE + Syms[si].Offset);
  end
  else
  begin
    WasmLocalGet(WasmLocalFp);
    WasmI32Const(WasmCurFrame + Syms[si].Offset);
    WasmOp($6A, 'i32.add');
  end;
end;

function WasmEmitNode(node: Integer): TTypeKind; forward;

{ A routine the lowering CALLS INTO the RTL for. Missing, it is not a gap in
  this backend -- the construct lowers fine -- it is a unit that was never
  pulled into the build, so it FAILS THE BUILD. As a WasmUnsupported floor it
  emitted the body as `unreachable` and the driver printed `ok:` with rc=0:
  `program t; begin writeln(6*7); end.` built green and trapped on its first
  instruction (frankd-a3, pin v423 and HEAD 448395e492db). The floor is for
  what this backend cannot lower yet, never for what the build forgot.
  bug-a-a-wasm32-program-whose-entry-lowers-to-unreachable-builds-green-and-traps-on-the-first-instruction }
function WasmRuntimeHelper(const nm: AnsiString): Integer;
begin
  WasmRuntimeHelper := FindProc(nm);
  if WasmRuntimeHelper < 0 then
    Error('wasm32: RTL helper ' + nm + ' not found -- the unit that '
          + 'defines it was not pulled into this build');
end;

{ FORWARDS FOR THE FPC SEED, and they are not optional decoration.

  pxx accepts a call to a routine defined later in the same include; FPC does
  not, and FPC is what BOOTSTRAPS this compiler. So a file that self-hosts
  perfectly can still break the seed build, and nothing in the per-fix loop
  looks: `make compiler/pascal26` compiles with pxx. This file broke the seed
  the day direct calls landed and stayed broken for several commits, until
  `gate.sh quick`'s FPC canary was run — which is the argument for running that
  gate once at the end of a phase rather than never.

  Every routine WasmEmitNode and WasmEmitStmt dispatch to belongs here, because
  the dispatchers sit above the emitters and always will.
  See bug-a-fpc-seed-drift-emitasmx64-forward. }
procedure WasmEmitCall(node: Integer; isStmt: Boolean); forward;
procedure WasmEmitProcAddr(node: Integer); forward;
procedure WasmEmitCallInd(node: Integer; isStmt: Boolean); forward;
procedure WasmEmitVirtualCall(node: Integer; isStmt: Boolean); forward;
{ IR_SETLEN_DYN's descriptor argument is emitted above where WasmDataAddr is
  declared. pxx resolves across the whole unit and would not care; FPC resolves
  in SOURCE ORDER, so without this the self-hosted build is fine and the
  BOOTSTRAP SEED fails — the one direction `make compiler/pascal26` cannot see,
  because it is already past the seed. check_forwards.sh is what caught it. }
procedure WasmDataAddr(off: Integer); forward;
{ The late-cell reader: needed by the IR_CONST_DATA value arm, which sits well
  above the cell table it goes through. }
procedure WasmLateDataAddr(sent: Integer); forward;
{ Not a dispatch target — WasmEmitGetMem calls it to marshal a constructor's
  arguments, and GetMem is lowered as a BUILTIN, which puts its call site above
  the indirect-call machinery it shares. Caught by the FPC canary, twice now
  the same way: the file self-hosts perfectly with the call unresolved. }
function WasmEmitIndArgs(sigProc, firstArg, startIdx: Integer;
                         const what: AnsiString; var vaFirst: Integer): Boolean; forward;
{ the tail WasmEmitIndArgs reports for a constructor or a virtual call, which
  are never C variadic }
var WasmVaNone: Integer;
{ Caught by tools/forwardlint.py the second it was written, which is the third
  time this file has needed one and the first time it cost nothing. }
procedure WasmEmitConstStr(node: Integer); forward;
procedure WasmEmitFrozenStore(dstIsSym: Boolean;
                              dstRef, valNode, cap: Integer;
                              dtk: TTypeKind); forward;
{ The post-call exception check and the spill that must precede it. Forward
  because every call emitter needs them and the call emitters sit above the
  block machinery they branch through. }
procedure WasmEmitExcCheck; forward;
procedure WasmEmitPostCall(spillVt: Byte; hasResult: Boolean); forward;
procedure WasmEmitManagedStore(dstIsSym: Boolean;
                               dstRef, valNode: Integer); forward;
function WasmEmitStrBinop(node: Integer; op: TTokenKind): Boolean; forward;
function WasmStrParts(node, scrLoc, scratchOfs: Integer;
                      valLoc, lenLoc, srcLoc: Integer): Boolean; forward;
procedure WasmEmitAtomic(node: Integer); forward;
function WasmStrSlot(k: Integer): Integer; forward;
{ Defined with the rest of the import machinery, well below the argv arms that
  need it. Forward-declared rather than moved: FPC compiles this file top to
  bottom during the seed build and check_forwards.sh is what says so. }
function WasmHostImport(const modName, fldName: AnsiString;
                        const params: array of Byte;
                        const results: array of Byte): Integer; forward;
{ The shadow-stack scratch push/pop, defined with the string machinery that
  first needed them and used by the float-write arm well above it. Same reason
  as the import above: FPC compiles this file top to bottom during the seed
  build, and check_forwards.sh is what says so. }
function WasmStrScratchPush(slot: Integer): Integer; forward;
procedure WasmStrScratchPop(scr: Integer); forward;
{ The metaclass-value emitter, defined beside the descriptor-cell table it
  reuses and dispatched from the value switch well above it. }
procedure WasmEmitClassRef(node: Integer); forward;
{ The sys* intrinsic family, defined below the builtin dispatch that calls it. }
function WasmEmitSysCallFam(node, p: Integer; isStmt: Boolean): Boolean; forward;
function WasmEmitLoadFile(node: Integer): Boolean; forward;
function WasmEmitPathArg(valNode: Integer): Boolean; forward;
function WasmWriteHelper(const nm: AnsiString): Integer; forward;
{ WasmDivZeroGuard calls the division-by-zero handler by its slot. }
function WasmSlotForProc(p: Integer): Integer; forward;
procedure WasmEmitDynStore(dstIsSym: Boolean; dstRef, valNode, descIdx: Integer); forward;
{ The proc cleanup pad releases this body's managed locals, and the release pass
  is defined with the epilogue that is its other caller -- well below the
  exception machinery the pad belongs to. Forward rather than moved, and caught
  by tools/check_forwards.sh the moment it was written: FPC compiles this file
  top to bottom during the seed build, and PXX prescans headers, so the file
  self-hosts cleanly either way and only FPC says which order is real. }
{ The variant arms sit beside the statement emitter they serve, and three
  callers are earlier in the file: the WRITE path needs the slot address, and
  the VALUE dispatch needs the box and the binop. PXX prescans headers and FPC
  is single-pass, so a missing forward here compiles under this compiler and
  fails the FPC seed canary -- which is exactly how these three were found,
  gating before the commit rather than after. }
procedure WasmVariantAddr(node: Integer); forward;
procedure WasmEmitSetMember(node: Integer); forward;
procedure WasmEmitSetLit(node: Integer); forward;
procedure WasmEmitSetBinop(node: Integer); forward;
procedure WasmEmitSetCmp(node: Integer); forward;
procedure WasmEmitVarBox(node: Integer); forward;
procedure WasmEmitVarBinop(node: Integer); forward;
procedure WasmEmitManagedLocals(release: Boolean; retSym: Integer); forward;

{ The address at which the PASCAL VARIABLE `si` lives, which is not always the
  address of its slot. A var/out parameter's slot holds the CALLER's address,
  so the variable is at [slot] and the extra load is the whole difference
  between writing through the reference and overwriting the reference.

  Every read, write and address-of goes through here, and that is the point:
  the first cut put this deref in the address-of path alone, so `o := o + n` on
  a var parameter read the address as if it were the value, added to it, and
  stored the sum over the reference. Both are i32, so the module validated and
  ran; the differential caught it, and nothing else could have. One concept
  reachable through three shapes is exactly the case
  devdocs/dev/normalise-dont-special-case.md says to normalise, and the arm
  left out is reliably the one that stays broken.

  Parameter HOMING is the deliberate exception and uses WasmSlotAddr directly:
  it writes the incoming reference INTO the slot, which is the one operation
  that means the slot itself. }
procedure WasmLValueAddr(si: Integer);
begin
  WasmSlotAddr(si);
  { THE ORACLE, not a flag test. abi.inc calls this exact question SLOT-HOLDS
    and names `(Syms[...].Kind = skParam) and Syms[...].IsRef` — which is what
    stood here — as the copy it exists to remove. It is not a stylistic
    difference: the set also contains open arrays, variants, and frozen-string
    VALUE parameters, so the hand-written version read a `const s: ShortString`
    parameter's buffer contents as if they were the buffer's address. }
  if ABIParamSlotHoldsValueAddr(si) then
    WasmMemOp($28, 'i32.load', 2, 0);
end;

{ The address PXXDynSetLen needs for a whole dynamic-array symbol: its SLOT.
  WasmLValueAddr answers that for a local and for var/out, but for a BY-VALUE
  array parameter it performs the ABI oracle's load and answers the HANDLE --
  the slot holds the handle itself -- so `SetLength(a, 9)` in a callee handed
  the data pointer over as the slot and Length(a) stayed at the caller's 3.
  Both SetLength arms ask this, so the rule lives once. }
procedure WasmDynSetLenSlotAddr(si: Integer);
begin
  if (Syms[si].Kind = skParam) and not Syms[si].IsRef and
     Syms[si].IsArray and (Syms[si].ArrLen = -1) then
    WasmSlotAddr(si)
  else
    WasmLValueAddr(si);
end;

{ A record-typed slot that holds a POINTER: the temp the IR parks an
  aggregate-returning call's result in while other statements run between
  the call and its use (`J := K(n, pw)` with an open-array argument copied
  back after the call: store_sym tmp := call; ...; load_sym tmp). The call's
  value is the address of its hidden destination (WasmNodeIsAggRetCall), and
  every register backend stores and loads that word as it is. Recorded at the
  store, per body, so a load of a record slot nothing stored a call result
  into is still refused rather than read as an address.
  bug-a-wasm32-drops-a-body-that-passes-a-static-array-to-a-function-returning-a-record }
var
  WasmAggTmpSym, WasmAggTmpProc: array of Integer;
  WasmAggTmpCount: Integer;

procedure WasmNoteAggTmp(si: Integer);
begin
  if WasmAggTmpCount >= Length(WasmAggTmpSym) then
  begin
    SetLength(WasmAggTmpSym, 2 * WasmAggTmpCount + 16);
    SetLength(WasmAggTmpProc, 2 * WasmAggTmpCount + 16);
  end;
  WasmAggTmpSym[WasmAggTmpCount] := si;
  WasmAggTmpProc[WasmAggTmpCount] := CurProc;
  Inc(WasmAggTmpCount);
end;

function WasmIsAggTmp(si: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to WasmAggTmpCount - 1 do
    if (WasmAggTmpSym[i] = si) and (WasmAggTmpProc[i] = CurProc) then Result := True;
end;

{ Classify a frame slot, recording the body as unlowered if its type has no
  wasm value type at all (a record, a set, a variant). }
function WasmSlotType(si: Integer; var vt: Byte): Boolean;
begin
  WasmSlotType := WasmScalarType(Syms[si].TypeKind, vt);
  if not WasmSlotType then
    WasmUnsupported('slot ' + Syms[si].Name + ' has no wasm value type');
end;

procedure WasmEmitLoadSym(si: Integer);
var vt: Byte;
begin
  { Reading a frozen string yields its ADDRESS — see WasmEmitValueAs. There is
    no load: the variable IS the buffer. A SET is the same statement about a
    different buffer: 32 bytes of mask, and every set arm in this file consumes
    an address. Sharing the arm rather than adding a second one beside it,
    because the two questions are one question. }
  if TypeIsFrozenString(Syms[si].TypeKind)
     or (Syms[si].TypeKind = tySet) then
  begin
    WasmLValueAddr(si);
    Exit;
  end;
  if (Syms[si].TypeKind = tyRecord) and (not Syms[si].IsArray) and WasmIsAggTmp(si) then
  begin
    WasmLValueAddr(si);
    WasmTypeLoad(tyPointer, WT_I32);
    Exit;
  end;
  if not WasmSlotType(si, vt) then
  begin
    { Reported, not skipped. This used to Exit silently, which pushed NOTHING
      where the consumer expects a value: the module then fails validation with
      a stack-underflow at some later instruction, and the diagnostic names a
      line that is fine. }
    WasmUnsupported('read of ' + WasmSymLabel(si) + ', of type '
                    + WasmTypeKindName(Syms[si].TypeKind));
    Exit;
  end;
  WasmLValueAddr(si);
  WasmTypeLoad(Syms[si].TypeKind, vt);
end;

{ ===== width conversion =====

  The IR does NOT insert width conversions. On a register target it does not
  need to: an Integer added to an Int64 is already sitting in the low half of a
  64-bit register, and the backend picks a sub-register or a full one and the
  question never comes up. wasm has no sub-registers and its validator rejects
  `i64.add` with an i32 on the stack, byte offset and all — which is how this
  was found at all, rather than by a wrong answer in a test that happened to
  mix widths.

  So materialising a value at the width its consumer needs is THIS backend's
  job, and the line between a conversion it may insert on its own and one the
  IR must ask for is drawn at whether the conversion is mechanical or
  semantic:

    int -> int, either direction   INSERTED. Exactly what a register backend
                                   does when it picks eax over rax; Pascal
                                   defines the truncation, and it is the same
                                   truncation.
    int -> float                   INSERTED. Value-preserving and unambiguous.
    f32 <-> f64                    INSERTED. Mechanical, the same widening and
                                   rounding cvtss2sd/cvtsd2ss perform.
    float -> int                   REFUSED. Round, truncate, or raise is a
                                   LANGUAGE choice — Trunc and Round are
                                   different functions — and wasm's own
                                   i32.trunc_f64_s traps out of range. A
                                   backend that picked one would be answering a
                                   question the IR is supposed to ask. }

procedure WasmCoerce(fromTk: TTypeKind; from, want: Byte; const ctx: AnsiString);
var sgn: Boolean;
begin
  if from = want then Exit;
  sgn := TypeSigned(fromTk);
  if ((from = WT_F32) or (from = WT_F64))
     and ((want = WT_I32) or (want = WT_I64)) then
  begin
    WasmUnsupported('float-to-integer conversion in ' + ctx
                    + ' (the IR must say Trunc or Round)');
    Exit;
  end;
  if want = WT_I64 then
  begin
    if sgn then WasmOp($AC, 'i64.extend_i32_s')
    else WasmOp($AD, 'i64.extend_i32_u');
  end
  else if want = WT_I32 then
    WasmOp($A7, 'i32.wrap_i64')
  else if want = WT_F64 then
  begin
    if from = WT_F32 then WasmOp($BB, 'f64.promote_f32')
    else if from = WT_I32 then
    begin
      if sgn then WasmOp($B7, 'f64.convert_i32_s')
      else WasmOp($B8, 'f64.convert_i32_u');
    end
    else
    begin
      if sgn then WasmOp($B9, 'f64.convert_i64_s')
      else WasmOp($BA, 'f64.convert_i64_u');
    end;
  end
  else
  begin
    if from = WT_F64 then WasmOp($B6, 'f32.demote_f64')
    else if from = WT_I32 then
    begin
      if sgn then WasmOp($B2, 'f32.convert_i32_s')
      else WasmOp($B3, 'f32.convert_i32_u');
    end
    else
    begin
      if sgn then WasmOp($B4, 'f32.convert_i64_s')
      else WasmOp($B5, 'f32.convert_i64_u');
    end;
  end;
end;

{ Is this node a call whose result travels through the caller-owned hidden
  destination? Such a node's value is an i32 address, whatever its declared
  type kind says.

  ALL THREE CALL KINDS, and each keeps its signature proc in a different
  field -- IR_CALL in IRA (the callee itself), IR_CALL_IND in IRIVal, and
  IR_VIRTUAL_CALL in IRC (a declaration used only as a signature, never
  called). Reading the wrong field would answer about an unrelated proc and
  the predicate would be confidently wrong rather than merely narrow, which is
  why the extraction is a case here instead of three tests at the call sites.

  It covered IR_CALL alone until 2026-09-04, deliberately: the two indirect
  kinds refused the hidden-destination convention outright, so answering True
  for them would have yielded whatever was on the stack. They now thread it,
  so the narrowing has to come off in the SAME commit -- a predicate that stays
  narrow after its reason is gone is the arm that keeps a fixed path broken. }
function WasmNodeCallSigProc(n: Integer): Integer;
begin
  WasmNodeCallSigProc := -1;
  if n < 0 then Exit;
  if IRKind[n] = IR_CALL then WasmNodeCallSigProc := IRA[n]
  else if IRKind[n] = IR_CALL_IND then WasmNodeCallSigProc := Integer(IRIVal[n])
  else if IRKind[n] = IR_VIRTUAL_CALL then WasmNodeCallSigProc := IRC[n];
end;

function WasmNodeIsAggRetCall(n: Integer): Boolean;
var p: Integer;
begin
  p := WasmNodeCallSigProc(n);
  WasmNodeIsAggRetCall := (p >= 0) and (p < ProcCount)
                          and ABIRetViaHiddenDestProc(p);
end;

{ Emit a value and leave it on the stack at exactly `want`. Every consumer of a
  value goes through here, so there is one place a width can be wrong. }
procedure WasmEmitValueAs(node: Integer; want: Byte; const ctx: AnsiString);
var got: TTypeKind; gvt: Byte;
begin
  got := WasmEmitNode(node);
  if WasmBodyBroken then Exit;
  { A frozen string is NOT a scalar and yet it is already an i32: every node
    whose type is one evaluates to the ADDRESS of its [len][chars] buffer, and
    that is the IR's own convention rather than this backend's invention — the
    x86-64 arm for a string-valued expression is a bare IREmitNode and a
    comment saying the address is in rax (ir_codegen.inc:6765).

    Stating it HERE rather than at each consumer is deliberate. The two callers
    that need it today are the write path and the frozen store, and the ones
    that need it tomorrow (a string argument, a string comparison) would each
    have grown their own arm — which is the second path that stays broken.
    Only WT_I32 is accepted: a frozen string asked for as an i64 or an f64 is a
    real type error and still refused. }
  if TypeIsFrozenString(got) and (want = WT_I32) then Exit;
  { A SET is the fourth member of this family and it arrived last: 32 bytes of
    mask, whose every producer here — a baked literal's Data[] address, a
    binop's scratch, a variable's own slot — leaves an i32 ADDRESS. The comment
    above says to state it here rather than at each consumer, and this is that
    rule being followed rather than restated: without it, `PXXMemMove(dest,
    src, 32)` for a set assignment refused as `value of type set in write
    argument to PXXMemMove` — the type kind being read as the node's value when
    it describes what the node points AT, which is the same misreading the
    IR_DYNUNIQUE arm below records. WT_I32 only, so a set asked for as an i64
    is still a real type error. }
  if (got = tySet) and (want = WT_I32) then Exit;
  { An aggregate-returning CALL is the same shape one line up: the node's TYPE
    is the record, and its VALUE is the ADDRESS the callee filled — the hidden
    destination it was handed and hands back. So a record-typed call node is
    already an i32 and needs no conversion, while a record-typed node of any
    other kind is still a real type error and still refused.

    Narrow on purpose, and the narrowing is about the NODE not the TYPE: it
    asks whether this node is a call to a hidden-dest proc, so a record-typed
    node of any other kind is still a real type error and still refused. All
    three call kinds qualify since 2026-09-04, when the indirect and virtual
    sites started threading the destination; before that they refused it, and
    answering True here would have handed a consumer whatever was on the
    stack. WasmNodeIsAggRetCall carries the field-per-kind detail. }
  if WasmNodeIsAggRetCall(node) and (want = WT_I32) then Exit;
  { ...and the record temp such a call's address was parked in
    (WasmIsAggTmp): its load is that same address }
  if (node >= 0) and (IRKind[node] = IR_LOAD_SYM) and (want = WT_I32) then
    if (IRA[node] >= 0) and (Syms[IRA[node]].TypeKind = tyRecord) then
      if WasmIsAggTmp(IRA[node]) then Exit;
  { IR_DYNUNIQUE is the third of the same family, and the most clear-cut: the
    node's whole content is "a dynamic-array level", its value is that level's
    DATA POINTER, and its type kind describes the ELEMENT — so an
    `array of TRecord` gives a record-typed node whose value has always been an
    i32. Unlike the two arms above this needs no narrowing clause: there is no
    shape of IR_DYNUNIQUE whose value is not a pointer.

    Without it, `list.Items[i].Field := x` on an array of records refused as
    `value of type record in array base` while the identical statement on an
    array of Integer worked — the type kind being read as the node's when it
    describes what the node points AT. Same misreading the Length arm's
    `Length of Pointer` was, one level along. }
  if (node >= 0) and (IRKind[node] = IR_DYNUNIQUE) and (want = WT_I32) then Exit;
  if not WasmScalarType(got, gvt) then
  begin
    WasmUnsupported('value of type ' + WasmTypeKindName(got) + ' in ' + ctx);
    Exit;
  end;
  WasmCoerce(got, gvt, want, ctx);
end;

{ The type two operands meet in. A Single meeting an integer widens to f64
  rather than f32: an Int64 does not fit a Single, and Pascal's own promotion
  goes to the wider real. Two Singles stay f32. }
function WasmUnify(a, b: Byte): Byte;
begin
  if (a = WT_F64) or (b = WT_F64) then WasmUnify := WT_F64
  else if (a = WT_F32) and (b = WT_F32) then WasmUnify := WT_F32
  else if (a = WT_F32) or (b = WT_F32) then WasmUnify := WT_F64
  else if (a = WT_I64) or (b = WT_I64) then WasmUnify := WT_I64
  else WasmUnify := WT_I32;
end;

{ ===== binary operators =====

  Every opcode below is written out rather than derived. The wasm opcode table
  is in fact regular — the i64 form of an integer instruction sits a fixed
  distance from its i32 form — and using that regularity would halve this code,
  but a wrong byte in a backend is not caught by review, by the type system, or
  by any test that does not happen to exercise that one operator on that one
  width. Written out, each byte can be checked against the spec table by eye.

  The OPERAND type picks the instruction, not the node's own type: a comparison
  node is Boolean while what it compares may be two Int64s. Signedness comes
  from the operand type too, because wasm splits div, rem and every ordering
  comparison into signed and unsigned instructions where a register target
  picks an addressing mode or a flag.

  `shr` is the exception, and it is a LANGUAGE fact rather than a wasm one:
  Pascal's `shr` is a LOGICAL shift whatever the operand's signedness — FPC
  gives 2147483644 for `(-8) shr 1` on an Integer, not -4 — so it lowers to
  shr_u unconditionally and shr_s is never emitted. Pascal has no arithmetic
  right-shift operator to emit it for. }

{ Integer `div`/`mod` by a run-time zero. wasm's div/rem instructions TRAP on a
  zero divisor -- "wasm trap: integer divide by zero", exit 134 -- which no
  `try ... except on EDivByZero` can catch, where every native backend calls
  DivZeroCheckProc's handler first (RE 200, or EDivByZero once SysUtils
  installed its hook). Operands [a, b] are on the stack: b is parked in a
  scratch local, and if it is zero the handler runs and b becomes 1 so the
  instruction cannot trap on the way to the post-call exception check, which
  then unwinds exactly as after any other call. Without a handler (no
  builtinheap, or --no-div-check) nothing is emitted, as on the other targets.
  bug-a-wasm32-div-by-a-run-time-zero-traps-instead-of-raising }
procedure WasmDivZeroGuard(wide: Boolean);
var dz, tmp: Integer;
begin
  if DivZeroCheckProc < 0 then Exit;
  dz := WasmWriteHelper(Procs[DivZeroCheckProc].Name);
  if dz < 0 then Exit;
  if wide then tmp := WasmAddLocal(WT_I64, 'divisor')
  else tmp := WasmAddLocal(WT_I32, 'divisor');
  WasmLocalSet(tmp);
  WasmLocalGet(tmp);
  if wide then WasmOp($50, 'i64.eqz') else WasmOp($45, 'i32.eqz');
  WasmIf(WT_VOID);
    WasmCall(WasmSlotForProc(dz), Procs[dz].Name);
    if wide then WasmI64Const(1) else WasmI32Const(1);
    WasmLocalSet(tmp);
  WasmEnd;
  WasmEmitExcCheck;
  WasmLocalGet(tmp);
end;

{ {$Q+}: a 64-bit + or - of the operands [a, b] on the stack, which calls
  PXXOverflow when it wrapped. A checked * is a runtime call before it gets
  here. }
procedure WasmCheckedAddSub(op: TTokenKind; sgn: Boolean);
var ov, a, b, r: Integer;
begin
  ov := WasmWriteHelper('PXXOverflow');
  a := WasmAddLocal(WT_I64, 'ovl');
  b := WasmAddLocal(WT_I64, 'ovr');
  r := WasmAddLocal(WT_I64, 'ovres');
  WasmLocalSet(b);
  WasmLocalSet(a);
  WasmLocalGet(a);
  WasmLocalGet(b);
  if op = tkPlus then WasmOp($7C, 'i64.add') else WasmOp($7D, 'i64.sub');
  WasmLocalSet(r);
  if ov >= 0 then
  begin
    if sgn then
    begin
      { a sum with neither operand's sign; a difference of two signs without
        the left one's }
      WasmLocalGet(a);
      if op = tkPlus then WasmLocalGet(r) else WasmLocalGet(b);
      WasmOp($85, 'i64.xor');
      if op = tkPlus then WasmLocalGet(b) else WasmLocalGet(a);
      WasmLocalGet(r);
      WasmOp($85, 'i64.xor');
      WasmOp($83, 'i64.and');
      WasmI64Const(0);
      WasmOp($53, 'i64.lt_s');
    end
    else
    begin
      if op = tkPlus then begin WasmLocalGet(r); WasmLocalGet(a); end
      else begin WasmLocalGet(a); WasmLocalGet(b); end;
      WasmOp($54, 'i64.lt_u');
    end;
    WasmIf(WT_VOID);
      WasmCall(WasmSlotForProc(ov), 'PXXOverflow');
    WasmEnd;
    WasmEmitExcCheck;
  end;
  WasmLocalGet(r);
end;

procedure WasmIntBinop(op: TTokenKind; wide, sgn: Boolean; const what: AnsiString);
begin
  if (op = tkDiv) or (op = tkMod) then WasmDivZeroGuard(wide);
  if wide then
  begin
    if op = tkPlus then WasmOp($7C, 'i64.add')
    else if op = tkMinus then WasmOp($7D, 'i64.sub')
    else if op = tkStar then WasmOp($7E, 'i64.mul')
    else if (op = tkDiv) and sgn then WasmOp($7F, 'i64.div_s')
    else if op = tkDiv then WasmOp($80, 'i64.div_u')
    else if (op = tkMod) and sgn then WasmOp($81, 'i64.rem_s')
    else if op = tkMod then WasmOp($82, 'i64.rem_u')
    else if op = tkAnd then WasmOp($83, 'i64.and')
    else if op = tkOr then WasmOp($84, 'i64.or')
    else if op = tkXor then WasmOp($85, 'i64.xor')
    else if op = tkShl then WasmOp($86, 'i64.shl')
    else if op = tkShr then WasmOp($88, 'i64.shr_u')
    else if op = tkEq then WasmOp($51, 'i64.eq')
    else if op = tkNeq then WasmOp($52, 'i64.ne')
    else if (op = tkLt) and sgn then WasmOp($53, 'i64.lt_s')
    else if op = tkLt then WasmOp($54, 'i64.lt_u')
    else if (op = tkGt) and sgn then WasmOp($55, 'i64.gt_s')
    else if op = tkGt then WasmOp($56, 'i64.gt_u')
    else if (op = tkLe) and sgn then WasmOp($57, 'i64.le_s')
    else if op = tkLe then WasmOp($58, 'i64.le_u')
    else if (op = tkGe) and sgn then WasmOp($59, 'i64.ge_s')
    else if op = tkGe then WasmOp($5A, 'i64.ge_u')
    else WasmUnsupported(what);
  end
  else
  begin
    if op = tkPlus then WasmOp($6A, 'i32.add')
    else if op = tkMinus then WasmOp($6B, 'i32.sub')
    else if op = tkStar then WasmOp($6C, 'i32.mul')
    else if (op = tkDiv) and sgn then WasmOp($6D, 'i32.div_s')
    else if op = tkDiv then WasmOp($6E, 'i32.div_u')
    else if (op = tkMod) and sgn then WasmOp($6F, 'i32.rem_s')
    else if op = tkMod then WasmOp($70, 'i32.rem_u')
    else if op = tkAnd then WasmOp($71, 'i32.and')
    else if op = tkOr then WasmOp($72, 'i32.or')
    else if op = tkXor then WasmOp($73, 'i32.xor')
    else if op = tkShl then WasmOp($74, 'i32.shl')
    else if op = tkShr then WasmOp($76, 'i32.shr_u')
    else if op = tkEq then WasmOp($46, 'i32.eq')
    else if op = tkNeq then WasmOp($47, 'i32.ne')
    else if (op = tkLt) and sgn then WasmOp($48, 'i32.lt_s')
    else if op = tkLt then WasmOp($49, 'i32.lt_u')
    else if (op = tkGt) and sgn then WasmOp($4A, 'i32.gt_s')
    else if op = tkGt then WasmOp($4B, 'i32.gt_u')
    else if (op = tkLe) and sgn then WasmOp($4C, 'i32.le_s')
    else if op = tkLe then WasmOp($4D, 'i32.le_u')
    else if (op = tkGe) and sgn then WasmOp($4E, 'i32.ge_s')
    else if op = tkGe then WasmOp($4F, 'i32.ge_u')
    else WasmUnsupported(what);
  end;
end;

procedure WasmFloatBinop(op: TTokenKind; wide: Boolean; const what: AnsiString);
begin
  if wide then
  begin
    if op = tkPlus then WasmOp($A0, 'f64.add')
    else if op = tkMinus then WasmOp($A1, 'f64.sub')
    else if op = tkStar then WasmOp($A2, 'f64.mul')
    else if op = tkSlash then WasmOp($A3, 'f64.div')
    else if op = tkEq then WasmOp($61, 'f64.eq')
    else if op = tkNeq then WasmOp($62, 'f64.ne')
    else if op = tkLt then WasmOp($63, 'f64.lt')
    else if op = tkGt then WasmOp($64, 'f64.gt')
    else if op = tkLe then WasmOp($65, 'f64.le')
    else if op = tkGe then WasmOp($66, 'f64.ge')
    else WasmUnsupported(what);
  end
  else
  begin
    if op = tkPlus then WasmOp($92, 'f32.add')
    else if op = tkMinus then WasmOp($93, 'f32.sub')
    else if op = tkStar then WasmOp($94, 'f32.mul')
    else if op = tkSlash then WasmOp($95, 'f32.div')
    else if op = tkEq then WasmOp($5B, 'f32.eq')
    else if op = tkNeq then WasmOp($5C, 'f32.ne')
    else if op = tkLt then WasmOp($5D, 'f32.lt')
    else if op = tkGt then WasmOp($5E, 'f32.gt')
    else if op = tkLe then WasmOp($5F, 'f32.le')
    else if op = tkGe then WasmOp($60, 'f32.ge')
    else WasmUnsupported(what);
  end;
end;

{ ===== memory operands =====

  IR_LEA takes a SYMBOL and yields its address; IR_LOAD_MEM and IR_STORE_MEM
  take an address VALUE and carry the accessed type in IRTk[node]. That is the
  same contract the register backends read (ir_codegen_riscv32.inc:1534, :1669,
  :1710), and the load/store side maps onto WasmTypeLoad/WasmTypeStore exactly,
  narrow ordinals included.

  What is deliberately NOT handled: the slot shapes where an address is not
  `&slot`. A dynamic array's or an open-array parameter's slot holds a heap
  handle; a managed string's slot holds a handle in read position but its own
  address in write position; a frozen string store through an address is a
  length-clamped copy, not a store. Each is a real case with real rules, and
  each is refused by name here rather than approximated — an approximated
  address is a wrong pointer, which is the one failure this backend is built
  not to produce quietly. They arrive with the managed types, not with Phase 2
  scalars. }

procedure WasmEmitLea(node: Integer);
var si: Integer;
begin
  si := IRA[node];
  { A STATIC array's address is just its slot address — the elements are in the
    frame or in BSS. The shapes refused here are the ones whose slot holds a
    HEAP HANDLE rather than the data: a dynamic array (ArrLen = -1) and an
    open-array value parameter, where the caller passed the handle. Loading the
    handle is one more instruction and is not the hard part. Refusing every
    array — which is what this did first — also refused `a[i]` on a plain
    `array[0..9] of Integer`, where nothing is on the heap at all.

    THE REASON HERE WAS STALE UNTIL 2026-08-28. It said "needs the heap, Phase
    6" and Phase 6 shipped the heap; the refusal stayed correct and its stated
    cause stopped being true, which is the most durable kind of wrong, because
    nothing ever fails to make anyone check it. What is actually missing is the
    dynamic-array LAYOUT — the descriptor, its refcount and length, the
    element-address arithmetic, SetLength and the copy-on-write unique — none
    of which the heap provides. Measured the day the reason was corrected:
    compiling `compiler.pas` for wasm32 refuses 1591 of 3647 bodies, and 83% of
    the refusal lines are this one feature and its immediate family (dynamic
    arrays, SetLength on one, open-array parameters, Length of a non-string).
    It is not a list of gaps; it is one gap. }
  { A DYNAMIC ARRAY's slot holds a handle; IR_LEA on one yields the DATA
    pointer, in read and write position alike. That is not the string rule one
    line down, and the difference is the language's, not this backend's: a
    dynamic array is a reference type at every depth, so `b := a` aliases and
    there is no copy-on-write to decide between positions. The four register
    backends all deref unconditionally here and say so
    (ir_codegen_riscv32.inc's IR_DYNUNIQUE: "one deref, in read AND write mode
    alike").

    The consequence is that SetLength cannot go through IR_LEA — it needs the
    SLOT, and this hands it the contents. Its arm bypasses this by asking
    WasmLValueAddr directly, exactly as riscv32 does, and for the same reason
    riscv32 wrote a ticket about: handing PXXDynSetLen the current handle
    reads as `arrSlot = nil` on a fresh array, so SetLength silently does
    nothing and the first index segfaults. }
  if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
  begin
    WasmLValueAddr(si);
    { ONE deref for a local, TWO for a by-reference parameter, and the
      difference is not this arm's to invent — WasmLValueAddr already performed
      the first when the ABI oracle says the slot holds a value address.

        local        slot -> handle.                      One load, here.
        var/out      slot -> caller's slot -> handle.     Oracle's load, then this one.
        by-value     slot -> handle.                      Oracle's load IS the one.

      The by-value row is why this needs saying. The caller emits IR_LEA on the
      argument, and IR_LEA on a dynamic array yields the DATA POINTER on this
      target (the arm above, and riscv32's IR_DYNUNIQUE note) — so what arrives
      in a by-value array parameter's slot is already the handle, not an address
      of one. Loading again reads the first ELEMENT and calls it a handle, and
      the symptom is not a trap: Length answers 0, indexing answers 0, and the
      body reports as fully lowered. `var` worked throughout precisely because
      its extra indirection made the second load correct.

      IsRef, not the oracle alone, is the discriminator: the oracle is true for
      every array parameter and cannot tell the two apart. }
    if (not ABIParamSlotHoldsValueAddr(si)) or Syms[si].IsRef then
      WasmMemOp($28, 'i32.load', 2, 0);
    Exit;
  end;
  if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray then
  begin
    { A scalar managed string. IR_LEA on one is POSITION-DEPENDENT: read
      position yields the HANDLE, write position yields the SLOT's address so
      a store can publish a new handle into it (ir_codegen_aarch64.inc:1351).

      Until slice 3 this arm answered HANDLE unconditionally, and the argument
      for that was not that reads are the only position — it was that every
      write-position consumer refused somewhere ELSE, so no write could reach
      here. That argument was written down rather than trusted precisely
      because it is an argument from what currently refuses, and slice 3 is
      what invalidated it: `s[i] := c` and `SetLength(s, n)` are exactly the
      two shapes it named, and both now lower.

      So the argument is REPLACED, not extended. The position is modelled, and
      it is modelled with the SAME mechanism the other four backends use —
      the global InLValueWrite, set by whoever walks a destination and
      restored after. Not a private wasm flag: defs.inc states the IR contract
      for IR_LEA, IR_INDEX and IR_DYNUNIQUE in terms of that global
      (defs.inc:747), so a second flag would be a second, undocumented
      contract. It is safe as a global because no backend ever leaves it set —
      every site saves and restores, and it is False between statements.

      The set sites on this target are the three destination walks:
      WasmEmitStoreMem's address, WasmEmitManagedStore's address, and
      WasmEmitFrozenStore's address; plus IR_SETLEN_STR's slot node. The reset
      site is WasmEmitIndex's INDEX sub-expression, which is a READ even when
      the whole IR_INDEX is a write target (`b[Length(b)] := c`).

      IR_SETLEN_DYN is deliberately NOT on that list: it needs a dyn array's
      SLOT, and the dyn-array arm below ignores this flag on purpose, so it
      bypasses the node and calls WasmLValueAddr directly. }
    WasmLValueAddr(si);
    if not InLValueWrite then
      WasmMemOp($28, 'i32.load', 2, 0);
    Exit;
  end;
  WasmLValueAddr(si);
end;

{ `a[i]` — base + (i - low) * elemSize, with the low bound in IRC and the
  element stride in IRIVal, both already resolved by the frontend. Same
  contract riscv32 reads (ir_codegen_riscv32.inc:1580); the arithmetic is
  identical and only the spilling is gone, because the base can simply sit on
  the operand stack while the index is computed.

  Indexing a managed string is the one shape where the base is not already an
  address. It is POSITION-DEPENDENT and the two positions call for different
  code, which is why it waited for a position model rather than an extra case:

    read   the base is the HANDLE, which IS the char pointer. `s[i]` is
           handle + (i - lo), no call.
    write  the base is the SLOT's address, and the string may be SHARED —
           `t := s; s[1] := 'z'` must not edit t. PXXStrUnique(slotAddr)
           clones when the refcount says so and publishes the clone back into
           the slot, returning a handle the caller may write through.

  Getting the write case wrong does not fail loudly: it stores the character
  INTO the handle slot, so the string reads back with length 0 and a malformed
  handle that segfaults at scope exit. riscv32 and arm32 both shipped that and
  fixed it twice — once for the scalar shape, once for a managed string that is
  itself a field or an array element, where the base is a slot address in BOTH
  positions and the read case needs its own load
  (bug-a-riscv32-setlength-on-string-array-element-loses-length). Both shapes
  are handled here from the start, and strop/managed cover both. }
procedure WasmEmitIndex(node: Integer);
var left, lo, elemSize: Integer; isStr, savedLVW: Boolean;
begin
  left := IRA[node];
  lo := IRC[node];
  elemSize := Integer(IRIVal[node]);
  isStr := IRIndexNeedsStrCOW(left, elemSize);
  savedLVW := InLValueWrite;
  WasmEmitValueAs(left, WT_I32, 'array base');
  if WasmBodyBroken then Exit;
  if isStr then
  begin
    if savedLVW and WasmConstRefArg then
      { `Move(s[i], c, 1)`: Move's source is `const` and untyped, so this is
        an address the callee only READS. Cloning here unshared a string that
        is never written, and published the clone into a slot nobody
        releases -- a const parameter's -- so sysutils' Copy (whose body is
        exactly that Move) leaked one block per call on a shared or static
        source. The base is still the slot address, as below; load it.
        bug-a-wasm32-a-const-by-ref-argument-clones-the-string-it-indexes }
      WasmMemOp($28, 'i32.load', 2, 0)
    else if savedLVW then
    begin
      { The base is the slot address in write position for BOTH shapes: IR_LEA
        answers slot-address under the flag, and a FIELD/INDEX base is a slot
        address to begin with. }
      if not WasmCallRtl('PXXStrUnique') then Exit;
    end
    else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
      WasmMemOp($28, 'i32.load', 2, 0);   { slot -> handle }
  end;
  { The INDEX is a READ even when the whole IR_INDEX is a write target:
    `b[Length(b)] := c` otherwise emits Length against the SLOT address rather
    than the handle and stores at a wild offset. Same reset every register
    backend does (ir_codegen_riscv32.inc:1633). }
  InLValueWrite := False;
  WasmEmitValueAs(IRB[node], WT_I32, 'array index');
  InLValueWrite := savedLVW;
  if WasmBodyBroken then Exit;
  if lo <> 0 then
  begin
    WasmI32Const(lo);
    WasmOp($6B, 'i32.sub');
  end;
  if elemSize <> 1 then
  begin
    WasmI32Const(elemSize);
    WasmOp($6C, 'i32.mul');
  end;
  WasmOp($6A, 'i32.add');
end;

{ A field's address: the base address plus a constant byte offset. IRIVal
  carries the offset, which the record layout has already resolved, so there is
  no record-shape knowledge in this backend at all — it is address arithmetic
  that happens to be spelled with a dot. }
procedure WasmEmitField(node: Integer);
begin
  WasmEmitValueAs(IRA[node], WT_I32, 'record base address');
  if WasmBodyBroken then Exit;
  if Integer(IRIVal[node]) <> 0 then
  begin
    WasmI32Const(Integer(IRIVal[node]));
    WasmOp($6A, 'i32.add');
  end;
end;

procedure WasmEmitLoadMem(node: Integer);
var tk: TTypeKind; vt: Byte;
begin
  tk := IntToTypeKind(IRTk[node]);
  if TypeIsFrozenString(tk) then
  begin
    { A frozen string reached through an IR_LOAD_MEM. Its value IS an address,
      so the question is only which one -- and the answer is the WORD AT IRA,
      not IRA itself.

      This arm used to skip the load, on the reading that "a frozen string
      through an address is a string[N] record field, whose value is the
      address". That premise is false and the IR says so: a plain `string[N]`
      field emits `lea; field` and NO load_mem at all, because the field IS the
      string. An IR_LOAD_MEM with a frozen result type is emitted exactly when
      something POINTING at a frozen string had to be read -- `r.NamePtr^` for
      `NamePtr: ^string[N]`, and the same through `p^.NamePtr^` and
      `arr[i].NamePtr^`. So the address arithmetic reached the POINTER's slot,
      and dropping the load handed the compare `@r.NamePtr` where it wanted
      `r.NamePtr`: the pointer value was read as the length and the bytes
      after it as the characters.

      SILENT, which is why it survived: `WriteLn(r.NamePtr^)` prints correctly
      (the write path dereferences), so a program printed the right string and
      compared it wrongly in adjacent statements. Its live consumer was
      typinfo's GetClass, whose body is `entries[i].NamePtr^ = name`.

      Every other backend does exactly this and has no frozen case here at all
      -- riscv32's IR_LOAD_MEM just loads TypeSlotSize(tk) bytes. A pointer is
      i32 on wasm32, hence the plain i32 load. }
    WasmEmitValueAs(IRA[node], WT_I32, 'address of a frozen-string pointer');
    if WasmBodyBroken then Exit;
    WasmMemOp($28, 'i32.load', 2, 0);
    Exit;
  end;
  if not WasmScalarType(tk, vt) then
  begin
    WasmUnsupported('load through a pointer of type '
                    + WasmTypeKindName(tk));
    Exit;
  end;
  WasmEmitValueAs(IRA[node], WT_I32, 'address of a load');
  if WasmBodyBroken then Exit;
  WasmTypeLoad(tk, vt);
end;

procedure WasmEmitStoreMem(node: Integer);
var tk: TTypeKind; vt: Byte; savedLVW: Boolean;
begin
  tk := IntToTypeKind(IRTk[node]);
  if TypeIsFrozenString(tk) then
  begin
    { A frozen string through an ADDRESS — a string[N] record field, or `p^`.
      Capacity comes from the IR node here rather than from a symbol, because
      there is no symbol: the destination is an expression. }
    { The destination is an ADDRESS expression, so the width has to come from
      what that address points at — IRTk[node] is the generic tyString for every
      frozen string and would read 8 for a shortstring field. }
    WasmEmitFrozenStore(False, IRA[node], IRB[node], Integer(IRIVal[node]),
                        IRFrozenKindOfAddr(IRA[node]));
    Exit;
  end;
  if tk = tyAnsiString then
  begin
    { A managed string through an ADDRESS — a record field, an array element.
      Same three steps as through a symbol; only how the slot is reached
      differs. }
    WasmEmitManagedStore(False, IRA[node], IRB[node]);
    Exit;
  end;
  if not WasmScalarType(tk, vt) then
  begin
    WasmUnsupported('store through a pointer of type '
                    + WasmTypeKindName(tk));
    Exit;
  end;
  { ADDRESS FIRST, then the value — wasm's i32.store pops them in that order.
    The register backends evaluate the VALUE first and spill it
    (ir_codegen_riscv32.inc:1710), so the two orders differ. Unobservable
    today, because nothing in Phase 2 can have a side effect: there are no
    calls yet. It becomes observable the moment Phase 4 lands and `p^ := f()`
    can be written, and at that point this needs a scratch local to evaluate
    the value first and keep the register backends' order — not a reshuffle of
    these two lines, which wasm's stack discipline will not allow. }
  savedLVW := InLValueWrite;
  InLValueWrite := True;
  WasmEmitValueAs(IRA[node], WT_I32, 'address of a store');
  InLValueWrite := savedLVW;
  WasmEmitValueAs(IRB[node], vt, 'value of a store');
  if WasmBodyBroken then Exit;
  WasmTypeStore(tk, vt);
end;

{ ===== what a node produces =====

  ONE pure function answers "what type does this node leave on the stack", and
  it is what the emitters return. That is not tidiness — it is the second half
  of the rule stated at WasmEmitNode, and it was learned the same way twice.

  `IRTk[node]` is the IR's own record of a node's type and it is NOT reliably
  populated: a for-loop's bound comparison arrives with an IR_LOAD_SYM whose
  IRTk is tyUnknown while the symbol it loads is plainly an Integer. Register
  backends never notice, because they read a register width rather than a type.
  Reading IRTk here refused every `for` loop in the compiler with "operand type
  in binary operator 67", which is a true statement about IRTk and a false one
  about the program.

  So the answer is taken from the thing that actually determines the value —
  the SYMBOL for a load, the unified operand width for a binop — and IRTk is
  the fallback for nodes whose type is nothing but what the IR recorded. }

function WasmNodeResultType(node: Integer): TTypeKind; forward;

function WasmIsCompare(op: TTokenKind): Boolean;
begin
  WasmIsCompare := (op = tkEq) or (op = tkNeq) or (op = tkLt)
                   or (op = tkLe) or (op = tkGt) or (op = tkGe);
end;

{ This backend has ONE right-shift instruction per width (`shr_u`), because it
  does not implement C's signed `>>` yet — so it folds the IR's two operators
  onto one. tkShrLogical is the logical shift (Pascal `shr`, C `>>` on an
  unsigned operand); tkShr is the arithmetic one. When this backend grows a
  signed `>>`, that fold is the line to delete: emit `shr_s` for tkShr.

  This function used to read `if op = tkIdent then op := tkShr`, duplicating a
  substitution ir.inc also performed, because the IR spelled logical shr as
  Ord(tkIdent). It does not any more (bug-a-shr-reaches-the-ir-spelled-as-
  tkident) — what is left here is this backend's own instruction-set fold, not
  a second arm of anyone else's convention. }
function WasmBinopOp(node: Integer): TTokenKind;
var op: TTokenKind;
begin
  op := TTokenKind(IRC[node]);
  if op = tkShrLogical then op := tkShr;
  WasmBinopOp := op;
end;

{ WHERE this predicate is asked, and why it is not inside a failure arm. What
  it should ANSWER is the note below — this one is about placement.

  One predicate, because two consumers need the same answer and disagreeing is
  how the wrong instruction gets emitted: WasmEmitBinop refuses on it, and
  WasmBinopWidth declines to unify a width on it so WasmNodeResultType falls
  through to the IR's own record
  (tyAnsiString for a concat) rather than reporting the ARITHMETIC width of two
  handles.

  It is asked BEFORE the width oracle, never inside its failure arm. Both
  string kinds are pointer-shaped, so every operator on them has an integer
  instruction that would compile and run — `a = b` is an i32.eq of two
  ADDRESSES, answering "the same buffer" where Pascal asked "the same
  characters" — and the oracle only refuses when it cannot agree on a width.
  `s + 'x'` is a handle and a Char, pointer-sized and ordinal, so it agreed on
  i32 and the guard that lived in the failure arm was never reached:
  `writeln(t + 'x')` lowered to `handle + 120` and passed it to PXXWriteStrMW.
  A refusal that depends on a different check happening to fail is not a
  refusal. }
{ Is this binop a STRING operation — one that has to go through the RTL rather
  than through an instruction?

  The two cases key on different things and that is the whole content of this
  predicate:

    COMPARISON  keys on the OPERANDS. `a = b` yields a Boolean whatever a and
                b are, so the result type says nothing; what makes it a string
                compare is that the things being compared are strings.
    `+`         keys on the RESULT. An operand being a string is NOT enough,
                because a frozen string's VALUE is its address — so
                `frozenString + 8` is ordinary pointer arithmetic, which is
                exactly how `PChar('literal')` lowers (measured: operands
                `String (frozen)` and `Integer`, result `Pointer`). The first
                version of this predicate asked only about operands and
                therefore refused that as "concatenation producing Pointer",
                which is a true statement about one operand and a false one
                about the operation. It made every program passing a string
                literal to a PChar parameter fail — which is most of the PAL.

  Every other operator is not a string operation. There is no string `-`, `*`
  or `and`, and claiming one would route an arithmetic node into
  WasmEmitStrBinop, which refuses by name rather than mis-lowering — a loud
  failure, but a failure on correct code.

  This is the same defect as the guard slice 2 fixed, in the opposite
  direction. There, a string operation was not recognised because an unrelated
  check happened to succeed first; here, a non-string operation IS recognised
  because a related check happens to be true of one operand. Both come from
  asking a question about the pieces instead of about the operation. }
{ THE TYPE A COMPARISON SEES for one operand, which is not the type its VALUE
  has.

  WasmNodeResultType answers about the value a node produces, and a frozen
  string's value IS an address — so for IR_LEA / IR_FIELD / IR_INDEX it says
  tyPointer, and for the IR_LOAD_SYM of a `p^` it says what the POINTER
  symbol's type is. Both are right about the value and wrong about the
  comparison. `a = b` on two `string[8]` variables lowers to two LEAs, so the
  predicate below saw two pointers and emitted an i32.eq of two ADDRESSES: the
  failure the note above describes in the abstract, reached through the operand
  SHAPE rather than through the operator.

  Four wrong answers came out of that one question, and no single expected row
  catches them: FALSE for two equal strings, TRUE for `a = a` (the addresses
  ARE equal), TRUE for `a < b` with a and b equal, and — the one that hid the
  rest — TRUE for `p^ = a` when p happens to point AT a, which is what a repro
  writes.

  So this asks the IR's own tag, which is the only thing here that carries the
  distinction: `a` lowers to a LEA tagged tyString and `@a` to a LEA tagged
  tyPointer over the SAME symbol, and `p^` to a LOAD_SYM tagged tyString where
  `p` alone is tagged tyPointer. Reading the SYMBOL instead is what
  WasmStrTypeOf does — correctly, because it wants a prefix WIDTH — and it
  cannot tell those pairs apart; asking it here would turn `@a = @b` into a
  comparison of characters. Only a tag that already NAMES a string widens the
  answer, so this can classify nothing as a string that the IR did not. }
function WasmCompareOperandType(node: Integer): TTypeKind;
var tag: TTypeKind;
begin
  WasmCompareOperandType := WasmNodeResultType(node);
  if node < 0 then Exit;
  tag := IntToTypeKind(IRTk[node]);
  { THE TAG WINS IN BOTH DIRECTIONS WHEN IT IS SET, and it used to win in only
    one. Letting it WIDEN a pointer to a string is what makes `p^ = b` a string
    compare; refusing to let it NARROW is what made `Pointer(s) = nil` one, for
    `s: AnsiString`. There the IR_LOAD_SYM's tag is tyPointer -- the cast, which
    is the whole content of the expression -- and WasmNodeResultType answers
    from the SYMBOL, which is still an AnsiString and is answering a question
    nobody asked. The result was `string operand of type QWord` (WasmStrParts
    handed the nil literal) and `` `=` on strings ``, i.e. a pointer comparison
    refused as a string one. Measured in lib_base64's `pystr_is_none`, which is
    `Result := Pointer(s) = nil` and is how every NilPy `is None` test is
    answered.

    Nine shapes were dumped before this changed, and the tag is right in every
    one: `a = b` on AnsiStrings tags both loads tyAnsiString; on `string[8]`
    both LEAs tyString; `p^ = b` tags the load tyString over a tyPointer
    symbol; `@a = @b` tags both LEAs tyPointer; a CALL returning AnsiString
    tags tyAnsiString though its node kind would answer from the callee; a
    concat binop, a record FIELD, an open-array ELEMENT and a string literal
    all carry their own kind. So this is not a narrowing special case bolted
    beside a widening one -- it is the same rule the widening was already
    reaching for, stated once.

    tyUnknown still falls back, because an unset tag is not a claim. }
  if tag <> tyUnknown then WasmCompareOperandType := tag;
end;

function WasmBinopIsString(node: Integer): Boolean;
var op: TTokenKind; rtk: TTypeKind;
begin
  op := WasmBinopOp(node);
  rtk := IntToTypeKind(IRTk[node]);
  if WasmIsCompare(op) then
    WasmBinopIsString :=
      TypeIsFrozenString(WasmCompareOperandType(IRA[node]))
      or TypeIsFrozenString(WasmCompareOperandType(IRB[node]))
      or (WasmCompareOperandType(IRA[node]) = tyAnsiString)
      or (WasmCompareOperandType(IRB[node]) = tyAnsiString)
  else if op = tkPlus then
    WasmBinopIsString := (rtk = tyAnsiString) or TypeIsFrozenString(rtk)
  else
    WasmBinopIsString := False;
end;

{ Pure: the single width both operands are brought to, and its signedness.
  Shared by the planner and the type oracle so the two cannot disagree about
  what a binop yields. }
function WasmBinopWidth(node: Integer; var want: Byte; var sgn: Boolean): Boolean;
var tkA, tkB, tkN: TTypeKind; vtA, vtB, vtN: Byte; wantSz: Integer;
begin
  WasmBinopWidth := False;
  if WasmBinopIsString(node) then Exit;
  tkA := WasmNodeResultType(IRA[node]);
  tkB := WasmNodeResultType(IRB[node]);
  { A FROZEN string is not a scalar type, but its VALUE in an expression is its
    ADDRESS — that is what WasmEmitValueAs already produces for one, and what
    makes `PChar('lit')` lower as `bufferAddress + 8`. So it unifies as an i32
    here rather than declining the whole binop. Only the arithmetic reaches
    this point: a string CONCAT or COMPARE was taken by WasmBinopIsString
    above, so the remaining uses of a frozen operand are pointer arithmetic. }
  if TypeIsFrozenString(tkA) then vtA := WT_I32
  else if not WasmScalarType(tkA, vtA) then Exit;
  if TypeIsFrozenString(tkB) then vtB := WT_I32
  else if not WasmScalarType(tkB, vtB) then Exit;
  { The node's own recorded type joins the unification when it HAS one. It can
    only widen the result (WasmUnify never narrows), and it is there to stop a
    plan that would truncate a value the IR expects whole. When it is unset —
    which happens — dropping it is right: the operands alone already say what
    the arithmetic is. }
  if not WasmScalarType(IntToTypeKind(IRTk[node]), vtN) then vtN := vtA;
  want := WasmUnify(WasmUnify(vtA, vtB), vtN);

  { SIGNEDNESS COMES FROM THE FRONTEND'S RECORDED RESULT TYPE WHERE THERE IS
    ONE, AND FROM C's CONVERSION RULE OVER THE OPERANDS WHERE THERE IS NOT.
    Until 2026-09-19 this line was `TypeSigned(tkA) or TypeSigned(tkB)` alone
    -- signed if EITHER operand is signed -- and that is viral in the
    direction that produces wrong answers silently.

    Measured: `printf("%llu", 18446744073709551615ULL)` on wasm32 printed `/`,
    ONE character, and %llu of 1e19 printed sixteen bytes of punctuation, while
    x86-64, i386, arm32, riscv32 and aarch64 all matched gcc exactly. Values
    below 2^63 were right, which is the tell -- `/` is '0' minus one, a digit
    loop running negative. Not one i64.div_u or i64.rem_u existed anywhere in a
    hosted wasm32 module.

    THE CHAIN IS WHY IT SURVIVED, because nothing in __crtl_utoa looks signed.
    Its `v % (unsigned long)base` lowers the cast as `base and $FFFFFFFF`,
    whose mask constant is typed tyInt64; that `and` then reported itself
    SIGNED through WasmNodeResultType's IR_BINOP arm -- which answers
    WasmRepType(want, sgn) using this very function -- and the `%` above it saw
    one unsigned operand and one "signed" one and chose i64.rem_s. A provably
    non-negative zero-extension had acquired a sign on the way up. The IR had
    it right the whole time: that node's own IRTk is tyUInt32.

    SO ASK THE IR FIRST. The frontend is what applied C's usual arithmetic
    conversions, and IRTk is where it wrote the answer down; re-deriving one
    from the operands is a second opinion that can only disagree. The width
    guard is there because IRTk is sometimes NARROWER than the operation the
    unify above settled on (that same `or 0` node is tyUInt32 on an i64
    operation), and a narrower type says nothing about the wider op's sign.

    COMPARES ARE EXCLUDED, and forgetting that turns `-7 < 3` into lt_u. A
    comparison's recorded type is tyBoolean, which is not a signed type, so
    trusting it here would make every signed comparison unsigned -- a whole
    class broken to fix one. Their sign has to come from the operands.

    THE OPERAND FALLBACK IS C's RULE AND NOT `and`. Flipping the original to
    `TypeSigned(tkA) and TypeSigned(tkB)` fixes %llu and breaks `-7 div
    someWord`: a Word is unsigned, so the division goes unsigned and -7 becomes
    four billion. C says the same -- a narrow unsigned promotes to signed int
    and does NOT make the operation unsigned -- so only an operand as wide as
    the operation can carry its unsignedness across. TypeSlotSize is asked
    rather than the wasm value type, because WasmScalarType maps a 2-byte Word
    to WT_I32 and that mapping would make every narrow unsigned look
    full-width. }
  sgn := TypeSigned(tkA) or TypeSigned(tkB);
  if (want = WT_I32) or (want = WT_I64) then
  begin
    if want = WT_I64 then wantSz := 8 else wantSz := 4;
    if (not TypeSigned(tkA)) and (TypeSlotSize(tkA) = wantSz) then sgn := False;
    if (not TypeSigned(tkB)) and (TypeSlotSize(tkB) = wantSz) then sgn := False;
    tkN := IntToTypeKind(IRTk[node]);
    if (not WasmIsCompare(WasmBinopOp(node)))
       and (KindIsWord(tkN) or TypeIsPointerSized(tkN))
       and (TypeSlotSize(tkN) = wantSz) then
      sgn := TypeSigned(tkN);
  end;
  WasmBinopWidth := True;
end;

{ A representative Pascal type for a wasm value type. Only its WIDTH and SIGN
  are ever read back — this is how a computed value carries enough of itself to
  be coerced again by whatever consumes it. }
function WasmRepType(vt: Byte; sgn: Boolean): TTypeKind;
begin
  if vt = WT_F32 then WasmRepType := tySingle
  else if vt = WT_F64 then WasmRepType := tyDouble
  else if vt = WT_I64 then
  begin
    if sgn then WasmRepType := tyInt64 else WasmRepType := tyUInt64;
  end
  else
  begin
    if sgn then WasmRepType := tyInt32 else WasmRepType := tyUInt32;
  end;
end;

{ A builtin IR_CALL's result type, for the oracle. Same rule as everywhere
  else: it is what the emitter PRODUCES, so a cast answers its cast type and
  Trunc/Round answers Int64 — never IRTk, which for these nodes records the
  frontend's intent rather than the emitted width. }
function WasmBuiltinResultType(node: Integer): TTypeKind; forward;

{ The oracle's body, now that WasmRepType exists. Every emitter's declared
  result is this function, so an emitter cannot report a type it did not
  produce. }
function WasmNodeResultType(node: Integer): TTypeKind;
var want: Byte; sgn: Boolean;
begin
  WasmNodeResultType := tyInt32;
  if node < 0 then Exit;
  case IRKind[node] of
    { A load's type is the SYMBOL's — the one place it is certainly right. }
    IR_LOAD_SYM      : WasmNodeResultType := Syms[IRA[node]].TypeKind;
    IR_LEA, IR_FIELD,
    IR_INDEX         : WasmNodeResultType := tyPointer;
    { A call's type is the CALLEE's declared result, which is the same place
      the signature came from. IRTk would usually agree and has no reason to be
      the authority. }
    IR_CALL          : if (IRA[node] >= 0) and (IRA[node] < MAX_PROCS) then
                         WasmNodeResultType := Procs[IRA[node]].RetType
                       else
                         WasmNodeResultType := WasmBuiltinResultType(node);
    { Same rule for the indirect forms — the type comes from the SIGNATURE, and
      the signature is where the call's shape came from. They differ only in
      which field holds the proc: IRIVal for an indirect call, IRC for a
      virtual one. A table index is a pointer-sized value, nothing more. }
    IR_CALL_IND      : if (Integer(IRIVal[node]) >= 0)
                          and (Integer(IRIVal[node]) < MAX_PROCS) then
                         WasmNodeResultType := Procs[Integer(IRIVal[node])].RetType
                       else
                         WasmNodeResultType := IntToTypeKind(IRTk[node]);
    IR_VIRTUAL_CALL  : if (IRC[node] >= 0) and (IRC[node] < MAX_PROCS) then
                         WasmNodeResultType := Procs[IRC[node]].RetType
                       else
                         WasmNodeResultType := IntToTypeKind(IRTk[node]);
    IR_PROCADDR      : WasmNodeResultType := tyPointer;
    { A metaclass value is the ADDRESS of the class's RTTI blob. }
    IR_CLASSREF      : WasmNodeResultType := tyPointer;
    { And so is every generic data reference: IRTk already records tyPointer at
      each of the nine sites that build one, but stating it here keeps the row
      beside its siblings rather than depending on nine agreeing. }
    IR_CONST_DATA    : WasmNodeResultType := tyPointer;
    { And a VMT address is an address too. Both rows are here rather than
      falling through to the IR's own tk, because IR_VMTADDR records tyPointer
      already and the day it does not is the day this reads a class index as a
      type kind. }
    IR_VMTADDR       : WasmNodeResultType := tyPointer;
    IR_BINOP :
      if WasmIsCompare(WasmBinopOp(node)) then
        WasmNodeResultType := tyBoolean
      else if WasmBinopWidth(node, want, sgn) then
        WasmNodeResultType := WasmRepType(want, sgn)
      else
        WasmNodeResultType := IntToTypeKind(IRTk[node]);
  else
    { Constants, loads through a pointer, unaries: the IR's record is all there
      is, and for these it is populated. }
    WasmNodeResultType := IntToTypeKind(IRTk[node]);
  end;
end;

procedure WasmEmitBinop(node: Integer);
var
  op: TTokenKind;
  want: Byte;
  sgn: Boolean;
  what: AnsiString;
begin
  op := WasmBinopOp(node);
  what := 'binary operator ' + WasmBinopName(op);

  { STRINGS FIRST — see WasmBinopIsString for why this cannot live inside the
    width oracle's failure arm. }
  if WasmBinopIsString(node) then
  begin
    if WasmEmitStrBinop(node, op) then Exit;
    WasmUnsupported('`' + WasmBinopName(op) + '` on strings');
    Exit;
  end;

  { SET MEMBERSHIP BEFORE THE WIDTH ORACLE, because there is no one width to
    bring the operands to: the left is an ordinal and the right is the ADDRESS
    of a 32-byte mask, and unifying them is exactly the wrong question. Asking
    it anyway is what produced `binary operator operator 99` -- the oracle
    failing on a pair it should never have been shown.

    `x in [a, b]` over an ALL-CONSTANT literal does not come here; it is folded
    into SPECIAL_IN and WasmEmitSetIn compares the value against each range.
    This is the general one -- a set variable, an expression, a non-constant
    member -- and it is what test_cross_sets needs. }
  if op = tkIn then
  begin
    WasmEmitSetMember(node);
    Exit;
  end;

  if not WasmBinopWidth(node, want, sgn) then
  begin
    { Name the operand TYPES and the IR KINDS. "operand type in binary
      operator 67" says a comparison was refused and nothing about which side
      or why; with both named the report is a diagnosis rather than a pointer
      to one. }
    WasmUnsupported(what + ': operand types '
                    + WasmTypeKindName(WasmNodeResultType(IRA[node])) + '/'
                    + WasmTypeKindName(WasmNodeResultType(IRB[node]))
                    + ', IR kinds ' + WasmIntStr(IRKind[IRA[node]]) + '/'
                    + WasmIntStr(IRKind[IRB[node]]));
    Exit;
  end;

  { Both operands are brought to ONE width before the instruction, because wasm
    has no mixed-width arithmetic at all. }
  WasmEmitValueAs(IRA[node], want, what);
  WasmEmitValueAs(IRB[node], want, what);
  if WasmBodyBroken then Exit;

  { Pascal `div` and `mod` lower to wasm div_s/rem_s, which TRAP on a zero
    divisor and on the INT_MIN div -1 overflow rather than raising. A trap is
    not a catchable Pascal exception, so the checked forms must arrive with the
    IR's own pre-check in front of them — removing that pre-check is a SEMANTIC
    change, not an optimisation (phase2-shadow-stack.md). }
  if (want = WT_F32) or (want = WT_F64) then
    WasmFloatBinop(op, want = WT_F64, what)
  else if (IRIVal[node] = 1) and (want = WT_I64) and ((op = tkPlus) or (op = tkMinus)) then
    WasmCheckedAddSub(op, sgn)
  else
    WasmIntBinop(op, want = WT_I64, sgn, what);
end;

{ ===== unary operators =====

  wasm has no integer negate and no integer complement: both are spelled as an
  arithmetic identity, which is why the operand order below matters. `0 - x`
  needs the zero pushed FIRST, so the constant is emitted before the operand —
  the opposite of every other emitter here, and the kind of thing that produces
  a sign-flipped answer rather than a validation failure if it is got wrong.
  Floats do have f32.neg/f64.neg, and they are not `0.0 - x`: they flip the
  sign bit, so they negate zero and NaN correctly where the subtraction would
  not. }

procedure WasmEmitUnary(node: Integer; isNeg: Boolean);
var got: TTypeKind; vt: Byte;
begin
  got := IntToTypeKind(IRTk[node]);
  if not WasmScalarType(got, vt) then
  begin
    WasmUnsupported('unary operand type ' + WasmIntStr(IRTk[node]));
    Exit;
  end;
  if isNeg and ((vt = WT_F32) or (vt = WT_F64)) then
  begin
    WasmEmitValueAs(IRA[node], vt, 'negation');
    if vt = WT_F32 then WasmOp($8C, 'f32.neg') else WasmOp($9A, 'f64.neg');
  end
  else if isNeg then
  begin
    if vt = WT_I64 then WasmI64Const(0) else WasmI32Const(0);
    WasmEmitValueAs(IRA[node], vt, 'negation');
    if vt = WT_I64 then WasmOp($7D, 'i64.sub') else WasmOp($6B, 'i32.sub');
  end
  else if got = tyBoolean then
  begin
    { `not` on a Boolean is a logical inversion, and eqz is exactly that for
      the 0/1 the comparisons produce — but ONLY for 0/1. It answers 0 for any
      other non-zero byte, where Pascal's `not` would answer a complement, so
      this arm is correct precisely because a Boolean slot in this dialect is
      never anything else. }
    WasmEmitValueAs(IRA[node], vt, 'not');
    if vt = WT_I64 then WasmOp($50, 'i64.eqz') else WasmOp($45, 'i32.eqz');
  end
  else if (vt = WT_F32) or (vt = WT_F64) then
  begin
    WasmUnsupported('bitwise not on a float');
    Exit;
  end
  else
  begin
    WasmEmitValueAs(IRA[node], vt, 'not');
    if vt = WT_I64 then
    begin
      WasmI64Const(-1); WasmOp($85, 'i64.xor');
    end
    else
    begin
      WasmI32Const(-1); WasmOp($73, 'i32.xor');
    end;
  end;
end;

procedure WasmEmitConstInt(node: Integer);
var vt: Byte; bits: Int64; d: Double; f: Single; sbits: Int32;
begin
  if not WasmNodeType(node, vt) then
  begin
    WasmUnsupported('integer constant of type ' + WasmIntStr(IRTk[node]));
    Exit;
  end;
  if vt = WT_I64 then WasmI64Const(IRIVal[node])
  else if vt = WT_I32 then WasmI32Const(WasmWrap32(IRIVal[node]))
  else if vt = WT_F64 then
  begin
    { IRIVal holds the RAW IEEE bit pattern — that is why every register
      backend loads a float constant with its integer immediate loader — so the
      value crosses into the float domain by reinterpretation, not conversion.

      Reinterpret rather than `f64.const`, whose immediate is eight raw IEEE
      bytes. Not because the binary is harder (it is easier) but because the
      TEXT is: a .wat `f64.const` needs the double printed back as a literal
      that reparses to the identical bits, and this file's oracle compares the
      two modules. An integer and a reinterpret print exactly, in both. }
    WasmI64Const(IRIVal[node]);
    WasmOp($BF, 'f64.reinterpret_i64');
  end
  else if vt = WT_F32 then
  begin
    { IRIVal is the DOUBLE's bits here too, as on every backend: `2.5f` was the
      low half of them, 0. bug-c-wasm32-float-literals-are-zero }
    bits := IRIVal[node];
    Move(bits, d, 8);
    f := d;
    Move(f, sbits, 4);
    WasmI32Const(sbits);
    WasmOp($BE, 'f32.reinterpret_i32');
  end
  else
    WasmUnsupported('constant of value type ' + WasmIntStr(vt)
                    + ' (Pascal type ' + WasmIntStr(IRTk[node]) + ')');
end;

{ A dynamic-array level: IRA is the address of the slot holding the handle, so
  the value is one load from it. Recursion up the chain is free — IRA is itself
  an IR_DYNUNIQUE or an element address. }
procedure WasmEmitDynUnique(node: Integer);
begin
  WasmEmitValueAs(IRA[node], WT_I32, 'dynamic-array level');
  if WasmBodyBroken then Exit;
  WasmMemOp($28, 'i32.load', 2, 0);
end;

{ SetLength on a NESTED dynamic-array target — `SetLength(m[0], n)`, a row
  behind a field, or an element. The root-symbol case never reaches here: it is
  a -102 builtin and takes the flat path above.

  Same RTL routine as that path, PXXDynSetLen(slotAddr, n, desc), and the same
  slot-not-handle rule. The DESCRIPTOR is the one difference and it is the
  whole reason this arm cannot reuse GetOrAllocSymRTTI: a nested row has the
  same base element type as its symbol but ONE FEWER DIMENSION, so the
  symbol's descriptor claims depth 2 and an 8-byte pointer stride. Handing that
  to PXXDynSetLen allocates and strides as if the row held handles — riscv32
  shipped that exact bug. GetOrAllocNodeDynDesc reads the NODE's own depth and
  element metadata, which is what IR_SETLEN_DYN carries them for. }
procedure WasmEmitSetLenDyn(node: Integer);
begin
  { PXXDynSetLen needs the SLOT, never the handle, and the two ways this node's
    target is spelled reach it differently — which is the whole correctness of
    the arm rather than a detail.

    `SetLength(m, 3)` on an `array of array of Integer` lowers to
    `setlen_dyn(LEA m, 3)`, and IR_LEA on a dynamic array AUTO-LOADS: it yields
    the data pointer. PXXDynSetLen reads `arrSlot = nil` as "nothing to do", so
    a fresh array's nil handle makes SetLength silently succeed and change
    nothing — `Length(m)` then answers 0 with every body lowered, the module
    valid, and no diagnostic anywhere. Measured here, not inherited: the first
    version of this arm did exactly that.

    InLValueWrite does NOT rescue it, and that is worth stating because it is
    the obvious fix and it is wrong. The flag is consulted by IR_LEA's MANAGED
    STRING arm; the dyn-array arm loads unconditionally, deliberately, because
    every other consumer of a dyn array's LEA — including a write target like
    `a[0] := 5`, which indexes into the data — wants the data pointer. Setting
    the flag changes nothing here and would suggest a mechanism that is not
    running. So this bypasses the node, exactly as the -102 root arm does.

    A NESTED target (`SetLength(m[0], n)`) needs no such care: it arrives as an
    IR_INDEX or IR_FIELD, whose value already IS the address of the slot
    holding the inner handle. Only the whole-symbol spelling auto-loads. }
  if (IRKind[IRA[node]] = IR_LEA) and (IRA[IRA[node]] >= 0) then
    WasmDynSetLenSlotAddr(IRA[IRA[node]])
  else
    WasmEmitValueAs(IRA[node], WT_I32, 'SetLength target slot');
  WasmEmitValueAs(IRB[node], WT_I32, 'SetLength count');
  if WasmBodyBroken then Exit;
  WasmDataAddr(GetOrAllocNodeDynDesc(node));
  WasmCallRtl('PXXDynSetLen');
end;

{ Emit a value node. The return is the Pascal type of what was ACTUALLY left on
  the operand stack, which is not always the type the IR recorded on the node —
  and where they differ, what was emitted is the one that has to be believed.
  Reading IRTk instead would make the coercion layer consult a second source of
  truth about a value it did not produce. }
function WasmEmitNode(node: Integer): TTypeKind;
begin
  WasmEmitNode := tyInt32;
  if WasmBodyBroken then Exit;
  if node < 0 then begin WasmUnsupported('null node reference'); Exit; end;
  WasmEmitNode := WasmNodeResultType(node);
  case IRKind[node] of
    IR_CONST_INT : WasmEmitConstInt(node);
    IR_LOAD_SYM  : WasmEmitLoadSym(IRA[node]);
    IR_BINOP     : WasmEmitBinop(node);
    IR_CALL      : WasmEmitCall(node, False);
    IR_LEA       : WasmEmitLea(node);
    { The RAW slot address, unconditionally — never WasmEmitLea, whose by-ref
      auto-deref would hand back the CALLER's address for a var parameter.
      That is the whole distinction between the two ops (defs.inc:748), and
      the stackless save/restore path depends on it: it writes a by-ref
      param's own slot. WasmSlotAddr is already exactly this. }
    IR_SLOTADDR  : WasmSlotAddr(IRA[node]);
    { ONE deref, in read and write mode alike. The name is historical: this
      node used to clone-if-shared on a write, implementing nested
      copy-on-write, and defs.inc:747 STILL DESCRIBES THAT ("Write mode:
      clone-if-shared then load"). It stopped being true when
      decide-dynamic-array-value-vs-reference-semantics settled on matching
      FPC, where a dynamic array is a reference type all the way down, and
      x86-64's arm says so at ir_codegen.inc:5328. Implementing what defs.inc
      says rather than what the backends do would have made this target the
      only one with value semantics at depth.

      So there is no InLValueWrite consultation here on purpose: the two modes
      are the same operation now, and branching on a distinction that no longer
      exists is how it comes back. }
    IR_DYNUNIQUE : WasmEmitDynUnique(node);
    IR_CONST_STR : WasmEmitConstStr(node);
    IR_INDEX     : WasmEmitIndex(node);
    IR_FIELD     : WasmEmitField(node);
    IR_LOAD_MEM  : WasmEmitLoadMem(node);
    IR_NEG       : WasmEmitUnary(node, True);
    IR_NOT       : WasmEmitUnary(node, False);
    IR_PROCADDR  : WasmEmitProcAddr(node);
    IR_CLASSREF  : WasmEmitClassRef(node);
    { A generic data-reference constant, and the two halves of IRIVal mean
      different things. A NON-NEGATIVE value is already a Data[] offset -- an
      interned GUID blob is the case that reaches here -- and needs only the
      data base added. A NEGATIVE value is a sentinel for an address EmitRTTI
      and friends have not produced yet, so it goes through the same late cell
      every record descriptor uses; this backend has no code->data relocation
      to carry it and never will.

      This op was the largest remaining wasm32 gap after the syscall work: a
      body containing one was refused outright (`value IR op 68`), which is what
      `p := TypeInfo(TEnum)` costs on this target. }
    IR_CONST_DATA:
      if IRIVal[node] >= 0 then
        WasmDataAddr(Integer(IRIVal[node]))
      else
        WasmLateDataAddr(Integer(IRIVal[node]));
    { The class's VMT address -- the per-class identity stored at [instance+0],
      which is what `is` and `as` compare against.

      A DIRECT WasmDataAddr, not the descriptor-cell indirection WasmEmitClassRef
      needs, and the difference is WHEN the offset exists rather than a choice.
      UClsRTTIOff is populated by EmitRTTI, which runs after every body is
      emitted, so a metaclass value has to be reached through a Data[] cell
      resolved later. UClsVMTOffset is final BEFORE bodies are emitted -- this
      file already relies on that, stamping [Self+0] with exactly this
      expression in WasmEmitGetMem -- so the address is a constant here and the
      indirection would buy nothing. Same expression the four register 32-bit
      backends emit (ir_codegen386.inc's IR_VMTADDR is the closest twin). }
    IR_VMTADDR   : WasmDataAddr(UClsVMTOffset[IRA[node]]);
    { The two whole-module tables. Without these arms a body reached by
      `GetClass`, `TypeInfo`, streaming, LFM or `class of` refused as
      `value IR op 32` -- and lib/rtl/typinfo.pas is itself such a body,
      so a wasm32 program that so much as USES typinfo died before its own
      code. Same sentence riscv32's arm carries; same fix, one indirection
      further because wasm32 cannot relocate into code. }
    { The two whole-module tables, through the SAME cell table as everything
      else late-resolved -- they carry the sentinels -100 and -101 on the
      register backends, and those are keys like any other. They used to have a
      hand-rolled cell each and a `var cell` allocator that duplicated
      WasmLateDataCellFor's body; what made them look like a separate mechanism
      was not the allocation but the VERDICT ON AN EMPTY CELL, and that now
      comes from ResolveDataRefSentinel's DATAREF_DROP rather than from a second
      code path. A module with no classes and no resources reads nil here, which
      is the documented answer and not a defect. }
    IR_RTTI_REG  : WasmLateDataAddr(-100);
    IR_RESOURCES : WasmLateDataAddr(-101);
    IR_CALL_IND  : WasmEmitCallInd(node, False);
    IR_VIRTUAL_CALL : WasmEmitVirtualCall(node, False);
    IR_ATOMIC    : WasmEmitAtomic(node);
    { Both leave a variant slot ADDRESS on the stack, so both answer tyPointer
      rather than whatever WasmNodeResultType made of a tyVariant node -- an
      i32 to every consumer, which is what a 32-bit address is. }
    IR_SET_LIT   : WasmEmitSetLit(node);
    IR_SET_BINOP : WasmEmitSetBinop(node);
    IR_SET_CMP   : WasmEmitSetCmp(node);
    IR_VAR_BOX   : begin WasmEmitVarBox(node); WasmEmitNode := tyPointer; end;
    IR_VAR_BINOP : begin
                     WasmEmitVarBinop(node);
                     if IntToTypeKind(IRTk[node]) = tyBoolean then
                       WasmEmitNode := tyBoolean
                     else
                       WasmEmitNode := tyPointer;
                   end;
  else
    WasmUnsupported('value IR op ' + WasmIntStr(IRKind[node]));
  end;
end;

{ ===== proc signatures and direct calls =====

  One function computes a proc's wasm signature and one map holds its function
  slot, and BOTH are shared by the body emitter and every call site. That is
  not economy: a caller and a callee that derive the shape separately can
  disagree, and wasm's answer to a disagreement is a validation failure at the
  call, which points at the caller rather than at whichever of the two got it
  wrong. }

{ A parameter's wasm type. A `var`/`out` parameter and an array parameter are
  ADDRESSES, whatever they are declared as — so `var x: Int64` is an i32
  parameter, not an i64 one. Taking the declared type here would give an i64
  parameter whose caller passes a pointer, and the slot store would be an
  i64.store of an i32: loud, but loud at the wrong place and for the wrong
  reason. }
function WasmParamValType(p, i: Integer; var vt: Byte): Boolean;
begin
  { THE ORACLE ANSWERS THIS, not a flag test written out here. abi.inc's opening
    note names the exact shape it exists to stop — a `Syms[...].IsRef or` chain
    inside an ir_codegen file — and the chain this replaced was one, reading
    Procs[p].Params[i].IsRef. It was also WRONG in a way the oracle is not: a
    frozen-string value parameter is passed as the address of a buffer on every
    target, and the flag that says so lives on the parameter's SYMBOL, not on
    the proc's declaration record. So `const x: ShortString` came back with no
    wasm value type at all and both the callee and every call site went
    unreachable — a missing convention reported as a missing type. }
  if ABIParamSlotIsPointer(Procs[p].Params[i].TypeKind,
                           Procs[p].Params[i].IsRef,
                           Procs[p].Params[i].IsArray)
     or TypeIsFrozenString(Procs[p].Params[i].TypeKind)
     or (Procs[p].Params[i].TypeKind = tySet) then
  begin
    vt := WT_I32;
    WasmParamValType := True;
  end
  else
    WasmParamValType := WasmScalarType(Procs[p].Params[i].TypeKind, vt);
end;

{ Local index of the trailing hidden-destination parameter in the body being
  emitted, or -1 when this body does not return an aggregate. }
var
  WasmRetDestLocal: Integer;
  WasmVaAreaLocal: Integer;   { C variadic on wasm32: the local index of the trailing i32 the CALLER hands over, pointing at the marshalled variadic area. -1 when this body is not variadic. Sits between the declared parameters and $retdest, so a declared parameter's index is still its own -- see WasmSigForProcSelf, which reserves the slots in that same order. }

function WasmProcResult(p: Integer; var vt: Byte): Boolean;
begin
  WasmProcResult := WasmScalarType(Procs[p].RetType, vt);
end;

{ The type index for proc p, with `nSelf` leading i32 SELF parameters that p's
  own declaration does not carry. Records a refusal — against whatever body is
  currently being emitted — for any part of the signature wasm cannot express,
  and substitutes a placeholder so the module stays well-formed: the body will
  be `unreachable`, which is polymorphic and validates against any signature.

  nSelf IS 0 FOR EVERY ORDINARY CALL AND 1 FOR A CALL THROUGH A METHOD POINTER.
  A `procedure(x: Integer) of object` value is a {Code, Data} pair, and the
  SIGNATURE proc records only the DECLARED parameters — ir.inc says exactly
  that where it builds the node: *IRC = extra leading Self args: 0 for a plain
  proc pointer, 1 for a method pointer*. The register backends never had to
  read it, because nothing there checks a call site against a type; they push
  Self and go. wasm does check: the type index at a `call_indirect` must EQUAL
  the type of the table element, and the table element is the real METHOD,
  whose Params[0] IS Self. So building the call-site type from the signature
  proc alone gave a type one parameter short, and the argument loop refused
  first, with `passes more than its N parameters` — the caller-side report
  WasmEmitIndArgs's own header note predicts for exactly this disagreement.

  Self is i32 because a method pointer's Data field is a pointer on every
  target; the table element's Params[0] reaches WT_I32 through
  WasmParamValType by the same route, so the two sides agree by construction
  rather than by two hand-written i32s that could drift. }
{ a signature's parameters: a self and the declared ones (MAX_PROC_PARAMS
  bounds both together), the C variadic area, a hidden result destination.
  Was 32, below what the frontend accepts, so a 40-parameter C function built
  a module whose callers pushed more than its type declared. Here and not in
  wasmenc.inc, which test/wasm/wasmenc_selftest.pas compiles without defs.inc.
  bug-wasm-a-call-past-32-parameters-and-an-indirect-variadic-call-build-a-broken-module }
const WASM_MAX_SIG_PARAMS = MAX_PROC_PARAMS + 3;

function WasmSigForProcSelf(p, nSelf: Integer): Integer;
var
  i, nDecl, nParams, nRes: Integer;
  ptypes: array[0..WASM_MAX_SIG_PARAMS - 1] of Byte;   { a self, the params, the variadic area, a hidden dest }
  rtypes: array[0..0] of Byte;
begin
  nParams := Procs[p].ParamCount + nSelf;
  if nParams > WASM_MAX_SIG_PARAMS - 2 then
  begin
    WasmUnsupported(Procs[p].Name + ' has more parameters than a wasm signature here holds');
    nParams := WASM_MAX_SIG_PARAMS - 2;
  end;
  for i := 0 to nSelf - 1 do
    if i < nParams then ptypes[i] := WT_I32;
  nDecl := nParams - nSelf;
  for i := 0 to nDecl - 1 do
    if not WasmParamValType(p, i, ptypes[nSelf + i]) then
    begin
      ptypes[nSelf + i] := WT_I32;
      WasmUnsupported('parameter ' + Procs[p].Params[i].Name + ' of '
                      + Procs[p].Name + ' has no wasm value type');
    end;
  { A C VARIADIC FUNCTION TAKES ONE MORE PARAMETER THAN IT DECLARES, and that
    is this target's whole variadic convention. Every register target lets the
    callee FIND its variadic tail -- spill the argument registers, anchor at
    the incoming frame. wasm32 has no argument registers and no addressable
    incoming frame, so the tail cannot be found; it is HANDED over, as an i32
    pointing at an area the caller marshalled into linear memory.

    RESERVED BEFORE the hidden aggregate destination, so a variadic function's
    area is always at index ParamCount exactly -- the caller, the callee's
    entry store and the local numbering all compute it the same way without
    anyone having to ask whether a hidden destination is also present. The
    destination keeps its "trailing" property relative to everything declared,
    which is what its own note is about.

    We own both ends, so the layout is ours: packed 4-byte slots, an 8-byte
    scalar taking two, no 8-byte alignment -- exactly what
    __pxx_va_arg_cross32 already walks for i386-cdecl, whose reg-save area is
    also empty. That reuse is the reason this target needs no new reader.
    bug-c-hosted-c-on-wasm32-needs-environ-and-va-arg-so-stdio-programs-still-refuse }
  if ProcVariadic[p] then
  begin
    if nParams < WASM_MAX_SIG_PARAMS then
    begin
      ptypes[nParams] := WT_I32;
      Inc(nParams);
    end
    else
      WasmUnsupported(Procs[p].Name + ' has no room for the variadic area'
                      + ' parameter (signature limit)');
  end;
  nRes := 0;
  if Procs[p].IsFunc then
  begin
    nRes := 1;
    { An aggregate result travels the way every other backend sends it: the
      CALLER allocates the destination and the callee fills it. On a register
      target the pointer rides in a spare register (x8 on aarch64, r10 on
      x86-64); wasm has no spare register, and no way to invent one, so it
      rides as a TRAILING PARAMETER. Trailing rather than leading because the
      declared parameters keep their indices that way — the body homes
      parameter i from local i, and a leading dest would shift every one of
      them by one for exactly the set of procs whose bodies are hardest to
      check.

      ABIRetViaHiddenDestProc, not the kind-only RetViaHiddenDest: a
      `function F: TArr` records its ELEMENT kind in RetType, so the kind says
      tyInteger and the aggregate is invisible (abi.inc says so, and names the
      bug that taught it). The two answers differ for exactly the case that
      looks scalar and is not. }
    if ABIRetViaHiddenDestProc(p) then
    begin
      if nParams < WASM_MAX_SIG_PARAMS then
      begin
        ptypes[nParams] := WT_I32;
        Inc(nParams);
      end
      else
        WasmUnsupported(Procs[p].Name + ' has no room for the hidden'
                        + ' destination parameter (signature limit)');
      rtypes[0] := WT_I32;
    end
    else if not WasmProcResult(p, rtypes[0]) then
    begin
      rtypes[0] := WT_I32;
      if RetViaHiddenDest(Procs[p].RetType) then
        { Not a missing type — a missing CONVENTION, and naming which one is
          the difference between a reader who knows what to build and one who
          goes looking for a type mapping that does not exist. abi.inc's
          RetViaHiddenDest is the shared rule: the CALLER allocates the
          destination, the callee copies its Result local into it and returns
          the pointer. Records, sets, variants, promotable ints and the frozen
          strings are all one mechanism, so all five arrive together when the
          extra i32 parameter is threaded through WasmSigForProc, the call
          sites and the epilogue. }
        WasmUnsupported('result of ' + Procs[p].Name + ', of type '
                        + WasmTypeKindName(Procs[p].RetType)
                        + ', is returned through a caller-owned hidden'
                        + ' destination (abi.inc RetViaHiddenDest) and this'
                        + ' target does not thread one yet')
      else
        WasmUnsupported('result of ' + Procs[p].Name + ' has no wasm value'
                        + ' type');
    end;
  end;
  if nParams = 0 then
  begin
    { The array-slice spellings keep WasmAddType's open-array parameters honest
      for the 0-param and 0-result cases. }
    if nRes = 0 then WasmSigForProcSelf := WasmAddType([], [])
    else WasmSigForProcSelf := WasmAddType([], [rtypes[0]]);
  end
  else
    WasmSigForProcSelf := WasmAddTypeN(ptypes, nParams, rtypes, nRes);
end;

{ The type index for proc p as DECLARED. Every caller but the method-pointer
  one wants this. }
function WasmSigForProc(p: Integer): Integer;
begin
  WasmSigForProc := WasmSigForProcSelf(p, 0);
end;

{ The wasm function slot for proc p, reserved on first mention. }
function WasmSlotForProc(p: Integer): Integer;
begin
  if (p < 0) or (p >= MAX_PROCS) then
  begin
    WasmUnsupported('proc index ' + WasmIntStr(p) + ' out of range');
    WasmSlotForProc := 0;
    Exit;
  end;
  if WasmProcSlot[p] < 0 then
    WasmProcSlot[p] := WasmAddFunc(Procs[p].Name, WasmSigForProc(p));
  WasmSlotForProc := WasmProcSlot[p];
end;

{ A direct call. On a register target this is where the argument-passing ABI
  lives — riscv32 spends 508 lines here spilling arguments to its stack and
  reloading them into a0..a7. wasm has neither registers nor a calling
  convention to implement: arguments are pushed onto the operand stack in
  order and `call` consumes them. The ABI is the instruction.

  What is NOT handled, by name rather than by omission:

  * The BUILTIN encodings. IR_CALL doubles as the node for GetMem, FreeMem,
    class instantiation, SetLength and the rest, spelled as a NEGATIVE proc
    index (`-Ord(tkGetMem)`). Each is a small program, not a call. The clause
    that used to end this sentence — "and each needs the heap, Phase 6" — was
    the same unmeasured cause the note below `WasmBuiltinName` was written to
    retire, and it outlived both Phase 6 and several of the builtins it
    described: `SetLength` on a string lowers here today. What each one needs
    is its own answer, and the report now names the builtin instead of
    asserting a cause.
  * EXTERNAL procs, which need a wasm import and a host to provide it.
  * The hidden-destination return ABI for aggregates. wasm can express it (a
    pointer parameter, exactly as the register targets do), but choosing the
    convention is an ABI decision and belongs with the rest of Phase 4, not
    inferred here from one call site. }
{ WHAT a negative proc index IS, for the coverage report.

  The message this replaces said `needs the heap, Phase 6` for every one of
  them. That was not measured, it was assumed from the two members of the set
  that are true — GetMem and FreeMem — and it was WRONG for the ones that
  mattered most: `PXXAlloc` itself is blocked on an `Integer()` CAST, and the
  write path on `Trunc`. Neither has anything to do with the heap, and the
  message said they did, in a report that is then read as evidence. A
  diagnostic that names a CAUSE is asserting a root cause; this one names the
  BUILTIN and lets the reader decide.

  Only the ones this backend has met are spelled out. An unnamed code is
  reported as its number, which is honest and greppable. }
function WasmBuiltinName(p: Integer): AnsiString;
begin
  if p = -Ord(tkGetMem) then WasmBuiltinName := 'GetMem / class instantiation'
  else if p = -Ord(tkFreeMem) then WasmBuiltinName := 'FreeMem'
  else if p = -Ord(tkLength) then WasmBuiltinName := 'Length'
  else if p = -Ord(tkOrd) then WasmBuiltinName := 'Ord (type pun)'
  else if p = -Ord(tkChr) then WasmBuiltinName := 'Chr (type pun)'
  else if p = -Ord(tkInteger_T) then WasmBuiltinName := 'Integer() cast'
  else if p = -Ord(tkLongWord_T) then WasmBuiltinName := 'LongWord() cast'
  else if p = -Ord(tkChar_T) then WasmBuiltinName := 'Char() cast'
  else if p = -Ord(tkBoolean_T) then WasmBuiltinName := 'Boolean() cast'
  else if p = -Ord(tkString_T) then WasmBuiltinName := 'String() cast'
  else if p = -Ord(tkArgCount) then WasmBuiltinName := 'ParamCount'
  else if p = -Ord(tkArgStr) then WasmBuiltinName := 'ParamStr'
  else if p = -Ord(tkSysOpen) then WasmBuiltinName := 'sysopen'
  else if p = -Ord(tkSysRead) then WasmBuiltinName := 'sysread'
  else if p = -Ord(tkSyswrite) then WasmBuiltinName := 'syswrite'
  else if p = -Ord(tkSysClose) then WasmBuiltinName := 'sysclose'
  else if p = -Ord(tkSysFchmod) then WasmBuiltinName := 'sysfchmod'
  else if p = -100 then WasmBuiltinName := 'LoadFile'
  else if p = -101 then WasmBuiltinName := 'SetLength on a frozen string'
  else if p = -102 then WasmBuiltinName := 'SetLength'
  else if p = -103 then WasmBuiltinName := 'ReallocMem'
  else if p = -203 then WasmBuiltinName := 'Trunc'
  else if p = -204 then WasmBuiltinName := 'Round'
  { -SPECIAL_IN. Confirmed by repro rather than inferred from the constant:
    `if i in [1,2,3]` refuses with exactly this code. It was 68 of the 881
    refusal lines when compiling `compiler.pas` — the largest single item after
    the dynamic-array family — and it was reading as `unrecognised`, which is
    the one label that tells a reader nothing about how big the gap is. Every
    register backend handles it (`j = SPECIAL_IN`). }
  else if p = -SPECIAL_IN then WasmBuiltinName := 'set membership (`in`)'
  else WasmBuiltinName := 'unrecognised';
end;

{ The TYPE a cast builtin produces. A cast is a passthrough on a register
  target — `Integer(x)` is already in the low half of the register the value
  sits in, so five backends emit nothing at all for it. Here the four value
  types are distinct and `Integer(someInt64)` is an `i32.wrap_i64`: a real
  instruction, and omitting it is a validation failure rather than a silent
  truncation, which is the good direction. Returns False for a code that is not
  a cast. }
function WasmCastKind(p: Integer; var tk: TTypeKind): Boolean;
begin
  WasmCastKind := True;
  if p = -Ord(tkInteger_T) then tk := tyInt32
  else if p = -Ord(tkLongWord_T) then tk := tyUInt32
  else if p = -Ord(tkChar_T) then tk := tyChar
  else if p = -Ord(tkBoolean_T) then tk := tyBoolean
  else if p = -Ord(tkChr) then tk := tyChar
  else WasmCastKind := False;
end;

function WasmBuiltinResultType(node: Integer): TTypeKind;
var p: Integer; ctk: TTypeKind;
begin
  p := IRA[node];
  if WasmCastKind(p, ctk) then WasmBuiltinResultType := ctk
  else if (p = -203) or (p = -204) then WasmBuiltinResultType := tyInt64
  else if p = -Ord(tkGetMem) then WasmBuiltinResultType := tyPointer
  else if p = -SPECIAL_IN then WasmBuiltinResultType := tyBoolean
  else if p = -Ord(tkLength) then WasmBuiltinResultType := tyInt32
  else if p = -Ord(tkArgCount) then WasmBuiltinResultType := tyInt32
  { open/close/fchmod answer an fd or an errno; read/write a byte count. }
  else if (p = -Ord(tkSysOpen)) or (p = -Ord(tkSysClose))
          or (p = -Ord(tkSysFchmod)) then WasmBuiltinResultType := tyInt32
  else if (p = -Ord(tkSysRead)) or (p = -Ord(tkSyswrite)) then
    WasmBuiltinResultType := tyInt64
  else if (p = -Ord(tkOrd)) and (IRB[node] <> -1) then
    WasmBuiltinResultType := WasmNodeResultType(IRA[IRB[node]])
  else
    WasmBuiltinResultType := IntToTypeKind(IRTk[node]);
end;

{ Call a named routine in the builtin unit with the arguments already on the
  operand stack. Fails loudly rather than silently emitting nothing: a missing
  allocator is a compiler bug, not a coverage gap. }
function WasmCallRtl(const nm: AnsiString): Boolean;
var p: Integer;
begin
  p := FindProc(nm);
  if p < 0 then
  begin
    WasmUnsupported('the builtin unit has no ' + nm);
    WasmCallRtl := False;
    Exit;
  end;
  WasmCall(WasmSlotForProc(p), nm);
  WasmCallRtl := True;
end;

{ Push the address of a Data[] offset — the blob's base plus a displacement.
  The same two instructions WasmSlotAddr uses for a data-resident global, and
  for the same reason: the base is not known until the module is written. }
procedure WasmDataAddr(off: Integer);
begin
  WasmGlobalGet(WasmGData);
  WasmI32Const(off);
  WasmOp($6A, 'i32.add');
end;

function WasmEmitGetMem(node: Integer): Boolean;
var classIdx, alloc, ctor, argNode, obj: Integer; pvt: Byte;
begin
  WasmEmitGetMem := False;
  argNode := IRB[node];                     { the size argument }
  if argNode = -1 then Exit;
  alloc := WasmRuntimeHelper('PXXAlloc');
  if not WasmParamValType(alloc, 0, pvt) then pvt := WT_I32;
  WasmEmitValueAs(IRA[argNode], pvt, 'size argument of PXXAlloc');
  if WasmBodyBroken then Exit;
  if not WasmParamValType(alloc, 1, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);   { alignment }
  if not WasmCallRtl('PXXAlloc') then Exit;

  classIdx := IRC[node];
  if classIdx < REC_UCLASS_BASE then
  begin
    { Plain GetMem/New: the payload pointer IS the result. }
    WasmEmitGetMem := True;
    Exit;
  end;

  obj := WasmAddLocal(WT_I32, 'newobj');
  WasmLocalTee(obj);
  WasmDataAddr(UClsVMTOffset[classIdx - REC_UCLASS_BASE]);
  WasmMemOp($36, 'i32.store', 2, 0);        { [Self + 0] := VMT }

  ctor := IRResolveCtorProc(node, classIdx);
  if ctor >= 0 then
  begin
    WasmLocalGet(obj);                      { Self is parameter 0 }
    if not WasmEmitIndArgs(ctor, IRB[argNode], 1, 'constructor '
                           + Procs[ctor].Name, WasmVaNone) then Exit;
    WasmCall(WasmSlotForProc(ctor), Procs[ctor].Name);
    { A constructor's own return value is not the instance — the INSTANCE is,
      on every target. x86-64 saves Self across the call and returns it; here
      the saved copy is already in a local, so the ctor's result is dropped and
      the local is read back. }
    if Procs[ctor].IsFunc then WasmOp($1A, 'drop');
  end;
  WasmLocalGet(obj);
  WasmEmitGetMem := True;
end;

function WasmEmitFreeMem(node: Integer): Boolean;
var argNode: Integer; pvt: Byte; f: Integer;
begin
  WasmEmitFreeMem := False;
  argNode := IRB[node];
  if argNode = -1 then Exit;
  f := WasmRuntimeHelper('PXXFree');
  if not WasmParamValType(f, 0, pvt) then pvt := WT_I32;
  WasmEmitValueAs(IRA[argNode], pvt, 'pointer argument of PXXFree');
  if WasmBodyBroken then Exit;
  if not WasmCallRtl('PXXFree') then Exit;
  WasmEmitFreeMem := True;
end;

{ Builtins this backend can lower. Returns False for one it cannot, so the
  caller reports it by NAME rather than this function inventing a reason. }
{ The STRING type a node denotes.

  Three IR shapes evaluate to an ADDRESS and report their own type as Pointer —
  IR_LEA of a symbol, IR_FIELD, IR_INDEX — so for them the node type says how
  the value is REACHED and not what is there. What is there is in the symbol
  (IR_LEA) or in IRTk (IR_FIELD, IR_INDEX), which is where the x86-64 arms read
  it too (ir_codegen.inc:7386, :7396). Everything else answers for itself.

  IsArray is excluded from the IR_LEA case on purpose: an open-array
  parameter's symbol carries its ELEMENT type, so a bare type test on one reads
  the element's layout — the confusion behind
  bug-open-array-param-length-high-zero. }
function WasmStrTypeOf(node: Integer): TTypeKind;
var ftk: TTypeKind;
begin
  WasmStrTypeOf := WasmNodeResultType(node);
  if node < 0 then Exit;
  if IRKind[node] = IR_LEA then
  begin
    if not Syms[IRA[node]].IsArray then
      WasmStrTypeOf := Syms[IRA[node]].TypeKind;
  end
  else if (IRKind[node] = IR_FIELD) or (IRKind[node] = IR_INDEX) then
    WasmStrTypeOf := IntToTypeKind(IRTk[node])
  { `p^` for `p: ^string[10]` is an IR_LOAD_SYM whose VALUE is the buffer
    address, so the arm above answers about `p` — tyPointer — and every reader
    that asked was told the operand is not a string at all. The node's own tag
    says tyString, generically, and the refinement below turns that into the
    width by walking to PtrElemTk. Without this arm a deref operand reaching
    WasmStrParts is refused as `string operand of type Pointer`. }
  else if (IRKind[node] = IR_LOAD_SYM)
          and TypeIsFrozenString(IntToTypeKind(IRTk[node])) then
    WasmStrTypeOf := IntToTypeKind(IRTk[node])
  ;
  { A concat needs no case here: WasmBinopIsString stops the width oracle
    unifying two handles into a LongWord, so WasmNodeResultType already falls
    through to the IR's own record and answers tyAnsiString. It answered
    LongWord before that predicate existed, which is a true statement about the
    arithmetic and a false one about the value. }

  { THE PREFIX WIDTH, not merely the kind. The IR tags every frozen string
    tyString generically, and tyString means an EIGHT-byte prefix — so a
    tyShortString arriving here as tyString has its single length byte read as a
    machine word, which is a length in the billions rather than a slightly wrong
    one. IRFrozenKindOfAddr reads the SYMBOL, the only thing that knows the
    width.

    Only the GENERIC answer is refined, and that condition is the whole safety
    of this. The IR_LEA arm above already consulted the symbol and may hold
    tyShortString; IRFrozenKindOfAddr answers tyString when it cannot tell. So
    refining unconditionally would widen a known-narrow kind back to 8 and
    reintroduce the overrun this exists to remove. Wrong-wide is the recoverable
    direction and wrong-narrow is not — this keeps wrong-wide the only direction
    reachable.
    feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
  if WasmStrTypeOf = tyString then
  begin
    ftk := IRFrozenKindOfAddr(node);
    if TypeIsFrozenString(ftk) then WasmStrTypeOf := ftk;
  end;
end;

{ ===== the frozen-string length prefix, at its OWN width =====

  tyString and tyFixedString carry an 8-byte length word; tyShortString carries
  one length byte (the FPC ABI). FrozenStrPrefixSize is the shared fact, and
  these three are the only places this backend spells the WASM consequence of
  it — so a site that asks them cannot be half-converted: it reads, writes and
  steps over the same number of bytes by construction.

  What this replaces is the width as a literal at each site. There were four
  such sites and they are not interchangeable — one reads a prefix, one writes
  one, two step over one — which is four independent chances to convert three of
  them and leave a reader disagreeing with its writer. That disagreement is
  silent: the module still validates and still runs.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

{ Address on the stack -> that frozen string's length, as an i32. }
procedure WasmFrozenLoadLen(tk: TTypeKind);
begin
  if FrozenStrPrefixSize(tk) = 1 then
    WasmMemOp($2D, 'i32.load8_u', 0, 0)
  else
    { The LOW word of the 8-byte prefix. A length cannot exceed a wasm32 address
      space, so the high word is known zero and is never read — the same
      assumption the backend has always made here. }
    WasmMemOp($28, 'i32.load', 2, 0);
end;

{ Address on the stack -> the address of its CHARACTERS. }
procedure WasmFrozenToChars(tk: TTypeKind);
begin
  WasmI32Const(FrozenStrPrefixSize(tk));
  WasmOp($6A, 'i32.add');
end;

{ Length (i32) on the stack above the destination address -> the prefix written
  at its own width.

  The wide arm stores EIGHT bytes with one i64.store rather than four with an
  i32.store, and that is load-bearing rather than incidental: it is what leaves
  the high word zero without a second instruction. The byte arm has no high word
  to clear, so these are not one instruction at two widths and cannot be folded
  into one. }
procedure WasmFrozenStoreLen(tk: TTypeKind);
begin
  if FrozenStrPrefixSize(tk) = 1 then
    WasmMemOp($3A, 'i32.store8', 0, 0)
  else
  begin
    WasmOp($AD, 'i64.extend_i32_u');
    WasmMemOp($37, 'i64.store', 2, 0);
  end;
end;

{ Length. Both string representations keep their length in a machine word next
  to the characters, so this is one load in each case — but the word is at a
  DIFFERENT place and a different width for each, and the width is the target's,
  not x86-64's:

    AnsiString   handle points AT the chars; the length is the NativeInt at
                 handle-8 (builtinheap.pas: PXX_HDR_LEN = 16, PXX_HDR_SIZE = 24,
                 PWord = ^NativeInt). NativeInt is FOUR bytes here, so this is an
                 i32.load where the x86-64 arm reads a qword. The header LAYOUT
                 is target-independent; the field width is not.
    frozen       the value IS the buffer address and the length is the low word
                 of the 8-byte inline prefix, so an i32.load at offset 0 reads
                 it on a little-endian target.

  nil is length 0 and needs a real branch, not a select: the false arm loads
  from handle-8, which for a nil handle is 0xFFFFFFF8.

  Arrays are NOT here yet. Length of a dynamic array or an open-array parameter
  is a third layout (the element count below the data pointer) with its own set
  of shapes for how the pointer is reached, and guessing at it would produce a
  plausible number rather than a refusal. It is refused BY TYPE below and names
  the type in the message. }
{ Is this node a DYNAMIC ARRAY — the reference-typed one with a heap block and
  a length word, not a fixed `array[0..9] of Integer` whose storage is the
  frame? Both answer IsArray; ArrLen = -1 is what separates them, and asking
  only IsArray is what an earlier version of the IR_LEA arm did, which refused
  `a[i]` on a static array where nothing is on the heap at all.

  Only the LEA-of-a-symbol shape is recognised. A dynamic array reached through
  a record field or another array element is a slot address needing its own
  deref — the same distinction the string arms make — and it is not implemented
  yet, so it must not be silently treated as a root. Answering False here
  refuses it by name downstream, which is the direction that cannot produce a
  wrong number. }
function WasmNodeIsDynArray(n: Integer): Boolean;
begin
  { An open-array PARAMETER is a dyn array too: its slot leads to the same
    header, so Length reads the same word. ArrLen alone says no — an open
    array's ArrLen is the open-array sentinel, not -1 — and answering no here
    is what made `Length(a)` on an open-array parameter refuse as `Length of
    Pointer` while the indexing right next to it worked. }
  { IR_DYNUNIQUE is a dynamic-array level BY DEFINITION — that is the whole
    content of the node — and its value is the data pointer, the same thing
    IR_LEA yields for a root array. So `Length(m[1])` on an `array of array of
    Integer` reads the count word exactly where `Length(m)` does; the two
    differ only in how the pointer was reached, which is finished by the time
    Length is asked. Without this arm a nested row's Length refused as `Length
    of Pointer` while the indexing beside it worked — the same shape the
    open-array parameter had. }
  WasmNodeIsDynArray := (IRKind[n] = IR_DYNUNIQUE)
                        or ((IRKind[n] = IR_LEA) and (IRA[n] >= 0)
                            and Syms[IRA[n]].IsArray
                            and ((Syms[IRA[n]].ArrLen = -1)
                                 or (Syms[IRA[n]].Kind = skParam)));
end;

{ The count word, given a dyn-array/string HANDLE already on the operand stack.
  Both Length arms below end here and differ only in how they put the handle
  there — the dyn-array arm has it directly, the slot arm loads it from an
  address first — so that one load is the entire difference between them and
  this makes it the only difference in the source too.

  nil is 0 elements, and the guard is required rather than defensive: a
  declared-but-never-SetLength array holds nil, `Length(a)` on it is legal
  Pascal and must answer 0, and without the guard it reads address -8. }
procedure WasmEmitLenFromHandle;
var lv: Integer;
begin
  lv := WasmStrSlot(1);
  WasmLocalSet(lv);
  WasmLocalGet(lv);
  WasmOp($45, 'i32.eqz');
  WasmIf(WT_I32);
  WasmI32Const(0);
  WasmElse;
  WasmLocalGet(lv);
  WasmI32Const(8);
  WasmOp($6B, 'i32.sub');
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmEnd;
end;

function WasmEmitLength(valNode: Integer): Boolean;
var tk: TTypeKind; lv, ll, ls: Integer; ok: Boolean;
begin
  WasmEmitLength := False;
  tk := WasmStrTypeOf(valNode);

  { Length IS the first half of WasmStrParts, so it asks WasmStrParts rather
    than restating the two layouts and the nil guard. They were two copies for
    one phase and the copies already differed in one detail — the FIELD/INDEX
    deref was in the managed arm here and nowhere else — which is how this
    would have drifted. Arrays are refused BY TYPE below, before the splitter
    sees them, because Length of a dynamic array is a THIRD layout and a
    plausible number is worse than a refusal. }
  { A DYNAMIC ARRAY is the third layout, and it is now implemented rather than
    refused. Its data pointer is what IR_LEA yields, and its element count sits
    where a string's character count does — one word below the data, written by
    PXXDynSetLen as `PWord(block + PXX_HDR_LEN)^` with data at
    `block + PXX_HDR_SIZE`. Sharing that offset with the string arm is the
    layout's doing, not a coincidence worth collapsing the two arms over: they
    reach the pointer differently and only agree from there on.

    nil is 0 elements, and the guard is required rather than defensive — a
    declared-but-never-SetLength array holds nil, `Length(a)` on it is legal
    Pascal and must answer 0, and without the guard it reads address -8. }
  if WasmNodeIsDynArray(valNode) then
  begin
    WasmEmitValueAs(valNode, WT_I32, 'Length of a dynamic array');
    if WasmBodyBroken then Exit;
    WasmEmitLenFromHandle;
    WasmEmitLength := True;
    Exit;
  end;

  { A dyn-array handle held in a SLOT rather than named by one: a record or
    class FIELD (`Length(b.Bytes)`), or a nested sub-array ELEMENT reached by
    indexing. Both node kinds yield the ADDRESS of the handle, so this arm
    loads once more than the arm above and is otherwise identical.

    The discriminator is the TYPE, and it is the same one x86-64 uses
    (ir_codegen.inc, the third arm of its tkLength block): the IR types such a
    field `tyPointer`, which is exactly the word this backend's refusal message
    has been printing all along — `Length of Pointer` was never about pointers,
    it was this shape going unrecognised. Length of a real Pointer is not
    legal Pascal, so no compiling program can reach this arm by that route. }
  if ((IRKind[valNode] = IR_FIELD) or (IRKind[valNode] = IR_INDEX))
     and (tk = tyPointer) then
  begin
    WasmEmitValueAs(valNode, WT_I32, 'address of a dynamic-array handle');
    if WasmBodyBroken then Exit;
    WasmMemOp($28, 'i32.load', 2, 0);
    WasmEmitLenFromHandle;
    WasmEmitLength := True;
    Exit;
  end;
  if (tk <> tyAnsiString) and not TypeIsFrozenString(tk) then
  begin
    WasmUnsupported('Length of ' + WasmTypeKindName(tk)
                    + ' — only strings are implemented on this target so far');
    Exit;
  end;
  { A depth level of its own, because Length's operand may be a whole string
    expression (`Length(a + b)`) and would otherwise reuse these three slots
    while they are live. -1 for the scratch: the operand is a string by the
    check above, never a Char, so the spill path is unreachable here and says
    so rather than being handed an address it would not use. }
  if WasmStrDepth >= WASM_STR_DEPTH then
  begin
    WasmUnsupported('string expression nested more than '
                    + WasmIntStr(WASM_STR_DEPTH) + ' deep');
    Exit;
  end;
  lv := WasmStrSlot(1); ll := WasmStrSlot(2); ls := WasmStrSlot(3);
  Inc(WasmStrDepth);
  ok := WasmStrParts(valNode, -1, 0, lv, ll, ls);
  Dec(WasmStrDepth);
  if not ok then Exit;
  WasmLocalGet(ll);
  WasmEmitLength := True;
end;

{ `x in [a, b, lo..hi]` — SPECIAL_IN, spelled as a call with proc index -999.

  ARG SHAPE, read from the IR rather than guessed: arg1's IRA is the TEST
  VALUE; every later arg's IRA is a set item, and an item is either a constant
  node or an IR_BLOCK carrying a RANGE (lo in IRA, hi in IRB). That is the
  contract all four register backends implement.

  BRANCHLESS, where they all use jumps. wasm has no flags register to
  accumulate into, but it has an operand stack, so the whole set is one
  expression: start with 0 and `i32.or` each membership test onto it. A range is
  `(v >= lo) and (v <= hi)`, signed, matching i386's jl/jg. The empty set falls
  out correctly — nothing is or-ed onto the 0.

  SIGNEDNESS is signed for the same reason theirs is: set members are ordinals
  and an enum or Char is non-negative anyway, so the two agree everywhere a
  program can tell.

  WIDTH: the comparison happens at the TEST VALUE's own width. i386 moves the
  value into eax and compares 32-bit, so `i: Int64; i in [1]` with i = 2^32+1
  answers TRUE there. Doing it in i64 here is two extra opcodes and not a
  divergence worth inheriting — i64.eq/ge_s/le_s all yield i32, so only the
  pushes change type and the accumulator stays i32 either way.

  THE NON-CONSTANT REFUSAL IS A TRIPWIRE, NOT A GUARD, and the difference is
  worth stating because the first version of this comment got it wrong. It said
  the refusal protected against the fail-open in i386, which reads
  Integer(IRIVal[itemNode]) with no kind check. Measured: it protects against
  nothing, because SPECIAL_IN is only ever emitted for an ALL-CONSTANT set
  literal. `i in [j]` with a variable member does not reach here at all — it
  lowers to IR_DEFAULT_MEM over a real 32-byte set (confirmed in the IR dump:
  `default_mem ival=32 tk=21`, no -999 node anywhere). So i386's unchecked read
  is safe, and saying otherwise was a claim about another backend that one
  command would have checked, which is exactly what this branch keeps finding
  in other people's comments.

  The refusal stays, on the same reasoning as the -1 poison values in
  exception_emit.inc: it cannot fire today, and if the frontend ever routes a
  variable member through SPECIAL_IN it converts a silent comparison against a
  meaningless field into a named stop. What it must not do is read as coverage
  of a live hazard. }
function WasmEmitSetIn(node: Integer): Boolean;
var argNode, itemNode, v: Integer; vt: Byte; wide: Boolean;

  procedure PushOrd(x: Int64);
  begin
    if wide then WasmI64Const(x) else WasmI32Const(x);
  end;

  { IR_CONST_INT only — there is no IR_CONST_CHAR. `c in ['a'..'z']` lowers its
    members to const_int 97 and 122, which the IR dump shows directly and which
    is why this asks about the NODE KIND rather than about the element type. }
  function ItemIsConst(n: Integer): Boolean;
  begin
    ItemIsConst := IRKind[n] = IR_CONST_INT;
  end;

begin
  WasmEmitSetIn := False;
  argNode := IRB[node];
  if argNode = -1 then Exit;

  vt := WT_I32;
  if not WasmScalarType(WasmNodeResultType(IRA[argNode]), vt) then vt := WT_I32;
  wide := (vt = WT_I64);

  if wide then
  begin
    if WasmSetInLoc64 < 0 then WasmSetInLoc64 := WasmAddLocal(WT_I64, 'inval64');
    v := WasmSetInLoc64;
  end
  else
  begin
    if WasmSetInLoc < 0 then WasmSetInLoc := WasmAddLocal(WT_I32, 'inval');
    v := WasmSetInLoc;
  end;

  WasmEmitValueAs(IRA[argNode], vt, 'the value tested by `in`');
  if WasmBodyBroken then Exit;
  WasmLocalSet(v);

  WasmI32Const(0);                        { the accumulator }
  argNode := IRB[argNode];
  while argNode <> -1 do
  begin
    itemNode := IRA[argNode];
    if IRKind[itemNode] = IR_BLOCK then
    begin
      if not (ItemIsConst(IRA[itemNode]) and ItemIsConst(IRB[itemNode])) then
      begin
        WasmUnsupported('a non-constant range in a set literal');
        Exit;
      end;
      WasmLocalGet(v); PushOrd(IRIVal[IRA[itemNode]]);
      if wide then WasmOp($59, 'i64.ge_s') else WasmOp($4E, 'i32.ge_s');
      WasmLocalGet(v); PushOrd(IRIVal[IRB[itemNode]]);
      if wide then WasmOp($57, 'i64.le_s') else WasmOp($4C, 'i32.le_s');
      WasmOp($71, 'i32.and');
    end
    else
    begin
      if not ItemIsConst(itemNode) then
      begin
        WasmUnsupported('a non-constant member in a set literal');
        Exit;
      end;
      WasmLocalGet(v); PushOrd(IRIVal[itemNode]);
      if wide then WasmOp($51, 'i64.eq') else WasmOp($46, 'i32.eq');
    end;
    WasmOp($72, 'i32.or');
    argNode := IRB[argNode];
  end;
  WasmEmitSetIn := True;
end;

{ ---- argv: ParamCount and ParamStr, Phase 9j -----------------------------

  Every register target reads its arguments off the initial stack pointer: the
  entry stub saves `sp`, argc is the word it points at and argv the words
  after it (ir_codegen_riscv32.inc:2494). WASI has no such stack. A command
  module gets its arguments through two host calls instead —
  `args_sizes_get(&argc, &bufSize)` reports the counts, and
  `args_get(vec, buf)` fills a pointer vector and a character buffer the
  CALLER provides — so the read is an allocation and two calls, not a load.

  EMITTED BY THE BACKEND, and not written as Pascal in the WASI PAL. That is a
  measured conclusion, not a preference, and both halves of it were measured
  the hard way: `compiler.pas` links no PAL at all, so a PAL routine cannot be
  what `ParamStr` reaches in the one program this lane most needs to compile;
  and even where the PAL IS linked, a PAL routine with no Pascal caller is
  removed by DCE before it can be imported, so the call fails at link with
  `the builtin unit has no PalBackendArgCount`. Both roads are closed. This
  one is open, and it is the same road the register targets take — they emit
  the argv walk inline too.

  Sized from what args_sizes_get REPORTS. No cap and no guess: the buffer is
  exactly `argc*4 + bufSize` bytes, and it is freed before the arm returns. }

{ Extend an i32 already on the operand stack to the width a builtin-unit
  parameter declares. NativeInt is i32 on wasm32 today, so this emits nothing;
  writing it makes that an assumption the code CHECKS rather than one it
  silently depends on, which is the difference between this and a bug that
  surfaces the day the model changes. }
procedure WasmWidenI32To(vt: Byte);
begin
  if vt = WT_I64 then WasmOp($AD, 'i64.extend_i32_u');
end;

{ Fetch the argument vector into freshly allocated linear memory.

  On return `argcL` holds the RAW WASI argc — which counts argv[0], so
  Pascal's ParamCount is one less — and `vecL` points at the pointer array,
  whose character buffer follows it in the same block. The caller owns that
  block and must free it. }
function WasmEmitArgvFetch(var argcL, vecL: Integer): Boolean;
var szImp, getImp, scratchL, bufszL, alloc: Integer; pvt: Byte;
begin
  WasmEmitArgvFetch := False;
  alloc := WasmRuntimeHelper('PXXAlloc');
  szImp := WasmHostImport('wasi_snapshot_preview1', 'args_sizes_get',
                          [WT_I32, WT_I32], [WT_I32]);
  getImp := WasmHostImport('wasi_snapshot_preview1', 'args_get',
                           [WT_I32, WT_I32], [WT_I32]);
  scratchL := WasmAddLocal(WT_I32, 'argsizes');
  argcL    := WasmAddLocal(WT_I32, 'argc');
  bufszL   := WasmAddLocal(WT_I32, 'argbufsz');
  vecL     := WasmAddLocal(WT_I32, 'argvec');

  { scratch := PXXAlloc(8, 8) — two i32 out-parameters for args_sizes_get.
    The heap and NOT the 16 bytes below $sp that the unhandled-exception
    wrapper uses: that wrapper has no frame of its own and this arm runs
    inside a body that does, where below-$sp is the next call's frame. }
  if not WasmParamValType(alloc, 0, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmParamValType(alloc, 1, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmCallRtl('PXXAlloc') then Exit;
  WasmLocalSet(scratchL);

  WasmLocalGet(scratchL);
  WasmLocalGet(scratchL); WasmI32Const(4); WasmOp($6A, 'i32.add');
  WasmCallImport(szImp, 'args_sizes_get');
  WasmOp($1A, 'drop');                       { the errno; a failure leaves 0s }

  WasmLocalGet(scratchL); WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(argcL);
  WasmLocalGet(scratchL); WasmMemOp($28, 'i32.load', 2, 4);
  WasmLocalSet(bufszL);

  { vec := PXXAlloc(argc*4 + bufSize, 8) — the pointer vector and the text it
    points into, in one block, so one free releases both. }
  WasmLocalGet(argcL); WasmI32Const(4); WasmOp($6C, 'i32.mul');
  WasmLocalGet(bufszL); WasmOp($6A, 'i32.add');
  if not WasmParamValType(alloc, 0, pvt) then pvt := WT_I32;
  WasmWidenI32To(pvt);
  if not WasmParamValType(alloc, 1, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmCallRtl('PXXAlloc') then Exit;
  WasmLocalSet(vecL);

  WasmLocalGet(vecL);
  WasmLocalGet(vecL);
  WasmLocalGet(argcL); WasmI32Const(4); WasmOp($6C, 'i32.mul');
  WasmOp($6A, 'i32.add');
  WasmCallImport(getImp, 'args_get');
  WasmOp($1A, 'drop');

  WasmLocalGet(scratchL);
  if not WasmCallRtl('PXXFree') then Exit;
  WasmEmitArgvFetch := True;
end;

{ Free the block WasmEmitArgvFetch allocated. }
function WasmEmitArgvRelease(vecL: Integer): Boolean;
begin
  WasmLocalGet(vecL);
  WasmEmitArgvRelease := WasmCallRtl('PXXFree');
end;

{ ---- environ: the C environment, Phase 9j -------------------------------

  The same two-call shape as argv one function up -- `environ_sizes_get`
  reports the counts and `environ_get` fills a caller-provided vector and
  buffer -- and it is a SEPARATE function rather than a parameter on the argv
  one because of the two places the shapes genuinely differ, both of which are
  correctness and neither of which is spelling.

  ONE: `environ` IS NULL-TERMINATED AND `argv` IS NOT ASKED TO BE. WASI writes
  exactly `count` pointers for either call; argv survives that because argc is
  carried separately and every reader has it, while `environ` has no count at
  all -- `getenv` and every `for (e = environ; *e; e++)` walk to a NULL that
  the host never wrote. So the vector is allocated with room for `count + 1`
  pointers and the last one is stored as 0 HERE. Omit it and the walk reads
  past the array into the character buffer that follows, interprets the first
  four bytes of `PATH=...` as a pointer, and dereferences it: a wrong answer
  in a program that asked the environment, arriving as a trap or as garbage
  depending on what the heap held. wasi-libc allocates the same `count + 1`
  for the same reason.

  TWO: THIS BLOCK IS NEVER FREED, AND THE ARGV ONE ALWAYS IS. `environ` points
  into it for the whole life of the program, so the release that follows the
  `main` call for argv would leave `environ` dangling at the first line of
  user code. Freeing it after main returns would be legal and buys nothing --
  the module is about to proc_exit -- so there is no free at all, and this
  comment is why a reader who greps for the matching PXXFree will not find one.

  The scratch pair IS freed: it is two out-parameters nothing keeps.

  Errno dropped, like the argv arm: a host that fails leaves the counts at the
  zeros PXXAlloc gave us, which yields a vector of exactly one NULL -- an
  EMPTY environment, which is the right reading of "the host told us nothing"
  and is what a Unix process with an empty envp sees.

  THIS CODE HAS NEVER EXECUTED, AND THE NEXT READER MUST NOT ASSUME IT HAS.
  Reaching it needs a C program that names `environ`, which pulls unistd.h,
  which drags the crtl -- and the crtl does not compile for wasm32 yet. Both
  walls were measured on 2026-09-06 at this commit's parent, individually, by
  moving one and re-running:

    stdio.c   `wasm: too many params+locals`   MAX_WASM_BODY_VARS = 288
    fcntl.c   variadic C functions (va_arg)    the wasm32 va_arg gap

  Raising the bound to 2048 locally moved the failure from the first to the
  second, which is how both were established rather than just the outer one;
  the raise was reverted (it is the wasm backend's call, not this arm's) and
  the compiler rebuilt to the byte-identical sha it had before, 63f56a42bef6.
  So BOTH must land before one line of this runs.

  RE-MEASURED 2026-09-19, AND THE LIST IS NOW THREE LONG RATHER THAN TWO. The
  va_arg row above is CLOSED -- wasm32 marshals its variadic tail into linear
  memory and hands it over as a trailing parameter, and a five-shape C subject
  matches gcc under wasmtime (test/c_wasm32_variadic.c). Raising the bound to
  2048 again, on top of that, gets `#include <stdio.h>` + printf all the way to
  a MODULE, and wasmtime then refuses to instantiate it on exactly one
  unresolved import:

    __pxx_fegetround   EmitCFenvStubs emits raw machine code; wasm has none

  Eighteen imports, seventeen of them WASI, one of them ours. So the raise
  alone is not an improvement to make on its own: it trades a named COMPILE
  refusal for an unresolved import at INSTANTIATION, which is a later and
  worse place to find out. The raise and a wasm32 fenv stub land together or
  not at all. That raise was reverted too, byte-identical to f104f4b22922.

  The ordering matters for whoever picks this up: the 288 ceiling is
  bookkeeping in our own encoder, the fenv stub is a real missing body, and
  neither is about the C variadic convention any more.

  It is INERT until then rather than merely untested: WasmCEntryEnvp stays -1
  for every program that compiles today, so this function is not called at
  all. Verified by the two wasm32 C programs that DO compile -- `return 42`
  exits 42 and an argc/argv program exits 31 -- both unchanged across this
  commit.

  Written ahead of its gate deliberately, because the alternative was leaving
  the old refusal in place saying "environ is not available on wasm32 yet"
  when the actual gate is the crtl -- a diagnostic naming the wrong wall,
  which is the failure this file has spent the week cataloguing.

  AND THE REPLACEMENT IS NOT A NICER MESSAGE. `wasm: too many params+locals`
  is compiler-internal wording where the old one was a sentence written for a
  C author, so a user who names `environ` today gets a WORSE-READING refusal
  that happens to be about the true obstacle. That is the trade made here and
  it should be made back the moment either wall lands: the two messages do at
  least name the crtl file they come from, so the reader can tell it is our
  runtime and not their program. Do not quote any of this as "environ works
  on wasm32". }
function WasmEmitEnvironFetch(envpProc: Integer): Boolean;
var szImp, getImp, scratchL, cntL, bufszL, vecL, alloc: Integer; pvt: Byte;
begin
  WasmEmitEnvironFetch := False;
  alloc := WasmRuntimeHelper('PXXAlloc');
  szImp := WasmHostImport('wasi_snapshot_preview1', 'environ_sizes_get',
                          [WT_I32, WT_I32], [WT_I32]);
  getImp := WasmHostImport('wasi_snapshot_preview1', 'environ_get',
                           [WT_I32, WT_I32], [WT_I32]);
  scratchL := WasmAddLocal(WT_I32, 'envsizes');
  cntL     := WasmAddLocal(WT_I32, 'envcount');
  bufszL   := WasmAddLocal(WT_I32, 'envbufsz');
  vecL     := WasmAddLocal(WT_I32, 'envvec');

  { scratch := PXXAlloc(8, 8) -- two i32 out-parameters, same reasoning as the
    argv arm: the heap, not the 16 bytes below $sp. }
  if not WasmParamValType(alloc, 0, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmParamValType(alloc, 1, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmCallRtl('PXXAlloc') then Exit;
  WasmLocalSet(scratchL);

  WasmLocalGet(scratchL);
  WasmLocalGet(scratchL); WasmI32Const(4); WasmOp($6A, 'i32.add');
  WasmCallImport(szImp, 'environ_sizes_get');
  WasmOp($1A, 'drop');

  WasmLocalGet(scratchL); WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(cntL);
  WasmLocalGet(scratchL); WasmMemOp($28, 'i32.load', 2, 4);
  WasmLocalSet(bufszL);

  { vec := PXXAlloc((count + 1) * 4 + bufSize, 8) -- the +1 is the NULL
    terminator's slot, and it is the whole reason this is not the argv arm. }
  WasmLocalGet(cntL); WasmI32Const(1); WasmOp($6A, 'i32.add');
  WasmI32Const(4); WasmOp($6C, 'i32.mul');
  WasmLocalGet(bufszL); WasmOp($6A, 'i32.add');
  if not WasmParamValType(alloc, 0, pvt) then pvt := WT_I32;
  WasmWidenI32To(pvt);
  if not WasmParamValType(alloc, 1, pvt) then pvt := WT_I32;
  if pvt = WT_I64 then WasmI64Const(8) else WasmI32Const(8);
  if not WasmCallRtl('PXXAlloc') then Exit;
  WasmLocalSet(vecL);

  { environ_get(vec, vec + (count + 1) * 4) -- the buffer starts AFTER the
    terminator slot, so the host never writes over it. }
  WasmLocalGet(vecL);
  WasmLocalGet(vecL);
  WasmLocalGet(cntL); WasmI32Const(1); WasmOp($6A, 'i32.add');
  WasmI32Const(4); WasmOp($6C, 'i32.mul');
  WasmOp($6A, 'i32.add');
  WasmCallImport(getImp, 'environ_get');
  WasmOp($1A, 'drop');

  { vec[count] := 0 }
  WasmLocalGet(vecL);
  WasmLocalGet(cntL); WasmI32Const(4); WasmOp($6C, 'i32.mul');
  WasmOp($6A, 'i32.add');
  WasmI32Const(0);
  WasmMemOp($36, 'i32.store', 2, 0);

  WasmLocalGet(scratchL);
  if not WasmCallRtl('PXXFree') then Exit;

  { The half that knows what `environ` IS. Split exactly as it is on every
    other target: unistd.c's __pxx_set_environ holds the assignment and this
    holds the platform's answer to "where does the environment live", so
    neither can drift into the other. }
  WasmLocalGet(vecL);
  WasmCall(WasmSlotForProc(envpProc), '__pxx_set_environ');
  WasmEmitEnvironFetch := True;
end;

{ strlen, synthesised, leaving the length in `lenL`. `ptrL` is unchanged.

  A hand-emitted loop, which this backend has done before — the interface
  dispatch at :4251 is the same block/loop pair — so the structure is not new
  ground. It is also self-contained and BALANCED: the block and the loop are
  opened and closed here, and the two branches are to depths 0 and 1, which
  are the loop and the block themselves. Nothing reaches past them, so the
  IR's own WasmDepthToLoop bookkeeping cannot see this construct at all.

  Not the `argv[i+1] - argv[i] - 1` shortcut. That reads a length out of the
  ADJACENCY of two pointers, which WASI does not promise and which is simply
  wrong for the last argument, where argv[argc] is not a pointer this block
  contains. A wrong length here is a wrong string, silently. }
procedure WasmEmitCStrLen(ptrL, lenL: Integer);
begin
  WasmI32Const(0);
  WasmLocalSet(lenL);
  WasmBlock(WT_VOID);
    WasmLoop(WT_VOID);
      WasmLocalGet(ptrL); WasmLocalGet(lenL); WasmOp($6A, 'i32.add');
      WasmMemOp($2D, 'i32.load8_u', 0, 0);
      WasmOp($45, 'i32.eqz');
      WasmBrIf(1);                           { NUL -> leave the block }
      WasmLocalGet(lenL); WasmI32Const(1); WasmOp($6A, 'i32.add');
      WasmLocalSet(lenL);
      WasmBr(0);                             { next byte }
    WasmEnd;
  WasmEnd;
end;

{ ParamCount. WASI's argc counts the program name, Pascal's ParamCount does
  not, so the answer is argc - 1. }
function WasmEmitArgCount: Boolean;
var argcL, vecL: Integer;
begin
  WasmEmitArgCount := False;
  if not WasmEmitArgvFetch(argcL, vecL) then Exit;
  if not WasmEmitArgvRelease(vecL) then Exit;
  WasmLocalGet(argcL);
  WasmI32Const(1);
  WasmOp($6B, 'i32.sub');
  WasmEmitArgCount := True;
end;

{ ArgStr(index, dest) — the two-argument statement form that a ParamStr(i)
  expression desugars into, with a hidden frozen temporary as the
  destination.

  Both destination shapes are handled in the one arm, because both reach it:
  a managed `string` gets PXXStrFromLit + PXXStrPublish through its SLOT
  address, and a frozen buffer gets PXXCStrToFrozen at the address the node
  itself evaluates to. Handling only the managed half would leave the far
  commoner desugared form refusing.

  RANGE-GUARDED, matching x86-64 and not riscv32 — the two register targets
  disagree, so this was checked rather than assumed. x86-64 compares the index
  against argc unsigned and yields '' when it is out of range
  (`EmitArgvToString`, symtab.inc:6048); riscv32 reads `argv[index]` for any
  index and documents that a huge one yields junk from past envp
  (ir_codegen_riscv32.inc:2523). The guarded answer is the one worth copying,
  and here it costs an unsigned compare and a typed `if`.

  The unsigned compare is deliberate: it folds the negative case into the same
  test, since a negative index is a very large unsigned one — which is also
  how x86-64 spells it. }
function WasmEmitArgStr(node: Integer): Boolean;
var argNode, valNode, argcL, vecL, ptrL, lenL, si, sym: Integer;
    pvt: Byte; f: Integer;
begin
  WasmEmitArgStr := False;
  argNode := IRB[node];
  if argNode = -1 then
  begin
    WasmUnsupported('ArgStr with no index argument');
    Exit;
  end;
  if IRB[argNode] = -1 then
  begin
    WasmUnsupported('ArgStr with no destination string');
    Exit;
  end;
  valNode := IRA[IRB[argNode]];

  ptrL := WasmAddLocal(WT_I32, 'argptr');
  lenL := WasmAddLocal(WT_I32, 'arglen');
  if not WasmEmitArgvFetch(argcL, vecL) then Exit;

  { ptr := (index u< argc) ? vec[index] : <the empty literal>.

    The out-of-range answer is the address of an interned '' rather than nil,
    so neither PXXCStrToFrozen nor the strlen loop ever meets a null pointer.
    An interned literal is laid out as an 8-byte length prefix followed by the
    characters and a NUL, so +8 is a valid empty C string by construction —
    the same address arithmetic the unhandled-exception wrapper uses. }
  si := InternStr('');
  WasmEmitValueAs(IRA[argNode], WT_I32, 'ArgStr index');
  if WasmBodyBroken then Exit;
  WasmLocalSet(lenL);                        { the index, reusing the local }
  WasmLocalGet(lenL);
  WasmLocalGet(argcL);
  WasmOp($49, 'i32.lt_u');
  WasmIf(WT_I32);
    WasmLocalGet(vecL);
    WasmLocalGet(lenL); WasmI32Const(4); WasmOp($6C, 'i32.mul');
    WasmOp($6A, 'i32.add');
    WasmMemOp($28, 'i32.load', 2, 0);
  WasmElse;
    WasmDataAddr(Strs[si].Offset + 8);
  WasmEnd;
  WasmLocalSet(ptrL);

  sym := -1;
  if IRKind[valNode] = IR_LOAD_SYM then sym := IRA[valNode];
  if (sym >= 0) and (Syms[sym].TypeKind = tyAnsiString)
     and not Syms[sym].IsArray then
  begin
    { Managed destination: build a handle from the bytes, then PUBLISH it into
      the slot, which is what releases whatever the slot held. Publishing and
      not storing — a raw store would leak the old handle. }
    f := WasmRuntimeHelper('PXXStrFromLit');
    WasmEmitCStrLen(ptrL, lenL);
    WasmLValueAddr(sym);
    WasmLocalGet(lenL);
    if not WasmParamValType(f, 0, pvt) then pvt := WT_I32;
    WasmWidenI32To(pvt);
    WasmLocalGet(ptrL);
    if not WasmCallRtl('PXXStrFromLit') then Exit;
    if not WasmCallRtl('PXXStrPublish') then Exit;
  end
  else
  begin
    { Frozen destination: a fixed buffer whose ADDRESS is the node's value,
      exactly as the register targets read it. PXXCStrToFrozen walks to the
      NUL itself, so no length is computed on this path. }
    WasmEmitValueAs(valNode, WT_I32, 'ArgStr destination');
    if WasmBodyBroken then Exit;
    WasmLocalGet(ptrL);
    if not WasmCallRtl('PXXCStrToFrozen') then Exit;
  end;

  if not WasmEmitArgvRelease(vecL) then Exit;
  WasmEmitArgStr := True;
end;

{ ===== the four managed-string scratch locals, allocated ON FIRST USE =====

  These are per-body wasm locals, reset to -1 at each body's start and
  allocated lazily. THE ALLOCATION BELONGS WITH THE USE, and putting it
  anywhere else is how one of them shipped an invalid module.

  `msval` was allocated in exactly ONE of the two paths that read it -- the
  managed-string STORE allocated it before calling WasmEmitOwnedStr, and
  WasmVariantPayload called the same routine without doing so. A Variant given
  a string value in a body with no managed store ahead of it therefore reached
  `WasmLocalSet(-1)`, and a negative local index is not an error in an LEB
  writer: `x shr 7` on -1 walks ten continuation bytes, so the module was
  WRITTEN and only a validator would say `unable to read u32 leb128` at a byte
  offset naming nothing. The compile printed `ok:`, the coverage report
  recorded no gap, and every check that stops at "did it build" passed.

  The other three were correct, and correct by three duplicated copies of the
  same `if < 0 then` triple -- which is precisely the shape that let the fourth
  drift. One accessor each, no copies, and a new use site cannot forget.
  bug-a-wasm32-emitted-a-negative-local-index-and-the-module-was-written-anyway }
function WasmScratchMsNew: Integer;
begin
  if WasmStrLocN < 0 then WasmStrLocN := WasmAddLocal(WT_I32, 'msnew');
  WasmScratchMsNew := WasmStrLocN;
end;

function WasmScratchMsSlot: Integer;
begin
  if WasmStrLocS < 0 then WasmStrLocS := WasmAddLocal(WT_I32, 'msslot');
  WasmScratchMsSlot := WasmStrLocS;
end;

function WasmScratchMsOld: Integer;
begin
  if WasmStrLocO < 0 then WasmStrLocO := WasmAddLocal(WT_I32, 'msold');
  WasmScratchMsOld := WasmStrLocO;
end;

function WasmScratchMsVal: Integer;
begin
  if WasmStrLocZ < 0 then WasmStrLocZ := WasmAddLocal(WT_I32, 'msval');
  WasmScratchMsVal := WasmStrLocZ;
end;

{ LoadFile(path, dst) -- builtin -100. Reads the whole file named by `path` into
  the managed string `dst`, releasing dst's old handle.

  The register targets call builtinheap's PXXStrLoadFile. This one calls
  PXXWasiLoadFile in compiler/builtin/wasibackend.pas instead, for the reason
  stated at that function: PXXStrLoadFile is written over PXXSysOpenRO /
  PXXSysLseek / PXXSysRead / PXXSysClose, and giving THOSE a wasm arm means
  either a third copy of the preopen model or a builtinheap -> wasibackend
  dependency that would drag the WASI preopen imports into every wasm32 module
  that merely allocates a string.

  The path operand goes through WasmEmitPathArg, the same helper the sys*
  family uses, so a managed and a frozen path behave identically here and
  there -- a second path-shape classifier is exactly the double case
  normalise-dont-special-case warns about, and the frozen arm is the one that
  would have stayed broken.

  The store is WasmEmitManagedStore's sequence written out, not a call to it:
  that procedure takes an IR node for the value, and the value here is a call
  result already on the operand stack. Same four steps, same order, and the
  release is LAST for the same reason -- `LoadFile(p, s)` where s is also the
  only holder of the old handle must not free the bytes before the new handle
  is stored. }
function WasmEmitLoadFile(node: Integer): Boolean;
var argNode, pathNode, dstNode, si, hp, dp: Integer;
begin
  WasmEmitLoadFile := False;
  argNode := IRB[node];
  if argNode = -1 then Exit;
  pathNode := IRA[argNode];
  if IRB[argNode] = -1 then Exit;
  dstNode := IRA[IRB[argNode]];
  if (IRKind[dstNode] <> IR_LOAD_SYM) or
     (Syms[IRA[dstNode]].TypeKind <> tyAnsiString) then Exit;
  si := IRA[dstNode];

  dp := WasmWriteHelper('PXXWasiLoadFile');
  if dp < 0 then Exit;
  hp := WasmWriteHelper('PXXStrDecRef');
  if hp < 0 then Exit;


  if not WasmEmitPathArg(pathNode) then Exit;
  WasmCall(WasmSlotForProc(dp), Procs[dp].Name);
  WasmLocalSet(WasmScratchMsNew);

  WasmLValueAddr(si);
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmScratchMsSlot);

  WasmLocalGet(WasmScratchMsSlot);
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(WasmScratchMsOld);

  WasmLocalGet(WasmScratchMsSlot);
  WasmLocalGet(WasmScratchMsNew);
  WasmMemOp($36, 'i32.store', 2, 0);

  WasmLocalGet(WasmScratchMsOld);
  WasmCall(WasmSlotForProc(hp), 'PXXStrDecRef');

  WasmEmitLoadFile := True;
end;

function WasmEmitBuiltin(node, p: Integer; isStmt: Boolean): Boolean;
var argNode: Integer; ctk: TTypeKind; atk: TTypeKind; want: Byte; wide: Boolean;
    fl: Integer; dtk: TTypeKind;
begin
  WasmEmitBuiltin := False;

  { ParamCount takes NO ARGUMENTS, so it has to be answered BEFORE the guard
    below — which refuses any builtin with an empty argument list, and would
    otherwise report it as an unlowerable `-55` forever. }
  if p = -Ord(tkArgCount) then
  begin
    WasmEmitBuiltin := WasmEmitArgCount;
    Exit;
  end;

  argNode := IRB[node];
  if argNode = -1 then Exit;

  if p = -Ord(tkArgStr) then
  begin
    WasmEmitBuiltin := WasmEmitArgStr(node);
    Exit;
  end;

  if (p = -Ord(tkSysOpen)) or (p = -Ord(tkSysRead)) or (p = -Ord(tkSyswrite))
     or (p = -Ord(tkSysClose)) or (p = -Ord(tkSysFchmod)) then
  begin
    WasmEmitBuiltin := WasmEmitSysCallFam(node, p, isStmt);
    Exit;
  end;

  if p = -100 then
  begin
    WasmEmitBuiltin := WasmEmitLoadFile(node);
    Exit;
  end;

  { --- casts and Ord: a value conversion, not a no-op --- }
  if WasmCastKind(p, ctk) then
  begin
    if not WasmScalarType(ctk, want) then Exit;
    WasmEmitValueAs(IRA[argNode], want, WasmBuiltinName(p));
    WasmEmitBuiltin := True;
    Exit;
  end;

  { Ord: the ORDINAL of its argument, which is the value itself for every type
    that has one. Its width is the argument's, not a fixed i32 — `Ord` of an
    Int64-backed enum would otherwise be wrapped silently. }
  if p = -Ord(tkOrd) then
  begin
    atk := WasmNodeResultType(IRA[argNode]);
    if not WasmScalarType(atk, want) then Exit;
    WasmEmitValueAs(IRA[argNode], want, 'Ord');
    WasmEmitBuiltin := True;
    Exit;
  end;

  { --- GetMem, New, and class instantiation ---

    The allocator is NOT written here. `PXXAlloc(size, align)` is an ordinary
    Pascal routine in the builtin unit, and every backend calls it — the x86-64
    path spends its lines saving registers around the call, which is the whole
    of what this target does not have to do. So the interesting part is not the
    heap at all; it is the four steps AFTER it, which are the same on every
    target and which wasm expresses with a scratch local instead of a stack
    slot.

    A FRESH local per allocation SITE, not one per body. `z[0] := A.Create;
    z[1] := B.Create` is three sites in one body, and a constructor argument
    may itself allocate — a shared local would be clobbered by the inner
    allocation between the outer store and the outer read. One local per site
    is correct by construction and costs a locals-vector entry. }
  if p = -Ord(tkGetMem) then
  begin
    WasmEmitBuiltin := WasmEmitGetMem(node);
    Exit;
  end;

  if p = -Ord(tkFreeMem) then
  begin
    WasmEmitBuiltin := WasmEmitFreeMem(node);
    Exit;
  end;

  if p = -SPECIAL_IN then
  begin
    WasmEmitBuiltin := WasmEmitSetIn(node);
    Exit;
  end;

  if p = -Ord(tkLength) then
  begin
    WasmEmitBuiltin := WasmEmitLength(IRA[argNode]);
    Exit;
  end;

  { --- Trunc / Round: the float->int conversion the coercion layer REFUSES to
    insert on its own, and this is why. Which one you get is a language
    decision (toward zero vs nearest-even), so it has to be asked for, and
    these two nodes are the ask.

    Both yield Int64, matching what the other backends' soft-float kernels
    return. Round is `nearest` then `trunc`: wasm's f64.nearest is
    round-half-to-EVEN, which is Pascal's Round exactly, so no correction
    follows it.

    DIVERGENCE, stated because it is real and not a bug to be fixed here: wasm's
    trunc_*_s TRAPS on NaN and on a value outside Int64, where x86-64 returns
    $8000000000000000 and aarch64 saturates. Our own targets already disagree
    about this, so there is no behaviour to match; a trap is the loudest of the
    three and the easiest to reason about. The non-trapping `trunc_sat` forms
    exist and would need a post-MVP feature; revisit if a real program depends
    on the value rather than on not crashing. --- }
  { --- SetLength on a managed string ---

    SetLength is builtin -102 for BOTH a dynamic array and a managed string,
    and the two are different routines with different arguments; the lvalue's
    type is what tells them apart. Both halves are implemented; the array one
    is below, and it takes a third argument the string one does not.

    PXXStrSetLen(slotAddr, n) takes the SLOT's address, not the handle: it
    allocates a fresh block, copies min(old, new) bytes, and PUBLISHES the new
    handle into the slot before releasing the old one. Handing it the handle
    would compile — every argument here is an i32 — and would write a heap
    pointer over the first word of the string's own characters.

    So the argument is WasmLValueAddr, which already answers slot-address for
    a `var s: string` parameter too (the ABI oracle derefs the frame slot).
    That is the whole of the var-param case the register backends spell out by
    hand (ir_codegen_riscv32.inc:2350). --- }
  { --- SetLength on a FROZEN string: builtin -101, and NOT the -102 above ---

    A frozen string owns its buffer and its length IS the inline prefix, so
    setting it is one store at that prefix's own width: no allocator, no
    handle, nothing to release, and no RTL call. That is why it has its own
    builtin code rather than a type test inside -102.

    This backend had no arm, so the body was emitted as `unreachable` and the
    program died with rc=134 the moment it reached SetLength on a `string[N]`.
    THE REFUSAL WAS CORRECT AND ITS NAME WAS NOT: the ticket recorded the cause
    as WasmEmitSetLenStr calling the managed PXXStrSetLen with an inline
    buffer, which is a real hazard in that procedure and is not this path —
    a frozen SetLength never reaches IR_SETLEN_STR at all. The diagnostic this
    backend already printed named the builtin correctly (`builtin SetLength on
    a frozen string (IR_CALL with proc index -101)`); the ticket's cause came
    from reading the plausible neighbour instead.

    riscv32 and xtensa had the identical hole and were closed the same way
    (a3c26785f). Three backends, one missing arm each, three unlike symptoms.
    WasmFrozenStoreLen owns the width, so no prefix size is named here.
    bug-a-wasm32-setlength-on-a-shortstring-traps }
  if p = -101 then
  begin
    if IRB[argNode] = -1 then
    begin
      WasmUnsupported('SetLength on a frozen string with no length argument');
      Exit;
    end;
    dtk := WasmStrTypeOf(IRA[argNode]);
    if not TypeIsFrozenString(dtk) then
    begin
      WasmUnsupported('SetLength on a frozen string whose destination is '
                      + WasmTypeKindName(dtk));
      Exit;
    end;
    WasmEmitValueAs(IRA[argNode], WT_I32, 'buffer address of SetLength');
    WasmEmitValueAs(IRA[IRB[argNode]], WT_I32, 'SetLength count');
    if WasmBodyBroken then Exit;
    WasmFrozenStoreLen(dtk);
    WasmEmitBuiltin := True;
    Exit;
  end;

  if p = -102 then
  begin
    if (IRKind[IRA[argNode]] = IR_LOAD_SYM)
       and (Syms[IRA[IRA[argNode]]].TypeKind = tyAnsiString)
       and not Syms[IRA[IRA[argNode]]].IsArray then
    begin
      if IRB[argNode] = -1 then
      begin
        WasmUnsupported('SetLength on a managed string with no length argument');
        Exit;
      end;
      WasmLValueAddr(IRA[IRA[argNode]]);
      WasmEmitValueAs(IRA[IRB[argNode]], WT_I32, 'SetLength count');
      if WasmBodyBroken then Exit;
      if not WasmCallRtl('PXXStrSetLen') then Exit;
      WasmEmitBuiltin := True;
    end;
    { --- SetLength on a DYNAMIC ARRAY ---

      PXXDynSetLen(slotAddr, n, desc) — the same slot-not-handle rule as the
      string call above, plus a DESCRIPTOR, because the routine has to know the
      element size to allocate and the element kind to release. The descriptor
      is `GetOrAllocSymRTTI(si)`, the SYMBOL's, which is what riscv32 uses on
      this flat path; the node-derived `GetOrAllocNodeDynDesc` is for a NESTED
      target (`SetLength(m[0], n)`), where the row has one fewer dimension than
      the symbol and the symbol's descriptor would say the wrong stride.

      WasmLValueAddr and NOT the IR_LEA node: LEA on a dynamic array yields the
      data pointer (see its arm), and PXXDynSetLen takes `arrSlot = nil` as
      "nothing to do", so handing it a fresh array's nil handle makes SetLength
      silently succeed and do nothing. riscv32 shipped exactly that bug
      (bug-a-riscv32-nested-dynamic-array-element-write-segfaults).

      The descriptor lands in Data[] and is filled by EmitRTTI, which is not
      target-gated, and relocated by WasmFillData, which already applies
      DataPtrFix. Both were checked before this arm was written rather than
      after it failed. --- }
    if (IRKind[IRA[argNode]] = IR_LEA)
       and (IRA[IRA[argNode]] >= 0)
       and Syms[IRA[IRA[argNode]]].IsArray
       and (Syms[IRA[IRA[argNode]]].ArrLen = -1) then
    begin
      if IRB[argNode] = -1 then
      begin
        WasmUnsupported('SetLength on a dynamic array with no length argument');
        Exit;
      end;
      WasmDynSetLenSlotAddr(IRA[IRA[argNode]]);
      WasmEmitValueAs(IRA[IRB[argNode]], WT_I32, 'SetLength count');
      if WasmBodyBroken then Exit;
      WasmDataAddr(GetOrAllocSymRTTI(IRA[IRA[argNode]]));
      if not WasmCallRtl('PXXDynSetLen') then Exit;
      WasmEmitBuiltin := True;
      Exit;
    end;
    { Anything else falls through and is refused by WasmEmitCall under the
      name it has always carried. What reaches here is a SetLength whose target
      is neither a scalar managed string nor a root dynamic array — a nested
      row, or a dyn array behind a field or an element — each of which is a
      slot address needing its own deref and its own descriptor. }
    Exit;
  end;

  if (p = -203) or (p = -204) then
  begin
    atk := WasmNodeResultType(IRA[argNode]);
    if TypeIsFloat(atk) then
    begin
      wide := (atk = tyDouble);
      if wide then WasmEmitValueAs(IRA[argNode], WT_F64, 'Trunc/Round')
      else WasmEmitValueAs(IRA[argNode], WT_F32, 'Trunc/Round');
      if WasmBodyBroken then Exit;
      if p = -204 then
      begin
        { $9E, not $9C. $9C is f64.floor, and the difference shows only on an
          exact half: Round(2.5) is 2 under both, Round(3.5) is 4 under nearest
          and 3 under floor. The slice picks halves either side of zero for
          exactly this reason, and it caught it on the first run. }
        if wide then WasmOp($9E, 'f64.nearest') else WasmOp($90, 'f32.nearest');
      end;
      if wide then WasmOp($B0, 'i64.trunc_f64_s')
      else WasmOp($AE, 'i64.trunc_f32_s');
    end
    else
    begin
      { Trunc/Round of an integer is identity, widened to the Int64 result. }
      WasmEmitValueAs(IRA[argNode], WT_I64, 'Trunc/Round of an integer');
    end;
    WasmEmitBuiltin := True;
    Exit;
  end;

  { --- Frac (-205) / Int (-206): the float intrinsics that stay FLOAT ---

    The pair above returns an INTEGER; this pair returns a real. `Int(x)` is
    the integer part as a Real and `Frac(x)` is `x - Int(x)`, both truncating
    toward zero, which is `f64.trunc` exactly — so there is no rounding
    question here and nothing to get subtly wrong about halves.

    The argument is promoted to f64 unconditionally, matching riscv32
    (:2475), and WasmEmitValueAs emits the convert for an integer one.

    THE RESULT IS NOT ALWAYS A DOUBLE. A C `(float)x` cast lowers to `Int(x)`
    with a tySingle result, so the node's own type has to be consulted and the
    double narrowed. Not hypothetical and not found here: riscv32 shipped it
    the other way and read double bits as a single —
    `(float)4294967296LL` came out 0 there while every other target was right
    (its comment at :2486). Copied deliberately rather than rediscovered. }
  if (p = -205) or (p = -206) then
  begin
    WasmEmitValueAs(IRA[argNode], WT_F64, 'Frac/Int argument');
    if WasmBodyBroken then Exit;
    if p = -206 then
      WasmOp($9D, 'f64.trunc')
    else
    begin
      { x - trunc(x), so the value is needed twice and a local is the only way
        to say that on a stack machine. A fresh local per SITE, for the same
        reason WasmEmitGetMem takes one: the argument of an inner Frac would
        otherwise clobber the outer one's saved copy. }
      fl := WasmAddLocal(WT_F64, 'fracarg');
      WasmLocalSet(fl);
      WasmLocalGet(fl);
      WasmLocalGet(fl);
      WasmOp($9D, 'f64.trunc');
      WasmOp($A1, 'f64.sub');
    end;
    if IntToTypeKind(IRTk[node]) = tySingle then
      WasmOp($B6, 'f32.demote_f64');
    WasmEmitBuiltin := True;
    Exit;
  end;
end;

{ ===== host imports =====

  `external 'lib' name 'sym'` and a wasm import are the same declaration. The
  two-part name a wasm import needs — a MODULE and a FIELD — is exactly what
  the Pascal form already carries and what the parser already records:
  ProcLibrary is the module, ProcExtName the field (pasparser_proc.inc:1298).
  Nothing had to be added to a shared file for this; both fields were already
  there and populated, used until now only by the ELF writers.

  That is what makes Phase 8's PAL a set of DECLARATIONS rather than a set of
  backend special cases: the WASI surface is spelled in Pascal source.

  A routine declared external but never called declares no import — and that is
  load-bearing, not an optimisation. A wasm host must supply EVERY declared
  import or instantiation fails, so a module declaring imports it does not use
  is a module that will not load. `builtin.pas` alone declares more externals
  than any wasm host provides. }
{ Declare (once) a host import this backend needs in its own right, and return
  its wasm function index. See WasmHostImpName. }
function WasmHostImport(const modName, fldName: AnsiString;
                        const params: array of Byte;
                        const results: array of Byte): Integer;
var i: Integer;
begin
  for i := 0 to WasmHostImpCount - 1 do
    if WasmHostImpName[i] = fldName then
    begin
      WasmHostImport := WasmHostImpIdx[i];
      Exit;
    end;
  if WasmHostImpCount > High(WasmHostImpName) then
    WasmFail('wasm: too many backend host imports');
  WasmHostImpName[WasmHostImpCount] := fldName;
  WasmHostImpIdx[WasmHostImpCount] :=
    WasmAddImportFunc(modName, fldName, WasmAddType(params, results));
  WasmHostImport := WasmHostImpIdx[WasmHostImpCount];
  Inc(WasmHostImpCount);
end;

function WasmImportIndex(p: Integer): Integer;
var modName, fldName: AnsiString;
begin
  WasmImportIndex := -1;
  if (p < 0) or (p >= MAX_PROCS) then
  begin
    WasmUnsupported('external proc index ' + WasmIntStr(p) + ' out of range');
    Exit;
  end;
  if WasmProcImpIdx[p] < 0 then
  begin
    if ProcExtName[p] >= 0 then fldName := Strs[ProcExtName[p]].Text
    else fldName := Procs[p].Name;
    { No library clause: `env` is the module name wasm-ld defaults to and the
      convention non-WASI host toolchains write. A WASI routine names its module
      explicitly — external 'wasi_snapshot_preview1' name 'fd_write'. }
    if ProcLibrary[p] >= 0 then modName := Strs[ProcLibrary[p]].Text
    else modName := 'env';
    WasmProcImpIdx[p] := WasmAddImportFunc(modName, fldName, WasmSigForProc(p));
  end;
  WasmImportIndex := WasmProcImpIdx[p];
end;

{ A string literal used as a VALUE is the address of its interned blob — the
  same thing every register backend loads with an immediate dataref, and the
  same address the write path already hands to PXXWriteFrozenW. What sits there
  is a frozen string buffer: an 8-byte length prefix, then the chars, then a
  nul (measured: `0a 00 00 00 00 00 00 00 'QWERTYUIOP'`). So a consumer may
  read it as a length-prefixed string or, from +8, as a PChar, which is what
  the variant engine does with it.

  Note this is IR_CONST_STR the VALUE, not the operand form the write path
  special-cases: there the literal's offset is known at the call site and the
  address never reaches the operand stack. Two shapes, one address computation,
  and WasmDataAddr is where both end up. }
procedure WasmEmitConstStr(node: Integer);
var sVal: AnsiString; si: Integer;
begin
  sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
  si := InternStr(sVal);
  WasmDataAddr(Strs[si].Offset);
end;

{ `external 'wasm' name '<instr>'` — the module name `wasm` is not a host
  module, it is THIS MACHINE, and the declaration lowers to the instruction
  inline rather than to an import.

  The alternative was a new intrinsic token, which means editing the shared
  lexer and defs.inc for something only one target can ever emit — and the
  point of a wasm instruction that Pascal cannot otherwise reach is that there
  will be a handful of them (memory.grow today, memory.size, memory.copy and
  the atomics later), not one. `external` already carries a module and a field
  and already means "this call is not an ordinary call"; the only thing being
  added is a reserved module name that resolves to the instruction set.

  It cannot collide with a real import: `wasm` is not a legal WASI module and a
  host that exported one would be answering for the machine it runs on.

  The memidx operand is written explicitly (0 — the single memory of an MVP
  module) rather than omitted: it is part of the ENCODING, not a default the
  reader can infer, and multi-memory would make it meaningful. }
function WasmInstrExtern(p: Integer; var op: Byte): Boolean;
var fld: AnsiString;
begin
  WasmInstrExtern := False;
  if (p < 0) or (p >= MAX_PROCS) then Exit;
  if ProcLibrary[p] < 0 then Exit;
  if Strs[ProcLibrary[p]].Text <> 'wasm' then Exit;
  if ProcExtName[p] >= 0 then fld := Strs[ProcExtName[p]].Text
  else fld := Procs[p].Name;
  if fld = 'memory.grow' then op := $40
  else if fld = 'memory.size' then op := $3F
  else
  begin
    { A typo here would otherwise become an import named `memory.gorw` that no
      host supplies, i.e. a module that fails to INSTANTIATE with no mention of
      the declaration that caused it. }
    WasmUnsupported('external ''wasm'' name ''' + fld + ''' — not a wasm '
                    + 'instruction this backend emits');
    Exit;
  end;
  WasmInstrExtern := True;
end;

{ ===== the wasm32 C variadic convention, caller half =====

  THE LAYOUT IS NOT A CHOICE MADE HERE. It is the one __pxx_va_arg_cross32
  already walks for i386-cdecl -- packed 4-byte slots, an 8-byte scalar taking
  two, nothing aligned to 8 -- and matching it is the entire reason this target
  needs no sixth reader. Getting it wrong is SILENT: the module still
  validates, and every argument after the mismatch reads half of its
  neighbour.

  WHY THE AREA IS ON THE SHADOW STACK rather than in a per-body buffer: the
  same reason WasmStrScratchPush gives. One reserved area per body means one
  address per body, and the nesting above is then two calls writing the same
  bytes. A push nests by construction.

  EVALUATION ORDER IS PRESERVED, which is why this runs AFTER the named
  arguments are already on the operand stack rather than before. Every sequence
  here is net-zero on that stack -- get/const/sub/tee/set for the area, an
  address/value/store per argument -- so the named values sitting underneath
  are untouched. Marshalling first would have been simpler and would have
  evaluated the tail before the head; C leaves that order unspecified, but
  unspecified is not a licence to differ from every other backend in this tree
  for no reason. }

{ The bytes one variadic argument occupies. False means the body is already
  marked unsupported. }
function WasmVaSlotBytes(valNode: Integer; const who: AnsiString;
                         var bytes: Integer): Boolean;
var vt: Byte;
begin
  WasmVaSlotBytes := False;
  bytes := 0;
  if not WasmNodeType(valNode, vt) then
  begin
    { AN AGGREGATE IN THE TAIL IS REFUSED, NOT GUESSED. cparser's reader arm
      for this target takes the pointer branch (size TARGET_PTR_SIZE, two
      derefs), so marshalling the struct's own bytes here would round-trip
      wrong while validating perfectly. Passing the address instead needs a
      stable copy with the call's lifetime, which is its own piece of work.
      Naming it is what keeps the two halves from disagreeing in silence. }
    WasmUnsupported('a struct, set or union in the variadic tail of ' + who
                    + ' is not marshalled on wasm32 yet (scalars only)');
    Exit;
  end;
  if (vt = WT_I64) or (vt = WT_F64) then bytes := 8 else bytes := 4;
  WasmVaSlotBytes := True;
end;

{ Marshal the arguments from firstExtra onward into a fresh shadow-stack area
  and leave its address on the operand stack as the trailing argument. Returns
  the scratch local, or -1 with the body marked unsupported. totalOut is what
  WasmVaAreaPop must add back. }
function WasmVaAreaPush(firstExtra: Integer; const who: AnsiString;
                        var totalOut: Integer): Integer;
var a, total, off, scr, step: Integer; vt: Byte;
begin
  WasmVaAreaPush := -1;
  totalOut := 0;
  if WasmVaDepth >= WASM_VA_DEPTH then
  begin
    WasmUnsupported('variadic calls nest more than '
                    + WasmIntStr(WASM_VA_DEPTH) + ' deep at ' + who);
    Exit;
  end;

  { PASS ONE SIZES THE AREA. Walking the list twice is not laziness: $sp moves
    exactly once, before any value is emitted, so the total has to be known
    before the first argument is evaluated. }
  total := 0;
  a := firstExtra;
  while a <> -1 do
  begin
    if not WasmVaSlotBytes(IRA[a], who, step) then Exit;
    Inc(total, step);
    a := IRB[a];
  end;
  { A call with `...` and no actual variadic argument still hands over a
    pointer -- va_start has to anchor somewhere, and a zero-byte push would
    anchor it at whatever sits below. Rounding to 16 keeps the callee's own
    frame 16-aligned under ours, the same rounding WasmStrScratchPush uses. }
  total := ((total + 15) div 16) * 16;

  if WasmVaPool[WasmVaDepth] < 0 then
    WasmVaPool[WasmVaDepth] :=
      WasmAddLocal(WT_I32, 'va' + WasmIntStr(WasmVaDepth));
  scr := WasmVaPool[WasmVaDepth];
  if scr < 0 then Exit;

  WasmGlobalGet(WasmGSp);
  WasmI32Const(total);
  WasmOp($6B, 'i32.sub');
  WasmLocalTee(scr);
  WasmGlobalSet(WasmGSp);

  { PASS TWO stores each argument at its slot. The depth is held across the
    value emits and only these, because that is the window in which a nested
    variadic call can appear. }
  Inc(WasmVaDepth);
  off := 0;
  a := firstExtra;
  while (a <> -1) and (not WasmBodyBroken) do
  begin
    if not WasmVaSlotBytes(IRA[a], who, step) then Break;
    if not WasmNodeType(IRA[a], vt) then Break;
    WasmLocalGet(scr);
    if off <> 0 then
    begin
      WasmI32Const(off);
      WasmOp($6A, 'i32.add');
    end;
    WasmEmitValueAs(IRA[a], vt, 'variadic argument to ' + who);
    if WasmBodyBroken then Break;
    { THE STORE IS WIDTH-BY-SLOT, NOT WIDTH-BY-TYPE, and that distinction is
      the one thing WasmTypeStore cannot be asked for here. A slot is four
      bytes whatever the declared type is narrower than, and the reader reads
      four; an i32.store8 would leave the upper three bytes holding whatever
      the previous call left on the shadow stack, which is a wrong value and
      not a crash. C's own default argument promotions mean a narrow type
      should never reach here, but "should never" is not a guard. }
    if vt = WT_F64 then WasmMemOp($39, 'f64.store', 3, 0)
    else if vt = WT_I64 then WasmMemOp($37, 'i64.store', 3, 0)
    else if vt = WT_F32 then WasmMemOp($38, 'f32.store', 2, 0)
    else WasmMemOp($36, 'i32.store', 2, 0);
    Inc(off, step);
    a := IRB[a];
  end;
  Dec(WasmVaDepth);
  if WasmBodyBroken then Exit;

  { The area's address IS the trailing argument. }
  WasmLocalGet(scr);
  totalOut := total;
  WasmVaAreaPush := scr;
end;

procedure WasmVaAreaPop(scr, total: Integer);
begin
  if scr < 0 then Exit;
  WasmLocalGet(scr);
  WasmI32Const(total);
  WasmOp($6A, 'i32.add');
  WasmGlobalSet(WasmGSp);
end;

{ A string literal as a managed-string HANDLE: blob+8 for a non-empty literal
  (any literal under NilPy), the nil handle for an empty Pascal one. The
  register backends' EmitStaticLitHandle rule, without its -O2 gate: this
  target has no other way to make the handle. }
procedure WasmEmitLitHandle(node: Integer);
var sVal: AnsiString; si: Integer;
begin
  sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
  si := InternStr(sVal);
  if (Length(sVal) > 0) or isNilPy then
    WasmDataAddr(Strs[si].Offset + 8)
  else
    WasmI32Const(0);
end;

procedure WasmEmitCall(node: Integer; isStmt: Boolean);
var p, argNode, i, nParams, impIdx: Integer; pvt: Byte;
    isInstr: Boolean; instrOp: Byte; savedLVW, savedCRA: Boolean;
    vaFirst, vaScr, vaTotal: Integer; isVariadic: Boolean;
begin
  p := IRA[node];
  if p < 0 then
  begin
    if WasmEmitBuiltin(node, p, isStmt) then Exit;
    { A BUILTIN ARM THAT RETURNED False WITH THE BODY ALREADY BROKEN IS NOT A
      GAP, AND NAMING IT AS ONE PUT A BUILTIN THIS BACKEND IMPLEMENTS INTO THE
      COVERAGE REPORT. Measured 2026-09-04 on test_anonymous_procedural_type:
      the report listed `builtin FreeMem (IR_CALL with proc index -46)` as a
      second distinct gap in main$0 — and wasm32 has had a working FreeMem arm
      all along. WasmEmitFreeMem exits False on `if WasmBodyBroken then Exit`,
      so once the method-pointer refusal above it had latched, the arm reported
      itself. Fixing the real gap made the FreeMem line vanish with no FreeMem
      code changed, which is the tell.

      The contract WasmEmitBuiltin states is `returns False for one it CANNOT
      lower, so the caller reports it by NAME rather than this function
      inventing a reason` — and the caller was reading False as `cannot lower`
      when it also means `gave up because something else already failed`. The
      discriminator is the latch: if the arm broke the body, a refusal with a
      more specific name is already recorded (its own, or the upstream one that
      stopped it), and adding the builtin's name on top only invents the second
      one. If it returned False WITHOUT breaking the body, there is no arm and
      the name is the whole report — which is the case this line exists for.

      This narrows the `and also` list only; WasmUnsupported keeps the FIRST
      reason as the body's name, so no body is renamed by this. }
    if not WasmBodyBroken then
      WasmUnsupported('builtin ' + WasmBuiltinName(p) + ' (IR_CALL with proc '
                      + 'index ' + WasmIntStr(p) + ')');
    Exit;
  end;
  impIdx := -1;
  instrOp := 0;
  isInstr := False;
  if (p < Length(ProcExternal)) and ProcExternal[p] then
  begin
    isInstr := WasmInstrExtern(p, instrOp);
    if WasmBodyBroken then Exit;
    if not isInstr then
    begin
      impIdx := WasmImportIndex(p);
      if impIdx < 0 then Exit;
    end;
  end;
  nParams := Procs[p].ParamCount;
  { A VARIADIC CALL IS ONLY THE VARIADIC CONVENTION WHEN WE EMIT BOTH ENDS.
    An IMPORT's signature is fixed by the host (WASI takes no variadic
    function) and an INSTRUCTION extern is two bytes with no call at all, so
    neither can be handed an extra parameter. They keep the refusal below,
    which names the call rather than producing a module the host rejects. }
  isVariadic := (p < Length(ProcVariadic)) and ProcVariadic[p]
                and (impIdx < 0) and (not isInstr);
  vaFirst := -1;
  vaScr := -1;
  vaTotal := 0;
  argNode := IRB[node];
  i := 0;
  while (argNode <> -1) and (not WasmBodyBroken) do
  begin
    if i >= nParams then
    begin
      { THE TAIL STARTS HERE and the rest of this loop is about DECLARED
        parameters, whose types come from Procs[p].Params. A variadic argument
        has no declared parameter to take a type from -- that is what makes it
        variadic -- so it is marshalled from its own node type instead, below,
        after every named value is on the stack. }
      if isVariadic then
      begin
        vaFirst := argNode;
        Break;
      end;
      WasmUnsupported('call to ' + Procs[p].Name + ' passes more than its '
                      + WasmIntStr(nParams) + ' parameters');
      Exit;
    end;
    if not WasmParamValType(p, i, pvt) then
    begin
      WasmUnsupported('argument ' + WasmIntStr(i) + ' of ' + Procs[p].Name
                      + ' has no wasm value type');
      Exit;
    end;
    { A BY-REFERENCE parameter is a WRITE POSITION, and saying so here is the
      whole fix for `var` forwarding on this target.

      IR_LEA on a scalar managed string is position-dependent (see WasmEmitLea):
      read position yields the HANDLE, write position yields the SLOT's address.
      An argument was walked in read position unconditionally — correct for a
      by-value parameter, and exactly wrong for a `var` one, which needs the
      slot so the callee can publish a new handle into it.

      Nothing catches this at the caller. The lowering emits the SAME
      `lea [sym=p]` node for all four uses of a `var s: AnsiString` parameter —
      `Length(p)`, `p[1]`, `p[1] := c`, and forwarding `p` into another `var`
      — so only the consumer can tell them apart, and the by-ref argument was
      the one consumer not asking. The result is an i32 either way, so the
      module VALIDATES and runs: the callee receives the string's DATA pointer
      as its slot address and writes through it.

      Measured, because the symptom is far from the cause: the wasm-hosted
      compiler trapped in PXXStrSetLen on a handle of 0x2f62696c — little-endian
      ASCII "lib/", the first four characters of the `lib/rtl/...` path that the
      slot was supposed to be POINTING at rather than holding.

      Only a by-value argument is a read. IsRef, not the SLOT-HOLDS oracle: the
      oracle is also true for open arrays and frozen-string VALUE parameters,
      which are reads and must keep loading.
      bug-wasm-hosted-compiler-faults-on-a-garbage-string-handle-in-the-unit-resolver }
    savedLVW := InLValueWrite;
    savedCRA := WasmConstRefArg;
    InLValueWrite := Procs[p].Params[i].IsRef;
    WasmConstRefArg := InLValueWrite and (i < MAX_PROC_PARAMS) and
                       ProcParamIsConst[p * MAX_PROC_PARAMS + i];
    { A string LITERAL reaching a by-value AnsiString parameter as itself.
      Its value is the blob address -- [len:8][chars] -- and a managed handle
      points at the chars, so the callee read its length from the 8 bytes
      BEFORE the blob. The register backends convert here
      (EmitAnsiStrFromInlineStringOf, which takes EmitStaticLitHandle's static
      block); this loop did not. Pascal never noticed, because its front end
      converts a literal before the call, but NilPy's direct pylib arms hand
      the literal over raw: `"ab" * 2` (pystr_repeat) trapped out of bounds.
      Same rule as EmitStaticLitHandle: a non-empty literal (any literal under
      NilPy) IS a static managed string, so its handle is blob+8 with no
      allocation and no retain; an empty Pascal literal is the nil handle.
      bug-a-a-nilpy-generator-slice-faults-out-of-bounds-under-wasm32 }
    if (Procs[p].Params[i].TypeKind = tyAnsiString) and
       (not Procs[p].Params[i].IsRef) and
       (IRA[argNode] >= 0) and (IRKind[IRA[argNode]] = IR_CONST_STR) then
      WasmEmitLitHandle(IRA[argNode])
    else
      WasmEmitValueAs(IRA[argNode], pvt, 'argument to ' + Procs[p].Name);
    InLValueWrite := savedLVW;
    WasmConstRefArg := savedCRA;
    Inc(i);
    argNode := IRB[argNode];
  end;
  if WasmBodyBroken then Exit;
  if i <> nParams then
  begin
    { wasm counts the operand stack, so a short call is a validation failure
      rather than a garbage register — but it is a validation failure in the
      CALLER, so say which call it was while that is still known. }
    WasmUnsupported('call to ' + Procs[p].Name + ' passes ' + WasmIntStr(i)
                    + ' of ' + WasmIntStr(nParams) + ' parameters');
    Exit;
  end;
  { THE VARIADIC AREA GOES ON BEFORE THE HIDDEN DESTINATION, matching the order
    WasmSigForProcSelf reserves the two trailing slots in. A variadic function
    that also returns an aggregate therefore takes ParamCount+2 parameters and
    every index is still computable without asking which of the two is
    present.

    Emitted even when the tail is EMPTY (`vaFirst = -1`): the callee's
    signature has the parameter unconditionally, so a `printf(s)` with no
    conversions still has to hand over an anchor. }
  if isVariadic then
  begin
    vaScr := WasmVaAreaPush(vaFirst, Procs[p].Name, vaTotal);
    if WasmBodyBroken then Exit;
  end;
  { The hidden destination goes on LAST, matching the trailing slot
    WasmSigForProc reserved. IRC is where the lowering already put it — the
    same field aarch64 reads for x8 — so nothing here allocates: the caller's
    scratch temp exists because ir.inc made one, and inventing a second would
    be a second answer to who owns the destination. }
  if ABIRetViaHiddenDestProc(p) then
  begin
    if IRC[node] < 0 then
    begin
      WasmUnsupported('call to ' + Procs[p].Name + ' returns an aggregate but'
                      + ' the lowering supplied no hidden destination');
      Exit;
    end;
    WasmEmitValueAs(IRC[node], WT_I32, 'hidden destination for ' + Procs[p].Name);
    if WasmBodyBroken then Exit;
  end;
  if isInstr then
  begin
    { The memidx byte is written to the BINARY and left off the TEXT, which is
      the one place these two legitimately differ. wat2wasm rejects an explicit
      memory operand outside multi-memory ("Specifying memory variable is not
      allowed"), while the binary encoding requires the byte unconditionally --
      so the bare mnemonic is what assembles back to exactly these two bytes,
      and the .wat stays a faithful oracle rather than an unassemblable one. }
    WasmBodyB(instrOp); WasmBodyB(0);
    if instrOp = $40 then WasmText('memory.grow') else WasmText('memory.size');
  end
  else if impIdx >= 0 then WasmCallImport(impIdx, Procs[p].Name)
  else WasmCall(WasmSlotForProc(p), Procs[p].Name);
  { A function called for its side effect leaves its result on the operand
    stack, and wasm requires the stack to be empty at the end of a statement.
    `drop` is that requirement, not a tidy-up. }
  if isStmt and Procs[p].IsFunc then WasmOp($1A, 'drop');
  { RELEASE THE AREA. Net-zero on the operand stack, so it is safe to run with
    a result sitting there; and it must run AFTER the call, because the callee
    reads through the pointer for as long as it holds its va_list. }
  if vaScr >= 0 then WasmVaAreaPop(vaScr, vaTotal);
  if impIdx < 0 then
  begin
    { A hidden-dest call's VALUE is the destination pointer the callee hands
      back, so it is an i32 regardless of what the declared result type would
      have mapped to — WasmProcResult answers about the aggregate and would say
      no. }
    if ABIRetViaHiddenDestProc(p) then pvt := WT_I32
    else if not WasmProcResult(p, pvt) then pvt := WT_I32;
    WasmEmitPostCall(pvt, Procs[p].IsFunc and not isStmt);
  end;
end;

{ ===== indirect calls =====

  wasm has no code addresses. A function is reachable through a `call` (a
  static index) or through a `call_indirect` (a runtime index into a table),
  and nothing in the language turns a function into a number you can do
  arithmetic on. So `@Proc`, a procedural variable, a VMT slot and an RTTI
  method entry all become the same thing here: a TABLE INDEX.

  That is a smaller change than it sounds, and the reason is worth stating
  because the plan predicted otherwise. The frontends never write a code
  address into `Data[]` — they cannot, because no address exists while `Data[]`
  is being built. They record a RELOCATION (`AddMethodFix`, emit.inc:103, the
  one append point) and the writer resolves it. The ELF writers resolve it to
  `entry + BodyAddr`; this backend resolves it to a table index. Same list,
  same shape, different meaning, and no shared file has to know.

  Phase 0 checked the one thing that could have made indices unusable: whether
  any code ORDERS or does arithmetic on a procedure address. `lib/rtl/
  scheduler.pas` is the only place, and it is the coroutine stack-frame builder
  — already out of scope for this target.

  Index 0 is never handed out. An MVP table element that no segment writes is
  null and `call_indirect` through it traps, so a nil procedural variable — a
  zeroed VMT slot, an uninitialised procvar — traps on call for free, with no
  reserved dummy function and no explicit compare at the call site. }

{ A proc's table index, assigned on first demand. THE one place a proc becomes
  an index; both consumers ask here rather than deriving it. }
function WasmTableIndex(p: Integer): Integer;
begin
  if (p < 0) or (p >= MAX_PROCS) then
  begin
    WasmUnsupported('proc index ' + WasmIntStr(p) + ' out of range');
    WasmTableIndex := 0;
    Exit;
  end;
  if WasmProcTabIdx[p] < 0 then
    WasmProcTabIdx[p] := WasmTableAdd(WasmSlotForProc(p));
  WasmTableIndex := WasmProcTabIdx[p];
end;

{ `@Proc` — the address of a routine, as a table index. }
procedure WasmEmitProcAddr(node: Integer);
begin
  WasmI32Const(WasmTableIndex(IRA[node]));
end;

{ The arguments of an indirect or virtual call, pushed in order, starting at
  parameter `startIdx` — 0 for an ordinary indirect call, 1 for a virtual one
  whose Self has already been emitted and teed. Shared by both because the
  marshalling is identical (wasm has no calling convention to differ over), and
  because a caller and a callee that count parameters separately can disagree,
  which wasm reports at the CALLER. }
function WasmEmitIndArgs(sigProc, firstArg, startIdx: Integer;
                         const what: AnsiString; var vaFirst: Integer): Boolean;
var argNode, i, nParams: Integer; pvt: Byte; savedLVW, savedCRA: Boolean;
begin
  WasmEmitIndArgs := False;
  vaFirst := -1;
  nParams := Procs[sigProc].ParamCount;
  argNode := firstArg;
  i := startIdx;
  while (argNode <> -1) and (not WasmBodyBroken) do
  begin
    if i >= nParams then
    begin
      { a C variadic signature: the tail is the caller's to marshal, as the
        direct call does (WasmVaAreaPush), after the named arguments.
        bug-wasm-a-call-past-32-parameters-and-an-indirect-variadic-call-build-a-broken-module }
      if (sigProc < Length(ProcVariadic)) and ProcVariadic[sigProc] then
      begin
        vaFirst := argNode;
        Break;
      end;
      WasmUnsupported(what + ' passes more than its ' + WasmIntStr(nParams)
                      + ' parameters');
      Exit;
    end;
    if not WasmParamValType(sigProc, i, pvt) then
    begin
      WasmUnsupported('argument ' + WasmIntStr(i) + ' of ' + what
                      + ' has no wasm value type');
      Exit;
    end;
    { By-reference argument = write position. Same rule as the direct-call
      loop above, and it has to be repeated here rather than shared: a virtual
      or procedural-variable call reaches its arguments through this function
      alone, so leaving it out would fix `Outer(p)` and leave `p.Method(q)`
      broken in exactly the way that is hardest to attribute. }
    savedLVW := InLValueWrite;
    savedCRA := WasmConstRefArg;
    InLValueWrite := Procs[sigProc].Params[i].IsRef;
    WasmConstRefArg := InLValueWrite and (i < MAX_PROC_PARAMS) and
                       ProcParamIsConst[sigProc * MAX_PROC_PARAMS + i];
    WasmEmitValueAs(IRA[argNode], pvt, 'argument to ' + what);
    InLValueWrite := savedLVW;
    WasmConstRefArg := savedCRA;
    Inc(i);
    argNode := IRB[argNode];
  end;
  if WasmBodyBroken then Exit;
  if i <> nParams then
  begin
    WasmUnsupported(what + ' passes ' + WasmIntStr(i) + ' of '
                    + WasmIntStr(nParams) + ' parameters');
    Exit;
  end;
  WasmEmitIndArgs := True;
end;

{ A call through a value: a procedural variable, or a VMT slot already loaded.
  IRA = the callee value, IRB = the argument chain, IRIVal = the proc whose
  declaration is the SIGNATURE (not a callee — nothing calls it). }
procedure WasmEmitCallInd(node: Integer; isStmt: Boolean);
var sigProc, nSelf, k, argChain, vaFirst, vaScr, vaTotal: Integer; pvt: Byte;
begin
  sigProc := Integer(IRIVal[node]);
  if (sigProc < 0) or (sigProc >= MAX_PROCS) then
  begin
    WasmUnsupported('indirect call with no signature');
    Exit;
  end;
  { IRC = THE EXTRA LEADING SELF ARGUMENTS, 0 or 1 — the field ir.inc documents
    where it builds this node, and which this backend used to ignore. A method
    pointer prepends Self to the argument chain WITHOUT the signature proc
    growing a parameter, so both the argument loop and the type index have to
    step over it; taking the count from the node rather than re-deriving it
    from the callee's shape is what keeps those two in step. }
  nSelf := IRC[node];
  if nSelf < 0 then nSelf := 0;
  argChain := IRB[node];
  for k := 1 to nSelf do
  begin
    if argChain = -1 then
    begin
      WasmUnsupported('method-pointer call has no Self argument');
      Exit;
    end;
    WasmEmitValueAs(IRA[argChain], WT_I32, 'Self of a method-pointer call');
    if WasmBodyBroken then Exit;
    argChain := IRB[argChain];
  end;
  if not WasmEmitIndArgs(sigProc, argChain, 0, 'indirect call', vaFirst) then Exit;
  { the variadic area, between the named arguments and the hidden
    destination: the order WasmSigForProcSelf reserves, as the direct call. }
  vaScr := -1;
  vaTotal := 0;
  if (sigProc < Length(ProcVariadic)) and ProcVariadic[sigProc] then
  begin
    vaScr := WasmVaAreaPush(vaFirst, 'indirect call', vaTotal);
    if WasmBodyBroken then Exit;
  end;
  { THE HIDDEN DESTINATION GOES ON LAST, before the table index, matching the
    trailing slot WasmSigForProc reserved for it -- the same order the DIRECT
    call uses, and it has to be the same order because both ends of a
    call_indirect are checked against one signature.

    Driven off ABIRetViaHiddenDestProc(sigProc), NOT off `IRCallDest >= 0`,
    which is what the refusal this replaces tested. The signature reserves the
    slot from the predicate, so the predicate is the only thing that can keep
    the two in step; a call site that asked a different question would push a
    different number of operands than the type it is being validated against
    and fail in the wasm VALIDATOR, at the module level, naming nothing.
    Missing dest is refused by name rather than silently skipped, exactly as
    the direct call does. }
  if ABIRetViaHiddenDestProc(sigProc) then
  begin
    if IRCallDest[node] < 0 then
    begin
      WasmUnsupported('indirect call returns an aggregate but the lowering'
                      + ' supplied no hidden destination');
      Exit;
    end;
    WasmEmitValueAs(IRCallDest[node], WT_I32,
                    'hidden destination of an indirect call');
    if WasmBodyBroken then Exit;
  end;
  { The table index goes on TOP, after the arguments — call_indirect pops it
    first. }
  WasmEmitValueAs(IRA[node], WT_I32, 'indirect call target');
  if WasmBodyBroken then Exit;
  WasmCallIndirect(WasmSigForProcSelf(sigProc, nSelf));
  if isStmt and Procs[sigProc].IsFunc then WasmOp($1A, 'drop');
  if vaScr >= 0 then WasmVaAreaPop(vaScr, vaTotal);
  { A hidden-dest call's VALUE is the destination pointer the callee hands
    back, so it is an i32 whatever the declared result would have mapped to.
    WasmProcResult answers about the AGGREGATE and would say no. }
  if ABIRetViaHiddenDestProc(sigProc) then pvt := WT_I32
  else if not WasmProcResult(sigProc, pvt) then pvt := WT_I32;
  WasmEmitPostCall(pvt, Procs[sigProc].IsFunc and not isStmt);
end;

{ VMT dispatch. IRA = first arg (Self is argument 0), IRB chains them, IRC =
  the proc whose declaration is the signature, IRIVal = the VMT slot.

  Self is needed TWICE — once as argument 0 and once to load the VMT — and the
  operand stack yields it once, so it is teed into a scratch local. That is the
  whole difference from an ordinary indirect call; the register backends spill
  every argument to make room and then reload, which is machinery this target
  does not need.

  The slot stride is *8 on every target (ir.inc:7332): the data blob keeps
  8-byte slots and a 32-bit target puts its value in the low dword. PtrSize is
  4 here, so an i32 load at slot*8 reads exactly the four bytes WasmFillData
  wrote the table index into. }
procedure WasmEmitVirtualCall(node: Integer; isStmt: Boolean);
var sigProc, slot, argNode: Integer; pvt: Byte;
begin
  sigProc := IRC[node];
  slot := Integer(IRIVal[node]);
  if (sigProc < 0) or (sigProc >= MAX_PROCS) then
  begin
    WasmUnsupported('virtual call with no signature');
    Exit;
  end;
  argNode := IRA[node];
  if argNode = -1 then
  begin
    WasmUnsupported('virtual call with no Self argument');
    Exit;
  end;
  if not WasmParamValType(sigProc, 0, pvt) then pvt := WT_I32;
  if pvt <> WT_I32 then
  begin
    WasmUnsupported('virtual call whose Self is not a pointer');
    Exit;
  end;
  if WasmLocalSelf < 0 then WasmLocalSelf := WasmAddLocal(WT_I32, 'vself');
  { argument 0, kept }
  WasmEmitValueAs(IRA[argNode], WT_I32, 'Self of a virtual call');
  if WasmBodyBroken then Exit;
  WasmLocalTee(WasmLocalSelf);
  if not WasmEmitIndArgs(sigProc, IRB[argNode], 1, 'virtual call', WasmVaNone) then Exit;
  { THE HIDDEN DESTINATION GOES ON LAST, before the table index, matching the
    trailing slot WasmSigForProc reserved for it -- the same order the DIRECT
    call uses, and it has to be the same order because both ends of a
    call_indirect are checked against one signature.

    Driven off ABIRetViaHiddenDestProc(sigProc), NOT off `IRCallDest >= 0`,
    which is what the refusal this replaces tested. The signature reserves the
    slot from the predicate, so the predicate is the only thing that can keep
    the two in step; a call site that asked a different question would push a
    different number of operands than the type it is being validated against
    and fail in the wasm VALIDATOR, at the module level, naming nothing.
    Missing dest is refused by name rather than silently skipped, exactly as
    the direct call does. }
  if ABIRetViaHiddenDestProc(sigProc) then
  begin
    if IRCallDest[node] < 0 then
    begin
      WasmUnsupported('virtual call returns an aggregate but the lowering'
                      + ' supplied no hidden destination');
      Exit;
    end;
    WasmEmitValueAs(IRCallDest[node], WT_I32,
                    'hidden destination of a virtual call');
    if WasmBodyBroken then Exit;
  end;
  { vmt := [Self];  index := [vmt + slot*8] }
  WasmLocalGet(WasmLocalSelf);
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmMemOp($28, 'i32.load', 2, slot * 8);
  WasmCallIndirect(WasmSigForProc(sigProc));
  if isStmt and Procs[sigProc].IsFunc then WasmOp($1A, 'drop');
  if ABIRetViaHiddenDestProc(sigProc) then pvt := WT_I32
  else if not WasmProcResult(sigProc, pvt) then pvt := WT_I32;
  WasmEmitPostCall(pvt, Procs[sigProc].IsFunc and not isStmt);
end;

{ ===== control flow =====

  wasm has no jumps, so an unstructured CFG cannot be emitted directly. The
  standard answer, and the one PLAN.md's Phase 3 names, is a DISPATCH LOOP: the
  body is cut into basic blocks, a `$pc` local holds the block to run next, and
  one `br_table` at the top of a loop jumps to it. The blocks are nested so
  that breaking out of exactly k of them lands at basic block k's code:

      block                    ;; $exit
        loop                   ;; $L
          block ... block      ;; B(n-1) ... B0, B0 innermost
            local.get $pc
            br_table 0 1 ... n-1  (default n+1 -> $exit)
          end                  ;; B0 ends, so:
          <code of block 0>
          end                  ;; B1 ends, so:
          <code of block 1>
          ...
          end                  ;; B(n-1) ends
          <code of block n-1>
        end                    ;; falling off a loop EXITS it — no back edge
      end

  Two things fall out of this shape that are worth stating, because both look
  like omissions:

  * **Fallthrough costs nothing.** Block k's code is the last thing inside
    B(k+1), so falling off the end of B(k+1) lands exactly on block k+1's code.
    A block that ends without a jump therefore emits no branch at all — not an
    optimisation, just what the nesting already means.
  * **A stale $pc is harmless.** $pc is read at the dispatch and nowhere else,
    and the dispatch is only reached by a `br` that is always immediately
    preceded by setting it. So a conditional jump may set $pc and then NOT
    branch, and the value is simply never read.

  A body with no control flow at all skips the whole construction and emits its
  statements flat, which keeps the .wat oracle readable for the simple cases
  where reading it is how you debug. }

{ The depth of the dispatch loop, counted outward from inside block blk's code:
  that code sits inside B(blk+1)..B(n-1) and the loop, so the loop is n-1-blk
  levels out. $exit is one further. These two lines are the entire reason this
  scheme is delicate — a depth is a property of WHERE THE BRANCH SITS, not of
  where it goes, so it cannot be checked by looking at the target. }
function WasmDepthToLoop(blk: Integer): Integer;
begin
  WasmDepthToLoop := WasmBlockCount - 1 - blk;
end;

{ One further out than the loop. Branching here leaves the dispatch entirely
  and lands on the instruction after the outer block's `end` — which is where
  the epilogue starts, so `br $exit` IS an early return. }
function WasmDepthToExit(blk: Integer): Integer;
begin
  WasmDepthToExit := WasmBlockCount - blk;
end;

{ Resolve a jump target to its basic block, refusing a label this body never
  defined rather than reading a stale entry. }
function WasmTargetBlock(lbl: Integer): Integer;
begin
  WasmTargetBlock := 0;
  if (lbl < 0) or (lbl >= MAX_IR) or (WasmLabelStamp[lbl] <> WasmBodySerial) then
  begin
    WasmUnsupported('jump to label ' + WasmIntStr(lbl)
                    + ', which this body does not define');
    Exit;
  end;
  WasmTargetBlock := WasmLabelBlock[lbl];
end;

procedure WasmEmitJump(node, blk: Integer);
begin
  WasmI32Const(WasmTargetBlock(IRA[node]));
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmLocalPc);
  WasmBr(WasmDepthToLoop(blk));
end;

procedure WasmEmitJumpIfFalse(node, blk: Integer);
var ctk: TTypeKind; cvt: Byte;
begin
  WasmI32Const(WasmTargetBlock(IRA[node]));
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmLocalPc);
  { The condition is tested AT ITS OWN WIDTH. Coercing it to i32 first would be
    an i32.wrap_i64, which discards the high half — riscv32 shipped exactly
    that bug (bug-32bit-truthiness-high-half, ir_codegen_riscv32.inc:3673): a
    nonzero Int64 whose low word happens to be zero tests as FALSE. wasm has
    i64.eqz, so the full-width test is one instruction and the narrowing never
    has to happen. }
  ctk := WasmEmitNode(IRB[node]);
  if WasmBodyBroken then Exit;
  if not WasmScalarType(ctk, cvt) then
  begin
    WasmUnsupported('condition of type ' + WasmIntStr(Ord(ctk)));
    Exit;
  end;
  if cvt = WT_I64 then WasmOp($50, 'i64.eqz')
  else if cvt = WT_I32 then WasmOp($45, 'i32.eqz')
  else
  begin
    WasmUnsupported('float condition');
    Exit;
  end;
  { eqz answered "the condition was false", which is precisely when this jump
    is taken. }
  WasmBrIf(WasmDepthToLoop(blk));
end;

{ ===== exceptions =====

  THE WHOLE MECHANISM, because it is small and the reason it is small is the
  interesting part.

  Every other backend reaches a landing pad through an ADDRESS: a setjmp buffer
  holds one, longjmp restores the stack and jumps to it, and a raise stub walks
  the handler chain doing that. A wasm module has no code addresses at all —
  calls are function indices, branches are structural — so none of that is
  expressible, and `exception_emit.inc`'s wasm arm emits no runtime bytes.

  What replaces it is two questions asked at two places:

    at a RAISE, and after every CALL that could have raised:
        is the innermost handler frame MINE?
          yes -> $pc := its pad, br $dispatch          (handled here)
          no  -> set $exc_pending, restore $sp, return (propagate outward)

  "Mine" is `[$exc_top + FP] = $fp`, which is why a handler frame carries the
  $fp that pushed it. The chain itself is the SAME runtime chain every register
  backend keeps, in the same shared BSS slot (BSS_EXC_TOP), so nothing new is
  stored and nothing in a shared file changed to store it.

  The pad is a BASIC BLOCK NUMBER, and branching to a computed one costs
  exactly what branching to a constant one costs, because $pc is already a
  variable feeding a br_table. That is a property of the dispatch LAYOUT rather
  than anything about exceptions — any control transfer whose target is data
  instead of syntax is free here — and it is what makes the dynamic pad
  affordable. The prototype assumed static pads; against the real IR they are
  not reconstructible, because a `try` emits TWO EXC_LEAVEs per EXC_ENTER and
  `EXC_LEAVE n` pops several frames at a point the lexically following code is
  still inside. A linear scan derives the wrong nesting SILENTLY.
  devdocs/dev/wasm/phase5-exceptions.md carries the worked case.

  NOT IMPLEMENTED and filed rather than hidden: a proc CLEANUP frame, which is
  what releases managed locals when an exception unwinds THROUGH a frame rather
  than being caught in it. wasm32 sits outside TargetHasProcCleanupFrame
  exactly as xtensa does, deliberately in xtensa's case and now in ours —
  bug-a-managed-locals-leak-on-an-unwind-on-wasm32-and-xtensa. An unwind leak
  prints nothing, which is why it is a ticket and not a comment. }

{ The pending flag. A wasm GLOBAL rather than a BSS word: it is read after every
  call in a program that uses exceptions, so it is the one piece of this that is
  hot, and a global is a register where a BSS word is a load. Allocated on FIRST
  USE so that a program containing no `raise` emits a module with no trace of
  any of this — which is also what keeps every pre-existing slice byte-for-byte
  what it was. }
function WasmExcPendGlobal: Integer;
begin
  if WasmGExcPend < 0 then
    WasmGExcPend := WasmAddGlobal('exc_pending', WT_I32, True, 0);
  WasmExcPendGlobal := WasmGExcPend;
end;

{ The address of one of the compiler-owned status words. They are 8 bytes wide
  because the shared allocator sizes them for a 64-bit target; here they are
  WRITTEN as i64 (so the high half is never stale garbage from a previous
  value) and READ as i32 (because that is the width of everything on this
  target). Writing i32 and reading i32 would work today and would leave a
  half-initialised word for the first 64-bit reader to find. }
procedure WasmBssAddr(off: Integer);
begin
  WasmI32Const(WASM_BSS_BASE + off);
end;

procedure WasmBssLoad(off: Integer);
begin
  WasmBssAddr(off);
  WasmMemOp($28, 'i32.load', 2, 0);
end;

{ value (i32) is already on the stack -> store it into the status word }
procedure WasmBssStoreFromStack(off: Integer; scratch: Integer);
begin
  WasmLocalSet(scratch);
  WasmBssAddr(off);
  WasmLocalGet(scratch);
  WasmOp($AD, 'i64.extend_i32_u');
  WasmMemOp($37, 'i64.store', 2, 0);
end;

procedure WasmBssStoreConst(off: Integer; v: Integer);
begin
  WasmBssAddr(off);
  WasmI64Const(v);
  WasmMemOp($37, 'i64.store', 2, 0);
end;

{ The address of this body's handler frame number k. }
procedure WasmExcFrameAddr(k: Integer);
begin
  WasmLocalGet(WasmLocalFp);
  if k > 0 then
  begin
    WasmI32Const(k * WASM_EXCF_SIZE);
    WasmOp($6A, 'i32.add');
  end;
end;

function WasmExcTop: Integer;
begin
  if WasmExcTopLocal < 0 then
    WasmExcTopLocal := WasmAddLocal(WT_I32, 'exctop');
  WasmExcTop := WasmExcTopLocal;
end;

{ A zero of the body's result type, for the propagate path's `return`. The
  value is DEAD — the caller spills it and then branches on the pending flag
  before ever reading it — but wasm has no notion of a dead value, so a
  function with a result must return one on every path. Floats go through
  reinterpret because this encoder has no f32/f64 const emitter, the same route
  IR_CONST_INT takes for a float literal. }
procedure WasmPushZeroOf(vt: Byte);
begin
  if vt = WT_I64 then WasmI64Const(0)
  else if vt = WT_F64 then
  begin
    WasmI64Const(0);
    WasmOp($BF, 'f64.reinterpret_i64');
  end
  else if vt = WT_F32 then
  begin
    WasmI32Const(0);
    WasmOp($BE, 'f32.reinterpret_i32');
  end
  else
    WasmI32Const(0);
end;

{ Leave this invocation with the exception still armed: restore $sp, produce a
  dead result if the signature needs one, and `return`.

  `return` rather than a branch to the epilogue, and that choice is load-bearing
  in a way worth stating: branching to the epilogue would need the dispatch
  blocks to exist, so EVERY body containing a call would have to grow a
  br_table it otherwise does not need. `return` restores nothing on its own —
  hence the explicit $sp write here, which is the same two instructions the
  epilogue does. }
procedure WasmEmitExcPropagate;
begin
  WasmLocalGet(WasmLocalFp);
  WasmI32Const(WasmCurFrame);
  WasmOp($6A, 'i32.add');
  WasmGlobalSet(WasmGSp);
  if WasmCurNRes = 1 then WasmPushZeroOf(WasmCurResVt);
  WasmReturn;
end;

{ Take the exception somewhere: into this body's innermost handler if the chain
  head belongs to this invocation, otherwise out of the function.

  `extra` is how many wasm blocks deep the caller has opened beyond the basic
  block's own nesting — the `if` of a post-call check, for instance — because a
  `br` depth counts wasm's structural nesting and not the IR's.

  The `[top + FP]` load happens even when top is 0, reading address 8. That is
  a legal read of a mapped page (linear memory starts at 0 and $sp starts at
  65536), the AND discards it, and it costs one load instead of a branch. Note
  the contrast with the frozen-string guard, where the equivalent trick would
  read `handle - 8` at 0xFFFFFFF8 and trap: whether an eager load is free
  depends on the ADDRESS it computes, not on the shape of the condition. }
procedure WasmEmitUnwind(blk, extra: Integer);
begin
  if WasmExcHasHandler then
  begin
    WasmBssLoad(BSS_EXC_TOP);
    WasmLocalTee(WasmExcTop);
    WasmI32Const(0);
    WasmOp($47, 'i32.ne');
    WasmLocalGet(WasmExcTop);
    WasmMemOp($28, 'i32.load', 2, WASM_EXCF_FP);
    WasmLocalGet(WasmLocalFp);
    WasmOp($46, 'i32.eq');
    WasmOp($71, 'i32.and');
    WasmIf(WT_VOID);
      { This frame owns it, so it is no longer pending — it is being handled.
        The OBJECT stays in BSS_EXC_OBJ, which is what a bare `raise;` re-arms
        from and what IR_EXC_STORE binds to `on E: T do`. }
      WasmI32Const(0);
      WasmGlobalSet(WasmExcPendGlobal);
      WasmLocalGet(WasmExcTop);
      WasmMemOp($28, 'i32.load', 2, WASM_EXCF_PAD);
      WasmLocalSet(WasmLocalPc);
      WasmBr(WasmDepthToLoop(blk) + extra + 1);
    WasmEnd;
  end;
  WasmEmitExcPropagate;
end;

{ After a call. Emitted only when the PROGRAM uses exceptions at all — if no
  `raise` exists anywhere, no call can raise, and every module that existed
  before this phase is unchanged byte for byte. ExceptionUsed is the frontend's
  own flag, set by EnableExceptionRuntime, so this is the same question the
  shared code already asked rather than a second answer to it. }
procedure WasmEmitExcCheck;
begin
  if not ExceptionUsed then Exit;
  if WasmBodyBroken then Exit;
  WasmGlobalGet(WasmExcPendGlobal);
  WasmIf(WT_VOID);
    WasmEmitUnwind(WasmCurBlk, 1);
  WasmEnd;
end;

{ Index into WasmCRLocal. The four wasm value types are $7F..$7C, descending,
  so this is a subtraction rather than a case. }
function WasmVtIndex(vt: Byte): Integer;
begin
  if (vt <= WT_I32) and (vt >= WT_F64) then WasmVtIndex := WT_I32 - vt
  else WasmVtIndex := 0;
end;

{ Everything a call site owes the exception mechanism.

  The RESULT IS SPILLED FIRST, and that is the rule the prototype found by
  getting it wrong: the check ends in a `br` on the unwind path, and a branch
  cannot carry a half-built expression with it. Landing the result in a local
  before the check makes the check's control flow independent of whatever
  expression the call sits inside.

  An IMPORT is exempt. A wasm import is a host function; it cannot set our
  pending flag, because the flag is a global of this module and the host has no
  Pascal `raise`. Checking after one would be a check that can never fire. }
procedure WasmEmitPostCall(spillVt: Byte; hasResult: Boolean);
var k: Integer;
begin
  if not ExceptionUsed then Exit;
  if WasmBodyBroken then Exit;
  if hasResult then
  begin
    k := WasmVtIndex(spillVt);
    if WasmCRLocal[k] < 0 then
      WasmCRLocal[k] := WasmAddLocal(spillVt, 'callres');
    WasmLocalSet(WasmCRLocal[k]);
    WasmEmitExcCheck;
    WasmLocalGet(WasmCRLocal[k]);
  end
  else
    WasmEmitExcCheck;
end;

{ `try` — push a handler frame. No setjmp, no branch: entering the pad is the
  raise site's job, not this one's. }
procedure WasmEmitExcEnter(node: Integer);
var k, pad: Integer;
begin
  k := WasmExcSlot[node];
  if (k < 0) or (k >= WasmExcSites) then
  begin
    WasmUnsupported('exception frame slot out of range — the pre-pass and the '
                    + 'emit pass disagree about this body');
    Exit;
  end;
  pad := WasmTargetBlock(IRA[node]);
  if WasmBodyBroken then Exit;

  WasmExcFrameAddr(k);
  WasmBssLoad(BSS_EXC_TOP);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_PREV);

  WasmExcFrameAddr(k);
  WasmI32Const(pad);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_PAD);

  WasmExcFrameAddr(k);
  WasmLocalGet(WasmLocalFp);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_FP);

  WasmBssAddr(BSS_EXC_TOP);
  WasmExcFrameAddr(k);
  WasmOp($AD, 'i64.extend_i32_u');
  WasmMemOp($37, 'i64.store', 2, 0);
end;

{ Pop n frames. n is a compile-time constant and is small — it is the nesting
  depth a `break` or `Exit` jumps out of — so it is unrolled rather than
  looped. }
procedure WasmEmitExcLeave(node: Integer);
var i, n: Integer;
begin
  n := IRA[node];
  if n < 1 then n := 1;
  for i := 1 to n do
  begin
    WasmBssAddr(BSS_EXC_TOP);
    WasmBssLoad(BSS_EXC_TOP);
    WasmMemOp($28, 'i32.load', 2, WASM_EXCF_PREV);
    WasmOp($AD, 'i64.extend_i32_u');
    WasmMemOp($37, 'i64.store', 2, 0);
  end;
end;

{ Pop ONE exception frame. The idiom WasmEmitExcLeave unrolls, named once so the
  proc cleanup frame's two exits cannot spell it differently from each other. }
procedure WasmEmitExcPop;
begin
  WasmBssAddr(BSS_EXC_TOP);
  WasmBssLoad(BSS_EXC_TOP);
  WasmMemOp($28, 'i32.load', 2, WASM_EXCF_PREV);
  WasmOp($AD, 'i64.extend_i32_u');
  WasmMemOp($37, 'i64.store', 2, 0);
end;

{ Push this body's PROC CLEANUP FRAME. Structurally identical to
  WasmEmitExcEnter -- prev, pad, fp, then publish -- because it IS a handler
  frame; the only difference is that its pad number comes from the reservation
  rather than from an IR label, and that nothing in the IR refers to it. }
procedure WasmEmitProcCleanupEnter;
begin
  WasmExcFrameAddr(WasmCleanupSlot);
  WasmBssLoad(BSS_EXC_TOP);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_PREV);

  WasmExcFrameAddr(WasmCleanupSlot);
  WasmI32Const(WasmCleanupBlk);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_PAD);

  WasmExcFrameAddr(WasmCleanupSlot);
  WasmLocalGet(WasmLocalFp);
  WasmMemOp($36, 'i32.store', 2, WASM_EXCF_FP);

  WasmBssAddr(BSS_EXC_TOP);
  WasmExcFrameAddr(WasmCleanupSlot);
  WasmOp($AD, 'i64.extend_i32_u');
  WasmMemOp($37, 'i64.store', 2, 0);
end;

{ The pad: release, re-arm, leave. Reached only from WasmEmitUnwind, which has
  already cleared the pending flag on the way in because it believes it found a
  HANDLER -- this frame is not one, so the flag is set again below and the
  exception carries on out of this function.

  THE BRANCH ABOVE IT IS NOT OPTIONAL. The dispatch nests so that block k's code
  is the last thing inside B(k+1); the pad is the last block, so its code sits
  immediately after the last REAL block's, and normal completion would walk
  straight into it and propagate an exception nothing raised. `br 2` from inside
  the pad's own still-open block reaches $exit: depth 0 is that block, 1 the
  dispatch loop, 2 the outer $exit block. Counting outward from where the branch
  SITS is the whole delicacy of this scheme, as WasmDepthToLoop's header says.

  The frame is popped BEFORE the release, so a release that raises -- a
  destructor that throws -- cannot re-enter this same pad and loop. }
procedure WasmEmitProcCleanupPad(retSym: Integer);
begin
  WasmBr(2);                          { last real block -> $exit, not into the pad }
  WasmEnd;                            { closes B(pad); the pad's code follows }
  WasmEmitExcPop;
  WasmEmitManagedLocals(True, retSym);
  WasmI32Const(1);
  WasmGlobalSet(WasmExcPendGlobal);   { still pending: this frame did not handle it }
  WasmEmitExcPropagate;               { restore $sp and return }
end;

{ `raise E` — arm the status words and unwind. A bare `raise;` inside a handler
  arrives with IRA = -1 and re-arms from whatever is still in the slots, which
  is the same contract every other backend reads. }
procedure WasmEmitRaise(node, blk: Integer);
begin
  if IRA[node] <> -1 then
  begin
    WasmEmitValueAs(IRA[node], WT_I32, 'the raised value');
    if WasmBodyBroken then Exit;
    WasmBssStoreFromStack(BSS_EXC_OBJ, WasmExcTop);
    WasmBssStoreConst(BSS_EXC_CLS, Integer(IRIVal[node]));
  end;
  WasmI32Const(1);
  WasmGlobalSet(WasmExcPendGlobal);
  WasmEmitUnwind(blk, 0);
end;

{ Bind a compiler-owned status word to a Pascal variable — `on E: T do` reads
  the object, and the signal family reads four more. One load, a different
  offset; IRExcStoreSlot picks which, and it is shared, so the signal three
  cost this backend nothing. }
procedure WasmEmitExcStore(node: Integer);
var si: Integer; vt: Byte;
begin
  si := IRA[node];
  if (si < 0) or not WasmSlotType(si, vt) then Exit;
  WasmLValueAddr(si);
  WasmBssLoad(IRExcStoreSlot(node));
  if vt = WT_I64 then WasmOp($AD, 'i64.extend_i32_u');
  WasmTypeStore(Syms[si].TypeKind, vt);
end;

procedure WasmEmitExcPark(node: Integer);
begin
  WasmEmitValueAs(IRA[node], WT_I32, 'a saved exception');
  if WasmBodyBroken then Exit;
  WasmBssStoreFromStack(IRExcStoreSlot(node), WasmExcTop);
end;

procedure WasmEmitExcClear;
begin
  WasmBssStoreConst(BSS_EXC_OBJ, 0);
  WasmBssStoreConst(BSS_EXC_CLS, 0);
  WasmBssStoreConst(BSS_EXC_ADDR, 0);
end;

{ A handler arm's class test. MATCH jumps to the NEXT arm when the class does
  not match; MATCH_HIT jumps to the BODY when it does — two opcodes for one
  comparison with opposite senses, and the sense is the only difference. }
procedure WasmEmitExcMatch(node, blk: Integer; hit: Boolean);
begin
  WasmI32Const(WasmTargetBlock(IRA[node]));
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmLocalPc);
  WasmBssLoad(BSS_EXC_CLS);
  WasmI32Const(Integer(IRIVal[node]));
  if hit then WasmOp($46, 'i32.eq') else WasmOp($47, 'i32.ne');
  WasmBrIf(WasmDepthToLoop(blk));
end;

{ IR_TERMINATE is two statements wearing one opcode: `Halt(n)` when IRIVal is
  AN_HALT, and an early `Exit` otherwise (ir_codegen_riscv32.inc's arm makes the
  same split). Exit is a branch out of the dispatch to the epilogue, which is
  what every register backend spells as "jump to the procedure epilogue". Halt
  is a process-level operation with no wasm instruction at all — it needs WASI's
  proc_exit import, which arrived in Phase 6 — so it is refused by name rather than
  quietly returning, which would turn `Halt(1)` into success. }
procedure WasmEmitTerminate(node, blk: Integer);
begin
  if IRIVal[node] = AN_HALT then
  begin
    { Halt(n) must EXIT WITH n — the failure this arm exists to avoid is
      `Halt(7)` returning 0, which is a program's failure signal vanishing
      with no diagnostic (bug-a-halt-n-exits-zero-on-hosted-riscv32, the same
      mistake on a different target).

      Declared by the backend rather than named by an `external` declaration,
      because `Halt` is an IR op: there is no Pascal call site to hang the
      declaration on, and the RTL's PXXExitProcess reaches it through the same
      IR op rather than through a routine of its own.

      `unreachable` follows because proc_exit does not return. wasm does not
      know that — its type is (i32) -> () — so without it the validator goes on
      checking a path that cannot be taken, and a `Halt` in a function with a
      result fails validation for the missing value. `unreachable` is
      polymorphic and says exactly what is true here. }
    if IRA[node] <> -1 then
      WasmEmitValueAs(IRA[node], WT_I32, 'the Halt exit code')
    else
      WasmI32Const(0);
    WasmCallImport(WasmHostImport('wasi_snapshot_preview1', 'proc_exit',
                                  [WT_I32], []), 'proc_exit');
    WasmBodyUnreachable;
    Exit;
  end;
  WasmBr(WasmDepthToExit(blk));
end;

{ ===== write / writeln =====

  wasm has no syscall instruction, so there is no inline write to emit. That
  turns out to cost nothing, because the RTL already contains a target-neutral
  console-output family — PXXWriteNL / PXXWriteDecW / PXXWriteCharW /
  PXXWriteBoolW / PXXWriteStrMW / PXXWriteFrozenW / PXXWriteCStr / PXXWritePad
  in builtinheap.pas — written when hosted riscv32 hit the same wall, with the
  comment "any backend could adopt them". This one does, unchanged.

  They format into a local buffer and emit ONE PXXSysWrite, and they contain no
  `write` STATEMENT, which is what stops this arm recursing into itself.

  PXXSysWrite has a CPU_WASM32 arm now (bug-a-pxxsyswrite-has-no-wasm32-arm,
  done), so these print. The unit has to be IN the build, which is the
  pasparser_prog.inc write arm's job; a helper still missing fails the build
  through WasmRuntimeHelper rather than lowering to `unreachable`.

  Argument types come from the CALLEE's declared parameters rather than being
  assumed, exactly as WasmEmitCall does it: a helper parameter declared
  NativeInt is i32 on wasm32 and i64 on a 64-bit target, and assuming either is
  how an i32/i64 mismatch gets in without a diagnostic. }

function WasmWriteHelper(const nm: AnsiString): Integer;
begin
  WasmWriteHelper := WasmRuntimeHelper(nm);
end;

{ Push a compile-time integer as the callee's parameter i wants it. }
procedure WasmWriteConstArg(p, i: Integer; v: Int64);
var vt: Byte;
begin
  if not WasmParamValType(p, i, vt) then
  begin
    WasmUnsupported('write: parameter ' + WasmIntStr(i) + ' of '
                    + Procs[p].Name + ' has no wasm value type');
    Exit;
  end;
  if vt = WT_I64 then WasmI64Const(v) else WasmI32Const(v);
end;

{ Push an IR value as the callee's parameter i wants it. }
procedure WasmWriteValueArg(p, i, valNode: Integer);
var vt: Byte;
begin
  if not WasmParamValType(p, i, vt) then
  begin
    WasmUnsupported('write: parameter ' + WasmIntStr(i) + ' of '
                    + Procs[p].Name + ' has no wasm value type');
    Exit;
  end;
  WasmEmitValueAs(valNode, vt, 'write argument to ' + Procs[p].Name);
end;

procedure WasmEmitWrite(node: Integer);
var
  valNode, wid, decs, si, hp, scFrac, scExp, scr: Integer;
  sVal: AnsiString;
  tk: TTypeKind;
begin
  { A write to StdErr: every writer here is a builtinheap helper, so pointing
    PXXOutFd at fd 2 for this one node is the whole fix (WASI's fd 2 is
    stderr). The register backends do the same in their node emitters.
    bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    hp := WasmWriteHelper('PXXOutToStdErr');
    if hp >= 0 then WasmCall(WasmSlotForProc(hp), 'PXXOutToStdErr');
    WasmEmitWrite(node);
    hp := WasmWriteHelper('PXXOutToStdOut');
    if hp >= 0 then WasmCall(WasmSlotForProc(hp), 'PXXOutToStdOut');
    WriteFdWrapped := False;
    Exit;
  end;
  if IRKind[node] = IR_WRITELN then
  begin
    hp := WasmWriteHelper('PXXWriteNL');
    if hp < 0 then Exit;
    WasmCall(WasmSlotForProc(hp), 'PXXWriteNL');
    Exit;
  end;

  valNode := IRA[node];
  wid  := IRB[node];      { field width, 0 = none }
  decs := IRC[node];      { decimals; -1 none, -2 native float, -3 PChar }

  { A literal is already a frozen string in Data[] — an 8-byte length prefix
    followed by the chars — which is precisely PXXWriteFrozenW's argument, so
    the padding and the write are one call rather than the two the register
    backends need. }
  if IRKind[valNode] = IR_CONST_STR then
  begin
    sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
    si := InternStr(sVal);
    hp := WasmWriteHelper('PXXWriteFrozenW');
    if hp < 0 then Exit;
    WasmDataAddr(Strs[si].Offset);
    WasmWriteConstArg(hp, 1, wid);
    WasmCall(WasmSlotForProc(hp), 'PXXWriteFrozenW');
    Exit;
  end;

  if decs = -3 then
  begin
    hp := WasmWriteHelper('PXXWriteCStr');
    if hp < 0 then Exit;
    WasmWriteValueArg(hp, 0, valNode);
    WasmCall(WasmSlotForProc(hp), 'PXXWriteCStr');
    Exit;
  end;

  tk := IntToTypeKind(IRTk[node]);

  { --- write of a float: the three RTL writers, all taking the double by
    ADDRESS ---

    Which one is the same three-way choice every register backend makes
    (ir_codegen_riscv32.inc:2860), read off `decs`: a non-negative decimal
    count is the fixed form, -2 is the native form, anything else is
    scientific with the digit split SciFormatFor derives from the field width.
    The selection is shared; only the spill is this target's problem.

    THE SPILL GOES ON THE SHADOW STACK, not in a reserved frame slot. The
    frame is the obvious place and it is wrong here for exactly the reason the
    Char scratch above documents: one reserved area per body is one ADDRESS
    per body, and `WriteLn(a, b)` or a float whose value is itself a call
    would share it. A push nests by construction. It also has to be a push
    rather than bytes below $sp, because the writer is a CALL and its frame
    goes below $sp — writing the double there would put it inside the callee.

    Reserved BEFORE the value is evaluated, which is what makes a nested call
    in the value safe: that call's frame lands below the reservation rather
    than on top of it. }
  if TypeIsFloat(tk) then
  begin
    if decs >= 0 then hp := WasmWriteHelper('PXXWriteFloatFixed')
    else if decs = -2 then hp := WasmWriteHelper('PXXWriteFloatNat')
    else hp := WasmWriteHelper('PXXWriteFloatSci');
    if hp < 0 then Exit;
    scr := WasmAddLocal(WT_I32, 'fltspill');
    WasmStrScratchPush(scr);
    WasmLocalGet(scr);
    { Always a DOUBLE, whatever the source width — the writers take one, and a
      tySingle argument is promoted here rather than at three call sites. }
    WasmEmitValueAs(valNode, WT_F64, 'float write');
    if WasmBodyBroken then Exit;
    WasmMemOp($39, 'f64.store', 3, 0);
    WasmLocalGet(scr);
    if decs >= 0 then
    begin
      WasmWriteConstArg(hp, 1, decs);
      WasmWriteConstArg(hp, 2, wid);
    end
    else if decs <> -2 then
    begin
      { Sci takes (fracdigits, expdigits) in the two arguments the fixed form
        uses for (decimals, width) — the same asymmetry riscv32 calls out. }
      SciFormatFor(wid, Ord(tk), scFrac, scExp);
      WasmWriteConstArg(hp, 1, scFrac);
      WasmWriteConstArg(hp, 2, scExp);
    end;
    if WasmBodyBroken then Exit;
    WasmCall(WasmSlotForProc(hp), Procs[hp].Name);
    WasmStrScratchPop(scr);
    Exit;
  end;

  if tk = tyVariant then
  begin
    { The runtime picks the format from the slot's TAG, so a variant write is
      one call taking the slot ADDRESS and no width form -- as on i386, arm32
      and riscv32. It refused here for exactly as long as this backend had no
      variant at all; the address is what WasmVariantAddr answers. }
    hp := WasmWriteHelper(WriteVariantHelperName);
    if hp < 0 then Exit;
    WasmVariantAddr(valNode);
    if WasmBodyBroken then Exit;
    WasmCall(WasmSlotForProc(hp), WriteVariantHelperName);
    { The writer converts through the variant runtime, which can raise; check
      as after any call. bug-a-wasm32-a-raise-inside-a-variant-operator-in-a-write-escapes-its-try }
    WasmEmitExcCheck;
    Exit;
  end;

  if tk = tyChar then hp := WasmWriteHelper('PXXWriteCharW')
  else if tk = tyBoolean then hp := WasmWriteHelper('PXXWriteBoolW')
  else if tk = tyAnsiString then
  begin
    { An OWNED handle (concat, fresh call result) is released by the write, or
      every print of one leaks a block -- see x86-64 IR_WRITE. }
    if IRNodeOwnsManagedStr(valNode) then
      hp := WasmWriteHelper('PXXWriteStrMWOwned')
    else
      hp := WasmWriteHelper('PXXWriteStrMW');
  end
  { THE ONE HELPER CHOICE ON THIS BACKEND. The two differ only in the prefix
    they read — PXXWriteFrozenW takes a machine word and writes from +8,
    PXXWriteFrozenBW takes one byte and writes from +1 — and the caller knows
    which at COMPILE time, which is why they are two procedures and not one with
    a width argument (builtinheap.pas:2679 states that reasoning).

    The kind must come from the VALUE, not from IRTk[node]: the IR tags every
    frozen string tyString, and picking the wide helper for a shortstring reads
    its length byte plus seven characters as a length — a write() of most of the
    address space rather than a misformatted field.

    The other frozen write site in this routine, the IR_CONST_STR arm above,
    deliberately does NOT make this choice: an interned literal is laid out in
    Data[] with an 8-byte prefix by construction and is never a tyShortString
    variable, so it keeps the wide helper permanently. }
  else if TypeIsFrozenString(tk) then
  begin
    if WasmStrTypeOf(valNode) = tyShortString then
      hp := WasmWriteHelper('PXXWriteFrozenBW')
    else
      hp := WasmWriteHelper('PXXWriteFrozenW');
  end
  else if KindIsWord(tk) or (tk = tyUnknown) then
    hp := WasmWriteHelper('PXXWriteDecW')
  else
  begin
    WasmUnsupported('write of type kind ' + WasmIntStr(IRTk[node])
                    + ' has no RTL helper on this target');
    Exit;
  end;
  if hp < 0 then Exit;

  WasmWriteValueArg(hp, 0, valNode);
  if Procs[hp].Name = 'PXXWriteDecW' then
  begin
    { (v: Int64; uns: NativeInt; wid: NativeInt) — `uns` decides how the 64-bit
      pattern is read, and it must follow the value's OWN signedness, not the
      helper parameter's. tyUnknown is treated as signed, as everywhere else. }
    if (tk <> tyUnknown) and not TypeSigned(tk) then
      WasmWriteConstArg(hp, 1, 1)
    else
      WasmWriteConstArg(hp, 1, 0);
    WasmWriteConstArg(hp, 2, wid);
  end
  else
    WasmWriteConstArg(hp, 1, wid);
  if WasmBodyBroken then Exit;
  WasmCall(WasmSlotForProc(hp), Procs[hp].Name);
end;

{ ===== record-RTTI descriptor cells =====

  A record's ARC walk is one RTL call — PXXRecordRetain(recAddr, desc) — and
  `desc` is the address of the record's RTTI blob. Every register backend spells
  that with a code->data relocation (`mov rsi, @data, -(RECORD_RTTI_DATAREF_BASE
  + ...)`), resolved in compiler.pas against UClsRTTIOff after EmitRTTI.

  This backend cannot: it has no code->data fixups at all, because it emits
  every address inline as a constant, and the blob's offset does not EXIST while
  bodies are being emitted — EmitRTTI runs after the whole codegen pass.

  So the descriptor is reached through one INDIRECTION instead of one
  relocation: an 8-byte cell in Data[], loaded at the use site. The cell is
  filled by the mechanism that already fills every other data->data pointer in
  this module — AddDataPtrFix, resolved by WasmFillData — so there is no second
  relocation scheme here, only a second CUSTOMER of the existing one. The fix is
  registered in WasmFinishMemory, which is the first point where UClsRTTIOff is
  populated and still before WasmFillData runs.

  One cell per recId, not per site: the memo is what keeps a record copied in
  forty places from reserving forty identical cells. }
function WasmLateDataCellFor(sent: Integer): Integer;
var i: Integer;
begin
  WasmLateDataCellFor := -1;
  for i := 0 to WasmLateDataCount - 1 do
    if WasmLateDataSent[i] = sent then
    begin
      WasmLateDataCellFor := WasmLateDataCell[i];
      Exit;
    end;
  if WasmLateDataCount >= WASM_MAX_LATEDATA then
  begin
    WasmUnsupported('too many distinct late-resolved data references in one'
                    + ' module (record descriptors, metaclass values, TypeInfo'
                    + ' headers and NilPy signatures share one table, which'
                    + ' holds ' + WasmIntStr(WASM_MAX_LATEDATA) + ')');
    Exit;
  end;
  { 8 bytes, matching the RTTI blobs' pointer slots: WasmFillData writes the
    address into the LOW dword and leaves the high one zero, which is the same
    shape a 32-bit ELF target uses and what an i32 load at +0 reads. }
  WasmLateDataCell[WasmLateDataCount] := DataLen;
  for i := 0 to 7 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  WasmLateDataSent[WasmLateDataCount] := sent;
  WasmLateDataCellFor := WasmLateDataCell[WasmLateDataCount];
  Inc(WasmLateDataCount);
end;

{ Put the address a sentinel stands for on the operand stack, through its cell. }
procedure WasmLateDataAddr(sent: Integer);
var cell: Integer;
begin
  cell := WasmLateDataCellFor(sent);
  if cell < 0 then Exit;
  WasmDataAddr(cell);
  WasmMemOp($28, 'i32.load', 2, 0);
end;

{ A record (or class) descriptor, by record id. The one caller shape that names
  its subject rather than a sentinel, kept because six call sites read better
  for it -- and because the id->sentinel conversion then exists once. }
procedure WasmRecDescAddr(recId: Integer);
begin
  WasmLateDataAddr(-(RECORD_RTTI_DATAREF_BASE + (recId - REC_UCLASS_BASE)));
end;


{ ===== the sys* intrinsic family =====

  `sysopen` / `sysread` / `syswrite` / `sysclose` / `sysfchmod` are the raw
  file primitives the compiler bootstraps on, and on every NATIVE target they
  are not calls at all — the backend emits a `syscall` instruction inline
  (ir_codegen.inc:8023). That is exactly why `compiler.pas` needs no RTL and
  links no PAL, which is a design goal rather than an accident.

  wasm has no syscall instruction. Anything emitted here has to be a CALL, and
  WASI's `path_open` is capability-based — a guest cannot open a path, only a
  path RELATIVE to a directory the host granted it — so the callee is a few
  hundred lines of preopen bookkeeping. It lives in `compiler/builtin/
  wasibackend.pas`, injected on wasm32 only (pasparser_prog.inc), NOT in the
  PAL: the compiler deliberately does not link the PAL, and linking it to get
  file I/O would trade the design goal for the feature.

  So this arm is a plain argument marshal plus a `WasmCallRtl`. All the
  interesting work is on the other side of the call. }

{ Leave a NUL-TERMINATED C string pointer for `path` on the operand stack.

  Two shapes, and they are the same two the x86-64 arm distinguishes
  (ir_codegen.inc:8036): a MANAGED string's handle already points at
  nul-terminated characters, so the value IS the pointer; a FROZEN string is an
  [len:8][chars] buffer with no terminator promised, so a NUL has to be written
  at chars+len first and the pointer is buffer+8.

  Getting this wrong is not a crash — `path_open` would be handed a length it
  reads past, and the failure would surface as a mysterious ENOENT on a path
  that visibly exists. }
function WasmEmitPathArg(valNode: Integer): Boolean;
var sym, lenL, adrL: Integer;
begin
  WasmEmitPathArg := False;
  sym := -1;
  if (IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LEA) then
    sym := IRA[valNode];

  if (sym >= 0) and (Syms[sym].TypeKind = tyAnsiString)
     and not Syms[sym].IsArray then
  begin
    { Managed: the handle is the path. nil is a real possibility (an empty
      managed string is nil by this RTL's model), and path_open would fault on
      it, so it becomes a pointer to a NUL instead of a trap. }
    WasmEmitValueAs(valNode, WT_I32, 'sysopen path');
    if WasmBodyBroken then Exit;
    adrL := WasmAddLocal(WT_I32, 'pathp');
    WasmLocalTee(adrL);
    WasmOp($45, 'i32.eqz');
    WasmIf(WT_I32);
      WasmDataAddr(Strs[InternStr('')].Offset + 8);
    WasmElse;
      WasmLocalGet(adrL);
    WasmEnd;
    WasmEmitPathArg := True;
    Exit;
  end;

  if sym < 0 then
  begin
    WasmUnsupported('a sys* path argument that is neither a managed nor a '
                    + 'frozen string variable');
    Exit;
  end;

  { Frozen: write the terminator, then hand over the CHARACTERS. The store is
    what EmitTerminateString does on x86-64, spelled as one i32.store8.

    The kind comes from the symbol rather than the node: this is a path
    ARGUMENT, so the buffer whose prefix is being read is the variable's own,
    and Syms[] is what records its width. }
  adrL := WasmAddLocal(WT_I32, 'pathbuf');
  lenL := WasmAddLocal(WT_I32, 'pathlen');
  WasmLValueAddr(sym);
  WasmLocalTee(adrL);
  WasmFrozenLoadLen(Syms[sym].TypeKind);
  WasmLocalSet(lenL);
  WasmLocalGet(adrL);
  WasmFrozenToChars(Syms[sym].TypeKind);
  WasmLocalGet(lenL);
  WasmOp($6A, 'i32.add');
  WasmI32Const(0);
  WasmMemOp($3A, 'i32.store8', 0, 0);
  WasmLocalGet(adrL);
  WasmFrozenToChars(Syms[sym].TypeKind);
  WasmEmitPathArg := True;
end;

{ EVERY arm below must drop its result in statement position. The ordinary
  call path does this for itself (`if isStmt and Procs[p].IsFunc then drop`,
  :3007) but WasmEmitBuiltin returns before reaching it, so a builtin arm owns
  its own stack discipline. All five callees are functions, and `sysclose(fd);`
  / `sysfchmod(fd, 420);` are both ordinary statements in real code — leaving
  their results behind is a validation failure at module load
  ("expected 0 elements on the stack for fallthru"), which is the good
  direction: wasm refuses the module rather than running with a drifting
  operand stack the way a register target would silently leak a register. }
function WasmEmitSysCallFam(node, p: Integer; isStmt: Boolean): Boolean;
var a1, a2, a3: Integer; nm: AnsiString;

  { Named WasmSysDone and not `Done`: tools/forwardlint.py FLATTENS nested
    functions, so a short nested name collides with any global spelled the
    same — `done` at lexer.inc:1465 — and the lint reports a use-before-
    declaration that is not real. Same reason rparser.inc:1131 spells its
    helper RStrOfLit rather than Lit. }
  function WasmSysDone(ok: Boolean): Boolean;
  begin
    if ok and isStmt then WasmOp($1A, 'drop');
    WasmSysDone := ok;
  end;

begin
  WasmEmitSysCallFam := False;
  a1 := IRB[node];
  if a1 = -1 then
  begin
    WasmUnsupported(WasmBuiltinName(p) + ' with no arguments');
    Exit;
  end;

  if p = -Ord(tkSysOpen) then
  begin
    a2 := IRB[a1];
    if a2 = -1 then
    begin
      WasmUnsupported('sysopen with no flags argument');
      Exit;
    end;
    if not WasmEmitPathArg(IRA[a1]) then Exit;
    WasmEmitValueAs(IRA[a2], WT_I32, 'sysopen flags');
    if WasmBodyBroken then Exit;
    { mode: the third argument when present, else 0 — which is what the x86-64
      arm hardcodes (`MovRaxImm(0)` into rdx), so this is not a new default. }
    a3 := IRB[a2];
    if a3 <> -1 then WasmEmitValueAs(IRA[a3], WT_I32, 'sysopen mode')
    else WasmI32Const(0);
    if WasmBodyBroken then Exit;
    WasmEmitSysCallFam := WasmSysDone(WasmCallRtl('PXXWasiOpen'));
    Exit;
  end;

  if (p = -Ord(tkSysRead)) or (p = -Ord(tkSyswrite)) then
  begin
    a2 := IRB[a1];
    if a2 = -1 then begin WasmUnsupported(WasmBuiltinName(p) + ' with no buffer'); Exit; end;
    a3 := IRB[a2];
    if a3 = -1 then begin WasmUnsupported(WasmBuiltinName(p) + ' with no length'); Exit; end;
    if p = -Ord(tkSysRead) then nm := 'PXXWasiRead' else nm := 'PXXWasiWrite';
    WasmEmitValueAs(IRA[a1], WT_I32, nm + ' fd');
    WasmEmitValueAs(IRA[a2], WT_I32, nm + ' buffer');
    WasmEmitValueAs(IRA[a3], WT_I32, nm + ' length');
    if WasmBodyBroken then Exit;
    WasmEmitSysCallFam := WasmSysDone(WasmCallRtl(nm));
    Exit;
  end;

  if p = -Ord(tkSysClose) then
  begin
    WasmEmitValueAs(IRA[a1], WT_I32, 'sysclose fd');
    if WasmBodyBroken then Exit;
    WasmEmitSysCallFam := WasmSysDone(WasmCallRtl('PXXWasiClose'));
    Exit;
  end;

  { sysfchmod }
  a2 := IRB[a1];
  if a2 = -1 then begin WasmUnsupported('sysfchmod with no mode'); Exit; end;
  WasmEmitValueAs(IRA[a1], WT_I32, 'sysfchmod fd');
  WasmEmitValueAs(IRA[a2], WT_I32, 'sysfchmod mode');
  if WasmBodyBroken then Exit;
  WasmEmitSysCallFam := WasmSysDone(WasmCallRtl('PXXWasiFchmod'));
end;

{ A metaclass value — `TFoo` used as a value, which is what `is`/`as`, a
  class-reference variable and `ClassType` all evaluate to. It is the address
  of the class's RTTI blob, the same thing the register backends emit as a
  code->data relocation against a sentinel (`-(CLASSREF_DATAREF_BASE + ci)`,
  patched to `UClsRTTIOff[ci]` in compiler.pas:2078 after EmitRTTI).

  REUSES THE RECORD-DESCRIPTOR CELL TABLE rather than growing a second one.
  Both customers want the identical thing — `UClsRTTIOff[ci]`, an offset that
  does not exist while bodies are emitted — and the cell table already solves
  exactly that, resolving through AddDataPtrFix in the one window where
  UClsRTTIOff is populated and WasmFillData has not yet run. A parallel
  class-cell table would be a second mechanism serving one concept, which is
  the shape this repo treats as a design smell; the memo also means a class
  used as a metaclass in forty places and ARC-copied in forty more reserves
  ONE cell, not eighty.

  The table keys on a record id, and a class's is `ci + REC_UCLASS_BASE` —
  the same conversion WasmResolveLateDataCells applies in reverse. }
procedure WasmEmitClassRef(node: Integer);
begin
  WasmRecDescAddr(IRA[node] + REC_UCLASS_BASE);
end;

{ Whole-record copy: PXXMemMove(dest, src, count) — the same RTL routine every
  other backend calls, and here without any of the register juggling, because
  wasm evaluates arguments straight onto the operand stack in order.

  This is the UNMANAGED arm only. A record with ARC fields lowers to
  IR_COPY_REC_MANAGED, a different op, which stays refused by name until this
  target has ARC — refusing it is correct, because a plain byte move of a
  managed record is a missed retain, i.e. a use-after-free later and far away. }
procedure WasmEmitCopyRec(node: Integer);
var mv: Integer;
begin
  mv := WasmWriteHelper('PXXMemMove');
  if mv < 0 then Exit;
  WasmWriteValueArg(mv, 0, IRA[node]);            { dest }
  WasmWriteValueArg(mv, 1, IRB[node]);            { src }
  WasmWriteConstArg(mv, 2, IRIVal[node]);         { count }
  if WasmBodyBroken then Exit;
  WasmCall(WasmSlotForProc(mv), 'PXXMemMove');
end;

{ ARC-correct whole-record copy — IRA = dest address, IRB = src address,
  IRC = recId, IRIVal = byte count. The managed sibling of WasmEmitCopyRec
  above, and the reason that one refuses a managed record by name.

  THE ORDER IS THE CORRECTNESS. Retain the SOURCE's managed fields before
  releasing the DESTINATION's, so `a := a` and two records sharing a field net
  zero instead of destroying the value. Then the bulk copy last, over
  destination fields whose references have already been dropped.

  Interface members walk FIRST and SEPARATELY, matching every other backend:
  PXXIntfRelease runs a destructor chain and a self-locking FreeMem, which is
  why the register backends emit that half with the heap lock NOT held
  (bug-a-a-record-copy-does-not-retain-an-interface-field). This target holds no
  lock at any point — it is single-threaded and has no atomics in its RTL path —
  so the split buys nothing HERE and is kept anyway: the four helpers exist as
  two pairs because the RTL splits them, and collapsing the pairs on one target
  would make this arm the odd one out for a reason that is not about wasm.

  Both addresses are parked in locals first. x86-64 pushes them for the stated
  reason that the helpers may clobber freely; this target has no clobber
  problem, but it has a worse one — IRA and IRB would otherwise be EMITTED
  five times between them, and a node is not guaranteed to be free of side
  effects just because it usually is. Evaluate once, use five times.

  The nesting is the string pool's, not a second mechanism: one depth level so
  a record copy appearing inside a string expression cannot reuse live slots. }
procedure WasmEmitCopyRecManaged(node: Integer);
var recId, dstL, srcL, mv: Integer; hasIntf, hasMgd: Boolean;
begin
  recId := IRC[node];
  if recId < REC_UCLASS_BASE then
  begin
    WasmUnsupported('ARC record copy with no record id');
    Exit;
  end;
  hasIntf := RecordHasComIntfFields(recId);
  hasMgd  := RecordHasManagedFields(recId);

  if WasmStrDepth >= WASM_STR_DEPTH then
  begin
    WasmUnsupported('record copies nested more than '
                    + WasmIntStr(WASM_STR_DEPTH) + ' deep');
    Exit;
  end;
  Inc(WasmStrDepth);
  dstL := WasmStrSlot(0);
  srcL := WasmStrSlot(1);

  WasmEmitValueAs(IRA[node], WT_I32, 'ARC record copy destination');
  WasmLocalSet(dstL);
  WasmEmitValueAs(IRB[node], WT_I32, 'ARC record copy source');
  WasmLocalSet(srcL);

  if not WasmBodyBroken and hasIntf then
  begin
    WasmLocalGet(srcL);  WasmRecDescAddr(recId);
    if not WasmBodyBroken then WasmCallRtl('PXXRecordRetainIntf');
    WasmLocalGet(dstL);  WasmRecDescAddr(recId);
    if not WasmBodyBroken then WasmCallRtl('PXXRecordReleaseIntf');
  end;

  if not WasmBodyBroken and hasMgd then
  begin
    WasmLocalGet(srcL);  WasmRecDescAddr(recId);
    if not WasmBodyBroken then WasmCallRtl('PXXRecordRetain');
    WasmLocalGet(dstL);  WasmRecDescAddr(recId);
    if not WasmBodyBroken then WasmCallRtl('PXXRecordRelease');
  end;

  if not WasmBodyBroken then
  begin
    mv := WasmWriteHelper('PXXMemMove');
    if mv >= 0 then
    begin
      WasmLocalGet(dstL);
      WasmLocalGet(srcL);
      WasmI32Const(IRIVal[node]);
      if not WasmBodyBroken then
        WasmCall(WasmSlotForProc(mv), 'PXXMemMove');
    end;
  end;

  Dec(WasmStrDepth);
end;

{ Copy a whole set: dest address in IRA, src address in IRB. The byte count is
  the set representation's fixed width and comes from NEITHER a node field nor
  a named constant — IRIVal carries nothing here, and there is no SET_BYTES to
  spell. Every backend writes the literal 32 (ir_codegen.inc:8559's `mov rcx,
  32`, and i386's arm likewise), so this one does too rather than inventing a
  private constant that would drift from the four that already agree.

  That the width has no name is a real smell — six copies of a magic 32 across
  six backends, and the set representation changing would need all six found by
  grep — but it is a shared-file fix (defs.inc) and not this backend's to make
  unilaterally. Noted here so the next reader sees it was seen. }
{ ===== sets =====

  A pxx set is a 32-byte mask, and this backend already copied one and tested
  membership in one; it could not BUILD one, combine two or compare two. Three
  arms, measured as 11 of the 70 wasm32 gap instances left after Variant landed
  and the reason `test_cross_sets` is excluded from test-wasm32.

  FOUR i64 WORDS, NOT EIGHT i32 ONES. The register 32-bit peers unroll eight
  because that is their word; wasm has i64 natively, so the same mask is four
  operations and the arms read as what they are -- a bitwise op over one value.

  THE OPERAND STACK IS WHY THE ADDRESSES ARE SET IN REVERSE. A set expression
  NESTS (`a + b * c`), and a nested arm reuses these same two per-body locals.
  Emitting the left address and immediately storing it would let the nested
  RIGHT operand overwrite the local before it is read. So the left address
  stays on the operand stack across the right operand's whole evaluation and
  both locals are set afterwards, right first -- which is the order the values
  are sitting in. Nothing nests after that point. }

function WasmSetLL: Integer;
begin
  if WasmSetLocL < 0 then WasmSetLocL := WasmAddLocal(WT_I32, 'setl');
  WasmSetLL := WasmSetLocL;
end;

function WasmSetRL: Integer;
begin
  if WasmSetLocR < 0 then WasmSetLocR := WasmAddLocal(WT_I32, 'setr');
  WasmSetRL := WasmSetLocR;
end;

function WasmSetDL: Integer;
begin
  if WasmSetLocD < 0 then WasmSetLocD := WasmAddLocal(WT_I64, 'setdiff');
  WasmSetDL := WasmSetLocD;
end;

function WasmSetVL: Integer;
begin
  if WasmSetLocV < 0 then WasmSetLocV := WasmAddLocal(WT_I64, 'setviol');
  WasmSetVL := WasmSetLocV;
end;

function WasmSetEL: Integer;
begin
  if WasmSetLocE < 0 then WasmSetLocE := WasmAddLocal(WT_I32, 'setin');
  WasmSetEL := WasmSetLocE;
end;

{ Both operand addresses into the two locals. See the note above for why the
  left one is stored last rather than first. }
procedure WasmSetOperands(node: Integer);
begin
  WasmEmitValueAs(IRA[node], WT_I32, 'set operand');
  if WasmBodyBroken then Exit;
  WasmEmitValueAs(IRB[node], WT_I32, 'set operand');
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmSetRL);
  WasmLocalSet(WasmSetLL);
end;

{ The 32-byte mask of a baked set literal or a named set constant: its address
  in Data[], which the IR carries in IRIVal. Nothing to compute -- the parser
  wrote the bytes at declaration time. }
procedure WasmEmitSetLit(node: Integer);
begin
  WasmDataAddr(Integer(IRIVal[node]));
end;

{ `x in s` for a real 32-byte set. BRANCH-FREE, and the branchlessness is a
  memory-safety property rather than a speed one: the in-range flag gates the
  BYTE OFFSET as well as the result, so an out-of-range element reads byte 0 of
  the set and answers False instead of dereferencing past the 32 bytes. The
  register peers spell it the same way for the same reason.

  The range test is UNSIGNED, so a negative element wraps to a huge value and
  is out of range -- which is what riscv32's `sltiu 256` does, and set members
  are ordinals that a program cannot observe the difference on. }
procedure WasmEmitSetMember(node: Integer);
begin
  { Left first and stored last: `x in s` can nest inside another set
    expression, and these locals are shared per body. See WasmSetOperands. }
  WasmEmitValueAs(IRA[node], WT_I32, 'set membership element');
  if WasmBodyBroken then Exit;
  WasmEmitValueAs(IRB[node], WT_I32, 'set membership set');
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmSetRL);            { the mask's address }
  WasmLocalSet(WasmSetLL);            { the element }

  WasmLocalGet(WasmSetLL); WasmI32Const(256); WasmOp($49, 'i32.lt_u');
  WasmLocalSet(WasmSetEL);            { in-range, 0 or 1 }

  WasmLocalGet(WasmSetRL);
  WasmLocalGet(WasmSetLL); WasmI32Const(3); WasmOp($76, 'i32.shr_u');
  { 0 - flag is 0 or 0xFFFFFFFF: the offset survives in range and collapses to
    zero outside it. }
  WasmI32Const(0); WasmLocalGet(WasmSetEL); WasmOp($6B, 'i32.sub');
  WasmOp($71, 'i32.and');
  WasmOp($6A, 'i32.add');
  WasmMemOp($2D, 'i32.load8_u', 0, 0);

  WasmLocalGet(WasmSetLL); WasmI32Const(7); WasmOp($71, 'i32.and');
  WasmOp($76, 'i32.shr_u');
  WasmI32Const(1); WasmOp($71, 'i32.and');
  WasmLocalGet(WasmSetEL); WasmOp($71, 'i32.and');
end;

procedure WasmEmitSetBinop(node: Integer);
var i, op: Integer;
begin
  WasmSetOperands(node);
  if WasmBodyBroken then Exit;
  op := IRC[node];
  for i := 0 to 3 do
  begin
    WasmBssAddr(Integer(IRIVal[node]) + i * 8);
    WasmLocalGet(WasmSetLL); WasmMemOp($29, 'i64.load', 3, i * 8);
    WasmLocalGet(WasmSetRL); WasmMemOp($29, 'i64.load', 3, i * 8);
    if op = Ord(tkPlus) then WasmOp($84, 'i64.or')
    else if op = Ord(tkStar) then WasmOp($83, 'i64.and')
    else if op = Ord(tkMinus) then
    begin
      { lhs AND NOT rhs. wasm has no i64.not, and xor with all-ones is what
        every backend here spells it as. }
      WasmI64Const(-1); WasmOp($85, 'i64.xor');
      WasmOp($83, 'i64.and');
    end
    else if op = Ord(tkSymDiff) then WasmOp($85, 'i64.xor')
    else
    begin
      WasmUnsupported('set operator ' + WasmIntStr(op));
      Exit;
    end;
    WasmMemOp($37, 'i64.store', 3, 0);
  end;
  WasmBssAddr(Integer(IRIVal[node]));      { the result is its scratch }
end;

procedure WasmEmitSetCmp(node: Integer);
var i, op: Integer;
begin
  WasmSetOperands(node);
  if WasmBodyBroken then Exit;
  op := IRC[node];
  { Two accumulators over the four words, exactly the register peers' shape:
    every bit where the masks DIFFER, and every bit that violates the subset
    direction being asked about. }
  WasmI64Const(0); WasmLocalSet(WasmSetDL);
  WasmI64Const(0); WasmLocalSet(WasmSetVL);
  for i := 0 to 3 do
  begin
    WasmLocalGet(WasmSetDL);
    WasmLocalGet(WasmSetLL); WasmMemOp($29, 'i64.load', 3, i * 8);
    WasmLocalGet(WasmSetRL); WasmMemOp($29, 'i64.load', 3, i * 8);
    WasmOp($85, 'i64.xor');
    WasmOp($84, 'i64.or');
    WasmLocalSet(WasmSetDL);
    if (op = Ord(tkLe)) or (op = Ord(tkLt)) then
    begin
      { lhs AND NOT rhs -- a member of lhs that rhs does not have }
      WasmLocalGet(WasmSetVL);
      WasmLocalGet(WasmSetLL); WasmMemOp($29, 'i64.load', 3, i * 8);
      WasmLocalGet(WasmSetRL); WasmMemOp($29, 'i64.load', 3, i * 8);
      WasmI64Const(-1); WasmOp($85, 'i64.xor');
      WasmOp($83, 'i64.and');
      WasmOp($84, 'i64.or');
      WasmLocalSet(WasmSetVL);
    end
    else if (op = Ord(tkGe)) or (op = Ord(tkGt)) then
    begin
      WasmLocalGet(WasmSetVL);
      WasmLocalGet(WasmSetRL); WasmMemOp($29, 'i64.load', 3, i * 8);
      WasmLocalGet(WasmSetLL); WasmMemOp($29, 'i64.load', 3, i * 8);
      WasmI64Const(-1); WasmOp($85, 'i64.xor');
      WasmOp($83, 'i64.and');
      WasmOp($84, 'i64.or');
      WasmLocalSet(WasmSetVL);
    end;
  end;
  if op = Ord(tkEq) then
  begin
    WasmLocalGet(WasmSetDL); WasmOp($50, 'i64.eqz');
  end
  else if op = Ord(tkNeq) then
  begin
    WasmLocalGet(WasmSetDL); WasmOp($50, 'i64.eqz');
    WasmI32Const(1); WasmOp($73, 'i32.xor');
  end
  else if (op = Ord(tkLe)) or (op = Ord(tkGe)) then
  begin
    WasmLocalGet(WasmSetVL); WasmOp($50, 'i64.eqz');
  end
  else if (op = Ord(tkLt)) or (op = Ord(tkGt)) then
  begin
    { PROPER subset: contained AND unequal. }
    WasmLocalGet(WasmSetVL); WasmOp($50, 'i64.eqz');
    WasmLocalGet(WasmSetDL); WasmOp($50, 'i64.eqz');
    WasmI32Const(1); WasmOp($73, 'i32.xor');
    WasmOp($71, 'i32.and');
  end
  else
    WasmUnsupported('set comparison ' + WasmIntStr(op));
end;

procedure WasmEmitSetCopy(node: Integer);
var mv: Integer;
begin
  mv := WasmWriteHelper('PXXMemMove');
  if mv < 0 then Exit;
  WasmWriteValueArg(mv, 0, IRA[node]);        { dest }
  WasmWriteValueArg(mv, 1, IRB[node]);        { src }
  WasmWriteConstArg(mv, 2, 32);               { count — the set width, see above }
  if WasmBodyBroken then Exit;
  WasmCall(WasmSlotForProc(mv), 'PXXMemMove');
end;

{ Zero a block: destination address in IRA, byte count in IRIVal. Calls the
  same RTL routine the other backends use, for the same reason WasmEmitCopyRec
  calls PXXMemMove — the arguments go straight onto the operand stack in order.

  x86-64 carries a second arm here: when the node names a record with managed
  fields it releases those fields before zeroing, because zeroing an ARC field
  in place drops a reference without decrementing it. All 14 sites that build
  this node today pass REC_NONE, so that arm is not reachable from the current
  IR — but the guard is kept rather than assumed away. It costs one comparison,
  and "unreachable by inspection" is exactly the kind of claim that stops being
  true without anything going red. If it ever fires, the refusal names the real
  missing piece instead of silently leaking. }
{ IR_ZERO_SYM -- nil-init a managed LOCAL at its declaration, so an early exit
  or the epilogue never DecRefs whatever the previous frame left in those bytes.

  A scalar slot (a managed string handle, a dyn-array handle) is one pointer and
  gets a single store; an array of AnsiString, or a record with managed fields,
  zeroes its whole span through PXXMemZero. Same two cases the register backends
  make -- riscv32's arm is the closest twin -- and the same predicate decides,
  SymNeedsZeroing, so the wasm32 answer cannot drift from theirs.

  IT IS A STATEMENT WITH NO OTHER SPELLING. `bug-a-nilpy-on-cross-targets-four-
  remaining-walls` records what its absence costs: x86-64 and i386 had the arm,
  the other three raised `IR op not yet supported: zero_sym`, and that ONE wall
  stood behind 34 of the 52 NilPy tests on arm32. On wasm32 it showed up as
  `statement IR op 51` and the whole body was emitted as `unreachable`. }
procedure WasmEmitZeroSym(node: Integer);
var si, sz, mz: Integer; vt: Byte;
begin
  si := IRA[node];
  if (si < 0) or (Syms[si].Kind <> skLocal) then Exit;
  if not SymNeedsZeroing(si, sz) then Exit;
  if sz = TARGET_PTR_SIZE then
  begin
    WasmLValueAddr(si);
    if WasmBodyBroken then Exit;
    WasmI32Const(0);
    WasmMemOp($36, 'i32.store', 2, 0);
    Exit;
  end;
  if sz <= 0 then Exit;
  mz := WasmWriteHelper('PXXMemZero');
  if mz < 0 then Exit;
  { The destination is a SLOT ADDRESS rather than an IR node, so this cannot go
    through WasmWriteValueArg; the widen is the one thing that routine does for
    us and it is one opcode. }
  if not WasmParamValType(mz, 0, vt) then
  begin
    WasmUnsupported('PXXMemZero parameter 0 has no wasm value type');
    Exit;
  end;
  WasmLValueAddr(si);
  if WasmBodyBroken then Exit;
  if vt = WT_I64 then WasmOp($AD, 'i64.extend_i32_u');
  WasmWriteConstArg(mz, 1, sz);
  if WasmBodyBroken then Exit;
  WasmCall(WasmSlotForProc(mz), 'PXXMemZero');
end;

procedure WasmEmitDefaultMem(node: Integer);
var mz: Integer;
begin
  if (IRC[node] >= 0) and RecordHasManagedFields(IRC[node]) then
  begin
    WasmUnsupported('zeroing a record with managed fields — the ARC fields '
                    + 'must be released before the bytes go away');
    Exit;
  end;
  mz := WasmWriteHelper('PXXMemZero');
  if mz < 0 then Exit;
  WasmWriteValueArg(mz, 0, IRA[node]);        { dest }
  WasmWriteConstArg(mz, 1, IRIVal[node]);     { count }
  if WasmBodyBroken then Exit;
  WasmCall(WasmSlotForProc(mz), 'PXXMemZero');
end;

{ ===== frozen strings =====

  A `string[N]` / ShortString is not a VALUE on this target, it is a BUFFER: an
  8-byte length prefix (low word the length, high word zero) followed by the
  chars. So `s := 'hello'` cannot go through the scalar store path, which asks
  the slot for its wasm value type and correctly answers that it has none.

  Three source shapes, the same three every register backend handles:

      Char         length 1, the ordinal at +8
      AnsiString   a HANDLE: length at [h-8], chars AT h; nil means empty
      frozen       length at [src], chars at src+8

  and one rule they share: the length is CLAMPED to the destination's capacity,
  because `string[N]` TRUNCATES. That rule is not decoration — the register
  backends learned it as bug-pascal-shortstring-no-truncation-buffer-overrun,
  where the generic word store dropped the source ADDRESS into the field.

  Everything goes through locals rather than the operand stack: the destination
  and the source are each needed twice and wasm yields a value once. Fresh
  locals per SITE, for the reason WasmEmitGetMem allocates fresh ones — a
  source expression may itself contain a store.

  The nil-handle guard is a real `if`, not a `select`: select evaluates both
  arms, and the false arm here is a load from `handle - 8`, which for a nil
  handle is address 0xFFFFFFF8 and traps. This is the one place so far where
  wasm's eager `select` is the wrong tool, and it is worth naming because
  `select` is otherwise the cheaper answer to every two-way choice here. }
procedure WasmEmitFrozenStore(dstIsSym: Boolean; dstRef, valNode, cap: Integer;
                              dtk: TTypeKind);
{ dtk is the DESTINATION's frozen kind and it is a parameter rather than
  something derived here, because the two callers know it by different routes
  and neither route is available at this point: the symbol store reads
  Syms[].TypeKind, the address store asks IRFrozenKindOfAddr. Deriving it here
  would mean picking one and being wrong for the other caller.

  The source kind is separate and stays local — a store CONVERTS between the two
  frozen widths, so `dtk` and `stk` genuinely differ (`n2w` and `w2n` in
  test_shortstring_mixed_widths.pas are exactly this), and collapsing them into
  one "the frozen kind here" is how a cross-width copy reads its length at the
  destination's width. }
var lDst, lSrc, lLen, mv: Integer; stk: TTypeKind; savedLVW: Boolean;
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  mv := WasmWriteHelper('PXXMemMove');
  if mv < 0 then Exit;
  stk := WasmStrTypeOf(valNode);
  lDst := WasmAddLocal(WT_I32, 'fzdst');
  lSrc := WasmAddLocal(WT_I32, 'fzsrc');
  lLen := WasmAddLocal(WT_I32, 'fzlen');

  { VALUE first, then the destination — the order the register backends use
    (they evaluate the value and spill it), so a side effect on either side
    sees the same world here as there. }
  WasmEmitValueAs(valNode, WT_I32, 'value assigned to a frozen string');
  WasmLocalSet(lSrc);
  if dstIsSym then WasmLValueAddr(dstRef)
  else
  begin
    savedLVW := InLValueWrite;
    InLValueWrite := True;
    WasmEmitValueAs(dstRef, WT_I32, 'address of a frozen string store');
    InLValueWrite := savedLVW;
  end;
  WasmLocalSet(lDst);
  if WasmBodyBroken then Exit;

  if stk = tyChar then
  begin
    { Length 1, then the character immediately after the prefix.

      The length is a CONSTANT here, so this does not go through
      WasmFrozenStoreLen: that helper takes an i32 off the stack and would emit
      `i32.const 1; i64.extend_i32_u; i64.store` where this backend has always
      emitted `i64.const 1; i64.store`. Both store the same eight bytes, and the
      difference would still have cost the byte-identity of every default
      module — which is the control this conversion is being proved against, so
      spending it to share three lines would be a bad trade. }
    WasmLocalGet(lDst);
    if FrozenStrPrefixSize(dtk) = 1 then
    begin
      WasmI32Const(1);
      WasmMemOp($3A, 'i32.store8', 0, 0);
    end
    else
    begin
      { One i64.store writes BOTH words of the prefix, which is what keeps the
        high half zero without a second instruction. }
      WasmI64Const(1);
      WasmMemOp($37, 'i64.store', 2, 0);
    end;
    WasmLocalGet(lDst); WasmLocalGet(lSrc);
    WasmMemOp($3A, 'i32.store8', 0, FrozenStrPrefixSize(dtk));
    Exit;
  end;

  if stk = tyAnsiString then
  begin
    WasmI32Const(0);
    WasmLocalSet(lLen);
    WasmLocalGet(lSrc);
    WasmIf(WT_VOID);
      WasmLocalGet(lSrc); WasmI32Const(8); WasmOp($6B, 'i32.sub');
      WasmMemOp($28, 'i32.load', 2, 0);
      WasmLocalSet(lLen);
    WasmEnd;
    { chars are AT the handle — no +8 }
  end
  else
  begin
    { The SOURCE's own width, which is not the destination's: a cross-width copy
      is the ordinary case here, not the exotic one. }
    WasmLocalGet(lSrc);
    WasmFrozenLoadLen(stk);
    WasmLocalSet(lLen);
    WasmLocalGet(lSrc); WasmFrozenToChars(stk);
    WasmLocalSet(lSrc);
  end;

  { len := min(len, cap). Both arms are plain values here, so select is right. }
  WasmI32Const(cap);
  WasmLocalGet(lLen);
  WasmLocalGet(lLen); WasmI32Const(cap); WasmOp($4A, 'i32.gt_s');
  WasmOp($1B, 'select');
  WasmLocalSet(lLen);

  WasmLocalGet(lDst);
  WasmLocalGet(lLen);
  WasmFrozenStoreLen(dtk);

  { PXXMemMove(dst + prefix, chars, len) }
  WasmLocalGet(lDst); WasmFrozenToChars(dtk);
  WasmLocalGet(lSrc);
  WasmLocalGet(lLen);
  WasmCall(WasmSlotForProc(mv), 'PXXMemMove');
end;

{ ===== managed (reference-counted) strings =====

  A managed string's slot holds a HANDLE — the address of the char data inside
  a heap block whose header sits below it: [kind:8][refcount:8][length:8][data].
  Reading one is a plain i32.load and has been supported since Phase 2, because
  a read takes no ownership. Writing one is not a store at all; it is three
  things in a fixed order:

    1. MATERIALISE a handle the destination will own (+1 held for the slot),
    2. PUBLISH it into the slot,
    3. RELEASE whatever the slot held before.

  The order is the aliasing rule, not a style choice: `s := s` and `s := t`
  where t aliases s both pass through here, and releasing first would free the
  block that step 1 is about to hand back. Every register backend does the same
  three steps in the same order (ir_codegen.inc:4988-5075); this is that
  sequence expressed in wasm, not a second policy.

  The scratch used by the Char shape lives just above the handler frames at the
  bottom of the frame, for the same reason those do: $sp moves during the call
  that reads it, so a byte written below $sp would be inside the callee. }

{ Scratch for spilling a Char before something can point at it — 16 bytes
  pushed on the SHADOW STACK, not reserved in the frame.

  The frame is the obvious place and it is wrong, measured: one reserved area
  per body means one address per site, and string operands NEST. `a + (b + s)`
  with two Char operands put the inner `b` at the same address as the outer
  `a`, and the outer's characters changed under it — the module validated, ran,
  and printed `BBS` for `ABS`. That is the exact failure class this backend
  exists to make impossible, arrived at by reserving storage per BODY for a
  thing whose lifetime is per EXPRESSION.

  A shadow-stack push nests by construction, which is why every register
  backend spills its Char operand onto the machine stack (the `charStackOff`
  parameter of EmitA64StringParts is an offset into exactly such a push). $sp
  is restored by the caller of this, and also by the exception unwind path,
  which restores it from $fp.

  16 rather than 8 so a callee's frame stays 16-aligned below ours. }
{ Slot `k` at the current nesting depth, allocated on first use. }
function WasmStrSlot(k: Integer): Integer;
begin
  if WasmStrPool[WasmStrDepth][k] < 0 then
    WasmStrPool[WasmStrDepth][k] :=
      WasmAddLocal(WT_I32, 'str' + WasmIntStr(WasmStrDepth)
                           + '_' + WasmIntStr(k));
  WasmStrSlot := WasmStrPool[WasmStrDepth][k];
end;

function WasmStrScratchPush(slot: Integer): Integer;
begin
  WasmStrScratchPush := slot;
  WasmGlobalGet(WasmGSp);
  WasmI32Const(16);
  WasmOp($6B, 'i32.sub');
  WasmLocalTee(WasmStrScratchPush);
  WasmGlobalSet(WasmGSp);
end;

procedure WasmStrScratchPop(scr: Integer);
begin
  WasmLocalGet(scr);
  WasmI32Const(16);
  WasmOp($6A, 'i32.add');
  WasmGlobalSet(WasmGSp);
end;

{ Leave on the stack an i32 handle whose +1 belongs to the caller of this
  routine. False means nothing was pushed and the body is already marked
  unsupported.

  The one discrimination worth naming is the last arm. A concat result or a
  function result arrives ALREADY owned — the callee built it with refcount 1
  and handed the reference over — so retaining it again leaks the block. The
  predicate that answers this is IRNodeOwnsManagedStr, shared with every
  register backend and forwarded ahead of this file in compiler.pas precisely
  so there is one answer rather than five. }
function WasmEmitOwnedStr(valNode: Integer): Boolean;
var sVal: AnsiString; si, hp, lv: Integer; stk: TTypeKind;
begin
  WasmEmitOwnedStr := False;
  hp := WasmWriteHelper('PXXStrFromLit');
  if hp < 0 then Exit;

  if IRKind[valNode] = IR_CONST_STR then
  begin
    { The literal's blob is a FROZEN string — [len:8][chars][nul] — so the
      chars start at +8 and the length is known here without a load. }
    sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
    si := InternStr(sVal);
    { A non-empty literal IS a managed string already: emit.inc lays every
      literal down with a full header and MSTR_STATIC_RC, and the runtime's
      retain/release leave such a block alone -- so the handle is its address,
      with no allocation and no retain (EmitStaticLitHandle's rule on the
      register backends). The heap copy this made instead was not only cost:
      a typed-const `array of AnsiString` is built by startup code on this
      target, so pylib's 256-entry PyChar1Tab became 249 heap blocks alive
      at exit in every program that links pylib -- the residue its own comment
      says a heap table produces ("live=262 against a threshold of 64"), and
      json_calc_error_paths' leak row read 265 on wasm32 for exactly that.
      bug-a-wasm32-string-literals-are-heap-copies-so-a-const-table-stays-live }
    if (Length(sVal) > 0) or isNilPy then
    begin
      WasmDataAddr(Strs[si].Offset + 8);
      WasmEmitOwnedStr := True;
      Exit;
    end;
    WasmI32Const(Length(sVal));
    WasmDataAddr(Strs[si].Offset);
    WasmI32Const(8); WasmOp($6A, 'i32.add');
    WasmCall(WasmSlotForProc(hp), 'PXXStrFromLit');
    WasmEmitOwnedStr := True;
    Exit;
  end;

  stk := WasmStrTypeOf(valNode);

  if stk = tyChar then
  begin
    { The same shadow-stack push the binop path uses, for the same reason and
      by the same mechanism — this site cannot nest (a store's value is fully
      materialised before the slot is touched), but two spill mechanisms for
      one need is how the two drift. }
    lv := WasmStrScratchPush(WasmStrSlot(0));
    WasmLocalGet(lv);
    WasmEmitValueAs(valNode, WT_I32, 'character assigned to a managed string');
    if WasmBodyBroken then Exit;
    WasmMemOp($3A, 'i32.store8', 0, 0);
    WasmI32Const(1);
    WasmLocalGet(lv);
    WasmCall(WasmSlotForProc(hp), 'PXXStrFromLit');
    WasmStrScratchPop(lv);
    WasmEmitOwnedStr := True;
    Exit;
  end;

  if TypeIsFrozenString(stk) then
  begin
    { A frozen string EVALUATES TO ITS ADDRESS (WasmEmitValueAs), and that
      address is the [len][chars] blob — the same shape as a literal's, so the
      length comes from memory and the chars from just past the prefix. Unlike
      the literal arm above, the width here is the VARIABLE's and so follows its
      kind: a literal is always tyString, a `string[N]` need not be. }
    lv := WasmScratchMsVal;
    WasmEmitValueAs(valNode, WT_I32, 'frozen string assigned to a managed string');
    if WasmBodyBroken then Exit;
    WasmLocalSet(lv);
    WasmLocalGet(lv); WasmFrozenLoadLen(stk);
    WasmLocalGet(lv); WasmFrozenToChars(stk);
    WasmCall(WasmSlotForProc(hp), 'PXXStrFromLit');
    WasmEmitOwnedStr := True;
    Exit;
  end;

  { A POINTER-typed value IS a string handle here: the runtime's own helpers
    (PXXWideFromStr, PXXStrFromWide, ...) are declared `: Pointer` and return a
    fresh +1 handle, and the width conversions store exactly that into a string
    temp. The register backends take it as a handle under the same ownership
    rule; this backend refused it and emitted `unreachable`, so on wasm32 every
    `w := 'ab'` under PXX_WIDE_PAYLOAD trapped before the program's first line.
    It joins the managed arm, so a call result is moved and anything else is
    retained. bug-a-three-wide-payload-unicodestring-paths-are-wrong }
  if (stk = tyAnsiString) or (stk = tyPointer) then
  begin
    lv := WasmScratchMsVal;
    WasmEmitValueAs(valNode, WT_I32, 'managed string assigned to a managed string');
    if WasmBodyBroken then Exit;
    WasmLocalSet(lv);
    if not IRNodeOwnsManagedStr(valNode) then
    begin
      hp := WasmWriteHelper('PXXStrIncRef');
      if hp < 0 then Exit;
      WasmLocalGet(lv);
      WasmCall(WasmSlotForProc(hp), 'PXXStrIncRef');
    end;
    WasmLocalGet(lv);
    WasmEmitOwnedStr := True;
    Exit;
  end;

  WasmUnsupported('value of type ' + WasmTypeKindName(stk)
                  + ' assigned to a managed string');
end;

{ materialise -> publish -> release-old. dstIsSym picks how the SLOT's address
  is reached: through the symbol (which routes by-ref parameters to the
  caller's slot via the ABI oracle, so `procedure P(var s: string)` publishes
  where it should) or through an already-lowered address expression. }
{ `b := a` on a DYNAMIC ARRAY. Pointer-sized, so the scalar path compiles it
  and the program even behaves — aliasing is correct, because a dynamic array
  IS a reference type and copying the handle is the semantics. What the scalar
  path omits is the refcount, and that is invisible in a diff: measured as an
  arena advancing 10512 bytes per 1000 iterations where the native build was
  flat at 1032, and at 9000 iterations the module exhausted linear memory and
  trapped. Nothing in the output ever looked wrong.

  Retain-then-publish-then-release, and the ORDER is the whole of it: releasing
  first would free the block `a` still points at when a and b are already the
  same handle (`a := a`), and retaining after publishing would lose the old
  handle. This is the shape riscv32's IR_STORE_SYM dyn arm uses and the reason
  it gives (bug-a-no-dyn-array-scope-exit-release-on-four-backends).

  THE RETAIN IS SKIPPED for a fresh function result, which arrives already
  carrying its +1 — retaining it too would pin the block forever. That is the
  same `IRKind = IR_CALL and IRA >= 0` test riscv32 makes; `IRA >= 0` is what
  separates a real call from a builtin, whose result is not a new reference. }
{ dstIsSym picks how the SLOT's address is reached and, with it, WHOSE
  descriptor the release uses -- and the second half is the part that is not
  bookkeeping. IR_STORE_SYM's destination IS the symbol, so GetOrAllocSymRTTI
  answers for it. IR_STORE_DYN's destination is a record field or a NESTED row,
  which has the symbol's base element type and ONE FEWER DIMENSION; handing the
  symbol's descriptor to PXXDynArrayRelease would release the row as if it held
  handles. GetOrAllocNodeDynDesc reads the node's own depth, which is what
  IR_STORE_DYN carries IRC and IRTk for. Same reasoning as WasmEmitSetLenDyn's,
  and riscv32 shipped the bug that motivates it. }
procedure WasmEmitDynStore(dstIsSym: Boolean; dstRef, valNode, descIdx: Integer);
var hpRel, hpInc: Integer;
begin
  hpRel := WasmWriteHelper('PXXDynArrayRelease');
  if hpRel < 0 then Exit;
  hpInc := WasmWriteHelper('PXXDynArrayIncRef');
  if hpInc < 0 then Exit;

  WasmEmitValueAs(valNode, WT_I32, 'dynamic-array assignment');
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmScratchMsNew);

  if not IRNodeOwnsFreshCallResult(valNode) then
  begin
    WasmLocalGet(WasmScratchMsNew);
    WasmCall(WasmSlotForProc(hpInc), 'PXXDynArrayIncRef');
  end;

  if dstIsSym then
    WasmLValueAddr(dstRef)
  else
    { The slot ADDRESS, already lowered: an IR_FIELD or IR_INDEX whose value is
      the address of the slot holding the inner handle. It is never the
      auto-loading whole-symbol IR_LEA that WasmEmitSetLenDyn has to work
      around -- that spelling is an IDENT lvalue and lowers to IR_STORE_SYM
      (ir.inc, the `ASTKind <> AN_IDENT` guard on this op's lowering). }
    WasmEmitValueAs(dstRef, WT_I32, 'dynamic-array store slot');
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmScratchMsSlot);

  WasmLocalGet(WasmScratchMsSlot);
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(WasmScratchMsOld);

  WasmLocalGet(WasmScratchMsSlot);
  WasmLocalGet(WasmScratchMsNew);
  WasmMemOp($36, 'i32.store', 2, 0);

  { Element-aware, hence the descriptor: an `array of string` releases every
    element before the block. PXXDynArrayRelease ignores nil, so the
    first-assignment case needs no guard. }
  WasmLocalGet(WasmScratchMsOld);
  WasmDataAddr(descIdx);
  WasmCall(WasmSlotForProc(hpRel), 'PXXDynArrayRelease');
end;

procedure WasmEmitManagedStore(dstIsSym: Boolean; dstRef, valNode: Integer);
var hp: Integer; savedLVW: Boolean;
begin
  hp := WasmWriteHelper('PXXStrDecRef');
  if hp < 0 then Exit;

  { The three locals are reused across every managed store in a body rather
    than allocated per site, because a Pascal assignment is a STATEMENT: the
    value is fully materialised before the slot is touched, and no managed
    store can be nested inside another one's value expression. A store inside a
    CALLEE is a different frame and therefore different locals. }
  if not WasmEmitOwnedStr(valNode) then Exit;
  WasmLocalSet(WasmScratchMsNew);

  if dstIsSym then WasmLValueAddr(dstRef)
  else
  begin
    savedLVW := InLValueWrite;
    InLValueWrite := True;
    WasmEmitValueAs(dstRef, WT_I32, 'address of a managed string store');
    InLValueWrite := savedLVW;
  end;
  if WasmBodyBroken then Exit;
  WasmLocalSet(WasmScratchMsSlot);

  WasmLocalGet(WasmScratchMsSlot);
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(WasmScratchMsOld);

  WasmLocalGet(WasmScratchMsSlot);
  WasmLocalGet(WasmScratchMsNew);
  WasmMemOp($36, 'i32.store', 2, 0);

  { LAST, and PXXStrDecRef ignores nil, so an uninitialised slot needs no
    guard here — the frame is zeroed by the shadow stack's own initial state
    and a nil old handle is the normal first-assignment case. }
  WasmLocalGet(WasmScratchMsOld);
  WasmCall(WasmSlotForProc(hp), 'PXXStrDecRef');
end;

{ SetLength through ANY lvalue that is not a plain symbol — a record field, a
  var-param's field, an array element, a deref. IRA is already the SLOT-ADDRESS
  node (the frontend lowered the lvalue with IRLowerAddress), IRB the count, so
  there is no symbol to reconstruct and no shape to classify: the two operands
  push in the order PXXStrSetLen wants them.

  The address node is walked in WRITE position for the same reason every other
  destination is — if it bottoms out in an IR_LEA of a scalar managed string,
  the slot address is what PXXStrSetLen needs and the handle is what it must
  not get. }
procedure WasmEmitSetLenStr(node: Integer);
var savedLVW: Boolean;
begin
  savedLVW := InLValueWrite;
  InLValueWrite := True;
  WasmEmitValueAs(IRA[node], WT_I32, 'slot address of SetLength');
  InLValueWrite := savedLVW;
  WasmEmitValueAs(IRB[node], WT_I32, 'SetLength count');
  if WasmBodyBroken then Exit;
  if not WasmCallRtl('PXXStrSetLen') then Exit;
end;

{ ===== Variant =====

  Three IR ops -- IR_VAR_STORE, IR_VAR_BOX, IR_VAR_BINOP -- and without them
  `var v: Variant; v := 1;` did not lower at all on this target: the body was
  emitted as `unreachable` and trapped. Measured 2026-09-03 over 300 corpus
  sources with the per-body gap listing, IR_VAR_STORE was 222 of 278 refusals,
  four fifths of everything this backend was turning away.
  bug-a-wasm32-has-no-variant-ir-arms-so-any-variant-assignment-traps

  THE LAYOUT IS THE 32-BIT ONE, and it is riscv32's and arm32's, not
  aarch64's: a machine-word tag at +0, a zero word at +4, an 8-byte payload at
  +8. The RTL agrees by construction -- PXXVarBinOp reads
  `PMachineWord(left)^` for the tag and the payload at +8 -- because it is
  compiled FOR this target rather than described to it.

  A STACK MACHINE MAKES THIS THE SMALL ARM, not the large one. Every register
  backend spends most of its variant code shuffling an address and an 8-byte
  payload between registers and the machine stack around a helper call that
  clobbers them; here the operand stack survives the call and the two values
  that must outlive it go in locals. That is why this is ~120 lines against
  riscv32's ~400 and x86-64's open-coded dispatch, and it is not a shortcut:
  the ORDER is riscv32's exactly, including the two orderings below that are
  each a fixed bug rather than a preference. }

{ The three per-body locals these arms need, allocated on first use. A variant
  store cannot nest inside its own payload -- a box only ever feeds a variant
  op -- so one of each per body is enough and they are reused. }
function WasmVarAddrL: Integer;
begin
  if WasmVarLocA < 0 then WasmVarLocA := WasmAddLocal(WT_I32, 'varaddr');
  WasmVarAddrL := WasmVarLocA;
end;

function WasmVarSrcL: Integer;
begin
  if WasmVarLocS < 0 then WasmVarLocS := WasmAddLocal(WT_I32, 'varsrc');
  WasmVarSrcL := WasmVarLocS;
end;

function WasmVarPayL: Integer;
begin
  if WasmVarLocP < 0 then WasmVarLocP := WasmAddLocal(WT_I64, 'varpay');
  WasmVarPayL := WasmVarLocP;
end;

{ The address of a variant SLOT for a node in value position. Its own routine
  because the generic value path would ask WasmNodeResultType what a tyVariant
  node leaves on the stack, and the answer a variant op leaves is an ADDRESS. }
procedure WasmVariantAddr(node: Integer);
begin
  { AN IR_LOAD_SYM IS TWO DIFFERENT QUESTIONS AND THE OPCODE CANNOT TELL THEM
    APART. A load of a VARIANT symbol is the variant itself, so its address is
    the slot. A load of a POINTER symbol is an address the program computed,
    so the address is the slot's VALUE and taking the slot writes the variant
    over the pointer variable. Dispatching on the opcode alone silently chose
    the first reading for both: `p^ := 42` through a `^Variant` left the
    destination untouched and native answered 42 where wasm32 answered 0 --
    and, with a live variant in the destination, wrote a payload where the tag
    belongs, so the next read raised "variant holds an unknown tag".

    A 16-byte RECORD through a pointer was always correct (it lowers to a block
    copy and never arrives here), which is why the gap read as variant-specific
    rather than as a pointer-store gap.

    var/out variant PARAMETERS do not come through this arm and are unaffected
    -- measured, not assumed, before this line was written. }
  if (IRKind[node] = IR_LOAD_SYM) and (Syms[IRA[node]].TypeKind = tyVariant) then
    WasmSlotAddr(IRA[node])
  else if IRKind[node] = IR_LOAD_MEM then WasmEmitValueAs(IRA[node], WT_I32,
                                             'variant operand address')
  else WasmEmitValueAs(node, WT_I32, 'variant operand');
end;

{ Evaluate the boxed value and leave it in the payload local as the 8 bytes
  the slot stores. ONE local for every payload shape: a double goes in as its
  IEEE-754 bits (i64.reinterpret_f64), which is what VT_DOUBLE's payload is
  defined to be, so nothing downstream has to know which arm ran. }
function WasmVariantPayload(valNode: Integer; tk: TTypeKind): Boolean;
begin
  WasmVariantPayload := False;
  if (tk = tyString) or (tk = tyAnsiString) then
  begin
    { An OWNED handle: the slot holds a reference and its release drops one.
      WasmEmitOwnedStr is the shared answer to "does this node already own its
      +1" -- a call result does, a variable does not -- and getting that wrong
      leaks one handle per boxed call result on every other backend. }
    if not WasmEmitOwnedStr(valNode) then Exit;
    WasmOp($AD, 'i64.extend_i32_u');
  end
  else if TypeIsFloat(tk) then
  begin
    WasmEmitValueAs(valNode, WT_F64, 'Variant payload');
    if WasmBodyBroken then Exit;
    WasmOp($BD, 'i64.reinterpret_f64');
  end
  else if TypeSlotSize(tk) > 4 then
  begin
    WasmEmitValueAs(valNode, WT_I64, 'Variant payload');
    if WasmBodyBroken then Exit;
  end
  else if tk = tyClass then
  begin
    { THE SLOT TAKES ITS OWN REFERENCE, unless the source already owns its +1
      (a call result, a NilPy construction's conduit temp) -- the predicate
      every other backend asks (IRNodeOwnsManagedObj). Without it `v = xs;
      v = 1` released xs's only reference and freed the list under its
      owner: `len(xs)` read the freed block's fill afterwards, and a list
      handed to a pylib shim inside a loop was empty from the 2nd iteration.
      PXXObjRetain no-ops on an instance with no refcount header.
      bug-a-a-variant-store-of-an-object-does-not-retain-on-wasm32 }
    WasmEmitValueAs(valNode, WT_I32, 'Variant payload');
    if WasmBodyBroken then Exit;
    if not IRNodeOwnsManagedObj(valNode) then
    begin
      WasmLocalTee(WasmVarAddrL);
      if not WasmCallRtl('PXXObjRetain') then Exit;
      WasmLocalGet(WasmVarAddrL);
    end;
    WasmOp($AD, 'i64.extend_i32_u');
  end
  else
  begin
    WasmEmitValueAs(valNode, WT_I32, 'Variant payload');
    if WasmBodyBroken then Exit;
    { The WIDENING IS CHOSEN BY THE SOURCE'S SIGNEDNESS, not by the tag. A
      4-byte signed payload sign-extends and an unsigned one zero-fills;
      tyNativeInt maps to VT_INT64, so a negative NativeInt zero-filled reads
      back as a huge unsigned. The 32-bit peers carry the same note. }
    if TypeSigned(tk) then WasmOp($AC, 'i64.extend_i32_s')
    else WasmOp($AD, 'i64.extend_i32_u');
  end;
  WasmLocalSet(WasmVarPayL);
  WasmVariantPayload := True;
end;

{ Slot address on the stack, payload already in the local: clear the old value,
  write tag / zero / payload, and LEAVE THE ADDRESS on the stack (IR_VAR_BOX's
  value is that address; the statement arm drops it). }
procedure WasmVariantFill(tag: Integer; isObj: Boolean);
begin
  WasmLocalTee(WasmVarAddrL);
  if not WasmCallRtl('PXXVarClear') then Exit;
  WasmLocalGet(WasmVarAddrL); WasmI32Const(tag);
  WasmMemOp($36, 'i32.store', 2, 0);
  WasmLocalGet(WasmVarAddrL); WasmI32Const(0);
  WasmMemOp($36, 'i32.store', 2, 4);
  WasmLocalGet(WasmVarAddrL); WasmLocalGet(WasmVarPayL);
  WasmMemOp($37, 'i64.store', 3, 8);
  { a nil CLASS payload is Python's None -- see PXXVarNilObjIsNone }
  if isObj then
  begin
    WasmLocalGet(WasmVarAddrL);
    if not WasmCallRtl('PXXVarNilObjIsNone') then Exit;
  end;
  WasmLocalGet(WasmVarAddrL);
end;

{ v := <variant>: an ARC-correct 16-byte copy. }
procedure WasmVariantCopy(node: Integer);
begin
  { RETAIN THE SOURCE BEFORE TOUCHING THE DESTINATION, so `v := v` cannot free
    what it is about to read. }
  WasmVariantAddr(IRB[node]);
  if WasmBodyBroken then Exit;
  WasmLocalTee(WasmVarSrcL);
  if not WasmCallRtl('PXXVarRetain') then Exit;
  WasmVariantAddr(IRA[node]);
  if WasmBodyBroken then Exit;
  WasmLocalTee(WasmVarAddrL);
  { ReleasePayload, NOT Clear: Clear zeroes the 16 slot bytes, and when source
    and destination alias that wipes what the copy below is about to read --
    `v := v` came back Empty.
    bug-a-a-variant-assigned-to-itself-becomes-empty }
  if not WasmCallRtl('PXXVarReleasePayload') then Exit;
  WasmLocalGet(WasmVarAddrL); WasmLocalGet(WasmVarSrcL);
  WasmMemOp($29, 'i64.load', 3, 0);
  WasmMemOp($37, 'i64.store', 3, 0);
  WasmLocalGet(WasmVarAddrL); WasmLocalGet(WasmVarSrcL);
  WasmMemOp($29, 'i64.load', 3, 8);
  WasmMemOp($37, 'i64.store', 3, 8);
end;

{ The tag a boxing store writes: the type kind's, unless the SOURCE IS A CODE
  ADDRESS, which overrides it -- defs.inc's VT_CALLABLE_TAG. }
function WasmVariantTag(node: Integer; tk: TTypeKind): Integer;
begin
  WasmVariantTag := VariantTagForTk(tk, 'Variant :=');
  if IRSrcIsCallable(node) then WasmVariantTag := VT_CALLABLE_TAG;
end;

procedure WasmEmitVarStore(node: Integer);
var tk: TTypeKind;
begin
  tk := IntToTypeKind(IRC[node]);
  if tk = tyVariant then
  begin
    WasmVariantCopy(node);
    Exit;
  end;
  { PAYLOAD FIRST, destination second, and that is an ordering rather than a
    style: PXXVarClear releases the destination's old value, so an expression
    evaluated after it can read what it just freed. }
  if not WasmVariantPayload(IRB[node], tk) then Exit;
  WasmVariantAddr(IRA[node]);
  if WasmBodyBroken then Exit;
  WasmVariantFill(WasmVariantTag(IRB[node], tk), tk = tyClass);
  if WasmBodyBroken then Exit;
  WasmOp($1A, 'drop');            { a statement, so the slot address is unused }
end;

procedure WasmEmitVarBox(node: Integer);
var tk: TTypeKind;
begin
  tk := IntToTypeKind(IRC[node]);
  if not WasmVariantPayload(IRB[node], tk) then Exit;
  WasmVariantAddr(IRA[node]);     { the temp slot }
  if WasmBodyBroken then Exit;
  WasmVariantFill(WasmVariantTag(IRB[node], tk), tk = tyClass);
end;

procedure WasmEmitVarBinop(node: Integer);
var isCmp: Boolean; nm: AnsiString;
begin
  isCmp := IntToTypeKind(IRTk[node]) = tyBoolean;
  { PXXVarBinOp(dest, left, right, opTk, isCompare): Int64 -- five arguments,
    pushed in order, which on a stack machine IS the calling convention. }
  if isCmp then WasmI32Const(0)          { compare: no destination }
  else WasmBssAddr(Integer(IRIVal[node]));
  WasmVariantAddr(IRA[node]);
  if WasmBodyBroken then Exit;
  WasmVariantAddr(IRB[node]);
  if WasmBodyBroken then Exit;
  WasmI32Const(IRC[node]);
  if isCmp then WasmI32Const(1) else WasmI32Const(0);
  { PASCAL selects PXXVarBinOpPas -- the raw dispatch with FPC's string rule in
    front of it. NilPy keeps the raw one, because Python's rules for these pairs
    differ in every case ('5' * 3 is '555'). Falls back to the raw one when no
    builtin unit declares the Pascal wrapper, rather than failing to compile. }
  nm := 'PXXVarBinOpPas';
  if PyProgramMode or (FindProc(nm) < 0) then nm := 'PXXVarBinOp';
  if not WasmCallRtl(nm) then Exit;
  { The helper returns Int64 -- 0/1 for a compare, the destination ADDRESS
    otherwise. Both are i32 to everything downstream on a 32-bit target. }
  WasmOp($A7, 'i32.wrap_i64');
  { ...and it can RAISE -- `v('abc') + 1` (EVariantError), a variant `div 0` --
    so it owes the post-call exception check an ordinary call gets. It went
    through WasmCallRtl, which (rightly, for allocators and ARC) adds none, so
    the pending flag was set and nothing looked at it: inside `writeln(v + 1)`
    the line still printed, the `except` never ran, and the program died at
    exit with "Unhandled exception". As an assignment's source it happened to
    be caught by the next call's check, which is why only a write showed it.
    bug-a-wasm32-a-raise-inside-a-variant-operator-in-a-write-escapes-its-try }
  WasmEmitPostCall(WT_I32, True);
end;

procedure WasmEmitStmt(node, blk: Integer);
var pvt: Byte;
begin
  { Published for the VALUE emitters. A post-call exception check branches
    through this body's block nesting, and the call emitters — which run deep
    inside an expression — take no block argument and never will. }
  WasmCurBlk := blk;
  case IRKind[node] of
    IR_NOP, IR_BLOCK, IR_LABEL : ;
    IR_JUMP          : WasmEmitJump(node, blk);
    IR_TERMINATE     : WasmEmitTerminate(node, blk);
    IR_SET_SIGNAL:
      begin
        { A REFUSAL WITH A REASON, not the generic `unreachable`. xtensa's arm
          (ir_codegen_xtensa.inc) is the model and the precedent: where a target
          cannot install a handler, saying so at COMPILE time is the whole
          value, because the alternative is a module that compiles, validates,
          and traps on the line that asked.

          Reachable only from a program that calls SetSignalHandler directly --
          the Pascal parser does not gate on TargetHasSignalRuntime -- so this
          is not the arm that fixed the 55-source census regression. That was
          the predicate itself, which now answers False here and so leaves
          PXX_HAS_SIGNALS undefined. This arm is what a hand-written
          SetSignalHandler call meets, and before it that call produced
          `wasm trap: unreachable` at run time from a module that had validated
          clean. }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        Error('SetSignalHandler needs a signal runtime, which this build has none of'
              + ' (a wasm module has no OS to deliver a signal)');
      end;
    IR_CALL          : WasmEmitCall(node, True);
    IR_CALL_IND      : WasmEmitCallInd(node, True);
    IR_VIRTUAL_CALL  : WasmEmitVirtualCall(node, True);
    IR_JUMP_IF_FALSE : WasmEmitJumpIfFalse(node, blk);
    IR_STORE_MEM     : WasmEmitStoreMem(node);
    { The ARC-correct whole-dyn-array store into a slot ADDRESS. wasm32 was the
      last backend without it and did not fall back to IR_STORE_MEM the way
      xtensa deliberately does -- ir.inc emits this op for every target except
      xtensa, so wasm32 simply REFUSED the body (`IR op 60`). A refusal is the
      good failure here; what the five other backends had before they took this
      op was the silent one, a handle published without a retain and freed
      under its second owner. }
    IR_STORE_DYN     : WasmEmitDynStore(False, IRA[node], IRB[node],
                                        GetOrAllocNodeDynDesc(node));
    IR_WRITE, IR_WRITELN : WasmEmitWrite(node);
    IR_COPY_REC      : WasmEmitCopyRec(node);
    IR_COPY_REC_MANAGED : WasmEmitCopyRecManaged(node);
    IR_SET_COPY      : WasmEmitSetCopy(node);
    IR_SETLEN_DYN    : WasmEmitSetLenDyn(node);
    IR_DEFAULT_MEM   : WasmEmitDefaultMem(node);
    IR_ZERO_SYM      : WasmEmitZeroSym(node);
    IR_EXC_ENTER     : WasmEmitExcEnter(node);
    IR_EXC_LEAVE     : WasmEmitExcLeave(node);
    IR_RAISE         : WasmEmitRaise(node, blk);
    IR_EXC_STORE     : WasmEmitExcStore(node);
    IR_EXC_PARK      : WasmEmitExcPark(node);
    IR_EXC_CLEAR     : WasmEmitExcClear;
    IR_EXC_MATCH     : WasmEmitExcMatch(node, blk, False);
    IR_EXC_MATCH_HIT : WasmEmitExcMatch(node, blk, True);
    IR_SETLEN_STR    : WasmEmitSetLenStr(node);
    IR_VAR_STORE     : WasmEmitVarStore(node);
    IR_STORE_SYM :
      { A managed string's SLOT is pointer-sized and its stores are therefore
        scalar-shaped, which is exactly the trap: `m := 'lit'` through the
        scalar path stores the address of the literal's frozen [len][chars]
        blob AS IF it were a heap handle. The module validates, the program
        runs, and every later read of m is off by the 8-byte prefix — measured
        as `s := m` copying `0c 00 00 00 00 00 00 00 from ma` into a string[15]
        where FPC and the x86-64 build both give `from managed`.

        Assigning a managed string is not one store. It is materialise-from-
        literal (PXXStrFromLit), or retain, or move-without-retain for a value
        that already owns its reference, then release the old handle — and a
        var parameter publishes into the CALLER's slot, not the local one
        (ir_codegen.inc:4988-5060). That is a phase, and until it is done the
        honest answer is a refusal that names itself. READING a managed string
        stays supported: a load hands back the handle and takes no ownership. }
      if Syms[IRA[node]].IsArray and (Syms[IRA[node]].ArrLen = -1) then
        WasmEmitDynStore(True, IRA[node], IRB[node],
                         GetOrAllocSymRTTI(IRA[node]))
      else if Syms[IRA[node]].TypeKind = tyAnsiString then
        WasmEmitManagedStore(True, IRA[node], IRB[node])
      else if TypeIsFrozenString(Syms[IRA[node]].TypeKind) then
        { A symbol destination knows its own kind exactly — the symbol is the
          only thing that records the prefix width, which is why this does not
          go through IRFrozenKindOfAddr's "tyString when undeterminable". }
        WasmEmitFrozenStore(True, IRA[node], IRB[node], SymStrCap[IRA[node]],
                            Syms[IRA[node]].TypeKind)
      else if (Syms[IRA[node]].TypeKind = tyRecord) and (not Syms[IRA[node]].IsArray) and
              (Syms[IRA[node]].Name = '') and WasmNodeIsAggRetCall(IRB[node]) then
      begin
        { the address of the call's filled destination, parked (see WasmIsAggTmp) }
        WasmLValueAddr(IRA[node]);
        WasmEmitValueAs(IRB[node], WT_I32, 'assignment to ' + WasmSymLabel(IRA[node]));
        if not WasmBodyBroken then
        begin
          WasmTypeStore(tyPointer, WT_I32);
          WasmNoteAggTmp(IRA[node]);
        end;
      end
      else if WasmSlotType(IRA[node], pvt) then
      begin
        WasmLValueAddr(IRA[node]);
        { The value is brought to the SLOT's width before the store, not
          after: `i: Integer; j: Int64; i := j` is a defined truncation in
          Pascal and an i32.store of an i64 in wasm, which is not an
          instruction. }
        WasmEmitValueAs(IRB[node], pvt,
                        'assignment to ' + WasmSymLabel(IRA[node]));
        if not WasmBodyBroken then
          WasmTypeStore(Syms[IRA[node]].TypeKind, pvt);
      end;
  else
    { Anything not yet handled is RECORDED rather than skipped. A skipped IR op
      is a program that compiles and computes the wrong answer, which is the
      failure class this target exists to make impossible. }
    if IRTopLevelStmt(node) then
      WasmUnsupported('statement IR op ' + WasmIntStr(IRKind[node]));
  end;
end;

{ Walk the body once, cutting it into basic blocks. Called TWICE with the same
  rule: `emit = False` counts the blocks and maps each label to one, `emit =
  True` emits the code. The rule lives in ONE procedure because two copies of
  it would drift, and a drift here does not fail to build — it makes the
  br_table's arm count disagree with the number of blocks actually emitted, so
  every jump lands one block off. That is a wrong answer with a valid module,
  which is the shape this file spends its comments trying to avoid.

  A block starts at a label, and at the statement after a jump. Adjacent labels
  share a block and a label straight after a jump reuses the block that jump
  opened, so the common `jump end; label else` pattern costs one block and not
  two — which matters, because block count is nesting depth and nesting depth
  is the one measured cap this scheme has. }
procedure WasmWalkBody(emit: Boolean);
var i, curBlk, nStmt: Integer; pending: Boolean;
begin
  curBlk := 0;
  nStmt := 0;
  pending := False;
  if not emit then
  begin
    WasmHasTerminate := False;
    WasmExcSites := 0;
    WasmExcHasHandler := False;
  end;
  for i := 0 to IRCount - 1 do
  begin
    if IRKind[i] = IR_LABEL then
    begin
      if (nStmt > 0) or pending then
      begin
        Inc(curBlk); nStmt := 0; pending := False;
        if emit then WasmEnd;
      end;
      if (not emit) and (IRIVal[i] >= 0) and (IRIVal[i] < MAX_IR) then
      begin
        WasmLabelBlock[IRIVal[i]] := curBlk;
        WasmLabelStamp[IRIVal[i]] := WasmBodySerial;
      end;
    end
    else if IRTopLevelStmt(i) then
    begin
      if pending then
      begin
        Inc(curBlk); nStmt := 0; pending := False;
        if emit then WasmEnd;
      end;
      Inc(nStmt);
      if (not emit) and (IRKind[i] = IR_EXC_ENTER) then
      begin
        WasmExcSlot[i] := WasmExcSites;
        Inc(WasmExcSites);
        WasmExcHasHandler := True;
      end;
      if emit then WasmEmitStmt(i, curBlk);
      if (IRKind[i] = IR_JUMP) or (IRKind[i] = IR_JUMP_IF_FALSE)
         or (IRKind[i] = IR_EXC_MATCH) or (IRKind[i] = IR_EXC_MATCH_HIT) then
        { A class test is a conditional jump wearing a different opcode, so it
          ends its basic block exactly as IR_JUMP_IF_FALSE does. Without this
          the arms of a multi-handler `except` share one block and the fallthrough
          runs the next arm's body. }
        pending := True
      else if IRKind[i] = IR_TERMINATE then
      begin
        { An early Exit branches OUT of the dispatch, so it needs one to exist.
          A body whose only control flow is a trailing `Exit;` would otherwise
          have a single basic block, no enclosing blocks, and nowhere for the
          branch to go — so the terminate both ends its block and forces the
          construction. }
        pending := True;
        WasmHasTerminate := True;
      end;
    end;
  end;
  if not emit then WasmBlockCount := curBlk + 1;
end;

{ Open the nested blocks and the br_table. Emitted only when the body actually
  branches. }
procedure WasmOpenDispatch;
var i: Integer;
begin
  WasmI32Const(0);
  WasmLocalSet(WasmLocalPc);
  WasmBlock(WT_VOID);                       { $exit }
  WasmLoop(WT_VOID);                        { $L }
  for i := 0 to WasmBlockCount - 1 do
    WasmBlock(WT_VOID);                     { B(n-1) .. B0 }
  WasmLocalGet(WasmLocalPc);
  { Arms 0..n-1 reach the blocks; the default reaches $exit, which from here is
    n blocks plus the loop plus one. It is what a $pc of n — the value nothing
    sets, because falling off the last block leaves the loop on its own — would
    take, and it is also the only safe answer for a $pc that is somehow out of
    range. }
  WasmBrTableSeq(WasmBlockCount, WasmBlockCount + 1);
  WasmEnd;                                  { closes B0; block 0's code follows }
end;

{ Close the dispatch. WasmWalkBody has already emitted the `end` that opens
  each block after the first, so what is left is the loop and $exit. }
procedure WasmCloseDispatch;
begin
  WasmEnd;                                  { loop }
  WasmEnd;                                  { $exit }
end;

{ ===== atomics =====

  `__pxxatomic_xchg/cas/add` — a read-modify-write on addr^ returning the OLD
  value. On this target it is a plain load, a plain modify and a plain store,
  and that is not a shortcut: **a wasm MVP module has exactly one thread of
  execution.** There is no other core, no interrupt, and no second agent that
  could observe the middle of the sequence, so the sequence is indivisible by
  construction rather than by a prefix.

  The argument is SEMANTIC, and riscv32 is the model for stating one and then
  stating where it stops (ir_codegen_riscv32.inc:3444: masking interrupts IS
  the atomic on a single-core part with no A extension, and it refuses on a
  multi-core one because the argument does not reach the other core). Here the
  premise is stronger and the refusal condition is the same shape:

  **THIS STOPS BEING TRUE THE DAY THIS TARGET GAINS THREADS.** The wasm threads
  proposal gives a module a `shared` memory and real concurrent agents, and
  every one of these sequences becomes a race — silently, because the code that
  is wrong is the code that is here. riscv32 can ask a capability table
  (`SocCoreCount`); there is nothing to ask here, because whether a module is
  threaded is a MODULE-LEVEL decision this compiler does not yet make. So there
  is no guard to write, only a condition to record — and it is recorded in
  `devdocs/dev/threading-model.md` as well as here, because the person who adds
  threads to this target will be reading a threading document and has no reason
  to open an atomics lowering.

  The 64-bit variants are refused: NativeInt is four bytes here, so a 64-bit
  read-modify-write is two i64 memory ops, and while the single-thread argument
  covers those too, nothing on this target generates them and an untested arm
  is worse than a named refusal.

  The intrinsic is typed Int64, so the old value is sign-extended to i64 —
  the same fold riscv32 does into a0:a1. }
procedure WasmEmitAtomic(node: Integer);
var argNode, nArgs, i: Integer;
    aAddr, aB, aC, aOld: Integer;
    op: Int64;
begin
  op := IRIVal[node];
  if (op = ATOMIC_XCHG64) or (op = ATOMIC_CAS64) or (op = ATOMIC_ADD64) then
  begin
    WasmUnsupported('__pxxatomic_*64 on a 32-bit target');
    Exit;
  end;

  aAddr := WasmAddLocal(WT_I32, 'ataddr');
  aB    := WasmAddLocal(WT_I32, 'atb');
  aC    := WasmAddLocal(WT_I32, 'atc');
  aOld  := WasmAddLocal(WT_I32, 'atold');

  { Args arrive as an IR_ARG chain: addr, then the operands. Each is evaluated
    once, in order, into its own local — the register backends push them and
    pop in reverse for the same reason. }
  nArgs := 0;
  argNode := IRA[node];
  while (argNode <> -1) and (nArgs < 3) do
  begin
    WasmEmitValueAs(IRA[argNode], WT_I32, 'atomic argument');
    if WasmBodyBroken then Exit;
    if nArgs = 0 then WasmLocalSet(aAddr)
    else if nArgs = 1 then WasmLocalSet(aB)
    else WasmLocalSet(aC);
    Inc(nArgs);
    argNode := IRB[argNode];
  end;
  if (argNode <> -1)
     or ((op = ATOMIC_CAS) and (nArgs <> 3))
     or ((op <> ATOMIC_CAS) and (nArgs <> 2)) then
  begin
    WasmUnsupported('atomic op ' + WasmIntStr(Integer(op)) + ' with '
                    + WasmIntStr(nArgs) + ' arguments');
    Exit;
  end;

  { old := addr^ — read once and kept, because it is both the result and, for
    CAS, the value the comparison is against. }
  WasmLocalGet(aAddr);
  WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(aOld);

  if op = ATOMIC_CAS then
  begin
    { addr^ := newval, only when old = expected. A real `if`: a select would
      store unconditionally, which for a failed CAS is a write that must not
      happen — the one place a spurious store is observable even single
      threaded, because the caller's next read is the retry loop's condition. }
    WasmLocalGet(aOld); WasmLocalGet(aB); WasmOp($46, 'i32.eq');
    WasmIf(WT_VOID);
      WasmLocalGet(aAddr); WasmLocalGet(aC);
      WasmMemOp($36, 'i32.store', 2, 0);
    WasmEnd;
  end
  else if op = ATOMIC_ADD then
  begin
    WasmLocalGet(aAddr);
    WasmLocalGet(aOld); WasmLocalGet(aB); WasmOp($6A, 'i32.add');
    WasmMemOp($36, 'i32.store', 2, 0);
  end
  else   { ATOMIC_XCHG }
  begin
    WasmLocalGet(aAddr); WasmLocalGet(aB);
    WasmMemOp($36, 'i32.store', 2, 0);
  end;

  WasmLocalGet(aOld);
  WasmOp($AC, 'i64.extend_i32_s');
end;

{ ===== string operands: one value, split into (length, data pointer) =====

  Every RTL string routine takes a length and a POINTER TO THE CHARACTERS, and
  the three string-shaped things this target can produce reach those two
  differently:

    AnsiString   the value IS the character pointer; the length is the
                 NativeInt at handle-8 — i32 here, where x86-64 reads a qword —
                 and a nil handle has length 0 and must not be dereferenced.
    frozen       the value is a [len:8][chars] buffer: length at +0, chars at +8.
    Char         neither. It is a VALUE, so it has to be spilled to memory
                 before anything can point at it — one byte of frame scratch,
                 length 1.

  Same three rules as EmitA64StringParts (ir_codegen_aarch64.inc), which is
  where they are written down for the register backends; this is that table in
  wasm, not a second opinion about it. The Char arm is the one that is easy to
  talk yourself out of — the compare arm's comment over there says the AN_BINOP
  lowering already wraps a Char into a string — but the concat arm passes the
  raw operand type and the `charStackOff` parameter exists for exactly this, so
  it is implemented rather than assumed away.

  The node is evaluated EXACTLY ONCE, into valLoc, because an operand may be a
  call and the register backends spill it for the same reason. valLoc is also
  what the caller releases afterwards when the operand owned its reference. }
function WasmStrParts(node, scrLoc, scratchOfs: Integer;
                      valLoc, lenLoc, srcLoc: Integer): Boolean;
var tk: TTypeKind;
begin
  WasmStrParts := False;
  tk := WasmStrTypeOf(node);

  { The value is emitted BEFORE the three locals are written, and it may itself
    be a nested string expression using the next depth's slots — which is why
    the caller allocates these at ITS depth and hands them in, rather than this
    reaching for the pool while a nested emission is in flight. }
  WasmEmitValueAs(node, WT_I32, 'string operand');
  if WasmBodyBroken then Exit;
  { A managed string reached through a FIELD or an ELEMENT yields the address
    of the handle SLOT, not the handle — the same extra deref WasmEmitLength
    inserts for the same two shapes (ir_codegen.inc:7396). }
  if (tk = tyAnsiString)
     and ((IRKind[node] = IR_FIELD) or (IRKind[node] = IR_INDEX)) then
    WasmMemOp($28, 'i32.load', 2, 0);
  WasmLocalSet(valLoc);

  if tk = tyAnsiString then
  begin
    WasmLocalGet(valLoc); WasmLocalSet(srcLoc);
    WasmI32Const(0); WasmLocalSet(lenLoc);
    { A real `if`, not a select: select evaluates both arms and the false arm
      loads from handle-8, which for a nil handle is 0xFFFFFFF8 and traps. }
    WasmLocalGet(valLoc);
    WasmIf(WT_VOID);
      WasmLocalGet(valLoc); WasmI32Const(8); WasmOp($6B, 'i32.sub');
      WasmMemOp($28, 'i32.load', 2, 0);
      WasmLocalSet(lenLoc);
    WasmEnd;
    WasmStrParts := True;
    Exit;
  end;

  if TypeIsFrozenString(tk) then
  begin
    { tk is WasmStrTypeOf's answer, which resolves the generic tyString to the
      kind that carries the width — so this reads a shortstring's one byte and a
      tyString's eight without a second question being asked here. }
    WasmLocalGet(valLoc); WasmFrozenLoadLen(tk);
    WasmLocalSet(lenLoc);
    WasmLocalGet(valLoc); WasmFrozenToChars(tk);
    WasmLocalSet(srcLoc);
    WasmStrParts := True;
    Exit;
  end;

  if tk = tyChar then
  begin
    if scrLoc < 0 then
    begin
      WasmUnsupported('a Char string operand here has nowhere to spill — '
                      + 'the caller passed no scratch');
      Exit;
    end;
    WasmLocalGet(scrLoc);
    if scratchOfs > 0 then
    begin
      WasmI32Const(scratchOfs); WasmOp($6A, 'i32.add');
    end;
    WasmLocalSet(srcLoc);
    WasmLocalGet(srcLoc); WasmLocalGet(valLoc);
    WasmMemOp($3A, 'i32.store8', 0, 0);
    WasmI32Const(1); WasmLocalSet(lenLoc);
    WasmStrParts := True;
    Exit;
  end;

  WasmUnsupported('string operand of type ' + WasmTypeKindName(tk));
end;

{ Release an operand that OWNED its reference — a concat result or a call
  result, handed over at +1 by whoever built it. The register backends do this
  after the RTL call and before yielding the result
  (ir_codegen_aarch64.inc:1542), and without it `if F(x) = 'abc'` leaks F's
  string on every evaluation. A plain variable is NOT released: this expression
  never owned it. }
procedure WasmStrReleaseTemp(node, valLoc: Integer);
var hp: Integer;
begin
  if WasmStrTypeOf(node) <> tyAnsiString then Exit;
  if not IRNodeOwnsManagedStr(node) then Exit;
  hp := WasmWriteHelper('PXXStrDecRef');
  if hp < 0 then Exit;
  WasmLocalGet(valLoc);
  WasmCall(WasmSlotForProc(hp), 'PXXStrDecRef');
end;

{ `a + b` and the six comparisons, on either string kind.

  Concatenation and comparison are RTL CALLS on every target — there is no
  instruction for either — so the whole of this is: split both operands, push
  four arguments in the callee's order, call, spill the result, release any
  operand temp, yield.

  The argument orders are NOT the same and the types cannot catch a swap
  (all four are i32 here), so they are copied from the declarations rather
  than remembered:

      PXXStrConcat(lenA, srcA, srcB, lenB)     <- note: len,src,src,len
      PXXStrEq    (lenA, srcA, lenB, srcB)
      PXXStrCmp3  (lenA, srcA, lenB, srcB)

  Ordered comparison exists here on purpose. It reached NO cross backend for a
  long time: only =/<> were special-cased and `a < b` fell through to the
  integer compare, comparing two heap HANDLES, so `'zzz' < 'aaa'` answered by
  allocation order — silently, and identically wrongly, on four targets
  (bug-a-ordered-string-comparison-of-a-parameter-compares-handles-on-every-cross-target).
  This backend refuses rather than guesses, so it could not have shipped that
  bug — but it could have shipped the refusal forever, which is why the whole
  set lands at once.

  The result of a compare is Boolean, which WasmNodeResultType already answers
  for any compare op; PXXStrEq and PXXStrCmp3 return Int64, so the i64 they
  leave is folded to an i32 0/1 here rather than by the consumer. }
function WasmEmitStrBinop(node: Integer; op: TTokenKind): Boolean;
var lv, ll, ls, rv, rl, rs, hp, res, scr: Integer;
    left, right: Integer;
    ok: Boolean;
begin
  WasmEmitStrBinop := False;
  left := IRA[node];
  right := IRB[node];

  if WasmStrDepth >= WASM_STR_DEPTH then
  begin
    WasmUnsupported('string expression nested more than '
                    + WasmIntStr(WASM_STR_DEPTH) + ' deep');
    Exit;
  end;
  { Slots taken at THIS depth; operands emitted at the next one. The eight are
    laid out once here so the two arms below cannot disagree about which is
    which. }
  scr := WasmStrSlot(0);
  lv := WasmStrSlot(1); ll := WasmStrSlot(2); ls := WasmStrSlot(3);
  rv := WasmStrSlot(4); rl := WasmStrSlot(5); rs := WasmStrSlot(6);
  res := WasmStrSlot(7);

  if op = tkPlus then
  begin
    if IntToTypeKind(IRTk[node]) <> tyAnsiString then
    begin
      { `fz := a + b` with fz a string[N] builds the result in a stack buffer
        rather than on the heap (ir_codegen_aarch64.inc:1558) — a different
        shape with its own capacity rule, and refused by name until it is
        written rather than approximated with a heap concat that would be the
        wrong TYPE, not merely the wrong size. }
      WasmUnsupported('concatenation producing '
                      + WasmTypeKindName(IntToTypeKind(IRTk[node]))
                      + ' — a frozen result is built in place, not on the heap');
      Exit;
    end;
    hp := WasmWriteHelper('PXXStrConcat');
    if hp < 0 then Exit;
    WasmStrScratchPush(scr);
    Inc(WasmStrDepth);
    ok := WasmStrParts(left, scr, 0, lv, ll, ls)
          and WasmStrParts(right, scr, 8, rv, rl, rs);
    Dec(WasmStrDepth);
    if not ok then Exit;
    WasmLocalGet(ll); WasmLocalGet(ls);
    WasmLocalGet(rs); WasmLocalGet(rl);
    WasmCall(WasmSlotForProc(hp), 'PXXStrConcat');
    WasmLocalSet(res);
    WasmStrReleaseTemp(left, lv);
    WasmStrReleaseTemp(right, rv);
    WasmStrScratchPop(scr);
    WasmLocalGet(res);
    WasmEmitStrBinop := True;
    Exit;
  end;

  if (op = tkEq) or (op = tkNeq) then
    hp := WasmWriteHelper('PXXStrEq')
  else if (op = tkLt) or (op = tkLe)
          or (op = tkGt) or (op = tkGe) then
    hp := WasmWriteHelper('PXXStrCmp3')
  else
    Exit;                 { not an operator strings have — refused by the caller }
  if hp < 0 then Exit;

  WasmStrScratchPush(scr);
  Inc(WasmStrDepth);
  ok := WasmStrParts(left, scr, 0, lv, ll, ls)
        and WasmStrParts(right, scr, 8, rv, rl, rs);
  Dec(WasmStrDepth);
  if not ok then Exit;
  WasmLocalGet(ll); WasmLocalGet(ls);
  WasmLocalGet(rl); WasmLocalGet(rs);
  WasmCall(WasmSlotForProc(hp), Procs[hp].Name);

  { Both helpers return Int64. PXXStrEq gives 1/0 and PXXStrCmp3 gives -1/0/1,
    so every one of the six answers is "compare the returned i64 against 0"
    with the operator the source asked for — equality included, because
    `PXXStrEq(..) <> 0` IS `a = b`. }
  WasmI64Const(0);
  if op = tkEq then WasmOp($52, 'i64.ne')
  else if op = tkNeq then WasmOp($51, 'i64.eq')
  else if op = tkLt then WasmOp($53, 'i64.lt_s')
  else if op = tkLe then WasmOp($57, 'i64.le_s')
  else if op = tkGt then WasmOp($55, 'i64.gt_s')
  else WasmOp($59, 'i64.ge_s');
  WasmLocalSet(res);
  WasmStrReleaseTemp(left, lv);
  WasmStrReleaseTemp(right, rv);
  WasmStrScratchPop(scr);
  WasmLocalGet(res);
  WasmEmitStrBinop := True;
end;

{ ===== managed locals: zero at entry, release at exit =====

  A managed string local's slot is FRAME memory, and this target's frame is the
  shadow stack — whatever the previous call left there. The publish sequence
  reads the slot to find the handle it must release, so an unwritten slot hands
  stale bytes to PXXStrDecRef: measured as `Make` trapping on its very first
  `Make := 'one'`, because $fp+8 held a leftover from the caller's writeln.
  Every register backend zeroes these in its prologue for exactly this reason
  (ir_codegen.inc:10037, pasparser_expr.inc:170, and the four notes there, each
  one a bug where a slot was released before it was ever written). Those passes
  emit machine code through EmitZeroFrameSlot and cannot reach this target,
  which has its own prologue — so this is the same rule, expressed here.

  The two loops share their predicate ON PURPOSE. Zeroing a slot the exit does
  not release leaks; releasing a slot the entry does not zero is the trap
  above. They are the same set or they are a bug, so they are written as one
  procedure with a flag rather than two loops that can drift.

  The RESULT symbol is zeroed and NOT released: a function hands its result
  over already owned, so releasing it here would free the string the caller is
  about to read. That is i386's rule too (`i <> retSymIdx`,
  ir_codegen.inc:10154).

  Scalars only, for now. A record with a managed field, a static array of
  string and a variant local are each their own release shape, and every one of
  them is still refused by name elsewhere on this target — so the honest scope
  is what can actually be stored. }
procedure WasmEmitManagedLocals(release: Boolean; retSym: Integer);
var i, hp, hpDyn, hpK, mek, mz, nz: Integer;
    act, a1, a2, a3: Integer;   { the ONE classification -- ScopeExitReleaseAction, symtab.inc }
begin
  if CurProc < 0 then Exit;    { a program-body chunk: its variables are BSS,
                                 which the module's own memory image zeroes }
  { The string and dynarray release helpers are looked up WHEN A SLOT NEEDS
    ONE, like every other helper below. Looked up eagerly they were demanded by
    every routine with an epilogue: `function AddTwo(a, b: Integer)` asked for
    PXXDynArrayRelease, found no builtinheap, and -- when a missing helper was
    a floor -- was emitted as `unreachable` (pin v423 did that silently); once
    a missing helper failed the build, it refused a program with nothing
    managed in it (T full, test-emit-obj, at aef4ee1310f9). }
  hp := -1; hpDyn := -1; mz := -1;
  { A DYNAMIC ARRAY local joins the release loop, and the release takes a
    descriptor where a string's does not. Zeroing matters for the same reason
    and one more: the FIRST assignment to the slot reads the old handle to
    release it, so an unzeroed slot hands PXXDynArrayRelease whatever the
    previous call left on the shadow stack.

    THE TWO HALVES ANSWER DIFFERENT QUESTIONS AND NOW HAVE DIFFERENT
    PREDICATES, which is the point rather than an inconsistency. They shared
    one for as long as the only managed locals this target could declare were
    strings and dynamic arrays; conflating "what must start nil" with "what
    this backend knows how to release" is precisely what hid the gap below. }
  if release then
  begin
    { ONE ARM PER MANAGED KIND, IN riscv32's ORDER AND WITH riscv32's PREDICATES.

      This half used to ask its own two-line question -- scalar AnsiString or
      dynamic array -- while the zero half below asked the shared table. The
      comment above says why the two predicates legitimately differ; it does not
      license this one being a hand-written list, and it was. MEASURED against
      x86-64 with -dPXX_ALLOC_CENSUS, allocation counts identical on both sides
      so only the frees differed: a COM interface local was released 0 times of
      1, a record with managed fields left live=269 against 2, a static array of
      AnsiString left live=543 against 3, and a Variant local did not leak at all
      -- it TRAPPED, `wasm unreachable`, exit 134, on a program x86-64 runs
      clean. Five kinds, one missing dispatch.

      The predicates are copied from the riscv32 arm of
      EmitManagedLocalCleanupForTarget rather than rewritten, because the set of
      managed kinds is a SHARED fact and a seventh backend restating it is how
      six of them end up agreeing and one does not. When a kind is added there,
      it has to be added here; the arms are in the same order so the diff lines
      up. bug-a-managed-locals-leak-at-ORDINARY-scope-exit-on-wasm32-and-a-variant-local-traps }
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      { The skip predicate, per symbol, in the shape the six other copies of this
        loop use. Without it a managed local a generator holds ACROSS A YIELD is
        released at the yield -- the yield IS a return from the step function, so
        this loop runs -- and the generator resumes holding a dead handle. Six
        lines of NilPy printed 4 5 on x86-64 and 4 2 here.

        PER SYMBOL and not as a blanket exit above: f891bbe8e was the blanket
        version on the register arms and it threw out the step function's hidden
        temps, which are not live state and DO need releasing. The predicate is
        the thing that tells the two apart, using what AssignStacklessSlots
        already computed. }
      if (not SymSkipScopeExitRelease(i)) and
         SymReleasedAtScopeExit(i) and (i <> retSym) then
      begin
        act := ScopeExitReleaseAction(i, a1, a2, a3);
        if act = SXR_INTF then
        begin
          { COM/ARC interface local: _Release the held reference (nil-safe).
            PXXIntfRelease is a FUNCTION, so its result has to be dropped --
            wasm validates the operand stack and a leftover value is a module
            that will not load, which is at least a loud failure. }
          hpK := WasmWriteHelper('PXXIntfRelease');
          if hpK >= 0 then
          begin
            WasmSlotAddr(i);                    { the SLOT ADDRESS, not the handle }
            WasmWriteConstArg(hpK, 1, SymTR[i].RecId - REC_UCLASS_BASE);
            WasmCall(WasmSlotForProc(hpK), 'PXXIntfRelease');
            WasmOp($1A, 'drop');
          end;
        end
        else if act = SXR_ARRIMM then
        begin
          { STATIC array with MANAGED ELEMENTS: release every element. }
          hpK := WasmWriteHelper('PXXArrayReleaseImmediate');
          if hpK >= 0 then
          begin
            mek := a2;
            WasmSlotAddr(i);                                  { &arr }
            WasmWriteConstArg(hpK, 1, a1);
            WasmWriteConstArg(hpK, 2, mek);
            if mek = 3 then
              WasmRecDescAddr(a3 + REC_UCLASS_BASE)               { record elements }
            else
              WasmWriteConstArg(hpK, 3,
                a3);
            WasmCall(WasmSlotForProc(hpK), 'PXXArrayReleaseImmediate');
          end;
        end
        else if act = SXR_STR then
        begin
          WasmSlotAddr(i);
          WasmMemOp($28, 'i32.load', 2, 0);     { the handle }
          if hp < 0 then hp := WasmWriteHelper('PXXStrDecRef');
          WasmCall(WasmSlotForProc(hp), 'PXXStrDecRef');
        end
        else if act = SXR_VAR then
        begin
          { Variant local: clear, which releases any managed payload. This is
            the row that TRAPPED rather than leaked. }
          hpK := WasmWriteHelper('PXXVarClear');
          if hpK >= 0 then
          begin
            WasmSlotAddr(i);
            WasmCall(WasmSlotForProc(hpK), 'PXXVarClear');
          end;
        end
        else if act = SXR_OBJ then
        begin
          { NilPy-user class local: drop the binding's ref at scope exit, the
            same row ir_codegen.inc emits for x86-64 and symtab.inc's shared
            EmitManagedLocalCleanup emits for the five register arms. This arm
            was ABSENT here until 2026-09-06 and it was the only one missing, so
            an object binding held in a local leaked once per call on wasm32 and
            nowhere else -- measured with -dPXX_ALLOC_CENSUS on a NilPy loop
            calling a function that binds one instance: live 1900 at N=2000 and
            7815 at N=8000 against a flat live=1 on x86-64 for the same source.
            The pointer goes in BY VALUE, as on every other backend; the callee
            carries the nil check and the population-tag guard, so a
            Pascal-created instance parked here is left alone. }
          hpK := WasmWriteHelper('PXXObjRelease');
          if hpK >= 0 then
          begin
            WasmSlotAddr(i);
            WasmMemOp($28, 'i32.load', 2, 0);     { the instance pointer }
            WasmCall(WasmSlotForProc(hpK), 'PXXObjRelease');
          end;
        end
        else if act = SXR_PROMO then
        begin
          { Promotable-int local: release a heap-tier payload. Optional by
            profile -- WasmWriteHelper answers -1 where promocore is absent,
            exactly as FindProc does for the register backends. }
          hpK := WasmWriteHelper('PXXPromoClear');
          if hpK >= 0 then
          begin
            WasmSlotAddr(i);
            WasmCall(WasmSlotForProc(hpK), 'PXXPromoClear');
          end;
        end
        else if act = SXR_RECORD then
        begin
          { Record with managed fields. COM interface members go through their
            own pass FIRST, as on every other backend. The descriptor is reached
            through WasmRecDescAddr -- this backend has no code->data fixups, so
            the address is loaded from a Data[] cell rather than relocated in. }
          if RecordHasComIntfFields(SymTR[i].RecId) then
          begin
            hpK := WasmWriteHelper('PXXRecordReleaseIntf');
            if hpK >= 0 then
            begin
              WasmSlotAddr(i);
              WasmRecDescAddr(SymTR[i].RecId);
              WasmCall(WasmSlotForProc(hpK), 'PXXRecordReleaseIntf');
            end;
          end;
          hpK := WasmWriteHelper('PXXRecordRelease');
          if hpK >= 0 then
          begin
            WasmSlotAddr(i);
            WasmRecDescAddr(SymTR[i].RecId);
            WasmCall(WasmSlotForProc(hpK), 'PXXRecordRelease');
          end;
        end
        else if act = SXR_DYNARR then
        begin
          WasmSlotAddr(i);
          WasmMemOp($28, 'i32.load', 2, 0);     { the handle }
          WasmDataAddr(GetOrAllocSymRTTI(i));
          if hpDyn < 0 then hpDyn := WasmWriteHelper('PXXDynArrayRelease');
          WasmCall(WasmSlotForProc(hpDyn), 'PXXDynArrayRelease');
        end;
      end;
    Exit;
  end;

  { THE ZERO HALF ASKS ManagedLocalZeroBytes, the SHARED table, rather than
    its own list of kinds. This target's guarantee has had three mechanisms —
    this pass, the x86-64 fall-through in EmitZeroFrameSlot emitting into an
    unread buffer, and that routine's loud Error for wide extents — where the
    routine's own header says it must have one. Two of those are now explicit
    no-op arms and this is the owner, so the count is one mechanism and one
    table (bug-a-emitzeroframeslot-has-no-wasm32-arm).

    Asking the table rather than restating it is what closes the gap, not
    tidiness: the old predicate covered scalar AnsiStrings and dynamic arrays
    and NOTHING else, so a local RECORD with managed fields, a static array of
    string, a Variant, a COM interface local and a promotable int were all
    unzeroed on this target. Every one of those was unreachable only because
    the wide chain refused them upstream at compile time — the moment that
    refusal became a no-op arm, they became reachable and would have released
    stale shadow-stack bytes on first assignment. The gap and its guard were
    removed in the same change, which is exactly the shape that ships a
    use-after-free, so the table is the answer and not a hand-written list.

    Four bytes get the inline store; anything else goes to PXXMemZero. The
    split is width, not kind — a pointer-sized extent is one i32.store and
    calling a helper for it would cost a call per managed local. }
  for i := Procs[CurProc].ScopeBase to SymCount - 1 do
    if Syms[i].Kind = skLocal then
    begin
      nz := ManagedLocalZeroBytes(i);
      if nz = TARGET_PTR_SIZE then
      begin
        WasmSlotAddr(i);
        WasmI32Const(0);
        WasmMemOp($36, 'i32.store', 2, 0);
      end
      else if nz > 0 then
      begin
        if mz < 0 then
        begin
          mz := WasmWriteHelper('PXXMemZero');
          if mz < 0 then Exit;
        end;
        WasmSlotAddr(i);
        WasmI32Const(nz);
        WasmCall(WasmSlotForProc(mz), 'PXXMemZero');
      end;
    end;
end;

{ ===== the per-body entry point ===== }

procedure IREmitMachineCodeWasm32;
var
  i, sigIdx, nParams, retSym, psym, pvtI: Integer;
  pvt, resVt: Byte;
  rtk: TTypeKind;
  nRes, mvHelper, rrHelper: Integer;
  nm: AnsiString;
  resumed: Boolean;
begin
  WasmBeginModuleOnce;

  { Reset the bringup flags FIRST: the signature is derived below and can
    itself refuse a type, so anything that records a reason must do so after
    the reset, not before it. }
  WasmBodyBroken := False;
  WasmBrokenReason := '';
  WasmBodyReasons := '';
  WasmBodyReasonCnt := 0;

  if CurProc >= 0 then
  begin
    nm := Procs[CurProc].Name;
    WasmEncBodyName := nm;
    nParams := Procs[CurProc].ParamCount;
    if nParams > WASM_MAX_SIG_PARAMS - 2 then nParams := WASM_MAX_SIG_PARAMS - 2;
    nRes := 0;
    if Procs[CurProc].IsFunc then
    begin
      nRes := 1;
      { Must agree with WasmSigForProc or the body's declared result and its
        type index disagree, which validates as a type error at MODULE level —
        far from the body that caused it. }
      if ABIRetViaHiddenDestProc(CurProc) then resVt := WT_I32
      else if not WasmProcResult(CurProc, resVt) then resVt := WT_I32;
    end;
    retSym := Procs[CurProc].RetSymIdx;
    { The SAME slot and the SAME signature a caller would have reserved. If a
      call to this proc was emitted first, the slot already exists and this
      fills it in; the shape cannot differ, because both went through
      WasmSigForProc. }
    WasmCurSlot := WasmSlotForProc(CurProc);
  end
  else
  begin
    { A chunk of the program body — see WasmMainChunk. Named for what it is;
      the `main` a host calls is synthesised from these at write time. }
    if WasmMainChunkCount >= MAX_WASM_MAIN_CHUNKS then
      WasmFail('wasm: too many program-body chunks');
    nm := 'main$' + WasmIntStr(WasmMainChunkCount);
    nParams := 0;
    nRes := 0;
    retSym := -1;
    WasmCurSlot := WasmAddFunc(nm, WasmAddType([], []));
    WasmMainChunk[WasmMainChunkCount] := WasmCurSlot;
    Inc(WasmMainChunkCount);
  end;

  { Open the body session BEFORE naming params or adding locals: they now
    accumulate in the per-body buffers that WasmBodyBegin resets.

    A proc's body can arrive in SEVERAL CompileAST calls — the managed-`out`
    parameter clear is emitted as its own call before the declared body — so
    ask to RESUME first and only start fresh when there is nothing to resume.
    Sealing per call made the last write win and silently dropped the clear;
    see WasmBodyResume for why concatenating the chunks is correct. }
  resumed := WasmBodyResume(WasmCurSlot);
  if not resumed then WasmBodyBegin;
  WasmExcTopLocal := -1;
  for i := 0 to 3 do WasmCRLocal[i] := -1;
  WasmCurNRes := nRes;
  if nRes = 1 then WasmCurResVt := resVt;

  { On a resume the param names are already in the restored name buffer. Adding
    them again would not merely duplicate: an index is a POSITION in that
    buffer, so every local this chunk allocates would be numbered nParams too
    high and address the wrong slot. }
  if not resumed then
    for i := 0 to nParams - 1 do
      WasmAddParamName(Procs[CurProc].Params[i].Name);
  { The trailing hidden-destination parameter. It is named and counted here so
    that local indices line up: every local added below sits above it, and a
    body that forgot it would silently address the dest as its first local. }
  { The trailing variadic-area parameter, named and counted for the same reason
    the destination below is: an index is a POSITION in the name buffer, so a
    body that forgot it would number every local one too low and address the
    area as its first local. Registered BEFORE $retdest to match the order
    WasmSigForProcSelf reserves them in. }
  WasmVaAreaLocal := -1;
  if (CurProc >= 0) and ProcVariadic[CurProc] and (nParams < 32) then
  begin
    WasmVaAreaLocal := nParams;
    if not resumed then WasmAddParamName('$vaarea');
  end;
  WasmRetDestLocal := -1;
  if (CurProc >= 0) and Procs[CurProc].IsFunc
     and ABIRetViaHiddenDestProc(CurProc) and (nParams < 32) then
  begin
    WasmRetDestLocal := nParams;
    if WasmVaAreaLocal >= 0 then WasmRetDestLocal := nParams + 1;
    if not resumed then WasmAddParamName('$retdest');
  end;

  { A function chunk ends by PUSHING its result, and the chunks are now one
    body, so the previous chunk's push is still on the operand stack. Drop it:
    this chunk pushes its own at the end, and two values at `end` is a
    validation error, not a wrong answer. }
  if resumed and (nRes = 1) then WasmOp($1A, 'drop');

  WasmLocalFp := WasmAddLocal(WT_I32, 'fp');

  { Pass one: cut the body into basic blocks and map every label to one. It
    must precede the $pc local, because whether $pc exists at all depends on
    whether this body branches. }
  Inc(WasmBodySerial);
  WasmWalkBody(False);
  { RESERVE THE PROC CLEANUP FRAME, after the pre-pass and before anything reads
    the counts it just set. A slot AND a block, because the pre-pass counts only
    IR_EXC_ENTER nodes and this frame is not one: it is pushed by the body for
    itself, and its pad is a block the IR contains no label for.

    WasmExcHasHandler must go True as well -- it is what makes WasmEmitUnwind
    emit the frame-matching test at all, so without it the frame would be pushed
    and never consulted. Same predicate the frontend uses to decide the register
    backends' version (pasparser_proc.inc), asked here because this backend
    cannot use the parse-time hook: EmitProcCleanupFrameEnterForTarget writes
    machine bytes into Code[] and returns a patch position, and wasm32 writes no
    Code[] and patches nothing. }
  WasmCleanupSlot := -1;
  WasmCleanupBlk := -1;
  if ExceptionUsed and (CurProc >= 0)
     and ProcHasManagedLocalCleanup(CurProc, retSym) then
  begin
    WasmCleanupSlot := WasmExcSites;
    Inc(WasmExcSites);
    WasmExcHasHandler := True;
    WasmCleanupBlk := WasmBlockCount;
    Inc(WasmBlockCount);
  end;
  WasmLocalPc := -1;
  WasmLocalSelf := -1;
  WasmStrLocN := -1;
  WasmStrLocS := -1;
  WasmStrLocO := -1;
  WasmStrLocZ := -1;
  WasmSetInLoc := -1;
  WasmSetInLoc64 := -1;
  WasmVarLocA := -1;
  WasmVarLocS := -1;
  WasmVarLocP := -1;
  WasmSetLocL := -1;
  WasmSetLocR := -1;
  WasmSetLocD := -1;
  WasmSetLocV := -1;
  WasmSetLocE := -1;
  WasmStrDepth := 0;
  for i := 0 to WASM_STR_DEPTH - 1 do
    for pvtI := 0 to WASM_STR_SLOTS - 1 do WasmStrPool[i][pvtI] := -1;
  WasmVaDepth := 0;
  for i := 0 to WASM_VA_DEPTH - 1 do WasmVaPool[i] := -1;
  { A handler frame's pad is a BLOCK NUMBER, so a body that owns one needs the
    br_table to branch through even in the degenerate case where its own
    control flow would not have produced a second block. }
  WasmNeedDispatch := (WasmBlockCount > 1) or WasmHasTerminate
                      or WasmExcHasHandler;
  if WasmNeedDispatch then
    WasmLocalPc := WasmAddLocal(WT_I32, 'pc');

  { FrameSize is final by the time a body reaches codegen — locals are
    allocated during lowering (symtab.inc), not here — so unlike the register
    backends there is no prologue to backpatch. Round up to 16 to keep the
    shadow stack aligned for anything that later cares. }
  { The handler frames sit BELOW the Pascal slots. A slot's address is
    `$fp + WasmCurFrame + Offset` with Offset negative from the frame top, so
    growing WasmCurFrame moves the slots up and opens exactly this much room at
    $fp — which is where WasmExcFrameAddr puts frame 0. }
  WasmCurFrame := ((FrameSize + WasmExcSites * WASM_EXCF_SIZE + 15) div 16) * 16;

  { prologue: $fp := $sp - frame ; $sp := $fp }
  WasmGlobalGet(WasmGSp);
  WasmI32Const(WasmCurFrame);
  WasmOp($6B, 'i32.sub');
  WasmLocalSet(WasmLocalFp);
  WasmLocalGet(WasmLocalFp);
  WasmGlobalSet(WasmGSp);

  { home the parameters into their frame slots. wasm hands them over as locals;
    everything downstream addresses them as memory, which is what makes IR_LEA,
    var params and records work unchanged. }
  if not WasmBodyBroken then
    for i := 0 to nParams - 1 do
      if Procs[CurProc].Params[i].SymIdx >= 0 then
      begin
        WasmSlotAddr(Procs[CurProc].Params[i].SymIdx);
        WasmLocalGet(i);
        { The slot's OWN type, not the parameter's declared one: they agree
          today, and the day they stop agreeing is the day a store of the wrong
          width silently corrupts the slot next door. }
        psym := Procs[CurProc].Params[i].SymIdx;
        { The same oracle query WasmLValueAddr asks, on the same SYMBOL, so the
          store here and the load back there cannot disagree about what is in
          the slot — they did when one read the proc's declaration record and
          the other the symbol. }
        if ABIParamSlotHoldsValueAddr(psym) then
          { The incoming value is an ADDRESS, so four bytes go into the slot
            whatever the slot was sized for. WasmLValueAddr reads them back
            with the matching i32.load. }
          WasmTypeStore(tyPointer, WT_I32)
        else if WasmSlotType(psym, pvt) then
          WasmTypeStore(Syms[psym].TypeKind, pvt);
      end;

  { PUBLISH THE VARIADIC AREA INTO __va_overflow, which is what makes the
    shared 32-bit va_arg walk work here unchanged. On every other target the
    prologue fills this local from a register or a frame address; on wasm32 the
    value arrived as a parameter and this is the only place the parameter
    locals and the frame slots are both in scope.

    __va_save is deliberately left alone: the reg-save area is SIZE 0 on this
    target (va_start seeds regsize 0), so the walk never reads it, exactly as
    on i386-cdecl. Zeroing it would be writing to memory nothing reads. }
  if (not WasmBodyBroken) and (CurProc >= 0) and (WasmVaAreaLocal >= 0)
     and (ProcVaOverflowSym[CurProc] >= 0) then
  begin
    WasmSlotAddr(ProcVaOverflowSym[CurProc]);
    WasmLocalGet(WasmVaAreaLocal);
    WasmTypeStore(tyPointer, WT_I32);
  end;

  if not WasmBodyBroken then WasmEmitManagedLocals(False, retSym);

  { PUSH the proc cleanup frame -- AFTER the zero-init above, deliberately. Its
    pad releases every managed local, so a pad reachable before the slots are
    nil would release whatever the previous call left on the shadow stack. No
    code between the zero-init and here can raise, so the window is empty, but
    the ORDER is the reason it is empty and not luck. }
  if (WasmCleanupSlot >= 0) and not WasmBodyBroken then
    WasmEmitProcCleanupEnter;

  if WasmNeedDispatch then WasmOpenDispatch;
  WasmWalkBody(True);
  { THE PAD ITSELF, the last block in the dispatch, emitted after every real
    block's code and inside the one block WasmWalkBody left open for it.
    WasmEmitProcCleanupPad also has to stop the last REAL block falling into it:
    block k's code sits immediately after B(k)'s `end`, so the pad's code
    directly follows the last real block's and would otherwise run on normal
    completion, propagating an exception nothing raised. }
  if (WasmCleanupBlk >= 0) and not WasmBodyBroken then
    WasmEmitProcCleanupPad(retSym);
  if WasmNeedDispatch then WasmCloseDispatch;

  { POP it on the normal path, before the epilogue's release below -- otherwise
    the frame outlives the frame it points at and the caller's unwind matches a
    dead $fp. The pad pops it too, on its own path. }
  if (WasmCleanupSlot >= 0) and not WasmBodyBroken then
    WasmEmitExcPop;

  { Released BEFORE $sp is restored and before the result is loaded: the slots
    are addressed through $fp either way, but the result must be read after
    everything that could have freed a block, and it is the one slot this skips.
    The exception UNWIND path returns without passing here and therefore leaks —
    known, shared with xtensa, and filed as
    bug-a-managed-locals-leak-on-an-unwind-on-wasm32-and-xtensa. }
  if not WasmBodyBroken then WasmEmitManagedLocals(True, retSym);

  { The aggregate copy runs BEFORE $sp is restored, and the reason is worth
    stating because the obvious reading says it does not matter. Every slot
    here is addressed through $fp, so a restored $sp cannot move them — which
    is true of the scalar LOAD below and false of this, because this is a
    CALL. PXXMemMove's own prologue sets its frame at $sp, and once $sp has
    been raised past this frame that lands exactly on top of the Result local
    being copied out of. Measured: `function MakeP: TP` returned x=3 y=8, the
    y field holding the byte-count argument of the memmove that had just
    overwritten it. }
  if (nRes = 1) and (retSym >= 0) and (WasmRetDestLocal >= 0) then
  begin
    { A REUSED destination still holds the previous value's managed handles;
      release them before the raw copy orphans them -- the step every native
      epilogue takes (symtab's EmitProcEpilog) and this one did not. `r :=
      MkR(i)` in a loop, or a bare `MkR(i);` whose scratch temp is reused per
      trip, leaked one string per call on wasm32 only (live 398 of 400 trips;
      the other six targets 3). Interface members first, as everywhere.
      bug-a-wasm32-a-managed-record-result-orphans-the-destinations-old-value }
    if (Syms[retSym].TypeKind = tyRecord) and not Syms[retSym].IsArray and
       RecordHasManagedFields(SymTR[retSym].RecId) then
    begin
      if RecordHasComIntfFields(SymTR[retSym].RecId) then
      begin
        rrHelper := WasmWriteHelper('PXXRecordReleaseIntf');
        if rrHelper >= 0 then
        begin
          WasmLocalGet(WasmRetDestLocal);
          WasmRecDescAddr(SymTR[retSym].RecId);
          if not WasmBodyBroken then
            WasmCall(WasmSlotForProc(rrHelper), 'PXXRecordReleaseIntf');
        end;
      end;
      rrHelper := WasmWriteHelper('PXXRecordRelease');
      if rrHelper >= 0 then
      begin
        WasmLocalGet(WasmRetDestLocal);
        WasmRecDescAddr(SymTR[retSym].RecId);
        if not WasmBodyBroken then
          WasmCall(WasmSlotForProc(rrHelper), 'PXXRecordRelease');
      end;
    end;
    mvHelper := WasmWriteHelper('PXXMemMove');
    if mvHelper >= 0 then
    begin
      WasmLocalGet(WasmRetDestLocal);          { dest }
      WasmSlotAddr(retSym);                    { src — the Result local }
      WasmI32Const(AggRetCopySize(retSym));    { count }
      if not WasmBodyBroken then
        WasmCall(WasmSlotForProc(mvHelper), 'PXXMemMove');
    end;
  end;

  { epilogue: restore $sp, then leave the result on the operand stack }
  WasmLocalGet(WasmLocalFp);
  WasmI32Const(WasmCurFrame);
  WasmOp($6A, 'i32.add');
  WasmGlobalSet(WasmGSp);
  if (nRes = 1) and (retSym >= 0) and (WasmRetDestLocal >= 0) then
    { The copy already happened above, while the frame was still live. All that
      is left is the value, and for this convention the value IS the caller's
      destination — the same pointer that came in. }
    WasmLocalGet(WasmRetDestLocal)
  else if (nRes = 1) and (retSym >= 0) then
  begin
    rtk := Syms[retSym].TypeKind;
    WasmEmitLoadSym(retSym);
    if (not WasmBodyBroken) and WasmScalarType(rtk, pvt) then
      WasmCoerce(rtk, pvt, resVt, 'function result');
  end;

  if WasmBodyBroken then
  begin
    { discard whatever was emitted and leave a body that traps if reached.
      `unreachable` is polymorphic, so this validates for any signature. }
    WasmBodyDiscard;
    WasmBodyUnreachable;
    Inc(WasmBrokenCount);
    if (Copy(nm, 1, 5) = 'main$') or (CProgramMode and (nm = 'main')) then WasmEntryBroken := True;
    { The list is capped, but the cap ANNOUNCES itself below. A report that
      silently stops listing is worse than one that lists nothing: it reads as
      a complete answer to `grep <name>` and returns no match for a body that
      is in fact broken. Measured the hard way — three functions trapped at run
      time after a grep of this report said they were fine. }
    if Length(WasmBrokenNames) < 65536 then
      WasmBrokenNames := WasmBrokenNames + '    ' + nm + ' — '
                         + WasmBodyReasonList
    else
      Inc(WasmBrokenUnlisted);
  end
  else
    Inc(WasmLoweredCount);

  WasmBodyTerminate;
  WasmBodyEnd(WasmCurSlot);

  { Every routine is exported for now. A later phase narrows this to what the
    host profile actually needs; until then an exported function is how the
    test harness reaches a body at all.

    Pascal names are not unique and wasm export names must be: overloads, two
    classes' methods of the same name, and — the case that found this — the
    anonymous bodies the frontend emits for typed-const initialisers, all
    called `main`. A colliding name is suffixed with its slot, so the FIRST
    routine of a given name keeps the plain name a test can reach it by and
    the rest stay addressable rather than being dropped.

    ONCE PER PROC, NOT ONCE PER CHUNK. A resumed body is the same slot, already
    exported by its first chunk; exporting it again asked for the same name
    twice and hit the duplicate-export refusal, which is why TWO managed `out`
    parameters would not compile at all before the resume landed. That refusal
    was doing its job — it is the guard that catches a body lowered more than
    once — so the fix is not to relax it but to stop asking. }
  { The MODULE's own export names are reserved: the entry wrapper exports
    `main` and `_start` at write time, after every routine, and `memory`/`sp`
    are exported up front. A user routine of one of those names (a NilPy
    `def main()`, the most likely name in a Python program) took the plain
    `main` first, and the wrapper then failed with `duplicate export "main"`
    on wasm32 only. The routine is suffixed like any other collision.
    bug-a-a-nilpy-function-named-main-is-refused-on-wasm32-only }
  if resumed then
    { already exported by the first chunk of this body }
  else if WasmExportTaken(nm) or (nm = 'main') or (nm = '_start') or
          (nm = 'memory') or (nm = 'sp') then
    WasmAddExport(nm + '$' + WasmIntStr(WasmCurSlot), WEK_FUNC,
                  WasmCurSlot)
  else
    WasmAddExport(nm, WEK_FUNC, WasmCurSlot);
end;

{ Printed once, from the module writer, before the .wasm is saved. Unconditional
  by design: a module with trapping holes must never look like a complete one. }
procedure WasmReportCoverage;
begin
  { THE SLOT-REWRITE COUNTER. It began as a census — a proc whose body was
    written twice kept only the second, and nothing else in this pipeline said
    so: the module validated, the program ran, and one of the two bodies was
    simply not there. WasmBodyResume fixed that, so the census is answered and
    this is now an INVARIANT: it should read zero on every build, because a
    second seal of a slot is supposed to arrive as a resume.

    Kept rather than deleted, and the distinction matters. The mechanism that
    made this silent is still here — sealing a slot overwrites it, with no
    diagnostic — so a future path that reaches WasmBodyEnd on a live slot
    WITHOUT resuming loses code exactly as before. This is the only thing that
    would say so. check_outparam.sh asserts it reads zero.
    bug-a-wasm32-emits-a-separate-function-per-compileast-call-... }
  if WasmSlotRewrites > 0 then
  begin
    writeln('wasm32: ', WasmSlotRewrites, ' function slot(s) had a body written '
          + 'more than once; only the LAST write survives, the earlier code is '
          + 'silently absent.');
    writeln('        affected: ', WasmSlotRewriteNames);
  end;
  { TWO reports, because they are two different facts and only one of them is
    a defect. A body this backend could not lower is a hole in op coverage and
    the phase is not done. A DECLARATION-ONLY stub — an interface method with
    no implementation, named by the RTTI blob so a function index has to exist
    — is not a hole at all; it gets `unreachable` because calling it must trap,
    which is the correct code, not a placeholder for missing code.

    They used to share a line, and the cost was not cosmetic. Every program
    that links the interface RTTI carries three of these, so the headline said
    "op coverage is incomplete" on a module whose coverage was complete — and
    the phase-completion criterion for this backend is that the count reads N
    of N, which three permanent non-defects made unreachable by construction.
    A signal that can never go clean is a signal nobody reads.

    Both stay LISTED. The stub line is not a suppression: a function that traps
    at run time must be visible at compile time, and the day one of these is a
    real missing body rather than an interface declaration, it is on the page.
    What changed is which of the two claims "incomplete". }
  if (WasmBrokenCount = 0) and (WasmStubCount = 0) then Exit;
  if WasmBrokenCount > 0 then
  begin
    { TWO COUNTS, BECAUSE THEY ARE TWO QUESTIONS AND ONE OF THEM WAS BEING
      ANSWERED WITH THE OTHER'S NUMBER. `bodies lowered` is honest and was
      read as a measure of GAPS: a whole program's `main` is ONE body, so
      `128 of 129` can mean one program-sized hole. The gap count is the
      distinct refusal reasons behind those bodies.

      IT IS STILL A FLOOR, NOT A CENSUS, and saying so is the point -- a
      number that reads as complete is how three excluded tests were written
      up as `trap via SetLength` when two of them had never reached
      SetLength. WasmUnsupported latches and most of the walk guards on that
      latch, so a body's later gaps are only seen down paths that do not.
      Measured over 300 sources: 14 have a broken body, and 5 of those 14
      have a body whose second gap only this listing can show. }
    WriteLn('wasm32: ', WasmLoweredCount, ' of ',
            WasmLoweredCount + WasmBrokenCount,
            ' bodies lowered; ', WasmBrokenCount,
            ' emitted as `unreachable`; ', WasmGapCount,
            ' distinct gap(s) seen (a FLOOR -- a body stops at its first'
            + ' refusal, so later gaps in it stay hidden):');
    Write(WasmBrokenNames);
    if WasmBodyReasonsOver > 0 then
      WriteLn('    ... and ', WasmBodyReasonsOver,
              ' further reason(s) past the per-body cap');
    if WasmBrokenUnlisted > 0 then
      WriteLn('    ... and ', WasmBrokenUnlisted,
              ' more not listed (listing capped)');
  end
  else
    WriteLn('wasm32: ', WasmLoweredCount, ' of ', WasmLoweredCount,
            ' bodies lowered — op coverage is complete for this program.');
  if WasmStubCount > 0 then
  begin
    WriteLn('wasm32: ', WasmStubCount,
            ' declaration-only stub(s) trap if called (not a coverage gap):');
    Write(WasmStubNames);
  end;
end;

{ ===== the compiler's entry point =====

  Called from compiler.pas's writer arm. It lives here rather than beside the
  rest of the writer in wasmenc.inc so that wasmenc.inc keeps depending on
  nothing — see the note there. }
{ The memory map cannot be laid out when the module starts: BSSSize is not
  final until the last body has been lowered. So the two numbers that depend on
  it — the memory's minimum size and $sp's initial value — are written here,
  overwriting the placeholders WasmBeginModuleOnce installed. }
{ Copy Data[] into the module's one data segment, resolving the relocations
  the frontends recorded against it.

  Two of the three relocation tables are ours to resolve and the third is not:

    DataPtrFix   data->data pointers inside RTTI and layout blobs. An 8-byte
                 slot holding an absolute address; on a 32-bit target the ELF
                 writers put the address in the low dword and leave the high
                 dword zero, and so do we — the same shape, a different base.
    MethodFixups a code address in a VMT slot or an RTTI method entry. wasm has
                 no code addresses; these become TABLE INDICES. The same list
                 the ELF writers resolve to `entry + BodyAddr`, resolved to
                 something else — which is the whole reason this needed no
                 shared-file change: the frontends record a relocation, never
                 an address, because no address exists while Data[] is built.
    Fixups /     code->data and code->BSS references. These name a position in
    GlobFix      Code[], the register backends' instruction stream, which this
                 backend never writes to: it reaches a global through
                 WasmSlotAddr and emits the address inline. Inert here by
                 construction, not by omission.

  Data[] is patched IN PLACE and then copied. Patching a copy would leave the
  blob and the segment disagreeing about what was resolved, and this runs once,
  at write time, after the last emitter. }
procedure WasmFillData;
var i, pos, v: Integer;
begin
  WasmDataSegReset(WasmDataBase);
  if DataLen = 0 then Exit;
  for i := 0 to DataPtrFixCount - 1 do
  begin
    pos := DataPtrFix[i].DataPos;
    v := WasmDataBase + DataPtrFix[i].TargetOff;
    Data[pos]     := Byte(v and $FF);
    Data[pos + 1] := Byte((v shr 8) and $FF);
    Data[pos + 2] := Byte((v shr 16) and $FF);
    Data[pos + 3] := Byte((v shr 24) and $FF);
  end;
  { The slot is 8 bytes and the index goes in the low dword — where a 32-bit
    ELF target puts its address, and where an i32 load at slot*8 reads. The
    high dword is already zero and stays that way. }
  for i := 0 to MethodFixCount - 1 do
  begin
    pos := MethodFixups[i].DataPos;
    v := WasmTableIndex(MethodFixups[i].ProcIdx);
    Data[pos]     := Byte(v and $FF);
    Data[pos + 1] := Byte((v shr 8) and $FF);
    Data[pos + 2] := Byte((v shr 16) and $FF);
    Data[pos + 3] := Byte((v shr 24) and $FF);
  end;
  for i := 0 to DataLen - 1 do WasmDataSegByte(Data[i]);
end;

{ Resolve every Data[] cell whose value is an offset that did not exist while
  bodies were being emitted -- record and class descriptors, the two
  whole-module tables, TypeInfo headers, enum RTTI blobs, and NilPy signature
  records and defaults slots. HERE because this is the only window: UClsRTTIOff,
  RTTIRegistryOff, ResourceTableOff, TypeInfoReqOff, EnumTypeRTTIOff, ProcSigOff
  and PyDfltPendOff are all populated by EmitRTTI / EmitPySignatures /
  EmitTypeInfoHeaders / EmitResources -- after the whole codegen pass, so not
  while bodies are emitted -- and WasmFillData below is what turns a DataPtrFix
  into bytes. One point in the program satisfies both.

  NAMED FOR THE MECHANISM, not for its first customer: it was
  WasmResolveRecDescCells while descriptors were all it did, and the next
  customer would have been added under a name that says it is not there. Six
  families later, that is no longer a hypothetical.

  IT DECIDES NOTHING ITSELF. Which sentinel belongs to which family, and the
  order those tests must run in, live once in ResolveDataRefSentinel (emit.inc)
  and are shared with compiler.pas's fixup loop. The branches there compare
  `<=` against descending bases, so a family listed out of order swallows a
  more negative one silently -- a second copy would keep compiling and resolve
  a NilPy signature as a TypeInfo request. }
procedure WasmResolveLateDataCells;
var i, st, target, kind, recId: Integer; why: AnsiString;
begin
  for i := 0 to WasmLateDataCount - 1 do
  begin
    st := ResolveDataRefSentinel(WasmLateDataSent[i], target, kind, why);
    if st = DATAREF_RESOLVED then
      AddDataPtrFix(WasmLateDataCell[i], target)
    else if st = DATAREF_DROP then
      { The module has no RTTI registry or no resource table. compiler.pas drops
        the fixup outright and says why -- `a sentinel with no table is dropped
        (the intrinsic then returns nil/0)` -- and leaving the cell at zero IS
        that same answer here. NOT the loud arm below, deliberately: an absent
        table is a fact about a module that publishes no classes, while a nil
        record descriptor is a retain that will never happen. Same mechanism,
        opposite verdict on an empty cell, and reading one as the rule for both
        would break every wasm32 program with no classes. }
    else if kind = DRK_RECRTTI then
    begin
      { Named as the DEFECT rather than as one customer's symptom: two shapes
        reach this cell -- an ARC record copy and a metaclass value
        (WasmEmitClassRef) -- and the cause is the same for both, so a message
        naming either one is actively misleading for the other.
        compiler.pas says the same thing for the register targets. }
      recId := -WasmLateDataSent[i] - RECORD_RTTI_DATAREF_BASE + REC_UCLASS_BASE;
      WasmFail('wasm32: a class used as a metaclass or copied with ARC has no'
               + ' RTTI blob (record id ' + WasmIntStr(recId)
               + ') — the class publishes no members');
    end
    else
      { Every other family, in the decoder's own words -- TypeInfo of a type
        with no header, an enum with no RTTI. There is no wasm32-specific thing
        to add to those, and inventing one would be a second wording of a fact
        the register targets already state. }
      WasmFail('wasm32: ' + why);
  end;
end;

procedure WasmFinishMemory;
var top: Integer;
begin
  if WasmGSp < 0 then Exit;
  WasmResolveLateDataCells;
  WasmDataBase := ((WASM_BSS_BASE + BSSSize + 15) div 16) * 16;
  WasmGlobInit[WasmGData] := WasmDataBase;
  WasmFillData;
  { $sp starts at the TOP OF THE STACK REGION, which is the base of BSS — the
    stack is below the globals now, not above the data. See the memory map. }
  WasmGlobInit[WasmGSp] := WASM_BSS_BASE;
  top := ((WasmDataBase + DataLen + 15) div 16) * 16;
  WasmSetMemory((top + WASM_PAGE - 1) div WASM_PAGE, -1);
end;

{ Is this slot's function in the table — i.e. was it reserved because someone
  took its ADDRESS rather than because someone called it? }
function WasmSlotInTable(slot: Integer): Boolean;
var i: Integer;
begin
  WasmSlotInTable := False;
  { WasmTabElem holds SLOTS — the wasm index space is not closed until the
    module is written, so a slot is the only thing comparable here. }
  for i := 0 to WasmTabCount - 1 do
    if WasmTabElem[i] = slot then
    begin
      WasmSlotInTable := True;
      Exit;
    end;
end;

{ A slot reserved by a call or a table entry whose body never arrived. A
  declared wasm function with no body is not a module at all, so it gets the
  same `unreachable` the broken-body path uses — and the same report line,
  because a call that traps at run time must not be invisible at compile time.

  The two reasons are worth telling apart in the message. A CALLED body that
  never arrived is a gap: a forward declaration resolved elsewhere, or
  something the frontend elided. An ADDRESS-TAKEN one usually is not — an
  interface's method declarations have no bodies by construction, and the RTTI
  blob names them, so `IInterface._Release` appears here on every program that
  links the interface RTTI and nothing is wrong. Reporting both with the word
  "called" made a normal module look like it had three holes in it. }
procedure WasmFillEmptyBodies;
var i: Integer; why: AnsiString;
begin
  for i := 0 to WasmFuncCount - 1 do
    if WasmFuncCodeLen[i] = 0 then
    begin
      WasmBodyBegin;
      WasmBodyUnreachable;
      WasmBodyTerminate;
      WasmBodyEnd(i);
      { WHICH counter is the whole distinction. An ADDRESS-TAKEN body that never
        arrived is normal — an interface's method declarations have no bodies
        by construction and the RTTI blob names them. A CALLED one is a gap:
        a forward declaration resolved elsewhere, or something the frontend
        elided, and a call to it traps. }
      if WasmSlotInTable(i) then
      begin
        Inc(WasmStubCount);
        why := 'address taken, but no body was emitted — normal for a method '
             + 'DECLARED without an implementation, such as an interface''s';
        if Length(WasmStubNames) < 65536 then
          WasmStubNames := WasmStubNames + '    ' + WasmFuncName[i]
                           + ' — ' + why + Chr(10);
      end
      else
      begin
        Inc(WasmBrokenCount);
        why := 'declared and called, but no body was emitted';
        if Length(WasmBrokenNames) < 65536 then
          WasmBrokenNames := WasmBrokenNames + '    ' + WasmFuncName[i]
                             + ' — ' + why + Chr(10)
        else
          Inc(WasmBrokenUnlisted);
      end;
    end;
end;

{ `main`: the chunks above, called in the order the frontend emitted them.

  Emitted here rather than at the first chunk because the count is not known
  until the last body has been seen — a typed const declared late adds a chunk
  late. A program with no top-level code at all (a unit, or a slice built with
  -dWASM_NOMAIN and no const initialisers) gets no `main`, which is honest:
  there is nothing to run. }
{ ---- the C program's entry ------------------------------------------------

  Every register target emits its C entry as machine code inside ParseCProgram:
  save sp, run initialisers, call main(argc, argv), run finalizers, exit. wasm
  has no machine code and no ELF entry point, so the C driver records what it
  wants and this synthesises the equivalent function once every body exists.

  IT MUST BE A WRAPPER, AND THAT IS NOT A STYLE CHOICE. A WASI command module
  is started through `_start`, whose type is [] -> [], while C's `main` is
  (i32,i32) -> i32. Exporting `main` a second time under the name `_start`
  therefore does not typecheck and the host refuses the module. The Pascal side
  carries the same wrapper for the same reason (WasmEmitMainWrapper, below).

  WITHOUT THIS THE FAILURE IS SILENT, which is why the ticket's own first
  acceptance criterion could not detect it. A module that exports no `_start`
  is NOT rejected: wasmtime instantiates it, runs nothing and exits 0 -- and
  `int main(void){return 0;}` succeeding also exits 0. The two are
  indistinguishable by exit code, so the test for this returns 42.
  bug-c-no-c-program-entry-stub-for-wasm32-so-no-c-program-can-target-it

  ARITY IS READ FROM `main`, NOT ASSUMED TO BE TWO. `int main(void)` is legal C
  and is this ticket's own repro; on a register target the entry stub loads
  argc/argv into argument registers unconditionally and a `main(void)` simply
  ignores them, which costs nothing. wasm TYPE-CHECKS the call, so passing two
  arguments to a [] -> [i32] function is a module that fails validation rather
  than one that wastes two loads. The same reasoning covers the result: a
  `void main` yields nothing to exit with, so the wrapper supplies 0.

  A `main` with no parameters also skips the argv fetch entirely, which is not
  only an optimisation: WasmEmitArgvFetch allocates through PXXAlloc, and not
  reaching for it leaves a freestanding C program free of that dependency. }
function WasmEmitCEntry: Boolean;
var slot, retL, argcL, vecL, np: Integer;
    fetched: Boolean;
begin
  WasmEmitCEntry := False;
  if WasmCEntryMain < 0 then
  begin
    { Not a C program. The only honest non-result: say True so the caller can
      distinguish "nothing to do" from "tried and failed". }
    WasmEmitCEntry := True;
    Exit;
  end;

  np := Procs[WasmCEntryMain].ParamCount;
  if np > 2 then
  begin
    WasmUnsupported('main declares ' + WasmIntStr(np) + ' parameters; the C '
      + 'entry passes at most argc and argv');
    Exit;
  end;

  slot := WasmAddFunc('_start', WasmAddType([], []));
  WasmBodyBegin;
  retL := WasmAddLocal(WT_I32, 'mainret');
  argcL := -1; vecL := -1;
  fetched := False;

  if np >= 1 then
  begin
    if not WasmEmitArgvFetch(argcL, vecL) then Exit;
    fetched := True;
  end;

  { environ BEFORE main, and unconditionally on the request rather than on
    main's arity: a program that reads `environ` or calls getenv need not take
    argc/argv at all, and `int main(void)` reading getenv("PATH") is the
    ordinary shape. The C frontend runs pending global initialisers at the top
    of `main` itself, so "before the call" is also before anything a C program
    can observe. }
  if WasmCEntryEnvp >= 0 then
    if not WasmEmitEnvironFetch(WasmCEntryEnvp) then Exit;

  { argc is WASI's raw count, which INCLUDES argv[0] -- and that is exactly
    what C wants. Pascal's ParamCount subtracts one; C's argc does not, so the
    adjustment WasmEmitArgCount makes is the Pascal-side one and must not be
    copied here. }
  if np >= 1 then WasmLocalGet(argcL);
  if np >= 2 then WasmLocalGet(vecL);
  WasmCall(WasmSlotForProc(WasmCEntryMain), 'main');

  if Procs[WasmCEntryMain].IsFunc then
    WasmLocalSet(retL)
  else
  begin
    WasmI32Const(0);
    WasmLocalSet(retL);
  end;

  if fetched then
    if not WasmEmitArgvRelease(vecL) then Exit;

  { Finalizers before exit, so a plain `return` from main is not a silent skip.
    Same reason as every machine-code arm: the stub is the ONLY exit path C
    code normally takes, so without this atexit handlers would fire for exit()
    and be dropped for `return` -- the worse of the two failure modes.
    feature-c-entry-stub-must-run-finalizers }
  if WasmCEntryFini >= 0 then
    WasmCall(WasmSlotForProc(WasmCEntryFini), '__pxx_run_finalizers');

  WasmLocalGet(retL);
  WasmCallImport(WasmHostImport('wasi_snapshot_preview1', 'proc_exit',
                                [WT_I32], []), 'proc_exit');
  { proc_exit does not return, and wasm requires the body to be well-typed to
    its end regardless. }
  WasmBodyUnreachable;
  WasmBodyTerminate;
  WasmBodyEnd(slot);
  WasmAddExport('_start', WEK_FUNC, slot);
  WasmEmitCEntry := True;
end;

procedure WasmEmitMainWrapper;
var i, j, slot, si, iov, fdw: Integer;
begin
  if WasmMainChunkCount = 0 then Exit;
  slot := WasmAddFunc('main', WasmAddType([], []));
  WasmBodyBegin;
  iov := -1;
  si := -1;
  fdw := -1;
  if ExceptionUsed then
  begin
    { The message is interned as an ordinary literal, so it lands in Data[]
      like every other one and needs no special segment. }
    si := InternStr('Unhandled exception' + Chr(10));
    iov := WasmAddLocal(WT_I32, 'iov');
    fdw := WasmHostImport('wasi_snapshot_preview1', 'fd_write',
                          [WT_I32, WT_I32, WT_I32, WT_I32], [WT_I32]);
  end;
  for i := 0 to WasmMainChunkCount do
  begin
    if WasmUnitInitSet and (i = WasmUnitInitAt) then
      for j := 0 to InitProcCount - 1 do
        WasmCall(WasmSlotForProc(InitProcs[j]), Procs[InitProcs[j]].Name);
    if i = WasmMainChunkCount then
    begin
      { normal fall-off: unit finalization, reverse order, via the runner
        (it guards itself against a second run) }
      if WasmFiniRunnerSet then
        WasmCall(WasmSlotForProc(WasmFiniRunner), Procs[WasmFiniRunner].Name);
      break;
    end;
    WasmCall(WasmMainChunk[i],
             'main$' + WasmIntStr(i));
    { AN UNHANDLED EXCEPTION MUST NOT LOOK LIKE SUCCESS. Every body propagates
      by returning with the flag set, so if it is still set here nothing caught
      it and this is the end of the line: say so on stderr and exit 217, the
      same code every other target uses (EXITCODE_UNHANDLED_EXCEPTION).

      Checked after EACH chunk rather than once at the end, because the chunks
      are the program's top-level statements in order and a raise in one must
      not let the next one run.

      Written through fd_write directly rather than through the RTL's console
      family: those write to fd 1 and this belongs on fd 2, and reaching for
      them here would make the wrapper depend on which RTL routines a given
      program happens to have pulled in.

      NOT the full x86-64 line. That one reads the object's class name and its
      `msg` field out of RTTI — `Unhandled exception: EFoo: bad thing` — and
      every field read there is range-guarded because raising a non-Exception
      must degrade rather than fault. Worth having, and it is a separate piece
      of work; a bare line with the right exit code is the honest version of
      it, where silence is not. }
    if ExceptionUsed then
    begin
      WasmGlobalGet(WasmExcPendGlobal);
      WasmIf(WT_VOID);
        { Scratch below $sp: this wrapper has no frame of its own, so the 16
          bytes under the stack pointer are nobody's. iov is 8 bytes at
          $sp-16, the nwritten word 4 bytes at $sp-8. }
        WasmGlobalGet(WasmGSp);
        WasmI32Const(16);
        WasmOp($6B, 'i32.sub');
        WasmLocalSet(iov);
        WasmLocalGet(iov);
        WasmDataAddr(Strs[si].Offset + 8);   { +8 skips the length prefix }
        WasmMemOp($36, 'i32.store', 2, 0);
        WasmLocalGet(iov);
        WasmI32Const(Strs[si].Len);
        WasmMemOp($36, 'i32.store', 2, 4);
        WasmI32Const(2);                     { fd 2 }
        WasmLocalGet(iov);
        WasmI32Const(1);                     { one iovec }
        WasmLocalGet(iov);
        WasmI32Const(8);
        WasmOp($6A, 'i32.add');              { where fd_write reports nwritten }
        WasmCallImport(fdw, 'fd_write');
        WasmOp($1A, 'drop');
        { Halt(217): the finalizations run, as after any other end }
        j := FindProc('PXXUnhandledExit');
        if j >= 0 then
        begin
          WasmI32Const(0);
          WasmGlobalSet(WasmExcPendGlobal);
          WasmCall(WasmSlotForProc(j), Procs[j].Name);
        end;
        WasmI32Const(EXITCODE_UNHANDLED_EXCEPTION);
        WasmCallImport(WasmHostImport('wasi_snapshot_preview1', 'proc_exit',
                                      [WT_I32], []), 'proc_exit');
        WasmBodyUnreachable;
      WasmEnd;
    end;
  end;
  WasmBodyTerminate;
  WasmBodyEnd(slot);
  WasmAddExport('main', WEK_FUNC, slot);
  { AND `_start`, which is what a WASI COMMAND module is required to export.
    `main` is our own convention and is what the JS test harness calls; every
    real WASI host — wasmtime, wasmer, node's WASI — looks for `_start` and
    refuses to run a module without it. Two exports of one function costs a
    name and makes the same module runnable by both, which is the difference
    between a module a harness can drive and a module a host can run. }
  WasmAddExport('_start', WEK_FUNC, slot);
end;

{ --dce for wasm32. Defined in dce.inc, beside every other root rule, and
  forward-declared here because writeWasm is the only correct place to CALL it
  and this file is included before that one.

  It runs at module-write time and not from DceRun, and that is forced rather
  than chosen: writeWasm below adds functions AFTER DceRun has been and gone.
  WasmEmitMainWrapper and WasmEmitCEntry each add one, and WasmFinishMemory
  hands out table indices -- which RESERVES A SLOT for any proc whose address
  is taken but whose body this backend was never asked to emit, and puts it in
  the element segment, i.e. adds a ROOT. A liveness set computed before those
  would be missing both slots and roots, and the slot numbering it produced
  would be indexed past its own end. Run here, everything is final; this is the
  same reason the index space itself does not close until write time. }
procedure WasmDceRun; forward;

procedure writeWasm(const outPath: AnsiString);
begin
  { ORDER MATTERS, and it is the reverse of the obvious one. WasmFinishMemory
    resolves the VMT relocations, and resolving one hands out a table index,
    and handing one out RESERVES A FUNCTION SLOT for a proc whose address is
    taken but which this backend may never have been asked to emit. So it must
    run BEFORE the empty-body pass, or those slots reach the code section as a
    zero-length body — `function body must end with END opcode`, at a byte
    offset, naming nothing. }
  WasmEmitMainWrapper;
  { The C entry, for the same reason and in the same window as the Pascal one:
    both ADD A FUNCTION, so both must run before WasmFinishMemory hands out
    table indices and before the empty-body pass. A C program leaves
    WasmMainChunkCount at 0, so WasmEmitMainWrapper above emits nothing for it
    and the two never both fire. }
  if not WasmEmitCEntry then
    WasmFail('wasm32: the C program entry could not be synthesised');
  WasmFinishMemory;
  WasmFillEmptyBodies;
  { AFTER the two passes above, for the reason in WasmDceRun's forward
    declaration: both add functions, and WasmFinishMemory adds roots. }
  WasmDceRun;
  WasmReportCoverage;
  { A module whose entry is `unreachable` traps on its first instruction: not a
    program. A gap in a routine the program may never reach stays a report.
    bug-a-a-wasm32-program-whose-entry-lowers-to-unreachable-builds-green-and-traps-on-the-first-instruction }
  if WasmEntryBroken and not WasmAllowGaps then
    WasmFail('wasm32: the program''s entry uses something this target cannot do yet (listed above), '
          + 'so the module would trap at once; --wasm-allow-gaps writes it anyway');
  if WasmFuncCount = 0 then
    WasmFail('wasm32: nothing to write — no code was generated for this module '
          + '(the module writer is present and tested via '
          + 'test/wasm/check_phase1.sh)');
  { An output path ending in .wat gets the TEXT module. asmtext_wasm.inc has
    been able to write it since Phase 1 and nothing in the compiler could ask
    for it — the oracle existed and was unreachable from the command line,
    which is precisely the state you discover while staring at
    `unable to read i32 leb128` with no way to see what you emitted. No flag:
    the extension already says which form is wanted, and a flag would be a
    second way to say the same thing. }
  if (Length(outPath) >= 4)
     and (Copy(outPath, Length(outPath) - 3, 4) = '.wat') then
    WasmWriteText(outPath)
  else
    WasmSaveModule(outPath);
end;
