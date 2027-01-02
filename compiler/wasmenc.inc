{ SPDX-License-Identifier: MPL-2.0 }
{ wasmenc.inc — WebAssembly module model + binary (.wasm) writer.

  Peer of x64enc.inc / rv32enc.inc: this is where wasm BYTES are produced. We
  emit the binary ourselves and never shell out to wat2wasm — the
  self-contained-toolchain property is paid for everywhere else in this project
  and is not being spent here (devdocs/dev/wasm/CHARTER.md).

  The module MODEL declared here is shared with asmtext_wasm.inc, which renders
  the same arrays as WAT text. That sharing is deliberate: the binary and the
  text describe one structure by construction, so `wasm2wat` round-tripping to
  the same module is a property of the design rather than a coincidence two
  emitters have to keep agreeing on.

  Size fields. EVERY size — each section, and each function body inside the code
  section — is written as a 5-byte PADDED LEB128 placeholder and patched in
  place once the length is known. Non-minimal LEB128 within the u32 width limit
  is legal, and that was verified accepted by wasm-validate 1.0.36 and V8 before
  this file was written rather than assumed.

  The alternative is canonical sizes, which needs either a scratch buffer per
  nesting level or a memmove to close the gap after the fact — and doing that
  per function body would make emitting the code section quadratic. Padding buys
  a single output buffer and no shifting, for exactly 4 bytes per size field.
  Measured on the Phase 1 self-test: 219 bytes against wat2wasm's canonical 183,
  a difference of 36 = 4 x (7 sections + 2 function bodies). On a tiny module
  that reads as 20%; it is a FIXED cost per section and per function, so on
  anything real it is noise. Revisit only with a measurement on a big module,
  not on the look of that 20%.

  Index spaces. Imported functions occupy the LOW function indices; a defined
  function's index is WasmImpFuncCount + its slot here. Everything that names a
  function by index (exports, calls, the element section) goes through
  WasmFuncIndex so that offset is applied in exactly one place. }

const
  { value types (the negative-s7 encodings, written as their byte values) }
  WT_I32     = $7F;
  WT_I64     = $7E;
  WT_F32     = $7D;
  WT_F64     = $7C;
  WT_FUNCREF = $70;
  WT_VOID    = $40;   { the empty block type }

  { external kinds, for imports and exports }
  WEK_FUNC   = 0;
  WEK_TABLE  = 1;
  WEK_MEM    = 2;
  WEK_GLOBAL = 3;

  { section ids }
  WSEC_CUSTOM = 0;  WSEC_TYPE   = 1;  WSEC_IMPORT = 2;  WSEC_FUNC   = 3;
  WSEC_TABLE  = 4;  WSEC_MEM    = 5;  WSEC_GLOBAL = 6;  WSEC_EXPORT = 7;
  WSEC_START  = 8;  WSEC_ELEM   = 9;  WSEC_CODE   = 10; WSEC_DATA   = 11;

  { a handful of opcodes the writer itself needs (init exprs, bodies) }
  WOP_END       = $0B;
  WOP_I32_CONST = $41;
  WOP_I64_CONST = $42;
  WOP_F32_CONST = $43;
  WOP_F64_CONST = $44;

  { Sizing. These are fixed arrays in BSS, and they are carried by EVERY pxx
    invocation on every target, so they are not free just because no other
    target touches them. The first draft cost 66MB against the compiler's own
    76MB; this is ~20MB. BSS is zero-fill-on-demand, so pages no target touches
    never become resident and the real cost to a non-wasm build is address
    space rather than memory — but the reported figure is real and doubling it
    for a feature nobody else uses was not defensible.
    Phase 7 (the compiler itself under wasm) is the case that will actually
    strain these; re-measure there rather than guessing upward now. }
  MAX_WASM_BYTES     = 8 * 1024 * 1024;   { module output }
  MAX_WASM_BODY      = 1024 * 1024;       { one function body, scratch }
  MAX_WASM_TYPES     = 4096;
  MAX_WASM_TYPESIG   = 65536;   { flattened param/result pool }
  MAX_WASM_FUNCS     = 16384;
  MAX_WASM_LOCALS    = 131072;  { flattened local-type pool }
  MAX_WASM_VARNAMES  = 65536;   { flattened param+local NAME pool }
  { Params plus locals in ONE body. Deliberately a literal and not
    MAX_PROC_PARAMS + n: this file is included ALONE by
    test/wasm/wasmenc_selftest.pas and may not reference defs.inc, which is
    the property CHARTER.md records as load-bearing. Writing
    `MAX_PROC_PARAMS + 255` here compiled fine inside the compiler and broke
    the selftest with `not a constant` — the same prohibition, violated the
    same way, within an hour of writing it down. 32 is MAX_PROC_PARAMS today;
    the rest is headroom for the backend's own locals.

    RAISED 288 -> 1024 on 2026-09-19, and the number is DERIVED rather than
    round. 288 was the wall a hosted C program hit: crtl's stdio.c has one
    body that does not fit, and it was bisected rather than guessed —
    `#include <stdio.h>` + printf refuses at 296 and builds at 304, so the
    old ceiling was short by AT MOST SIXTEEN. That is worth saying plainly,
    because "raise it to 2048" was the shape of the first two probes and the
    real miss was a rounding error.

    1024 is ~3.4x the measured high-water and not more, because this number
    is not free in the way its byte cost suggests. The bytes are trivial
    (WFLoc 1 + WFVar 8 = 9 per entry, so 288 -> 1024 is 6,624 more bytes of
    compiler BSS against 86.9MB). The cost that scales is WasmAddLocal's
    dedupe, which is a LINEAR SCAN of WFVar per local added — O(n^2) string
    comparisons in one body — so a ceiling in the tens of thousands would
    make a pathological body slow rather than refusing it. If a real program
    ever needs more than a thousand params+locals in one function, replace
    the scan before replacing the number.

    AND IT DID NOT LAND ALONE, deliberately. Raising this bound is what lets
    a hosted C module be BUILT, and a module that builds then fails to
    instantiate on an unresolved import is a worse report than a compile-time
    refusal — later, and invisible to every guard that reads a build's
    diagnostic. The __pxx_fegetround body (lib/crtl/src/fenv.c) landed in the
    same commit for that reason.
    bug-c-hosted-c-on-wasm32-needs-environ-and-va-arg-so-stdio-programs-still-refuse }
  MAX_WASM_BODY_VARS = 1024;
  MAX_WASM_CODE      = 8 * 1024 * 1024;   { flattened body-instruction pool }
  MAX_WASM_IMPORTS   = 1024;
  MAX_WASM_BODY_CALL = 65536;             { `call`s in one body }
  MAX_WASM_CALLREL   = 262144;            { `call` operands awaiting relocation }
  MAX_WASM_EXPORTS   = 4096;
  MAX_WASM_GLOBALS   = 1024;

var
  { ---- output buffer ---- }
  WB      : array[0..MAX_WASM_BYTES-1] of Byte;
  WBLen   : Integer;
  WFB     : array[0..MAX_WASM_BODY-1] of Byte;   { function-body scratch }
  WFBLen  : Integer;
  { Text companion to WFB. Every instruction emitter below appends to BOTH, at
    one call site — the generalization of x64enc.inc's EncToAsmBuffer switch.
    That is what makes the .wat and the .wasm descriptions of one body rather
    than two emitters that have to be kept agreeing. asmtext_wasm.inc renders
    the module structure around these strings and never decodes an opcode. }
  { The text was `WFText: AnsiString` appended to with `WFText := WFText + ...`
    once per emitted instruction. That is O(n^2): each append allocates a fresh
    string of the whole accumulated length and copies it, so a body of n
    instructions costs sum(i) bytes. It reset per function, so the peak was set
    by the LARGEST single body — which is why 3200 tiny bodies measured flat at
    302 MB while 300 statements in ONE body reached 7180 MB, and why
    compiler.pas (whose emitters are thousands of statements each) took tens of
    GB and SIGSEGVed under an 8 GB cap. The native backends are 30 MB flat on
    the same input; the whole gap was this line.

    Now the same grow-by-doubling pool `WasmDataSeg` already uses below, with
    the AnsiString materialised once per body in WasmBodyEnd. Capacity is
    deliberately NOT released on reset: bodies are emitted back to back, so the
    high-water mark is reached once and reused. }
  WFT     : array of Byte;
  WFTLen  : Integer;
  WFTCap  : Integer;
  WFIndent: Integer;

  { ---- type section: function signatures ---- }
  WasmTypeCount  : Integer;
  WasmTypeParOfs : array[0..MAX_WASM_TYPES-1] of Integer;
  WasmTypeNPar   : array[0..MAX_WASM_TYPES-1] of Integer;
  WasmTypeResOfs : array[0..MAX_WASM_TYPES-1] of Integer;
  WasmTypeNRes   : array[0..MAX_WASM_TYPES-1] of Integer;
  WasmSigPool    : array[0..MAX_WASM_TYPESIG-1] of Byte;
  WasmSigLen     : Integer;

  { ---- imports (functions only in v1; the low function index space) ---- }
  WasmImpCount   : Integer;
  WasmImpModule  : array[0..MAX_WASM_IMPORTS-1] of AnsiString;
  WasmImpName    : array[0..MAX_WASM_IMPORTS-1] of AnsiString;
  WasmImpKind    : array[0..MAX_WASM_IMPORTS-1] of Integer;
  WasmImpType    : array[0..MAX_WASM_IMPORTS-1] of Integer;  { type idx for WEK_FUNC }
  WasmImpFuncCount : Integer;   { how many of the above are WEK_FUNC }

  { ---- defined functions ---- }
  { A slot whose body is written more than once -- see WasmBodyEnd. Counted so
    the size of the problem is a measurement rather than an impression. }
  WasmSlotRewrites    : Integer = 0;
  WasmSlotRewriteNames: AnsiString = '';
  WasmFuncCount  : Integer;
  WasmFuncType   : array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmFuncName   : array[0..MAX_WASM_FUNCS-1] of AnsiString;
  WasmFuncLocOfs : array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmFuncNLoc   : array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmLocalPool  : array[0..MAX_WASM_LOCALS-1] of Byte;
  WasmLocalLen   : Integer;
  { Names for a function's locals INDEX SPACE — params first, then declared
    locals, exactly as wasm numbers them. The instruction emitters look names up
    here rather than taking one as an argument, so a `local.get $fp` in the text
    cannot name something the (local ...) declaration did not. }
  WasmFuncVarOfs : array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmFuncNVar   : array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmVarNames   : array[0..MAX_WASM_VARNAMES-1] of AnsiString;
  WasmVarNameLen : Integer;
  { Scratch for WasmCompactPools: the live ranges are gathered here and copied
    back, because a resumed body leaves its old range behind in both pools. }
  WasmVarNamesTmp: array[0..MAX_WASM_VARNAMES-1] of AnsiString;
  WasmLocalTmp   : array[0..MAX_WASM_LOCALS-1] of Byte;
  { Per-BODY buffers for locals and param/local names, flushed into the pools
    above by WasmBodyEnd — exactly as WFB is flushed into WasmCodePool.

    They used to append straight to the pools, which forced every function to
    be COMPLETED in declaration order and enforced it with
    `locals must be added to the function most recently declared`. That held
    until direct calls arrived: a call reserves the callee's slot on first
    mention, so the callee's body is emitted long after some other function was
    declared. The code pool already had the right shape and the locals pool was
    the odd one out; this makes them the same shape. }
  WFLoc          : array[0..MAX_WASM_BODY_VARS-1] of Byte;
  WFLocLen       : Integer;
  WFVar          : array[0..MAX_WASM_BODY_VARS-1] of AnsiString;
  WFVarLen       : Integer;
  WasmFuncCodeOfs: array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmFuncCodeLen: array[0..MAX_WASM_FUNCS-1] of Integer;
  WasmFuncText   : array[0..MAX_WASM_FUNCS-1] of AnsiString;
  WasmCodePool   : array[0..MAX_WASM_CODE-1] of Byte;
  WasmCodeLen    : Integer;

  { ---- call relocations ----

    A `call` operand is the callee's wasm function index, and for a DEFINED
    function that index is WasmImpFuncCount + slot. WasmImpFuncCount is NOT
    final while bodies are being emitted: an import is registered the first
    time a call to that external routine is lowered, which is whenever the
    frontend happens to reach it. Every call emitted before that point would
    then be off by one — silently, and in the direction that matters, because
    a wasm module whose call operands all shifted by one still VALIDATES.
    Every callee has some signature, and enough of them match that the module
    loads and calls the wrong function.

    So a defined-function call operand is never written at emission time. It
    goes out as a fixed-width 5-byte LEB placeholder plus a relocation, and
    WasmPatchCalls fills every one of them in once the index space is closed.
    Fixed width means the patch is in place and nothing moves.

    Note WasmCall no longer ACCEPTS a function index — only a slot. That is
    the point: the wrong form is not merely avoided here, it is unspellable.
    An IMPORT's index needs no relocation (imports are numbered from zero in
    registration order and never renumbered), and WasmCallImport is the one
    place a raw index is still legal. }
  WFCallPos      : array[0..MAX_WASM_BODY_CALL-1] of Integer;  { WFB offsets }
  WFCallSlot     : array[0..MAX_WASM_BODY_CALL-1] of Integer;
  WFCallLen      : Integer;
  WasmCallRelPos : array[0..MAX_WASM_CALLREL-1] of Integer;    { pool offsets }
  WasmCallRelSlot: array[0..MAX_WASM_CALLREL-1] of Integer;
  { The slot whose BODY contains this call site. Parallel to the two above BY
    INDEX, and the two loops that touch that trio must all touch three arrays.

    Recorded here rather than derived later on purpose. --dce needs a call
    GRAPH, and on every ELF target dce.inc recovers the caller by binary-search
    over byte ranges (DceOwnerOf) because a relocation there knows only its
    address. A wasm body is flushed as a unit and its slot is in hand at that
    moment, so the owner is free by construction and exact -- there is no
    "unowned code" node on wasm, and so none of the approximation that node
    forces on the native graph. }
  WasmCallRelOwner: array[0..MAX_WASM_CALLREL-1] of Integer;
  WasmCallRelLen : Integer;

  { ---- --dce: the surviving slot numbering ----

    WasmDceActive is False for every build that does not pass --dce, and then
    WasmSlotNew is never read and the module is emitted exactly as before.

    WasmSlotNew[slot] is the slot's position among the SURVIVORS, or -1 if it
    was dropped. It is the only thing dead-code elimination leaves behind on
    this target: there is no hole to close, no offset to slide and no branch
    field to re-encode, because nothing in a wasm module encodes a byte
    distance to another function. dce.inc's entire second half -- removable
    ranges, DceNewOff, the eight compaction loops, DceCodeAlign,
    ApplyCallFixups, PatchCodeRefSlot -- has no analogue here and is not run. }
  WasmDceActive  : Boolean = False;
  WasmSlotNew    : array[0..MAX_WASM_FUNCS-1] of Integer;

  { ---- the function table ----

    One table of funcref, and one active element segment filling it from index
    1. Index 0 is left UNINITIALISED on purpose: an MVP table element that no
    segment writes is null, and `call_indirect` through a null element traps.
    That is exactly what a call through a nil procedural variable should do,
    and it costs nothing — no reserved dummy function, no explicit compare at
    every indirect call site. }
  WasmTabElem    : array[0..MAX_WASM_FUNCS-1] of Integer;  { table[i+1] = this func index }
  WasmTabCount   : Integer;

  { ---- the data segment ----

    One active segment at WasmDataSegBase. The bytes are a COPY, made at write
    time, of whatever the caller hands over a byte at a time -- deliberately
    not a reference into the caller's blob, because this file depends on
    nothing (CHARTER) and a `Data[]` from defs.inc would be exactly the
    dependency that broke the standalone selftest once already.

    A DYNAMIC array, unlike every other pool here: the caller's blob can be
    2 MB and this file's fixed arrays are carried by every pxx invocation on
    every target. Geometric growth, the same shape as emit.inc's two
    relocation tables. }
  WasmDataSeg    : array of Byte;
  WasmDataSegLen : Integer;
  WasmDataSegCap : Integer;
  WasmDataSegBase: Integer;

  { ---- memory ---- }
  WasmMemPresent : Boolean;
  WasmMemMin     : Integer;
  WasmMemMax     : Integer;   { -1 = unbounded }

  { ---- globals ---- }
  WasmGlobCount  : Integer;
  WasmGlobType   : array[0..MAX_WASM_GLOBALS-1] of Byte;
  WasmGlobMut    : array[0..MAX_WASM_GLOBALS-1] of Boolean;
  WasmGlobInit   : array[0..MAX_WASM_GLOBALS-1] of Int64;
  WasmGlobName   : array[0..MAX_WASM_GLOBALS-1] of AnsiString;

  { ---- exports ---- }
  WasmExpCount   : Integer;
  WasmExpName    : array[0..MAX_WASM_EXPORTS-1] of AnsiString;
  WasmExpKind    : array[0..MAX_WASM_EXPORTS-1] of Integer;
  WasmExpIdx     : array[0..MAX_WASM_EXPORTS-1] of Integer;

{ The name of the body currently being encoded, for diagnostics only. Set by
  the wasm32 codegen at each body's start. wasmenc.inc is included before
  symtab.inc, so it cannot reach Procs[] itself -- and a byte offset without a
  routine name is the difference between a five-minute bug and an afternoon. }
var
  WasmEncBodyName : AnsiString;

{$ifdef WASMENC_STANDALONE}
{ The compiler's OutOpen (util.inc) is not reachable from the standalone
  self-test (test/wasm/wasmenc_selftest.pas), which includes this file
  directly. WasmSaveModule moved to OutOpen when the writers learned to
  replace a running program, and from then on check_phase1 failed to compile
  with `undefined variable (OutOpen)`, unseen, because nothing ran it. The
  plain open is all a self-test needs.
  bug-a-the-test-wasm-checks-are-run-by-nothing-and-two-are-red }
function OutOpen(const path: AnsiString): Integer;
begin
  OutOpen := sysopen(path, 577);   { O_WRONLY | O_CREAT | O_TRUNC }
end;
{$endif}

procedure WasmFail(const msg: AnsiString);
{ ErrorNoPos, not Error, and it is the SAME mistake compiler.pas:3033 already
  records against the --emit-obj refusal -- third instance of one class.

  Every failure in this file fires at MODULE-WRITE time, after the parse, so
  the lexer is standing wherever it last was: inside an appended builtin unit,
  or inside a C header. `Error` passes withContext=True, so the diagnostic
  arrives wearing an `in:` path and a `near:` window belonging to a file the
  user never opened -- and the appended-unit note then tells them their own
  source probably has an unterminated comment.

  MEASURED 2026-09-22, and the cost is a peer's minute rather than a theory:
  the --dce refusal `wasm: --dce dropped slot N ... the live set is not closed
  under the call graph` came out over `in: unistd.h / near: int longindex` in
  one seat's tier and `in: ./compiler/builtin/builtinheap.pas / near: unit
  builtinheap` here. Both read as a header or builtin parse failure, which DCE
  cannot cause, and the seat spent a minute on that reading before the message
  itself corrected it. A diagnostic whose TEXT is right and whose LOCATION is
  invented sends the reader somewhere it can prove nothing.

  All 35 WasmFail sites are post-parse, so this is whole-file and not a
  judgement per site. WasmUnsupported is a different animal -- it fires on a
  CONSTRUCT and its position is real. }
begin
{$ifdef WASMENC_STANDALONE}
  Writeln('wasmenc: ', msg);
  Halt(1);
{$else}
  ErrorNoPos(msg);
{$endif}
end;

{ ===== the module model — reset and build ===== }

procedure WasmReset;
begin
  WBLen := 0; WFBLen := 0;
  WasmTypeCount := 0; WasmSigLen := 0;
  WasmImpCount := 0; WasmImpFuncCount := 0;
  WasmFuncCount := 0; WasmLocalLen := 0; WasmCodeLen := 0;
  WasmVarNameLen := 0; WFLocLen := 0; WFVarLen := 0;
  WasmEncBodyName := '(no body)';
  WasmMemPresent := False; WasmMemMin := 0; WasmMemMax := -1;
  WasmGlobCount := 0;
  WasmExpCount := 0;
  WasmDataSegLen := 0; WasmDataSegBase := 0;
  WasmTabCount := 0;
end;

{ Intern a signature. Returns its type index, reusing an identical one — the
  type section is a set, and emitting duplicates is legal but wasteful.

  The counted form exists because a caller building a signature from
  Procs[].Params has a FIXED array and a separate count: an open array carries
  its own Length, so passing `ptypes` would intern a 32-parameter signature for
  a two-parameter function. }
function WasmAddTypeN(const params: array of Byte; np: Integer;
                      const results: array of Byte; nr: Integer): Integer;
var i, j: Integer; same: Boolean;
begin
  for i := 0 to WasmTypeCount - 1 do
    if (WasmTypeNPar[i] = np) and (WasmTypeNRes[i] = nr) then
    begin
      same := True;
      for j := 0 to np - 1 do
        if WasmSigPool[WasmTypeParOfs[i] + j] <> params[j] then same := False;
      for j := 0 to nr - 1 do
        if WasmSigPool[WasmTypeResOfs[i] + j] <> results[j] then same := False;
      if same then begin WasmAddTypeN := i; Exit; end;
    end;
  if WasmTypeCount >= MAX_WASM_TYPES then WasmFail('wasm: too many function types');
  if WasmSigLen + np + nr > MAX_WASM_TYPESIG then WasmFail('wasm: signature pool full');
  WasmTypeParOfs[WasmTypeCount] := WasmSigLen;
  WasmTypeNPar[WasmTypeCount] := np;
  for j := 0 to np - 1 do begin WasmSigPool[WasmSigLen] := params[j]; Inc(WasmSigLen); end;
  WasmTypeResOfs[WasmTypeCount] := WasmSigLen;
  WasmTypeNRes[WasmTypeCount] := nr;
  for j := 0 to nr - 1 do begin WasmSigPool[WasmSigLen] := results[j]; Inc(WasmSigLen); end;
  WasmAddTypeN := WasmTypeCount;
  Inc(WasmTypeCount);
end;

function WasmAddType(const params: array of Byte; const results: array of Byte): Integer;
begin
  WasmAddType := WasmAddTypeN(params, Length(params), results, Length(results));
end;

{ A stable, unique label for an import, used by BOTH the .wat's import line and
  every call site in it. Derived from the module and field rather than from the
  Pascal routine that happened to declare it, because two Pascal routines may
  declare the same host function — builtinheap's __wasi_fd_write and a test
  program's own fd_write both name wasi_snapshot_preview1.fd_write — and the
  import is ONE thing. Naming it after either declarer produced a .wat that
  defined `$fd_write` twice and called `$__wasi_fd_write`, which is not
  defined: two names for one entity, disagreeing. }
function WasmImportLabel(i: Integer): AnsiString;
var s: AnsiString; j: Integer; c: Char;
begin
  s := WasmImpModule[i] + '$' + WasmImpName[i];
  for j := 1 to Length(s) do
  begin
    c := s[j];
    if not (((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z'))
            or ((c >= '0') and (c <= '9')) or (c = '_') or (c = '$')) then
      s[j] := '_';
  end;
  WasmImportLabel := s;
end;

function WasmAddImportFunc(const modName, fldName: AnsiString; typeIdx: Integer): Integer;
var i: Integer;
begin
  { One host function is one import, however many Pascal declarations name it.
    Duplicating the entry is legal wasm and still wrong: it hands a host two
    slots for one function and makes the .wat ambiguous. A same-name import
    with a DIFFERENT signature is a real conflict and says so. }
  for i := 0 to WasmImpCount - 1 do
    if (WasmImpKind[i] = WEK_FUNC) and (WasmImpModule[i] = modName)
       and (WasmImpName[i] = fldName) then
    begin
      if WasmImpType[i] <> typeIdx then
        WasmFail('wasm: import "' + modName + '"."' + fldName
                 + '" declared with two different signatures');
      WasmAddImportFunc := i;
      Exit;
    end;
  if WasmImpCount >= MAX_WASM_IMPORTS then WasmFail('wasm: too many imports');
  { v1 keeps all function imports contiguous and first, so the low function
    index space is exactly [0, WasmImpFuncCount). A non-function import
    appearing before one would break that; there are none yet. }
  WasmImpModule[WasmImpCount] := modName;
  WasmImpName[WasmImpCount] := fldName;
  WasmImpKind[WasmImpCount] := WEK_FUNC;
  WasmImpType[WasmImpCount] := typeIdx;
  Inc(WasmImpCount);
  WasmAddImportFunc := WasmImpFuncCount;
  Inc(WasmImpFuncCount);
end;

{ Declare a defined function. Returns its SLOT (not its wasm function index —
  use WasmFuncIndex for that). }
function WasmAddFunc(const name: AnsiString; typeIdx: Integer): Integer;
begin
  if WasmFuncCount >= MAX_WASM_FUNCS then WasmFail('wasm: too many functions');
  WasmFuncType[WasmFuncCount] := typeIdx;
  WasmFuncName[WasmFuncCount] := name;
  { Pool offsets are claimed by WasmBodyEnd, not here: a slot may be reserved
    long before its body is emitted. }
  WasmFuncLocOfs[WasmFuncCount] := 0;
  WasmFuncNLoc[WasmFuncCount] := 0;
  WasmFuncVarOfs[WasmFuncCount] := 0;
  WasmFuncNVar[WasmFuncCount] := 0;
  WasmFuncCodeOfs[WasmFuncCount] := 0;
  WasmFuncCodeLen[WasmFuncCount] := 0;
  WasmAddFunc := WasmFuncCount;
  Inc(WasmFuncCount);
end;

{ WasmIntStr is defined near the bottom of this file and the first CALLER is
  now WasmIndexOfSlot's --dce refusals just below -- it was the params ceiling
  message, and before that WasmAddLocal's. FPC resolves in source order and pxx
  resolves across the unit, so a forward that sits between two callers
  self-hosts and breaks the bootstrap seed -- which is precisely what gate.sh's
  FPC seed canary caught here. Keep this ABOVE the first caller, not above the
  second; this comment has now been moved twice for that reason, so check what
  the first caller IS before trusting the name in this sentence. }
function WasmIntStr(v: Int64): AnsiString; forward;

{ The wasm function INDEX of a defined function slot — imports come first, so
  the index is WasmImpFuncCount + slot.

  This used to be a public WasmFuncIndex() that the backend called wherever it
  needed an index, and every one of those calls was a latent bug: the value is
  only correct if no further import is ever registered, and an import is
  registered the first time a call to an external routine is lowered, which is
  whenever the frontend happens to reach it. A module whose stored indices were
  computed before that still VALIDATES and calls the wrong functions.

  So the bias is applied in exactly one place — here — and only from the three
  write-time emitters (calls, the element segment, the export table), each of
  which runs after the index space is closed. Everything upstream stores a
  SLOT. The function is deliberately not exported to the backend: a site that
  wants an index has to be a write-time site to get one. }
function WasmIndexOfSlot(slot: Integer): Integer;
begin
  { --dce compacts the slot numbering: WasmSlotNew maps a surviving slot to its
    position among the survivors, and -1 to a slot that was dropped. Because
    the bias is applied in exactly ONE place -- the paragraph above is the
    reason, and it was written for the lazy-import problem, not for this -- the
    whole of dead-code elimination's renumbering is these three lines. Every
    site that stores a slot keeps storing a slot and never learns that any of
    this happened.

    A -1 reaching here means something that survived still names something that
    did not, i.e. the live set is not closed under the call graph. That is a
    miscompile and not a diagnostic, so it fails loudly rather than emitting an
    index: a wrong index VALIDATES and calls the wrong function. }
  if WasmDceActive then
  begin
    if (slot < 0) or (slot >= WasmFuncCount) then
      WasmFail('wasm: slot ' + WasmIntStr(slot) + ' is out of range with --dce active');
    if WasmSlotNew[slot] < 0 then
      WasmFail('wasm: --dce dropped slot ' + WasmIntStr(slot) + ' (' +
               WasmFuncName[slot] + ') and something live still references it' +
               ' -- the live set is not closed under the call graph');
    WasmIndexOfSlot := WasmImpFuncCount + WasmSlotNew[slot];
    Exit;
  end;
  WasmIndexOfSlot := WasmImpFuncCount + slot;
end;

{ Did this slot survive --dce? True for everything when the pass did not run,
  which is what keeps every section writer below a single code path rather
  than a pair. }
function WasmSlotSurvives(slot: Integer): Boolean;
begin
  if not WasmDceActive then
    WasmSlotSurvives := True
  else
    WasmSlotSurvives := (slot >= 0) and (slot < WasmFuncCount) and
                        (WasmSlotNew[slot] >= 0);
end;

{ How many defined functions the module will actually carry. The function and
  code sections are two vectors that must agree on this count AND on the order,
  and a validator checks the first but not the second -- a module whose two
  vectors have equal length and different membership loads and runs the wrong
  bodies. Both writers below iterate slots ascending and skip non-survivors,
  which is the same order WasmSlotNew is built in, so they agree by
  construction rather than by arithmetic. }
function WasmLiveFuncCount: Integer;
var i, n: Integer;
begin
  if not WasmDceActive then begin WasmLiveFuncCount := WasmFuncCount; Exit; end;
  n := 0;
  for i := 0 to WasmFuncCount - 1 do
    if WasmSlotNew[i] >= 0 then Inc(n);
  WasmLiveFuncCount := n;
end;

{ Exports naming a dropped function go with it. Counted separately because the
  export vector also carries the memory and the `sp` global, which --dce never
  touches. }
function WasmLiveExpCount: Integer;
var i, n: Integer;
begin
  if not WasmDceActive then begin WasmLiveExpCount := WasmExpCount; Exit; end;
  n := 0;
  for i := 0 to WasmExpCount - 1 do
    if (WasmExpKind[i] <> WEK_FUNC) or WasmSlotSurvives(WasmExpIdx[i]) then Inc(n);
  WasmLiveExpCount := n;
end;

{ Name a PARAMETER of the most recently added function. Call once per param, in
  order, before any WasmAddLocal — params occupy the low local indices. }
{ Name the next parameter of the body being built. Params are named before any
  local is added, because wasm numbers them that way: params first, then
  locals, in one index space. }
procedure WasmAddParamName(const nm: AnsiString);
begin
  { NAME THE CEILING. `too many params+locals` alone told a reader nothing
    they could act on -- not what the limit is, not that it is OURS rather
    than wasm's. wasm itself allows far more; this is MAX_WASM_BODY_VARS in
    this file, and a reader who knows that can raise it. }
  if WFVarLen > High(WFVar) then
    WasmFail('wasm: too many params+locals in one body (limit '
             + WasmIntStr(MAX_WASM_BODY_VARS) + ', ours not wasm''s)');
  WFVar[WFVarLen] := nm;
  Inc(WFVarLen);
end;

{ Append one local to the most recently added function, with its name. Locals
  are stored one per entry here and run-length compressed at emit time.
  Returns the local INDEX (params first), which is what local.get/set take. }
{ Add a local to the body being built; returns its index in the params-then-
  locals numbering. }
{ Add a local and NAME it uniquely within this body.

  The uniqueness is not cosmetic. Locals are INDICES in the binary, so a
  repeated name costs the .wasm nothing and the module runs — but the .wat
  spells them, and `(local $fzdst i32)` twice is a text module wabt refuses
  with `redefinition of local`. Any local allocated PER SITE rather than per
  body repeats the moment a body has two of those sites: two allocations
  ($newobj), or two frozen-string assignments ($fzdst/$fzsrc/$fzlen), which is
  ordinary code and not an edge case.

  Fixed here rather than at each caller because the callers are right: a fresh
  local per site is what makes nesting safe, and asking each of them to invent
  a distinct name is asking every future one to remember. WFVarLen is unique
  within the body by construction, so the suffix cannot collide with another
  generated name.

  Found by the .wat oracle on the first body with two frozen stores in it —
  the .wasm validated, ran, and matched the native build throughout. }
function WasmAddLocal(vt: Byte; const nm: AnsiString): Integer;
var i: Integer; unique: AnsiString;
begin
  if (WFLocLen > High(WFLoc)) or (WFVarLen > High(WFVar)) then
    WasmFail('wasm: too many params+locals in one body (limit '
             + WasmIntStr(MAX_WASM_BODY_VARS) + ', ours not wasm''s)');
  unique := nm;
  for i := 0 to WFVarLen - 1 do
    if WFVar[i] = nm then
    begin
      unique := nm + '_' + WasmIntStr(WFVarLen);
      Break;
    end;
  WFLoc[WFLocLen] := vt;
  Inc(WFLocLen);
  WasmAddLocal := WFVarLen;
  WFVar[WFVarLen] := unique;
  Inc(WFVarLen);
end;

{ The name of param/local index `idx` in the body being built.

  It reads the PER-BODY buffer, not the pool. Reading the pool was wrong twice
  over: `WasmFuncCount - 1` names the most recently DECLARED function, which
  stopped being the one under construction the moment a call could reserve a
  callee's slot early; and `WasmFuncVarOfs[slot]` is not written until
  WasmBodyEnd, so mid-body it points at whatever the previous occupant left.
  The result was a body that printed `local.set $baseKind` for a local the
  declaration loop then named something else — a WAT that names a variable it
  never declares.

  Only the TEXT module was affected: the binary encodes indices and never asks
  for a name. That is exactly why it survived — the .wasm validated, ran, and
  matched the native build, and the .wat was checked against it on a
  hand-built four-function module where "most recently declared" happened to
  be right. }
function WasmVarNameOf(idx: Integer): AnsiString;
begin
  if (idx < 0) or (idx >= WFVarLen) then
    WasmVarNameOf := ''
  else
    WasmVarNameOf := WFVar[idx];
end;

procedure WasmSetMemory(minPages, maxPages: Integer);
begin
  WasmMemPresent := True;
  WasmMemMin := minPages;
  WasmMemMax := maxPages;
end;

function WasmAddGlobal(const name: AnsiString; vt: Byte; mutable: Boolean; initVal: Int64): Integer;
begin
  if WasmGlobCount >= MAX_WASM_GLOBALS then WasmFail('wasm: too many globals');
  WasmGlobType[WasmGlobCount] := vt;
  WasmGlobMut[WasmGlobCount] := mutable;
  WasmGlobInit[WasmGlobCount] := initVal;
  WasmGlobName[WasmGlobCount] := name;
  WasmAddGlobal := WasmGlobCount;
  Inc(WasmGlobCount);
end;

{ Is this export name already claimed? Export names are a module-wide SET
  across all four kinds — a function and a global cannot share one either — so
  this asks about the name alone. }
function WasmExportTaken(const name: AnsiString): Boolean;
var i: Integer;
begin
  WasmExportTaken := False;
  for i := 0 to WasmExpCount - 1 do
    if WasmExpName[i] = name then
    begin
      WasmExportTaken := True;
      Exit;
    end;
end;

procedure WasmAddExport(const name: AnsiString; kind, idx: Integer);
var i: Integer;
begin
  if WasmExpCount >= MAX_WASM_EXPORTS then WasmFail('wasm: too many exports');
  { A duplicate export name is not a module. Refusing here rather than
    documenting the rule is the difference between a compile-time message
    naming the name and `wasm-validate: duplicate export "main"` at a byte
    offset — which is how this was actually found, and only because the
    differential happens to run the validator. Two anonymous typed-const
    initialisers both called `main` are enough to produce it, so it is not an
    exotic case. }
  { NAME THE TWO SLOTS, not just the name. `duplicate export "main$463"` says a
    collision happened and leaves the two candidate causes indistinguishable:
    two DIFFERENT bodies whose names collided, or ONE body exported twice. Those
    want opposite fixes -- a naming rule versus finding the second emit -- and
    the message that does not separate them sends the reader to the wrong one.
    Measured 2026-09-04 on the first C translation unit built for wasm32. }
  if WasmExportTaken(name) then
  begin
    i := 0;
    while (i < WasmExpCount) and (WasmExpName[i] <> name) do Inc(i);
    if (i < WasmExpCount) and (WasmExpIdx[i] = idx) and (WasmExpKind[i] = kind) then
      WasmFail('wasm: duplicate export "' + name + '" — the SAME slot ('
               + WasmIntStr(idx) + ') is being exported twice, so a body was '
               + 'lowered more than once; this is not a naming collision')
    else
      WasmFail('wasm: duplicate export "' + name + '" — two different slots ('
               + WasmIntStr(WasmExpIdx[i]) + ' and ' + WasmIntStr(idx)
               + ') want one name');
  end;
  WasmExpName[WasmExpCount] := name;
  WasmExpKind[WasmExpCount] := kind;
  WasmExpIdx[WasmExpCount] := idx;
  Inc(WasmExpCount);
end;

{ ===== function body construction (into the scratch buffer) ===== }

{ Start a NEW body: code, text, locals and names all reset. }
procedure WasmBodyBegin;
begin
  WFBLen := 0;
  WFTLen := 0;
  WFIndent := 4;
  WFLocLen := 0;
  WFVarLen := 0;
  WFCallLen := 0;
end;

{ Throw away the CODE emitted so far and keep the declarations. Used by the
  backend's incremental-bringup path, which discards a body it could not lower
  and emits `unreachable` in its place — the params and locals stay declared,
  because the signature still refers to them and the .wat still names them. }
procedure WasmBodyDiscard;
begin
  WFBLen := 0;
  WFTLen := 0;
  WFIndent := 4;
  { The discarded bytes carried the relocations; keeping them would patch
    whatever `unreachable` leaves behind. }
  WFCallLen := 0;
end;

procedure WasmBodyB(b: Byte);
begin
  if WFBLen >= MAX_WASM_BODY then WasmFail('wasm: function body too large');
  WFB[WFBLen] := b;
  Inc(WFBLen);
end;

{ The last `n` text lines of the body being encoded, written the same way
  WasmFail writes -- plain WriteLn, so the dump and the error it precedes land
  on one stream and stay in order. A diagnostic aid only: called from the u32
  guard below, never on a good path. }
procedure WasmDumpTail(n: Integer);
var i, lines, start: Integer;
begin
  if WFTLen <= 0 then Exit;
  lines := 0; start := 0;
  i := WFTLen - 1;
  while (i > 0) and (lines < n) do
  begin
    if WFT[i] = 10 then
    begin
      Inc(lines);
      if lines >= n then start := i + 1;
    end;
    Dec(i);
  end;
  WriteLn('wasm: last ', n, ' instruction(s) before the bad index:');
  i := start;
  while i < WFTLen do
  begin
    if WFT[i] = 10 then WriteLn else Write(Chr(WFT[i]));
    Inc(i);
  end;
  WriteLn;
end;

procedure WasmBodyU32(v: Int64);
var x: Int64; b: Byte;
begin
  { A NEGATIVE INDEX IS A BUG AT EVERY CALL SITE, and encoding one produces a
    module that VALIDATES AS INVALID rather than anything you can debug. This
    writer serves local, global, function, type and memory indices, all of
    which are unsigned by definition, so there is no caller for whom a negative
    is meaningful. Unguarded, `x shr 7` on a negative Int64 walks ten
    continuation bytes and stops, so -1 came out as
    `ff ff ff ff ff ff ff ff ff 01` -- a u32 LEB may be five bytes, and
    wasm-validate answers `unable to read u32 leb128: local.set local index`
    at a byte offset, naming neither the routine nor the value.

    Measured 2026-09-04 (frankb-78's report, reproduced): every Nil-Python
    module for wasm32 carried one, and the COMPILE SUCCEEDED -- `ok:` printed,
    no gap recorded, an invalid module on disk. That is the class the coverage
    census structurally cannot see, because every check that stops at "did it
    build" passes. Failing loudly here is the whole point: an aborted compile
    is recoverable and an invalid module found by someone else's runtime is
    not. }
  if v < 0 then
  begin
    { The last instructions emitted, because the byte offset a validator gives
      names neither the routine nor the site, and the instruction BEFORE the bad
      one is what identifies the emitter. WFT is the current body's text and is
      already being accumulated; printing its tail costs nothing until this
      fires, and it is what turned `an invalid module somewhere in pylib` into
      a named emitter in one run. }
    WasmDumpTail(24);
    WasmFail('wasm: a negative index (' + WasmIntStr(v) + ') reached the u32'
             + ' encoder while emitting ' + WasmEncBodyName
             + ' -- an unallocated local, global or function slot');
  end;
  x := v;
  repeat
    b := Byte(x and $7F);
    x := x shr 7;
    if x <> 0 then b := b or $80;
    WasmBodyB(b);
  until x = 0;
end;

{ Signed LEB128, no width cap — it runs until the value is exhausted, so the
  same writer serves i32.const (max 5 bytes) and i64.const (max 10). It was
  called WasmBodyS32 until i64 constants arrived and the name became a claim
  the body does not make. }
procedure WasmBodySLEB(v: Int64);
var x: Int64; b: Byte; more: Boolean;
begin
  x := v;
  more := True;
  while more do
  begin
    b := Byte(x and $7F);
    x := x shr 7;                 { arithmetic shift: Pascal shr on Int64 is }
    if v < 0 then                 { logical, so sign-extend by hand }
      x := x or (Int64(-1) shl 57);
    if ((x = 0) and ((b and $40) = 0)) or ((x = -1) and ((b and $40) <> 0)) then
      more := False
    else
      b := b or $80;
    WasmBodyB(b);
  end;
end;

{ ===== instruction layer: one call site, binary + text ===== }

function WasmIndentStr: AnsiString;
var i: Integer; r: AnsiString;
begin
  r := '';
  for i := 1 to WFIndent do r := r + ' ';
  WasmIndentStr := r;
end;

procedure WFTPut(const s: AnsiString);
var i, need, n: Integer;
begin
  need := WFTLen + Length(s);
  if need > WFTCap then
  begin
    if WFTCap = 0 then n := 4096 else n := WFTCap;
    while n < need do n := n * 2;
    SetLength(WFT, n);
    WFTCap := n;
  end;
  for i := 1 to Length(s) do
  begin
    WFT[WFTLen] := Ord(s[i]);
    Inc(WFTLen);
  end;
end;

procedure WasmText(const t: AnsiString);
begin
  WFTPut(WasmIndentStr);
  WFTPut(t);
  WFTPut(LineEnding);
end;

{ The body's text as one string, built in a single pass at seal time. This is
  the only place the pool becomes an AnsiString — the point of the pool is that
  it is NOT one while it is being appended to. }
function WFTStr: AnsiString;
var r: AnsiString; i: Integer;
begin
  SetLength(r, WFTLen);
  for i := 1 to WFTLen do r[i] := Chr(WFT[i - 1]);
  WFTStr := r;
end;

function WasmIntStr(v: Int64): AnsiString;
var s: AnsiString;
begin
  Str(v, s);
  WasmIntStr := s;
end;

{ i32.const's immediate is a signed LEB that must FIT in 32 bits — wabt says
  `unable to read i32 leb128: i32.const value` and then refuses to decode the
  rest of the module, so it is a PARSE failure rather than a validation one and
  reports a byte offset with no function name attached to it.

  This REFUSES rather than wrapping. Wrapping is the right thing to do to a
  32-bit Pascal value, but only where the Pascal type says the value is 32 bits
  — and that is known in the backend, not here. This procedure also emits
  addresses, block indices and frame displacements, where a value out of i32
  range is a bug and wrapping would turn that bug into a wrong address. So the
  semantic wrap happens at the one call site that knows it has a value
  (WasmEmitConstInt) and everything else is held to the instruction's
  contract. }
procedure WasmI32Const(v: Int64);
begin
  if (v > 2147483647) or (v < -2147483648) then
    WasmFail('wasm: i32.const out of range: ' + WasmIntStr(v));
  WasmBodyB(WOP_I32_CONST); WasmBodySLEB(v);
  WasmText('i32.const ' + WasmIntStr(v));
end;

procedure WasmI64Const(v: Int64);
begin
  WasmBodyB(WOP_I64_CONST); WasmBodySLEB(v);
  WasmText('i64.const ' + WasmIntStr(v));
end;

procedure WasmLocalGet(idx: Integer);
var nm: AnsiString;
begin
  WasmBodyB($20); WasmBodyU32(idx);
  nm := WasmVarNameOf(idx);
  if nm <> '' then WasmText('local.get $' + nm)
  else WasmText('local.get ' + WasmIntStr(idx));
end;

procedure WasmLocalSet(idx: Integer);
var nm: AnsiString;
begin
  WasmBodyB($21); WasmBodyU32(idx);
  nm := WasmVarNameOf(idx);
  if nm <> '' then WasmText('local.set $' + nm)
  else WasmText('local.set ' + WasmIntStr(idx));
end;

{ Set a local AND leave its value on the operand stack — the one instruction
  that lets a value be consumed twice without being recomputed. }
procedure WasmLocalTee(idx: Integer);
var nm: AnsiString;
begin
  WasmBodyB($22); WasmBodyU32(idx);
  nm := WasmVarNameOf(idx);
  if nm <> '' then WasmText('local.tee $' + nm)
  else WasmText('local.tee ' + WasmIntStr(idx));
end;

procedure WasmGlobalGet(idx: Integer);
begin
  WasmBodyB($23); WasmBodyU32(idx);
  WasmText('global.get $' + WasmGlobName[idx]);
end;

procedure WasmGlobalSet(idx: Integer);
begin
  WasmBodyB($24); WasmBodyU32(idx);
  WasmText('global.set $' + WasmGlobName[idx]);
end;

{ Every load and store in wasm has the same shape — opcode, then a memarg of
  (log2 alignment hint, offset) — so there is ONE emitter and the caller passes
  the opcode. The alternative is eight near-identical procedures that differ in
  two literals, and the widths are not a closed set: i32.load8_s, i32.load16_u,
  i64.load32_u and the rest are all this instruction.

  align is the LOG2 alignment hint; a wrong hint is a performance note, not a
  fault — unaligned access is legal and defined (phase2-shadow-stack.md). }
procedure WasmMemOp(opcode: Byte; const nm: AnsiString; align, offset: Integer);
begin
  WasmBodyB(opcode); WasmBodyU32(align); WasmBodyU32(offset);
  WasmText(nm + ' offset=' + WasmIntStr(offset)
           + ' align=' + WasmIntStr(1 shl align));
end;

procedure WasmI32Load(align, offset: Integer);
begin
  WasmMemOp($28, 'i32.load', align, offset);
end;

procedure WasmI32Store(align, offset: Integer);
begin
  WasmMemOp($36, 'i32.store', align, offset);
end;

{ Any instruction whose whole encoding is one opcode byte: every arithmetic,
  comparison, conversion and drop instruction in the MVP. It was called
  WasmBinop until the conversions arrived and the name stopped being true —
  i64.extend_i32_s is not a binary operator. }
procedure WasmOp(opcode: Byte; const nm: AnsiString);
begin
  WasmBodyB(opcode);
  WasmText(nm);
end;

{ ===== structured control flow =====

  wasm has no jumps. It has nested blocks and branches that leave them, and a
  branch names its target by RELATIVE DEPTH counted outward from the branch —
  `br 0` is the innermost enclosing block, `br 1` the one around it. The depth
  is therefore a property of where the instruction sits, not of where it wants
  to go, which is the whole difference from every other backend here and the
  reason the depths are computed rather than symbolic.

  Text form deliberately uses the same numeric depths rather than named labels:
  `br 3` in the WAT is byte-for-byte what the binary says, so the WAT stays an
  oracle for the encoding instead of a prettier restatement of it. Names would
  read better and would hide exactly the class of bug the .wat is here to
  catch.

  Indentation is NOT tracked for these. A br_table dispatch nests one block per
  basic block, and a body with a few hundred blocks would indent past any
  useful width — see PLAN.md's Phase 3 note on wabt's ~9000-deep parser limit. }

procedure WasmBlock(bt: Byte);
begin
  WasmBodyB($02); WasmBodyB(bt);
  if bt = WT_VOID then WasmText('block') else WasmText('block (result)');
end;

{ `if` consumes an i32 condition and opens a block, closed by WasmEnd. Used
  where `select` cannot be: select evaluates BOTH arms, so a guard whose false
  arm would fault — a load through a nil handle, say — needs a real branch. }
{ WasmValTypeName lives in asmtext_wasm.inc, included after this file. The
  forward is what the single-pass FPC seed needs; the alternative was a second
  copy of the WT_* -> name mapping here, which is the thing that drifts. }
function WasmValTypeName(vt: Byte): AnsiString; forward;

procedure WasmIf(bt: Byte);
begin
  WasmBodyB($04); WasmBodyB(bt);
  { The BINARY was always right — the block type is one byte and it is written
    above. The TEXT said `if (result)` with no type, which is not valid WAT, so
    a typed `if` produced a module whose .wasm and .wat disagreed. No caller had
    ever passed anything but WT_VOID, so nothing had ever emitted it: a broken
    path that cost nothing until the first user, which is the shape of every
    latent defect this backend has found in itself. }
  if bt = WT_VOID then WasmText('if')
  else WasmText('if (result ' + WasmValTypeName(bt) + ')');
end;

procedure WasmElse;
begin
  WasmBodyB($05);
  WasmText('else');
end;

procedure WasmLoop(bt: Byte);
begin
  WasmBodyB($03); WasmBodyB(bt);
  { Same defect as WasmIf's, one procedure down, and fixed at the same time
    rather than when someone reaches it — grep the shape, not the site. }
  if bt = WT_VOID then WasmText('loop')
  else WasmText('loop (result ' + WasmValTypeName(bt) + ')');
end;

procedure WasmEnd;
begin
  WasmBodyB(WOP_END);
  WasmText('end');
end;

procedure WasmBr(depth: Integer);
begin
  WasmBodyB($0C); WasmBodyU32(depth);
  WasmText('br ' + WasmIntStr(depth));
end;

procedure WasmBrIf(depth: Integer);
begin
  WasmBodyB($0D); WasmBodyU32(depth);
  WasmText('br_if ' + WasmIntStr(depth));
end;

{ br_table whose arms are the depths 0, 1, ... n-1 in order. That is not a
  convenience: it IS the dispatch shape, because the blocks are nested so that
  breaking out of k of them lands at basic block k's code. Taking an arbitrary
  vector would need an array parameter for a table that is always this
  sequence, and the sequence is the invariant worth stating. }
procedure WasmBrTableSeq(n, defaultDepth: Integer);
var i: Integer; t: AnsiString;
begin
  WasmBodyB($0E); WasmBodyU32(n);
  t := 'br_table';
  for i := 0 to n - 1 do
  begin
    WasmBodyU32(i);
    t := t + ' ' + WasmIntStr(i);
  end;
  WasmBodyU32(defaultDepth);
  WasmText(t + ' ' + WasmIntStr(defaultDepth));
end;

{ Call a DEFINED function by its slot. The operand is a placeholder; see the
  call-relocation note above for why it cannot be computed here. }
procedure WasmCall(slot: Integer; const nm: AnsiString);
var i: Integer;
begin
  WasmBodyB($10);
  if WFCallLen > High(WFCallPos) then WasmFail('wasm: too many calls in one body');
  WFCallPos[WFCallLen] := WFBLen;
  WFCallSlot[WFCallLen] := slot;
  Inc(WFCallLen);
  for i := 1 to 5 do WasmBodyB(0);
  { The SLOT is part of the identifier, always — see the note on the `(func $`
    line in asmtext_wasm.inc. Pascal names are not unique and WAT identifiers
    must be. Suffixing unconditionally costs a few characters of readability
    and cannot be got wrong; deciding per-name cannot be done here at all,
    because a call is emitted while its callee may not exist yet. }
  if nm <> '' then WasmText('call $' + nm + '$' + WasmIntStr(slot))
  else WasmText('call ' + WasmIntStr(slot));
end;

{ Call an IMPORTED function by its index. Imports are numbered from zero in
  registration order and are never renumbered, so this operand is already
  final — the one place a raw function index may be written into a body. }
procedure WasmCallImport(impIndex: Integer; const nm: AnsiString);
begin
  WasmBodyB($10); WasmBodyU32(impIndex);
  { The label is looked up, never taken from the caller — the .wat's import
    line reads it from the same place, so the two cannot disagree. `nm` stays
    in the signature for callers that pass the Pascal name; it is ignored on
    purpose rather than removed, so a call site reads as what it is. }
  if (impIndex >= 0) and (impIndex < WasmImpCount) then
    WasmText('call $' + WasmImportLabel(impIndex))
  else
    WasmText('call ' + WasmIntStr(impIndex));
end;

{ An indirect call. The type index is CHECKED at run time against the callee's
  actual signature, so a table entry of the wrong shape traps instead of
  reinterpreting the operand stack — the one place wasm gives us a guarantee a
  register target has to buy with a convention. }
procedure WasmCallIndirect(typeIndex: Integer);
begin
  WasmBodyB($11); WasmBodyU32(typeIndex); WasmBodyB($00);   { table index 0 }
  WasmText('call_indirect (type ' + WasmIntStr(typeIndex) + ')');
end;

procedure WasmDrop;
begin
  WasmBodyB($1A); WasmText('drop');
end;

procedure WasmReturn;
begin
  WasmBodyB($0F); WasmText('return');
end;

{ `unreachable` traps. It is also POLYMORPHIC in wasm's type system — it
  satisfies any expected result type — which is what lets a not-yet-lowered
  body be a single one of these regardless of the function's signature. }
procedure WasmBodyUnreachable;
begin
  WasmBodyB($00); WasmText('unreachable');
end;

{ The body's trailing `end`. Emitted into the binary; the text form gets its
  closing paren from asmtext_wasm.inc instead, so nothing is written here. }
procedure WasmBodyTerminate;
begin
  WasmBodyB(WOP_END);
end;

{ REOPEN a slot whose body a previous CompileAST call already sealed, so the
  next chunk APPENDS instead of replacing it. Returns True when it resumed.

  WHY THIS EXISTS. A wasm function is one contiguous byte range, but the
  frontend builds some procedure bodies in SEVERAL CompileAST calls: the
  managed-`out`-parameter clear (`s := ''`, ClearManagedOutParam) is emitted as
  its own call BEFORE the declared body. Every register backend appends,
  because a body there is a range in one growing code buffer and a second call
  simply keeps writing. This backend sealed per call, so the last write won and
  the clear vanished — silently, and the module still VALIDATED. `out s: string`
  returned the caller its own previous value.

  The top-level program body solves the same problem the other way (one slot
  per chunk, `main` synthesised as sequential calls). That does NOT transfer to
  a procedure: a chunk function cannot see the proc's params or its frame.

  WHAT MAKES CONCATENATION CORRECT, and it is worth stating because it is not
  obvious: every chunk is $sp-BALANCED. It opens with
  `global.get $sp; i32.const N; i32.sub; local.set $fp; local.get $fp;
  global.set $sp` and closes by adding N back. So chunk k+1 re-derives $fp from
  a restored $sp and lands on the SAME frame address — frame slots written by
  an earlier chunk are still there. Verified by emitting both chunks of an
  `out`-param proc and reading them.

  LOCALS ARE NOT SHARED AND MUST NOT BE. The resumed chunk re-runs the
  emitter's prologue and asks for its own `$fp`, `$pc` and temporaries. Because
  WFLoc/WFVar are restored rather than reset, WasmAddLocal hands those fresh
  indices ABOVE the existing ones (and uniquifies the names, so the .wat gets
  `$fp` and `$fp_14`). Two locals holding the same address is not waste worth
  removing: sharing them would make chunk boundaries load-bearing.

  What is NOT restorable and so is handled here: the trailing WOP_END, which
  must come off before more code follows, and this body's call relocations,
  which WasmBodyEnd already rebased into the pool at offsets the body is about
  to move away from. They are pulled back to WFB-relative and REMOVED from the
  pool table — the one table where a stale entry is not merely garbage, because
  it patches a `call` operand by absolute position.

  The old pool bytes are simply orphaned. That is safe: every slot records its
  own ofs/len and the pools are append-only, so nothing else points into the
  vacated range. }
function WasmBodyResume(slot: Integer): Boolean;
var i, j, ofs, len, keep: Integer;
begin
  WasmBodyResume := False;
  if (slot < 0) or (slot >= WasmFuncCount) then Exit;
  if WasmFuncCodeLen[slot] <= 0 then Exit;

  ofs := WasmFuncCodeOfs[slot];
  len := WasmFuncCodeLen[slot];

  { drop the body terminator; more code is about to follow it }
  keep := len;
  if (keep > 0) and (WasmCodePool[ofs + keep - 1] = WOP_END) then Dec(keep);
  if keep > MAX_WASM_BODY then WasmFail('wasm: function body too large');
  for i := 0 to keep - 1 do WFB[i] := WasmCodePool[ofs + i];
  WFBLen := keep;

  WFLocLen := WasmFuncNLoc[slot];
  for i := 0 to WFLocLen - 1 do WFLoc[i] := WasmLocalPool[WasmFuncLocOfs[slot] + i];
  WFVarLen := WasmFuncNVar[slot];
  for i := 0 to WFVarLen - 1 do WFVar[i] := WasmVarNames[WasmFuncVarOfs[slot] + i];

  WFTLen := 0;
  WFIndent := 4;
  WFTPut(WasmFuncText[slot]);

  { Pull this body's relocations back out of the pool, compacting the rest. }
  WFCallLen := 0;
  j := 0;
  for i := 0 to WasmCallRelLen - 1 do
    if (WasmCallRelPos[i] >= ofs) and (WasmCallRelPos[i] < ofs + len) then
    begin
      if WFCallLen > High(WFCallPos) then WasmFail('wasm: too many calls in one body');
      WFCallPos[WFCallLen] := WasmCallRelPos[i] - ofs;
      WFCallSlot[WFCallLen] := WasmCallRelSlot[i];
      Inc(WFCallLen);
    end
    else
    begin
      WasmCallRelPos[j] := WasmCallRelPos[i];
      WasmCallRelSlot[j] := WasmCallRelSlot[i];
      WasmCallRelOwner[j] := WasmCallRelOwner[i];   { parallel BY INDEX }
      Inc(j);
    end;
  WasmCallRelLen := j;

  { So WasmBodyEnd seals this as a first write rather than counting a rewrite:
    after a resume there is exactly one body, and it is this one. }
  WasmFuncCodeLen[slot] := 0;
  WasmBodyResume := True;
end;

{ Drop the ranges WasmBodyResume orphaned from the locals and name pools.
  Every resume copies a body's names and locals out and WasmBodyEnd appends
  them again, so a body emitted in many chunks leaves a copy of its growing
  list behind per chunk. Measured 2026-09-25 on a wasm32 C program including
  <math.h>: the name pool held 65244 entries of which 3819 were live, main's
  351 names re-copied per resume, and it failed `var-name pool full` with 94%
  of the pool dead. Run only when a pool is about to overflow, so a module
  that fits is laid out byte-for-byte as before. `skip` is the slot being
  sealed: its recorded range is the stale one it is about to replace. }
procedure WasmCompactPools(skip: Integer);
var i, j, n: Integer;
begin
  n := 0;
  for i := 0 to WasmFuncCount - 1 do
    if (i <> skip) and (WasmFuncNVar[i] > 0) then
    begin
      for j := 0 to WasmFuncNVar[i] - 1 do
        WasmVarNamesTmp[n + j] := WasmVarNames[WasmFuncVarOfs[i] + j];
      WasmFuncVarOfs[i] := n;
      n := n + WasmFuncNVar[i];
    end;
  for i := 0 to n - 1 do WasmVarNames[i] := WasmVarNamesTmp[i];
  WasmVarNameLen := n;
  n := 0;
  for i := 0 to WasmFuncCount - 1 do
    if (i <> skip) and (WasmFuncNLoc[i] > 0) then
    begin
      for j := 0 to WasmFuncNLoc[i] - 1 do
        WasmLocalTmp[n + j] := WasmLocalPool[WasmFuncLocOfs[i] + j];
      WasmFuncLocOfs[i] := n;
      n := n + WasmFuncNLoc[i];
    end;
  for i := 0 to n - 1 do WasmLocalPool[i] := WasmLocalTmp[i];
  WasmLocalLen := n;
end;

{ The same for the code pool: each resume leaves the old bytes behind, and a
  C program with <math.h> has one body resumed for each static object. The
  relocations of bodies that are gone go with them.
  bug-a-wasm32-code-pool-full-of-old-bodies }
procedure WasmCompactCode(skip: Integer);
var i, j, n, own, ofs: Integer; tmp: array of Byte; newOfs: array of Integer;
begin
  n := 0;
  for i := 0 to WasmFuncCount - 1 do
    if i <> skip then n := n + WasmFuncCodeLen[i];
  SetLength(tmp, n + 1);
  SetLength(newOfs, WasmFuncCount);
  n := 0;
  for i := 0 to WasmFuncCount - 1 do
    if (i <> skip) and (WasmFuncCodeLen[i] > 0) then
    begin
      ofs := WasmFuncCodeOfs[i];
      for j := 0 to WasmFuncCodeLen[i] - 1 do tmp[n + j] := WasmCodePool[ofs + j];
      newOfs[i] := n;
      n := n + WasmFuncCodeLen[i];
    end;
  j := 0;
  for i := 0 to WasmCallRelLen - 1 do
  begin
    own := WasmCallRelOwner[i];
    ofs := WasmFuncCodeOfs[own];
    if (own <> skip) and (WasmCallRelPos[i] >= ofs) and (WasmCallRelPos[i] < ofs + WasmFuncCodeLen[own]) then
    begin
      WasmCallRelPos[j] := WasmCallRelPos[i] - ofs + newOfs[own];
      WasmCallRelSlot[j] := WasmCallRelSlot[i];
      WasmCallRelOwner[j] := own;
      Inc(j);
    end;
  end;
  WasmCallRelLen := j;
  for i := 0 to WasmFuncCount - 1 do
    if (i <> skip) and (WasmFuncCodeLen[i] > 0) then WasmFuncCodeOfs[i] := newOfs[i];
  for i := 0 to n - 1 do WasmCodePool[i] := tmp[i];
  WasmCodeLen := n;
end;

{ Seal the scratch body into the code pool for a function slot. }
procedure WasmBodyEnd(slot: Integer);
var i: Integer;
begin
  { A SLOT WRITTEN TWICE LOSES THE FIRST BODY, SILENTLY. Counted here rather
    than refused, because the number is the thing nobody has: this is a census
    probe for
    bug-a-wasm32-emits-a-separate-function-per-compileast-call-so-a-proc-built-in-two-calls-loses-a-body,
    and whether the right fix is a refusal or a rebuild of the body model
    depends on how much of the corpus does it. }
  if WasmFuncCodeLen[slot] > 0 then
  begin
    Inc(WasmSlotRewrites);
    if WasmSlotRewriteNames = '' then
      WasmSlotRewriteNames := WasmFuncName[slot]
    else if Length(WasmSlotRewriteNames) < 4000 then
      WasmSlotRewriteNames := WasmSlotRewriteNames + ' ' + WasmFuncName[slot];
  end;
  WasmFuncText[slot] := WFTStr;
  { Flush the per-body locals and names into the pools, recording THIS slot's
    offsets — so pool order follows body-COMPLETION order and a slot reserved
    earlier by a call is filled in correctly. }
  if (WasmLocalLen + WFLocLen > MAX_WASM_LOCALS) or
     (WasmVarNameLen + WFVarLen > MAX_WASM_VARNAMES) then WasmCompactPools(slot);
  if WasmLocalLen + WFLocLen > MAX_WASM_LOCALS then WasmFail('wasm: local pool full');
  if WasmVarNameLen + WFVarLen > MAX_WASM_VARNAMES then WasmFail('wasm: var-name pool full');
  WasmFuncLocOfs[slot] := WasmLocalLen;
  WasmFuncNLoc[slot] := WFLocLen;
  for i := 0 to WFLocLen - 1 do
  begin
    WasmLocalPool[WasmLocalLen] := WFLoc[i];
    Inc(WasmLocalLen);
  end;
  WasmFuncVarOfs[slot] := WasmVarNameLen;
  WasmFuncNVar[slot] := WFVarLen;
  for i := 0 to WFVarLen - 1 do
  begin
    WasmVarNames[WasmVarNameLen] := WFVar[i];
    Inc(WasmVarNameLen);
  end;
  if WasmCodeLen + WFBLen > MAX_WASM_CODE then WasmCompactCode(slot);
  if WasmCodeLen + WFBLen > MAX_WASM_CODE then WasmFail('wasm: code pool full');
  { Rebase this body's call relocations from WFB offsets to pool offsets
    BEFORE the bytes move, while WasmCodeLen still names where they land. }
  if WasmCallRelLen + WFCallLen > MAX_WASM_CALLREL then
    WasmFail('wasm: call-relocation table full');
  for i := 0 to WFCallLen - 1 do
  begin
    WasmCallRelPos[WasmCallRelLen] := WasmCodeLen + WFCallPos[i];
    WasmCallRelSlot[WasmCallRelLen] := WFCallSlot[i];
    WasmCallRelOwner[WasmCallRelLen] := slot;   { the caller, by construction }
    Inc(WasmCallRelLen);
  end;
  WFCallLen := 0;
  WasmFuncCodeOfs[slot] := WasmCodeLen;
  WasmFuncCodeLen[slot] := WFBLen;
  for i := 0 to WFBLen - 1 do
  begin
    WasmCodePool[WasmCodeLen] := WFB[i];
    Inc(WasmCodeLen);
  end;
  WFBLen := 0;
end;

{ ===== module output primitives ===== }

procedure WOutB(b: Byte);
begin
  if WBLen >= MAX_WASM_BYTES then WasmFail('wasm: module output too large');
  WB[WBLen] := b;
  Inc(WBLen);
end;

procedure WOutU32(v: Int64);
var x: Int64; b: Byte;
begin
  x := v;
  repeat
    b := Byte(x and $7F);
    x := x shr 7;
    if x <> 0 then b := b or $80;
    WOutB(b);
  until x = 0;
end;

{ Signed LEB128 into the module buffer. Pascal's shr on Int64 is LOGICAL, so
  the arithmetic shift the encoding needs is done by hand. }
procedure WOutS32(v: Int64);
var x: Int64; b: Byte; more: Boolean;
begin
  x := v;
  more := True;
  while more do
  begin
    b := Byte(x and $7F);
    x := x shr 7;
    if v < 0 then x := x or (Int64(-1) shl 57);
    if ((x = 0) and ((b and $40) = 0)) or ((x = -1) and ((b and $40) <> 0)) then
      more := False
    else
      b := b or $80;
    WOutB(b);
  end;
end;

procedure WOutBytes(const s: AnsiString);
var i: Integer;
begin
  for i := 1 to Length(s) do WOutB(Byte(s[i]));
end;

procedure WOutName(const s: AnsiString);
begin
  WOutU32(Length(s));
  WOutBytes(s);
end;

{ Write a 5-byte padded LEB128 placeholder and return its position. }
function WOutSizePlaceholder: Integer;
var i: Integer;
begin
  WOutSizePlaceholder := WBLen;
  for i := 1 to 5 do WOutB(0);
end;

{ Patch a placeholder with `size`, keeping the full 5 bytes. Non-minimal but
  legal, and it is what removes the need for a section-sized scratch buffer. }
procedure WPatchSize(pos, size: Integer);
var i: Integer; x: Int64; b: Byte;
begin
  x := size;
  for i := 0 to 4 do
  begin
    b := Byte(x and $7F);
    x := x shr 7;
    if i < 4 then b := b or $80;
    WB[pos + i] := b;
  end;
end;

{ ===== section emission ===== }

procedure WasmEmitTypeSection;
var i, j, p: Integer;
begin
  if WasmTypeCount = 0 then Exit;
  WOutB(WSEC_TYPE);
  p := WOutSizePlaceholder;
  WOutU32(WasmTypeCount);
  for i := 0 to WasmTypeCount - 1 do
  begin
    WOutB($60);                       { func type }
    WOutU32(WasmTypeNPar[i]);
    for j := 0 to WasmTypeNPar[i] - 1 do WOutB(WasmSigPool[WasmTypeParOfs[i] + j]);
    WOutU32(WasmTypeNRes[i]);
    for j := 0 to WasmTypeNRes[i] - 1 do WOutB(WasmSigPool[WasmTypeResOfs[i] + j]);
  end;
  WPatchSize(p, WBLen - p - 5);
end;

procedure WasmEmitImportSection;
var i, p: Integer;
begin
  if WasmImpCount = 0 then Exit;
  WOutB(WSEC_IMPORT);
  p := WOutSizePlaceholder;
  WOutU32(WasmImpCount);
  for i := 0 to WasmImpCount - 1 do
  begin
    WOutName(WasmImpModule[i]);
    WOutName(WasmImpName[i]);
    WOutB(Byte(WasmImpKind[i]));
    if WasmImpKind[i] = WEK_FUNC then
      WOutU32(WasmImpType[i])
    else
      WasmFail('wasm: only function imports are supported in v1');
  end;
  WPatchSize(p, WBLen - p - 5);
end;

procedure WasmEmitFuncSection;
var i, p: Integer;
begin
  if WasmLiveFuncCount = 0 then Exit;
  WOutB(WSEC_FUNC);
  p := WOutSizePlaceholder;
  WOutU32(WasmLiveFuncCount);
  { ascending slot order, survivors only -- the same order WasmSlotNew numbers
    them in, and the same order WasmEmitCodeSection walks }
  for i := 0 to WasmFuncCount - 1 do
    if WasmSlotSurvives(i) then WOutU32(WasmFuncType[i]);
  WPatchSize(p, WBLen - p - 5);
end;

procedure WasmEmitMemorySection;
var p: Integer;
begin
  if not WasmMemPresent then Exit;
  WOutB(WSEC_MEM);
  p := WOutSizePlaceholder;
  WOutU32(1);
  if WasmMemMax >= 0 then
  begin
    WOutB(1);                       { limits: min and max }
    WOutU32(WasmMemMin);
    WOutU32(WasmMemMax);
  end
  else
  begin
    WOutB(0);                       { limits: min only }
    WOutU32(WasmMemMin);
  end;
  WPatchSize(p, WBLen - p - 5);
end;

{ Set the address the data segment loads at, and drop whatever was staged. }
procedure WasmDataSegReset(base: Integer);
begin
  WasmDataSegLen := 0;
  WasmDataSegBase := base;
end;

procedure WasmDataSegByte(b: Byte);
var n: Integer;
begin
  if WasmDataSegLen >= WasmDataSegCap then
  begin
    if WasmDataSegCap = 0 then n := 4096 else n := WasmDataSegCap * 2;
    SetLength(WasmDataSeg, n);
    WasmDataSegCap := n;
  end;
  WasmDataSeg[WasmDataSegLen] := b;
  Inc(WasmDataSegLen);
end;

procedure WasmEmitGlobalSection;
var i, p: Integer;
begin
  if WasmGlobCount = 0 then Exit;
  WOutB(WSEC_GLOBAL);
  p := WOutSizePlaceholder;
  WOutU32(WasmGlobCount);
  for i := 0 to WasmGlobCount - 1 do
  begin
    WOutB(WasmGlobType[i]);
    if WasmGlobMut[i] then WOutB(1) else WOutB(0);
    { init expr — a single typed constant, then end }
    if WasmGlobType[i] = WT_I64 then
      WOutB(WOP_I64_CONST)
    else
      WOutB(WOP_I32_CONST);
    WOutS32(WasmGlobInit[i]);
    WOutB(WOP_END);
  end;
  WPatchSize(p, WBLen - p - 5);
end;

{ The wasm index an export entry names. Function exports store a SLOT (see
  WasmIndexOfSlot); every other kind's index space has no imports in front of
  it. Both the binary emitter and the .wat oracle read it from here, so the two
  cannot disagree about the one thing the oracle exists to check. }
function WasmExportIndex(i: Integer): Integer;
begin
  if WasmExpKind[i] = WEK_FUNC then WasmExportIndex := WasmIndexOfSlot(WasmExpIdx[i])
  else WasmExportIndex := WasmExpIdx[i];
end;

procedure WasmEmitExportSection;
var i, p: Integer;
begin
  if WasmLiveExpCount = 0 then Exit;
  WOutB(WSEC_EXPORT);
  p := WOutSizePlaceholder;
  WOutU32(WasmLiveExpCount);
  for i := 0 to WasmExpCount - 1 do
  begin
    { an export of a dropped function goes with it; everything else -- the
      memory, the `sp` global -- is untouched by --dce }
    if (WasmExpKind[i] = WEK_FUNC) and not WasmSlotSurvives(WasmExpIdx[i]) then
      continue;
    WOutName(WasmExpName[i]);
    WOutB(Byte(WasmExpKind[i]));
    WOutU32(WasmExportIndex(i));
  end;
  WPatchSize(p, WBLen - p - 5);
end;

{ The code section. Each entry is size(locals + body); the locals vector is
  run-length compressed from the flat per-local pool. }

{ Close the function index space: every recorded `call` placeholder becomes
  WasmImpFuncCount + slot. Must run after the last import is registered and
  before the code section is written; WasmEmitModule is the only caller. }
procedure WasmPatchCalls;
var i, j, pos: Integer; x: Int64; b: Byte;
begin
  for i := 0 to WasmCallRelLen - 1 do
  begin
    { A relocation inside a body --dce dropped names a callee that may also
      have been dropped, and its bytes are not emitted either way. Patching it
      would ask WasmIndexOfSlot for the index of a function that is not in the
      module, which is the one thing that refuses rather than answering.

      This is the second thing WasmCallRelOwner pays for. It was recorded so
      the call GRAPH could be built without attributing sites to bodies by
      address; it turns out to be the only way to tell, here, whether a
      relocation still belongs to anything. }
    if not WasmSlotSurvives(WasmCallRelOwner[i]) then continue;
    pos := WasmCallRelPos[i];
    x := WasmIndexOfSlot(WasmCallRelSlot[i]);
    for j := 0 to 4 do
    begin
      b := Byte(x and $7F);
      x := x shr 7;
      if j < 4 then b := b or $80;
      WasmCodePool[pos + j] := b;
    end;
  end;
end;

procedure WasmEmitCodeSection;
var i, j, p, bp, runStart, groups: Integer; vt: Byte;
begin
  if WasmLiveFuncCount = 0 then Exit;
  WOutB(WSEC_CODE);
  p := WOutSizePlaceholder;
  WOutU32(WasmLiveFuncCount);
  for i := 0 to WasmFuncCount - 1 do
  begin
    { ascending slot order, survivors only -- positionally parallel to the
      function section, which walks the same order and skips the same slots }
    if not WasmSlotSurvives(i) then continue;
    bp := WOutSizePlaceholder;
    { count run-length groups first — the vector needs its length up front }
    groups := 0; j := 0;
    while j < WasmFuncNLoc[i] do
    begin
      vt := WasmLocalPool[WasmFuncLocOfs[i] + j];
      runStart := j;
      while (j < WasmFuncNLoc[i]) and
            (WasmLocalPool[WasmFuncLocOfs[i] + j] = vt) do Inc(j);
      if j > runStart then Inc(groups);
    end;
    WOutU32(groups);
    j := 0;
    while j < WasmFuncNLoc[i] do
    begin
      vt := WasmLocalPool[WasmFuncLocOfs[i] + j];
      runStart := j;
      while (j < WasmFuncNLoc[i]) and
            (WasmLocalPool[WasmFuncLocOfs[i] + j] = vt) do Inc(j);
      WOutU32(j - runStart);
      WOutB(vt);
    end;
    for j := 0 to WasmFuncCodeLen[i] - 1 do
      WOutB(WasmCodePool[WasmFuncCodeOfs[i] + j]);
    WPatchSize(bp, WBLen - bp - 5);
  end;
  WPatchSize(p, WBLen - p - 5);
end;

{ Put a function in the table and return its TABLE index. Takes the function's
  SLOT, not its wasm index — see WasmIndexOfSlot. Table slot 0 stays null, so
  the first entry is index 1 and a zero read out of a VMT slot or a procedural
  variable is unambiguously "no function". }
function WasmTableAdd(slot: Integer): Integer;
begin
  if WasmTabCount >= MAX_WASM_FUNCS then WasmFail('wasm: function table full');
  WasmTabElem[WasmTabCount] := slot;
  Inc(WasmTabCount);
  WasmTableAdd := WasmTabCount;      { = index, since slot 0 is reserved }
end;

procedure WasmEmitTableSection;
var p: Integer;
begin
  if WasmTabCount = 0 then Exit;
  WOutB(WSEC_TABLE);
  { Placeholder-and-patch like every other section here. Computing the length
    by hand looks safe for a payload this small and is not: the count is a
    variable-length LEB, so the arithmetic is wrong for every module with more
    than 127 table entries and right for every test small enough to write by
    hand. }
  p := WOutSizePlaceholder;
  WOutU32(1);                    { one table }
  WOutB($70);                    { funcref }
  WOutB($00);                    { limits: min only }
  WOutU32(WasmTabCount + 1);     { +1 for the reserved null slot }
  WPatchSize(p, WBLen - p - 5);
end;

{ The element section: one active segment at table offset 1. }
procedure WasmEmitElemSection;
var i, p: Integer;
begin
  if WasmTabCount = 0 then Exit;
  WOutB(WSEC_ELEM);
  p := WOutSizePlaceholder;
  WOutU32(1);                    { one segment }
  WOutU32(0);                    { table index 0 }
  WOutB(WOP_I32_CONST);
  WOutS32(1);                    { offset — slot 0 stays null }
  WOutB(WOP_END);
  WOutU32(WasmTabCount);
  { WasmTabElem holds SLOTS; the index space closes here. }
  for i := 0 to WasmTabCount - 1 do WOutU32(WasmIndexOfSlot(WasmTabElem[i]));
  WPatchSize(p, WBLen - p - 5);
end;

{ The data section. One ACTIVE segment: memory index 0, an `i32.const` offset
  expression, then the raw bytes. Active rather than passive because a passive
  segment needs `memory.init` from bulk-memory and an explicit start function to
  run it -- a runtime dependency for something the engine can do at
  instantiation for free. }
procedure WasmEmitDataSection;
var i, p: Integer;
begin
  if WasmDataSegLen = 0 then Exit;
  WOutB(WSEC_DATA);
  p := WOutSizePlaceholder;
  WOutU32(1);                  { one segment }
  WOutU32(0);                  { memory index 0 -- the MVP's only memory }
  WOutB(WOP_I32_CONST);
  WOutS32(WasmDataSegBase);
  WOutB(WOP_END);
  WOutU32(WasmDataSegLen);
  for i := 0 to WasmDataSegLen - 1 do WOutB(WasmDataSeg[i]);
  WPatchSize(p, WBLen - p - 5);
end;

{ ===== the whole module ===== }

procedure WasmEmitModule;
begin
  WBLen := 0;
  WOutB($00); WOutB($61); WOutB($73); WOutB($6D);   { \0asm }
  WOutB($01); WOutB($00); WOutB($00); WOutB($00);   { version 1 }
  { Section ORDER is normative — a validator rejects them out of order. }
  WasmEmitTypeSection;
  WasmEmitImportSection;
  WasmEmitFuncSection;
  WasmEmitTableSection;
  WasmEmitMemorySection;
  WasmEmitGlobalSection;
  WasmEmitExportSection;
  WasmEmitElemSection;
  WasmPatchCalls;
  WasmEmitCodeSection;
  WasmEmitDataSection;
end;

{ Binary output goes through the house sysopen/syswrite/sysfchmod/sysclose
  intrinsics, the same path writeELF uses — the dialect has no untyped `file`
  and no BlockWrite. They are compiler INTRINSICS (tkSysOpen &c), not library
  functions, so they are reachable from a standalone program too, which is what
  lets this file be exercised without being included into compiler.pas.
  A .wasm is not executable, so it is chmod 0644 rather than writeELF's 0755. }
procedure WasmSaveModule(const path: AnsiString);
var f, n: Integer; p: AnsiString;
begin
  WasmEmitModule;
  p := path;
  f := OutOpen(p);        { O_WRONLY | O_CREAT | O_TRUNC }
  if f < 0 then WasmFail('wasm: cannot open ' + path + ' for writing');
  if WBLen > 0 then
  begin
    n := syswrite(f, WB[0], WBLen);
    if n <> WBLen then WasmFail('wasm: short write to ' + path);
  end;
  sysfchmod(f, 420);           { 0644 — a module is data, not an executable }
  sysclose(f);
end;

{ ===== the compiler-facing entry point =====

  Called from compiler.pas's output-writer dispatch, in place of the
  registration-era Error. It is deliberately GUARDED: with no codegen the
  module model is empty, and writing an empty-but-valid .wasm for a program
  that plainly has code would be a silently wrong output — the exact failure
  class this project treats as the expensive one. Until ir_codegen_wasm32.inc
  populates the model (Phase 2), every real program takes the Error branch, and
  it takes it for an accurate reason. }
{ `writeWasm` — the compiler's entry point into all of this — deliberately does
  NOT live here. It reports coverage first, and coverage is the backend's, so
  putting it here forced a `procedure WasmReportCoverage; forward;` whose body
  arrives in a file this one is not allowed to need. That forward compiled fine
  inside the compiler (where both files are included) and broke the ONE thing
  this file's independence exists for: test/wasm/wasmenc_selftest.pas includes
  wasmenc.inc alone, and an unresolved forward is a hard error there. It sat
  red for a while, because the harness piped the compile into `head` and a
  pipeline reports the LAST command's status.

  So the entry point is in ir_codegen_wasm32.inc, next to the report it calls,
  and this file is back to depending on nothing. }

