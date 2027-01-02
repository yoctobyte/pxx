{ SPDX-License-Identifier: MPL-2.0 }
const

  { block ids of one compilation (BlockParent): the compiler itself passed
    the old 32767 on 2026-12-09 }
  MAX_BLOCK_IDS = 131071;

  { 32 MB. Sized by MEASUREMENT, not by guess, TWICE -- and the second time the
    measurement that mattered was on a target nobody had compiled the compiler
    for. History, because both bumps were the same mistake at different scales:

      8 MB  -> 16 MB   compiler.pas emits 7415348 B at -O2/default, 7458182 at
                       -O1, 7561519 at -O3, 8394698 at -O0. Every level sat at
                       88-90% of the old cap and -O0 was over it by 6090 bytes:
                       a self-compile that failed at ONE -O level, which no gate
                       runs (bug-a-self-compile-at-o0-overflows-the-code-buffer).
      16 MB -> 32 MB   the cap was sized against x86-64 ALONE. Measured at HEAD,
                       `compiler.pas -dPXX_MANAGED_STRING`, one compiler, one
                       source, only --target differing:

                           x86-64     9316078 B     (55.5% of the old 16 MB cap)
                           i386      10902436 B     (65.0%)
                           aarch64   20446704 B     -- 121.9%, OVERFLOWED
                           arm32     21568956 B     -- 128.6%, OVERFLOWED

    aarch64 is 2.19x x86-64 and arm32 is 2.31x, and that is ORDINARY DENSITY for
    a fixed-width ISA against x86-64's variable-length encoding -- confirmed
    runaway-free on four unrelated programs whose ratios span only 2.27-2.34
    (hello, an inliner stress, a variant/class cross, a collections program).
    A concentration would have shown as one program well off that. None is.
    So the compiler needed just 1.80x to breach the cap and both 32-bit-pointer
    ARM targets are naturally past 2.1x: the cap did not shrink, the target list
    grew underneath it.

    ARM32 WAS ALSO BROKEN AND NOBODY HAD SAID SO. The ticket reported aarch64;
    arm32 is 1.1 MB WORSE and `make cross-bootstrap` builds both. It went
    unreported because that target overflows in the same place for the same
    reason, and nothing runs it -- see below.

    At 32 MB the worst target (arm32) sits at 64.3%, roughly where x86-64 sat
    under the old cap, so the headroom is now the same for the densest target
    rather than for the sparsest.

    THE COST IS NOTHING, and the note this replaces was wrong about that: it
    said "costs virtual BSS only", which was true when these were fixed arrays.
    Both are `array of` now -- Code[] doubles on demand in GrowCode and stops at
    MAX_CODE, and AsmDisProcAtPos is SetLength'd to the ACTUAL CodeLen. So the
    constant is a ceiling, not an allocation, and raising it costs zero bytes
    until a program actually emits them. Measured: BSS moved 76206356 ->
    76249388 across the bump, i.e. not with it.

    WHY IT ROTTED: `make cross-bootstrap` runs ONLY on a manual tag dispatch in
    release.yml, never per-commit (ci.yml is deliberately light -- no FPC, no
    QEMU, no cross targets). Nothing was red because nothing asked, while the
    website advertises ARM as supported. Making it per-commit is a real and
    larger question (it needs FPC and qemu, and costs minutes per push) and is
    deliberately NOT folded in here.
    bug-a-cross-bootstrap-aarch64-overflows-max-code }
  MAX_CODE      = 67108864;
  LOCAL_STR_CAP = 256;     { max string length for local/stack variables }
  { Longest C string copied into a FROZEN string slot. 255 and not
    LOCAL_STR_CAP: this mirrors PXXCStrToFrozen in builtin/builtinheap.pas,
    which riscv32 and xtensa call for the same construct and which stops at
    `len < 255`. The slot really does hold LOCAL_STR_CAP data bytes, so 255
    leaves one unused — but the two paths disagreeing by one byte would make a
    256-byte argv entry render differently per target, which is a cross-target
    divergence a differential run would later file as its own bug. One limit,
    shared, is worth more than the byte; raising BOTH to LOCAL_STR_CAP is a
    single follow-up rather than two independent ones.
    bug-a-x86-64-paramstr-expression-smashes-its-frozen-temp }
  FROZEN_CSTR_CAP = 255;
  DEFAULT_STR_CAP = 255;   { default capacity (max chars) for tyFixedString/tyShortString when no string[N] size given }
  { HISTORY, kept deliberately: MAX_STRS is gone (2026-09-06, the string table
    grows), and so is MAX_FIXUPS, but this paragraph records the measurement
    that raised MAX_STRS from 8192 to 65536 and it turned out to explain
    something the raise itself did not notice.

    Original note: 8192 was an outlier nobody had revisited; its neighbours were
    MAX_SYMS/MAX_FIXUPS 131072 and MAX_PROCS/MAX_USES_EDGES 16384, and it sat
    16x below the symbol table beside it with no comment justifying it. A
    csmith `--paranoid` program (seed 200056, 14125 lines) emits a pointer
    assertion with its own message text at every pointer operation, so its
    literal count scales with the PROGRAM rather than staying flat the way
    hand-written source does: 9426 distinct literals, 15% over the cap, refused
    with `string table overflow` naming line 2 of an injected unit. At 65536
    that program compiled in 2.7s and its checksum agreed with gcc.
    bug-a-string-table-cap-refuses-a-14k-line-c-program

    WHAT THE RAISE COULD NOT SEE, and the reason this is worth keeping: 8192 was
    reachable, and 65536 was NOT. Every string entry costs at least 40 bytes of
    Data, and MAX_DATA was 2 MB, so the table could never exceed ~52108 entries
    -- the new cap sat 13000 above anything Data could fund. The raise did not
    make the guard generous; it made it UNREACHABLE, and a guard that cannot
    fire is indistinguishable from one that has not fired yet. Raising a cap
    without checking the resource it is denominated in is how that happens, and
    nothing in the raise's own evidence would have shown it: the csmith program
    that motivated it needed 9426 entries, well inside both limits. }

  { ---- the STATIC managed-string block, built at compile time ----------------
    Mirrors the runtime header in compiler/builtin/builtinheap.pas
    ([meta:8][rc:8][len:8][data][nul], handle = base + 24). InternStr lays one
    of these down in front of every pooled literal, so a literal that has to
    become a managed AnsiString is an ADDRESS, not a call to
    AnsiStrFromLiteralAddr that allocates and copies the same bytes again on
    every evaluation (PXXStrFromLit was 9.28% of uforth's profile —
    bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython).

    These duplicate builtinheap.pas's constants rather than sharing them,
    because that file is COMPILED by this compiler, not included into it. The
    two copies are pinned together by test_static_string_literals: it asserts
    the runtime's view of a compile-time-built block (length, ASCII answer,
    copy-on-write) rather than the constants themselves, so a drift shows up as
    a wrong value and not as a silent agreement. }
  MSTR_HDR_SIZE        = 24;      { handle = block base + this }
  MSTR_KIND_LEGACY     = $0000;
  MSTR_FLAG_STATIC     = $0100;   { never freed, never appended in place }
  MSTR_FLAG_ASCII      = $0400;
  MSTR_FLAG_ASCII_KNOWN= $1000;
  { The refcount a static block is born with. It has to satisfy three things at
    once, and 2^30 is the smallest round number that does:
      > 1   so PXXStrUnique and the inlined SetLength fast path both take their
            copy-on-write arm and a literal can never be mutated in place;
      far from 0 so no amount of PXXStrDecRef ever reaches the free;
      inside 32 bits so the 32-bit targets, whose refcount word is four bytes,
            read the same value the 64-bit ones do. }
  MSTR_STATIC_RC       = $40000000;
  { Compiled units in one program, and the tables with a row for each. 256 was
    too few for nltk, and past it a unit was forgotten without a word: compiled
    again by the next import, its initialization not run. Now an error. }
  MAX_UNITS   = 2048;
  { VisCacheVis, which is indexed by a unit's NAME in Strs and cleared at every
    change of unit; past it the answer is looked up. }
  VIS_CACHE_UNITS = 256;
  { How deep `uses` may nest. ParseUnit recurses once per level, so this is a
    property of the SOURCE graph, not of the machine: FPC's own compiler,
    the deepest corpus here, reaches 14. Overflowing it must not abort a
    build, so the push degrades to "not tracked" -- which costs a cycle
    diagnosis at that depth and nothing else. }
  MAX_UNIT_LOAD_DEPTH = 64;
  { Parked implementation sections. DrainDeferredImpls compacts the table back
    to zero whenever nothing is outstanding, so this bounds the parks live AT
    ONE MOMENT rather than the parks a compile takes -- but the moment can be
    wide: FPC's compiler has 158 of its 207 units in cycles and a `uses` graph
    deep enough that many are open together. Sized for that with room, because
    a full table does not fail loudly -- DefImplPark declines and the unit gets
    the pre-fix error back. }
  MAX_DEFERRED_IMPLS  = 512;
  LAZY_UNIT_MAX       = 8;
  { The per-unit modes a deferred implementation replay must put back, indexed
    off slot * DEFIMPL_MODE_STRIDE. Booleans travel as 0/1. Named rather than
    numbered so a reader can see at the save site which slot is which; the
    stride is the count, and adding one means adding it in both helpers. }
  DEFIMPL_M_CASE       = 0;
  DEFIMPL_M_NESTED     = 1;
  DEFIMPL_M_DELPHI     = 2;
  DEFIMPL_M_PACKREC    = 3;
  DEFIMPL_M_PACKENUM   = 4;
  DEFIMPL_M_HMINUS     = 5;
  DEFIMPL_M_SCOPEDENUM = 6;
  DEFIMPL_M_QCHECKS    = 7;
  DEFIMPL_M_ASSERT     = 8;
  DEFIMPL_M_RCHECKS    = 9;
  DEFIMPL_M_NCHECKS    = 10;
  DEFIMPL_M_ICHECKS    = 11;
  DEFIMPL_M_INTFCOM    = 12;
  DEFIMPL_MODE_STRIDE  = 13;
  { Compile-time-only identity keys (see KeyStrs). Bounded by the compiled-unit
    count, which CompiledUnitFile already caps at 256; 1024 leaves headroom for
    the other key classes without pretending to be a general string table. }
  MAX_KEYS    = 1024;
  MAX_USES_EDGES = 16384;  { one slot per `uses X` clause parsed across the whole compile }
  MAX_SYMS    = 131072;
  { 65536: one nlohmann unit test (unit-class_parser, every basic_json
    instance's members and doctest's per-case routines) registers past
    20000 routines, and 16384 refused it with `too many procedures`.
    Procs is a fixed array of TProc (~3 KB each with its parameter slots):
    the raise reserves about 146 MB more BSS, untouched until used }
  MAX_PROCS   = 65536;
  { Pascal scope hiding: the compiling scope's rank, above every CompiledUnits
    position (which is bounded by that array's 256 slots). }
  HIDE_RANK_SELF = 100000;
  PY_MAX_NESTED_NAMES = 512;
  PY_MAX_NESTED = 8192;  { a lambda past it is left to the interpreter; queued nested defs per enclosing body (feature-nilpy-nested-defs); uforth registers ~100 native-word bodies in one setup function }
  PY_MAX_CAPS = 28;     { enclosing locals one nested def may capture; Bound[] in builtin/pyeval.pas has as many }
  PY_MAX_FWD = 512;     { names PyCollectCalleeCaps gathers, most of them no captures }
  PY_MAX_MODULE_BINDINGS = 32;  { module-level bindings of ONE name the field pre-pass will look at (PyModuleBindingsOf); a name rebound more often than this at module scope keeps the first 32 }
  { An AN_ARG whose value is a `*xs` operand SPLICED into a collecting callee's
    packing — `f(*xs)` where `f` itself declares `*args`. Rides ASTIVal, whose
    other meanings on an AN_ARG are 0 = positional, >0 = a parameter SLOT
    (bounded by MAX_PROC_PARAMS) and <0 = a **kwargs pair, so a value this far
    out is unambiguous. Read and cleared by PyPackStarArgs, which runs
    immediately after the argument loop that sets it, so the marker never
    outlives one call's parse. }
  PY_ARG_SPLICE = 1000000;
  PY_ARG_KWSPREAD = 1000001;  { `**mapping` into a callee collecting *args AND **kwargs }
  PROC_HASH_SIZE = 16384;  { FindProc hash buckets; power of two (mask below) }
  SYM_HASH_SIZE  = 65536;  { FindSym hash buckets; power of two }
  MAX_PROC_PARAMS = 160;  { a gtest Values(...) in LLVM takes 145 (measured: +60 MB, no time); amdgpu's display_mode_vba_*: CalculatePrefetchSchedule takes 64 (bug-c-a-function-with-more-than-32-parameters-is-refused) }
  MAX_INLINE_LOCALS = 8;   { max callee locals in a slice-2b (-O3) inline body }
  MAX_INLINE_REC_FIELDS = 4; { max fields in an inlinable RECORD result. 4 covers the double-double kernels (2) with headroom; a wider record is more copying than the removed call saves, and the cap keeps the per-field definite vector a fixed array. }
  MAX_INLINE_DEPTH = 3;    { -O3 re-inline budget: how many nested splice levels a
                             call may sit under and still expand. InliningActive
                             counts levels already open, so this permits levels
                             0..MAX_INLINE_DEPTH-1. It was the bare literal 2 in
                             the AN_CALL gate (one re-inline level) until
                             2026-09-05, when a depth-2 wrapper chain measured
                             2.87x for exactly one more level. It is ALSO the
                             termination proof for self-recursion -- a proc that
                             calls itself lowers as a real call once the budget
                             is spent -- so raising it raises the worst-case
                             splice nesting and the code size with it. }
  MAX_CALL_ARGS = 128;
  MAX_PARAM_DEPTHS = MAX_PROCS * MAX_PROC_PARAMS;
  MAX_CALLFIX = 131072;   { gcc's generated insn-output.cc: ~25000 function addresses in its tables }
  { CallFixAnchor value for a riscv32 site that is the eight-byte auipc+jalr
    pair while the target is in short-slot mode (Rv32ShortSlots): a backward
    call too far for one jal. -1 stays "no anchor"; offsets are >= 0. }
  CALLFIX_RV32_PAIR = -2;
  { Growth bases for the two relocation tables that scale with EMITTED CODE
    rather than with source size -- CallFix (every internal direct call) and
    CodeRef (every reference to a runtime stub). Both are dynamic and doubled
    on demand, so these are starting sizes, not ceilings: the self-host build
    needs ~300k of each and a hello-world needs a few hundred, and a fixed
    array sized for the former is 16 MB of BSS the latter never touches.
    feature-emission-size-dce, feature-dynamic-compiler-tables }
  CALLFIX_BASE = 8192;
  CODEREF_BASE = 8192;
  { "this xtensa slot is a short `j`, not a literal" -- see CodeRefAnchor. A
    distinct sentinel rather than -1 so that a slot recorded with NO form is
    still distinguishable from one recorded with the short form, and can be
    refused instead of guessed at. }
  CODEREF_ANCHOR_J     = -2;
  CODEREF_ANCHOR_CALL0 = -3;   { short CALL0, re-encoded in place }
  CODEREF_ANCHOR_CALL8 = -4;   { short CALL8, likewise -- the form is per SITE,
                                 chosen by the callee's own return instruction
                                 (RET vs RETW) and not by the ABI, which is why
                                 it cannot be recomputed at patch time }
  CODEREF_ANCHOR_RV32_JAL = -5; { riscv32: ONE four-byte jal, not the two-word
                                 slot. Sound because its target already exists
                                 when the site is written, so the site knows
                                 the jal reaches, and DCE only removes bytes:
                                 the distance never grows afterwards }
  { Distinct non-proc code targets (runtime stubs + the entry jump) one image
    can hold. Around 50 today; the pass refuses to run rather than truncate. }
  MAX_DCE_STUBS = 4096;
  { DceWhy codes -- the root KINDS DceRun installs, in the order it installs
    them, plus the two that are not roots at all. Reported by --dce-why. }
  DCE_WHY_UNSET    = 0;   { dead, or never marked }
  DCE_WHY_VMT      = 1;   { a VMT DISPATCH slot -- see MFK_* and the codes 14..17 }
  DCE_WHY_PROCADDR = 2;   { @proc taken in code no body owns -- a true root }
  DCE_WHY_IRAM     = 3;   { an IRAM call fixup (ESP) }
  DCE_WHY_INIT     = 4;   { a unit initialization section }
  DCE_WHY_ENTRY    = 5;   { an entry stub's hand-patched call }
  DCE_WHY_FINI     = 6;   { a finalization section }
  DCE_WHY_FINIRUN  = 7;   { the finalizer runner itself }
  DCE_WHY_EXPORT   = 8;   { --emit-obj: exported, so callers are outside }
  DCE_WHY_STUB     = 9;   { something jumps INTO this body's range }
  DCE_WHY_FREECODE = 10;  { called from code no body owns (entry, stubs, main) }
  DCE_WHY_CALL     = 11;  { called by DceVia[p] }
  DCE_WHY_PAEDGE   = 12;  { @proc taken INSIDE live body DceVia[p] -- not a root }
  { Added after PAEDGE, so the numbers are stable identifiers and no longer
    strictly the install order the comment above describes; this one installs
    beside IRAM, which is where it belongs -- both are "ESP, entered from
    outside the call graph". }
  DCE_WHY_VECTOR   = 13;  { an `interrupt;` body: hardware enters it, nothing calls it }
  { 14..17 SPLIT WHAT USED TO BE DCE_WHY_VMT, and the split is a MEASUREMENT
    and not a tidy-up. `vmt/rtti slot` was one bucket over FIVE unrelated
    mechanisms, because MethodFixups carries no kind and DceRun's root loop
    walked it undifferentiated. On the nilpy-c3 demo that bucket is 172,637 B
    over 149 bodies -- 21% of the live image -- and the ticket asking whether
    an unreferenced-CLASS criterion can reach any of it CANNOT BE ANSWERED
    FROM ONE NUMBER: a dispatch slot is reachable-if-instantiated, an RTTI
    property accessor is reachable-by-NAME through the streaming registry, and
    a NilPy signature word is per-PROC with no owning class even in principle.
    Those have different answers and were being added together.
    feature-a-unreferenced-class-rtti-keeps-every-method-alive }
  DCE_WHY_IMT      = 14;  { an interface method table slot -- dispatch, but in no VMT }
  DCE_WHY_RTTIPROP = 15;  { a published property's getter/setter in the RTTI blob }
  DCE_WHY_RTTIMETH = 16;  { a TMethInfo.Code word -- what NilPy's PyClassRefNew reflects `create` out of }
  DCE_WHY_PYSIG    = 17;  { a NilPy callable-signature Code word -- per-proc, never per-class }
  { THE HIGHEST CODE, AND IT IS A CONSTANT BECAUSE A LITERAL HERE SILENTLY ATE
    A WHOLE REASON FOR DAYS. DceReachReport sized its accumulator `array[0..12]`
    and filtered `DceWhy[i] <= 12` -- written when 12 was the top -- and
    DCE_WHY_VECTOR = 13 was added afterwards without touching either. An
    `interrupt;` body has therefore NEVER appeared in the per-reason table: not
    as a wrong number, as no row at all. Nothing errored, because the filter
    drops and the `total live` line is computed from liveB elsewhere, so the
    rows were never required to sum to it -- the one check that would have
    caught it was the one the format made unnecessary. Found 2026-09-22 when
    the four codes above vanished the same way and the sum was 190B against a
    pinned 89,597B. Anything that adds a code updates THIS and nothing else. }
  DCE_WHY_MAX      = 17;
  { Absolute BSS-address fixups in one emitted image. The SELF-HOST build under
    --threadsafe is the high-water mark — every global reference in the compiler's
    own code costs one — so this grows with the compiler and had been sitting just
    under the cap: two more parallel arrays' worth of references tipped it into
    "global fixup overflow", which reads as a mysterious failure in the LAST unit
    rather than as a capacity limit.

    Measured (bug-a-threadsafe-self-host-exceeds-max-globfix-by-121): the normal
    self-compile needs 45326 fixups, the --threadsafe one 65657 — the latter had
    crossed the old 65536 cap by 121, i.e. by 0.18%, so whichever commit added
    the last few globals took the blame for a capacity limit. Costs 16 bytes per
    slot of BSS RESERVATION, which is not resident: only touched pages reach RSS.

    The +45% that --threadsafe costs is itself unexplained and may be a fixup per
    TLS access that could be deduped — feature-a-why-threadsafe-needs-45pct-more-global-fixups. }
  { HISTORICAL: GlobFix is dynamic now (EmitGlobRef grows it) and this is no
    longer a cap -- kept because the note above is the record of what the cap
    cost. Do not reuse it as an index bound. }
  MAX_GLOBFIX = 262144;
  MAX_ASM_GLOBFIX = 4096;
  { GNU's own documented ceiling on inline-asm operands is 30. The four
    x86-64-reachable blocks in busybox's tls_sp_c32.c use 8 at most. }
  MAX_CASM_OPERANDS = 30;
  MAX_INLINE_ASM_LINES = 4096;
  MAX_INLINE_ASM_HOLES = 1024;
  MAX_EXTERNAL = 16384;
  MAX_ASM_OBJ_CALLFIX = 4096;   { .asm frontend -c: extern calls needing an R_X86_64_PLT32 relocation }
  MAX_ASM_GLOBALS = 64;         { .asm frontend: distinct `global <label>` declarations }
  { 262144: amdgpu's register headers define >100k macros in ONE translation
    unit (cik.c: 102079 under gcc -dM). 32768 failed 241 of the 2100 GPU-driver
    compiles. BSS only: untouched pages cost nothing.
    bug-cpp-too-many-c-macros-for-amdgpu-register-headers }
  MAX_CPREP_MACROS = 262144;
  CPREP_MACRO_HASH_SIZE = 131072;   { power of two; ~half-full at MAX macros }
  MAX_DECL_NAMES = 1024;  { comma-separated names in ONE var declaration group.
    Pascal has no such limit; this bound exists only because the two parsers
    collect the group into fixed-size local arrays. Cost of the bump: 12KB of
    parser stack per declaration GROUP, not per name.

    CORRECTED 2026-09-07. This comment used to justify the bump with
    "ParseFactorCore has 532 managed locals", taken from a perf ticket without
    checking what that number counted. Measured since: ParseFactorCore declares
    206 local NAMES (149 Integer, 20 Boolean, 19 TTypeKind, 14 AnsiString,
    3 Int64, 1 array), spread over ~110 declaration groups -- so no group of
    its comes anywhere near even the old 256, and it was never evidence for
    this constant. The 757 slots its epilogue releases are mostly compiler-
    minted unnamed temps, which are not declarations at all.

    The bump stands on the argument that does hold: the cap is an artefact of
    fixed-size parser arrays and not of the language, a 532-name group is
    legal Pascal that pxx rejected, and machine-generated sources reach it. }
  MAX_ARR_DIMS = 6;      { max dimensions of a fixed multidimensional array }

  { A record assignment where a CONTAINED field's type declares
    `class operator Copy` cannot be one bulk move: fpc 3.2.2 delegates that
    field entirely to the operator and copies everything else, and the operator
    sees the DESTINATION'S OLD VALUE on entry (measured -- a Copy body that
    assigns nothing leaves dst's own bytes, not the source's). So the copy is
    emitted as the byte ranges BETWEEN those fields plus one operator call each,
    and this caps how many such fields one record may have before the emitter
    falls back to yesterday's single bulk move.
    bug-a-a-whole-record-assignment-does-not-run-a-contained-fields-copy-operator }
  REC_COPY_HOLE_MAX = 256;
  { The same operator, reached through a whole-ARRAY assignment, which is a
    SECOND site and a second mechanism: `d := s` is one block copy and never
    enters the per-element assign path, so even a non-nested element with its
    own Copy is skipped. There is no runtime helper to loop through -- what runs
    per element is a USER procedure and the layout descriptor carries no
    operators -- so the elements are UNROLLED, and this caps the number of
    operator calls one assignment may expand to.

    OVER THE CAP THE COPY FALLS BACK TO THE BYTE COPY, which is the defect this
    exists to fix, so IRArrayElemCopyOps WARNS at the site rather than letting
    the cliff be silent -- the same trade REC_CMP_UNROLL_MAX's site makes.
    A BUDGET, not a measured boundary: 64 matches REC_CMP_UNROLL_MAX, whose own
    sweep found no knee.
    bug-a-a-whole-record-assignment-does-not-run-a-contained-fields-copy-operator }
  REC_COPY_UNROLL_MAX = 64;
  { Record `=` is expanded into one comparison per scalar leaf (ir.inc,
    RecordFieldwiseCmpLeaves). An ARRAY member is unrolled, so a record can ask
    for arbitrarily many; above this the whole record falls back to the old
    one-word compare, and IRRecordCmpExpandable WARNS at the site because that
    fallback answers WRONG for records differing past the first word.

    THE SWEEP FOUND NO KNEE, so this is a BUDGET and not a measured boundary,
    and saying so is the point. Measured 2026-09-07 on x86-64 at the default
    -O, 20 comparison sites per build to clear the 4096-byte page quantum that
    `code=` reports in: 55 bytes of emitted code per leaf, flat from 100 leaves
    to 1280 (51.2 / 51.2 / 51.2 / 57.6 / 55.3 B/leaf). Linear with no point
    where it stops costing, so no element count is the "right" one -- 64 leaves
    is ~3.5KB per comparison site, which covers the shapes that actually occur
    (a 16-char name array, a 4x4 matrix, an array of small records) without
    letting one `=` on `array[0..65535] of Byte` emit 3.6MB.

    An earlier version of that sweep read .text out of --emit-obj objects and
    reported 64 bytes for EVERY element count: the exported symbol was the only
    thing emitted, so the number could not move. The rows above are from
    executables, where it does.

    Raising this is not the fix for the over-cap case. The right shape is a
    byte-compare over any contiguous PADDING-FREE run (an array of a scalar has
    no interior padding, which is what makes it safe there and unsafe for a
    whole record), which is O(1) code and needs a PXXMemCmp that does not exist
    yet. bug-a-record-equality-still-compares-one-word-when-a-member-is-an-array }
  REC_CMP_UNROLL_MAX = 64;
  { how many RECOVERED diagnostics are printed before the compiler gives up. A
    file whose first error cascades produces noise, not information, past a
    handful. feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
  MAX_REPORTED_ERRORS = 20;
  { How many levels of NESTED brace comment the lexer remembers an open line
    for, so `unterminated comment` can name the INNERMOST unclosed open-brace rather
    than the outermost -- the outermost being the one line the author certainly
    got right. Deeper than this the report falls back to the outer line, which
    is the old behaviour and never worse than it.
    bug-p-a-brace-in-comment-prose-reports-the-wrong-line-and-sometimes-the-wrong-file }
  MAX_COMMENT_NEST_REPORTED = 32;
  { The widest OpConvSourceRank a USE site accepts -- an integer reaching a float
    parameter, the last rank there is. A declaration-time duplicate check passes 0
    (exact source kind) instead. }
  OPCONV_RANK_MAX = 3;
  MAX_PENDING_INITS = 16384;  { constant global-var initializer assignments }
  MAX_LOCAL_INITS   = 4096;   { routine-local typed-const initializer assignments }
  { PendingInitElem / LocalInitElem carry an initializer element's array INDEX,
    and a Pascal array index can be NEGATIVE (`array[-2..2] of Integer`). So the
    "this is not an element" markers must live OUTSIDE the value space. They did
    not: the emitters asked `Elem >= 0`, so every element with a negative index
    built no index node at all and was assigned to the array's BASE — `(10, 20,
    30, 40, 50)` on `array[-2..2]` stored 20 at slot 0, nothing at slot 1, and
    the rest correctly. A low bound of -1 hid it, because there the one
    misplaced element lands where it belonged.
    bug-p-typed-const-array-with-a-negative-low-bound-writes-to-its-base }
  PI_ELEM_NONE      = -2000000000;   { scalar target: no array index }
  PI_ELEM_ADDRG     = -2000000001;   { address-of-global pointer init (C) }
  MAX_CPREP_PARAMS = 131072;
  MAX_CPREP_CONDS = 256;
  MAX_CPREP_INCLUDES = 128;
  { crtl impls pulled per compile, and the queue of pulls waiting for the
    outermost header to finish. 44 impls exist today; the old bound was
    MAX_C_INCLUDE_DIRS = 64, which is a limit on `-I' roots and had nothing to
    do with this. }
  MAX_CRTL_PULLS = 512;
  MAX_C_INCLUDE_DIRS = 256;   { user `-I` C include search roots; an ESP-IDF translation unit passes 81 }
  MAX_C_SYS_INCLUDE_DIRS = 64; { host system `<>` fallback roots — the tier-4 table BuildCSysIncludeDirs fills (feature-dynamic-include-paths-config). Was sixteen copy-pasted blocks in cpreproc.inc, two of them naming a hardcoded gcc/clang VERSION that had already gone stale. }
  MAX_PXXLIB_CACHE   = 64;   { directories remembered by the pxxlib.cfg walk }
  MAX_UNIT_ALIAS     = 64;   { `unitalias` rows across all pxxlib.cfg manifests }
  MAX_PAS_UNIT_DIRS  = 256;   { user `-Fu`/`-I` Pascal unit search roots; an ESP-IDF header import needs the IDF TU's 81 -I }
  MAX_DIR_SEEN       = 64;
  MAX_DIRENT         = 4096;  { entries one PxxListDir scan reports; lib/rtl is 109 }
  { The compiler's own GENERATION number, tracking the pinned-stable line. ONE
    owner: the {$IF} preset PXX_VERSION (lexer.inc) and `pxx --version` both read
    it here, so the number cannot drift between what a program tests for and what
    the binary reports. feature-toolchain-cli-ux }
  PXX_GENERATION     = 26;
  { expansion levels: deep macro nesting (gcc insn-extract.cc's ten XEXP
    deep, each XEXP two levels through RTL_CHECK2) needed past 32 }
  CP_MAX_EXPAND_LEVEL = 160;
  { levels * stride (CPREP_ARGS_PER_LEVEL, below): argBase reaches
    (level + 1) * stride }
  MAX_CPREP_ARGS = (CP_MAX_EXPAND_LEVEL + 2) * 512;
  { Argument slots RESERVED PER EXPANSION LEVEL in CPArgStart/CPArgEnd -- the
    stride, not the array size, and it is the real limit on how many arguments
    one macro invocation may have. It was 16, which C99 5.2.4.1 puts at an
    eighth of the 127 a conforming implementation must accept: busybox's
    coreutils/factor.c calls a 20-argument macro from inside another
    20-argument macro, and the excess arguments were silently NOT SPLIT -- so
    the expansion came out malformed and the compiler either reported a stray
    token far away or spun. MAX_CPREP_ARGS bounds levels * stride; the deepest
    level is 16 (CPTempStr16), so 17 * 128 = 2176 fits with room over.
    bug-c-a-macro-call-with-more-than-16-arguments-is-silently-mis-expanded }
  { 512 since 2026-11-14: toybox's ps.c calls TAGGED_ARRAY with ~245 arguments
    (every brace initialiser's commas split at the macro level). gcc has no
    cap. 17 levels * 512 = 8704, inside MAX_CPREP_ARGS. }
  CPREP_ARGS_PER_LEVEL = 512;
  STRING_CAP  = 8388608;      { 8 MB }
  { the token character pool (TokChars): its own size since gcc's generated
    insn-output.cc lowers to C whose token text passes 8 MB }
  { the ceiling, 1 GB: the pool (TokChars) starts at TOKCHAR_INIT and grows
    by half (TokCharFits). llvm OpenMPDecompositionTest.cpp's C has 98 MB of
    distinct mangled names (std::variant over ~100 alternatives), after the
    C lexer shares repeated long identifiers (CLexIdFind); 568 MB without. }
  TOKCHAR_CAP = 1073741824;
  TOKCHAR_INIT = 16777216;   { 16 MB: at least STRING_CAP, the bounce-buffer uses }
  MAX_TOKENS  = 2097152;
  { "No bound" for a TOKEN INDEX — MainProgramTokCount before the main program's
    extent is known, DbgMainTokEnd when every token is still main-file. It used
    to be spelled MAX_TOKENS, which worked only while that was a real ceiling;
    the token arrays are dynamic now and sqlite's amalgamation already reaches
    2 M, so the "unreachable" sentinel became one large translation unit away
    from being a real count — read as "unset" or as "these tokens belong to a
    unit", both silently.
    bug-a-dynamic-tables-left-their-fixed-size-shadows-behind }
  TOK_UNBOUNDED = 2147483647;   { High(Integer): no token index can reach it }
  MAX_UNIT_ALIASES = 1024;  { unit aliases: `import x as y`, and every shim substitution }
  MAX_AST     = 524288;   { legacy sizing constant; the AST arrays are now dynamic }
  { LOW slice of the (now dynamic) AST pool reserved for retained inline-routine
    bodies (feature-inline-routines). AllocInlineNode fills [0..INLINE_AST_RESERVE)
    and it is NOT cleared by the per-proc reset; per-proc AllocNode fills
    [INLINE_AST_RESERVE..) and grows the arrays on demand. Was a fixed TOP reserve
    that hard-capped one function's node count (feature-dynamic-compiler-tables). }
  INLINE_AST_RESERVE = 8192;
  { Xtensa forward-jump relaxation: emit the body, widen the slots that did not
    reach, emit again. A widened slot can push another one out of reach, so a long
    body with many branches near the limit takes several passes (a random
    program needed more than four). Slots only ever widen, so it settles; the
    cap is a guard. See IREmitMachineCodeXtensa. }
  XT_MAX_RELAX_PASSES = 60;
  MAX_IR      = 262144;   { bumped from 131072: a large single function (generated
                            amalgamations, big checksums) could overflow the fixed IR
                            arrays and be rejected with 'IR overflow'. Byte-identical-safe
                            — the compiler's own bodies stay well under the cap, so unused
                            slots don't change emitted code. See
                            bug-pascal-ir-node-hard-limit-max-ir (proper fix = dynamic). }
  MAX_STACK_FRAME_SIZE = 1048576; { default --max-stack-frame threshold: warn when a
                                    routine's stack frame exceeds 1 MB. Locals live on
                                    the stack (~8 MB total, shared by the whole call
                                    chain); a single fat frame risks overflow as a
                                    runtime SIGSEGV (e.g. the FPC-seed 8 MB-local bug,
                                    project_fpc_seed_segfault_done). 0 disables. }
  MAX_OPEN_ARRAY_STACK_TEMP = 65536; { bug-const-open-array-param-stack-copies-caller-frame:
                                    a fixed array passed to an `array of T` open-array
                                    parameter needs a `[len:8][data]`-shaped temp built
                                    in the CALLER's frame. Below this size (64 KB) it's
                                    a frame/BSS-local buffer (fast, auto-frees, proven
                                    correct/leak-free) same as always; above it, a
                                    managed heap dyn-array temp instead (bounded, never
                                    grows the caller's frame regardless of the source
                                    array's size, released automatically at scope exit).
                                    The compiler's own source never crosses this
                                    threshold, so self-host/cross-bootstrap never
                                    exercise the heap path — it's addressable only by
                                    user code hitting the large-array shape. }
  MAX_DWARF      = 33554432;  { DWARF -g: CEILING on .debug_* content, not an allocation --
                                DbgBuf grows on demand like Code. Was a fixed 1 MiB array, which
                                `-g -O2` on compiler.pas exceeded outright:
                                bug-a-g-with-o2-or-o3-overflows-the-dwarf-buffer-on-compiler-pas }
  MAX_DWARF_ROWS = 131072;    { DWARF -g: (code-offset, line) rows for the .debug_line program }
  MAX_DBG_FILES  = 256;       { DWARF -g: distinct source files in the line table }
  MAX_DBG_RANGES = 65536;     { DWARF -g: token ranges mapping onto those files (C headers interleave) }
  MAX_DBG_VARS   = 16384;     { DWARF -g: snapshotted params/locals/globals (Tier 3) }
  MAX_DBG_TYPES  = 4096;      { DWARF -g: distinct type DIEs }
  MAX_LOOP_FIXUPS = 256;
  MAX_GOTO_LABELS = 2048; { was 64 — a stackless generator burns ~1 label per
                            yield + 2-3 per flattened if/while/for/case; chess's
                            GenMoves alone needs several hundred }
  MAX_IR_SEQ_SPINE = 1048576;   { statement slots for IRLowerAST's iterative sequence
                                  lowering — see IRSeqSpine. 4 MB of BSS against a
                                  compiler that already reserves 162 MB, and it buys a
                                  DIAGNOSTIC where the recursive version segfaulted. }
  MAX_DECL_ITEMS = 32768;       { top-level subroutine items recorded by the declaration pre-scan }
  MAX_EXPORTS = 1024;           { `exports` names in one library; FPC ships .so with hundreds }
  MAX_PAS_DEFINES = 1024;       { jedi.inc-grade compatibility headers define hundreds }
  MAX_C_CMD_DEFINES = 256;      { C `-D`/`-U` command-line predefines }
  MAX_C_CMD_INCLUDES = 32;      { C `-include <file>` forced includes }
  MAX_PAS_DEFINE_CHARS = 32768;
  MAX_PAS_CONDS = 64;
  { How many `{$PYSTAR}` markers one compilation may carry. Sized for the RTL
    shims that present a Python `*args` surface, with the overflow reported
    rather than dropped -- a dropped marker compiles to the OLD lowering, which
    is a wrong-arity run-time failure and not a message. }
  MAX_PAS_PYSTAR = 256;
  MAX_INC_DEPTH = 32;   { ExpandIncludes recursion brake; FPC's own limit is 16 }
  { Consecutive pause-loop iterations with the lock HELD before the --threadsafe
    heap lock calls itself deadlocked (EmitHeapLockSlowStub, ir_codegen.inc).
    The counter RESETS every time the waiter observes the lock free, so what it
    measures is not elapsed time but "how long has the holder been off the CPU".
    A permanently-off-CPU holder is the deadlock this exists to name -- a signal
    handler that allocates while the interrupted flow held the lock
    (bug-a-the-threadsafe-allocator-is-not-async-signal-safe).

    MEASURED, and the measurement CORRECTED the reasoning that preceded it.
    "Ordinary contention never approaches this" is wrong: a holder preempted
    mid-allocation is off the CPU for a scheduler quantum, and every waiter
    counts that quantum out at pause speed. On frankA (12 cores), 12 threads in
    a bare GetMem/FreeMem loop with `-dPXX_NO_HEAP_MAG` -- so every allocation
    reaches this lock -- FALSELY diagnose at 2^18 (5 runs of 5) and run clean at
    2^20 (3 of 3). The true legitimate maximum on that box is between the two.

    $10000000 is 2^28: 1024x above the highest limit that produced a false
    positive. Checked at that value with 64 threads on 12 cores, magazine off
    and on, 5 and 3 runs: clean, all 64 workers finishing every time. The margin
    is against a LONGER stall than a quantum (a heavily oversubscribed box, a
    VM steal window), not against more contention -- more contention does not
    move this number, a longer stall does. Re-measure on a box whose pause
    latency differs by more than an order of magnitude. }
  HEAP_LOCK_SPIN_LIMIT = $10000000;
  SIG_ALTSTACK_SIZE = 32768;   { alt-stack bytes. Linux MINSIGSTKSZ is 2048 and SIGSTKSZ 8192, but both are advisory floors that grew with the register file (AVX-512 pushes the kernel's signal frame past the old constants).
    RESERVED IFF A RUNTIME IS EMITTED, and this comment said the opposite until
    2026-09-22. It claimed EnsureSignalBss allocated this unconditionally,
    --no-signals included, so that a target whose BSS is SRAM paid 32768 bytes in
    every image. That was true when written and stopped being true at
    `16ebf18ce` (2026-09-18), which moved the storage OUT of EnsureSignalBss into
    its own EnsureSignalAltStack -- called only from EmitSignalRuntimeForTarget,
    past `if NoSignals then Exit` and under TargetHasSignalRuntime. So this
    paragraph named a function that no longer holds the allocation and a cost
    nobody pays, on the constant everyone greps first.

    MEASURED AT HEAD 2026-09-22 by halving this constant and rebuilding, because
    a plain-vs---no-signals delta of 0 cannot tell "not allocated" from
    "allocated on both arms" -- the expected value collides with the failure
    value, so only a differential in the CONSTANT separates them. Pascal hello,
    bss bytes at 32768 -> 16384:

      bare esp32c3 / esp32s3   66808 -> 66808   delta 0  (no runtime, no reservation)
      hosted x86-64 --no-signals 2532 ->  2532   delta 0
      hosted x86-64 plain       35324 -> 18940   delta 16384

    Where it IS paid it is genuinely live: the program entry installs dispatch
    for SIGINT(2) and SIGTERM(15), and the emitter registers this buffer with
    sigaltstack(2). So sizing it per target is hosted-only tuning of a facility
    in use -- not dead weight, and not an ESP SRAM cost.
    bug-a-the-signal-alt-stack-is-32768-bytes-of-unconditional-bss (pieces 1 and
    3 done; the TITLE's "unconditional" is now false and the ticket says so). }
  SPECIAL_IN  = 999;

  MAX_UCLS_FLAT   = 1024;  { (class, flattened base) rows -- see UClsFlatOwner }
  MAX_PYRD_CLS = 4096;    { Nil Python: classes and class attributes in the redeclaration table }
  MAX_PYRD_AT  = 16384;
  MAX_UCLASS      = 16384;  { user-defined class/record slots (incl. imported C structs) }
  { TObject's root virtuals occupy FIXED leading VMT slots in EVERY class, so a
    receiver whose STATIC type is TObject — which has no class row of its own —
    can still dispatch to the dynamic class's override through a slot number
    known at compile time. FPC's set, in FPC's order. A class's own virtuals
    start at RootVMTSlotCount, which is 0 under --compact-classes.
    decide-tobject-root-methods-dispatch-model, option C. }
  ROOT_VMT_DESTROY     = 0;
  ROOT_VMT_EQUALS      = 1;
  ROOT_VMT_GETHASHCODE = 2;
  ROOT_VMT_TOSTRING    = 3;
  ROOT_VMT_SLOTS       = 4;
  MAX_UFIELD      = 262144; { field slots across all user classes/records }
  MAX_UMETH       = 8192;  { method slots across all user classes }
  MAX_IMT         = 4096;   { per-(class,interface) interface method tables }
  MAX_METHRESOL   = 256;   { `function IFoo.M = Impl;` method resolution clauses, program-wide }
  MAX_UPROP       = 4096;
  MAX_ENUMTYPE = 512;
  MAX_ENUMVAL  = 4096;
  MAX_TYPEALIAS = 16384;
  MAX_CTYPEDEF  = 32768;   { clang CodeGenModule.cpp: more than 8192 C tags }
  { C11 _Generic structural type descriptors (cgXxx). A type model richer than
    TTypeKind — distinguishes long/long long, char/signed char/unsigned char, and
    per-level const, which _Generic association matching needs and TTypeKind
    collapses. Pool index 0 = "unknown". C-mode only; the Pascal self-host source
    never builds one, so this whole layer is inert during self-host. }
  MAX_CGTYPE    = 8192;
  cgUnknown = 0; cgVoid = 1; cgBool = 2; cgChar = 3; cgSChar = 4; cgUChar = 5;
  cgShort = 6; cgUShort = 7; cgInt = 8; cgUInt = 9; cgLong = 10; cgULong = 11;
  cgLLong = 12; cgULLong = 13; cgFloat = 14; cgDouble = 15; cgLDouble = 16;
  cgStruct = 17; cgPtr = 18; cgArray = 19; cgFunc = 20;
  MAX_RESOURCES   = 16;    { embedded R-directive resources }
  { Initial reserve for the two Data[] relocation tables. Neither is a cap:
    both grow geometrically (AddDataPtrFix / AddMethodFix in emit.inc), so
    these only decide how many doublings a big program pays. 1024 entries is
    8 KB apiece — the self-host needs 253 and 24, fcl-json 4582 and 2994.
    feature-dynamic-compiler-tables }
  DATAPTRFIX_BASE = 1024;  { data->data 8-byte pointer relocations (RTTI blobs) }
  METHFIX_BASE    = 1024;  { code-address relocations into Data[] (VMT + RTTI) }
  { Named-operator keys for the OvrlOp* overload table — outside the
    TTokenKind range so they never collide with symbol operators
    (feature-pascal-class-management-operators). `operator :=`/Implicit
    register under Ord(tkAssign). }
  OPK_EXPLICIT   = 1001;
  OPK_INC        = 1002;
  OPK_DEC        = 1003;
  OPK_ENUMERATOR = 1004;
  { Management operators — compiler-invoked at a variable's LIFETIME events
    rather than at an expression. Initialize/Finalize fire at scope entry/exit;
    Copy/AddRef at a value copy. }
  OPK_INITIALIZE = 1005;
  OPK_FINALIZE   = 1006;
  OPK_ADDREF     = 1007;
  OPK_COPY       = 1008;

  { RTTI property kinds (OUR codes; streaming-grade subset) }
  RTTI_KIND_INT    = 0;   { integer / ordinal / boolean / sized ints }
  RTTI_KIND_STRING = 1;
  RTTI_KIND_CLASS  = 2;
  RTTI_KIND_ENUM   = 3;   { reserved; enum name tables not emitted yet }
  RTTI_KIND_SET    = 4;   { reserved }
  RTTI_KIND_METHOD = 5;   { reserved; event/method-pointer props }

  { RTTI blob byte layouts (all fields 8 bytes) }
  RTTI_CLS_SIZE    = 136; { name,parent,instSize,vmt,propCount,props,methCount,meths,fieldCount,fields,ifaceCount,ifaces,unitName,classInfo,flatCount,flatBases,destructor
                            +8 at +128: the class's DESTRUCTOR code address, or 0 when
                            nothing but TObject's empty default resolves. The NilPy
                            refcount runs it when the last reference drops
                            (PyObjFinalize). Its PRESENCE is announced by
                            RTTI_FLAT_HAS_DTOR in the flatCount word, and that is
                            what makes growing it safe WITHOUT bumping
                            PXX_RTL_LAYOUT_VERSION: a stale seed writes 128-byte
                            headers and no flag, so the new runtime reads "no
                            destructor" instead of the next blob's name pointer. A
                            bump would have been worse than the hazard: every seat's
                            seed AND the pinned binary carry version 1, so
                            `make seed-from-stable` would refuse too, and only an FPC
                            bootstrap or the next pin could recover.
                            +16 at +112/+120: the classes FLATTENED into this one (NilPy
                            multiple inheritance), count then a pointer to that many RTTI
                            blob pointers, which __pxxInheritsFrom follows so is/as/except
                            see a flattened base. Re-checked 2026-09-19 for the growth rule
                            below, widened to the RUNTIME WALK: the compiler has no `is`,
                            `as` or typed `except` outside comments, so no stage-1 binary
                            runs the walk over a seed-written blob.
                            +8 for the DECLARING UNIT's name at +96 (TObject.UnitName,
                            feature-pascal-builtin-tobject-class), then +8 for the
                            typinfo-facade PTypeInfo at +104 (TObject.ClassInfo,
                            feature-a-classinfo-returns-the-typinfo-header). Safe to grow: nothing
                            strides over these headers -- rtti_emit records each one's
                            offset and every reader (builtin.pas' PXX_RTTI_*, lib/rtl/rtti.pas'
                            RTTI_OFS_*) names a FIELD offset, never the total.
                            THE GROWTH RULE IS NOT UNIVERSAL, AND THE RECORD LAYOUT
                            DESCRIPTOR IS THE COUNTEREXAMPLE (30ed522b3): that one may NOT
                            grow, because builtinheap.pas reads it during the bootstrap,
                            where the OLD emitter's Data[] meets the NEW runtime's offsets.
                            This header is safe from that for one CHECKABLE reason: the
                            compiler declares no class type and calls no class-blob
                            accessor, so no stage-1 binary ever dereferences a field the
                            seed did not write. Checked by grep for a `X = class`
                            declaration and for .ClassName/.ClassInfo/.InstanceSize/
                            .UnitName in compiler/*.pas and compiler/*.inc outside
                            builtin/ -- every hit is inside a comment -- and the
                            self-host fixedpoint is the running proof of it. Re-run both
                            before growing this again; "safe to grow" is a property of
                            THIS header, not of RTTI headers. }
  { The interface-table entry's ID word is the interface's class index in its
    LOW 24 BITS, with RTTI_IF_ID_COM in bit 24 when that interface is
    REFERENCE-COUNTED ({$interfaces com}, or objfpc's implicit IInterface
    derivation, which is what real code has). Every reader masks with
    RTTI_IF_ID_MASK before comparing, so an entry written by an older emitter --
    a plain id, flag clear -- still matches, which is what makes the encoding
    change safe across a bootstrap.

    WHY THE FLAG EXISTS AT ALL, and it is a measured answer rather than a
    defensive one: a runtime holding only an INSTANCE (a variant slot, say) has
    no interface id, and "call slot 2 of any entry's IMT" is not a safe
    substitute. Measured 2026-09-09: for a COM class every IMT carries the SAME
    _AddRef/_Release pair, including a GUID-less interface's -- so any entry
    would do. But under {$interfaces corba} on a plain TObject descendant, IMT
    slots 0/1/2 are the interface's OWN first three methods (measured: they are
    the addresses of A1, A2 and A3), so the same walk would call a user method
    as if it were _Release. The two populations are indistinguishable from the
    instance alone, and only one of them is safe to release.
    BIT 24, NOT BIT 32, AND THAT IS NOT A STYLE CHOICE. The flag was written at
    bit 32 first and was correct on x86-64 and SILENTLY DEAD on i386: the
    readers walk this word through PMachineWord, which is FOUR BYTES on a 32-bit
    target, so the flag was never read, PXXIntfComIMTOf found no refcounted
    entry, and both Any helpers became no-ops that returned 0 -- a refcount that
    simply does not happen, with no crash and no wrong value. Measured
    2026-09-09 by running the guard test under --target=i386, where it printed
    `com imt found: FALSE` against x86-64's TRUE. Any field packed above bit 31
    has this shape.
    The low 24 bits hold the index because MAX_UCLASS is 2048 -- eleven bits --
    so there are thirteen bits of headroom, and a class index can never reach
    the flag unless MAX_UCLASS grows past 16 million.
    bug-p-a-variant-cannot-hold-an-interface }
  RTTI_IF_ID_MASK  = $FFFFFF;
  { The class header's flatCount word (+112) carries this bit when the header
    has the +128 destructor slot (see RTTI_CLS_SIZE). Bit 24 for the same
    32-bit reason as RTTI_IF_ID_COM; the count itself stays in the low 24 bits,
    and every reader masks with RTTI_FLAT_COUNT_MASK. }
  RTTI_FLAT_HAS_DTOR   = $1000000;
  { bit 25: the class carries an EXTENDED CLASS DATA block below its VMT
    (see UClsFreeInstMth). }
  RTTI_FLAT_HAS_EXT    = $2000000;
  { NilPy, bits 26..28 and 29..31: which of the written bases is the parent, from
    1 (0: none, all are flattened), and how many there are (UClsBaseIx): three
    bits each, then two more of each, for 8 bases and up.
    Both 0: one base, rows are of .register; 7 and 0: not known; the flattened ones are the others, in order. pylib's pycls_bases reads them. }
  RTTI_FLAT_BASEIX_SHL = 26;
  { the ext block's slots, fixed once assigned; the block holds exactly
    EXT_SLOT_COUNT words (slot 0 is that count), sized on demand }
  EXT_SLOT_FREEINSTANCE = 1;
  EXT_SLOT_AFTERCONSTR  = 2;   { the effective AfterConstruction }
  EXT_SLOT_BEFOREDESTR  = 3;   { the effective BeforeDestruction; then VMT slot }
  EXT_SLOT_DESTROY      = 4;   { Destroy holds PXXDestroyOuter and this the destructor }
  EXT_SLOT_DEFHANDLER   = 5;   { the effective override of DefaultHandler }
  EXT_SLOT_DISPATCH     = 6;   { ...and of Dispatch }
  EXT_SLOT_COUNT        = 7;   { then one (id, code) pair per message method, a
                                 descendant's first; slot 0 counts them in.
                                 The ones with a text come after a (0, nil) pair,
                                 their id the distance from that word to the text }
  RTTI_FLAT_COUNT_MASK = $FFFFFF;
  RTTI_IF_ID_COM   = $1000000;
  RTTI_IF_ID_DELEG = $2000000;   { `property P: I ... implements I`: the class only hands
                                   the interface out, slot 0 of the "IMT" is the routine
                                   (inst; out I) that does }

  RTTI_IFACE_SIZE  = 32;  { {GUID:16, IMT pointer:8, interface id:8 (see RTTI_IF_ID_COM)} — the per-class
                            interface table. Every implemented interface gets an entry
                            (GUID-less CORBA ones too, GUID = zeros): GetInterface
                            searches it by GUID, and the interface-call path resolves an
                            interface value's IMT from it by ID at run time — which is
                            what lets an interface VALUE be a single instance pointer
                            (FPC's ABI) instead of a fat {IMT,instance} pair. }
  RTTI_PROP_SIZE   = 96;  { name,kind,typeRef,getKind,getRef,setKind,setRef,ordType,propType,storedProc,index+default,propProcs }
  RTTI_METH_SIZE   = 48;  { name,code,arity,retKind,paramKindsPtr,flags — ALL
                            methods (not just published), so method invoke-by-name
                            reaches any class incl. NilPy-lowered ones, and the
                            generic native-call trampoline has the signature it
                            needs (feature-lib-pyexec host bridge). arity counts
                            Self (Params[0]); paramKinds is `arity` Int64
                            Ord(TTypeKind) words (nil when arity=0); flags bit0 =
                            published — the streaming/published ENUMERATION in
                            rtti.pas filters on it, invoke-by-name ignores it.
                            paramKinds points at 2*arity words: `arity` kind
                            words THEN `arity` param-NAME pointers. One block and
                            one record field, so the record stays 48 bytes and
                            the stride consumers do not move; a kinds-only reader
                            is unaffected. Names let a reflected caller bind a
                            KEYWORD argument by name instead of by position. }
  RTTI_METH_FLAG_PUBLISHED = 1;
  { bit1: the method's param block carries ONE EXTRA WORD after the `arity`
    name pointers, holding the address of this method's PYSIG record. That
    record already carries ReqN/TotN and a POPULATED defaults array -- the
    thing a by-name caller needs and had no route to. Reached only through
    TMethInfo, whose Code field is a code address and is not a key to
    anything, so the route had to be a pointer.

    IN THE BLOCK RATHER THAN IN THE RECORD, for the reason the star index is
    in Flags: lib/rtl/typinfo.pas's TMethInfo mirror and the three stride
    consumers must not move
    (project_rtti_method_table_multi_consumer_stride_landmine). The block has
    no length word, so a reader that takes `arity` kinds and `arity` names --
    which is every reader today -- cannot see the extra word.
    bug-n-a-dynamically-dispatched-call-fills-its-defaults-from-another-class-signature }
  RTTI_METH_FLAG_HASSIG = 2;
  { bit2: a class-level method (NilPy @staticmethod / @classmethod, a Pascal
    `class` method): slot 0 is the CLASS, so a by-name caller holding an
    instance passes its RTTI blob. }
  RTTI_METH_FLAG_CLASSLEVEL = 4;
  { Bits 8..15 of the same Flags word carry a NilPy `*args` parameter's index
    PLUS ONE (0 = the method has none). A reflected caller cannot otherwise tell
    the packed-list slot from an ordinary one, and it is not an ordinary one:
    the caller must pack the surplus arguments into a TPyList for it rather than
    pass them through. Read by pyeval's PyClassRefNew, which constructs a class
    reached as a VALUE (feature-nilpy-class-as-a-value). Lives in Flags rather
    than a new field so lib/rtl/typinfo.pas's TMethInfo mirror is unchanged. }
  RTTI_METH_STARIDX_SHIFT = 8;
  RTTI_FIELD_SIZE  = 40;  { name,offset,typeKind,recId,flags — ALL fields (not just
                            published), so field get/set by name reflects any class
                            incl. NilPy-lowered ones (feature-rtti-field-reflection).
                            flags bit0 = published (streamer filters on it). }
  RTTI_FIELD_FLAG_PUBLISHED = 1;

  PY_HELD_ARG      = -7777;   { PostCallIntfRec: an argument IRHoldArg keeps }
  REC_NONE         = 0;
  { An ARRAY operand's record key, for the operator-overload table only.
    NEGATIVE on purpose: every real rec id is >= 0, so this can never collide
    with one, and no arithmetic anywhere turns a rec id negative -- whereas
    taking a free small number would have had to be defended against the
    builtin rows at 1..15 forever.

    It exists because an array's TypeKind IS its ELEMENT kind and
    ResolveNodeRec answers with the ELEMENT's record, so `array of Char` and
    `Char` are the SAME (kind, rec) pair to a table keyed on those two. With
    both registered, `c and d` on two Chars dispatched to the ARRAY operator
    and segfaulted inside Length -- measured 2026-09-09, with pxx's own
    "operator is already overloaded for these operand types" warning naming the
    collision at the declaration. bug-p-an-enum-or-array-type-cannot-be-named-as-an-operator-operand }
  REC_ARRAY_OPERAND = -2;
  REC_TMETHODFIXUP = 15;
  REC_UCLASS_BASE = 16;    { user class recIds start here; must exceed REC_TMETHODFIXUP=15 }

  { Scope-exit release ACTIONS -- what ScopeExitReleaseAction (symtab.inc)
    answers, and the one classification all seven release emitters share. The
    operand meaning per action is documented at that function; it is stated
    ONCE, there, rather than beside each constant, because a second copy of an
    operand table is exactly the drift this set exists to end. }
  SXR_NONE   = 0;   { nothing to release }
  SXR_INTF   = 1;   { PXXIntfRelease }
  SXR_ARRIMM = 2;   { PXXArrayReleaseImmediate }
  SXR_STR    = 3;   { PXXStrDecRef }
  SXR_VAR    = 4;   { PXXVarClear }
  SXR_OBJ    = 5;   { PXXObjRelease }
  SXR_PROMO  = 6;   { PXXPromoClear }
  SXR_DYNARR = 7;   { PXXDynArrayRelease }
  SXR_RECORD = 8;   { PXXRecordReleaseIntf (when a2=1) then PXXRecordRelease }

  { Member visibility levels (UFldVis/UMthVis). Enforced only under
    StrictVisibility; parsed always. private/protected are UNIT-scoped (the whole
    declaring unit sees them, FPC semantics); the strict variants are TYPE-scoped. }
  VIS_PUBLIC          = 0;   { public / published — no restriction }
  VIS_PROTECTED       = 1;   { declaring unit + descendant classes }
  VIS_PRIVATE         = 2;   { declaring unit only }
  VIS_STRICT_PROTECTED= 3;   { declaring class + descendants only }
  VIS_STRICT_PRIVATE  = 4;   { declaring class only }

  { AST node kinds }
  AN_NONE      = 0;
  AN_INT_LIT   = 1;
  AN_STR_LIT   = 2;
  AN_IDENT     = 3;
  AN_BOOL_LIT  = 4;
  AN_BINOP     = 5;   { IVal = token kind of operator }
  AN_NEG       = 6;   { unary minus; Left = operand }
  AN_NOT       = 7;   { unary not;   Left = operand }
  AN_CALL      = 8;   { IVal = proc index; Left = first arg (AN_ARG chain) }
  AN_ARG       = 9;   { Left = value; Right = next arg or -1 }
  AN_INDEX     = 10;  { Left = base NODE; Right = index expr }
  AN_FIELD     = 11;  { Left = base NODE; SOffset/SLen = field name }
  AN_ASSIGN    = 12;
  AN_IF        = 13;  { Left = cond; Right = AN_PAIR(then, else) }
  AN_WHILE     = 14;  { Left = cond; Right = body }
  AN_FOR       = 15;
  AN_REPEAT    = 16;
  AN_CASE      = 17;
  AN_BLOCK     = 18;  { Left = first stmt (AN_SEQ chain) }
  AN_SEQ       = 19;  { Left = stmt; Right = next or -1 }
  AN_PAIR      = 20;  { Left = first; Right = second }
  AN_WRITELN   = 21;
  AN_WRITE     = 22;
  AN_HALT      = 23;
  AN_EXIT      = 24;
  AN_BREAK     = 25;
  AN_CONTINUE  = 26;
  AN_TRY_EXCEPT = 27; { Left = protected block; Right = AN_EXC_HANDLER chain }
  AN_RAISE     = 28;  { Left = raised expression }
  AN_TRY_FINALLY = 29; { Left = protected block; Right = finalizer block }
  AN_EXC_HANDLER = 30; { IVal = class recId or -1; Left = body; Right = next }
  AN_FLOAT_LIT   = 31; { IVal = IEEE 754 double bits; ASTTk = Ord(tySingle or tyDouble) }
  AN_VIRTUAL_CALL = 32;
  AN_LABEL        = 33; { ASTSOffset/SLen = label name in TokChars }
  AN_GOTO         = 34; { ASTSOffset/SLen = label name in TokChars }
  { GNU labels-as-values, the two halves of one construct.

    AN_LABELADDR is `&&label' -- the label's CODE address as a Pointer, which C
    itself has no way to spell. Named by SOffset/SLen exactly as AN_LABEL and
    AN_GOTO are, so all three resolve through the same GotoLabel* table and a
    forward reference costs nothing: the whole body is parsed before it lowers.

    AN_GOTO_INDIRECT is `goto *expr'. ASTLeft is the address expression. It is a
    SEPARATE kind rather than an AN_GOTO carrying a sentinel offset, because the
    two differ in what they name -- one names a label, the other consumes a
    value -- and IRVerify reads the label-naming kinds as a set. A sentinel
    would have put a value-consuming node inside that set. }
  AN_LABELADDR    = 101; { ASTSOffset/SLen = label name in TokChars; &&label -> its code address }
  AN_GOTO_INDIRECT = 102; { ASTLeft = address expression; goto *expr }
  AN_SLICE        = 103; { `a[lo..hi]` passed to an open-array parameter: Left = the base
                           (a static array, a dynamic array, a typed pointer, or a string),
                           Right = AN_PAIR(lo, hi). ASTTk = the ELEMENT kind.

                           A SLICE IS NOT A VALUE, IT IS A VALUE PLUS A WRITE-BACK
                           OBLIGATION, and that is why it is a node rather than a desugar.
                           `Copy(a, lo, hi - lo + 1)` is the obvious lower level and was
                           measured before minting this (2026-09-06, aa3669390683): it
                           handles the CONST direction over a DYNAMIC array correctly,
                           REFUSES a static array outright (`dynamic-array Copy needs a
                           dynamic-array first argument`) -- which is tarray7's first
                           slice -- and cannot carry the `var` direction at all, because a
                           copy discards exactly the obligation that `uppercase(f[1..10])`
                           consists of. No existing node carries an obligation, so there
                           is no lower level to write this at.

                           NOT an AN_INDEX whose subscript is secretly an AN_PAIR. That
                           shape reads as an ordinary element load in every site that does
                           not know to look, and IRLowerCallArg enumerates argument SHAPES
                           -- so the failure mode would be a wrong answer with no
                           diagnostic, in the one function whose job is to tell shapes
                           apart. fpc-testsuite tarray7. }
  AN_ADDR         = 35;
  AN_DEREF        = 36;
  AN_SET_LIT      = 37;
  AN_ASM          = 38;
  AN_PTR_CAST     = 39; { typed pointer cast PType(expr):
                            Left=inner expr, IVal=aliasIdx (AliasElemTk/Rec),
                            Tk=Ord(tyPointer),
                            RIGHT = PROC-SIGNATURE INDEX, **NOT A CHILD NODE**
                            (>=0 only for a cast to a function-pointer type;
                            read by CNodeProcSig, written in cparser.inc).
                            Spelled out because this comment used to list only
                            the other three fields, and a generic tree walker
                            that trusted it — IRLowerCSwitchDispatchScan — read
                            Right as a node index and recursed into a signature
                            id, segfaulting the compiler with no diagnostic on
                            busybox's ash. THIS IS NOT THE ONLY ONE and it was
                            for a while the only one written down: AN_ASM,
                            AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL, AN_CALL,
                            AN_METHODREF, AN_TYPEINFO and AN_CLASSREF overload a
                            slot too. THE LIST LIVES IN ast_arena.inc's
                            ASTLeftIsChild / ASTRightIsChild, every generic
                            walker asks it, and tools/ast_slot_overloads.py
                            fails if a kind drifts out of it -- so add a new
                            overload THERE, not here. }
  AN_RTTI_REG     = 40; { __rttireg() intrinsic returning pointer to RTTI registry }
  AN_RESOURCES    = 41; { __resources() intrinsic returning pointer to resource table }
  AN_READLN       = 42; { Left = AN_ARG chain of lvalue targets (consumes a line) }
  AN_READ         = 43; { like AN_READLN; subset: also reads a fresh line }
  AN_PROCADDR     = 44; { ASTIVal = proc index; @proc → absolute code address as Pointer }
  AN_METHODREF    = 45; { @obj.method → TMethod; ASTIVal = method proc index, ASTLeft = object value }
  AN_CLASSREF     = 46; { class identifier used as a value (metaclass): ASTIVal = class index (ci);
                          yields the runtime address of the class's RTTI blob (PClassRTTI) }
  AN_VAR_DECL     = 47;
  AN_DEFAULT      = 48;
  AN_SYSCALL      = 49; { __pxxrawsyscall(nr, a0..a5): Int64; Left = AN_ARG chain (1..7 args) }
  AN_VARREC_ARRAY = 50; { `array of const` literal: Left = AN_ARG chain of element
                          exprs, IVal = TVarRec record id. Lowers to a heap
                          dyn-array of TVarRec; yields the data-pointer handle. }
  AN_COSWITCH     = 51; { __pxxcoswitch(pfrom, pto: Pointer): low-level coroutine
                          context switch. Left = AN_ARG chain of 2 pointer exprs
                          (address of the from/to TCoroCtx). Calls the bare
                          CoSwitch runtime stub. }
  AN_YIELD        = 52; { yield E inside a `; generator;` routine. Left = value
                          expr. Lowers to: store E into the generator instance's
                          `current` slot, then CoSwitch back to the consumer. }
  AN_CALL_IND     = 53; { Indirect call through a procedural-type value:
                          v(args) where v is a proc-typed var. ASTLeft = AN_ARG
                          chain; ASTRight = callee expr (yields the code address);
                          ASTIVal = signature proc index (param/ret marshalling). }
  AN_AWAIT        = 54; { await E inside an `; async;` routine. Left = awaited
                          expr. STACKFUL (default): documentary — lowers straight
                          to its operand (the underlying call suspends on its own
                          via the reactor/CoYield). STACKLESS (later): the marker
                          that bounds the state-machine split locally. }
  AN_STR_FROM_CHAR = 55; { THE GENERIC ASSIGN-THEN-YIELD NODE, whatever the name
                           says. Left = a store into a hidden temp, Right = the
                           read of that temp; the node's VALUE, its ADDRESS and
                           its RECORD are all its Right's. `String(c)` named it
                           -- Left = the `s := c` store, ASTIVal = the temp sym
                           -- and four frontends now build it for every
                           temp-and-yield desugar there is: pasparser_expr
                           (`Variant(x)`, the scalar variant casts, `IFoo(v)`),
                           pasparser_lval, pyparser and rparser.

                           THE NARROW NAME COST TWO ABSENT CONSUMERS on
                           2026-09-09, and the shape is worth more than the
                           incident. An author scanning ResolveNodeRec's kind
                           arms for "which of these could carry a record" read
                           "materialise a 1-char string" and CORRECTLY concluded
                           no. The comment was not stale and the name is not
                           wrong: both were true of the original use and silent
                           about the general one, so nothing ever contradicted
                           them. An over-broad name eventually matches something
                           absurd and gets caught; an under-broad one is only
                           ever caught by the bug -- here `IFoo(v)` reaching the
                           interface ARC assign arm as "not an interface" and
                           taking a raw record copy with no retain.
                           bug-p-a-variant-typecast-to-an-interface-segfaults }
  AST_IS_LAYOUT    = 7001;    { ASTSLen of an AN_IS_TEST that guards typed access:
                                flattened bases do not count }
  AN_IS_TEST       = 56; { `X is T`: Left = instance expr; ASTIVal = target class ci.
                           Boolean = X's VMT is T's or a descendant's (closed-world). }
  AS_CAST_IMPLICIT = 1;  { ASTSLen of an AN_AS_CAST that an argument conversion made }
  AN_AS_CAST       = 57; { `X as T`: Left = instance expr; ASTIVal = target class ci.
                           Checked downcast — yields X typed as T, traps on mismatch. }
  AN_INTF_CALL     = 58; { CORBA interface method call `iface.M(args)`. Left = arg
                           chain; Right = interface value -- A SINGLE INSTANCE
                           POINTER (FPC's ABI), not a fat {IMT,instance} pair;
                           ASTIVal = signature proc idx; ASTSOffset = IMT slot.
                           The IMT is recovered from the instance PER CALL via
                           PXXIntfIMTOf (see pasparser_stmt.inc's own note), which
                           is what makes the value one word. }
  { 59 IS A HOLE. It was AN_INTF_FROM_CLASS -- the class -> interface fat-pointer
    build -- retired 2026-09-09 when nothing had constructed one for months: an
    interface value is ONE WORD, so there is no pair to assemble. The number is
    deliberately NOT reused: nothing in this codebase is dimensioned by the AST
    kind count and no table is positional, so a hole costs nothing, while
    reusing 59 would make every old IR dump, log and ticket that names kind 59
    silently mean something else.
    refactor-p-the-fat-pointer-interface-representation-left-two-dead-node-kinds }
  AN_SET_INCL      = 60; { Include(s, v): Left = set lvalue, Right = value expr. }
  AN_SET_EXCL      = 61; { Exclude(s, v): Left = set lvalue, Right = value expr. }
  AN_DYN_COPY      = 62; { Copy(arr, index [, count]) over a dynamic array → fresh
                           array of T. Left = source array ident; Right = AN_ARG
                           chain [index, count]. }
  AN_DYN_DELETE    = 74; { Delete(arr, index, count) over a dynamic array → fresh
                           array of T with the range removed (assigned back onto
                           arr by the parser's AN_ASSIGN wrapper). Left = source
                           array ident; Right = AN_ARG chain [index, count]. }
  AN_SET_SIGNAL    = 76; { SetSignalHandler(sig, @proc) statement: Left = signal
                           number expr, Right = handler address expr (nil/0
                           reverts to default disposition on next delivery).
                           Lowers to IR_SET_SIGNAL. }
  AN_DYN_INSERT    = 75; { Insert(value, arr, index) over a dynamic array → fresh
                           array of T with value inserted (assigned back via
                           AN_ASSIGN like AN_DYN_DELETE). Left = source array
                           ident; Right = AN_ARG chain [value, index].
                           IVal 1 = FPC's array-SPLICE form Insert(srcArr, arr,
                           index): the "value" is a whole dynamic array of the
                           same element type and every one of its elements goes
                           in, so there is no gap and no gap store -- the fill
                           helper is PXXDynInsArrFill and the retain walk over
                           the fresh buffer covers the inserted elements along
                           with the kept ones. IVal 0 = the one-element form. }
  AN_CLASS_CAST    = 63; { TClass(expr): hard reinterpret class typecast (no
                           runtime check, unlike AN_AS_CAST). Left = instance
                           expr; ASTIVal = target class ci. Classes are pointers
                           so the value passes through unchanged; the tag exists
                           so trailing .field/[i] resolve offsets against TClass
                           (ResolveNodeRec maps it to REC_UCLASS_BASE+ci). }
  AN_ARRAY_CTOR    = 64; { `[e0, e1, ...]` passed to an `array of T` (scalar/string
                           element) parameter: Left = AN_ARG element chain, ASTIVal
                           = element TTypeKind ord. Lowers to a heap dyn-array temp
                           (alloc + SetLength + per-element store) whose handle is
                           the open-array argument — mirror of AN_VARREC_ARRAY for
                           plain (non-TVarRec) elements. }
  AN_SET_CONST_REF = 66; { named set constant used as a value: ASTIVal = Data[]
                           offset of the baked 32-byte mask. Lowers to IR_SET_LIT
                           (same blob-address value a set literal yields). }
  AN_INCDEC        = 69; { C pre/post increment/decrement. Left = lvalue;
                           ASTIVal = +1 / -1 (scaled by element size for a
                           pointer); ASTSOffset = 1 for postfix (yield OLD value),
                           0 for prefix (yield NEW value). Lowers via the
                           evaluate-lvalue-address-once primitive. }
  AN_COMPOUND_ASSIGN = 70; { C assignment expression yielding a value. Left =
                           lvalue, Right = rhs, ASTIVal = the binop token
                           (tkPlus/tkMinus/tkStar/tkSlash...) for `+=` etc, or
                           Ord(tkAssign) for a plain value-bearing `=`/`:=`
                           (right-assoc, so `a = b = c` nests on the Right). The
                           lvalue address is computed ONCE; yields the stored
                           value. }
  AN_COMMA         = 68; { C comma operator `(a, b)`: evaluate Left for its side
                           effects (value discarded), yield Right's value.
                           Right-nested for `(a,b,c)`. ASTTk = Right's type. Only
                           produced by the C frontend and Pascal's parenthesised
                           comma form (a syntax error otherwise) — never in
                           compiler source, so self-host stays byte-identical. }
  AN_TERNARY       = 67; { value-bearing conditional expression `c ? a : b`
                           (C frontend) / `if c then a else b` expression form.
                           Left = condition; Right = AN_PAIR(then-arm, else-arm).
                           ASTTk = result type. Short-circuit: only the selected
                           arm is evaluated. Lowers to JUMP_IF_FALSE/labels with
                           each arm stored into one hidden temp, yielding a load
                           (see ir.inc). Pascal's own parser only emits it for the
                           explicit if-expression; never in compiler source, so
                           self-host stays byte-identical. }
  AN_METACLASS_NEW = 65; { metaclass-dispatched construction `classRefVar.Create(..)`:
                           Left = AN_ARG chain of explicit ctor args (NO Self);
                           Right = classref value node (yields the RTTI blob ptr);
                           ASTIVal = ctor proc idx (param signature); ASTSOffset =
                           ctor VMT slot (-1 if non-virtual). Allocates the DYNAMIC
                           class (size=[cref+16], vmt=[cref+24]) then runs the
                           virtual ctor through the stamped VMT. }
  AN_SWITCH        = 71; { C `switch (sel) { body }`: Left = selector expr; Right =
                           AN_BLOCK body whose statement SEQ contains AN_CASE (17) /
                           AN_DEFAULT (48) marker nodes — shared with the Pascal
                           case/default node kinds. Lowered to a dispatch (compare
                           selector vs each case, jump to its label) + the body in
                           order (fallthrough), with a break-only scope. }
  AN_ATOMIC        = 73; { __pxxatomic_xchg/cas/add(addr, ...): Int64. 32-bit atomic
                           read-modify-write on addr^. ASTIVal = op (ATOMIC_XCHG/CAS/ADD);
                           Left = AN_ARG chain (addr, then 1 or 2 operands). Lowers to
                           IR_ATOMIC; x86-64 emits a lock-prefixed rmw and returns the
                           OLD value. The atomic substrate for futex sync primitives. }
  ATOMIC_XCHG = 0;  { xchg [addr], val          -> old (xchg to mem is implicitly locked) }
  ATOMIC_CAS  = 1;  { lock cmpxchg [addr]; args (addr, expected, newval) -> old }
  ATOMIC_ADD  = 2;  { lock xadd [addr], delta   -> old }
  ATOMIC_XCHG64 = 3;  { 64-bit variants of the above (full-width [addr] rmw) }
  ATOMIC_CAS64  = 4;
  ATOMIC_ADD64  = 5;

  AN_MULHI         = 82; { __pxxmulhi_u64(a, b): Left = a, Right = b. Unsigned
                           64x64->128 multiply, high half. Lowers to IR_MULHI on
                           the 64-bit targets; IRLowerAST errors on the 32-bit
                           ones (no widening multiply exists there). }

  { The FPC System stack-frame intrinsics. fpcunit (and any backtrace code) calls
    these with no `uses`, so they are soft keywords like Inc/Dec, not a unit's
    exports. Only AN_FRAME needs a backend op; the other two compose from it. }
  AN_FRAME         = 83; { get_frame: the CURRENT function's frame pointer. No operands.
                           Lowers to IR_FRAME (one register move per backend). }
  AN_PCADDR        = 84; { get_pc_addr: the return address of the current function --
                           i.e. a PC inside its CALLER. No operands. Composed in
                           IRLowerAST as a load of [frame + PtrSize]; no backend op. }
  AN_CLASS_VIRTUAL_CALL = 88; { a VIRTUAL CLASS METHOD called through a receiver: Left = the
                           AN_ARG chain (arg 0 = the metaclass Self -- the RTTI blob pointer),
                           IVal = the declared proc (signature), SOffset = the VMT slot.
                           Dispatches on the RUNTIME class: the blob's VMT sits at
                           [blob + RTTI_OFS_VMT], so the code address is
                           [[Self + 24] + slot*PtrSize]. Lowered to IR_CALL_IND from ordinary
                           loads -- no backend op, because a class method's Self is the BLOB,
                           not an instance, so IR_VIRTUAL_CALL (which loads the VMT from
                           [Self + 0]) cannot be reused. }
  AN_SIGINFO       = 92; { __pxxSigCode / __pxxSigAddr / __pxxSigContext: a field of the siginfo_t
                           (or the ucontext pointer) of the signal currently being dispatched.
                           ASTIVal selects WHICH: 0 = si_code, 1 = si_addr, 2 = ucontext*,
                           3 = &saved PC, 4 = signo, 5 = &saved SP (3 and 5 are the ucontext
                           slot plus a per-arch offset; rewriting BOTH is what makes a stack
                           overflow catchable, since the resumed PC runs on the faulting SP). The
                           dispatch stub parks all three in BSS before calling the hook, so this
                           node is just a slot LOAD — it reuses IR_EXC_STORE (whose IRC already
                           selects among status slots via IRExcStoreSlot), which is why it needs
                           no backend op and all six backends carry it unchanged. Reserved-prefix
                           names, so they cannot collide with user routines.
                           feature-signal-siginfo-ucontext }
  { Per-thread TLS block carved off the top of a cloned thread's stack by the
    clone stub (thread_emit.inc). Slot 0 is the block's own address. Sized
    generously and fixed rather than tunable: it is stack the caller already
    owns, and a growable one would have to be negotiated through the __pxxclone
    signature.

    17 SLOTS OF MAP + 64 MAGAZINE HEADS + 64 MAGAZINE COUNTS = 145 slots,
    1160 bytes (1152 before the 2026-11-21 renumbering). The
    magazine tail is deliberately part of THIS block rather than a pointer to a
    separately allocated one, and that is what makes the allocator fast path a
    straight-line sequence: there is no null slot to test on every GetMem, no
    bootstrap helper, nobody to decide who allocates it, and no thread that can
    reach the fast path before its magazine exists. The clone stub already
    zeroes the whole block, and a zeroed magazine reads as "every size class
    empty", which is the correct initial state and not a special case.
    feature-a-reentrant-heap-lock-and-per-thread-arenas }
  { TlsBlockSize is DEFINED BELOW THE MAP, not here, because it is now the sum
    of the map and the source-declared `threadvar` area and the map's own extent
    is computed from TLS_SLOT_HEAP_MAGN. It used to be the literal 1152 at this
    line, which was the map's size and the block's size at once -- true while
    nothing else lived in the block, and a second meaning waiting to drift the
    moment something did. See TlsUserBytes. }
  { The child's HIDDEN-DESTINATION SCRATCH, carved off the very top of a cloned
    thread's stack (above the alt stack) by the same stub.

    The trampoline calls an entry it knows nothing about, and a callee that
    returns through the caller-owned hidden destination (RetViaHiddenDest: a
    record, a set, a frozen string, a Variant, a promo int) reads that pointer
    out of a REGISTER the caller is obliged to set -- r10 on x86-64, ecx on
    i386, x8 on aarch64, r12 on arm32. Nothing in the stub set it, so the
    callee's epilogue copied its result through whatever the clone syscall
    sequence had left there. On x86-64 that register is r10, which the stub
    loads with ctidptr for the syscall, so `__pxxclone(..., 0)` made every
    NilPy def -- they all return a Variant -- copy 16 bytes to address 0.
    regression-test-threads-test-nilpy-thread-clone-2

    The child never returns, so its result has nowhere to go: this is a
    write-only sink whose only job is to be VALID. 256 bytes is the largest
    result an entry may return; AN_CLONE refuses a bigger one at compile time
    where the entry is a named routine. }
  CLONE_RETBUF_SIZE = 256;
  { THE slot map. Every runtime user of the block takes its index from here --
    an ad-hoc offset is how two consumers end up sharing a slot, which is a
    silent wrong VALUE, not a crash. Every slot 0..16 is claimed.

    THE LAYOUT (2026-11-21, feature-a-crtl-sigaction-cannot-honour-sa-siginfo):
    0..3 self/tid/stack bounds, 4..7 the runtime's bookkeeping (magazine
    guard, init image, i386 fs entry, owner fs), 8..11 the exception state,
    12..16 the FIVE signal fields, LAST among the fixed slots, then the heap
    magazine from 17. The signal group gained its fifth field (the siginfo
    pointer) then, and a group that is addressed as base + offset can only
    grow at its end, so it moved to the end of the map; the four bookkeeping
    slots took its old place. Nothing outside this file may spell a slot
    number -- the BSD translators' literal 14 and 13 were replaced by
    __pxxTlsFsEntrySlotOff / __pxxTlsInitImageSlotOff before the move, for
    exactly this reason. }
  TLS_SLOT_SELF    = 0;   { the block's own address; what __pxxTlsBase reads }
  { The I/O lock's cached owner tid, plus the STACK BOUNDS that say whether this
    block is REALLY the reading thread's. Both halves are needed and neither is
    optional: the tid is the prize (it replaces a gettid syscall per I/O
    statement), the bounds are what make reading it safe.

    Why bounds at all: the thread pointer is INHERITED across clone, so a thread
    this program did not create -- glibc pthread_create, a callback from a C
    library -- reads the block of whoever created it and would take that
    thread's tid as its own. In the I/O lock that is not a stale value, it is
    the answer "the lock is already mine" for a lock the thread does not hold.
    No CONTENT check can catch it: inheritance reproduces the block byte for
    byte, so a magic word, a self-pointer or a version stamp all pass.
    Ground truth that inheritance cannot fake is the stack -- threads do not
    share one -- so the reader checks its own rsp against the bounds the
    block's owner recorded.

    TLS_SLOT_STACK_HI IS WRITTEN LAST AND 0 MEANS "NO BOUNDS". The block starts
    zeroed, so a thread whose bounds nobody filled fails `rsp < 0` and takes the
    slow path: correct, just not faster. That is the fail-safe direction, and it
    is the only reason a half-filled pair is harmless -- writing HI first would
    leave LO at 0, which every userspace rsp is above.
    feature-a-io-lock-owner-from-tls-not-gettid }
  TLS_SLOT_TID      = 1;  { the owning thread's tid, cached once per thread }
  TLS_SLOT_STACK_LO = 2;  { low bound of the owner's stack, inclusive }
  TLS_SLOT_STACK_HI = 3;  { high bound, exclusive -- WRITTEN LAST, 0 = unset }
  { The four fields the signal dispatch stub parks for a handler to read back --
    si_code, si_addr, the ucontext*, and the signal number. Per-thread because
    the handler runs on whichever thread the kernel picked, and two threads in
    the stub at once used to clobber each other: MEASURED at 75875 wrong answers
    in 400000 deliveries against ZERO single-threaded, on the same binary
    (bug-a-the-parked-signal-slots-are-process-wide-and-race-across-threads).

    IN THE SAME ORDER as EnsureSignalBss allocates BSS_SIG_CODE/_ADDR/_CTX/_NUM,
    and that is load-bearing, not tidiness: both the writer and the readers
    address these as base + a byte offset within the group, so ONE accessor
    picks the base (TLS block or process-wide BSS) and every site downstream is
    identical in both modes. EnsureSignalBss asserts the BSS four are contiguous
    in this order, because the day they are not, the offsets silently address
    the wrong fields.

    NOT validated against the stack bounds above, and the reason is worth
    keeping: a SA_ONSTACK handler runs with rsp on the sigaltstack, i.e. outside
    its own thread's bounds, so a bounds check would answer "not my block" on
    every single delivery, agree with itself, and quietly restore the
    process-wide behaviour it was added to fix. The writer and the reader here
    are the same thread with the same base, so they always agree without one. }
  { ...and the FIFTH, the kernel's siginfo_t pointer itself, so a C handler
    installed with SA_SIGINFO gets (sig, info, ctx) -- it reads si_status and
    si_pid, which no parked field carries. Valid only while the handler runs:
    it points into the kernel's signal frame. }
  TLS_SLOT_SIG_CODE = 12;
  TLS_SLOT_SIG_ADDR = 13;
  TLS_SLOT_SIG_CTX  = 14;
  TLS_SLOT_SIG_NUM  = 15;
  TLS_SLOT_SIG_INFO = 16;
  { The EXCEPTION state of the current execution context. TLS_SLOT_EXC_TOP is
    the head of the setjmp shadow chain the unwinder walks; the other three are
    the object, its class index and the raise site.

    This one CRASHES rather than answering wrong, which is why it outranks the
    signal fields above. Every `try` pushes a frame onto the head and every exit
    pops it, so on a process-wide head thread A's `try` links onto thread B's
    frame and a raise longjmps into a frame that may already be dead: MEASURED
    at 7 of 8 two-threaded runs failing (SIGSEGV, or exit 217 with an exception
    that escaped its own `try`) against a clean single-threaded control in the
    same binary, seconds earlier.

    A fresh thread gets a ZEROED block from the clone stub, i.e. an empty chain,
    which is exactly right and is the other half of the fix: today a new thread
    inherits a head pointing at its parent's frames.

    COROUTINES NEED NOTHING HERE, and this was checked rather than assumed: a
    coroutine switches stacks WITHIN one thread, and `CoSwitch` already saves the
    head onto the outgoing stack and restores the incoming one's. It now saves
    and restores this slot instead of the global, with identical semantics.
    bug-a-the-exception-shadow-chain-is-process-wide-so-two-threads-crash }
  TLS_SLOT_EXC_TOP  = 8;
  TLS_SLOT_EXC_OBJ  = 9;
  TLS_SLOT_EXC_CLS  = 10;
  TLS_SLOT_EXC_ADDR = 11;
  { The allocator fast path's OWNERSHIP GUARD. Nonzero while somebody is inside
    the magazine's pop or push, so a would-be second entrant takes the ordinary
    locked path instead of interleaving with a half-updated list.

    IT WAS A RE-ENTRY GUARD, singular and thread-local, and the rename is the
    finding. The claim that stood here -- "plain loads and stores, no lock
    prefix: a handler runs on the thread it interrupts, so the only ordering
    that matters is this thread's own" -- was true of the only entrant it
    imagined, a signal handler. It was false about a thread pxx did not create.
    A libc pthread never runs the clone stub that carves and installs a
    per-thread TLS block, so it INHERITS its creator's gs and shares that
    thread's magazine. Measured 2026-09-01 on test/test_multithreading.pas
    (workers made with pthread_create): gs_base = 0x411f98 for all five
    threads, i.e. BSS_TLS_MAIN. 18 SIGSEGV in 100 runs, 0 in 100 with
    -dPXX_NO_HEAP_MAG, and the pinned v399 compiler builds a byte-identical
    program that crashes the same way -- so this was never a regression, it was
    the premise. The take is now an `xchg r64, m64`, which asserts LOCK
    implicitly; see EmitHeapMagTakeGuard for why the release stays a plain
    store.

    The window it closes is two instructions wide -- read the class head, then
    publish its successor -- and a delivery inside it hands ONE block to two
    owners, which faults nowhere.

    THIS GUARD IS REASONED, NOT VERIFIED BY EXECUTION, and the distinction is
    the point rather than an apology. What IS measured: a --threadsafe program
    whose SIGUSR1 handler calls GetMem, hammered from a sibling thread, hangs
    today (20s timeout, no output) because the handler re-enters the
    non-reentrant heap spinlock; with the magazine it completes, 11.8M handler
    allocations against 3M in main, no aliasing and no dirty block. What is NOT
    measured is the guard itself. Every shape built to expose the aliasing
    needs the handler to KEEP its block -- release it and a doubly-handed block
    is pushed straight back before main can observe it, which is how the first
    version of that test came back GREEN against a compiler with this guard
    deliberately removed. And every shape that keeps blocks eventually MISSES
    the magazine, reaches the locked path, and hits the pre-existing deadlock
    first -- confirmed: that program hangs identically with the guard present
    and absent. So the control could not be aimed, and the honest statement is
    that the magazine narrows the signal hazard rather than removing it.
    The residual is bug-a-the-threadsafe-allocator-is-not-async-signal-safe.

    A handler that never RETURNS from inside the fast path (an exception raised
    in a handler, unwinding past it) strands this set, which costs that thread
    its fast path for the rest of its life and costs correctness nothing. }
  TLS_SLOT_HEAP_MAGBUSY = 4;
  { The address of the thread-local INIT IMAGE, or 0 when no thread-local has an
    initialiser. A C `__thread int x = 5;` is initialised by a store in main's
    prologue, which reaches only the MAIN thread's block. So each such store also
    writes a TlsUserBytes-sized image in BSS (CompilePendingGlobalInits), and every
    new block copies the image into its user area: the clone legs and
    palthread's PxxPthreadStart. The image of a variable with no initialiser is
    0, so the copy also gives the zero start that the language requires.
    bug-c-an-initialised-thread-local-reads-zero-in-every-thread-but-main }
  TLS_SLOT_INIT_IMAGE = 5;
  { i386 ONLY: the GDT TLS entry number set_thread_area gave the main thread's
    block, which `fs` selects ((entry shl 3) or 3). Every thread shares the
    entry NUMBER and gets its own descriptor for it (the kernel keeps the TLS
    entries per task), so a new thread re-points the entry it inherited at its
    own block. The clone leg reads the number from `fs` itself; palthread's
    PxxPthreadStart cannot read a segment register and reads it here
    (__pxxTlsFsEntrySlotOff). 0 on every other target. }
  TLS_SLOT_FS_ENTRY = 6;
  { x86-64 ONLY: the libc thread pointer (fs base, which glibc and musl also
    keep at fs:[0]) of the thread this block belongs to, or 0 when the program
    has no libc thread pointer (a static binary: fs base 0) or the block was
    made by the clone stub. It is the "already mine" marker
    decide-a-a-foreign-thread-needs-its-own-tls-block-and-the-bounds-are-the-hard-part
    asked for: no stack switch moves it, so a generator on a heap stack is not
    mistaken for a foreign thread, and a thread libc made without pxx's help
    (SDL, a C library's worker) inherits the creator's gs but not its fs. Every
    `try` entry compares the two and adopts a fresh block on a mismatch
    (ExcAdoptAddr). Written by EmitTlsMainInstall and palthread's
    PxxPthreadStart, through __pxxTlsOwnerFsSlotOff. }
  TLS_SLOT_OWNER_FS = 7;
  TLS_SLOT_FIRST_FREE = 17;   { = TLS_SLOT_HEAP_MAG: the map has no free slot left }
  { ---- the per-thread heap magazine -------------------------------------
    A short free LIST per size class, held thread-locally so that a GetMem or
    FreeMem of a common size takes NO LOCK and makes NO CALL. Class i holds
    blocks of exactly (i+1)*8 bytes, mirroring builtinheap's FreeBins; an empty
    class is a zero head, which is what a zeroed TLS block already says.

    TWO PARALLEL REGIONS, heads then counts, rather than interleaved pairs --
    and that is the whole reason the fast path has no index arithmetic. Both
    regions start on a 64-slot boundary, so for a ROUNDED size `sz` the head is
    at `sz + HEAP_MAG_HDISP` and the count at `sz + HEAP_MAG_NDISP`. The
    emitted code therefore indexes with the SIZE ITSELF: no shift, no
    decrement, no scaled-index SIB. Interleave the two and that identity is
    quietly lost -- the code stays correct and grows three instructions on the
    hottest path in the allocator.

    DEPTH, and why it is not one. A single slot per class was measured first
    and is a trap: it wins hugely when at most one block of a class is live
    (28ms -> 9ms on bench/threadsafe_heap_scaling) and LOSES when three are,
    because two of every three operations then miss and pay the probe on top of
    the lock they still take -- 0.40s -> 0.85s at 8 threads on a three-live
    variant of the same benchmark. Depth 8 covers that shape and every ordinary
    one; the count word it costs is also what BOUNDS the retention.

    HEAP_MAG_DEPTH is that bound and it is load-bearing, not a tuning knob. A
    thread that only frees a class (a producer/consumer split across two
    threads is the ordinary way to get there) would otherwise park blocks
    forever while the allocating thread always misses, and per-thread memory
    would grow without limit. Capped, the worst case is
    8 * (8+16+...+512) = 133 KB per thread. A thread that ends gives its
    blocks back (HeapMagDrain in palhostthread.pas); one that leaves by the
    host's pthread_exit, past our code, still strands at most that.

    HEAP_MAG_MAX / HEAP_MAG_BINS mirror builtinheap.pas's HEAP_BIN_MAX /
    HEAP_BIN_COUNT. They are not required to be EQUAL for correctness -- the
    fast path hands back a block of exactly the size it was asked for, whatever
    the Pascal allocator would have done with it -- but a disagreement means
    the two halves cache different size ranges, so keep them in step. }
  HEAP_MAG_MAX      = 512;                { largest cached size, = HEAP_BIN_MAX }
  HEAP_MAG_BINS     = HEAP_MAG_MAX div 8; { 64 classes: 8, 16, ..., 512 }
  HEAP_MAG_DEPTH    = 8;                  { blocks per class; see the retention bound above }
  TLS_SLOT_HEAP_MAG  = TLS_SLOT_FIRST_FREE;        { 64 list heads }
  TLS_SLOT_HEAP_MAGN = TLS_SLOT_HEAP_MAG + HEAP_MAG_BINS;   { 64 counts }
  HEAP_MAG_BUSYOFF  = TLS_SLOT_HEAP_MAGBUSY * 8;    { from the TLS BASE, not size-relative }
  HEAP_MAG_HDISP    = TLS_SLOT_HEAP_MAG * 8 - 8;    { head  offset = rounded size + this }
  HEAP_MAG_NDISP    = TLS_SLOT_HEAP_MAGN * 8 - 8;   { count offset = rounded size + this }

  { ---- the source-declared `threadvar` area, and the block size it makes ----

    Everything above this offset is the compiler's own map: the 17 named slots,
    then 64 magazine heads and 64 counts. A `threadvar` gets storage PAST all of
    it, so no existing offset moves and the map stays exactly the ABI it was.
    Its address is `__pxxTlsBase + TLS_USER_FIRST_OFF + <its own offset>`, which
    is ordinary pointer arithmetic and needs no backend op -- see
    feature-p-threadvar-is-not-supported-at-any-scope.

    A FIXED CAP RATHER THAN A GROWN BLOCK, and the reason is an ORDERING one
    that is not obvious: EmitTlsMainInstall runs from compiler.pas BEFORE
    ParseProgram, because it emits the program's entry-point prologue -- so it
    reserves BSS_TLS_MAIN and bakes the size into the clone stub's carve before
    a single `threadvar` has been seen. Growing the block at emit time would
    need the reservation to move after parsing, which means the entry prologue
    stops being the first thing emitted. Out of scope for the first rung; a cap
    with a diagnostic is honest, and the diagnostic names this constant.

    3072 bytes = 384 slots. Costs that much of every thread's stack and of the
    main thread's BSS whether or not the program declares a threadvar.

    IT IS A VARIABLE NOW, AND THE PARAGRAPH ABOVE IS WHY THAT IS SAFE RATHER
    THAN WHY IT IS NOT. The ordering argument is intact and it is the whole
    constraint: the size must be FIXED BEFORE THE COMPILE STARTS, because
    EmitTlsMainInstall bakes it into the reservation and the clone carve before
    a single `threadvar` is seen, and because __pxxTlsBlockSize folds to an
    integer literal at its use site in palthread. A command-line `-d` satisfies
    that by construction -- argv is parsed before any of it runs -- so what is
    forbidden is a size that VARIES DURING a compile, not a size that differs
    BETWEEN compiles.

    This line used to say "it is affordable and it is why this is not a
    variable", which read as a soundness claim and is an AFFORDABILITY one.
    Measured 2026-09-18, both directions: at 0 bytes test_atomic_counter still
    prints 800000/800000 across four threads with the mmap, the gs install and
    the alt stack all correct (bss 61,580 -> 58,508), and a program that
    outgrows whatever the cap is gets REFUSED at compile with the diagnostic in
    pasparser_decl.inc -- verified at 3072 (v384 refused) and at 0 (the first
    threadvar refused). The failure direction is loud at every setting.

    lib/rtl/palthread.pas states the carve in prose and reads the real number
    through __pxxTlsBlockSize, so it follows the knob without being edited.
    feature-a-the-threadvar-area-is-3072-bytes-of-bss-in-every-program-that-has-no-threadvar }
  TLS_USER_FIRST_OFF = (TLS_SLOT_HEAP_MAGN + HEAP_MAG_BINS) * 8;   { 1160 since the 2026-11-21 renumbering }
  TLS_USER_BYTES_DEFAULT = 3072;
  { who holds an inline-asm register in CAsmBuildBlock's used[] table. A plain
    Boolean could not tell a legal output/input tie from two inputs colliding. }
  CASM_REG_FREE    = -2;
  CASM_REG_CLOBBER = -1;

  AN_GUIDCONST     = 100; { an INTERFACE type name used as a VALUE -- which in Pascal means
                           exactly one thing, its GUID: `g := IHello`, `Supports(o, IHello, f)`.
                           ASTIVal = the interned-string index whose 16 bytes ARE the GUID in
                           TGuid memory order; lowering yields that blob's data address, and
                           the ordinary record copy reads 16 bytes from it. Before this the
                           name fell through to AN_CLASSREF and the copy read the first 16
                           bytes of the RTTI BLOB -- two pointers where a GUID belonged, with
                           no diagnostic. bug-a-an-interface-name-as-a-guid-value-copies-rtti }

  AST_TRY_OF_SL    = -77; { ASTIVal of an AN_TRY_EXCEPT that the lowering of a stackless generator made }
  AN_EXCEPTOBJ     = 99; { __pxxExceptObject: the exception OBJECT currently in flight, as an
                           untyped instance pointer. The exact twin of AN_EXCEPTADDR below —
                           the raise stub parks the object in BSS_EXC_OBJ, and IR_EXC_STORE's
                           DEFAULT slot (IRC=0) is already that one, so this node costs no
                           backend anything. Reserved-prefix name; sysutils.ExceptObject is a
                           one-line wrapper, exactly as ExceptAddr is over __pxxExceptAddr. }

  { AN_BLOCK_MEM / IR_BLOCK_MEM's IVal for an SSE operation, dest := a OP b on
    16-byte vectors: bits 0-7 the opcode byte, 8-9 the prefix (0 66, 1 F2,
    2 F3, 3 none), 10-11 the map (0 0F, 1 0F38, 2 0F3A), 12-14 the form, 16-23
    the immediate, 24-26 the opcode extension of a shift by an immediate, 27
    a unary one of map 0F without an immediate (sqrtps) }
  VEC_OP_FLAG      = $40000000;
  VEC_OP_FORM      = $7000;
  VEC_OP_BIN       = $0000;   { a := a OP b }
  VEC_OP_UN        = $1000;   { dest := OP (a), with an immediate when the map is 0F }
  VEC_OP_SHIFT     = $2000;   { a := a SHIFT imm }
  VEC_OP_BINIMM    = $3000;   { a := OP (a, b, imm) }
  VEC_OP_NOIMM     = $08000000;
  VEC_OP_MOVD      = $4000;   { dest := the 32-bit value a, zero-extended; prefix 2 (F3): 64-bit;
                                opcode 5A: a float, whose value is a double's bits }
  VEC_OP_TOINT     = $5000;   { the integer or float local dest := OP (a [, b]); VEC_OP_WIDE: 8 bytes }
  VEC_OP_WIDE      = $08000000;
  AN_BLOCK_MEM     = 98; { __pxxblockmove(dest, src, n) / __pxxblockfill(dest, n, byteval):
                           an inline BULK memory op, args on the AN_ARG chain at Left.
                           IVal 0 = move (FORWARD only -- the caller owns the overlap
                           question), 1 = fill. Returns dest, so it links into a
                           statement stream the way PXXMemCopy does. Exists so the RTL's
                           Move/FillChar can reach the machine's block instruction
                           instead of a word-at-a-time Pascal loop; on this box `rep
                           movsb` copies 200 MB in 15 ms against the unrolled loop's
                           78 ms. Lowering REFUSES any target whose backend has no arm
                           (x86-64 today), so the RTL keeps the portable loop behind
                           {$ifdef} and nothing silently degrades. }

  AN_MANAGED_INIT  = 97; { Initialize(x) / Finalize(x). Left = the lvalue; IVal 0 =
                           Initialize, 1 = Finalize. Statement position only.
                           Lowers per the lvalue's TYPE, not to a bespoke op:
                           a record goes to PXXRecordInitialize/PXXRecordFinalize
                           with the SAME layout descriptor scope-exit release
                           already walks; a scalar managed lvalue (string,
                           dyn-array, interface, variant) to the release helper
                           it already has plus a raw zero store. An UNMANAGED
                           lvalue is a no-op, as in FPC.
                           The difference between the two is exactly one step:
                           Finalize releases first, Initialize does not -- the
                           incoming bytes are not references, which is the whole
                           reason the pair exists (a GetMem'd record's string
                           field holds garbage). Both END by nil'ing, so Finalize
                           is idempotent. }

  AN_TLSBASE       = 96; { __pxxTlsBase: the calling thread's TLS base pointer, read
                           from the architectural thread register. No operands; yields
                           tyPointer. Lowers to IR_TLSBASE.
                           IVAL IS A BYTE OFFSET ADDED TO THE BASE, and it is 0 for the
                           `__pxxTlsBase` intrinsic itself. The `threadvar` rewrite is
                           the only writer -- see ThreadVarRewriteRange and the arm in
                           ir.inc, which explains why the offset rides here rather than
                           being built out of AST arithmetic nodes.
                           CONVENTION: slot 0 of the block holds the block's OWN address
                           (what glibc/musl do), because x86-64 cannot read the segment
                           base without a syscall -- `mov rax, gs:[0]` is the read. GS,
                           not fs: fs is libc's thread pointer and a pxx program may link
                           one. Nothing INSTALLS a block through this node: that is
                           arch_prctl(ARCH_SET_GS) through the existing __pxxrawsyscall,
                           so it needs no intrinsic. A thread that never installed one
                           reads its PARENT's block (clone does not reset the base),
                           which is the silent aliasing
                           feature-a-thread-local-storage-via-clone-settls warns about --
                           install in the launcher, before user code runs. }

  AN_PYSIGREF      = 95; { NilPy: the ADDRESS of proc ASTIVal's SIGNATURE RECORD (EmitPySignatures).
                           What a callable value carries so a call made THROUGH it can fill the
                           parameters the caller omitted. Lowers to IR_CONST_DATA with the PYSIG
                           sentinel; unlike AN_PYSIGDSLOT the index IS a proc index, because by the
                           time a def is taken as a VALUE its Proc exists. }
  AN_PYSIGDSLOT    = 94; { NilPy: the ADDRESS of one slot of a def's SIGNATURE DEFAULTS array.
                           ASTIVal = a PENDING-SLOT index, not a proc index -- the store is built
                           while the def's HEADER is parsed, which is before the Proc exists at
                           all, so it cannot name one. PyDfltPend* carries the hidden global that
                           identifies the (def, param) pair, and EmitPySignatures resolves the
                           pending index to a data offset once every registration site has
                           settled. Lowers to IR_CONST_DATA with the PYSIGD sentinel; wrap it in
                           an AN_DEREF typed tyVariant to get the slot itself -- GenMakeVariantAt's
                           shape with this in place of the ident. }
  AN_FPUMASK       = 93; { __pxxGetFPUMask / __pxxSetFPUMask(m): the float-exception MASK, as a
                           6-bit set in FPC's TFPUException order with 1 = masked (quiet).
                           ASTIVal selects the direction: 0 = get, 1 = set (Left = the new mask)
                           and RETURN the previous one, so a save/restore round trip is one
                           expression and the family needs no statement-position hook — the same
                           reason __pxxSigPCPtr hands back a pointer rather than adding a setter.
                           Reserved-prefix names; the FPC-compatible Get/SetExceptionMask set
                           surface is an RTL wrapper over these.
                           feature-float-exception-mask-control }
  AN_PARFOR        = 91; { `parallel for` data-parallel loop (feature-parallel-processing).
                           A thin marker over the parse-time desugaring: ASTLeft = the
                           synthesized `PXXParallelFor(lo, hi, @__pf_K, ctx)` AN_CALL that
                           runs the loop across a worker pool; the worker proc __pf_K and
                           the capture ctx record are minted at parse time (ParseParallelFor)
                           because this compiler can only synthesize procs during parsing.
                           IR lowering just lowers ASTLeft. }
  AN_ALLOCA        = 90; { C alloca(n) / __builtin_alloca(n): Left = the byte-count expression.
                           Allocates n bytes (16-aligned) of DYNAMIC stack in the current
                           function's frame, freed by the epilogue's frame-pointer restore
                           (`leave` on x86-64). Value = the allocation's address.
                           feature-c-alloca-dynamic-stack (QuickJS JS_CallInternal). }
  AN_EXCEPTADDR    = 89; { __pxxExceptAddr: the code address of the RAISE SITE of the exception
                           currently in flight. The raise stub records it (the return address the
                           `call` to the stub pushed) in BSS_EXC_ADDR; this node just loads that
                           slot, exactly as IR_EXC_STORE loads BSS_EXC_OBJ. Reserved-prefix name,
                           so it cannot collide with a user routine; sysutils.ExceptAddr is a thin
                           wrapper over it. }
  AN_TYPEINFO      = 87; { TypeInfo(TEnum): ASTIVal = enum type id. Yields the address of the
                           enum's RTTI blob {name, count, names[]} -- the same blob EmitRTTI
                           already writes for enum-typed published properties. Lowers to
                           IR_CONST_DATA with the ENUM_RTTI_DATAREF_BASE sentinel, since the
                           blob's Data[] offset is only known after EmitRTTI (post-parse). }
  AN_RTTIOF        = 86; { the class RTTI blob of an INSTANCE: Left = the instance.
                           blob = [[inst + 0] - 8] -- the VMT pointer at the instance's
                           +0, then the backlink word the compiler reserves immediately
                           BEFORE the VMT. Two loads, so it lowers in the IR rather than
                           calling the __pxxRttiOf builtin: `obj.ClassMethod(...)` must
                           pass the instance's RUNTIME class as Self, and nothing in the
                           token stream predicts that call, so the builtin unit cannot be
                           pulled for it. }
  AN_CALLERINFO    = 85; { get_caller_stackinfo(var bp, var addr): step ONE frame up.
                           Left = the bp lvalue, Right = the addr lvalue (both var).
                           addr := [bp + PtrSize]; bp := [bp]. Plain loads and stores,
                           composed in IRLowerAST; no backend op. }

  AN_COMPOUND_LITERAL = 81; { C99 compound literal (T)[brace-list] as an expression.
                           IVal = hidden record temp sym; Left = init statement chain
                           (AN_SEQ of CMakeZeroLocal + CInitLocalAggregate stores over
                           the temp); rec = Syms[IVal].RecName. IRLowerAST/IRLowerAddress
                           both emit Left as a statement then yield IR_LEA on the temp
                           (records are carried BY ADDRESS in this IR). C-mode only;
                           never created by the Pascal frontend so inert in self-host. }

  AN_SLOTADDR      = 77;
  AN_INLINE_PARAM  = 78;  { placeholder inside a RETAINED inline body: IVal = param index. Only exists in the reserved inline AST region; substituted to an AN_IDENT of the caller's arg temp when the body is cloned into a call site. Never reaches IRLowerAST directly. }
  AN_INLINE_LOCAL  = 79;  { placeholder for a callee LOCAL: IVal = local index (slice 2b, -O3). Substituted to an AN_IDENT of a fresh caller local. }
  AN_INLINE_RESULT = 80;  { placeholder for the callee Result (slice 2b, -O3). Substituted to an AN_IDENT of the caller Result temp. } { address of a variable's own stack/BSS slot (lea),
                           bypassing the by-ref auto-deref an AN_ADDR on a var/
                           const param gets in IRLowerAddress. ASTIVal = Syms[]
                           idx; yields tyPointer. Lowers to IR_SLOTADDR. Used by
                           the stackless-generator transform to save/restore a
                           by-ref param's POINTER WORD itself (a plain AN_ASSIGN
                           to an IsRef sym stores THROUGH the caller's address). }

  AN_CLONE         = 72; { __pxxclone(flags, childStack, entry, arg, ctidptr): Int64.
                           Left = AN_ARG chain (exactly 5). Lowers to IR_CLONE: moves
                           the args into the SysV arg regs and calls the bare clone+
                           trampoline stub (thread_emit.inc). Returns the child tid in
                           the parent; never returns in the child (runs entry(arg) then
                           SYS_exit). The one machine-code piece of libc-free threading. }

  { Inline-asm operand kinds }
  AOP_NONE   = 0;
  AOP_REG    = 1;
  AOP_MEM    = 2;   { [rbp+disp32] — a named local/param }
  AOP_IMM    = 3;
  AOP_GLOBAL = 4;   { absolute [disp32] — a named global var, BSS-relative }
  AOP_MEMR   = 5;   { explicit [reg], [reg+disp], [reg+reg*scale+disp] }
  { System operands, for kernel code (Gibux). A segment register (es cs ss ds
    fs gs = 0..5, the ModRM.reg numbering of 8C/8E) and a control register
    (cr0..cr15, of which cr0/cr2/cr3/cr4/cr8 exist) ride in AsmOpReg; neither
    is a general register, so they get kinds of their own rather than a size
    the general paths would read as one. }
  AOP_SREG   = 6;
  AOP_CREG   = 7;
  { RIP-relative to a numeric local label of the SAME template (`1f(%rip)`).
    AsmModRM writes mod=00 rm=101 and a zero disp32 and leaves its position in
    AsmRipFixPos; the AT&T reader patches it once the instruction's END is
    known, because rip is the address of the NEXT instruction. }
  AOP_RIPLBL = 8;

  { IR opcodes. Append only while bootstrapping, as with token/node kinds. }
  IR_NOP       = 0;
  IR_CONST_INT = 1;
  IR_CONST_STR = 2;
  IR_LOAD_SYM  = 3;
  IR_STORE_SYM = 4;
  IR_BINOP     = 5;
  IR_CALL      = 6;
  IR_WRITE     = 7;
  IR_WRITELN   = 8;
  IR_BLOCK     = 9;
  IR_UNSUPPORTED = 10;
  IR_IF        = 11;
  IR_LABEL     = 12;
  IR_JUMP      = 13;
  IR_JUMP_IF_FALSE = 14;
  { How far IRCondOperandIsZero walks a chain of ANDs looking for a literal
    zero. The recursion terminates without it -- an operand is always a lower
    node index than its consumer -- so this is a statement of intent, not a
    guard: the shape it exists for is two levels deep (an unsigned width mask
    over a feature-flag mask) and eight leaves room for a nest nobody writes.

    NOT SPELLED `IR_...`, deliberately: tools' iropname lint reads every IR_<x>
    constant in this file as an IR OP and requires an IROpName arm for it, and
    it was right to -- an op with no name reports itself as `unknown` in the
    "unsupported node in IR codegen" error on every target. A tuning constant
    wearing the op prefix is the name not being the thing, and the gate caught
    it within a minute of it being written. }
  ZERO_CHAIN_MAX_DEPTH = 8;

  IR_NEG       = 15;
  IR_NOT       = 16;
  IR_LEA       = 17;
  IR_INDEX     = 18;
  IR_FIELD     = 19;
  IR_LOAD_MEM  = 20;
  IR_STORE_MEM = 21;
  IR_ARG       = 22;
  IR_EXC_ENTER = 23;
  IR_EXC_LEAVE = 24;
  IR_RAISE     = 25;
  IR_EXC_MATCH = 26;
  IR_EXC_STORE = 27;
  IR_EXC_CLEAR = 28;
  IR_TERMINATE = 29;
  IR_VIRTUAL_CALL = 30;  { VMT dispatch: IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot }
  IR_ASM          = 31;
  IR_RTTI_REG     = 32;
  IR_SET_LIT      = 33;
  IR_RESOURCES    = 34;
  IR_READLINE     = 35;  { read one line from stdin into the line buffer }
  IR_READ_VAR     = 36;  { IRA = target address; IRTk = target type; parse from buffer }
  IR_COPY_REC     = 37;  { IRA = dest addr; IRB = src addr; IRIVal = byte count (full record copy) }
  IR_PROCADDR     = 38;  { IRA = proc idx; load absolute code address of an internal proc into the result }
  IR_CLASSREF     = 39;  { IRA = class index (ci); load runtime address of the class RTTI blob (PClassRTTI) }
  IR_SET_COPY     = 40;  { IRA = dest addr; IRB = src addr; copy full 32-byte set }
  IR_SET_BINOP    = 41;  { IRA/IRB = set addresses; IRC = op; IRIVal = BSS scratch offset }
  IR_SET_CMP      = 42;  { IRA/IRB = set addresses; IRC = comparison op }
  IR_VAR_STORE    = 43;  { IRA = dest variant addr; IRB = value; IRC = source TTypeKind ord (tyVariant ord = 16-byte copy) }
  IR_VAR_BINOP    = 44;  { value: IRA/IRB = operand variant addrs; IRC = op token; IRIVal = result BSS off (arith); IRTk = tyVariant(arith)|tyBoolean(cmp) }
  IR_VAR_BOX      = 45;  { value: IRA = temp variant addr; IRB = scalar value; IRC = scalar TTypeKind ord; boxes and returns addr in rax }
  IR_COPY_REC_MANAGED = 46; { IRA = dest addr; IRB = src addr; IRC = recId; IRIVal = byte count; ARC-correct whole-record copy }
  IR_DYNDATA      = 47;  { IRA = dyn-array symbol idx; loads the data pointer from the slot (mov, never lea) }
  IR_SETLEN_DYN   = 48;  { IRA = target slot-address node; IRB = count; IRC = dyn depth; IRIVal = root dyn-array symbol idx }
  IR_DYNUNIQUE    = 49;  { IRA = slot-address node; IRB = dyn depth at this level; IRC = base record id; IRIVal = element size; IRTk = base TTypeKind. Read mode (not InLValueWrite): load data ptr. Write mode: clone-if-shared then load. Returns the (unique) data pointer in rax. }
  IR_SLOTADDR     = 50;  { IRA = symbol idx; always loads the ADDRESS of the variable's slot (lea), bypassing IR_LEA's dyn-array/AnsiString auto-load. Used as the IR_DYNUNIQUE base for a root dynamic array. }
  IR_ZERO_SYM     = 51;
  IR_DEFAULT_MEM  = 52;  { IRA = dest addr node; IRC = managed record id or REC_NONE; IRIVal = bytes to zero }
  IR_READ_DISCARD = 53;
  IR_SYSCALL      = 54;  { IRA = first IR_ARG (nr, then up to 6 args); raw target syscall; result in accumulator }
  IR_COSWITCH     = 55;  { IRA = first IR_ARG (pfrom, pto); emits a call to the bare CoSwitch runtime stub }
  IR_YIELD        = 56;  { IRA = value node; IRIVal = generator self-pointer local sym idx. Stores value to [self+16] then CoSwitch(self+0 -> self+8) }
  IR_CALL_IND     = 57;  { Indirect call. IRA = callee value node (code addr); IRB = first IR_ARG; IRIVal = signature proc index (Params/RetType); IRStmtRoot marks a statement-level call (result discarded) }
  IR_VMTADDR      = 58;  { IRA = class index (ci); load the runtime address of that class's VMT (= the per-class identity stored at [instance+0]). Used by is/as type-tests. }
  { 59 IS A HOLE, and stays one. It was IR_IMTADDR -- load the address of a
    (class,interface) IMT -- which existed to fill a fat pointer's FIRST WORD.
    An interface value has no first word any more: it IS the instance pointer,
    and AN_INTF_CALL recovers the IMT per call via PXXIntfIMTOf. Retired
    2026-09-09 with its four backend encoder arms and its IRVerify arm, none of
    which could ever run -- nothing appended the node. Not reused, for the same
    reason as AST kind 59 above: an IR dump naming op 59 should stay
    unresolvable rather than quietly become a different op.
    refactor-p-the-fat-pointer-interface-representation-left-two-dead-node-kinds }
  IR_STORE_DYN    = 60;  { ARC-correct whole dyn-array store into a slot ADDRESS (record/class field or nested sub-array). IRA = slot-address node; IRB = new handle value node; IRC = dyn depth; IRIVal = -1 (non-symbol → node-derived descriptor); IRTk = base TTypeKind; IRSetLenBaseRec = base record id. Retains the new handle, publishes it, element-aware releases the old. Implemented on EVERY backend, and emitted for every target -- this line named five and excluded xtensa for a while after xtensa had the arm, which is why the arm sat unreachable. Regression: test_cross_dynarray_slot_store, which fails on any target that publishes the handle without retaining. }
  IR_SETLEN_STR   = 61;  { SetLength on a managed AnsiString reached through ANY lvalue (symbol, record/class field, var-param field, index, deref). IRA = target slot-ADDRESS node (IRLowerAddress of the lvalue → &handle slot); IRB = new length count node. Calls PXXStrSetLen(addr, n). Address-based so a field/var-param target needs no symbol reconstruction — the managed-string analogue of IR_SETLEN_DYN. Frozen inline strings (tyString, the self-host model) keep the -101 store-length path; only tyAnsiString reaches here. }
  IR_CLONE        = 62;  { IRA = first IR_ARG (flags, childStack, entry, arg, ctidptr — exactly 5); moves them into the SysV arg regs and calls the bare clone+trampoline stub (CloneStubAddr). Result (child tid) in the accumulator. Libc-free thread creation; x86-64 first, i386 next. }
  IR_ATOMIC       = 63;  { IRIVal = op (ATOMIC_XCHG/CAS/ADD); IRA = IR_ARG chain (addr, then operands). x86-64 emits a 32-bit lock-prefixed read-modify-write on addr^ and returns the OLD value in the accumulator. Substrate for futex mutexes/atomic counters. }
  IR_EXC_MATCH_HIT = 64; { Positive-polarity sibling of IR_EXC_MATCH: IRA = label, IRIVal = class id; jumps to the label when the raised class EQUALS the id (vs. IR_EXC_MATCH's jump-away-on-mismatch). Used to chain "raised class is any descendant of the handler's target class" checks -- see IsClassDescOrSelf's usage in AN_TRY_EXCEPT lowering. }
  IR_SET_SIGNAL    = 65; { SetSignalHandler(sig, @proc): IRA = signal-number value node, IRB = handler-address value node (0/nil = revert to default on next delivery). Lowers to a call of the emitted SigSetHook stub (store hook slot + rt_sigaction install). NOT x86-64-only, and this comment said so until 2026-09-04: MEASURED installing and firing on x86-64, i386, arm32, aarch64 and riscv32, each sending itself SIGUSR1 through the PAL and reading the number back through __pxxSigNum. The live gate is TargetHasSignalRuntime (ir_codegen.inc), which asks the PLATFORM -- so windowed xtensa and any ESP platform still Error at codegen, and nothing else does. }
  IR_IO_LOCK       = 66; { --threadsafe statement-atomic console I/O: acquire the reentrant owner-tid I/O spinlock (BSS_IO_OWNER/BSS_IO_DEPTH). Emitted by AN_WRITE/AN_WRITELN/AN_READ* lowering around the whole statement, on every --threadsafe target (see the ThreadSafeMode gate in compiler.pas, the authority) -- x86-64 hand-emits it, and i386/aarch64/arm32 each have their own EmitIoLockStubs port. Corrected 2026-08-30: said "x86-64 + ThreadSafeMode only" (bug-a-threadsafe-is-x86-64-only-is-asserted-in-five-places-and-has-been-false-since-july). Reentrant so a write-arg calling a writing function cannot self-deadlock. }
  IR_IO_UNLOCK     = 67; { release the I/O statement lock (depth-counted; owner cleared at depth 0). }
  MAX_LOOPSYM_SCAN = 64; { -O3 loop-residency: cap on distinct syms tallied inside a body's loop ranges (UnifiedResidencyAssign); overflow just means later syms are not residency candidates. }
  RC_RESIDENT_SLOTS = 6;  { GPR residency table size — the LARGEST pool any backend assigns from (aarch64 x19..x24; x86-64 uses 4 of them, r12..r15). See the RcResident* declarations: sizing it by x86-64's pool is what made aarch64 -O3 write past the end of three parallel arrays. }
  FR_RESIDENT_MAX  = 6;  { -O3 float loop residency: max tyDouble locals/params held in xmm8..xmm13 (xmm14/15 kept free as general scratch). Callee-saved in the pxx internal ABI, save-iff-used — allowed in bodies with calls (see FrResidentCount). }
  IR_CONST_DATA    = 68; { generic data-reference constant: IRIVal = Data[] offset OR a negative dataref sentinel (RECORD_RTTI/CLASSREF/SYM_RTTI bases, resolved by the pre-link fixup pass). Value = absolute data address in the accumulator. Lets IR-level CALLS pass descriptor addresses (e.g. a record layout descriptor to PXXDynArrayRetainImmediate) instead of needing a bespoke per-backend op. }
  IR_MULHI         = 69; { __pxxmulhi_u64(a, b): IRA = a, IRB = b. UNSIGNED widening 64x64->128 multiply, yielding the HIGH 64 bits in the accumulator (the low half is an ordinary tkStar multiply). x86-64 = `mul r64` (RDX:RAX), aarch64 = `umulh`. 64-BIT TARGETS ONLY -- IRLowerAST rejects it on the 32-bit targets, which have no such instruction, so the 32-bit backends never see this op and need no case. Callers get a portable path via lib/rtl's MulHiU64 wrapper ({$IFDEF CPU64} intrinsic {$ELSE} Pascal fallback). Exists so bignum/field arithmetic can use saturated 64-bit limbs instead of a reduced radix. }
  IR_FRAME         = 70; { get_frame: the current function's FRAME POINTER, into the accumulator. No operands. One move per backend: x86-64 `mov rax, rbp` / i386 `mov eax, ebp` / aarch64 `mov x0, x29` / arm32 `mov r0, fp` / riscv32 `mv a0, s0`. Every pxx prologue pushes a real frame pointer and links it, so the saved-fp chain IS walkable -- but WHERE the links sit is per-target: ask FramePrevFpOffset / FrameRetAddrOffset (ir.inc, the one place the layout is written down) and never assume [fp] / [fp + PtrSize]. riscv32 leaves s0 at the bottom of its frame (+8/+12), and the common assumption walks into its locals. get_pc_addr and get_caller_stackinfo are built from this op plus loads at those two offsets. bug-a-the-ir-frame-op-doc-asserts-a-frame-layout-riscv32-does-not-use xtensa uses windowed registers with no such linked chain and Errors at lowering instead of lying with a plausible-looking pointer. }

  IR_ALLOCA        = 71; { alloca(n): IRA = size value node. Grows the DYNAMIC stack area of
                           the current frame by n bytes rounded up to 16 and yields the hole's
                           address in the accumulator. Only legal in bodies whose epilogue
                           restores the stack pointer from the frame pointer (x86-64 `leave`);
                           the other backends Error at codegen until ported
                           (feature-c-alloca-dynamic-stack). And it must NOT be reachable from
                           inside a call's argument evaluation. That restriction is LIFTED: an
                           alloca is legal wherever an expression is, because both backends that
                           have the op carve the hole under the FIXED FRAME and relocate the live
                           expression stack down to make room, so nothing addressed from the stack
                           pointer notices. The C frontend's hoist that used to uphold the old
                           restriction is deleted. Model: the block comment above
                           EmitSaveCallerRspX64 in ir_codegen.inc.
                           bug-a-alloca-inside-a-call-argument-list-corrupts-the-restored-stack-pointer. }

  IR_BLOCK_MEM     = 74; { bulk memory op with a RUNTIME byte count. IRA = destination
                           address, IRB = byte count, IRC = source address (move) or the
                           fill byte (fill); IRIVal 0 = move, 1 = fill. The count is a
                           node, which is the whole difference from IR_COPY_REC -- that
                           one carries a compile-time record size in IRIVal and is what a
                           record assignment lowers to. Both end up at `rep movsb` on
                           x86-64. A count <= 0 must copy nothing (the byte count reaches
                           rcx, where a negative would be four billion), so the emitted
                           code tests it. FORWARD only: an overlapping upward move is the
                           caller's problem, and builtin's __pxxMove still answers it in
                           Pascal. x86-64 ONLY -- the frontend refuses the intrinsic
                           elsewhere, so no other backend sees this op (same arrangement
                           as IR_MULHI and IR_TLSBASE). }

  IR_LABELADDR     = 75; { GNU `&&label': the label's CODE ADDRESS into the accumulator.
                           IRA = the IR label id, the SAME id IR_LABEL defines and IR_JUMP
                           names -- which is what makes this free on x86-64: LabelPositions
                           and CodeLen are already absolute offsets into one module-wide code
                           buffer, so the emission is a RIP-relative `lea' patched by the very
                           fixup pass that patches a forward `jmp'. No object-writer relocation
                           is involved, and none is needed: a static initialiser naming an
                           address is lowered to a RUNTIME STORE in the declaring body
                           (cparser's PendingInit -> pasparser_prog's AN_PROCADDR assignment),
                           so the store for a function-local table sits in the same body as
                           the labels it names. Measured 2026-09-02; see
                           bug-c-labels-as-values-is-the-whole-of-the-lua-regression. }
  IR_RETADDR       = 77; { __builtin_return_address(0) / get_pc_addr on xtensa's WINDOWED ABI, into the accumulator (a2). No operands. Other targets read the return address off IR_FRAME; xtensa has no frame chain, but under the windowed ABI a0 holds the return address all through the body (pxx's own call0 anchors save and restore it), its top two bits being the window increment. So, as gcc does: a0's low 30 bits with the current PC's top two. feature-xtensa-builtin-return-address }
  IR_EXC_PARK      = 78; { the inverse of IR_EXC_STORE: IRA's VALUE goes into the status slot IRC names
                           (IRExcStoreSlot). A cleanup that raised and caught something of its own
                           puts the exception in flight back with it. }
  IR_JUMP_INDIRECT = 76; { GNU `goto *expr': jump to the address in IRA's value.
                           AN UNCONDITIONAL TRANSFER, and IRIsUncondTransfer must say so, or
                           the block after it is read as fallen-into. It names NO label, which
                           is exactly why IR_LABELADDR must mark its own label reachable
                           unconditionally: there is no edge here for a control-flow walk to
                           follow, and a reachability pass that only follows edges would prune
                           every arm of a dispatch table. }

  IR_TLSBASE       = 73; { __pxxTlsBase: load the calling thread's TLS base into the
                           accumulator. No operands. x86-64 = `mov rax, gs:[0]` (the base
                           is not readable as a register; the block's slot 0 holds its own
                           address by convention). The other targets have a readable thread
                           register (aarch64 tpidr_el0, arm32 tpidruro) but no way
                           to SET it that this runtime uses yet, so the Pascal frontend
                           refuses the intrinsic there and no backend but x86-64 ever sees
                           this op. }

  IR_FPU_MASK      = 72; { float-exception MASK control (feature-float-exception-mask-control).

                           IRC selects the direction: 0 = read the current mask, 1 = IRA is the
                           new mask and the PREVIOUS one is returned. The value is a 6-bit set in
                           FPC's TFPUException order (bit 0 = exInvalidOp, 1 = exDenormalized,
                           2 = exZeroDivide, 3 = exOverflow, 4 = exUnderflow, 5 = exPrecision),
                           1 = MASKED (quiet), which is exactly MXCSR's bits 7..12 shifted down
                           — the two orders coincide, so the neutral encoding costs one shift.
                           x86-64 only: IRLowerAST rejects it elsewhere, so no other backend sees
                           this op. pxx does all float arithmetic in SSE, so MXCSR is the whole
                           story on x86-64 (no x87 control word to keep in step). }

  { Generator-instance heap layout (see lib/rtl/coroutine.pas + the generator
    body lowering). A TCoroCtx is a single saved sp, so genCtx/callerCtx are one
    qword each. CO_OFF_SELF doubles as the rbx-slot handoff in the initial frame
    (CoAlloc stores the instance ptr there; CoSwitch pops it into rbx; the body
    prologue copies rbx -> its hidden self local). }
  CO_OFF_GENCTX    = 0;    { gen context saved sp }
  CO_OFF_CALLERCTX = 8;    { consumer context saved sp }
  CO_OFF_CURRENT   = 16;   { last yielded value (<= 8 bytes in v1) }
  CO_OFF_DONE      = 24;   { 0 = suspended/live, 1 = exhausted }
  CO_OFF_STACKBASE = 32;   { heap stack base, for FreeMem at exhaustion }
  CO_OFF_SELF      = 40;   { instance ptr (= rbx-slot handoff) }
  CO_OFF_PARAMS    = 48;   { first generator parameter; params are 8 bytes each }
  CO_HDR_BYTES     = 48;   { header size before params }
  CO_STACK_BYTES   = 65536;{ per-generator heap stack }
  CO_MAX_PARAMS    = 4;    { v1: generators take up to 4 (Int64-width) params }
  { STACKLESS generators take more, because their step call is narrower than the
    stackful spawn: `Gen(instance, pad...)` is 1 + SL_MAX_PARAMS argument words,
    where the stackful CoAlloc packs the instance size, the count and the
    arguments into one call. Seven words stays inside the riscv32 backend's
    eight-word call limit, which is what bounds this rather than anything about
    generators. 4 blocked a real corpus file at five parameters
    (html5lib's treewalkers emptyTag). }
  SL_MAX_PARAMS    = 6;

  { Stackless-generator instance layout (see lib/rtl/slgen.pas + the stackless
    state-machine transform in pasparser_stmt.inc). Shares CURRENT/DONE offsets with the
    stackful layout so for-in reads the value/done flag identically for either
    strategy; only the advance step differs (CoSwitch vs a direct step call).
    SL_OFF_STATE reuses the unused GENCTX slot. Persistent slots (declared params
    then body locals, one machine word each) start at SL_OFF_SLOTS. }
  SL_OFF_STATE     = 0;    { resume state; 0 = not yet started }
  SL_OFF_CURRENT   = 16;   { = CO_OFF_CURRENT }
  SL_OFF_DONE      = 24;   { = CO_OFF_DONE }
  SL_OFF_SLOTS     = 48;   { = CO_OFF_PARAMS; params+locals, 8 bytes each }
  { The STATE value a teardown writes before one last step call, so the step
    releases what the instance still holds and returns False without running
    the body. Never a yield state: those count up from 1. pylib's cursor
    finalizer writes the same -1 (it does not see this unit). }
  SL_STATE_CLOSE   = -1;
  MAX_GEN_STATES   = 1024; { max yields in one stackless generator body }

  { Variant tag (VType) values, stored in the first 8 bytes of a tyVariant slot.
    Payload (next 8 bytes) interpreted per tag. Closed scalar set; vtObject is a
    reserved seam for the future class-boxing tier (see lib/rtl/anybox.pas). }
  { AN_BINOP marker in ASTSLen: this tkEq/tkNeq came from Python's `is`, so it
    is an IDENTITY comparison and must NOT be rewritten into a by-contents
    compare (bug-nilpy-is-on-two-lists-compares-contents). }
  PY_BINOP_IDENTITY = 1;
  { AN_BINOP marker in ASTSLen: this binop came from an AUGMENTED assignment
    (`l += [9]`, `c -= 3`) whose target's STATIC type is a VARIANT, not a known
    class or TPyList — the arithmetic lowering picks `pyaug<op>_v` instead of
    the plain `py<op>_v`, so the run time can do what the static dispatch could
    not: extend a list target IN PLACE (every alias sees the mutation) rather
    than rebinding it to a new list the caller never sees
    (bug-nilpy-augmented-add-on-variant-list-is-not-in-place), and dispatch a
    user class's __i<op>__ rather than its __<op>__, which builds a new object
    and binds it to the local while the caller's object never changes
    (bug-n-augmented-assignment-to-an-unannotated-parameter-silently-loses-the-mutation).

    The marker says AUGMENTED and nothing else; the OPERATOR is already in
    ASTIVal, so one value serves the whole family. It was `PY_BINOP_AUGADD` and
    `+`-only until 2026-09-15, which is why ten operators kept the defect after
    `+` was fixed — and THREE sites tested that one token, two in pyparser.inc
    and one in pasparser_expr.inc that the first generalisation missed. They now
    all ask `PyAugMarkedTok`, which is the only place the set is written down. }
  PY_BINOP_AUGMENTED = 2;
  { `s = s + t`, one dynamic plain name on both sides (AN_ASSIGN) }
  PY_BINOP_SELFADD = 6;
  { ASTSLen on an AN_ASSIGN: `object.__setattr__(self, "x", v)`, the store a
    frozen dataclass allows itself (IRPyFrozenStore) }
  PY_ASSIGN_UNGUARDED = 7391;
  { PyDcOpt: the @dataclass(...) options that change what is generated }
  PYDC_FROZEN = 1;
  PYDC_HASH   = 2;     { unsafe_hash=True }
  PYDC_NOEQ   = 4;
  PYDC_NOREPR = 8;
  PY_PSMEMO_MAX = 8192;   { PyParamTypeFromSites memo entries }
  PY_ENCL_MAX   = 32768;  { enclosing-construct table entries (class/def tokens) }
  PY_ENCL_DEPTH = 256;    { nesting depth the table's build stack holds }
  PY_DVAL_MAX   = 262144; { candidate value-use positions PyBuildDValTable holds.
                            Sized for the whole import closure, not one module:
                            the table spans [0, MainProgramTokCount), which is
                            every planted module, and a NilPy program that
                            imports anything at all already carries ~236k tokens
                            of preamble. On overflow the table stands down and
                            PyDefUsedAsValueByScan answers, so an undersized
                            value is slow and never wrong. }
  PY_PS_HDR_MAX = 64;     { PyParamTypeFromSites: parameters per def it can attribute sites by arity for }
  { `Assigned(x)` desugars at PARSE time into the SAME `x <> 0` AN_BINOP that
    `x <> nil` produces — but FPC treats the two OPPOSITELY for a procedural
    variable: `Assigned(fp)` tests the pointer in every mode, while `fp <> nil`
    under {$MODE DELPHI} CALLS fp and tests the result. Indistinguishable at
    lowering, so the Assigned form is tagged here (ASTSLen, the binop's spare
    marker field, as PY_BINOP_AUGMENTED already uses).
    bug-pascal-procvar-value-context-outside-assignment }
  PAS_BINOP_ASSIGNED = 3;
  { AN_BINOP marker in ASTSLen: this comparison was written PARENTHESIZED, so
    its precedence is explicit and PyBitGuard must not object to it sitting
    next to a bitwise operator — `(x > y) & (y > x)` is exactly what that
    diagnostic asks the user to write.
    bug-nilpy-bitwise-op-rejects-boolean-variable-operand }
  PY_BINOP_PARENED = 4;

  VT_EMPTY   = 0;   { unassigned slot; payload ignored }
  VT_INT     = 1;   { payload = sign-extended Int64 }
  VT_INT64   = 2;   { payload = Int64 }
  { payload = the same 8 bytes, read UNSIGNED. A QWord source boxes here, as FPC
    boxes it as varQWord: a variant carries no other record of unsignedness, so
    `v := q` and `v := 18446744073709551615` printed -1. Every reader that
    takes VT_INT64 takes this as an integer; the ones where the reading shows
    -- write, to-string, to-double, VarType -- read it unsigned. Arithmetic and
    compare stay the signed 64-bit operation they are for VT_INT64, on every
    target alike. Numbered 15, after VT_INTF_TAG: the tags below are dense. }
  VT_QWORD   = 15;
  { FPC's varNull: ASSIGNED, but null. Distinct from VT_EMPTY (never assigned)
    in exactly the ways FPC measures them distinct: VarIsNull/VarIsEmpty,
    ordering (Unassigned < Null < any value), arithmetic (Unassigned wins over
    Null; `Null or 1` is 1 and `Null and 0` is 0, three-valued). A
    conversion of Null to a string, number or Boolean is quiet ('', 0,
    False), unlike FPC's EVariantTypeCastError: the owner's call, 2026-12-10
    ("keep the meta and convert on request"). Pascal only:
    NilPy's None stays VT_EMPTY. No payload, nothing to release. feature-a-a-variant-has-no-null-tag }
  VT_NULL    = 16;
  VT_DOUBLE  = 3;   { payload = IEEE-754 double bits }
  VT_BOOL    = 4;   { payload = 0/1 }
  VT_CHAR    = 5;   { payload = byte in low 8 bits }
  VT_STRING  = 6;   { payload = managed AnsiString ref }
  VT_OBJECT  = 7;   { payload = class instance pointer (NilPy Any/list slots; isinstance) }
  VT_BOUNDMETHOD = 8; { payload = {code, recv} pair pointer (pylib pybound_new) }
  { The RUNTIME DATA LAYOUT this compiler's inline codegen assumes — managed
    block headers, refcount/magic offsets, variant slot shape. It is compared
    against the SAME constant declared by the builtinheap the compile is about
    to link (see ParseUsesUnitBody), and a mismatch is refused.

    Why: a compiler binary has two things that must agree about layout — the
    code it EMITS inline, and the RTL it LINKS. `pinned` keeps them in step by
    freezing compiler/builtin/*.pas beside itself; `./compiler/pascal26` does
    not, and resolves `uses builtinheap` from the LIVE tree. So the moment the
    layout changes under it, that seed builds a compiler whose codegen assumes
    the old layout and whose RTL implements the new one. It COMPILES CLEAN and
    the product dumps core two generations later, which reads as a codegen bug
    in whatever was touched (bug-a-self-host-seed-has-no-versioned-rtl).

    BUMP THIS AND THE TWIN IN compiler/builtin/builtinheap.pas TOGETHER whenever
    a runtime layout changes. A stale seed then has the old number compiled in
    and says so instead of producing a broken compiler; reseed from `pinned`
    (or FPC) and the number matches again. Bumping it costs one reseed; not
    bumping it costs a day. }
  PXX_RTL_LAYOUT_VERSION = 1;

  VT_PYCLOSURE_TAG = 9; { payload = pyeval closure object (refcounted RAW2 block) }
  { payload = lifted bound-fn object (pyboundfn_new; also a refcounted RAW2
    block). A SEPARATE tag from 9 rather than a reuse of it: the tag-9 consumers
    read PClosureObj(payload)^.Cidx, which is a different record, so a bound-fn
    riding as a 9 would be interpreted at the wrong offsets. It used to ride as
    VT_EMPTY ("a bare payload"), and VT_EMPTY matches nothing in the variant
    clear/retain emitters — so the slot was never managed and every escaping
    closure leaked its object and everything the object had retained
    (bug-nilpy-bound-fn-closure-objects-are-never-freed). Run-time DISPATCH
    still keys on the object's magic (pyboundfn_is), never on this tag; the tag
    exists so the slot is reclaimed. }
  VT_BOUNDFN_TAG = 10;

  { WHICH VARIANT TAGS CARRY A REFCOUNTED OBJECT — the one list, as a range.

    It was FOUR independent lists (the x86-64 EmitVariantClear/EmitVariantRetain
    in ir_codegen.inc, the portable PXXVarClear/PXXVarRetain in builtinheap.pas,
    PyVarSlotIsObj in pylib.pas, and promocore's ClearVariantSlot which knew
    none of them). They agreed only because a bug had just been through and made
    them agree. **The failure mode is silent**: a tag added to the emitters and
    missed in the portable twin does not crash, produces no wrong value, and
    fails no test — the slot is simply never released and the only symptom is
    RSS. That is how VT_BOUNDFN_TAG survived four investigation rounds and two
    "fixed, verified" commits that did not move the slope
    (bug-nilpy-bound-fn-closure-objects-are-never-freed,
    refactor-a-variant-object-tag-list-lives-in-four-places).

    The tags are contiguous on purpose. **Keep them contiguous**: a new
    object-carrying tag goes at VT_OBJ_LAST + 1 and bumps this bound, which is
    one edit instead of four.

    What must stay OUT, and why the range has an upper bound at all:
    VT_CLASSREF_TAG (11) is a static RTTI address, VT_CALLABLE_TAG (12) a code
    address or a BORROWED heap callable, VT_BTYPE_TAG (13) a plain integer code.
    None of them owns a heap block, and retaining one would read a refcount
    header that does not exist.

    Mirrored — necessarily, since a builtin unit cannot see this file — in
    compiler/builtin/builtinheap.pas and compiler/builtin/pylib.pas. ONE mirror
    per unit, each carrying the "must match defs.inc" note; that is still four
    copies of two NUMBERS, which a reader can diff, rather than four copies of a
    LIST, which nobody noticed had drifted. }
  VT_OBJ_FIRST = 7;    { = VT_OBJECT }
  VT_OBJ_LAST  = 10;   { = VT_BOUNDFN_TAG }

  { payload = a class's RTTI blob address — a NilPy CLASS used as a VALUE
    (`cls = A`, `{"a": A}[k](x)`, `A` passed as an argument). Its own tag rather
    than a bare integer because that is the whole point: a compiled def, a
    pyeval closure and a lifted bound-fn all ride as integers here, so an
    untagged blob address was indistinguishable from a code address and
    `cls(3)` jumped INTO the RTTI blob (feature-nilpy-class-as-a-value; the
    same tag confusion bug-nilpy-calling-a-non-callable-segfaults describes).

    The payload is a STATIC data address, never a heap block, so this tag must
    stay OUT of the variant clear/retain object-tag lists — retaining it would
    read a refcount header that does not exist. }
  VT_CLASSREF_TAG = 11;

  { payload = something CALLABLE that the slot does not own — usually a plain
    compiled routine's CODE ADDRESS (a NilPy `def` reaching a variant without
    going through pybound_new/pyboundfn_new: `{"a": add}[k](1, 2)`,
    `[add][0](1, 2)`, a def handed to a `Callable[...]` parameter), and also a
    BORROWED heap callable — an inline lambda in an argument position.

    Its own tag for the same reason VT_CLASSREF_TAG above has one, and it is the
    LAST arm of that family: such an address used to box as VT_INT64 (2),
    because the boxing tag is chosen from the source's TTypeKind and tyPointer
    maps to VT_INT64. So a code address and an INTEGER wore one tag — measured
    across the whole .npy corpus, tag 2 was 106 legitimate callees — and the
    callee guard could not refuse tag 2 without breaking every one of them.
    `(3 + 4)(x)` therefore jumped to address 7 and dumped core, and no test on
    the tag could have stopped it (bug-nilpy-calling-a-non-callable-segfaults,
    feature-nilpy-a-callable-value-needs-its-own-variant-tag). With this tag the
    guard becomes an ALLOW-list and the int case closes with everything else.

    Stamped in the backends' variant-boxing tag selection, keyed on the SOURCE
    IR node (IRSrcIsCallable) rather than on its type kind — the type kind is
    exactly the thing that cannot tell these apart.

    The payload is USUALLY a static code address; it may also be a BORROWED heap
    callable (an inline lambda in an argument position — see IRSrcIsCallable).
    Either way the slot does NOT own it, which is why this tag stays out of the
    variant clear/retain object-tag lists: that is the lifetime these values
    already had while they wore VT_INT64. A callable whose slot must OWN the
    object is boxed by pyvar_of_callable and gets VT_PYCLOSURE/VT_BOUNDFN
    instead. Run-time dispatch never keys on this tag — PyCallableObj tells the
    shapes apart by the object's magic — so the tag is purely what lets the
    callee guard SEE that a payload is code. }
  VT_CALLABLE_TAG = 12;

  { payload = a PYBT_* code (pylib) — a BUILTIN TYPE used as a VALUE: `t = str`,
    `string_types = (str,)`, `isinstance(s, text_type)`. The sibling of
    VT_CLASSREF_TAG for the types that are NOT user classes: `str`/`int`/`bytes`
    have no RTTI blob to point at, so they need a payload space of their own.

    A small code rather than a synthesized RTTI blob riding tag 11: a `str`
    VALUE is variant tag 6, not an object carrying an RTTI pointer, so the
    ancestry walk a fake blob would buy is unreachable for the scalar types and
    isinstance must switch on the variant tag either way. The blob would have
    bought only repr, at the price of a record that looks like a class to every
    consumer that walks one.

    The payload is a plain integer code — no address, no heap block — so this
    tag stays OUT of the variant clear/retain object-tag lists for the same
    reason VT_CLASSREF_TAG does. bug-n-a-type-name-is-not-a-first-class-value }
  VT_BTYPE_TAG = 13;

  { payload = the INSTANCE pointer of a COM/ARC interface value. An interface
    value IS one machine word -- FPC's ABI, and SizeOf(IIntf) = 8 in pxx and in
    fpc 3.2.2 -- so it fits the existing payload exactly and nothing widens.

    ITS OWN TAG, DELIBERATELY OUTSIDE VT_OBJ_FIRST..VT_OBJ_LAST, and that is the
    whole design decision. Those tags are released through the HEAP-BLOCK
    protocol (rc at [p-16], guarded by the [p-8] population tag). An interface
    is released through `_Release` in the IMT, which runs the class's own
    destructor logic. Putting this tag inside the range would call the wrong
    release on every boxed interface -- a manual-lifetime Pascal instance's
    population tag makes PXXObjRelease a NO-OP, so the refcount would simply
    never come down and the object would never be freed. Silent, and only
    visible as RSS, which is the failure mode that range's own note describes.

    The slot has room for {tag, instance} and NOT for an interface id, which is
    why PXXIntfComIMTOf exists: it finds a REFCOUNTED IMT from the instance
    alone, and refuses (nil) rather than guessing when the class implements only
    non-refcounted interfaces. See RTTI_IF_ID_COM above for why guessing is not
    available -- under {$interfaces corba} the first three IMT slots are the
    interface's own methods.

    The boxing itself is NOT a VariantTagForTk arm: that function keys on
    TTypeKind alone and an interface is tyRecord there, indistinguishable from a
    plain record, which must keep refusing. It is recognised in ir.inc's
    assignment lowering, where the AST node is still in hand and
    NodeIsInterface can answer, and lowered to a PXXVarSetIntf call -- which is
    also why no backend needs a boxing edit.
    bug-p-a-variant-cannot-hold-an-interface }
  VT_INTF_TAG = 14;

  { Bounds of the NESTED for-target tables in pyparser.inc. Named constants, not
    High() over the array: this dialect's High() on the inner dimension of a 2-D
    array does not answer the inner bound, and a nested target of two names was
    refused as "too many names". }
  PY_FOR_NEST_SLOTS = 31;   { target-list slots that may hold a group }
  PY_FOR_NEST_NAMES = 7;   { names inside one group }
  PY_NEST_RECS = 1023;     { live nested-target records (PyNestRec*), all depths }

  { Population tag a PXXObjAlloc-headered instance carries at [inst-8] — MUST
    match PXX_OBJ_MAGIC in compiler/builtin/builtinheap.pas. Odd value, so it
    can never equal a plain block's allocator size word (always a multiple of
    8); the variant clear/retain emitters test it before touching [inst-16]
    (feature-nilpy-object-reclamation). }
  PXX_OBJ_MAGIC_TAG = $505942F1;

  { The cached-ASCII bits of the managed-block meta word — MUST match
    PXX_FLAG_ASCII ($0400) and PXX_FLAG_ASCII_KNOWN ($1000) in
    compiler/builtin/builtinheap.pas. Meta sits at [handle-24] (PXX_HDR_META = 0
    from the block base, PXX_HDR_SIZE = 24).

    The compiler needs them because x86-64 does not CALL the two Pascal helpers
    that keep the cache sound — it inlines both PXXStrUnique (the byte-mutation
    choke point) and the symbol-target SetLength — so the emitted code has to
    forget the cache itself. Every other backend routes through the helpers and
    needs nothing here. }
  PXX_ASCII_CACHE_BITS = $1400;

  { PROMOTABLE INT tag block (feature-a-promotable-int). The whole family claims
    a CONTIGUOUS block up front, while it is free, rather than being scattered
    into whatever gaps exist when each class lands.

    WHY, precisely — an earlier wording here said tags "can never be renumbered,
    because Pascal compares VarType() against documented constants and variants
    are serialized", and that justification is FALSE. It sent a session off
    escalating a routine numbering choice into a language-wide decision before
    anyone checked it (rejected/decide-variant-tag-space-is-a-language-wide-
    commitment). Checked: lib/rtl/variants.pas explicitly disclaims FPC's
    TVarData model ("that is our model, not FPC's"), our numbers never matched
    FPC's varXxx anyway (VT_INT=1 vs varNull=1, VT_DOUBLE=3 vs varInteger=3 —
    only VT_EMPTY=0 coincides), and NO tag reaches a durable format: json.pas
    reads VT_INT/VT_INT64 to pick a rendering but emits text, and promocore's
    "binary serialization" is a bignum encoding, not a tag. Renumbering costs a
    refactor across the files that mention VT_, nothing more.

    The block is still the right shape, for the honest reason: a FAMILY that is
    tested as a range (`>= VT_PROMO_BASE`) wants contiguity, and retrofitting
    that onto scattered numbers is the refactor you would rather not do. Reserve
    when a family is foreseeable; do not treat a number as immutable. Only the first two are implemented; the rest
    are reserved for the pointer-tagged family the ticket keeps in reserve.
    Base is far above FPC's varXxx range (which tops out in the hundreds) so a
    future FPC addition cannot collide. }
  { The in-memory storage discriminator of a promotable-int SLOT — distinct from
    the VT_PROMO_* variant tags above, which only apply when a promotable int is
    boxed inside a variant. INLINE is 0 on purpose: the ordinary managed
    zero-init then leaves a fresh promo variable holding inline 0, which is the
    correct initial value for free. }
  PROMO_TAG_INLINE = 0;   { payload = the machine integer itself }
  PROMO_TAG_HEAP   = 1;   { payload = pointer to the heap bignum (stage 2b) }
  PROMO_TAG_OFFSET = 0;   { byte offset of the tag word within the slot }

  VT_PROMO_BASE     = 8192;
  { Payload of a BOXED promo int is a managed STRING holding the exact decimal
    — pylib.pas is the authority and says so at its VT_PROMO_INT64 sites. These
    tags describe the VARIANT, and the inline-machine-int / heap-bignum-pointer
    split belongs to the SLOT discriminator (PROMO_TAG_INLINE/HEAP just above),
    which is the very distinction the paragraph above draws. Both lines below
    used to state the SLOT semantics here, which sent a reader to suspect
    tools/pxx-gdb.py of decoding a number as an address; that tool is CORRECT. }
  VT_PROMO_INT32    = 8192;  { payload = managed string, the exact decimal }
  VT_PROMO_INT64    = 8193;  { payload = managed string, the exact decimal }
  VT_PROMO_RESERVED = 8194;  { 8194..8199 reserved: tagged classes (promoint31/63) and wider inline }
  VT_PROMO_LAST     = 8199;

  { Which Python kind a TPyList was built as. list, tuple and set share ONE
    representation, so a class test cannot tell them apart — isinstance() and
    type().__name__ read this instead. MUST match pylib.pas's PYSEQ_* block;
    mirrored here for the same reason the VT_ tags above are.
    (bug-nilpy-list-tuple-and-set-are-indistinguishable-to-isinstance) }
  PYSEQ_LIST  = 0;
  PYSEQ_TUPLE = 1;
  PYSEQ_SET   = 2;
  PYSEQ_FROZENSET = 3;   { a frozenset: the same value as a set, its own kind because repr, type() and isinstance all SHOW the difference }

  { Exit status of a program killed by an UNHANDLED exception. 217 is the FPC /
    Delphi runtime-error code for it, and shells and test harnesses branch on
    it — exiting 1 made an unhandled raise indistinguishable from an ordinary
    program that chose to return failure. RunError(217) already exited 217; only
    the exception runtime's own terminal path disagreed.
    bug-a-unhandled-exception-exits-1-not-217 }
  EXITCODE_UNHANDLED_EXCEPTION = 217;

  EXC_FRAME_SIZE = 80;
  EXC_JMP_OFFSET = 8;
  EXC_FRAME_SIZE_386 = 32;
  EXC_JMP_OFFSET_386 = 8;
  EXC_FRAME_SIZE_ARM32 = 48;
  EXC_JMP_OFFSET_ARM32 = 8;
  EXC_FRAME_SIZE_A64 = 128;
  EXC_JMP_OFFSET_A64 = 16;
  EXC_FRAME_SIZE_RV32 = 32;   { [0]=prev EXC_TOP, jmpbuf (s0,sp,ra) at +8 }
  EXC_JMP_OFFSET_RV32 = 8;
  EXC_FRAME_SIZE_XT = 32;     { [0]=prev EXC_TOP, jmpbuf (a15,sp,a0) at +8 (Call0) }
  EXC_JMP_OFFSET_XT = 8;
  { Windowed needs a bigger jmpbuf than Call0's three words, because restoring a
    windowed frame means restoring the two SAVE AREAS the window handlers read
    rather than three registers: 11 words = the try frame's a0-a3, its a4-a7,
    the stub's own return address and sp, and the try frame's CALLER's sp (which
    is where a4-a7 live). Measured, not derived --
    devdocs/dev/xtensa-windowed-spill-probes.md, "A windowed longjmp that uses
    no privileged instruction". }
  EXC_FRAME_SIZE_XTW = 64;    { [0]=prev EXC_TOP, 11-word jmpbuf at +8 }
  EXC_JMP_OFFSET_XTW = 8;
  { How deeply `try` may nest in one windowed-xtensa body: each depth owns a
    fixed frame slot (XtensaExcFrameAddrW), so this is 64 bytes of table, not
    of stack -- a body only pays for the depths it reaches. }
  XT_EXC_MAX_SLOTS = 32;

  { Data-ref sentinel base for class-reference (metaclass) values. A fixup with
    DataOff = -(CLASSREF_DATAREF_BASE + ci) is patched to UClsRTTIOff[ci] after
    EmitRTTI, then resolved to a real address by writeELF. Must clear the -100
    (RTTI registry) / -101 (resource table) sentinels with room for every ci. }
  { Callable-signature record, one per NilPy `def`, emitted STATICALLY (never
    allocated, never freed) so a slot pointing at one still owns nothing and no
    retain/release behaviour changes anywhere. That non-owning property is the
    whole reason this shape was chosen over routing defs through the owned
    callable path -- do not trade it away for convenience.

    All fields 8 bytes, matching the RTTI blobs next door:
      +0  code address        (patched by AddMethodFix, like RTTI_METH)
      +8  ReqN                user-space params with NO default (Self excluded)
      +16 TotN                user-space params in total (Self excluded)
      +24 StarIdx PLUS ONE    0 = no `*args`; folded in here rather than left
                              beside the pointer in TPyBound, so one concept
                              keeps one mechanism
      +32 defaults array ptr  TotN VARIANTS (16 bytes each: {VType, Payload}),
                              indexed by user-space parameter number

    Only slots [ReqN, TotN) are ever read: Python requires defaults to be
    TRAILING and NilPy matches (see ProcParamHasDefault, "Trailing params
    only"), so the two counts already say which parameters have one and a
    has-default bitmask would be redundant state.

    A slot the compiler has not filled holds PYSIG_DFLT_UNSET, NOT zero. Zero
    is VT_EMPTY, which is ALSO how `None` is represented -- so an unfilled slot
    and a legitimate `lo=None` would be indistinguishable, and a consumer would
    silently pass None where a string default belongs. That is this repo's
    expensive failure shape (a plausible wrong value far from the cause), so the
    unfilled state gets a tag no variant can legally wear and any consumer must
    treat it as a hard error rather than a value. }
  PYSIG_SIZE       = 48;
  { An illegal variant tag, so "never filled in" cannot be mistaken for a value.
    Deliberately NOT 0: see the layout note above -- 0 is VT_EMPTY is None. }
  PYSIG_DFLT_UNSET = -1;
  { ...and one with a TEXT: the payload is the address of 8 bytes of length and
    the bytes. The runtime makes a string of it at the first use (PySigSlot,
    pylib): a managed string cannot be baked. }
  PYSIG_DFLT_TEXT = -2;
  { The payload of a None that means "this dataclass field was not given":
    pylib's pydc_omitted reads it. Were it ever taken for a value, it is None. }
  PYSIG_DCFIELD_PAY = $5D0CF1E1D;
  PYSIG_OFF_CODE   = 0;
  PYSIG_OFF_REQN   = 8;
  PYSIG_OFF_TOTN   = 16;
  PYSIG_OFF_STAR   = 24;
  PYSIG_OFF_DFLTS  = 32;
  { +40: TotN POINTERS, one per declared parameter, each to a NUL-terminated
    name in .data. What a KEYWORD argument passed through a callable value
    matches against -- the box carries a code address, so without the names
    there is nothing for `f(x, final=True)` to bind `final` to and it failed as
    `undefined variable (final)`. Same record as the defaults rather than a
    second mechanism: one carrier answers every signature question.
    bug-n-a-keyword-argument-through-a-callable-value-is-undefined }
  PYSIG_OFF_NAMES  = 40;
  { A flag in the STAR word (whose low byte is the star index + 1; nothing
    reads the word otherwise): the names array carries ONE MORE pointer after
    the TotN parameter names, to the def's own NAME -- what `f.__name__` and
    repr() answer for a function value. Python's spelling: the last component
    of a qualified name, `<lambda>` for a lambda.
    What makes it the qualified name (`K.`, `outer.<locals>.`) stands right in
    front of it, after a zero byte. The messages about a wrong call name the
    def too; on ESP, where .data is RAM, it is there only when the program
    reads `.__name__` / `.__qualname__`. bug-n-a-function-value-has-no-name }
  PYSIG_STAR_HASFNAME = 256;
  { ...and one more after the name, to the def's docstring, when it has one and
    the program reads `__doc__`. }
  PY_MARK_START = -990001;
  PY_MARK_END = -990002;
  PY_MARK_POP = -990003;
  PYSIG_STAR_HASDOC = 512;
  { ...and one after that, to its parameters as written (PyNoteHdr), when the
    program reads __annotations__, __defaults__ or their like. }
  PYSIG_STAR_HASHDR = 1024;
  { a @staticmethod: the receiver it is called with is not an argument }
  PYSIG_STAR_STATIC = 2048;
  { ...and bits 16..23 of the same word: the `**kwargs` collector's USER-SPACE
    slot PLUS ONE (0 = none). The collector is not counted in ReqN/TotN and has
    no name or default slot; the dynamic bridge builds the dict it receives.
    feature-n-a-kwargs-collecting-callee-through-a-callable-value }
  PYSIG_STAR_KWSHIFT = 16;
  { ...and bits 24..31: the first parameter behind a bare `*`, PLUS ONE. ReqN
    counts the parameters in front of it alone. }
  PYSIG_STAR_KOSHIFT = 24;

  { ResolveDataRefSentinel's answers (emit.inc). It is the ONE decoder for the
    families below -- compiler.pas's fixup loop and wasm32's late-cell pass both
    ask it, rather than each carrying a copy of an ordering that is only correct
    read top to bottom. }
  DATAREF_NOT_SENTINEL = 0;   { off >= 0: an ordinary Data[] offset }
  DATAREF_RESOLVED     = 1;   { the target offset is known }
  DATAREF_DROP         = 2;   { no such table in this module; drop the fixup }
  DATAREF_UNRESOLVED   = 3;   { a diagnostic is returned with it }

  { ...and WHICH family answered, because the two callers say different things
    about the same failure: for a record descriptor wasm32 names its customers
    (a metaclass value, an ARC record copy) and compiler.pas names the
    relocation. Neither wording is right for the other. }
  DRK_NONE     = 0;
  DRK_MODTABLE = 1;   { -100 RTTI registry, -101 resource table }
  DRK_PYSIGD   = 2;
  DRK_PYSIG    = 3;
  DRK_TYPEINFO = 4;
  DRK_ENUMRTTI = 5;
  DRK_RECRTTI  = 6;
  DRK_CLASSREF = 7;

  CLASSREF_DATAREF_BASE = 100000;
  RECORD_RTTI_DATAREF_BASE = 200000;
  SYM_RTTI_DATAREF_BASE = 300000;
  { TypeInfo(TEnum): DataOff = -(ENUM_RTTI_DATAREF_BASE + etid), patched to
    EnumTypeRTTIOff[etid] after EmitRTTI. Must be the MOST negative base, and its fixup
    branch must be tested FIRST -- the classref branch matches everything <= -100000. }
  ENUM_RTTI_DATAREF_BASE = 400000;
  { Widened TypeInfo(T) (scalar/string/class/record — see TypeInfoReq* above):
    DataOff = -(TYPEINFO_REQ_DATAREF_BASE + reqIdx), patched to TypeInfoReqOff[reqIdx]
    after EmitTypeInfoHeaders (which itself runs right after EmitRTTI). MUST be the
    most negative base and tested FIRST of all of them -- otherwise the ENUM/
    RECORD/CLASSREF branches below would swallow it. }
  { Address of proc pi's PYSIG record: DataOff = -(PYSIG_DATAREF_BASE + pi),
    patched to ProcSigOff[pi] after EmitPySignatures.

    MUST be the most negative base and tested FIRST in compiler.pas's fixup
    chain -- every branch below matches anything at least as negative as its own
    base, so an unordered branch swallows this one. Same trap the ENUM-vs-
    CLASSREF and TYPEINFO-vs-ENUM comments next door already record.

    Rides the EXISTING IR_SET_LIT node rather than a new IR op: that node emits
    `EmitDataRef(IRIVal)` (or the target's EmitLoadDataRef*) on all five
    backends, which is byte-for-byte what the classref sentinel does, so a
    negative sentinel passes through untouched. No backend change, no new op. }
  { Address of proc pi's DEFAULTS ARRAY: DataOff = -(PYSIGD_DATAREF_BASE + pi),
    patched to ProcSigDfltOff[pi] after EmitPySignatures. Its own base rather
    than loading the pointer out of the record at run time: the def-time store
    then needs no pointer arithmetic through the record, just this address plus
    k*16. MUST be tested before PYSIG_DATAREF_BASE -- it is more negative, and
    every branch matches anything at least as negative as its own base. }
  PYSIGD_DATAREF_BASE = 700000;
  { The sentinel's index is a PENDING-SLOT index (see AN_PYSIGDSLOT), because a
    def's header is parsed before its Proc exists. PY_MAX_DFLT_PEND bounds the
    number of unbakeable defaults in one module. }
  PY_MAX_DFLT_PEND = 8192;
  PYSIG_DATAREF_BASE = 600000;
  TYPEINFO_REQ_DATAREF_BASE = 500000;
  { TypeInfoReq categories (see TypeInfoReqCat/Key/Off below) and cap. }
  TYPEINFO_REQ_CAT_ORD    = 1;  { scalar/ordinal/string TTypeKind: key = Ord(TTypeKind) }
  SPEC_DECL_EMITTED = -7719;   { IVal of the `specialize` token of a declaration EmitSpecDecl wrote }
  TYPEINFO_KEY_CLASSREF = 1000;  { TYPEINFO_REQ_CAT_ORD keys that are no TTypeKind: TClass, }
  TYPEINFO_KEY_WIDESTR  = 1001;  { WideString / UnicodeString, }
  TYPEINFO_KEY_WIDECHAR = 1002;  { WideChar / UnicodeChar }
  TYPEINFO_KEY_DATETIME = 1003;  { TDateTime, then TDate and TTime: Doubles with a name of their own }
  TYPEINFO_KEY_DATE = 1004;
  TYPEINFO_KEY_TIME = 1005;
  TYPEINFO_REQ_CAT_CLASS  = 2;  { class type: key = UCls index }
  TYPEINFO_REQ_CAT_RECORD = 3;  { record type: key = UCls index (UClsIsRecord) }
  { A NAMED structural type — subrange, set, procedural type, string[N] — where
    the type's OWN name is the answer: key = alias-table index. FPC's real rule
    is "a DISTINCT type carries its own typeinfo", and a plain `TMyInt = Integer`
    is not distinct — measured against FPC 3.2.2, TypeInfo(TMyInt) reports
    `LongInt`, not `TMyInt`, while TypeInfo(TSub = 1..10) reports `TSub`. We do
    not track `type X = type Y` distinctness, so we approximate it by structure:
    an alias that DEFINES something (AliasIsSub / AliasProcSig / AliasStrCap /
    tySet) keeps its own name, a plain rename passes through to the base type's.
    That reproduces every measured case. }
  TYPEINFO_REQ_CAT_ALIAS  = 4;
  { A named ARRAY type — `TArr = array[0..3] of Integer` / `TDyn = array of
    Integer`. Its own category because arrays live in their OWN name table
    (ArrType*, FindArrayType), not the alias table: key = ArrType index.
    ArrTypeIsDyn is the whole kind decision — 21 tkDynArray vs 12 tkArray. An
    array type always DEFINES something, so it always keeps its own name. }
  TYPEINFO_REQ_CAT_ARRAY  = 5;
  { An ENUM, key = enum type id. A header like every other category: Kind 3
    (tkEnumeration), the enum's name, DataPtr = the enum's own RTTI blob (what
    GetEnumName reads). Until 2026-11-19 TypeInfo(TEnum) returned the BLOB
    itself, so TypeInfo had two shapes and a header reader crashed on an enum.
    typinfo.pas's enum readers accept either shape (EnumBlobOf).
    bug-a-typeinfo-does-not-return-one-shape-of-pointer }
  TYPEINFO_REQ_CAT_ENUM   = 6;
  MAX_TYPEINFO_REQ = 4096;
  { The TTypeData payload a TypeInfo header's DataPtr points at: TEN uniform
    8-byte slots, the same discipline TTypeInfoHdr itself uses
    (feature-typeinfo-ttypedata-payloads). FPC's TTypeData is a VARIANT record
    keyed on TTypeKind; ours is one fixed shape, because real code reaches RTTI
    through the typinfo UNIT's declarations, which WE supply -- so no
    BYTE-LAYOUT parity with FPC is owed, and only the VALUES are diffed against
    it. A kind with nothing to say for a slot leaves it zero, which is what lets
    one shape serve every category instead of a second code path per kind.
      +0  OrdType   Ord(TOrdType) for an ordinal; the ELEMENT's TOrdType for
                    tkSet; 0 when the kind has none
      +8  FloatType Ord(TFloatType) for tkFloat; 0 otherwise. Its OWN slot
                    rather than an overlay on OrdType, because the consumer
                    spells it `td^.FloatType` and a fixed-shape record has no
                    variant part to spell it through -- 8 bytes buys the reader
                    the name it already uses.
      +16 MinValue  ordinal low bound; 0 for a string[N]
      +24 MaxValue  ordinal high bound; N for a string[N]. otUQWord's 2^64-1
                    does not fit a signed slot, so it is the BIT PATTERN (-1)
                    and the reader casts -- which is exactly what FPC's own
                    32-bit MaxValue does to LongWord (measured: it prints -1).
      +32 ElemKind  Ord(TTypeKind) of the element/component type, 0 = none
      +40 ElemRef   -> the element type's OWN RTTI blob (PEnumRTTI for an enum
                    element, PClassRTTI for a class one), nil when it has none.
                    The TPropInfo.TypeRef idiom, deliberately NOT a nested
                    PTypeInfo: a nested header would mean emitting type info for
                    types the program never named in a TypeInfo() call.
      +48 ElemSize  bytes per element (arrays, sets); 0 for a scalar
      +56 ElemCount total element count of a static array
      +64 DimCount  static array: dimension count; dynamic array: nesting depth
      +72 DimsPtr   -> DimCount {Lo:Int64; Hi:Int64} pairs; nil for a dyn array
    Classes and records do NOT get one: their DataPtr already points at the
    TClassRTTI / record layout descriptor typinfo.pas has always read there, and
    re-pointing it would break every existing reader. }
  TYPEDATA_SIZE = 80;
  TYPEDATA_DIM_SIZE = 16;   { one {Lo,Hi} pair in the DimsPtr table }

{ THE RECORD LAYOUT DESCRIPTOR -- the blob EmitLayoutRTTI writes and
  PXXRecordZeroManaged / PXXRecordRetain / PXXRecordRetainIntf /
  PXXRecordReleaseIntf / PXXRecordRelease / PXXClassFinalize walk. It had no
  written-down format at all until 2026-09-07: the shape lived in twelve offset
  expressions split across compiler/rtti_emit.inc (the writer) and
  compiler/builtin/builtinheap.pas (the reader).

    +0   Int32  Kind        1 = record-format layout (a CLASS's descriptor uses
                            the identical format, so PXXRecordRelease consumes
                            both; kind 2 at this offset is the DYN-ARRAY
                            descriptor, a DIFFERENT blob -- see the trap below)
    +4   Int32  Size        SizeOf the record / instance
    +8   Int32  MemberCount
    +12  member[MemberCount], 16 bytes each:
           +0  Int32 Offset      of the field within the record/instance
           +4  Int32 Kind        1 string, 2 dyn array, 3 nested record,
                                 4 COM interface, 5 variant, 6 NilPy
                                 class-typed field, 7 promotable int (which
                                 overloads TypeRef to carry its slot SIZE,
                                 because that width is per-target)
           +8  Int32 ArrCount    fixed-array element count, else 0
           +12 Int32 TypeRef     SELF-RELATIVE to THIS SLOT (member+12), not to
                                 the blob, so the reader spells it
                                 `Pointer(memberPtr + 12 + typeRef)`
    then dyn[] for the kind-2 members, 20 bytes each:
           +0  Int32 Kind = 2   +4 ElSize   +8 Depth   +12 BaseKind
           +16 Int32 BaseTypeRef  self-relative to dynDescOff + 16

  THE TRAP, AND IT WOULD BE SILENT. `Int64(desc) + 12` occurred eight times in
  builtinheap.pas and only six of them were this header size. The other two are
  `baseKind := PInt32(Int64(desc) + 12)^` in PXXDynArrayRelease and
  PXXDynSetLen, walking the DYN-ARRAY descriptor above, where 12 is BaseKind's
  own offset. One literal, two blobs, one file: a blind sed over it corrupts
  every dynamic-array release in the RTL and nothing about it looks wrong. The
  discriminator is the assignment target (memberPtr vs baseKind), never the
  constant -- which is why the six header uses are now spelled
  PXX_REC_DESC_HDR and the two BaseKind ones are still 12.

  EXTENDING IT: ADD A MEMBER KIND, DO NOT GROW THE HEADER. The obvious way to
  announce something new -- e.g. the record-operator pointers of
  feature-p-dynamic-arrays-of-records-with-class-operators -- is
  a Flags word at +12 with the payload at the end of the blob. Do not.

  THE DESCRIPTOR IS A BOOTSTRAP INTERFACE, not merely a compiler/runtime one.
  Every `make compiler/pascal26` runs the OLD emitter against the NEW runtime:
  the seed binary writes stage-1's Data[] with ITS OWN EmitLayoutRTTI while
  linking stage-1's builtinheap.pas out of the working tree.

  Seeding from the PIN is not an escape, and the reason is WHERE the seed goes,
  not what the pinned binary does. Run in place, `stable_linux_amd64/default/
  pinned` resolves its own snapshot builtin (measured with `--where`), which is
  why the `pinned builds live lib/rtl` gate row is a coherent pair. But seeding
  means COPYING it to compiler/pascal26 -- the recovery line in the
  $(COMPILER_STAMP) recipe spells that out -- and from there its bdir is the
  live compiler/builtin/ like any other seed.

  So a header resize leaves stage-1 reading its own descriptors from +16 while
  they were written at +12, and the failure is not a 4-byte skew that lands
  somewhere harmless: memberPtr starts at member0+4, so the walk takes
  member0.Kind as an Offset, member0.ArrCount as a Kind and member0.TypeRef --
  a self-relative delta -- as the ARRAY COUNT, then loops that many times
  calling PXXStrDecRef on recAddr + garbage. In a compiler, with no diagnostic.
  Measured 2026-09-07 with a counter in EmitLayoutRTTI: compiling
  compiler/compiler.pas emits 19 record layout descriptors, 1 to 3 members
  each, so stage-1 walks them and the window is not theoretical.

  AND THE FPC BOOTSTRAP CHAIN DOES NOT HIT IT, WHICH IS THE WORST PART.
  `make bootstrap` is fpc -> FPC_COMPILER -> BUILD_COMPILER -> VERIFY_COMPILER,
  and every one of those carries the NEW emitter; each also links the LIVE
  compiler/builtin/, because a $(PXX_TMP)-located binary finds no builtin dir
  beside itself (--where prints [MISSING] for it) and falls through to the
  CWD-RELATIVE last resort in ParseUsesUnitBody. For `make` that CWD is the repo
  root, which is what makes "the live tree" true.

  THAT IS A PRECONDITION, NOT A PROPERTY THAT ANNOUNCES ITS OWN VIOLATION, and
  this comment claimed otherwise for one commit. `compiler/builtin/` relative to
  the CWD resolves against whatever tree the CWD sits in, and there are twenty
  directories on this box with one. Measured three ways (the middle row is the
  one that matters and the one a scratch-dir probe cannot see):

    no compiler/ at all   LOUD -- `unit source not found: builtinheap`
    a SIBLING checkout    SILENT -- that tree's builtinheap is parsed instead
    the repo root         correct

  The silent row was proved by poisoning a copy with an unresolvable identifier
  in a real declaration and watching the error name it; appending text after the
  unit's `end.` does NOT prove it, because nothing parses that.

  So under a header change the FPC chain is coherent at every stage and the
  locally-seeded chain is not -- and BOTH pass their own checks. `bootstrap`
  runs `cmp $(BUILD_COMPILER) $(VERIFY_COMPILER)` and it matches; the local loop
  prints `converged`; both binaries self-reproduce. The ONE instrument that
  would see it is the release property the two chains exist to compare -- that
  a bootstrap from fpc 3.2.2 is byte-identical to the pin-derived binary. A
  format skew lives exactly in the gap between them, and it would arrive as a
  release-blocking sha difference with nothing else red.

  A NEW MEMBER KIND has no such window. ArrCount = 0 makes the entry inert in
  all six walks -- every one is `while j < arrayCount` over a `case kind of`
  with no else arm -- so an old runtime walking a new blob does nothing with it
  and a new runtime walking an old blob never sees one. Both directions safe,
  which is exactly what a self-hosting build requires. }
  REC_DESC_HDR_SIZE = 12;   { the same number as PXX_REC_DESC_HDR in
                              compiler/builtin/builtinheap.pas -- two copies
                              because a builtin unit cannot use the compiler's
                              constants; asserted equal by the Makefile row
                              `record descriptor header size agrees` }

  SYS_READ  = 0;
  SYS_WRITE = 1;
  SYS_OPEN  = 2;
  SYS_CLOSE = 3;
  SYS_LSEEK = 8;
  SYS_EXIT  = 60;
  SYS_EXIT_GROUP = 231;
  SYS_BRK   = 12;
  SYS_MMAP  = 9;
  { Heap arena reserved per mmap call. We allocate via mmap, not brk, so our
    bump heap never collides with libc/GTK malloc (which owns the program
    break). 256 MB is lazily committed by the kernel — only touched pages use
    RAM. Fits in an imm32 for `add r/m64, imm32`. }
  HEAP_ARENA_SIZE = $10000000;
  STDOUT    = 1;

  LOAD_ADDR        = $400000;
  ELF_HEADER_SIZE  = 64;
  PROG_HEADER_SIZE = 56;
  { THREE program headers on a hosted image: PT_LOAD(code, R+X),
    PT_LOAD(data+bss, R+W), PT_GNU_STACK (RW/no-X --
    bug-elf-missing-pt-gnu-stack: newer kernels refuse an image that asks for
    an executable stack). It was two until the code/data split, and the code
    started right after the headers then as it does now -- so THIS CONSTANT AND
    THE PHDR COUNT ARE ONE FACT SPELLED TWICE, and the writers assert they
    agree rather than trusting it. feature-a-second-pt-load-so-data-is-not-executable }
  CODE_OFFSET      = ELF_HEADER_SIZE + PROG_HEADER_SIZE + PROG_HEADER_SIZE +
                     PROG_HEADER_SIZE;
  { --ldso-runnable (WriteLdsoBlock): 6 dynamic entries, DT_HASH (16), one
    null symbol (24), a one-byte string table padded to 8. }
  LDSO_DYNAMIC_SIZE = 6 * 16;
  LDSO_BLOCK_SIZE   = LDSO_DYNAMIC_SIZE + 16 + 24 + 8;

  { Compile targets. x86-64 is the native/self-host target; others are
    cross-only and grow op-by-op (unsupported constructs error, never
    mis-compile). See devdocs/progress/*/feature-target-i386.md. }
  TARGET_X86_64 = 0;
  TARGET_I386   = 1;
  I386_CS_SAVE_MAX = 64;   { max nesting depth of i386 prologue emission }
  TARGET_AARCH64 = 2;
  TARGET_ARM32   = 3;
  TARGET_XTENSA  = 4;
  TARGET_RISCV32 = 5;
  { wasm32 is REGISTERED but has no backend: every dispatch chain it reaches
    errors explicitly (feature-a-wasm32-target-registration-skeleton). The
    registration lands ahead of the codegen so the wasm branch adds only new
    files and never merges a shared one until it emits. }
  TARGET_WASM32  = 6;
  { The highest registered target id, so a loop over "every target" is written
    once and grows with the list rather than beside it. }
  TARGET_LAST    = TARGET_WASM32;
  XTENSA_ABI_CALL0    = 0;
  XTENSA_ABI_WINDOWED = 1;
  { Platform / OS axis — independent of the CPU axis above. posix = hosted
    (syscalls, fd IO, sockets, dlopen); esp = bare-metal esp32 (MMIO, no
    filesystem/sockets yet). Do NOT derive platform from CPU: aarch64 can be
    posix or bare. See devdocs/progress/*/feature-platform-abstraction-layer.md. }
  KERNEL_LINUX   = 0;
  KERNEL_FREEBSD = 1;
  { --os=openbsd (EXPERIMENTAL, feature-port-libc-family-openbsd-netbsd-minix):
    the FreeBSD shape -- raw syscalls through an in-program Linux-ABI
    translator (compiler/builtin/obsdabi.pas) -- plus an OpenBSD ident note
    and a PT_OPENBSD_SYSCALLS pin table pointing every number at that
    translator's `syscall` sites (elfwriter.inc, ObsdPinVA). }
  KERNEL_OPENBSD = 2;
  { The OpenBSD ident note: 12-byte header + "OpenBSD\0" + a 4-byte zero. Same
    size as the FreeBSD one, so it takes the same slot. }
  OB_IDENT_NOTE_SIZE = 24;
  PT_OPENBSD_SYSCALLS = $65A3DBE9;
  PT_OPENBSD_NOBTCFI = $65A3DBE8;
  { The kernel discards the WHOLE pin table if any entry has sysno <= 0 or >=
    SYS_MAXSYSCALL (sys/kern/exec_elf.c, elf_read_pintable). 331 on 8.0. }
  OB_SYS_MAXSYSCALL = 331;
  OB_SYS_TFORK = 8;   { SYS___tfork: pinned to ObTforkA, not ObRawA (elfwriter ObsdPinVA) }
  { --os=netbsd (EXPERIMENTAL, feature-port-libc-family-openbsd-netbsd-minix):
    the FreeBSD shape again -- raw syscalls through an in-program Linux-ABI
    translator (compiler/builtin/nbsdabi.pas) -- with a NetBSD ident note
    (NT_NETBSD_IDENT: "NetBSD\0" and __NetBSD_Version__). Same 24-byte slot
    as the FreeBSD note. }
  KERNEL_NETBSD = 3;
  NB_IDENT_NOTE_SIZE = 24;
  NB_OS_VERSION = 1101000000;   { 11.1, measured: sys/param.h __NetBSD_Version__ }
  { --os=dragonfly (EXPERIMENTAL, feature-port-libc-family-openbsd-netbsd-minix):
    the FreeBSD shape again -- raw syscalls through an in-program Linux-ABI
    translator (compiler/builtin/dfbsdabi.pas) -- with DragonFly's .note.tag
    (namesz 10 "DragonFly\0" padded to 12, type 1, the 4-byte
    __DragonFly_version), 28 bytes, and a 12-byte empty note that keeps the
    code after it 8-aligned. x86-64 only; TLS stays on gs (set_tls_area can
    set the GS base). }
  KERNEL_DRAGONFLY = 4;
  DF_IDENT_NOTE_SIZE = 40;
  DF_OS_VERSION = 600401;       { 6.4, measured: what /bin/ls on 6.4.2 carries }
  { --os=minix (EXPERIMENTAL, feature-port-libc-family-openbsd-netbsd-minix):
    Minix 3.4 i386. The same translator design, but Minix has no system calls
    in the Unix sense: compiler/builtin/minixabi.pas turns each Linux int $0x80
    into a 64-byte message sent to a server (PM, VFS, VM) by int $0x21
    SENDREC. Every i386 kernel entry goes through EmitInt80, which under this
    kernel calls the shared thunk instead. No note: Minix's loader wants none.
    No threads (refused), and no TLS segment: Minix cannot point fs at a block,
    so __pxxTlsBase is the main block's address (one thread, one block). }
  KERNEL_MINIX = 5;
  { --os=windows (EXPERIMENTAL, feature-port-windows-pe): Windows x64, a PE32+
    console executable (pewriter.inc). The same translator design once more:
    compiler/builtin/winabi.pas turns each Linux syscall into kernel32 calls,
    which are the only stable way into NT (its syscall numbers change between
    builds). Every external call uses the Microsoft x64 convention through a
    call-site adapter (EmitExternalIndirectCall); the code itself stays SysV.
    Phase 1: one thread, and the TLS block is the main thread's, reached
    rip-relative instead of through gs (which is the TEB on Windows). }
  KERNEL_WINDOWS = 6;
  { The private pseudo-call the Windows entry stub makes: winabi answers the
    address of a Linux-shaped argc/argv/envp/auxv block. Far outside Linux's
    numbering, like MX_PXX_INITSP. }
  WIN_PXX_ARGBLOCK = $7F000002;
  { The private pseudo-call the Minix entry stub makes with ebx = the initial
    stack pointer, so the translator can find envp (Minix has no
    /proc/self/environ). Far outside Linux's numbering. }
  MX_PXX_INITSP = $7F000001;
  { The NT_FREEBSD_ABI_TAG note --os=freebsd images carry (elfwriter.inc):
    12-byte header + "FreeBSD\0" + a 4-byte osreldate. 1500000 = 15.0, the
    oldest release the translator's constants were measured against. }
  FB_ABI_NOTE_SIZE = 24;
  FB_ABI_OSRELDATE = 1500000;
  PLATFORM_POSIX = 0;
  PLATFORM_ESP   = 1;
  { wasi = hosted, but through IMPORTS rather than syscalls. A third value and
    not an arm of posix, for the reason lib/rtl/platform/wasi's own header
    gives: the posix backend reaches the kernel through __pxxrawsyscall and a
    per-architecture table of Linux syscall NUMBERS, and wasm has no syscall
    instruction and no number space at all. There is nothing to add a
    {$ifdef CPU_WASM32} block to -- the MECHANISM differs, not the constants.
    bug-n-the-nilpy-pal-issues-raw-syscalls-so-every-file-body-traps-on-wasm32 }
  PLATFORM_WASI  = 2;
  { Bytes the windowed MAIN BODY reserves for its constant-sp expression/
    argument spill stack, above XT_OUTARG_REGION. Only the main body uses it:
    a procedure's frame is patched to exactly what its stack reached
    (PatchProcPrologue, XtSpillMax), with l32i's reach as its only cap, while
    the entry stub reserves this fixed amount and is never patched.

    It was 192, sized when EVERY windowed frame paid it and rounded to 256 --
    a 256-byte step cost ~11 levels of recursion on ESP-IDF's 3584-byte task
    stacks (bug-a-xtensa-windowed-frame-minimum-256-bytes). Exact procedure
    frames retired that cost, and 192 was left capping only the main body:
    a Nil Python call there with more than ~11 Variant arguments (four words
    each) was refused with "expression/argument stack exceeds reserved frame",
    while the same call inside a def compiled. 960 gives main the procedure
    reach (XT_OUTARG_REGION + this = 1024) for 768 bytes of ONE frame, not
    one per call level. }
  XT_EXPR_REGION = 960;
  { Bytes reserved at the BOTTOM of a windowed frame (sp+0 upward) for the
    OUTGOING arguments that do not fit the register set: the Xtensa ABI puts
    argument words 6.. in the caller's frame at sp+0, sp+4, ... and the callee
    reads them back through its own frame pointer (biased by its `entry` size).
    That is exactly what xtensa gcc emits, so the boundary stays crossable in
    both directions with ESP-IDF. Call0 allocates its outgoing area by moving
    sp and needs no reservation. 64 bytes = 16 overflow words (22 argument
    words in total), well past any real signature; the expression stack starts
    just above it and was shrunk by the same amount so the total stays 256. }
  XT_OUTARG_REGION = 64;
  XT_MAX_ARG_WORDS = 6 + XT_OUTARG_REGION div 4;
  { The windowed frame pointer a7 sits this many bytes BELOW the frame base
    the symbol offsets are measured from. Locals live at negative offsets, and
    l32i/s32i take only non-negative ones, so an unbiased a7 needed
    `addi a8, a7, off` before every access. Biased, the nearest 64 bytes of
    locals are one l32i.n/s32i.n from a7, and the rest up to 1020 one l32i.
    a15 (the bootstrap frame base the parameter spill uses) stays unbiased. }
  XT_FP_BIAS = 64;
  LOAD_ADDR32        = $08048000;  { classic i386 ET_EXEC base }
  { ESP32 bare-metal SRAM map (--esp-profile=bare). On ESP32-C3 the internal
    SRAM is mapped twice: instruction bus (IRAM) at 0x4037C000 and data bus
    (DRAM) at 0x3FC7C000. qemu's esp32c3 machine models it as one RWX region,
    so the whole image (code+data+bss) loads at the IRAM org just past the
    16 KiB ICache, and the stack grows down from the top. ESP32-S3 reuses the
    same IRAM org; see the writer for the per-SoC base. UART0 FIFO is MMIO at
    0x60000000 on both. }
  ESP_BARE_IRAM_BASE = $40380000;  { C3: SRAM_IRAM_START(0x4037C000)+ICACHE(0x4000) }
  ESP_BARE_IRAM_BASE_XT = $40378000; { S3: SRAM_DIRAM_I_START (shared I/D SRAM) }
  ESP_BARE_STACK_TOP = $403C0000;  { top of stack (grows down toward image);
                                     valid IRAM on both C3 and S3 }
  { Headroom the stack must still have BELOW the top once the image, its data
    and BSS (the heap arena included) are laid out. Not a measured minimum for
    any particular program -- it is the margin CheckBareImageFitsSram enforces
    so that an oversized arena is a BUILD error instead of a stack that grows
    down into the heap and produces a plausible wrong value. }
  ESP_BARE_STACK_MIN = $4000;      { 16 KiB }

  { ===== the raw-ISR stack (bare riscv32 AND bare xtensa) =================

    A raw trap vector never reaches the IDF's rtos_int_enter, which is what
    normally switches SP to a dedicated ISR stack and bumps the nesting
    counter. So without this an `interrupt;` handler runs on whatever stack
    the interrupted code was using -- 3584 bytes by IDF default -- while its
    prologue alone pushes 64 bytes, and nothing on ESP has a runtime stack
    guard on either profile. That is the hazard that kept @<interrupt proc>
    refused in ir.inc.

    CARVED FROM THE TOP OF THE EXISTING STACK REGION RATHER THAN RESERVED IN
    BSS, and that is the whole reason this is two constants instead of an
    allocation. The entry stub sets sp from a COMPILE-TIME CONSTANT, and it is
    emitted before the program body is parsed -- so at the point the address
    would have to be known, "does this program contain an `interrupt;` body"
    has not been decided yet. A BSS region would therefore have to be reserved
    unconditionally, which is precisely the mistake frontend_prologue.inc
    documents at length: a 64 KiB arena that nothing read, 73.3% of a NilPy
    demo object's bss.

    So the cost is 1 KiB of STACK, not of BSS, taken off a region that was
    already reserved for stack and is guarded by ESP_BARE_STACK_MIN's 16 KiB
    floor. It is still unconditional, and the refinement that would make it
    conditional is to record the entry stub's lui/addi offsets and patch them
    after parsing, the way jmpPatch already patches the entry jump. Not done
    here because it buys 1 KiB and costs a patch slot in five arms.

    NESTING IS NOT HANDLED AND DOES NOT NEED TO BE: RISC-V clears mstatus.MIE
    on trap entry, so a handler cannot be interrupted unless it re-enables
    interrupts itself. A single ISR stack is therefore correct for every
    handler that does not opt into nesting. A SYNCHRONOUS fault inside a
    handler would re-enter and clobber, but a fault inside a fault handler is
    unrecoverable regardless of where its stack is.

    THE SAME HOLDS ON XTENSA FOR A DIFFERENT MECHANISM, so the shared region
    is sound on both and not merely on the one it was written for: a level-1
    exception sets PS.EXCM, which masks further level-1 exceptions until RFE
    clears it. One region, one handler at a time, on both ISAs.

    ONE REGION SHARED BY BOTH IS SAFE ONLY BECAUSE NO IMAGE IS EVER BOTH, and
    that is worth saying because the constants no longer name an ISA. A build
    targets one arch; these are compile-time addresses in that build's entry
    stub and that build's prologue. The pair is also equal on both chips only
    because ESP_BARE_STACK_TOP is -- the SoC table is the thing that would
    break that, not the ISA. }
  { ===== the xtensa exception VECTOR TABLE ==================================

    VECBASE is the base of a TABLE, not a handler address -- the one thing that
    does not transfer from riscv32's mtvec. Offsets are ESP-IDF's own, read
    from components/esp_system/ld/esp32s3/sections.ld.in rather than
    remembered: 0x180 Level2, 0x1c0 Level3, 0x200 Level4, 0x240 Level5, 0x280
    Debug, 0x2c0 NMI, 0x300 KernelException, 0x340 UserException, 0x3C0
    DoubleException, 0x400 end.

    ONLY THE USER VECTOR IS PLANTED and the rest of the table is left ZERO,
    which decodes as `ill`. That is deliberate: a stray exception at an
    unplanted vector dies at a known address instead of running whatever code
    happens to follow the table, and -- the reason it is worth a paragraph --
    filling every slot with a jump to the one handler would make a fault INSIDE
    the handler re-enter it through the Double vector and read as the feature
    working. A catch-all in a dispatch table reports a MISS as a HIT
    (debugging-playbook.md, "A CATCH-ALL ENTRY IN A DISPATCH TABLE...").

    THE FULL KILOBYTE IS EMITTED, not just the bytes up to the User slot,
    precisely so the Double vector at 0x3C0 lands on a zero. Truncating the
    table would save 0xC0 bytes and point the double-fault vector at live code.
    The cost is paid ONLY by an image that declares an `interrupt;` routine;
    everything else emits no table at all.

    1 KiB ALIGNMENT IS HONOURED THOUGH qemu DOES NOT REQUIRE IT. Measured
    2026-09-22: qemu's esp32s3 dispatches correctly from a VECBASE aligned to
    only 64 bytes. That is an emulator being permissive -- the LX VECBASE field
    hardwires its low bits on real silicon and IDF's linker script aligns the
    vectors to 0x400 -- so the alignment is NOT relaxed on the strength of it. }
  ESP_BARE_VEC_TABLE_SIZE = $400;  { through the Double vector at 0x3C0 }
  ESP_BARE_VEC_USER       = $340;  { UserExceptionVector: where PS.UM=1 lands }
  ESP_BARE_VEC_ALIGN      = $400;

  ESP_BARE_ISR_STACK_SIZE = $400;  { 1 KiB — prologue is 64B + the body's frame }
  ESP_BARE_ISR_STACK_TOP  = ESP_BARE_STACK_TOP;
  ESP_BARE_TASK_STACK_TOP = ESP_BARE_STACK_TOP - ESP_BARE_ISR_STACK_SIZE;

{ ===== ESP SoC capability table ============================================

  WHICH CHIP, and what follows from it. Until now the chip was IMPLIED by the
  ISA — `--target=riscv32` meant ESP32-C3 and `--target=xtensa` meant ESP32-S3 —
  which is only true while there is one chip per ISA. It stops being true at the
  first second riscv32 part, and stops in three independent ways at once: ISA
  extensions, core count, and the memory map.

  Names are IDF's own, verbatim (`idf.py set-target esp32c3`), so an IDF wrapper
  passes $IDF_TARGET through untranslated and nothing here assumes the `esp32`
  prefix is permanent.

  THE RULE: codegen asks a CAPABILITY, never a chip name. `SocHasAtomicISA`,
  not `TargetSoc = SOC_ESP32C3`. The flag spelling is reversible; a chip-name
  conditional spread across the backends, the memory map and the peripheral
  bases is not (devdocs/dev/normalise-dont-special-case.md).
  decide-esp-soc-axis-and-capability-table }
const
  SOC_NONE    = 0;   { not an ESP target }
  SOC_ESP32   = 1;
  SOC_ESP32S2 = 2;
  SOC_ESP32S3 = 3;
  SOC_ESP32C2 = 4;
  SOC_ESP32C3 = 5;
  SOC_ESP32C6 = 6;
  SOC_ESP32H2 = 7;
  SOC_ESP32P4 = 8;
  SOC_LAST    = 8;

var
  { The selected SoC. SOC_NONE on a hosted target; defaulted from the ISA for a
    bare `--target=riscv32` / `--target=xtensa`, which is what those spellings
    have always meant. }
  TargetSoc : Integer;
  { …and whether it was NAMED (`--target=esp32c6`) rather than DERIVED from the
    ISA. Same reason PlatformExplicit exists: a derived value must not be echoed
    back as though the user chose it. A bare `--target=riscv32` defaults the SoC
    to esp32c3, and a diagnostic that then said "target esp32c3" told a hosted
    riscv32 Linux build about a chip it was not targeting.
    bug-a-a-riscv32-diagnostic-names-the-wrong-target }
  SocExplicit : Boolean;

const
  ELF32_HEADER_SIZE  = 52;
  PROG32_HEADER_SIZE = 32;
  { 2 x PT_LOAD + PT_GNU_STACK, see CODE_OFFSET above. }
  CODE_OFFSET32      = ELF32_HEADER_SIZE + PROG32_HEADER_SIZE +
                       PROG32_HEADER_SIZE + PROG32_HEADER_SIZE;
  { A bare-metal ESP image keeps the ORIGINAL single RWX PT_LOAD (+ GNU_STACK):
    it loads into SoC SRAM as one region and there is no loader to enforce a
    second segment's permissions, so the split would buy nothing and cost a
    page of padding in a memory measured in hundreds of KB. }
  ESP_CODE_OFFSET32  = ELF32_HEADER_SIZE + PROG32_HEADER_SIZE +
                       PROG32_HEADER_SIZE;
  { Dynamic i386: ehdr + 2 x PT_LOAD + PT_INTERP + PT_DYNAMIC + PT_GNU_STACK. }
  DYNAMIC_CODE_OFFSET32 = ELF32_HEADER_SIZE + PROG32_HEADER_SIZE +
                          PROG32_HEADER_SIZE + PROG32_HEADER_SIZE +
                          PROG32_HEADER_SIZE + PROG32_HEADER_SIZE;
  DYNAMIC_CODE_OFFSET = ELF_HEADER_SIZE + PROG_HEADER_SIZE +
                        PROG_HEADER_SIZE + PROG_HEADER_SIZE +
                        PROG_HEADER_SIZE + PROG_HEADER_SIZE;

  INTBUF_OFFSET   = 0;
  INTBUF_SIZE     = 24;
  MINUS_OFFSET    = 24;
  NEWLINE_OFFSET  = 25;
  SPACES_SIZE     = 40;
  STR_INIT_OFFSET = 26;

type
  { the x86-64 call lowering's per-call argument and slot arrays (IREmitNode),
    grown by X64CallArgsCap / X64CallSlotsCap instead of a fixed bound }
  TCallIntArr = array of Integer;
  TCallBoolArr = array of Boolean;
  TTokenKind = (
    tkEOF, tkIdent, tkInteger, tkString,
    tkProgram, tkBegin, tkEnd, tkVar, tkConst, tkType,
    tkProcedure, tkFunction, tkUses, tkUnit, tkForward,
    tkIf, tkThen, tkElse,
    tkWhile, tkDo, tkFor, tkTo, tkDownto, tkRepeat, tkUntil,
    tkCase, tkOf,
    tkArray, tkRecord, tkClass,
    tkAnd, tkOr, tkNot, tkDiv, tkMod,
    tkTrue, tkFalse,
    tkwriteln, tkwrite, tkReadln, tkRead,
    tkHalt, tkInc, tkDec, tkLength, tkGetMem, tkFreeMem, tkOrd, tkChr, tkExit,
    tkSysOpen, tkSysRead, tkSyswrite, tkSysClose, tkSysFchmod,
    tkArgCount, tkArgStr,
    tkInteger_T, tkBoolean_T, tkChar_T, tkString_T, tkReal_T, tkLongWord_T,
    tkAssign, tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe,
    tkPlus, tkMinus, tkStar, tkSlash,
    tkLParen, tkRParen, tkLBrack, tkRBrack,
    tkSemicolon, tkColon, tkComma, tkDot, tkDotDot, tkAt, tkCaret,
    tkBreak, tkContinue, tkOverload,
    tkTry, tkExcept, tkFinally, tkRaise, tkOn,
    tkFloat, tkSingle_T, tkDouble_T, tkExtended_T,
    tkProperty,
    tkNil,
    tkIn,
    tkWith,
    tkDefault,
    tkAsm,
    tkShl,
    tkPacked,
    { C declaration-specifier keywords (distinct so width/signedness/void are
      not collapsed into tkInteger_T). `int`->tkInteger_T, `char`->tkChar_T
      stay as before. }
    tkCVoid, tkCShort, tkCLong, tkCSigned, tkCUnsigned, tkCFloat, tkCDouble, tkCBool,
    tkIndent, tkDedent, tkNewline,
    tkHigh,
    tkXor,
    tkLow,
    { C multi-char operators (Slice A). Distinct so the C body parser and const
      evaluator can tell `&`/`&&`, `|`/`||`, `<<`/`>>`, and the compound-assigns
      apart. tkShl/tkXor/tkColon already exist above and are reused. }
    tkShr,
    tkAmp, tkPipe,
    tkPlusPlus, tkMinusMinus,
    tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq, tkModEq,
    tkTrueDivEq,   { Python `/=` -- true division, distinct from `//=` (tkSlashEq) }
    tkAmpEq, tkPipeEq, tkXorEq, tkShlEq, tkShrEq,
    tkQuestion,
    tkLogNot,  { C `!` (logical not); distinct from `~` which stays tkNot }
    { Rust-only keywords/punctuation (feature-rust-frontend-skeleton). `struct`
      reuses tkRecord, `return` reuses tkExit, `break`/`continue` are shared —
      only genuinely new shapes get their own token. }
    tkFn, tkLet, tkMut, tkLoop, tkPathSep, tkDotDotEq, tkLifetime,
    { Python `**=`. APPENDED at the tail, never inserted — token ordinals are
      frozen by the self-host discipline. `**` itself is two tkStar tokens the
      parser recognises, but the augmented spelling has to lex as ONE token or
      `p **= 3` reads as `p * (*= 3)` and dies on "expected expression"
      (bug-nilpy-chained-assign-power-assign-and-semicolon-statements). }
    tkPowEq,
    { Python `@=` (in-place matrix multiply). Appended at the tail like tkPowEq
      and for the same reason. Infix `@` itself needs NO new token — tkAt
      already exists and pylexer already emits it; only the augmented spelling
      has to lex as one token, or `a @= b` reads as `a @ (= b)`
      (bug-nilpy-matmul-operator-does-not-parse). }
    tkAtEq,
    { Pascal `><` (set symmetric difference, FPC/Delphi). Appended at the tail
      for the same frozen-ordinal reason as tkPowEq/tkAtEq. It has to lex as ONE
      token: `a >< b` otherwise reads as `a > (< b)` and dies on "expected
      expression" (bug-p-set-symmetric-difference-operator-not-supported). }
    tkSymDiff,
    { The IR's LOGICAL shift-right operator. Not a token the lexer ever mints:
      it is the honest NAME for what an IR_BINOP's operator field has always
      meant when Pascal's `shr` — or C's `>>` on an UNSIGNED operand — built the
      node. That field used to say `Ord(tkIdent)`, because Pascal spells `shr`
      as an identifier and nobody renamed it on the way in.

      Its sibling `tkShr` means the OTHER shift-right: arithmetic, sign
      propagating, which is C's `>>` on a signed operand (cparser.inc's
      CMakeBinop picks between the two by operand signedness, and every backend
      keys its `shr`-vs-`sar` choice on which of the two it sees). The pair must
      stay distinct — collapsing logical onto `tkShr` makes `i shr 1` for
      i: Integer = -8 answer -4 on all five native backends, which is
      bug-c-signed-arith-shift-right run backwards.

      `Ord(tkIdent)` was not merely ugly. It is token 1: it passes any range
      check on a small operator ordinal, and it is the value a consumer that
      dispatches on a `case` will silently decline. Both happened —
      IRValidate's range check at ir.inc admitted it for the wrong reason, and
      ASTConstIntValue declined every `shr` for two months.

      APPENDED at the tail like tkPowEq/tkAtEq/tkSymDiff, so no existing ordinal
      moves. bug-a-shr-reaches-the-ir-spelled-as-tkident }
    tkShrLogical,
    { Pascal `**` (exponentiation). Appended at the tail for the same
      frozen-ordinal reason as tkPowEq/tkAtEq/tkSymDiff, and minted by
      paslexer ONLY -- Python's `**` is pylexer's business and C has no such
      operator, so no frontend gate is needed anywhere downstream.

      It has to lex as ONE token: `operator ** (a, b: TFoo): Integer` otherwise
      arrives as two tkStar and dies on `expected ':'`, which is how both
      toperator78 and terecs14 failed. Pascal has no unary `*`, so `**` in
      Pascal source can only ever be this operator -- there is no `a * *b`
      spelling for the merge to steal.

      NO BUILTIN MEANING, deliberately. fpc's core language does not implement
      `**` either; the math unit DECLARES `operator **` for floats, and an
      advanced record may declare `class operator **`. So an unoverloaded
      `a ** b` is a diagnostic in both compilers and no backend gains an
      opcode. }
    tkPow
  );

  TToken = record
    Kind : TTokenKind;
    SVal : AnsiString;
    IVal : Int64;
    Line : Integer;
  end;

  TRawToken = record
    Kind    : TTokenKind;
    IVal    : Int64;
    Line    : Integer;
    SOffset : Integer;
    SLen    : Integer;
  end;

  { a list of tokens a token pass builds up (pylexer.inc, `match`) }
  TPyTokBuf = record
    T : array of TRawToken;
    N : Integer;
  end;

  TStrEntry = record
    Text   : AnsiString;
    Offset : Integer;
    Len    : Integer;
    { the whole Data[] entry, size word to padding: [EntryStart, EntryEnd) }
    EntryStart, EntryEnd : Integer;
  end;

  TFixup = record
    CodePos : Integer;
    DataOff : Integer;
  end;

  TGlobFix = record
    CodePos : Integer;
    BSSoff  : Integer;
  end;

  { A global-var operand referenced from inline asm: the encoder writes the
    ModRM/SIB bytes immediately (parse time, into AsmBytes) but can't call
    EmitGlobRef yet — AsmBytes offsets aren't the final code position, only
    the IR_ASM codegen-replay loop knows that (see ir_codegen.inc). AsmOff
    is the AsmBytes-relative offset of the 4-byte placeholder; the replay
    loop matches it against the block it's currently emitting and calls the
    real EmitGlobRef(BSSoff) at that point instead of copying the literal
    placeholder bytes. }
  TAsmGlobFix = record
    AsmOff : Integer;
    BSSoff : Integer;
    Abs32  : Boolean;  { in a template's .code32 part: stays absolute (32-bit
                         code has no rip-relative form). feature-c-inline-asm-code32-mode }
  end;

  { One GNU extended-inline-asm operand, as captured by the C parser.

    The C frontend used to COUNT the operand sections and skip their tokens on
    paren depth, which was enough to refuse the construct but not to say what
    about it was unsupported. Capturing the pairs lets the refusal name the
    exact constraint, which is the difference between a reader knowing what is
    left to build and a reader guessing.

    `Cons` is the constraint with its output modifiers stripped: `=r` and `+r`
    both leave `r`, with IsOut/IsInOut carrying what was removed, so the
    matching logic never has to re-parse a prefix. A matching (digit)
    constraint is resolved to TiedTo at parse time -- `"0"` is not a
    constraint class of its own, it is a second name for operand 0's.
    feature-c-gnu-inline-asm-with-a-non-empty-template }
  TCAsmOperand = record
    Cons    : AnsiString;   { constraint text, =/+/& modifiers removed }
    Raw     : AnsiString;   { ...as written, for the diagnostic }
    IsOut   : Boolean;      { came from the output section }
    IsInOut : Boolean;      { '+' }
    Early   : Boolean;      { '&' earlyclobber }
    Expr    : Integer;      { AST node of the bound C expression }
    SymName : AnsiString;   { `[name]` symbolic operand, '' when positional }
    TiedTo  : Integer;      { digit constraint's target operand, else -1 }
    FixReg  : AnsiString;   { a register-class operand that is a local register
                              variable (`register long a2 __asm__("a2")`): the
                              register it is pinned to, else '' }
    FlagCC  : AnsiString;   { x86 flag output `=@ccCOND`: COND (e, c, nz, ...),
                              stored after the template by setCOND; else '' }
    ImmGlob : Integer;      { "i"(&var): Syms index of the global var, else -1 }
    ImmProc : Integer;      { "i"(fn): Procs index of the function, else -1 }
  end;

  TCallFix = record
    CodePos  : Integer;
    ProcIdx  : Integer;
  end;

  TTypeKind = (
    { Ordinals 0–6: fixed since first bootstrap — DO NOT reorder }
    tyUnknown,   { 0: unresolved/error }
    tyInteger,   { 1: Integer, kept at its bootstrap ordinal; 4-byte signed }
    tyBoolean,   { 2: Boolean, kept at its bootstrap ordinal; 1-byte unsigned }
    tyChar,      { 3: 1-byte unsigned character/Byte alias }
    tyString,    { 4: Pascal string with inline length prefix }
    tyRecord,    { 5: record/struct }
    tyClass,     { 6: class reference (pointer-sized) }
    { Ordinals 7–17: appended for correct Pascal semantics — safe to extend }
    tyInt8,      { 7: ShortInt  — 1 byte signed }
    tyUInt8,     { 8: Byte      — 1 byte unsigned }
    tyInt16,     { 9: SmallInt — 2 bytes signed }
    tyUInt16,    { 10: Word    — 2 bytes unsigned }
    tyInt32,     { 11: Integer/LongInt — 4 bytes signed }
    tyUInt32,    { 12: Cardinal/LongWord — 4 bytes unsigned }
    tyInt64,     { 13: Int64  — 8 bytes signed }
    tyUInt64,    { 14: QWord  — 8 bytes unsigned }
    tyNativeInt,  { 15: NativeInt/PtrInt — pointer-sized signed }
    tyNativeUInt, { 16: NativeUInt/PtrUInt — pointer-sized unsigned }
    tyPointer,   { 17: untyped Pointer — pointer-sized, no sign }
    tySingle,    { 18: Single — 4-byte IEEE 754, SSE2 xmm }
    tyDouble,    { 19: Double/Real — 8-byte IEEE 754, SSE2 xmm }
    tyExtended,  { 20: Extended — 10-byte x87, load/store via x87; ops in SSE2 double }
    tySet,       { 21: Set — 32-byte bitset }
    tyVariant,    { 22: Variant — 16-byte tagged scalar value (8-byte tag + 8-byte payload) }
    tyAnsiString, { 23: Managed refcounted AnsiString }
    tyAuto,       { 24: Statically typed variable with inferred type }
    { Ordinals 25+: frozen fixed-length string kinds (disambiguate the old
      overloaded tyString). Appended at the tail so bootstrap-stable low ordinals
      do not shift. tyString stays a legacy frozen alias during migration. }
    tyShortString, { 25: classic Pascal shortstring — byte length prefix, cap 255, 256B total }
    tyFixedString, { 26: string[N] — NativeInt length word prefix, capacity N (SymStrCap) }
    { Ordinals 27+: the PROMOTABLE INT family (feature-a-promotable-int). ONE
      semantic type — arbitrary precision — in two storage classes that differ
      only in how wide the inline payload is before it spills to a heap bignum.
      The distinction is the target's NATIVE int size: a slot is two machine
      words, so the payload is whatever the core adds in one instruction.
      The number in the name is the usable inline width, so a future
      pointer-tagged pair would be tyPromoInt31/tyPromoInt63 and needs no
      "tagged" suffix. Semantics are written ONCE against TypeIsPromoInt and
      parameterised by width — never fork them per class. The promotion
      boundary is semantically unobservable (the type is arbitrary precision
      either way), which is what makes a per-target default safe under
      differential testing against x86-64. }
    tyPromoInt32,  { 27: promotable int on a 32-bit native word — {tag, payload}, 2x4 bytes }
    tyPromoInt64,  { 28: promotable int on a 64-bit native word — {tag, payload}, 2x8 bytes }
    { C99 `_Bool`. Storage is one unsigned byte, identical to tyUInt8 — the
      reason it is its own kind is CONVERSION, not layout: C99 6.3.1.2 says any
      scalar converted to _Bool yields 0 or 1, never a truncation. While _Bool
      was spelled tyUInt8 nothing downstream could tell the two apart at the
      point of USE, so `_Bool b = 256` stored 0 and `_Bool ok = ptr` kept the
      pointer's low byte. Everything that cares about SIZE goes through
      TypeSlotSize/TypeIsOrdinal and needs no change; only the conversion sites ask
      for this kind by name.
      bug-a-bool-conversion-does-not-normalise-to-0-or-1 }
    tyBool8,       { 29: C99 _Bool — 1 unsigned byte, but converts as 0/1 }
    { A Unicode CODE POINT — FPC's own `UCS4Char` (system unit: `UCS4Char = type
      LongWord`), the same thing as Go's rune, Rust's char, C11 char32_t and
      CPython's Py_UCS4. Every code point fits in 32 bits, so unlike AnsiChar
      (a UTF-8 code UNIT) and WideChar (a UTF-16 code unit, which needs a
      surrogate PAIR above the BMP) this always holds a whole character.

      Its own kind for the same reason tyBool8 is: CONVERSION, not layout.
      Storage is identical to tyUInt32, but converting one to a string must
      yield its UTF-8 ENCODING, where a UInt32 yields decimal digits — and
      nothing downstream could tell them apart if they shared a kind. A node-
      level marker (what WideChar uses) is not enough here: this type is
      STORABLE, and the marker is lost through a variable.
      feature-nilpy-text-string-kind }
    tyUCS4Char,    { 30: Unicode code point — 4 unsigned bytes, converts as UTF-8 }
    { A UTF-16 code UNIT — FPC's `WideChar`. Storage is tyUInt16's, and for
      eighteen months that is all it was: `var w: WideChar` declared a plain
      tyUInt16 and every string context recognised it by the shape of the
      expression instead (an explicit `WideChar(x)` cast carried the -3 marker
      on its AN_PTR_CAST node; a bare variable was caught by the broader "any
      tyUInt16 flowing into a string context" fallback, which is safe there
      because a bare Word in a string context is meaningless anyway).

      That fallback cannot serve `WriteLn`, and this kind exists for that one
      reason. `WriteLn(someWord)` must print the NUMBER and
      `WriteLn(someWideChar)` must print the CHARACTER, so writeln is the site
      where the two readings of tyUInt16 finally conflict — and it printed the
      number for both, for ASCII too (`WriteLn(w)` with w='A' gave 65).

      Same argument tyUCS4Char and tyBool8 already won: its own kind for
      CONVERSION, not for layout. Everything that cares about SIZE or
      ordinal-ness goes through TypeSlotSize/TypeIsOrdinal and sees no difference;
      only conversion sites ask for it by name. The tyUInt16 fallbacks stay
      where they are — they are additive, they still catch shapes the kind does
      not reach, and removing them is a separate migration.
      bug-a-writeln-of-a-widechar-prints-its-ordinal }
    tyWideChar,    { 31: UTF-16 code unit — 2 unsigned bytes, converts as UTF-8 }
    { GCC's 128-bit integers, `__int128` and `unsigned __int128` (also
      `__int128_t`/`__uint128_t` and `mode(TI)`). Sixteen bytes, aligned 16,
      carried in rdx:rax on x86-64 the way i386 carries an Int64 in edx:eax.
      Like the promotable ints, deliberately NOT reported by TypeIsOrdinal or
      TypeSigned: the integer codegen everywhere assumes one register, and a
      site that has not been taught the pair must refuse rather than drop the
      high half. Ask TypeIsInt128 by name.
      feature-c-int128-and-attribute-mode }
    tyInt128,      { 32: __int128 — 16 bytes signed }
    tyUInt128,     { 33: unsigned __int128 — 16 bytes unsigned }
    { Pascal's Currency: an Int64 that counts ten-thousandths. Neither an ordinal
      nor a float to the predicates, so a place that does not know it refuses it
      instead of reading 10000 times the amount; to the back ends, whose nodes
      and symbols it reaches, it is an Int64.
      bug-p-a-currency-beyond-9e11-is-not-exact }
    tyCurrency     { 34: Currency — 8 bytes signed, scaled by 10000 }
  );

  TSymKind  = (skLocal, skGlobal, skParam, skConst);

  { feature-a-typeref-handle / devdocs/dev/type-identity-as-substrate.md item 1.
    ~90+ sites across this compiler store "which type is this" as the SAME
    8-field tuple redeclared per entity kind (SymPtrBaseTk/Rec,
    AliasPtrBaseTk/Rec, UFldPtrElemTk/Rec, ProcRetPtrElemTk/Rec,
    CTypeFnRetPBaseTk/Rec, LiftCapPtrTk/Rec, ... and the same again for *Tk,
    *Rec, *ElemTk/*ElemRec, *ProcSig, *DynDepth, *ArrLen). One of six parallel
    arrays not written is a real bug class (four landed in one session per the
    design note). TTypeRef names the tuple so it can eventually be carried as
    ONE value instead of reset piecemeal across parallel arrays — see
    project_symtab_alloc_parallel_array_landmine.

    LANDING RULE (do not violate): additive only. Nothing reads this type yet.
    Existing parallel arrays (SymPtrBaseTk, UFldPtrElemTk, ProcRetPtrElemTk,
    ...) remain the source of truth until a consumer is migrated to it lane by
    lane, each migration under the self-host byte-identical gate. Do NOT cut
    any existing site over in the same change that introduces this type. }
  { What a captured variable's symbol says beyond its kind: string capacity,
    element types, enum and set identity. The symbol's slot is used again
    before the lifted body is parsed, so these are kept and put on the lifted
    parameter.
    bug-p-a-nested-routine-writes-past-the-end-of-a-captured-short-string }
  TCapShape = record
    StrCap, StrElemTk, ElemDyn, RowLen, RowLo, RowAi, ArrAi: Integer;
    IdxTk, IdxEnum, ElemSig, SetEnum, SetElemTk, Sem, ElemEnum, Alias: Integer;
    FileRec, FileTk, PtrStrTk, PtrStrCap, PtrArrTk: Integer;
    SetLo, SetHi: Int64;
    ElemTk: TTypeKind;
  end;

  TTypeRef = record
    Kind      : TTypeKind;  { the value's own type }
    RecId     : Integer;    { record/class id when Kind is a record/class kind, REC_NONE otherwise }
    ElemTk    : Integer;    { array ELEMENT's TTypeKind ordinal, tyUnknown if not an array }
    ElemRec   : Integer;    { array ELEMENT's record id, REC_NONE if not set }
    { These two hold the ULTIMATE base, and the name is now accurate: `^PChar`
      has PtrBaseTk = tyChar, not tyPointer. That was NOT true until the fold
      in 972b8be8e -- they held the immediate pointee under a name that said
      base, which separated `PChar` from `^PChar` by accident rather than on
      purpose. Pair them with PtrDepth to recover the pointee (depth > 1
      implies a pointee of tyPointer); a predicate asking "one level remaining
      over a char base" needs BOTH halves, which is why ir.inc's char-pointer
      check guards on PtrDepth = 1. feature-a-typeref-migrate-consumers }
    PtrBaseTk : Integer;    { typed pointer's pointed-at TTypeKind ordinal, tyUnknown if unset }
    PtrBaseRec: Integer;    { typed pointer's pointed-at record id, REC_NONE if unset }
    PtrDepth  : Integer;    { typed pointer nesting: PChar = 1, ^PChar / char** = 2. 0 = unknown/not a pointer }
    ProcSig   : Integer;    { procedural-type signature: Procs[] index (BodyAddr=-1), -1 if not proc-typed }
    DynDepth  : Integer;    { dynamic-array nesting depth: 0 = not dynamic, 1 = array of T, 2 = array of array of T, ... }
    ArrLen    : Integer;    { fixed-array element count, -1 = not a fixed array }
  end;

  TSymbol = record
    Name     : AnsiString;
    TypeKind : TTypeKind;
    Kind     : TSymKind;
    Offset   : Integer;   { skLocal/skParam: rbp-relative; skGlobal: BSS offset }
    ConstVal : Int64;     { skConst }
    IsArray  : Boolean;
    ArrLen   : Integer;   { number of elements (IsArray=True) }
    ElemType : TTypeKind; { element type when IsArray; for dyn arrays this is the BASE element type }
    RecName  : Integer;
    ElemRecName: Integer;
    IsRef    : Boolean;   { parameter passed by reference }
    PtrElemTk : TTypeKind;
    PtrElemRec: Integer;
  end;

  TParam = record
    Name    : AnsiString;
    TypeKind: TTypeKind;
    SymIdx  : Integer;
    IsRef   : Boolean;
    IsArray : Boolean;
  end;

  TProc = record
    Name       : AnsiString;
    IsFunc     : Boolean;
    RetType    : TTypeKind;
    ParamCount : Integer;
    Params     : array[0..MAX_PROC_PARAMS-1] of TParam;
      { THE BOUND IS THE CONSTANT, AND BOTH LAYOUTS FOLLOW IT. The compiler's
        own build lays TProc out from the BUILTIN shape (IsRecordType maps the
        name to REC_TPROC; UserRecordIsBuiltinShape keeps this declaration on
        it), and that shape sizes Params by MAX_PROC_PARAMS (symtab.inc,
        BuiltinRecFieldArrLen), with CheckBuiltinRecSize asserting
        288 + MAX_PROC_PARAMS * 296 + 32. The FPC seed reads this declaration.
        Until 2026-09-25 the builtin shape held 32 whatever this said, which is
        why the bound was a literal with a warning beside it and why raising
        the constant segfaulted at exactly 33 params
        (bug-a-max-proc-params-is-coupled-to-a-hardcoded-array-bound-by-a-comment,
        bug-a-fourteen-compiler-internal-record-names-shadow-any-user-type).
        A literal here now would be the drift: the seed would lay out fewer
        slots than the self-hosted compiler.
        bug-c-a-function-with-more-than-32-parameters-is-refused }
    BodyAddr   : Integer;   { -1 = forward declared }
    FramePatch : Integer;   { code position of sub rsp imm32 }
    RetSymIdx  : Integer;   { Syms[] index for return value; -1 if proc }
    ScopeBase  : Integer;   { Syms[] index at start of this proc's locals }
  end;

const
  { Generic capacities. These are per-COMPILATION counters, not per-unit: every
    template a program transitively `uses` shares them, so a real library raises
    the floor for everyone downstream. FPC's rtl-generics (generics.defaults
    alone) declares well past the original 16 templates. The arrays they size are
    all tiny by construction -- a template is {name, tok start, tok count} and the
    type-parameter names live in a parallel MAX_TEMPLATES*MAX_TEMPLATE_PARAMS
    string table -- so the headroom below costs a few KB of BSS, not the megabytes
    MAX_TEMPLATE_TOKENS costs. Raise these when a corpus hits them; leave the
    token buffers alone unless the token buffers are what overflowed. }
  { {$NILCHECKS} tri-state. DEFAULT is a real third value, not "off": the two
    site classes resolve it in opposite directions (see NChecksVal above). }
  { A global symbol's Offset is a BSS offset. A symbol whose storage lives in
    .data instead carries `DATA_SYM_BIAS + dataOffset`, and the ELF writers'
    fixup loops decode it. The bias exists so that NOTHING between here and the
    writer has to change: every backend already reaches a global through
    EmitGlobRef(Syms[i].Offset) -- ~280 call sites across six of them -- and
    offset ARITHMETIC (`Offset + 8` for a field, an array element) survives a
    bias but would not survive a negative sentinel. Chosen well above any real
    BSS size and well below 2^31 so Integer arithmetic on it cannot overflow.
    feature/bug-a-a-typed-const-array-is-built-by-startup-code-not-stored-as-data }
  DATA_SYM_BIAS = $20000000;
  { CDRKind values -- see CStaticDataMode }
  CDR_DATA = 0;
  CDR_PROC = 1;
  CDR_SYM  = 2;

  { An untyped `file` has no element type, so FPC gives it a DEFAULT block size
    of 128 bytes — that is what Seek/FilePos/FileSize count in until an explicit
    `Reset(f, n)` / `Rewrite(f, n)` says otherwise. Measured against FPC 3.2.2,
    not inferred: it is the documented default and the one BlockRead's `count`
    is multiplied by. feature-pascal-typed-and-untyped-files }
  FILE_UNTYPED_RECSIZE = 128;

  { ---- SEMANTIC IDENTITY -------------------------------------------------
    What a value MEANS, when its TTypeKind carries only how it is LAID OUT.

    THE RULE THIS ENCODES (owner, 2026-09-06): if the WIDTH differs it needs a
    KIND; if only the MEANING differs it needs a CHANNEL. `tyBool8`,
    `tyUCS4Char` and `tyWideChar` are kinds because they are stored
    differently. An enum is `tyInteger` PLUS an id, `{$H-}` capacity rides
    beside `tyShortString`, and `T = type Base` is `AliasIsDistinct` -- three
    channels, because none of them changes a byte of layout.

    A SemId is ONE Integer, so it threads through the channels the enum id
    already travels in and costs no second array. The families are laid out so
    that the ENUM family is exactly the values `SymSemId` has always held:

      >= 0                the enum type index          (SEM family: enum)
      SEM_NONE   (-1)     no identity
      -2 .. SEM_BOOL_BASE reserved for future families
      < SEM_BOOL_BASE     a sized boolean of width SEM_BOOL_BASE - sem

    THE NEGATIVE SPACE IS THE POINT, not a packing trick. Every pre-existing
    reader of an enum channel asks `>= 0` or `< 0`, so a boolean identity
    arriving in a channel whose readers have not been widened is INVISIBLE to
    them -- it reads as "not an enum", which is TRUE. A positive encoding would
    have made a boolean read as enum type 0 in every unmigrated reader, and
    `AliasSemId`'s own comment records what an unwritten row that reads as
    enum 0 costs. This lets the carry sites widen ONE AT A TIME, which is how
    this work is meant to land.

    WHOSE identity a SemId is, is the CHANNEL's job and not the value's --
    the one obligation this design is under. `SymSemId` is this value's,
    `SymElemEnumId` its element's, `UFldSemId` a field's; `NodeSemIdOf` in
    pasparser_expr.inc is where that discipline is written down, per node
    shape. A bare "is there an identity" channel hands a `set of TCol` its
    ELEMENT's member names (measured, frankB) -- so never add a channel whose
    name does not say whose it is.
    decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
  SEM_NONE = -1;
  { The boolean family's base. Values BELOW it are `SEM_BOOL_BASE - width`, so
    ByteBool is -17, WordBool -18, LongBool -20 and QWordBool -24. The gap
    -2..-16 is deliberate headroom for the next family; do not close it. }
  SEM_BOOL_BASE = -16;
  { THE SECOND BOOLEAN FAMILY, and it is deliberately BELOW the first rather
    than beside it: `Boolean16`/`Boolean32`/`Boolean64` are Pascal booleans of
    a larger size, so `SemIsBool` -- which asks `< SEM_BOOL_BASE` -- is TRUE
    for them too, and every reader that only wants "is this a sized boolean,
    and how wide" keeps working untouched. That is the same negative-space
    property the enum boundary above buys, applied a second time: an unwidened
    reader gets a TRUE answer, never a wrong one.

    THE TWO FAMILIES DIFFER IN EXACTLY TWO THINGS, measured against fpc 3.2.2
    2026-09-09, and everything else about them is shared:

      Ord(True)            BooleanNN 1        *Bool all-bits-set (-1)
      the ordinal's sign   BooleanNN UNSIGNED  *Bool SIGNED

    `Boolean16(65535)` answers 65535 and `WordBool(65535)` answers -1 -- one
    probe, both halves, and a value inside the signed range cannot tell them
    apart. High/Low follow the same split: 1/0 here, -1/0 there.

    So only two things are family-aware -- BoolStorageKindOf (signedness) and
    the True-materialisation in ir.inc. `SemBoolWidth` decodes BOTH, which is
    what keeps the other twenty readers out of this.

    -25..-32 is headroom between the families; do not close that either.
    feature-p-the-booleannn-family-of-explicit-width-boolean-type-names }
  SEM_PBOOL_BASE = -32;

  NILCHK_DEFAULT = 0;
  NILCHK_ON      = 1;
  NILCHK_OFF     = 2;
  { The HIGH BIT of a TokNChecks byte is {$IMPLICITEXCEPTIONS OFF} at that
    token. Carried in the nil-check byte so that every copy the token arrays
    already make (shift, nest, template, spec) carries it too -- a parallel
    array would need adding at all of them. Readers of the nil-check state
    mask it off with TOKN_NILCHK_MASK. }
  TOKN_IMPLEXC_OFF = $80;
  { Beside it, and part of NChecksVal itself so that push/pop and every unit
    boundary save it: the complete boolean evaluation switch, B with a plus. }
  TOKN_BOOLEVAL = $40;
  TOKN_NILCHK_MASK = $03;

  MAX_TEMPLATES = 128;
  MAX_TEMPLATE_PARAMS = 6;   { was 4 -- MEASURED insufficient: rtl-generics'
                               TDictionaryEnumerable declares SIX (three of them
                               through {$DEFINE CUSTOM_DICTIONARY_CONSTRAINTS :=
                               TKey, TValue, THashFactory}, so the arity is not
                               visible in the declaration). Not a runaway: at 4
                               the wall was generics.dictionariesh.inc:127 with a
                               capacity message; at 6 it is line 4165 of the
                               4165-line generics.collections.pas with an
                               unexpected token -- the frontier moved to the end
                               of the unit and the error changed KIND. If raising
                               this ever moves the failure to the NEW number,
                               that is recursion wearing a capacity error's
                               clothes; look for the loop, not a bigger array.
                               Cost is a STRIDE, not a slot: TemplateParamNames
                               (x MAX_TEMPLATES), NSpecArg/NSpecIns (x
                               MAX_NESTED_SPECS = 96), SpecConcreteNames/Kinds (x
                               MAX_SPECIALIZATIONS), plus three locals in
                               pasparser_generic.inc. Measured linear at +20772 B
                               of bss per slot: 4 -> 100985812, 6 -> 101027356,
                               8 -> 101068900. Left at the measured requirement
                               rather than 8: two more slots is a guess about a
                               corpus that hides its own arity behind a macro. }
  MAX_GEN_METH_IMPL = 8192;  { mode-Delphi `procedure TFoo<T>.M` headers per compilation. See GenMethImplSOff. }
  MAX_TEMPLATE_TOKENS = 65536;  { FPC fgl alone buffers ~14k tokens of generic method bodies }
  MAX_NESTED_TOKENS = 8192;
  MAX_LIFTS = 1024;
  NEST_SELF_DOT = 7301;   { IVal of the dot in a `__nestself.` the lifter put before a bare member name }
  MAX_LIFT_CAPS = 2048;
  MAX_GENERIC_METHODS = 2048;   { buffered generic method BODIES per compilation.
                               FPC fgl has ~211. MEASURED insufficient at 512:
                               rtl-generics' generics.collections + its two
                               dictionary includes trip `too many generic
                               methods` at generics.collections.pas:3983, which
                               is the rung-6b corpus wall behind the try/asm
                               body-extent fix.
                               Unlike MAX_TEMPLATE_PARAMS this is a plain SLOT,
                               not a stride: TGenericMethod is three Integers.
                               MEASURED linear at 12 B of bss per slot --
                               512 -> 101076508, 1024 -> 101082652,
                               2048 -> 101094940, so this bump costs 18432 B and
                               nothing else. That is why it is set with headroom
                               rather than at the requirement: the OPPOSITE call
                               from MAX_TEMPLATE_PARAMS (20772 B per slot, left
                               at the measured minimum), for the opposite reason,
                               and deliberately. Rank the cost, not the shape of
                               the constant.
                               The exact requirement is NOT measured; it is above
                               512 and at most 2048. To measure it, print
                               GenericMethodCount at end of compilation -- the
                               limit check cannot report it, since it only fires
                               at the cap. }
  MAX_PENDING_SPECS = 256;
  MAX_PENDING_CONSTRAINTS = 256;   { deferred generic-constraint checks; see PendCon* }
  MAX_PENDING_PTRTARGETS  = 512;   { deferred `^T` pointee names; see PendPtr*. Overflow STOPS RECORDING rather than erroring -- a capacity limit must never manufacture a refusal, so a program past the cap degrades to the silent acceptance that was the behaviour everywhere before this list existed. }
  MAX_SPECIALIZATIONS = 256;
  MAX_GENERIC_FUNCS = 128;
  MAX_GM_SPECS = 32;   { of one generic method }
  MAX_GENERIC_METHOD_SPECS = 256;   { see GMSpecMeth }
  { "not inside a specialization's method body". NOT -1: -1 is a real scope --
    the main program -- and is exactly the value this has to tell apart. }
  SPEC_HOST_NONE = -2;
  MAX_PENDING_GFSPECS = 256;
  { distinct nested generic uses (`class(specialize TBase<T>)`, a field of a
    generic type) inside ONE template body -- see the nested-specialization
    note in pasparser_*.inc. The +1 slot holds the declaration being deferred. }
  MAX_NESTED_SPECS = 96;   { was 24 -- MEASURED insufficient: rtl-generics' generics.collections
                             exhausts 24 at line 1313 and compiles past it at 96. Not a runaway;
                             raising it moved the frontier ~1200 lines further into the unit.
                             Cost is 96 AnsiStrings x2 + 96*MAX_TEMPLATE_PARAMS TRawTokens. }
  { The prerequisite buffer's capacity, named ONCE. It was spelled out at three
    guards in pasparser_generic.inc, each with its own reservation arithmetic
    (1 token, n+4, 8+2*nArgs) -- three encodings of one limit, and a fourth
    writer with no guard at all. The formula still mentions MAX_TEMPLATE_PARAMS
    while the buffer now also carries hoisted record BODIES, which have nothing
    to do with template parameters; that is a sizing question, not a spelling
    one, and naming it is what makes it askable.
    refactor-p-one-prerequisite-emitter-not-four-doors-into-nspecins }
  PREREQ_CAP = MAX_NESTED_SPECS * (8 + 2 * MAX_TEMPLATE_PARAMS);
  MAX_OP_OVERLOADS = 1024;   { FmtBCD alone declares 50 }

type
  TTemplate = record
    Name     : AnsiString;
    TokStart : Integer;
    TokCount : Integer;
    { type parameters live in the parallel TemplateParamNames/TemplateNParams
      globals (managed-string arrays inside record-array elements misbehave) }
  end;

  TSpecialization = record
    Name         : AnsiString;  { e.g. TIntStack }
    TemplateName : AnsiString;  { e.g. TStack }
    { concrete args live in SpecConcreteNames/Kinds/SpecNParams globals }
  end;

  TGenericFunc = record
    Name     : AnsiString;
    { DEAD since the type-parameter list moved to GenericFuncParams -- kept
      because this record's layout is BAKED INTO THE COMPILER BINARY (see the
      note on GenericFuncIsDelphi below), so removing a field is exactly as
      impossible as adding one. Nothing reads it. }
    Param    : AnsiString;
    IsFunc   : Boolean;
    TokStart : Integer;
    TokCount : Integer;
  end;

  { A buffered generic-class method body, kept so a specialization that is
    parsed AFTER the method (e.g. the template lives in a used unit and the
    `specialize` is in the program) can still materialise the method. }
  TGenericMethod = record
    TemplateIdx : Integer;
    TokStart    : Integer;
    TokCount    : Integer;
  end;

  TPendingGFSpec = record
    GenFuncIdx   : Integer;
    ConcreteKind : TTokenKind;
    ConcreteName : AnsiString;
    SpecName     : AnsiString;
  end;

  { MFK_* -- which MECHANISM wrote this slot. Carried per-fixup because the
    whole array used to arrive at DCE as one undifferentiated root kind; see
    the DCE_WHY_IMT..DCE_WHY_PYSIG block. It is REPORTING ONLY: every kind is
    marked exactly as before, so no kind here changes what survives. }
const
  PACKENUM_CORBA = 32;   { ... and the interfaces-corba bit }
  PACKENUM_MPLUS = 16;   { the $M+ bit in PackEnumVal and the TokPackEnum words }
  MFK_VMT      = 0;   { UClsVMTOffset[ci] + slot*8 -- a real dispatch slot }
  MFK_IMT      = 1;   { an interface method table entry }
  MFK_RTTIPROP = 2;   { published property getter/setter }
  MFK_RTTIMETH = 3;   { TMethInfo.Code }
  MFK_PYSIG    = 4;   { NilPy ProcSig Code word }
  MFK_MGMTOP   = 5;   { a class field's record Initialize/Finalize (layout kind 8) }

type
  TMethodFixup = record
    DataPos : Integer;
    ProcIdx : Integer;
    Kind    : Integer;   { MFK_* }
  end;

  TDataPtrFix = record
    DataPos   : Integer;   { byte offset in Data[] of the 8-byte pointer slot }
    TargetOff : Integer;   { byte offset in Data[] the slot should point at }
  end;

const
  { WHY A REFUSAL REASON TRAVELS AS A CODE AND NOT ONLY AS PROSE.
    TryAssignThreadVarStorage has FIVE refusal reasons and its two callers must
    treat them DIFFERENTLY -- which a Boolean plus a string cannot express, so
    both callers were forced into ONE policy for all five. Pascal's single
    policy is right (every refusal is an Error; `threadvar` has never compiled,
    so no program can regress). C's was not: it warned on all five.

    THE FIVE ARE NOT ONE KIND, and that is the whole reason this code exists.
    Measured 2026-09-19, each with NO flag at all: ARCH fires on every
    non-x86-64 target, NOINSTALL on every --emit-obj/--shared build, ARRAY on
    `__thread int b[4];` and TYPE on a `__thread` struct -- four of the five are
    reachable in an ordinary build, against the filing ticket's "not reachable
    today by accident", which was measured on the fifth only. So they split:

      AREAFULL is a CONFIGURATION choice the programmer can undo, and the
      message already names the flag that undoes it (-dPXX_TLS_USER_4K/_8K/
      _16K). Stopping is actionable, so C now Errors on it -- the same answer
      Pascal gives for the identical mistake.

      ARCH / NOINSTALL / ARRAY / TYPE are OUR limits, not the programmer's
      mistake. Erroring on them would refuse `__thread` on every target but
      x86-64 and in every object-emitting build -- deleting a feature that
      compiles and is CORRECT today, because in a single-threaded program one
      shared copy IS one copy per thread. Those stay warnings.

    The codes are also what lets the warning fire once per REASON instead of
    once per COMPILATION. Measured before the change: a TU declaring a
    `__thread` array AND a `__thread` struct reported the array and suppressed
    the struct entirely -- repeating one fact per declaration is noise, which is
    what the old one-shot was for, but suppressing a DIFFERENT fact is
    under-reporting, and a silently degraded declaration is a latent data race.
    bug-c-a-thread-declaration-that-does-not-fit-the-tls-area-becomes-a-shared-global-with-only-a-warning }
  TLSREFUSE_NONE      = 0;  { assigned a per-thread slot; not a refusal }
  TLSREFUSE_ARCH      = 1;  { not TargetHasTlsBlock: this target installs no per-thread block }
  TLSREFUSE_NOINSTALL = 2;  { --emit-obj/--shared: no ELF entry point installs the block }
  TLSREFUSE_ARRAY     = 3;  { an array is reached through its symbol; scalars first }
  TLSREFUSE_TYPE      = 4;  { managed/record/set: needs per-thread init+final }
  TLSREFUSE_AREAFULL  = 5;  { the user area is full -- raise it on the COMMAND LINE }
  { THE SIXTH IS NOT A REFUSAL BY TryAssignThreadVarStorage -- IT IS A
    DECLARATION THAT NEVER REACHED IT. The five above are answers the allocator
    GAVE; this one is the absence of a question. A `static __thread int t;`
    inside a function body is consumed by the block-scope storage-class loop in
    ParseCStatementAST, which records only `static`, so the qualifier is gone
    before any symbol exists and there is no idx to ask about. That is why this
    row was the ONLY silent member of the family: the warning it should have had
    lives in a path it never entered.

    IT IS PER-DECLARATION AND NOT TU-LEVEL, which matters for one specific
    reader: cpreproc.inc's `__pxx_thread_local__` predefine is derived from the
    TWO TU-level refusals (ARCH and NOINSTALL) and says in its own comment that
    a sixth TU-LEVEL reason would belong there. This is not one -- whether a
    declaration sits at file or block scope is not knowable before a token is
    read -- so the predefine is deliberately unaffected. A C program can still
    test __pxx_thread_local__ to learn whether file-scope scalars get real
    per-thread storage, which is exactly what it claims and no more.

    bug-c-thread-local-storage-still-shares-one-copy-off-x86-64-and-a-warning-is-all-that-stands-there }
  TLSREFUSE_FUNCSCOPE = 6;  { declared inside a function body WITH `static`: never reaches the allocator }
  { THERE WAS A SEVENTH AND IT LASTED UNDER AN HOUR -- recorded so nobody
    re-adds it. TLSREFUSE_FUNCAUTO was a warn-once flag for a block-scope
    `__thread` with no `static`. That shape now ERRORS (cparser.inc,
    CWarnFuncScopeThreadLocal) because gcc refuses the program outright and the
    population a refusal could break is empty by construction, so there is
    nothing to warn ONCE about: an Error stops, and one report is all there is.
    A warn-once flag for an Error is a name for a thing that does not happen.

    If that Error is ever softened back to a warning, the flag comes back WITH
    it -- the two function-scope facts are different (shared across threads
    versus a discarded storage class and an uninitialised automatic) and
    sharing one slot means a TU with both shapes reports one and suppresses the
    other.

    bug-c-a-bare-thread-in-a-function-body-is-accepted-and-returns-a-garbage-value }
  TLSREFUSE_MAX       = 6;

var
  TARGET_PTR_SIZE    : Integer;
  Templates          : array[0..MAX_TEMPLATES-1] of TTemplate;
  TemplateCount      : Integer;
  Specializations    : array[0..MAX_SPECIALIZATIONS-1] of TSpecialization;
  { Was this specialization minted inside a unit's IMPLEMENTATION section? The
    same channel every other declaration table gained when the interface/
    implementation boundary was enforced. FindSpecialization is a VISIBILITY
    check and had only the unit half of the answer, so it kept saying yes about
    a row the class table had already begun refusing -- and the two disagreeing
    is worse than either rule alone: the "exact re-statement, skip it" shortcut
    fired on a row the type lookup then would not accept, and the importer's own
    declaration was never emitted.
    bug-p-a-specialization-minted-in-a-units-implementation-is-seen-by-the-importers-duplicate-test }
  SpecDeclImpl       : array[0..MAX_SPECIALIZATIONS-1] of Boolean;
  { Templates[] index each specialization was minted from. TSpecialization
    carries the template's NAME, and a name is not an identity: two files may
    each declare a `TBox<T>`, and the minted alias for both is `TBox$Integer`.
    ParseSpecialization's "an exact re-statement is a no-op" shortcut compared
    the two by NAME and skipped the second declaration, so a program shadowing
    an imported template got the IMPORT's fields.
    bug-p-a-generic-declaration-does-not-shadow-an-imported-one-of-the-same-name }
  SpecTemplateIdx    : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  SpecializationCount: Integer;
  TemplateTokens     : array[0..MAX_TEMPLATE_TOKENS-1] of TRawToken;
  { The SOURCE SPELLING of each pooled template token, the same channel
    TokSrcOff/TokSrcLen carry for Tokens[] and for the same reason: SOffset/SLen
    hold text only for what the lexer scanned as a WORD or a string literal --
    identifiers, KEYWORDS and strings -- and nothing for punctuation or numbers,
    so a window built from them alone drops a body's punctuation.

    THE `identifiers and strings` THIS SENTENCE USED TO SAY WAS WRONG ABOUT
    KEYWORDS, and it was quoted onward twice (pasparser_name.inc's
    IsConcreteTypeArgKind and IsMethodNameTokAt both told their callers that a
    type-keyword token carries no text). It does. The Pascal lexer sets
    CurTok.SVal for every word token before LexAppend copies it, which is what
    lets `specialize TBox<Double>` read `Double` back out of the pool through
    GetTokenStr -- live, working code that could not exist if the sentence held.
    Measured 2026-09-09 while making the nine redeclarable builtin type names
    reach the type-declaration parser as identifiers, which reads their
    SPELLING out of exactly this channel. The reason TokSrcOff exists is
    unchanged and is the punctuation, not the keywords. A specialization splices VERBATIM COPIES
    of these tokens into Tokens[], and a copy with no span leaves the splice
    unable to say what the token said. Captured beside Kind/IVal/Line/SOffset,
    zeroed for a SUBSTITUTED token because its text is no longer the
    template's. bug-a-the-near-context-window-is-stale-after-a-token-splice }
  TemplateSrcOff     : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  TemplateSrcLen     : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  { THE LEXICAL DIRECTIVE STATE of each pooled template token -- the same nine
    channels ShiftTokParallel carries for Tokens[], for the reason the spelling
    channel above exists and one concept further along.

    A directive is processed in the LEX pass, so the only record of what was in
    force at a given token is the per-token snapshot. A generic template is
    buffered here and spliced back into Tokens[] at the SPECIALIZATION SITE,
    where ShiftTokParallel correctly fills the gap from the token before the
    splice -- correct for a SYNTHESIZED token, which is lexically continuous
    with its neighbours, and wrong for a verbatim copy of a template token,
    which is not. So a generic body took its {$R}/{$Q}/{$H}/... state from
    wherever it happened to be instantiated.

    Measured 2026-09-07: `{$R+}` around a `byte := longint` inside a generic
    method body, specialized from a program compiled `{$R-}`, silently
    truncated 1234 to 210 where fpc raises 201 -- and the mirror image, a
    `{$R-}` region in the template instantiated under `{$R+}`, raised a range
    error fpc does not. A silent wrong answer in one direction and a spurious
    runtime error in the other. The plain (non-generic) cross-unit method is
    correct, which is what says this is the specialization splice and not the
    unit boundary.

    ShiftTokParallel's own comment already names this class -- "a caller that
    HAS real tokens cannot say so through this procedure, so it does not try
    to: the specializer overwrites these slots itself" -- and had it done for
    the spelling channel alone (95c98db70). This is the sibling arm.

    PARALLEL ARRAYS, NOT A RECORD, and not by preference: a record's layout is
    hard-coded in symtab.inc's REC_* tables and baked into the compiler binary,
    so round 0 of the fixedpoint cannot compile a new field. See the note at
    GenericFuncParams, where the same wall was hit and measured.
    bug-p-a-generic-body-takes-its-directive-state-from-the-specialization-site }
  TemplatePackRecords : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  TemplatePackEnum    : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  TemplateNChecks     : array[0..MAX_TEMPLATE_TOKENS-1] of Byte;
  TemplateQChecks     : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateAssertions  : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateRChecks     : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateIChecks     : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateScopedEnums : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateHMinus      : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecializeTemplateName: AnsiString;
  { Active substitution set for SpecializeStream (param name -> concrete token),
    filled by each caller right before streaming. Multi-param generics
    substitute all entries in one pass. }
  SpecSubShadowed : array[0..MAX_TEMPLATE_PARAMS-1] of Boolean;  { a type parameter whose name the TEMPLATE also declares (field/param/local/method). Accumulated across every SpecializeStream call for one template -- the class body and each method body are separate calls, and a field declared in the body is used in the methods. Keyed on the template, NOT the specialization: SetSpecSubs runs once per stream, so resetting per specialization cleared it between the class body and the methods. See SpecSubNamePosition. }
  SpecSubShadowTi : Integer;  { the template SpecSubShadowed was accumulated for }
  SpecSubShadowValid : Boolean;  { has SpecSubShadowTi been set at all? A Boolean rather than a -1 sentinel so BSS zero-init already means "not computed" -- template index 0 is a real index and would alias a sentinel. }
  { mode-Delphi ONLY. DelphiRewriteGenericUses rewrites a generic method impl
    header `procedure TFoo<T>.M;` into the objfpc spelling `procedure TFoo.M;`
    by DELETING the `<T>` group -- which also deletes the only thing that told
    the header apart from the impl of a same-named NON-generic class's method.
    ParseSubroutine then resolves ownership by name and, when both classes
    declare a method of that name, hands the template's body to the ordinary
    class, where the template's class vars do not exist
    (bug-p-a-generic-methods-out-of-line-header-binds-to-a-same-named-non-generic-class).
    So record what the deletion throws away. Keyed on the class-name token's
    SOffset -- a source character offset, unique per occurrence and unaffected
    by the token-array shifting that RemoveTokens/InsertTokens do, which token
    INDICES are not (DelphiRewriteGenericUses runs to a fixed point, per
    template, and every round can move them).
    Delphi-only by construction: objfpc source spells this header `TFoo.M`
    itself, nothing rewrites it, no entry is ever recorded, and that genuinely
    ambiguous case keeps resolving exactly as before. }
  GenMethImplSOff : array[0..MAX_GEN_METH_IMPL-1] of Integer;
  { ...and the ARITY of the `<...>` that was stripped from that header, because
    the name alone cannot tell two ARITY-OVERLOADED templates apart and that is
    legal Pascal: rtl-generics declares `TGStringComparer<T, THashFactory>` and
    `TGStringComparer<T>` in one unit. Matching a method impl by name alone
    attributed the two-parameter body to the one-parameter template, bound only
    `T`, and minted a specialization whose second argument was the PARAMETER NAME
    `THashFactory`.
    bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
  GenMethImplNArgs : array[0..MAX_GEN_METH_IMPL-1] of Integer;
  GenMethImplCount : Integer;
  SpecSubNames  : array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  SpecSubValues : array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  SpecSubKinds  : array[0..MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  SpecSubCount  : Integer;
  TypeSectionDepth : Integer; { >0 while inside a nested class-local type section — defers the pending-specialization flush to the OUTERMOST section end }
  { Per-template type parameters + per-specialization concrete args, parallel
    to Templates[]/Specializations[] (flat ti*MAX_TEMPLATE_PARAMS+k layout). }
  TemplateParamNames : array[0..MAX_TEMPLATES*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  TemplateNParams    : array[0..MAX_TEMPLATES-1] of Integer;
  { KeyStrs[] index of the source file each template was CAPTURED from, so a
    specialization splice can say where its pasted tokens came from. -1 when the
    template came from a source with no range mark (the main file before its
    first marker). See PasSpliceTokFile.
    bug-p-a-diagnostic-in-a-used-unit-names-the-wrong-source-file }
  TemplateSrcKey     : array[0..MAX_TEMPLATES-1] of Integer;
  { Was this template written in the mode-Delphi surface (`TFoo<T> = class`)
    rather than objfpc's `generic TFoo<T>`? Remembered per template because the
    use-rewriting sweep is re-run over EARLIER templates once a later one
    collapses a group they could not — and each sweep must use its own
    template's spelling. bug-a-a-nested-inline-specialize-is-refused-outside-a-type-section }
  TemplateIsDelphi   : array[0..MAX_TEMPLATES-1] of Boolean;
  { UNIT IDENTITY for a template, the two columns Templates[] never had.
    Templates[] is Name/TokStart/TokCount and nothing else, so a template
    declared in a unit's IMPLEMENTATION section was reachable by name from every
    importer -- the sibling of the specialization leak that IMPLTAB_SPEC already
    fixes. Same two facts the alias table records (AliasUnitIdx/AliasDeclImpl),
    read through the same DeclVisibleSect predicate.
    bug-p-a-generic-template-declared-in-a-units-implementation-is-visible-to-its-importers }
  TemplateUnitIdx    : array[0..MAX_TEMPLATES-1] of Integer;
  TemplateDeclImpl   : array[0..MAX_TEMPLATES-1] of Boolean;
  { Nested generic prerequisites collected by ParseSpecialization for ONE
    deferral, plus the token buffer it emits them from. Global for the same
    reason the other parser side channels are: fill / consume / discard within
    one call, never carried across one. }
  NSpecName   : array[0..MAX_NESTED_SPECS-1] of AnsiString;
  NSpecTmpl   : array[0..MAX_NESTED_SPECS-1] of AnsiString;
  NSpecArg    : array[0..MAX_NESTED_SPECS*MAX_TEMPLATE_PARAMS-1] of TRawToken;
  NSpecNArg   : array[0..MAX_NESTED_SPECS-1] of Integer;
  NSpecCount  : Integer;
  NSpecIns    : array[0..PREREQ_CAP-1] of TRawToken;   { guarded via PrereqReserve }
  NSpecInsCnt : Integer;
  { Deferral round counter per specialization NAME. A specialization whose body
    names an unregistered nested one re-emits itself behind its prerequisites
    and re-parses, which terminates only while the unmet set shrinks. Two
    specializations that require EACH OTHER (`TP<A,B>` with a member of type
    `TP<B,A>`) shrink nothing: each defers on the other forever, growing the
    token stream every round, so the compiler span at 100% CPU with no
    diagnostic. Legitimate deferral depth cannot exceed the number of distinct
    specializations, so a name that has deferred more rounds than that is in a
    cycle. bug-p-mutually-recursive-generic-specialization-hangs-the-compiler }
  SpecDeferName  : array[0..MAX_SPECIALIZATIONS-1] of AnsiString;
  SpecDeferRound : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  SpecDeferCount : Integer;
  SpecConcreteNames  : array[0..MAX_SPECIALIZATIONS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  { WHICH DECLARATION each concrete argument NAME resolved to, at the point the
    specialization was registered -- SpecArgIdentity's number, not a spelling.

    SpecConcreteNames beside it is a SPELLING, and the already-declared shortcut
    compared only those, so two routines that each declare
    `type TRec = ...; TBoxRec = specialize TBox<TRec>` read as one declaration
    restated: the inner one was consumed as a no-op and its `ib.f` was the OUTER
    TRec. Two different types, one specialization, because a name stood in for
    the thing it names. The bare `TRec` one line above resolves correctly -- the
    five name tables are scoped since 0221a024a -- so the compiler knew which
    type was meant and the dedup did not ask.
    bug-p-a-specializations-concrete-argument-is-keyed-by-its-spelling-so-two-scopes-types-collide }
  SpecConcreteIds    : array[0..MAX_SPECIALIZATIONS*MAX_TEMPLATE_PARAMS-1] of Integer;
  SpecConcreteKinds  : array[0..MAX_SPECIALIZATIONS*MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  SpecNParams        : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  { The unit each specialization was MATERIALISED in. The table is global;
    the type it produces is not — SpecializeStream declares an ordinary
    class/record in whatever unit is being parsed, and that declaration is
    scoped by the same uses rule as any other. Two units that each write
    `T = specialize TTest<LongInt>;` without using each other must each get
    their own, so the already-declared shortcut has to ask whether the one
    it found is reachable from here. tgeneric96. }
  SpecUnitIdx        : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  { The ROUTINE each specialization was declared in (CurProc at registration,
    -1 = unit/global), the same key AliasOwnerProc, UClsOwnerProc, StrConstOwner
    and SetConstOwner carry -- see ScopeReachesProc for the one rule all of them
    share. The SIXTH table to need it, and the one that reads as a global fact
    hardest, because the table genuinely is one flat list.

    Without it the already-declared shortcut fired on a row THIS SCOPE CANNOT
    SEE: two sibling routines each declaring `type TBoxRec = specialize
    TBox<TRec>` over one global TRec left the second consumed as a no-op, while
    the class it would have declared is scoped to the FIRST routine by
    UClsOwnerProc -- so `var b: TBoxRec` in the second answered `unknown type`.
    The two halves of one question disagreed, which is the exact shape
    FindSpecialization's own header records from the unit/section level
    (bug-p-a-specialization-minted-in-a-units-implementation-is-seen-by-the-importers-duplicate-test);
    this is that rule one level finer. }
  SpecOwnerProc      : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  SpecializeTokens   : array[0..MAX_TEMPLATE_TOKENS-1] of TRawToken;
  SpecSrcOff         : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;  { see TemplateSrcOff -- the same channel, one pool further along }
  SpecSrcLen         : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  { see TemplatePackRecords -- the same nine channels, one pool further along.
    Unlike the spelling channel these are copied for a SUBSTITUTED token too:
    the text changes, but the directive region the token sits in does not. }
  SpecPackRecords    : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  SpecPackEnum       : array[0..MAX_TEMPLATE_TOKENS-1] of Integer;
  SpecNChecks        : array[0..MAX_TEMPLATE_TOKENS-1] of Byte;
  SpecQChecks        : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecAssertions     : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecRChecks        : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecIChecks        : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecScopedEnums    : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  SpecHMinus         : array[0..MAX_TEMPLATE_TOKENS-1] of Boolean;
  TemplateTokenCount : Integer;
  { Nested routines (Approach B / lambda-lifting): a nested procedure/function is
    forward-declared in place and its full body stashed here to be re-parsed as a
    fresh top-level routine once the enclosing routine finishes. See
    ParseNestedRoutine / FlushPendingNestedProcs in pasparser_decl.inc. }
  PendNestTok        : array[0..MAX_NESTED_TOKENS-1] of TRawToken;
  { …and the THIRTEEN token-parallel channels, which the stash carried none of.
    The stash/flush is a THIRD token mover beside InsertTokens and RemoveTokens
    and it was never added to ShiftTokParallel's audit, so a lifted body was
    re-parsed against whatever sat at the appended indices: the two spelling
    channels (a later syntax error named the wrong token) and, silently, the
    seven directive states -- MEASURED 2026-09-08, `{$R+}` was NOT in force
    inside a lifted nested routine, so an out-of-range store wrote and the
    program carried on where fpc 3.2.2 raises Runtime error 201.
    StashTokParallel / UnstashTokParallel in lexer.inc hold this list; it is the
    same list as EnsureTokCapacity's and ShiftTokParallel's and a new parallel
    array must be added to all three.
    bug-p-after-a-nested-routine-is-lifted-a-later-syntax-error-names-the-wrong-token }
  PendNestPackRecords : array[0..MAX_NESTED_TOKENS-1] of Integer;
  PendNestQChecks     : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestAssertions  : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestRChecks     : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestIChecks     : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestNChecks     : array[0..MAX_NESTED_TOKENS-1] of Byte;
  PendNestScopedEnums : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestPackEnum    : array[0..MAX_NESTED_TOKENS-1] of Integer;
  PendNestHMinus      : array[0..MAX_NESTED_TOKENS-1] of Boolean;
  PendNestSrcOff      : array[0..MAX_NESTED_TOKENS-1] of Integer;
  PendNestSrcLen      : array[0..MAX_NESTED_TOKENS-1] of Integer;
  PendNestCAttrFlags  : array[0..MAX_NESTED_TOKENS-1] of Word;
  PendNestCAttrAlign  : array[0..MAX_NESTED_TOKENS-1] of Integer;
  PendNestCount      : Integer;
  { Per-routine boundaries within PendNestTok: a single enclosing body may stash
    several nested routines back to back, so the flush records each as its own
    DeclItem span (one ParseSubroutine per routine). }
  PendNestRtnStart   : array[0..MAX_LIFTS-1] of Integer;
  { ...and WHICH ROUTINE each one was declared inside. The lift re-parses the
    stashed tokens as a TOP-LEVEL sibling, where CurProc is -1, so the header's
    parameter and result types are resolved with no routine scope at all -- and a
    nested routine whose signature names one of the enclosing routine's local
    types is then told `unknown type`, in the appended builtin unit, for a name
    that resolved perfectly the first time the header was read in place. This
    column is what LiftedScopeProc is filled from.
    bug-p-a-lifted-nested-routines-signature-cannot-see-the-enclosing-routines-local-type }
  PendNestRtnParent  : array[0..MAX_LIFTS-1] of Integer;
  PendNestRtnCi      : array[0..MAX_LIFTS-1] of Integer;   { MethImplOwnerCi there: the class of the method around it }
  { ...and the SOURCE FILE each came from (PasSrcRange key id, -1 = none, and
    the DWARF file id). The flush appends the stashed tokens at the END of the
    stream, after every builtin unit, where the token->file map names the last
    file lexed: an error inside a lifted routine said `in: builtinheap.pas` for
    the author's own line. The flush plants these at each routine's new start.
    bug-p-a-bodiless-procedure-declaration-is-accepted-and-swallows-the-next-routine }
  PendNestRtnSrcId   : array[0..MAX_LIFTS-1] of Integer;
  PendNestRtnDbgFile : array[0..MAX_LIFTS-1] of Integer;
  PendNestRtnCount   : Integer;
  { Lambda-lift descriptors: a nested routine that captures enclosing state is
    given a mangled unique name; ParseSubroutine looks the name up here (both at
    the forward decl and the real definition) and appends the captured state as
    extra params, copying the type metadata snapshotted at the capture site (the
    enclosing Syms slots are recycled by the time the lifted body is parsed, so
    indices can't be stored — only snapshots). See ParseNestedRoutine. }
  LiftName           : array[0..MAX_LIFTS-1] of AnsiString;
  LiftOwnerCls       : array[0..MAX_LIFTS-1] of Integer;   { UCls index, -1 none }
  LiftUnit           : array[0..MAX_LIFTS-1] of Integer;   { CurrentUnitIdx where it was lifted }
  LiftHost           : array[0..MAX_LIFTS-1] of Integer;   { SpecBodyHostUnitIdx there }
  { the overloads of one nested routine share the mangled name and the frame:
    each has its own slots from LiftFrameBase on, and LiftNameOff, the place of
    its name's text, tells them apart. LiftFrameNext is kept in the first one }
  LiftFrameNm        : array[0..MAX_LIFTS-1] of AnsiString;
  LiftFrameBase      : array[0..MAX_LIFTS-1] of Integer;
  LiftFrameNext      : array[0..MAX_LIFTS-1] of Integer;
  LiftFrameCap       : array[0..MAX_LIFTS-1] of Integer;
  LiftNameOff        : array[0..MAX_LIFTS-1] of Integer;
  LiftIsGroup        : array[0..MAX_LIFTS-1] of Boolean;
  LiftNeedSelf       : array[0..MAX_LIFTS-1] of Boolean;
  LiftSelfCi         : array[0..MAX_LIFTS-1] of Integer;
  LiftCapStart       : array[0..MAX_LIFTS-1] of Integer;
  LiftCapCount       : array[0..MAX_LIFTS-1] of Integer;
  { its address is taken with @: it takes one leading pointer, to the frame of
    captured addresses the enclosing routine keeps in LiftFrame, and is the
    Code of a {Code, Data} pair. feature-p-procedural-types-that-are-nested }
  LiftMethCls        : array[0..MAX_LIFTS-1] of Integer;   { a routine nested in a CLASS method: the class, whose constants and class variables it sees }
  LiftEsc            : array[0..MAX_LIFTS-1] of Boolean;
  LineBreakOff       : Integer;   { the #10 of LineEnding in TokChars, see ReserveLineBreak }
  NestedTypeSeen     : Boolean;   { a type `is nested` was declared }
  LiftCount          : Integer;
  LiftCapName        : array[0..MAX_LIFT_CAPS-1] of AnsiString;
  LiftCapTk          : array[0..MAX_LIFT_CAPS-1] of TTypeKind;
  LiftCapRec         : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapArr         : array[0..MAX_LIFT_CAPS-1] of Boolean;
  LiftCapShape       : array[0..MAX_LIFT_CAPS-1] of TCapShape;
  LiftCapDyn         : array[0..MAX_LIFT_CAPS-1] of Integer;
  { A captured FIXED-size array's shape. A dynamic array is self-describing at
    runtime (LiftCapDyn > 0, ArrLen := -1), but a fixed one carries its extent
    only in its TYPE, and the enclosing Syms slot is recycled before the lifted
    body is parsed -- so the element count and low bound have to be snapshotted
    here or the lifted `var` param inherits AllocParam's open-array placeholder
    (ArrLen := 1000) and indexes off a lo of 0. Both are what pFixedLen/pFixedLo
    already carry for an ordinary named-fixed-array param. 0 = not a fixed
    array. }
  LiftCapFixedLen    : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapFixedLo     : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapPtrTk       : array[0..MAX_LIFT_CAPS-1] of TTypeKind;
  LiftCapPtrRec      : array[0..MAX_LIFT_CAPS-1] of Integer;
  { ...and the rest of the captured pointer's identity, so a nested routine that
    captures a `^PChar` gets a `^PChar` parameter rather than a flattened PChar.
    Prime TTypeRef territory: this table redeclares the same tuple for the third
    time. feature-a-typeref-migrate-consumers }
  LiftCapPtrDepth    : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapPtrBaseTk   : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapPtrBaseRec  : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapPtrLink     : array[0..MAX_LIFT_CAPS-1] of Integer;  { SymPtrElemAlias }
  LiftCapIsSub       : array[0..MAX_LIFT_CAPS-1] of Boolean;  { a subrange, with its bounds }
  LiftCapSubLo       : array[0..MAX_LIFT_CAPS-1] of Int64;
  LiftCapSubHi       : array[0..MAX_LIFT_CAPS-1] of Int64;
  LiftCapPtrArr      : array[0..MAX_LIFT_CAPS-1] of Integer;  { SymPtrElemArrAi: what `p^[i]` indexes }
  LiftCapNDims       : array[0..MAX_LIFT_CAPS-1] of Integer;  { >= 2: a fixed array of that many dimensions }
  LiftCapDimLo       : array[0..MAX_LIFT_CAPS * MAX_ARR_DIMS - 1] of Integer;
  LiftCapDimSpan     : array[0..MAX_LIFT_CAPS * MAX_ARR_DIMS - 1] of Integer;
  LiftCapProcSig     : array[0..MAX_LIFT_CAPS-1] of Integer;
  LiftCapTot         : Integer;
  ParForSeq          : Integer;   { monotonic id for synthesized `parallel for` worker procs (__pf_<n>) }
  PFScratch          : array[0..31] of TRawToken;  { `parallel for` worker-header token build buffer }
  PFScratchN         : Integer;
  GenericFuncs       : array[0..MAX_GENERIC_FUNCS-1] of TGenericFunc;
  { KeyStrs[] index of the source file each generic ROUTINE's body was captured
    from -- the same channel TemplateSrcKey carries for Templates[], and needed
    for the same reason: a specialization splices the buffered body into ANOTHER
    file's token stream, and a diagnostic inside it must still name the file the
    code was written in. -1 when the body came from a source with no range mark
    (the main file before its first marker). Added when `generic function` in a
    unit became legal -- until then a routine body could not cross a file
    boundary and inheriting the destination was always right. See
    TemplateSrcKeyOfTok. bug-p-a-generic-function-cannot-be-declared-in-a-unit }
  GenericFuncSrcKey  : array[0..MAX_GENERIC_FUNCS-1] of Integer;
  { This routine was declared WITHOUT the `generic` keyword -- the mode-Delphi
    spelling `function Add<T>(...)`. It gates exactly one thing: whether a bare
    `Add<LongInt>(` at a USE site counts as a specialization or as two
    comparisons. Kept per-routine rather than read off the global DelphiMode for
    the same reason TemplateIsDelphi is per-template -- which surface a use may
    be written in is decided by how the TEMPLATE was spelled, and a unit
    compiled in one mode can be used from a program compiled in the other.

    A PARALLEL ARRAY, not a TGenericFunc field, for the reason SymTR is not a
    TSymbol field: TGenericFunc is a BUILT-IN record whose layout is hard-coded
    in symtab.inc's REC_TGENERICFUNC table and baked into the compiler BINARY,
    so a new field cannot be compiled by the compiler that precedes it --
    measured 2026-09-05, `"IsDelphi": no such member` out of round 0 of the
    fixedpoint with the table, the size check and the declaration all updated
    together and all agreeing with each other. GenericFuncSrcKey beside it is
    the same shape for the same record.
    feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
  GenericFuncIsDelphi : array[0..MAX_GENERIC_FUNCS-1] of Boolean;
  { The unit each generic ROUTINE was declared in -- the same channel
    TemplateUnitIdx carries for a generic CLASS, and needed for the same reason:
    a specialized body is a template body copied here from another file, so it
    must resolve its names as its DECLARING unit and not as whoever specialized
    it. That rule was implemented for a specialization's METHOD bodies
    (bug-p-a-generic-template-body-resolves-its-symbols-at-the-specialization-site)
    and a generic ROUTINE's body never got it -- measured with
    PXXDBG=p.specunit, `DoTest_TTest` parses at body-unit=-1, the PROGRAM, while
    the same unit's ordinary methods carry body-unit=60.
    bug-p-a-generic-template-body-is-resolved-in-the-specializers-scope-not-its-own }
  GenericFuncUnitIdx : array[0..MAX_GENERIC_FUNCS-1] of Integer;
  { Spliced specialized-routine name -> the declaring unit its body must parse
    as. Keyed by NAME rather than carried in a global, because parsing one
    concrete body can register another specialization (a generic routine that
    calls a second one), so the splice and the parse do not nest predictably.
    Same reason FlushPendingFuncSpecializations loops on a count its own body
    can grow. }
  GFSpecBodyName  : array[0..MAX_SPECIALIZATIONS-1] of AnsiString;
  GFSpecBodyUnit  : array[0..MAX_SPECIALIZATIONS-1] of Integer;
  GFSpecBodyCount : Integer;

  { A generic routine's TYPE PARAMETERS, one row of MAX_TEMPLATE_PARAMS per
    routine, with the used length beside it. This is the data-model half of
    bug-p-a-generic-routine-supports-exactly-one-type-parameter: TGenericFunc
    held ONE AnsiString, so `generic procedure Pair<T, S>` died at its
    implementation header with `expected '>' before ','` while generic CLASSES
    took several. The substitution engine underneath was never the limit --
    SpecSubNames/SpecSubValues/SpecSubKinds are MAX_TEMPLATE_PARAMS wide and the
    class path has always filled them.

    PARALLEL ARRAYS rather than fields on TGenericFunc, for the reason stated at
    GenericFuncIsDelphi and measured on 2026-09-05: that record's layout is
    hard-coded in symtab.inc's REC_TGENERICFUNC table and baked into the
    compiler BINARY, so a new field cannot be compiled by the compiler that
    PRECEDES it -- round 0 of the fixedpoint answers `no such member` even with
    the table, the size check and the declaration all updated together and all
    agreeing. Confirmed again here: the first cut of this fix put Params/NParams
    in the record and round 0 said `"NParams": no such member on this
    record/class`. The dead `Param` field is still declared for the same reason
    in the other direction -- removing one is as impossible as adding one. }
  GenericFuncParams  : array[0..MAX_GENERIC_FUNCS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  GenericFuncNParams : array[0..MAX_GENERIC_FUNCS-1] of Integer;
  { How many VALUE parameters the template declares -- the second half of a
    generic routine's identity, and the half that had no column. NParams above
    counts TYPE parameters, so `Add<T>(a, b: T)` and `Add<T>(a: T)` were
    indistinguishable: same name, same type arity, and both mangle to
    `Add_LongInt`. The first template swept the uses, the second found the name
    taken and emitted nothing, and the call with one argument was told
    `no overload of Add_LongInt matches these arguments` -- a true statement
    about a program whose second overload had been dropped on the floor
    (tgenfunc8.pp). The two are ordinary OVERLOADS once both bodies exist, which
    is what SpecializeInlineGenericFuncUses now emits; this column is how it
    tells "already emitted from THIS template" from "emitted from a sibling".
    0 for a parameterless template. Parallel array, not a record field, for the
    fixedpoint reason stated above. }
  GenericFuncNValParams : array[0..MAX_GENERIC_FUNCS-1] of Integer;
  { Concrete type arguments a generic METHOD was asked for, keyed by the METHOD
    NAME rather than by the class. A use site (`t.Add<Integer>(..)`) names a
    method and a receiver whose type the token stream cannot resolve, so the
    first class to expand a given name rewrites every use of that name --
    including uses belonging to a DIFFERENT class's method of the same name.
    This is how the second class recovers the set the first one consumed. See
    ExpandGenericMethod for why over-approximating here is the right direction.
    feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
  GMSpecMeth : array[0..MAX_GENERIC_METHOD_SPECS-1] of AnsiString;
  GMSpecCls  : array[0..MAX_GENERIC_METHOD_SPECS-1] of AnsiString;   { the class whose method it is }
  GMSpecNArg : array[0..MAX_GENERIC_METHOD_SPECS-1] of Integer;
  GMSpecSfx  : array[0..MAX_GENERIC_METHOD_SPECS-1] of AnsiString;   { `_A_B`, what the name gains }
  GMSpecArg  : array[0..MAX_GENERIC_METHOD_SPECS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  GMSpecKind : array[0..MAX_GENERIC_METHOD_SPECS*MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  { the method being expanded: its parameters, and one row per specialization }
  GMPar  : array[0..MAX_TEMPLATE_PARAMS-1] of AnsiString;
  GMNPar : Integer;
  GMArg  : array[0..MAX_GM_SPECS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  GMKind : array[0..MAX_GM_SPECS*MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  GMSfx  : array[0..MAX_GM_SPECS-1] of AnsiString;
  GMSpecCount : Integer;
  GenericMethods     : array[0..MAX_GENERIC_METHODS-1] of TGenericMethod;
  { The SOURCE spelling offset of each buffered method's first token -- the
    identity BufferTemplateMethodsAhead and BufferGenericMethod dedupe on, since
    the same body can be reached twice: once by the lookahead a nested `uses`
    forces, and once by the parser when it finally walks over it.

    Keyed on TokSrcOff and not on the token INDEX because a splice earlier in
    the stream shifts every index after it, and the lookahead exists precisely
    because splices are happening. The offset is into the shared source pool, so
    it is stable and globally unique -- the same key IsDelphiGenMethImplHdr
    already matches its recorded headers on.
    bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
  GenericMethodSrcOff: array[0..MAX_GENERIC_METHODS-1] of Integer;
  { Was this row captured AHEAD of the parser (BufferTemplateMethodsAhead) rather
    than as the parser walked the body? An ahead copy is a SNAPSHOT of a token
    stream DelphiRewriteGenericUses has not finished rewriting -- that pass runs
    to a fixed point PER TEMPLATE, so a marker for a template declared later is
    injected into the main stream and never into the copy. Measured 2026-09-09 on
    generics.defaults.pas: the body at :3247 is captured at parse line 994, and
    `specialize` is injected before TGOrdinalStringComparer at :3250 when that
    template is declared at line 1002.
    bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
  GenericMethodAhead: array[0..MAX_GENERIC_METHODS-1] of Boolean;
  { Aliases EmitLateNestedSpecDecls has spliced into the stream but the parser
    has NOT reached yet. FindSpecialization cannot see them -- a specialization
    registers when its declaration is PARSED -- and the pending-body flush runs
    immediately after that splice, in the same call, so at splice time every
    late prerequisite is invisible by construction. Without this list the
    collapse arm leaves the group verbatim and `specialize` reaches the
    expression parser.
    bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
  LateSpecEmitted: array[0..MAX_SPECIALIZATIONS-1] of AnsiString;
  LateSpecEmittedCount: Integer;
  GenericMethodCount : Integer;
  { Has this specialization's template methods already been materialised? Set
    when they are streamed at the specialization site, read by
    BufferGenericMethod so the parser's own later pass over the template body
    does not stream a SECOND copy for the same specialization.

    The before/after split it repairs ("methods buffered before this
    specialization are deferred to the pending queue; ones buffered after are
    streamed by BufferGenericMethod, so each (method, specialization) pair is
    materialised exactly once") assumed the two orders are exclusive. Under a
    circular implementation-`uses` they are not: the specializing unit runs
    NESTED INSIDE the template unit's own implementation, so the methods are
    buffered ahead for it and then buffered again when the suspended parse
    resumes. Both halves fire for one pair.
    bug-p-a-specialized-method-body-splices-into-an-illegal-place-under-circular-uses }
  SpecMethodsDone    : array[0..MAX_SPECIALIZATIONS-1] of Boolean;
  { Class specializations seen in the current type section whose template
    methods must be materialised AFTER the section closes (streaming a method —
    a `procedure ...` — inside the section would terminate it). Stored as
    indices into Specializations[] (which already holds the names/types) to
    avoid large frozen-AnsiString arrays in the compiler's own BSS. Flushed by
    ParseTypeSection. }
  { Generic constraint checks whose ARGUMENT did not resolve when the
    specialization was parsed, re-asked once the type section closes. A name
    that is not in the class table mid-parse is ambiguous between "not a class"
    and "not declared yet" -- and DelphiRewriteGenericUses makes the second case
    the COMMON one, because it inserts the alias immediately after the TEMPLATE,
    ahead of everything declared below it. Judging there rejects ordinary code;
    judging at the section's end does not, because by then every type in the
    section exists. Name stored as an offset into TokChars, not an AnsiString,
    for the same BSS reason as PendingSpec* above. }
  PendConTi        : array[0..MAX_PENDING_CONSTRAINTS-1] of Integer;
  PendConK         : array[0..MAX_PENDING_CONSTRAINTS-1] of Integer;
  PendConOff       : array[0..MAX_PENDING_CONSTRAINTS-1] of Integer;
  PendConLen       : array[0..MAX_PENDING_CONSTRAINTS-1] of Integer;
  PendConLine      : array[0..MAX_PENDING_CONSTRAINTS-1] of Integer;
  PendConCount     : Integer;
  PendConCurLine   : Integer;   { >0 only while draining: the line a deferred constraint error belongs to, since the parser is nowhere near it }
  { The pointee names the PtrElemDepth hatch let through, re-asked once the whole
    program is parsed. `PNode = ^TNode;` above TNode is ordinary Pascal, so the
    hatch has to tolerate an unknown name -- but until 2026-09-06 it tolerated
    it FOREVER: nothing ever re-asked, so `PNever = ^TNeverDeclared` compiled
    clean and `SizeOf(p^)` answered 4, which is TypeStorageSize(tyUnknown) and
    not a size at all. fpc says `Forward type not resolved "TNeverDeclared"`.

    Drained PER COMPILATION UNIT -- at each `unit`'s closing `end.` and at the
    program's -- and not at the end of the type section where
    ResolvePendingPointerAliases and DrainPendingConstraints run. Not at the
    section end because the inline `var p: ^TRec` / `const P: ^TRec = nil`
    spellings are not in a type section at all (they are how tgeneric83 and
    tgeneric85 write it), and because a forward `^T` resolved by a LATER type
    section -- which fpc rejects and pxx accepts and runs correctly today --
    must keep working, since accepting what fpc rejects is not a defect.

    PER UNIT RATHER THAN ONCE AT THE END, AND THIS IS THE PART THAT WAS WRONG
    THE FIRST TIME (393fe0184, reverted d11b8a1a9). Draining once at the
    program's final `end.` asks the name question FROM THE PROGRAM SCOPE, and a
    type declared in a unit reached only TRANSITIVELY is not visible there --
    so `uses syncobjs` stopped compiling for the whole fleet over palsync's
    entirely ordinary `PMutex = ^TMutex;`, four lines above its record.
    Minimal repro: with `unit udeep` declaring the pair and `unit umid` doing
    nothing but `uses udeep`, a program that `uses udeep` compiles and a
    program that `uses umid` is refused, on identical declarations.
    THE FIRST VERSION'S REASONING WAS ABOUT *WHEN* AND THE THING THAT VARIES
    IS *WHERE*: choosing a drain point is choosing the scope the lookup runs
    in, and the order argument above -- which is correct -- answers only half
    of that. The mark/drain pair below is stack-disciplined so nested `uses`
    (ParseUnit recurses) each drain their own rows in their own scope.

    Names live in TokChars rather than as AnsiStrings for the same BSS reason as
    PendCon* above. The owner columns carry the class scope the name was written
    in, so the drain can ask FindNestedType the same question ParseTypeKind
    asked. bug-p-an-unspecialized-generic-name-used-as-a-type-is-accepted-and-sized-as-nothing }
  PendPtrNOff      : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;
  PendPtrNLen      : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;
  PendPtrLine      : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;
  PendPtrTok       : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;   { …and the token, so PasSrcOfTok can name the FILE: a parked diagnostic that carries a line and not a file points at a real line in the WRONG file, which is worse than pointing nowhere. Measured 2026-09-06: `pascal26:26` was palsync.pas:26 and was read against syncobjs.pas:26, which is inside a comment. }
  PendPtrClassCi   : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;   { ParsingClassBodyCi at the hatch, else -1 }
  PendPtrMethCi    : array[0..MAX_PENDING_PTRTARGETS-1] of Integer;   { MethImplOwnerCi at the hatch, else -1 }
  PendPtrCount     : Integer;
  PendingSpecTi    : array[0..MAX_PENDING_SPECS-1] of Integer;
  PendingSpecIdx   : array[0..MAX_PENDING_SPECS-1] of Integer;
  PendingSpecCount : Integer;
  SpecEnclCi       : array[0..MAX_SPECIALIZATIONS-1] of Integer;   { by specialization: the class body it was declared in, -1 = none }
  { GENERIC-ROUTINE specializations awaiting their body, the routine-side twin of
    PendingSpec* above -- and it exists for the same reason, one section further
    out. SpecializeInlineGenericFuncUses used to splice the concrete body at
    TokPos, which is the TEMPLATE's own declaration position, so the substituted
    type argument had to be declared BEFORE the template. That is a real
    constraint FPC does not have and it bites three ways: an imported template
    specialized on a type the PROGRAM declares (tgenfunc19.pp), a LOCAL template
    declared above the type it is specialized on, and a routine-local type
    argument, which is never in scope at top level at all (tgenfunc10.pp).
    Queued here and flushed where the declaration section ENDS instead.
    bug-p-an-imported-generic-routine-is-spliced-before-the-programs-own-type-section }
  PendFuncGfi      : array[0..MAX_PENDING_SPECS-1] of Integer;   { GenericFuncs[] index }
  PendFuncName     : array[0..MAX_PENDING_SPECS-1] of AnsiString;
  PendFuncNSub     : array[0..MAX_PENDING_SPECS-1] of Integer;
  PendFuncNValPar  : array[0..MAX_PENDING_SPECS-1] of Integer;
  PendFuncSubNm    : array[0..MAX_PENDING_SPECS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  PendFuncSubVal   : array[0..MAX_PENDING_SPECS*MAX_TEMPLATE_PARAMS-1] of AnsiString;
  PendFuncSubKd    : array[0..MAX_PENDING_SPECS*MAX_TEMPLATE_PARAMS-1] of TTokenKind;
  PendFuncCount    : Integer;
  GenericFuncCount   : Integer;
  PendingGFSpecs     : array[0..MAX_PENDING_GFSPECS-1] of TPendingGFSpec;
  PendingGFSpecCount : Integer;
  { The two Data[] relocation tables. Both GROW (AddMethodFix / AddDataPtrFix in
    emit.inc) rather than capping: their size is linear in the program's RTTI
    surface — measured at ~5 data-ptr entries per class plus ~2.25 per published
    member — so every fixed ceiling is a wall some real library walks into. The
    old MAX_METHFIX was bumped 1024 -> 8192 for Synapse's blcksock and the old
    MAX_DATAPTRFIX of 4096 still stopped fcl-json (which wants 4582) compiling
    at all. feature-dynamic-compiler-tables }
  MethodFixups       : array of TMethodFixup;
  MethodFixCount     : Integer;
  MethodFixCapacity  : Integer;
  MethodFixDropped   : Integer;   { fixups DropBodilessMethodFixups removed (emit.inc): a
                                    VMT/RTTI slot whose method has no body -- an interface
                                    or abstract declaration -- keeps its nil instead of
                                    being patched to `entry + (-1)'. }
  { Where each method block's PYSIG slot sits, and whose signature belongs in
    it. DEFERRED because EmitRTTI runs BEFORE EmitPySignatures (compiler.pas:
    "After EmitRTTI so it shares the same static-data region"), so ProcSigOff
    is still -1 while the block is being written. Applied at the end of
    EmitPySignatures, by which time every offset is settled. }
  MethSigFixPos      : array of Integer;
  MethSigFixProc     : array of Integer;
  MethSigFixCount    : Integer;
  MethSigFixCap      : Integer;
  DataPtrFix         : array of TDataPtrFix;
  DataPtrFixCount    : Integer;
  DataPtrFixCapacity : Integer;
  { RTTI emission state }
  UClsRTTIOff        : array[0..MAX_UCLASS-1] of Integer; { Data[] off of class RTTI hdr, -1 if none }
  UClsLayoutOff      : array[0..MAX_UCLASS-1] of Integer; { Data[] off of a CLASS's managed-field layout descriptor (record-desc format + member kind 4 = COM interface), -1 if none; backlinked at [VMT-16] for PXXClassFinalize }
  { Filled by RecCollectCopyHoles: the absolute byte offsets, within one record
    being assigned, of the fields whose type declares `class operator Copy`, in
    declaration order, plus each one's record id. Globals rather than a
    parameter because the walk is recursive and the subset has no local dynamic
    arrays; a single assignment is lowered at a time and the collector rewrites
    the arrays from index 0 on every call. }
  RecCopyHoleOff     : array[0..REC_COPY_HOLE_MAX-1] of Integer;
  RecCopyHoleSize    : array[0..REC_COPY_HOLE_MAX-1] of Integer;
  RecCopyHoleRec     : array[0..REC_COPY_HOLE_MAX-1] of Integer;
  RecCopyHoleCount   : Integer;
  RTTIRegistryOff    : Integer;  { Data[] off of registry (count slot then name/rtti ptr pairs), -1 if none }
  RTTIRegRequested   : Boolean;  { a `__rttireg()` node was parsed, i.e. this
                                   program contains a READER for the registry.
                                   Set at the two AN_RTTI_REG creation sites and
                                   read by EmitRTTI, which runs after the whole
                                   parse and before any IR lowering -- so the
                                   flag cannot be set at the LOWERING site, which
                                   is where it would otherwise belong. Being a
                                   parse-time fact it is conservative: a
                                   `__rttireg()` in code that is never lowered
                                   still emits the registry. That fails SAFE. }
  RTTIRegistryCount  : Integer;
  DumpRTTI           : Boolean;
  AnonDynArrayOff    : array[0..8191] of Integer;
  AnonDynArrayDepth  : array[0..8191] of Integer;
  AnonDynArrayBaseTk : array[0..8191] of Integer;
  AnonDynArrayBaseRec: array[0..8191] of Integer;
  AnonDynArrayElSize : array[0..8191] of Integer;
  AnonDynArrayCount  : Integer;
  { Embedded resources (R directive: name + file); pending pairs filled by the
    lexer, blobs + table emitted post-parse by EmitResources. }
  ResPendName        : array[0..MAX_RESOURCES-1] of AnsiString;
  ResPendFile        : array[0..MAX_RESOURCES-1] of AnsiString;
  ResPendCount       : Integer;
  ResourceTableOff   : Integer;  { Data[] off of resource table (count slot then name/data/len triples), -1 if none }
  ResourceCount      : Integer;
  { Operator overload table — parallel arrays, one entry per registered overload }
  OvrlOpKind   : array[0..MAX_OP_OVERLOADS-1] of Integer;  { TTokenKind ordinal }
  OvrlTypeKind : array[0..MAX_OP_OVERLOADS-1] of Integer;  { TTypeKind ordinal }
  OvrlRecId    : array[0..MAX_OP_OVERLOADS-1] of Integer;
  { THE SECOND KEY — the RIGHT operand's kind and record id, for a binary
    operator (tyUnknown/REC_NONE for the unary and conversion ones). Taken from
    the DECLARATION's type name, exactly like the left key.

    It is stored rather than read back from the operator proc's second
    PARAMETER because that parameter's symbol is already gone: the params are
    rolled back when the operator body finishes, so `Params[1].SymIdx` is past
    SymCount before the registration even runs (measured: SymIdx 93, SymCount
    92). The lookup that tried to read it therefore never matched a record
    right-operand at all, and every mixed-type program was resolved by the
    first-registered fallback.
    feature-a-operator-table-keyed-on-both-operands }
  OvrlRightTk  : array[0..MAX_OP_OVERLOADS-1] of Integer;  { TTypeKind ordinal }
  OvrlRightRec : array[0..MAX_OP_OVERLOADS-1] of Integer;
  { the named ARRAY type of each operand, its ArrType row; -1 = no array }
  OvrlLeftArrAi  : array[0..MAX_OP_OVERLOADS-1] of Integer;
  OvrlRightArrAi : array[0..MAX_OP_OVERLOADS-1] of Integer;
  OvrlProcIdx  : array[0..MAX_OP_OVERLOADS-1] of Integer;
  OvrlCount    : Integer;
  { FPC named-result operator form: `operator + (a, b: T) z: T;` — while the
    operator body parses, z is an alias of Result (FindSym rewrites the name).
    '' = no alias active. }
  OpResultAlias : AnsiString;
  { Scratch output of ScanGenericFuncSig }
  GFSig_NParams : Integer;
  GFSig_RetType : TTypeKind;
  GFSig_PNames  : array[0..7] of AnsiString;
  GFSig_PTypes  : array[0..7] of TTypeKind;

  DebugTrace : Boolean;
  DumpIR : Boolean;
  DumpProcMap : Boolean;  { --proc-map: print 'PROC hexvaddr name' per routine to stderr (profiler symbolication) }
  EmitMapFile : Boolean;  { emit <out>.map (addr->proc symbol table). ON by default — it is the ONLY symbolication for the stripped binaries, so a crash address stays lookup-able. --no-map suppresses it (clean output dirs / release), --map forces it. }
  OptLevel : Integer;     { -O0..-O3: optimization level. 0 (default) = the historic 1:1 emission — the self-host byte-identity gate runs at -O0 and is NEVER affected by opt passes; each pass gates on OptLevel >= its tier. }
  WarnedMissedFold : Boolean;  { one-shot latch for IROptWarnMissedFold: a foldable const-const / identity IR_BINOP reached codegen (const-fold was measured 0-fire and not shipped; this tripwire flags a future pass that starts producing them). }
  WarnedMissedFoldBranch : Boolean;  { the SECOND latch, one per detector. One latch served all three, and the const-const BINOP detector fires on nearly every -O2 compile (inline produces foldable BINOPs), so it set the shared latch first and the const-condition BRANCH detector -- quiet, and the guard for a load-time bug -- was never reached. Measured 2026-08-30: --warn-missed-fold on a program whose `if True` kept its dead arm reported the BINOP and said nothing about the branch. A noisy detector must not be able to silence a quiet one. bug-a-a-constant-if-condition-keeps-its-dead-arm-and-the-binary-will-not-start }
  WarnMissedFold : Boolean;  { opt-in (--warn-missed-fold) gate for the tripwire. OFF by default: with -O2 the default, inline (-O2) legitimately produces foldable BINOPs on nearly every compile, so the tripwire would spam. Kept as a dev/measurement tool to re-check whether const-fold/identities are now worth reviving (feature-revive-const-fold-identity-pass). }
  RetStoreWatch : Integer;  { x86-64 C -O2: the Result symbol whose store, the statement right before a `return`'s IR_TERMINATE, IR_STORE_SYM should bracket with RetStoreStart/End. -1 = none. }
  RetStoreConstFits : Boolean;  { the watched store's value is an IR_CONST_INT inside the slot type's range: MovRaxImm left rax exactly what the reload would give, so no re-extend either. }
  { a C function returning void: its Result slot is never written, so the
    epilogue does not load it (EmitProcEpilog). By proc index; set by
    ParseCSubroutine. }
  CProcVoidRet: array of Boolean;
  RetStoreStart, RetStoreEnd : Integer;  { CodeLen before/after that store instruction. EmitProcEpilog, finding CodeLen = RetStoreEnd (nothing emitted since: no cleanup, no label), cuts the store back off and re-extends rax instead of reloading the slot. -1 = none. }
  FloatCmpFlagsNode : Integer;  { x86-64 float compare-into-branch: the IR_BINOP node whose float compare IR_JUMP_IF_FALSE asked to leave in the FLAGS (ucomisd, no setcc). Node identity, so a nested compare inside the operands is unaffected. -1 = none. }
  FloatCmpFlagsSwapped : Boolean;  { set by IR_BINOP when it honoured FloatCmpFlagsNode: True = it emitted `ucomisd xmm0, xmm1` (right vs left, for < and <=), False = `ucomisd xmm1, xmm0`. }
  FloatCmpFlagsDone : Boolean;  { IR_BINOP honoured FloatCmpFlagsNode (flags are live, rax is NOT the result). }
  X64ArgIntactAt : Integer;   { x86-64 SysV: the code position right after a C body's parameter spills, while the argument registers still hold what they spilled; a residency init emitted exactly there copies the register instead of reloading the slot. Callers that emit only rax/frame/r12-r15 code move it forward. -1 = not intact. }
  X64ArgIntactCount : Integer;
  X64ArgIntactSym, X64ArgIntactReg : array[0..5] of Integer;   { an 8-byte integer param and its argument register (encoder number) }
  X64EpiTailPos, X64EpiTailLen, X64EpiTailProc : Integer;  { x86-64 -O1+: where this body's first epilogue TAIL starts (the r14/r15, xmm, r12/r13 restores, the stack-protector check, leave; ret), its length, and the body (CurProc) it belongs to. Every later return of the same body jumps there instead of repeating it. EmitProcPrologue resets Pos to -1, so a body emitted in the middle of another switches sharing off rather than ever jumping across functions. -1 = none. }
  I386StoreCandEnd, I386StoreCandOff : Integer;  { i386: CodeLen after the last `mov [ebp+off], eax` EmitFrameDisp386 wrote, and its off }
  C386M16 : Boolean;   { -m16: the i386 code re-encoded as gas .code16gcc (I386M16Encode) }
  I386StoreW, I386StoreCandW : Integer;         { the store's width: 4 = `mov [ebp+off], eax`, 1 = `mov [ebp+off], al` }
  I386StoreEnd, I386StoreOff : Integer;          { ...committed: it ended an IR_STORE_SYM statement; a `mov eax, [ebp+off]` right behind it is dropped. -1 = none }
  I386ConstEaxEnd : Integer;  { i386: CodeLen after the `mov eax, imm32` of an IR_CONST_INT, -1 = none; an argument push right behind it becomes `push imm` }
  I386FoldHits : Integer;     { i386: how many store-then-reload loads EmitFrameDisp386 has dropped }
  { i386 C bodies under --dce: where each prologue's `sub esp, imm32` and
    callee-saved store group, and each epilogue's reload group, were emitted
    (I386CsRecord). DceRun's I386ShrinkBody drops what the body never needs.
    Kind 0 = sub esp, 1 = the three stores, 2 = the three reloads. }
  I386CsRecPos, I386CsRecProc, I386CsRecKind : array of Integer;
  I386CsRecCount : Integer;
  { i386 C, --dce, -O1+: frame slots of scalar locals whose address the IR
    never takes (I386RlNote), per proc. DCE's body shrinker moves the ones the
    finished bytes allow into a free callee-saved register (I386RlPromote). }
  I386RlProc, I386RlOff, I386RlSize : array of Integer;
  I386RlCount : Integer;
  { -m16: new code positions of a disp16 the re-encoder made of an absolute
    disp32 (I386M16Encode); the object writer patches two bytes there and
    names R_386_16 }
  M16Abs16: array of Boolean;
  I386CsKeep : array of Boolean;   { per proc: leave its body as emitted (an asm clobber of ebx/esi/edi, a label address) }
  I386StmtNode : Integer;     { i386: the IR statement IREmitMachineCode386 is emitting (its value is unused) }
  I386EpiEaxOff : Integer;    { i386: the shared epilogue's result load was dropped, so its entry expects eax = [ebp+this]; MaxInt = no }
  I386EpiProc, I386EpiAt : Integer;  { i386 C -O1+: where the current IREmitMachineCode386's first return epilogue starts, and for which proc; a later return jumps there. -1 = none. }
  X64BodyEndDeadAt : Integer;  { x86-64 and i386: CodeLen at the end of the last IREmitMachineCode when its last emitted code was a return's epilogue (IR_TERMINATE) or an IR_JUMP and no IR label sits at that end, so nothing reaches what follows. -1 = reachable / unknown. The C body's fall-through epilogue is skipped when CodeLen still equals it. }
  ScratchDepth : Integer;  { -O3 W1 operand scheduler (x86-64): how many r8/r9 scratch registers currently hold a live BINOP left value across a right-subtree emission. 0 = r8 free, 1 = r8 live (use r9), 2 = both live (fall back to push/pop). Balanced Inc/Dec around each scratch-path right-operand emission; always 0 between statements. }
  CsScratchOn : Boolean;   { -O3 W1 callee-saved scratch (x86-64): this body saved caller r12/r13 to frame slots at entry, so BINOP left values may be parked there across right subtrees that CONTAIN CALLS (r8-r11 die at calls; r12/r13 survive — every pxx body, runtime blob, CoSwitch and the setjmp buf preserves them). Assigned per main body by CalleeScratchAssign (same guards as regcall residency: skip generators, bodies with inline asm, suppressed initializer emissions); EmitProcEpilog restores from the slots on every return path. }
  CsDepth : Integer;       { how many of r12/r13 currently hold a live left value (0 = r12 free, 1 = r12 live -> use r13, 2 = fall back to push/pop). }
  CsSaveOff12 : Integer;   { rbp offset of the caller-r12 save slot }
  CsSaveOff13 : Integer;   { rbp offset of the caller-r13 save slot }
  X386PicSlot : Integer;        { i386 --emit-obj: ebp offset of the frame slot holding THIS body's anchor VALUE, or 0 when there is none. The anchor is kept in memory rather than pinned in a register on purpose: a reference then loads it into a register that is provably free AT THAT SITE -- its own destination for a load, a push/pop-wrapped scratch for a store -- so no sequence has to preserve anything across it and no liveness audit is needed for correctness. Pinning it in esi is the faster form and is a separate, later question. }
  X386PicParked : Boolean;      { i386 --emit-obj: the anchor of the body about to be emitted is already in X386PicSlot, put there by its exception cleanup frame }
  X386PicAnchor : Integer;      { i386 --emit-obj: the .text offset of the `pop esi` that ends THIS body's PC-relative anchor, or -1 when the body has none. Every data reference in the body is then `esi + (sym - X386PicAnchor)`, recorded as R_386_PC32 with addend `fixupOffset - X386PicAnchor` -- both terms known at emit time, and MEASURED against the assembler rather than derived (see the ticket: as(1) stored 3 for a fixup at 8 with the anchor at 5). i386 has no [eip+disp32] addressing mode, which is why the anchor is an instruction rather than a mode; it does NOT need a GOT, because our .data/.bss symbols are section-local and cannot be preempted. bug-a-an-i386-object-from-the-c-frontend-carries-text-relocations }
  X386AddrImmPic : Boolean;     { i386 --emit-obj: the NEXT EmitDataRef/EmitGlobRef fixup is the imm32 of an `add dword [esp], imm32` that EmitI386PicAddrPush has just opened, so record it PC-relative WITHOUT sniffing the bytes. Set by the helper and cleared by whichever emitter consumes it. The address-as-IMMEDIATE shapes cannot be recognised the way the load/store families are: `c7 00` is two bytes that a `mov [eax+disp32], imm32` whose displacement happens to end $00 $C7 also ends in, which a ~13MB .data makes reachable rather than theoretical. So the intent travels from the call site instead of being inferred at the end of the buffer. bug-a-an-i386-object-carries-text-relocations-as-soon-as-it-uses-sysutils }
  { i386 --emit-obj: an IMPORTED variable (glibc's stderr, optind) is reached
    through a private pointer slot in .data, filled by an R_386_32 data
    relocation, because ld refuses R_386_PC32 against imported data in a PIE.
    X386ImpPending is 1 + the slot's .data offset for the reference being
    emitted, or 0 for none; EmitPicAnchorInto loads it and sets X386ImpUsed, and
    EmitGlobRef then records no relocation for the instruction itself.
    bug-a-i386-object-reads-an-imported-variable-pc-relatively-so-a-pie-refuses-it }
  X386ImpPending : Integer;
  X386ImpUsed : Boolean;
  X386ImpSlotOf : array of Integer;      { per Syms index: its slot, or 0 = none yet }
  X386ImpSlotPos : array of Integer;     { every slot's .data offset, for the writer }
  X386ImpSlotCount : Integer;
  CTlsWarnedReason : array[0..TLSREFUSE_MAX] of Boolean;  { C frontend: whether the `__thread`/`_Thread_local` warning has already fired for EACH refusal reason this compilation. Once per REASON, not once per declaration and not once per compilation: repeating one fact per site buries the other diagnostics (the original contract, kept), but the one-shot Boolean this replaced suppressed a SECOND, DIFFERENT reason entirely -- measured 2026-09-19, a TU with a `__thread` array and a `__thread` struct reported the array and hid the struct, and each hidden declaration is its own latent data race. TLSREFUSE_AREAFULL never reaches here: C Errors on that one. DO NOT MERGE FLAGS THAT LOOK REDUNDANT. The pair that will look mergeable is ARCH and NOINSTALL -- both are TU-LEVEL, both known before a token is read, both fire on every declaration in the unit -- and they are two different facts a programmer acts on differently: one says build for another target, the other says stop passing --emit-obj/--shared. Sharing a slot means a TU that is BOTH (a cross-target --shared build) reports one and SUPPRESSES THE OTHER ENTIRELY, which is the exact defect this array replaced a one-shot Boolean to fix, one size down. The rule the count enforces is one flag per FACT A PROGRAMMER MUST ACT ON DIFFERENTLY, never one per code path -- and by that rule a reason that ERRORS needs no flag at all, which is why there are six and not seven. bug-c-a-thread-declaration-that-does-not-fit-the-tls-area-becomes-a-shared-global-with-only-a-warning }
  X386InstrStart : Integer;     { i386 --emit-obj: the .text offset at which the instruction now being emitted BEGAN, or -1 when no call site has said. The counterpart of X386AddrImmPic for the load/store families: I386PrefixBefore cannot tell a legacy prefix from the last byte of the previous instruction, so a call site that KNOWS its opcode is the first byte of its instruction says so here instead. THE FAILURE DIRECTION IS THE WHOLE DESIGN. A site that never sets it leaves a value from an EARLIER instruction, which is strictly less than the position being asked about (code offsets only grow), so the guard falls through to the byte test and REFUSES exactly as it does today. That is why this can be adopted one site at a time and why a missed site costs position-independence rather than correctness -- the opposite of announcing prefixes, where a missed announcement turns a conservative refusal into a silent wrong-width memory access. Cleared wherever CodeLen rewinds, because after a rewind a stale offset could coincide with a genuine one. bug-a-the-i386-pic-prefix-guard-reads-a-displacement-byte-as-a-prefix }
  X386AllocaBaseOff : Integer;  { i386: ebp offset of THIS body's alloca base, plus THREE scratch words at +4/+8/+12. 0 = this body contains no IR_ALLOCA. i386 is the ONE backend that also needs the saved-esp DELTA (see the park in the cdecl call arm): its `and esp,-16` makes the amount subtracted unknowable at compile time, so the restore cannot be a relative add. The scratch words exist because i386 has NO RED ZONE -- x86-64 spills its copy registers to [rsp-8..-24], which here would be memory the next signal frame may overwrite. }
  Arm32AllocaBaseOff : Integer;  { arm32: the same alloca base as X64AllocaBaseOff, fp(r11)-relative. 0 = this body contains no IR_ALLOCA. arm32 needs no saved-sp delta -- its AAPCS32 outgoing block is all relative (sub sp,#blk / add sp,#blk-16, no parked pointer), so nothing holds an absolute sp for an alloca to invalidate. }
  RV32AllocaBaseOff : Integer;  { riscv32: the same alloca base as X64AllocaBaseOff, s0-relative (locals are at NEGATIVE offsets from s0 here, as on aarch64). 0 = this body contains no IR_ALLOCA. riscv32 needs no saved-sp delta -- its call sequence never aligns sp and never parks an absolute sp, so every restore is already a relative addi. }
  A64AllocaBaseOff : Integer;  { aarch64: the same alloca base as X64AllocaBaseOff, x29-relative. 0 = this body contains no IR_ALLOCA. aarch64 needs no saved-sp delta -- its call sequence reads its argument temps at fixed offsets from sp and drops them with a RELATIVE `add sp, sp, #imm`, so it never parks an absolute sp for relocation to invalidate. }
  X64RspCheck : Boolean;     { PXXDBG=x.rspcheck: test spl,15 / ud2 before every call that skipped its realignment }
  CBodyCompiling : Boolean;  { ParseCSubroutine is inside CompileAST for a C function body }
  X64AllocaBaseOff : Integer;  { x86-64: rbp offset of THIS body's alloca base -- the address its expression stack starts at, i.e. rsp whenever nothing is pushed. Written once at body entry and lowered by each IR_ALLOCA, which relocates the live expression stack down and carves its hole just under the base. 0 = this body contains no IR_ALLOCA, and then every emitter arm that reads it emits exactly the code it emitted before the slot existed. See the block comment above EmitSaveCallerRspX64 in ir_codegen.inc. }
  FrResidentCount : Integer;                 { -O3 float loop residency: 0..FR_RESIDENT_MAX tyDouble locals/params resident in xmm8..xmm13 for the whole body. xmm8-15 are CALLEE-SAVED in the pxx internal ABI (optimization-architecture.md §5b), save-iff-used: each assigned register's caller value is saved to a frame slot in the prologue (UnifiedResidencyAssign) and restored in every EmitProcEpilog path, so residents survive internal pxx calls. External/indirect calls (SysV clobbers all XMM) are covered by FloatPoolSave/FloatPoolRestore, which round-trip the whole xmm8..13 pool through a SEPARATE reserved area (FxSaveBase) and never touch a variable's own frame slot -- so they are NOT slot readers. FloatResidencyRefreshAll, which DOES reload each resident from its own frame slot, has exactly ONE caller: the IR_EXC_ENTER landing pad. (This sentence previously said extern/indirect calls refreshed from the frame slots via FloatResidencyRefreshAll. That was wrong when it was written, not made wrong by a later change: the function has only ever had the one caller. It mattered because the reader set of this slot is precisely the gate on any pass that stops keeping it current, and a durable written-down answer to the question a reader would otherwise have gone and checked is worse than no answer -- measured 2026-08-29.) Frame slot stays authoritative (stores dual-write); register slot i lives in xmm(8+i). }
  FrResidentSym   : array[0..FR_RESIDENT_MAX - 1] of Integer;  { Syms[] index of each xmm-resident sym (slot i -> xmm(8+i)) }
  FrResidentSaveOff : array[0..FR_RESIDENT_MAX - 1] of Integer; { rbp offset of the caller-xmm(8+i) save slot (save-iff-used) }
  { -O3 regcall phase 3 slice 2: per-body cache of "is this sym's address ever
    taken in the current body's IR" verdicts (IR_LEA/IR_SLOTADDR scan). An
    addr-clean local/param cannot be written by any call a sibling argument
    makes, so its load may be DEFERRED past complex arguments. Reset per
    CompileAST body; full cache -> treat as taken (safe). }
  PaScanSym   : array[0..63] of Integer;
  PaScanTaken : array[0..63] of Boolean;
  PaScanCount : Integer;
  FxSaveOn   : Boolean;  { -O3 x86-64 (pxx internal ABI §5b): this body reserved a 6-slot frame area for the xmm8..13 pool at ABI boundaries. The callee-saved discipline is invisible to SysV externs, indirect targets, coroutine switches and longjmp unwinds (skipped epilogues), so the pool is saved to these slots before each such boundary (extern call, IR_CALL_IND, IR_COSWITCH, try-entry) and restored right after (or on the IR_EXC_ENTER landing pad) — preserving residents that belong to ANY frame up-stack, not just this body's. Set per body by FloatPoolBoundaryAssign; False for -O0/-O2 / non-x86-64 / inline-asm bodies, so those stay byte-identical. }
  FxSaveBase : Integer;  { rbp offset of slot 0 (xmm8); slot k = FxSaveBase + 8*k }
  FunctionSections : Boolean;
  { --rename-globals=PREFIX (--emit-obj): every GLOBAL or WEAK symbol of the
    finished object, defined or undefined, whose name does not start with one
    of --rename-globals-keep's comma-separated prefixes, is renamed
    PREFIX+name. NetBSD's rump build does this to every kernel object with
    nm and objcopy --redefine-syms (rumpns_, keeping rump/RUMP/__); pxx doing
    it lets a rump kernel be built where there are no binutils (Nodisx).
    ObjRenameGlobals in elfwriter.inc. }
  RenameGlobalsPrefix : AnsiString;
  RenameGlobalsKeep : AnsiString;
  { --redefine-sym=OLD=NEW and --redefine-syms=FILE: objcopy's exact-name
    rename, done on the finished object (ObjRenameGlobals). Every named
    symbol called OLD, defined or undefined, any binding, becomes NEW. Kept
    as one string, '|OLD=NEW|OLD2=NEW2|', searched with Pos: the lists in use
    are short (Rainyday's GPU drivers: 22 names). A mapped name is not also
    given the --rename-globals prefix. feature-a-redefine-syms-without-objcopy }
  RedefineSyms : AnsiString;
  { --shared-runtime (--emit-obj): the object carries ONLY its translation
    unit. crtl's implementations are not pulled in by its headers; they come
    from the runtime object, built once per target, which --link adds.
    Owner decision 2026-11-14: self-contained objects stay the DEFAULT; this
    is the opt-in for project builds (busybox, toybox, dropbear), where every
    unit used to recompile the whole runtime (toybox false.c: 5.3 s, ~90% of
    it crtl). decide-a-is-a-pxx-object-a-self-contained-runtime-or-a-translation-unit }
  SharedRuntime : Boolean;
  { `--freestanding` (Gibux): code that runs with no C runtime and no OS
    under it -- a kernel. --emit-obj: --function-sections and --no-signals
    implied, no .fini_array, and a translation unit that needs run-time
    initialisation is refused, because nothing will run a .init_array.
    --link: no _start and no runtime entry (see LinkMode). }
  FreestandingMode : Boolean;
  PrivateRuntime : Boolean;   { --private-runtime: ObjRuntimeIsPrivate off ESP too }
  { C FILE-SCOPE INITIALISERS AS DATA (CStaticDataMode; on under --freestanding,
    and forced by --c-static-data). A C global with an initialiser is placed
    in .data when it is ALLOCATED (CPlaceGlobalInData), before any code can
    capture its offset, and each initialiser store is then BAKED into Data[]
    (CTryBakeGlobalInit) instead of being compiled into the init thunk:
    literals as bytes, addresses as CDataReloc entries. A store that cannot
    be baked is still compiled -- .data is writable -- except under
    --freestanding, where nothing would run it and it is refused by name.
    x86-64 executables and objects only. Gibux. }
  CStaticDataMode : Boolean;
  ObjXOn    : Boolean;            { the object being written has .symtab_shndx: ObjShndx16 }
  ObjXSec   : array of Integer;   { ..its words, one per symbol written }
  ObjXCount : Integer;
  CPCrtlPullMode  : Boolean;   { CPullCrtlForPrototypes is preprocessing its synthetic <h> includes (cpreproc CPSearchInclude) }
  NoCStaticData   : Boolean;   { --no-c-static-data: keep the init-thunk stores }
  CStatSymFlag    : array of Boolean;   { by Syms index: placed by CPlaceGlobalInData }
  { One 8-byte slot in Data[] holding an address the writer supplies:
    CDR_DATA = Data[] offset Target, CDR_PROC = Procs[Target]'s entry,
    CDR_SYM = global Syms[Target] (in .data, .bss or another object). The
    value is that address plus Addend. Executables patch it; objects emit an
    R_X86_64_64 against a section or symbol. }
  CDRPos      : array of Integer;
  CDRKind     : array of Integer;
  CDRTarget   : array of Integer;
  CDRAddend   : array of Int64;
  { The slot is 4 bytes holding target - slot address (`.long fn - .` in a
    file-scope asm, Linux's PREL32 initcalls): R_X86_64_PC32 in an object.
    Only CFsaEmitData makes one, and only for an x86-64 object. }
  CDRPc32     : array of Boolean;
  { By Procs index: a refusal that only matters if the body is kept. An
    always_inline helper's `"i"(param)` is a constant only once gcc inlines
    it, and pxx does not inline, so such a body cannot be compiled -- but
    every kernel file includes asm.h's rip_rel_ptr and most never call it.
    Raised after DCE for a body that survives (or always, without DCE). }
  CProcDeferredErr : array of AnsiString;
  { Parsing an arm of a constant switch that no case reaches (ParseCSwitchAST):
    its statements are dropped, and its asm is not encoded. }
  CParseDeadArm : Boolean;
  { An inline asm's `.long Nb - .` in another section (CAsmEncodeSectioned)
    naming a label in the asm's own code: the AsmBytes offset of the label
    and the Data[] offset of the slot. AsmBlitBuffered records the PC32 once
    the code offset is known, against the routine being emitted
    (CurBodyProc). }
  AsmSecPendAbs, AsmSecPendData : array of Integer;
  CStmtDead : Boolean;   { the statement being parsed follows a `return` in its block: CStmtNoFallThrough }
  AsmSecPendAdj : array of Int64;   { added to the PC32 (-4 for a jmp's rel32) }
  AsmSecPendCount : Integer;
  { The globals CAsmEncodeSectioned made, their Data[] span and the routine
    whose asm wrote them. An entry names its own routine (`.long 771b - .`),
    which must not keep the routine alive: gcc emits no entry for a function
    it never emits. After DCE a dead owner's globals leave their section and
    lose their relocations (AsmSecDropDead). }
  AsmSecGlobSym, AsmSecGlobPos, AsmSecGlobLen, AsmSecGlobOwner : array of Integer;
  AsmSecGlobCount : Integer;
  CurBodyProc : Integer;
  CDRCount    : Integer;
  { __attribute__((aligned(N))) on a C global: AllocVar/AllocArray align the
    slot to at least AllocMinAlign while it is non-zero, and ReqBssAlign /
    ReqDataAlign carry the largest such request to the writers, which raise
    the section's alignment (objects) or bssBase (executables) to match. }
  AllocMinAlign : Integer;
  CFramePeak : Integer;    { C: the deepest FrameSize any block reached; a closed block's slots are reused (ParseCBlockAST) }
  CFrameAlign : Integer;   { the C function being compiled has its rbp aligned to this (CEmitFrameAlignStub); 0 = the ABI's 16 }
  ReqBssAlign   : Integer;
  ReqDataAlign  : Integer;
  { `--function-sections`: under --emit-obj, turn every internal call into a
    RELOCATION against the callee's own FUNC symbol instead of a displacement
    baked at emit time by ApplyCallFixups.

    Measured before starting (feature-a-every-emit-obj-object-links-its-own-full-
    copy-of-crtl-so-n-objects-cost-n-runtimes): an object's .rela.text already
    holds 1699 entries for a one-function C file, and EVERY ONE targets data
    (.bss/.data/errno/optind/opterr). ZERO target a FUNC. That is the whole
    reason N objects cost N runtimes -- the linker cannot drop or dedup code it
    cannot re-aim, because user code jumps at a displacement computed for its
    OWN copy of the runtime.

    This flag is the PREREQUISITE step, not the payoff: with one .text section
    it changes nothing a linker can observe, which is exactly how it is
    verified -- the linked binary must come out BYTE-IDENTICAL with the flag on
    and off. The payoff needs per-function sections plus --gc-sections, which
    is a restructuring of writeELFRelX64General's fixed 9-section layout and is
    deliberately NOT in this flag yet. }
  SourceOneToOne : Boolean;
  { `-OO`: emit what the SOURCE says, for the whole pipeline. A NAMED FLAG and
    never a level below zero -- decide-the-o-level-charter rules that trade-offs
    are not levels, because an author must choose WHICH trade and not HOW MUCH.

    It exists because -O0 stopped being the byte-identity reference: -O0 now
    prunes the dead arm of a constant `if`/`while` and folds a constant
    short-circuit operand, both of which gcc/clang/tcc also do with no optimiser
    asked for, so they are LOWERING and belong at every level
    (feature-a-fold-the-consensus-dead-branch-core-at-every-level). The 1:1
    reference had to move somewhere rather than disappear -- separating a
    LOWERING bug from an OPTIMIZER bug is the whole reason -O0's charter said
    1:1 -- and this is where it moved.

    -OO is a DIAGNOSTIC mode, not a shipping one: it deliberately emits calls
    the program can never reach, so a program whose dead arm names an undefined
    symbol links under -O0 and fails to start under -OO. That is the intended
    behaviour and is what makes it a reference. }
  OptLevelExplicit : Boolean;  { true once an explicit -O flag was seen. -g (DWARF Tier-1) defaults to -O0 for debuggable 1:1 codegen (inline/opt would relocate or elide lines/functions, breaking breakpoints) UNLESS the user explicitly picked an -O level. }
  { --measure-regcall: phase-0 opportunity probe for feature-callconv-register-args.
    Per compiled body, tally params and how many are register-residency-eligible
    (scalar int/ptr, not by-ref/array/float/aggregate, address never taken in the
    body's IR). Summary printed at end of compile; no codegen change. }
  MeasureRegcall : Boolean;
  RegcallProcsWithParams : Integer;  { bodies that have >=1 param }
  RegcallTotalParams     : Integer;  { total declared params across all bodies }
  RegcallEligibleParams  : Integer;  { params that pass the residency eligibility test }
  RegcallAddrTaken       : Integer;  { scalar-typed params rejected only because their address is taken in-body }
  RegcallCapped2         : Integer;  { sum over bodies of min(eligible-in-body, 2) — phase-1 (r14/r15) capture }
  RegcallCapped5         : Integer;  { sum over bodies of min(eligible-in-body, 5) — phase-2 (rbx/r12/r13 too) capture }
  RegcallEligibleUses    : Integer;  { IR_LOAD_SYM+IR_STORE_SYM refs to eligible params — reload/spill traffic removable }
  { Phase-1 register calling convention (feature-callconv-register-args), -O2,
    x86-64 only. Up to 2 eligible scalar-by-value params of the current proc are
    kept resident in callee-saved r14/r15 for the whole body: reads become
    `mov rax/rcx, r14/r15` instead of a frame reload. The frame slot is still the
    authoritative copy (the early prologue spill writes it, and every store
    dual-writes it), so any non-EmitLoadVar reader — and the excluded addr-taken
    cases — stay correct; residency is a read cache. r14/r15 are callee-saved, so
    the caller's values are saved to a reserved frame slot at body entry and
    restored in the epilogue. These globals hold the CURRENT proc's residency
    (procs compile sequentially; nested procs flush after the enclosing one). }
  { The three parallel residency tables are sized by the LARGEST pool any backend
    assigns from, not by x86-64's. They were array[0..3] -- x86-64's r12..r15 --
    while UnifiedResidencyAssignA64 hands out x19..x24, SIX registers, indexing
    the same arrays: slots 4 and 5 were written past the end of all three, and
    since they sit adjacent in BSS each overflow landed in the next table. That is
    why `--target=aarch64 -O3` segfaulted the compiler on ANY program with four or
    more loop-hot scalars in one body -- an empty program included, because
    builtinheap's own routines qualify while it is being parsed
    (bug-a-aarch64-o3-segfaults-the-compiler-on-an-empty-program). The FPC-seeded
    build survived the same overflow on the same source: the fault was a BSS
    layout accident, not a logic difference, which is exactly how an out-of-bounds
    write hides. Both assign loops now also test the bound explicitly. }
  RcResidentCount   : Integer;               { 0..RC_RESIDENT_SLOTS syms resident in the current body (x86-64: slots 0-1 r14/r15 params at -O2, 2-3 r12/r13 loop-hot locals at -O3; aarch64: x19..x24) }
  RcResidentSym     : array[0..RC_RESIDENT_SLOTS - 1] of Integer; { Syms[] index of each resident sym }
  RcResidentReg     : array[0..RC_RESIDENT_SLOTS - 1] of Integer; { x86-64 12..15; aarch64 19..24 }
  RcResidentSaveOff : array[0..RC_RESIDENT_SLOTS - 1] of Integer; { rbp offset of the caller-reg save slot }
  { Set while CompilePendingLocalInits emits routine-local typed-const initializer
    assignments (each via its own CompileAST call, BEFORE the main body). Residency
    assignment must NOT run for those: it would re-emit the r14/r15 save+load once
    per initializer, each to a fresh slot, so the single epilogue restore reads the
    LAST slot (which by then holds the PARAM value, not the caller's r14/r15) and
    clobbers the caller. Residency is established exactly once, at the main body,
    where r14/r15 still hold the caller's pristine values. See
    bug-a-o2-miscompiles-disassembler. }
  RcSuppressAssign  : Boolean;
  RcProcHasExc      : Boolean;  { this body contains an IR_EXC_ENTER. The exception landing pad re-syncs every resident FROM its frame slot (RegcallRefreshResident), so it is the one reader of a resident's slot that is NOT residency-aware -- which makes it the gate on any pass that stops keeping that slot current. Measured, not assumed: with PXXDBG=a.poisonslot the only two programs of 19 that changed behaviour were the two with try/except in a loop, and both read back $5EEDADAD. Set per body at the top of UnifiedResidencyAssign, before its early exits. READ by ResidentSlotIsDead and FloatResidentSlotIsDead in symtab.inc -- the flag is set in ir_codegen.inc and enforced in symtab.inc, so neither file shows the whole gate on its own. }
  { --measure-inline: phase-0 opportunity probe for feature-inline-routines /
    auto-inline. Per compiled body records size + leaf/early-exit/addr-taken-param
    facts; per direct call target counts the call sites. Summary printed at end of
    compile; no codegen change. }
  MeasureInline          : Boolean;
  ProcBodyIRNodes        : array of Integer; { IR node count of the body }
  ProcBodyMakesCall      : array of Boolean; { body contains any call → non-leaf }
  { --- unresolved-call census (dce.inc's --dce-reach-from) --------------------
    Set when a body contains IR_VIRTUAL_CALL or IR_CALL_IND -- a call whose
    target this compiler cannot name, so a forward reachability walk from that
    body is INCOMPLETE and a NO from it is not a safety claim.

    DELIBERATELY NOT HUNG OFF InlineMeasureBody, which already scans every IR
    node per body and already distinguishes both opcodes. Two reasons, and the
    first is the one that matters: InlineMeasureBody runs only under
    `--measure-inline` (MeasureInline, default FALSE), so a flag set there would
    read False in every ordinary build -- a guard that cannot fire, reporting
    "no unresolved calls" for a program full of them. And it also tallies
    InlineCallSites, which FEEDS INLINING, so switching it on to satisfy a
    query would let the query change the program it is measuring.

    ProcBodyUnresolvedValid is the positive control in the data itself: the
    scan is gated on the consumer (DceReachFrom <> ''), so in a normal build
    this array is all-False and MEANINGLESS. Anything reading the array must
    check the flag first, or it will read "not set" as "clean" -- which is the
    collision this tree keeps paying for, the default being the answer the
    caller wants to hear. }
  ProcBodyUnresolvedCall : array of Boolean;
  ProcBodyUnresolvedValid: Boolean;
  ProcBodyEarlyExit      : array of Boolean; { body has an explicit Exit (IR_TERMINATE) → multi-exit }
  ProcBodyAddrTakenParam : array of Boolean; { a param's address is taken in the body }
  ProcBodyCompiled       : array of Boolean; { CompileAST ran for this proc (has a real body) }
  InlineCallSites        : array of Integer; { direct internal-call sites targeting this proc }
  { Inline routine expansion (feature-inline-routines), -O2. A proc marked
    `inline;` (or auto-selected) whose body is a single `Result := E` pure
    expression over scalar-by-value params has E retained in the reserved AST
    region; at a direct call site the body is cloned in with params substituted by
    fresh arg temps and lowered in place of the call. }
  ProcInline       : array of Boolean; { `inline;` directive seen }
  InlineBodyRoot   : array of Integer; { retained E root in [0..INLINE_AST_RESERVE), or -1 if not inlinable }
  InlineParamCnt   : array of Integer; { param count of the retained body }
  InlineASTNext    : Integer;   { next free slot in the reserved inline AST region }
  InliningActive   : Integer;   { >0 while splicing an inline body (recursion/nesting guard) }
  InlineArgAST     : array[0..MAX_PROC_PARAMS-1] of Integer; { arg AST per param index during a splice }
  { Slice 2b (-O3): straight-line multi-statement bodies with scalar ordinal
    locals + a single Result. The retained body is the whole AN_SEQ chain, with
    param/local/Result idents rewritten to placeholders. }
  InlineBodyIsStmt : array of Boolean; { retained body is a statement seq (needs locals + result temp), not a value expr }
  InlineLocalCnt   : array of Integer; { number of callee locals in the retained body }
  InlineLocalTk    : array of Integer; { TypeKind ord per (proc, local index) }
  { Retention context (set while cloning a body into the region): map from a callee
    local/Result sym to its placeholder index. }
  RetLocalCnt      : Integer;
  RetLocalSym      : array[0..MAX_INLINE_LOCALS-1] of Integer;
  RetResSym        : Integer;
  { Splice context (set while cloning a stmt body back into the live pool): the
    fresh caller syms each placeholder maps to. }
  InlineLocalSym   : array[0..MAX_INLINE_LOCALS-1] of Integer;
  InlineResultSym  : Integer;
  InlineWrittenLocal : array[0..MAX_INLINE_LOCALS-1] of Boolean; { read-before-write guard during shape-3 validation — DEFINITE (all-paths) assignment under slice 2c branches }
  InlineResultDef    : Boolean; { slice 2c: Result definitely (all paths) assigned so far — gates Result-READ inside the body (Clamp-style `if Result < lo then ...`) }
  { RECORD-RESULT retention (feature-opt-inline-float-and-record-returning-leaves,
    record half). A record Result is assigned FIELD BY FIELD, so one Boolean
    cannot express "definitely assigned" — `Result.Lo := b - (Result.Hi - a)`
    reads a field the previous statement wrote. These track it per field, and
    every field must be definite at the body end or the whole record temp would
    carry stack garbage in the fields nobody wrote. Straight-line bodies ONLY:
    records decline inside an AN_IF rather than teach InlineIfValidate's
    save/merge to carry a per-field vector, which is a bigger change than the dd
    kernels need. }
  RetResRecId      : Integer;   { rec id of a record Result, REC_NONE when the result is scalar }
  RetResFieldCnt   : Integer;   { field count of that record }
  RetResFieldDef   : array[0..MAX_INLINE_REC_FIELDS-1] of Boolean;
  InlineRetentionSawCall : Boolean; { non-leaf slice: an AN_CALL was accepted somewhere in the body being validated for retention }
  InlineRetentionSawGlobal : Boolean; { ...and a GLOBAL variable was read somewhere in it. Diagnostic only (PXXDBG=a.inline): unlike an argument, a body's global read is cloned IN PLACE and cannot move across the body's inner call — measured, see InlineExprSimple. skConst does not set it. }
  InlineBodyHasCall  : array of Boolean; { retained body contains a call — the splice must temp-capture EVERY arg (a direct-substituted pure arg would otherwise be re-read after the inner call's side effects) }
  FrameIntrinsicUsed : Boolean; { the unit named get_frame / get_pc_addr / get_caller_stackinfo anywhere. Those intrinsics read the LIVE saved-fp chain, so the number of physical frames between a walker and its target is observable — inlining a routine deletes a frame and silently shifts every walk that passes through it (bug: test_stack_frame_intrinsics_b270 at -O3, per-site return addresses collapsed to one). Set at parse, read at the IR inline gate: known for the whole unit by then, so it is order-independent. }
  ProcFrameSensitive : array of Boolean; { this proc itself uses a frame intrinsic — never inline it, its walk is anchored to its own frame }
  Cxx17 : Boolean;     { --cxx17: compile a C++ file through the C++17 frontend (parse, sema, emit C) }
  CxxGnuMode : Boolean;  { -std=gnu++NN: the GNU C++ predefines (__GLIBCXX_TYPE_INT_N_0) }
  Cxx17Ast : Boolean;  { --cxx17-ast: parse a C++ file with the C++17 frontend, print its declarations, exit }
  DumpCpp : Boolean;  { --dump-cpp: print the C-preprocessed source to stdout and exit }
  DumpPp : Boolean;   { --dump-pp: print the source as preprocessed, before any C++ lowering, and exit (for test-case reduction) }
  NoStdInc : Boolean;  { -nostdinc: do not auto-search pxx's crtl headers nor the /usr/include host fallback }
  NoHostInc : Boolean; { --no-host-include / PXX_NO_HOST_INCLUDE=1: crtl and -I only, no /usr/include fallback (what a target without host headers sees). feature-c-no-host-include }
  StrictOverload : Boolean;
  StrictOperator : Boolean;  { --strict-operator / {$STRICT_OPERATOR ON}: FPC-parity operator-overload rejections (= / <> on class operands, toperator71). Default off: the PXX dialect allows value-equality operators on classes. }
  StrictVariantChar : Boolean; { --strict-fpc: reproduce FPC's Variant->Char rule, which goes through the variant's STRING form and takes character 1 — `Char(v)` with v=65 is '6', with v=122 is '1', with v=True is 'T'. Provenance is Microsoft's OLE Automation VARIANT (no char type in it) by way of Delphi; the DEFAULT dialect answers Chr(n), which is the coherent reading and what anyone writing that line means. Note FPC contradicts ITSELF here — the same variant converts numerically for Byte/Word/Int64 — and the string hop is UNWRITABLE by hand (`c := someAnsiString` is an FPC type error), so this is inherited history rather than a rule worth reproducing by default (user, 2026-08-13). Selected at the LOWERING seam (IRLowerVariantAsScalar picks VariantToCharFPC), so no flag is threaded into the runtime. bug-p-variant-to-int-and-char-conversion-diverges-from-fpc }
  StrictOverloadWidth : Boolean; { --strict-overload-width: reproduce FPC's NARROWEST-THAT-FITS choice among integer overloads. Given f(Int64)/f(LongInt), FPC binds LongInt for an Integer/SmallInt/Byte argument and Int64 for a Cardinal (LongInt cannot hold every Cardinal, so Int64 is the narrowest that FITS — which is what shows the rule is not "narrowest declared"). The DEFAULT dialect deliberately keeps widening to the widest candidate (user, 2026-08-14: "this widening is not a bug"), so this is parity work behind a flag, not a behaviour change. STANDALONE like StrictOverload, NOT in the --strict-fpc umbrella: enrolling it changes what the corpora --strict-fpc is proven to compile (fgl, Synapse, fpjson) resolve to, which is a separate call. compat-pascal-strict-fpc-should-pick-the-narrowest-integer-overload }
  StrictShiftWidth : Boolean;  { --strict-fpc: reproduce FPC's SHIFT widths exactly, asymmetry and all — `shr`/`shl` happen at the operand's declared width and `shl` masks its count to 5 bits, where the default dialect shifts at NATIVE width and never truncates (decide-shift-operator-promotion-width). FPC's own constant FOLDER contradicts its runtime path here and keeps 64-bit answers; ConstEval is Int64, so that half needs no flag. bug-a-strict-fpc-does-not-reproduce-fpc-shift-widths }
  StrictCase : Boolean;  { --strict-case / {$STRICT_CASE ON}: FPC-parity case-label validation -- reject inverted ranges and duplicate/overlapping labels. Default off: PXX's dialect keeps first-match semantics for overlapping labels and treats an inverted range as never-matching. Label TYPE checks are always on. }
  { --strict-python: the CPython-parity umbrella, peer of --strict-fpc. NilPy is
    deliberately LAX where CPython is strict for reasons of its own — a mutable
    tuple, keyword-only parameters passed positionally, a dict mutated while
    iterated — because a program CPython ACCEPTS must run here, and one it
    rejects costs us nothing to accept. This flag asks for CPython's refusals
    back, for code that must stay portable, and is the declared home for
    dialect EXTENSIONS (parallel-for and friends) to be refused under.
    Rules are wired one at a time, each with its own test; PyStrictRefuse is
    the single diagnostic shape they all use. Default False, always. }
  StrictPython     : Boolean;
  StrictVisibility : Boolean;  { --strict-visibility / {$STRICT_VISIBILITY ON}: FPC-parity member access control -- enforce private/protected/strict private/strict protected. Default off: PXX's dialect parses the markers but grants access from anywhere (the deliberate lax ergonomics -- same-unit access and the cracker cast still work under FPC semantics when on). Scoping: private/protected are UNIT-scoped (declaring unit sees all), strict private is type-scoped (declaring class only), strict protected adds descendants. }
  DelphiMode : Boolean;  { {$mode delphi}: relaxes a bare function name bound to a procedural-value target to take its address (@F-optional). PXX's dialect is otherwise one objfpc-ish superset; this is the one behavioural delta. Default off. }
  NilPyNativeInt: Boolean = False;   { --native-int: a Nil Python int has 64 bits, and more raises }
  ThreadSafeMode : Boolean;
  CGtkVersion : Integer;   { which GTK a bare <gtk/gtk.h> means: 2, 3 or 4. Default 3 (decide-which-gtk-a-bare-gtk-gtk-h-means, ruled 2026-08-31 -- "i think gtk3 is a sane default in 2026"). Drives BOTH the C include root and the alias-map soname stem, which must move TOGETHER or a build gets one version's headers against another's library. Selected by --gtk=N. NOTE this buys the right headers and the right DT_NEEDED and NOTHING ELSE: lib/pcl/gtk3.pas, gtk3widgets.pas and gtk3gl.pas bind GTK 3 specifically, and GTK 4 reshaped the container, event and drawing models, so the PCL widget layer stays GTK-3-only at every setting. feature-a-gtk-version-selection-at-the-header-and-soname-layer }
  { --compact-classes: reserve NO leading VMT slots for TObject's root methods,
    i.e. exactly the pre-2026-08-21 layout. See RootVMTSlotCount. Implied by
    --platform=esp (memory is precious there; documented in the ESP profile),
    and an ABI-splitting switch for --emit-obj the same way ThreadSafeMode is:
    two objects built with different reservations disagree about slot numbers. }
  CompactClasses : Boolean;
  { Free and Destroy tails call PXXFreeInstance (the runtime-class dispatch)
    instead of the inline finalize + FreeMem: only in a program where some
    class overrides FreeInstance, so every other program is byte-identical.
    Set by --free-instance-dispatch, which the compiler passes to itself when
    it meets an override (FreeInstRestart). }
  FreeInstDispatch : Boolean;
  FreeInstRestart : Boolean;   { an override was met without dispatch: redo the compile with it }
  CompactClassesExplicit : Boolean;  { the flag was named on the command line, so --platform=esp's implied default must not overwrite it (either direction) }
  MatchQuiet : Boolean;  { suppress MatchProcCall's mismatch diagnostics for a speculative overload probe (delphi @-relax call-first attempt). }
  MatchExactOnly : Boolean;  { restrict MatchProcCall* to its EXACT phase and return -1 otherwise — the literal-typed probe in MatchCallDelphiProcAddr, which must not fall through to the compatible phases with a re-typed argument. }
  { Record identity of each call argument, for overload matching. Filled by
    MatchCallDelphiProcAddr through FillMatchArgChannelsAt (pasparser_call.inc)
    from the arg AST nodes; REC_NONE when unknown. Valid=False -> matcher
    ignores them (rec-blind legacy behavior).

    THE VALID FLAGS ARE NOT A PER-CALL LIFETIME, and this comment claimed they
    were until 2026-09-05: they are set True in exactly ONE place in the tree
    and set False in NONE, so after the first filled call they stay True for
    the rest of the process. Until then the note here read "paths that never
    fill the array are safe", which is true only of a path that runs before any
    filled call and false of every path after one.

    Filling is also not a single entry any more. MatchCallDelphiProcAddr is the
    only filling caller of MatchProcCall*, but PyParseVariadicMinMax
    (pyparser.inc) calls MatchProcCall directly without filling, and measured
    live it read all four flags True with leftover slot data. It now declares
    them invalid itself, which is what makes the sentence above true for it.
    ANY new caller of MatchProcCall* must either fill the channels or clear
    these four flags; there is no safe third option, because the previous
    call's answer is still sitting in the arrays.

    FillMatchArgChannelsAt writes slots 0..nArgs-1 only, so a slot above a
    call's own arity is older still. The free path cannot reach one -- every
    match loop runs to ProcMatchArgCount(i, nArgs)-1, which is capped at nArgs
    for exactly this family of reasons -- but a caller that indexes past its
    own argument count would be reading an arbitrarily old call. }
  MatchArgRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgRecValid : Boolean;
  { Call arg j is the literal `nil`. Filled beside MatchArgRec, from the same
    single entry point, and for the same reason: the TYPE channel cannot answer
    it. `nil` parses as an integer literal 0 typed tyPointer, so by kind alone
    it is indistinguishable from any other pointer value — and a nil-able
    parameter (class, interface, method pointer) is NOT compatible with an
    arbitrary pointer, only with nil. Without this channel the matcher had to
    choose between rejecting `P(nil)` and accepting `P(anyPointer)`; it chose
    the first, so `P(o: TObject)`, `P(i: IFoo)` and `P(e: TNotifyEvent)` all
    refused nil. bug-a-nil-is-not-accepted-as-a-method-pointer-argument }
  MatchArgNil : array[0..MAX_PROC_PARAMS-1] of Boolean;
  MatchArgNilValid : Boolean;
  { Call arg j was declared through this ALIAS row, else -1. An EIGHTH channel
    in the family above, and it exists for the family's own stated reason: the
    kind pair cannot answer it. `type TMyB = type byte; var x: TMyB` arrives as
    tyByte, indistinguishable from a plain byte, so `P(b: byte)` and
    `P(m: TMyB)` collapsed to one overload with a `duplicate definition` warning
    and both calls ran the last body -- where FPC binds two.

    ONLY AN AN_IDENT ARGUMENT CAN ANSWER IT TODAY, and that is a stated limit
    rather than an oversight: a distinct-typed value reaches a call as a
    variable, a parameter, a field, an index or a call result, and only the
    first two carry a symbol to read SymAliasIdx off. Everything else stays -1,
    which means "unconstrained" and matches exactly as before -- the same
    conservative default MatchArgScalar and MatchArgArray take, and for the same
    reason: an identity channel that GUESSES is worse than one that abstains,
    because the guess is believed.
    bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  MatchArgAliasIdx : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgAliasValid : Boolean;
  { Call arg j is DEFINITELY a non-aggregate scalar value (an ordinal/float
    literal, arithmetic expression, non-array variable, or scalar-returning
    call), so it cannot bind an ARRAY parameter. Filled beside MatchArgRec from
    the arg AST nodes; the type channel alone cannot answer this, because a
    fixed-array parameter and a fixed-array argument both present their ELEMENT
    kind in argTypes — which is how `Sum(7)` and `Sum(n)` bound an
    `array[0..2] of Integer` overload and read three elements off a 4-byte
    variable. Conservative: only shapes we are sure about set it, everything
    else stays False and keeps the legacy behaviour.
    bug-a-an-integer-argument-binds-a-fixed-array-overload }
  MatchArgScalar : array[0..MAX_PROC_PARAMS-1] of Boolean;
  MatchArgScalarValid : Boolean;
  { ...and the MIRROR of it, which the scalar channel alone cannot cover: an
    argument that is DEFINITELY an array cannot bind a SCALAR parameter. Same
    blindness, opposite direction, and it needs its own channel because the two
    facts have different evidence -- "this argument is certainly not an array"
    and "this argument is certainly an array" are not each other's negation
    when everything uncertain has to stay matchable. Without it `S(ia)` on
    `S(v: Integer)` declared before `S(const v: TIA)` printed the dyn-array
    HANDLE as an integer (1440743456), and the fixed-array twin printed the
    variable's ADDRESS. Silent wrong values, no diagnostic, and which one you
    got depended on declaration order.
    bug-p-an-array-argument-binds-a-scalar-overload }
  MatchArgArray : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { For an ARRAY argument, its ELEMENT kind — an array symbol's TypeKind IS its
    element kind in this symbol table. Read only by the array-vs-scalar mismatch
    guard, which must let an `array[..] of Char` through to a string or PChar
    parameter: that conversion is real Pascal and `test_char_array_is_a_string`
    is built on it. tyUnknown when the argument is not an array. }
  MatchArgArrayElemTk : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  { ...and for an array argument, its DYN DEPTH: > 0 = certainly a named
    dynamic array value, 0 = not certain and therefore unconstrained. The
    EIGHTH channel, and it exists because `procedure P(a: array of LongInt)`
    and `procedure P(a: TDynArr)` are two overloads in FPC while IsArray is one
    bit that is True for both and argTypes carries the ELEMENT kind for both --
    so the kind pair cannot tell an OPEN-array parameter from a named DYNAMIC
    one, and both candidates matched exactly. Whichever was declared first won
    every call.
    GATED BY MatchArgArrayValid, NOT BY A FLAG OF ITS OWN. It is filled and
    invalidated in exactly the places MatchArgArray is, and a channel/flag pair
    that must be kept in step by hand at four sites is the shape that goes
    wrong -- see MatchArgElemValid's own note, which shares one flag between
    two channels for the same reason.
    Read by MatchParamExact, so it narrows the EXACT phases only: a dyn-array
    argument still binds an open-array parameter through the compatible phases
    when that is the only candidate, which is ordinary Pascal and must not
    regress. Same certainty discipline as MatchArgScalar/MatchArgArray -- only
    a shape whose depth is beyond doubt sets it.
    bug-p-an-open-array-and-a-named-dynamic-array-parameter-are-one-signature }
  MatchArgDynDepth : array[0..MAX_PROC_PARAMS-1] of Integer;
  { ...and its MIRROR, the ninth: the argument is CERTAINLY an anonymous
    element list (`[1, 2, 3]`), which prefers the OPEN-array parameter over the
    named dynamic one. Its own channel and not `MatchArgDynDepth = 0`, for the
    reason MatchArgScalar and MatchArgArray are two channels rather than each
    other's negation: 0 there means "not certain", and reading an absence as an
    assertion is how an unrecognised argument shape gets blocked from every
    candidate at once. An AN_ARRAY_CTOR whose ASTCtorDynDepth is 0 is a
    POSITIVE fact -- a constructor node with no type name written -- and that
    is what this carries.
    Measured need: without it the element-list rows still bound by DECLARATION
    ORDER. With the two overloads written the other way round, `Test([])` and
    `Test([1,2,3])` answered 2 where fpc answers 1, while every other row was
    already right -- so the dyn-argument arm alone reads as a complete fix on
    the source order the ticket happened to quote.
    Gated by MatchArgArrayValid with the two above.
    bug-p-an-open-array-and-a-named-dynamic-array-parameter-are-one-signature }
  MatchArgOpenCtor : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { A whole fixed array (or a slice of one), for a parameter `array of <fixed
    array>` whose rows are hidden records (RecIsRowWrap): its elements, how
    many in all, and the first dimension's. Flat = 0: not such an argument. }
  { The element shape of the `array of <named array>` parameters of the header
    being parsed (NoteOpenElem). A stack: a parameter's own type may be a
    procedural type with a header of its own. }
  OpenElemTop: Integer;
  OpenElemParam, OpenElemRowLen, OpenElemRowLo, OpenElemDyn: array[0..255] of Integer;
  { ...and of the element just parsed (ParseOpenArrayElem) }
  LastOpenRowLen, LastOpenRowLo, LastOpenRowAi, LastOpenDyn: Integer;
  MatchArgFlat, MatchArgSpan, MatchArgFlatRec, MatchArgFlatDyn : array[0..MAX_PROC_PARAMS-1] of Integer;
  { a record value that is not an array: a perfect fit for a record parameter,
    a one-element array for an open array of that record }
  MatchArgOneRec : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { ...and any other single value, for an open array of its type }
  MatchArgOneVal : array[0..MAX_PROC_PARAMS-1] of Boolean;
  MatchArgCharLit : array[0..MAX_PROC_PARAMS-1] of Boolean;   { `'ab'`, for an `array of Char` }
  MatchArgFlatTk : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  { the element of a one-dimensional fixed array or of a row; tyUnknown = neither }
  MatchArgRowTk  : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  MatchArgRowRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  { `property P: T read G write S;` at the top level of a unit }
  UnitPropCount : Integer;
  UnitPropName, UnitPropRead, UnitPropWrite : array of AnsiString;
  UnitPropUnit : array of Integer;      { the declaring unit, as in CurrentUnitIdx }
  { For an anonymous element list (`[...]`), whether its ELEMENTS are dynamic
    arrays: +1 certainly (the first element is a dyn-array value), -1 certainly
    not (the first element is a number, string or boolean literal), 2 a nested
    `[...]` (a row or a SET value, never a plain scalar), 0 unknown. Two-sided because both answers are
    positive evidence here; 0 asserts nothing. Separates `P(a: array of T)`
    from `P(a: array of TDynOfT)` at the exact phase. Gated by
    MatchArgArrayValid. bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature }
  MatchArgListElemDyn : array[0..MAX_PROC_PARAMS-1] of Integer;
  { an argument that is a whole array of a certain shape: its named type's row
    plus one (0: not known), the bytes of a fixed one (0: not fixed or not
    known), the depth of a dynamic one and the length of its fixed rows; of a
    fixed one, in the same word, the depth of its dynamic elements }
  MatchArgArrAi : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgArrBytes : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgArrDyn : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgArrRow : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgArrayValid : Boolean;
  { For a MANAGED-STRING argument (tyAnsiString), its ELEMENT WIDTH — Ord(tyChar)
    or Ord(tyWideChar); 0 when the argument is not a managed string. The SIXTH
    argument-match side channel, and it exists for exactly the reason the record
    one does: AnsiString, WideString and UnicodeString are ONE TTypeKind, so the
    type channel cannot tell an exact match from a transcoding one. Without it
    `f(w: WideString)` and `f(s: AnsiString)` were the same signature — a call to
    either ran whichever body was declared LAST, silently.
    Read by MatchParamExact, so it narrows the EXACT phases only: a wide
    argument still binds a narrow parameter through the compatible phases when
    that is the only candidate, which is FPC's rule and the reason this is not a
    hard compatibility guard. Filled by FillMatchArgChannelsAt beside the other
    five. bug-p-a-widestring-and-an-ansistring-parameter-are-one-overload }
  MatchArgStrElemTk : array[0..MAX_PROC_PARAMS-1] of Integer;
  { ...and the POINTER twin, the seventh channel: a typed-pointer argument's
    POINTEE kind, tyUnknown when the argument's pointee is not certain. PChar
    and PWideChar are both tyPointer, so the kind channel cannot tell an exact
    match from a transcoding one there either — and unlike the string twin this
    one is live in a DEFAULT build. Same certainty discipline as
    MatchArgScalar/MatchArgArray: only shapes whose pointee is beyond doubt set
    it, everything else stays tyUnknown and matches exactly as before, because
    tyUnknown is also the untyped-`Pointer` sentinel and a channel that guessed
    would refuse working code rather than merely rank it lower.
    Read by MatchParamExact, so it narrows the EXACT phases only. }
  MatchArgPtrElemTk : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  MatchArgPtrElemRec : array[0..MAX_PROC_PARAMS-1] of Integer;   { ...the record it points to, or REC_NONE }
  { ONE validity flag for BOTH of the two channels above — they are filled and
    invalidated together, and the name says "Elem" rather than "StrElem"
    because a flag named for one of the two things it gates is the shape
    "the name is not the thing" warns about. }
  MatchArgElemValid : Boolean;
  { The kind an integer CONSTANT argument ranks as in a Pascal call, the
    smallest that holds its value (fpc's type for it); any other argument's own.
    Gated by MatchArgElemValid. }
  MatchArgLitTk : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  { ...and the enumeration its value belongs to, -1 for none. }
  MatchArgEnum : array[0..MAX_PROC_PARAMS-1] of Integer;
  { ...and whether it is a string or character CONSTANT, the only ones that
    convert to a PChar. }
  MatchArgTextLit : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { ...and whether it is a ByteBool, WordBool or LongBool. }
  MatchArgSizedBool : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { ...and whether argument j is a ROUTINE OR METHOD ADDRESS -- an AN_PROCADDR
    (`@Free`, and a Delphi bare routine name, which TryDelphiBareProcArg builds
    as one) or an AN_METHODREF (`@obj.Method`, and bare `@Method` inside a
    method body, which is implicit Self).

    ITS OWN CHANNEL AND NOT A KIND TEST, for the reason every channel here
    exists: both node kinds are typed tyPointer, deliberately, so that
    `TakesPtr(@h.M)` binds a Pointer parameter -- and a method-pointer
    PARAMETER is a tyRecord (the 16-byte {Code,Data} pair, EnsureMethodPtrRec).
    So the kind pair reads (tyRecord <- tyPointer) and says no, correctly about
    kinds and wrongly about the program. The free-call path never needed this:
    it re-resolves through MatchCallDelphiProcAddr's AN_PROCADDR RETRY when the
    first match fails, which the speculative method probe cannot do because it
    has already rewound its token stream. Measured: with the single-candidate
    gate widened to the full check and this channel absent, real fgl.pp fails
    at `inherited Sort(@ItemPtrCompare)` (fgl.pp:1051, :1172) and the rung goes
    7/7 -> 3/7, while the identical FREE overloaded call is accepted.
    refactor-p-the-overload-probe-still-cannot-answer-two-argument-shapes }
  MatchArgProcAddr : array[0..MAX_PROC_PARAMS-1] of Boolean;
  { mode delphi: the parameterless function argument i calls, -1 for anything
    else. A procedural parameter takes the routine itself (RoutineFitsParam). }
  MatchArgBareCall : array[0..MAX_PROC_PARAMS-1] of Integer;
  MatchArgProcAddrValid : Boolean;
  { the signature row of a procedural argument (a routine for `@F`), -1 unknown,
    and how many of its parameters come first that a type does not name (Self) }
  MatchArgSig, MatchArgSigSkip : array[0..MAX_PROC_PARAMS-1] of Integer;
  BuiltinUnitIdxCache : Integer;  { cached InternStr('builtin') idx; the builtin intrinsic unit is fallback-only in MatchProcCall (see BuiltinUnitIdx). }
  BuiltinUnitIdxSet   : Boolean;  { BSS -> False: the cache above is computed lazily once per process. }
  PasAsmModeNonIntel : Boolean;  { {$asmMode att|direct} is in force: tolerated until an actual asm block needs reading (feature-pascal-asmmode-directive-tolerance) }
  PasAsmModeName : AnsiString;   { …the value as written, so the refusal can name it }
  MimicFpc : Boolean;  { --mimic-fpc / {$MIMIC FPC}: install a curated FPC 3.2.2 define set so identity-probing library headers pick their FPC path. Opt-in only, NEVER default (the compiler's own {$ifdef FPC} means real FPC; mimic during self-build = broken bootstrap). }
  MimicFpcCompiler : Boolean;  { --mimic-fpc-compiler / {$MIMIC FPCCOMPILER}: --mimic-fpc PLUS the build-config define profile FPC's own makefile injects when compiling FPC's COMPILER. Its sources are not standalone: every unit does {$i fpcdefs.inc}, whose branches are dead without the build-time CPU define, so the include resolves to a configuration with no CPU class at all (measured: cpu64bitalu/cpu64bitaddr/x86/cpuextended all absent under plain --mimic-fpc). One define is the whole profile — fpcdefs.inc derives the rest. feature-mimic-fpc-compiler-define-profile }
  { The name token a NilPy unit qualifier resolved (`m.Counter` -> the
    `Counter` token) and the unit it named, so the member arm of
    PyParseLValueAST resolves `m.Counter.k` in m rather than flat. Keyed by
    token index, so a nested parse can never hand it to another name. }
  PyQualNameTok, PyQualNameUnit: Integer;
  PyCtorQualUnit : Integer;  { the unit named by a QUALIFIED NilPy construction (`canvas.Canvas(...)`), so the class resolves in that unit rather than by first match; -1 when unqualified. }
  PyCtorDotted : Boolean;   { PyIsExactCtorName is asked about a name after a dot }
  PyStarSpliceDepth : Integer;  { open `f(*[...])` argument splices: the elements are parsed as ordinary comma-separated arguments and the closing ']' is consumed by the ParseExpr call that lands on it. }
  PyOpenN : Integer = 0;   { the Python modules being read, the outermost first }
  PyOpenName : array[0..63] of AnsiString;     { dotted name }
  PyOpenUnit : array[0..63] of Integer;
  PyOpenReady : array[0..63] of Boolean;       { its classes have their members }
  PySoftOuter : Boolean;   { a Python module is being read for an import that may miss }
  SoftNamesUnit : Integer;    { the unit whose own `try` or def set SoftUnitResolve }
  SoftNamesMapped : Boolean;  { ...and a name that pylib answers for the module is one it has }
  SoftUnitResolve : Boolean;  { while resolving the imports in a `try:` that has an `except ImportError:` — a module that cannot be found sets SoftUnitMissed instead of erroring, so the fallback branch can be compiled instead (feature-nilpy-fallback-import). }
  SoftUnitMissed : Boolean;
  TokSpliceGen : Integer;   { counts the edits of the token stream: a cached token position is good while it stands }
  PyExcChain: Boolean;  { the program reads __cause__ or __context__, so a raise records them }
  PyLexClosureMode : Boolean;  { PyLexImportClosure is asking ParseUsesUnitBody to LEX a .py module and nothing more: no unit slot, no parse, no edge, no error -- the real import does all of that later and finds the tokens already there (feature-n-lex-the-import-closure-before-parsing-so-call-site-typing-sees-every-caller) }
  SoftArmDead : Boolean;  { a guarded import run has ALREADY missed, so every LATER import in that same arm is unreachable and must not be resolved. Distinct from SoftUnitMissed, which is per-statement: this one says the ARM is over. PyParseFallbackImportTry's own header records the sibling case it does NOT cover -- a module that resolved BEFORE the failing one stays loaded, which is unused weight in the binary; a module imported AFTER it is compiled too, and THAT one raises the imported module's own errors out of a branch CPython never enters. bug-n-a-dead-guarded-import-arm-still-compiles-the-module-it-imports }
  CRuntimeStubsEmitted : Boolean;  { the C runtime primitive stubs (__pxx_setjmp/longjmp, __pxx_fe*round) are emitted once per compile, from whichever path first needs them — the C program driver or a pulled .c unit. }
  DefaultCIncludeDirsAdded : Boolean;  { AddDefaultCIncludeDirs has run: it is called both from the C-program path and from every C unit pull, and must register the crtl header root exactly once. }
  CLastExprUndeclared : Boolean;  { set True the instant an undeclared C identifier degrades to a 0 literal (cparser.inc); checked+reset by the call-argument loop right after each ParseCExpr, so a known callee's function-pointer parameter can upgrade this from a warning to a hard error — bug-c-undeclared-identifier-as-function-pointer-becomes-null. }
  PyNoInfer: Boolean;  { --no-type-inference: every NilPy proof of a static type fails, so its fallback, the variant, is taken }
  NoShims : Boolean;  { --no-shims: resolve a bare NilPy import as if we shipped nothing of our own for that name, so a build that succeeds provably used no compatibility shim (feature-nilpy-dotted-package-imports). It lifts BOTH ours-first substitutions -- the mimic_<module> fallback AND the curated PyRtlUnitServesPython lib/rtl unit -- which is what makes it the only non-absolute door to a host header a shim shadows. Lifting only the first meant the flag said something different for `sqlite3` than for `zlib`, and nothing in its name distinguished them. }
  InterfacesComMode : Boolean; { {$interfaces com}: interfaces declared while on are COM/ARC (reference-counted). Default ON (COM, as FPC), set in paslexer.inc; {$interfaces corba} turns it off. }
  ComInterfaceUsed : Boolean; { set when any COM/ARC interface is declared; forces the builtinheap unit (PXXIntfAddRef/Release live there) and the ARC cleanup path. }
  EnableAutoVar : Boolean;
  EnableLazyVar : Boolean;
  ImplicitVars  : Boolean;    { opt-in (--auto-locals / {$IMPLICITVARS ON}): assignment to a previously-undeclared name declares a routine-local tyAuto var (type inferred from RHS) instead of erroring "undefined variable". Off by default (masks typos); NEVER on in the self-build. See feature-implicit-locals-sloppy-switch. }
  CStyleComments : Boolean;   { CSTYLECOMMENTS directive: enable C slash-star comments }
  NestedComments : Boolean;   { NESTEDCOMMENTS directive: nest brace and paren-star comments }
  CaseSensitiveMode : Boolean; { CASESENSITIVE directive: when on, identifiers declared here match case-sensitively. Default off (standard case-insensitive Pascal). }
  LazyCasing : Boolean; { LAZYCASING directive: when on, a C-import (external, case-sensitive) symbol may resolve through a case-insensitive fallback if exactly one matches (a warning is emitted). Default off; never weakens Pascal case rules. }
  NoUnhandledHandler : Boolean;
  Source  : AnsiString;
  SrcPos  : Integer;
  SrcLine : Integer;
  CurLowerLine : Integer; { current AST source line being lowered → stamped onto IR (DWARF -g) }
  CurLowerFile : Integer; { and which FILE that line is in — see DbgFileOfTok }
  DebugInfo : Boolean;    { -g: emit DWARF .debug_* sections + section header table }
  CurTok  : TToken;
  PasDefineChars   : array[0..MAX_PAS_DEFINE_CHARS-1] of Char;
  PasDefineNameOff : array[0..MAX_PAS_DEFINES-1] of Integer;
  PasDefineNameLen : array[0..MAX_PAS_DEFINES-1] of Integer;
  PasDefineActive  : array[0..MAX_PAS_DEFINES-1] of Boolean;
  PasDefineValue   : array[0..MAX_PAS_DEFINES-1] of Int64;
  PasDefineHasValue: array[0..MAX_PAS_DEFINES-1] of Boolean;
  { {$MACRO ON} {$DEFINE X:=text}: a define without a number keeps 1 + the index
    of its text in PasDefineValue, 0 = none, so that whatever saves and restores
    the defines does so for the texts }
  PasMacroOn       : Boolean;
  PasMacroCount    : Integer;
  PasMacroBase     : Integer;   { a file sees the texts from here on: its own }
  PasMacroEnd      : Integer;   { the end of the text a macro put in the source, }
  PasMacroDepth    : Integer;   { and how many deep }
  PasMacroText     : array[0..1023] of AnsiString;
  PasDefineCharLen : Integer;
  PasDefineCount   : Integer;
  { THE COMMAND-LINE BASELINE: the define table exactly as it stood when the
    driver finished seeding it (-d, the target defines, PXX_NILPY_STR), before
    any source was read. A used unit is compiled from THIS, not from whatever
    the unit that pulled it in had defined -- FPC scopes {$define} to the unit
    that writes it and only `-d` is global (bug-p-a-units-define-leaks-into-the-
    units-it-uses). Snapshotted once by PasSnapshotDefineBaseline; a compile
    that never calls it has PasDefineBaseCount = 0 and the reset is a no-op,
    which is the right answer for a frontend that has no Pascal units.
    NameOff/NameLen are not snapshotted: they are write-once per slot and read
    only below Count, so rolling Count back also retires every name a unit's own
    {$define}s registered -- the same argument ParseUsesUnitBody's own save
    makes. {$CLAIM} is unaffected BY CONSTRUCTION: it is not a row in this
    table at all, which is exactly why it was built that way. }
  PasDefineBaseActive  : array[0..MAX_PAS_DEFINES-1] of Boolean;
  PasDefineBaseValue   : array[0..MAX_PAS_DEFINES-1] of Int64;
  PasDefineBaseHasValue: array[0..MAX_PAS_DEFINES-1] of Boolean;
  PasDefineBaseCharLen : Integer;
  PasDefineBaseCount   : Integer;
  { …and the per-FILE directive state, same argument — see
    PasSnapshotDirectiveBaseline in paslexer.inc. DirBaseValid guards the
    zero-initialised state: a compilation that never snapshotted must not have a
    used unit reset to PackRecords=0. }
  DirBaseValid         : Boolean;
  DirBasePackRecords   : Integer;
  DirBasePackEnum      : Integer;
  DirBaseHMinus        : Boolean;
  { the switch states the PUSH directive put away, DIRSTACK_W numbers each }
  DirStack             : array of Integer;
  DirStackN            : Integer;
  DirBaseScopedEnums   : Boolean;
  DirBaseQChecks       : Boolean;
  DirBaseAssertions    : Boolean;
  DirBaseRChecks       : Boolean;
  DirBaseNChecks       : Integer;
  DirBaseIChecks       : Boolean;
  DirBaseInterfacesCom : Boolean;
  DirBaseMaxStackFrame : Integer;
  { {$CLAIM name} — a define that outlives the unit that set it
    (feature-p-defineglobal-a-define-that-crosses-unit-boundaries; the spelling
    was settled in decide-a-cross-unit-define-name-and-semantics, which retired
    `{$DEFINEGLOBAL}` because the mechanism is claim-and-skip, not "global").

    Deliberately NOT a row in the define table above. That table is snapshotted
    and rolled back WHOLESALE in two places — CompileUnit, around every unit,
    and ExpandIncludes, around include expansion — so a claim stored there is
    undone by whichever restore runs next. Held instead as one '|'-delimited
    lowercase list that nothing saves and nothing restores, which makes
    "whole-compilation scope" and "set-once, never cleared" STRUCTURAL rather
    than a list of sites someone remembered to patch; {$UNDEF} cannot reach it
    for the same reason. Read through PasDefineExists, which answers the union
    of table and claims, so every {$IFDEF}/{$IF defined()} sees a claim without
    a second lookup anyone can forget. Order-dependence is the FEATURE: the
    first unit to arrive claims the name and every later one stands down. }
  PasClaimList : AnsiString;
  { `library` / `exports` (feature-p-a-pascal-library-unit-does-not-parse).
    The names are COLLECTED in declaration pass 1 and validated after it, not
    as they are read: FPC puts the `exports` clause wherever it likes relative
    to the routines it names, and pass 1 exists precisely so the whole section
    is visible before anything resolves against it. ExportTok remembers where
    each name was written so the diagnostic points at the `exports` line rather
    than at the routine. }
  IsLibrary    : Boolean;
  ExportName   : array[0..MAX_EXPORTS-1] of AnsiString;
  ExportLine   : array[0..MAX_EXPORTS-1] of Integer;
  ExportCount  : Integer;
  { C command-line `-D<name>[=<value>]` / `-U<name>` predefines, captured raw at
    arg-parse time and seeded into the C preprocessor in CPreprocess (the C side
    supports macro VALUES, which the Pascal name-only define table does not). }
  CCmdIncludeFile  : array[0..MAX_C_CMD_INCLUDES-1] of AnsiString;
  CCmdIncludeCount : Integer;
  CCmdDefRaw       : array[0..MAX_C_CMD_DEFINES-1] of AnsiString;
  CCmdDefCount     : Integer;
  PasCondParent    : array[0..MAX_PAS_CONDS-1] of Boolean;
  PasCondActive    : array[0..MAX_PAS_CONDS-1] of Boolean;
  PasCondTaken     : array[0..MAX_PAS_CONDS-1] of Boolean;
  PasCondCount     : Integer;
  PasCommandOption : AnsiString;
  { `{$PYSTAR}` — the token indices it marked. The directive says "the
    declaration that STARTS at the next token takes Python `*args` in its last
    parameter", and it is recorded as a token INDEX because directives are
    processed while lexing and consumed when that declaration is parsed. A
    marked declaration's first token is the one TokCount was about to reach, so
    the match at parse time is exact rather than a line or a proximity guess.

    A short list and not a per-token flag: the population is the handful of RTL
    shims that present a Python `*args` surface, and a Boolean per token would
    cost a megabyte of the build to answer False. }
  PasPyStarTok     : array[0..MAX_PAS_PYSTAR-1] of Integer;
  { ...and whether each one ever ATTACHED to a declaration. A marker that
    matches nothing is the dangerous failure: the declaration keeps its ordinary
    lowering, so the call compiles and fails at RUN TIME with a wrong-arity
    message naming neither the marker nor the file. Two header paths consume
    markers (ParseSubroutine for a free routine, the class-member loop in
    pasparser_decl.inc for a method), and a spelling neither recognises -- a
    marker before `class function`, say, where the recorded token is the `class`
    -- would otherwise be silent. PasCheckPyStarMarkersUsed reports it. }
  PasPyStarUsed    : array[0..MAX_PAS_PYSTAR-1] of Boolean;
  PasPyStarLine    : array[0..MAX_PAS_PYSTAR-1] of Integer;
  PasPyStarCount   : Integer;

  Code    : array of Byte;
  CodeLen : Integer;
  CodeCapacity : Integer;   { allocated bytes of Code[] — see GrowCode in emit.inc }
  { Offset at which the ELF writer's page padding begins, or -1 if the writer
    has not run / did not pad. The padding is zero bytes appended to Code[] so
    the data that follows starts on a fresh page (PadCodeToPageBoundary in
    elfwriter.inc); it is alignment filler, not instructions. `-S` runs AFTER
    writeELF -- deliberately, so the listing shows displacements the writer has
    already patched -- and so it would otherwise disassemble the filler and end
    the file with a `db 00` line. That trips the test-asm-hello-2 /
    test-asm-compiler-2 assertion `! grep -q "^    db "`, which exists to catch
    codegen emitting bytes the disassembler cannot decode. Exempting a trailing
    pad in the ASSERTION would blunt it for every future real case, so the
    listing stops at the pad instead: the assertion keeps meaning exactly what
    it says, and the pad is not code, so nothing true is being hidden. }
  CodePadStart : Integer;

  { Grown on demand by DataEnsure (util.inc) -- see the note there for why the
    2 MB fixed reserve was a REACHABLE ceiling and why it masked MAX_STRS.
    feature-dynamic-compiler-tables }
  Data    : array of Byte;
  DataLen      : Integer;
  DataCap      : Integer;
  SpacesOffset : Integer;  { -1 = not yet allocated; set lazily on first :width use }

  { READ-ONLY RANGES OF Data[] -- half-open [start,end), ascending, adjacent
    ones merged. Marked where the bytes are laid down (RoRangeAdd, util.inc),
    because that is the only place that KNOWS a range is never written; the
    x86-64 executable writer moves them into their own R-only PT_LOAD
    (RoLayoutPrepare, elfwriter.inc). Offsets everywhere else stay in Data[]
    coordinates: fixups resolve through DataRemap, so nothing that records an
    offset has to know the split exists.
    feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
  RoRangeStart, RoRangeEnd : array of Integer;
  RoRangeCount : Integer;
  { Where each marked block BEGAN, before the merge above erased the seams --
    ascending, one per RoRangeAdd call. A block ends at the next start inside
    its range, or at the range's end. What reads it: the ESP object writers,
    which hand a literal an `iram;` routine references back to .data
    (ObjRoKeepIramLiteralsWritable). }
  RoEntryStart : array of Integer;
  RoEntryCount : Integer;
  { CLASS RTTI THAT AN ESP OBJECT MAY STILL MOVE TO .rodata. On --emit-obj
    RoRttiWanted is false while the program is parsed, because whether any
    `iram;`/`interrupt;` routine exists (and might read a VMT with the flash
    cache off) is only known once it all has been. So the headers, VMTs and
    prop/meth/field arrays are recorded here instead, ascending as laid down,
    and ObjRoAdoptRttiCandidates adds them to the RO ranges when no such
    routine is live. Owner 2026-10-12: RAM outranks flash on ESP. }
  RttiRoCandStart, RttiRoCandEnd : array of Integer;
  RttiRoCandCount : Integer;
  { EVERY range RttiRoMark saw (VMTs, class headers, prop/meth/field arrays,
    parameter blobs), whatever the RO decision. The DCE reads it: a pointer
    from inside RTTI to a class is metadata, not a reference that can bring
    an instance into being (DceClassRoots). }
  RttiAllS, RttiAllE : array of Integer;
  RttiAllCount : Integer;
  { The Data[] spans EmitRTTI and EmitTypeInfoHeaders wrote (-1 = none).
    The first is metadata; the second is what TypeInfo(X) in code names, and
    the DCE counts a live reference to it as a reference to a class. }
  RttiSpanS, RttiSpanE, TiSpanS, TiSpanE : Integer;
  { where class ci's own property/method/field/interface tables start in Data[]
    (-1 = none); they end where the next class's start, the last one's at
    RttiBodiesEnd. The DCE reads whose table a pointer or a method slot is in. }
  UClsRttiBodyS : array[0..MAX_UCLASS-1] of Integer;
  RttiBodiesEnd : Integer;
  { DescKindSeen[k]: some record or class descriptor carries a member of
    kind k (1 string .. 7 promo, 8 a class field's management-operator
    record). A dispatch arm for a kind no descriptor carries cannot run, and
    the DCE cuts its calls (DceCutDeadKindArms). }
  DescKindSeen : array[0..8] of Boolean;
  PySigWideSeen: Boolean;   { a NilPy def of more than eight parameters has a signature }
  { ElemKindSeen[k]: ManagedElemKind answered k for some element type -- the
    baseKind every container element walk switches on (0 .. 6). }
  ElemKindSeen : array[0..7] of Boolean;
  { Ranges a writer step wants added to the RO list, ascending and outside
    every existing range; RoMergeAdded folds them in (elfwriter.inc). }
  RoAddS, RoAddE : array of Integer;
  RoAddCount : Integer;
  { Set when an output write stored fewer bytes than it was asked to (OutWrote,
    util.inc). A full disk does that silently -- syswrite returns the short
    count and nothing else happens -- so RequireOutputArtefact reads this. }
  OutWriteShort : Boolean;
  NoRoData     : Boolean;  { --no-ro-data: keep every byte in the RW segment (the A/B control) }
  RoRtti       : Boolean;  { class RTTI headers and VMTs read-only too (default on; --no-ro-rtti) -- see RoRttiWanted }
  { The writer's layout, valid only while RoSplitActive: Data[] is cut into
    alternating pieces at RoPieceOld[k], each placed at RoPieceNew[k] -- an
    offset from dataBase, so RW pieces carry the page shift that keeps the
    file compact. RoPieceOld[RoPieceCount] = DataLen is the sentinel. }
  RoSplitActive : Boolean;
  RoPieceOld, RoPieceNew : array of Integer;
  RoPieceIsRo : array of Boolean;
  { A dropped piece is an unreferenced string literal in an ESP object
    (ObjRoDropDeadStrings): zero bytes in the image, and an internal error
    if any data offset inside it is ever remapped. RoDropS/E[0..RoDropCount)
    are those literals, ascending, each inside one RO range. }
  RoPieceDrop : array of Boolean;
  RoDropS, RoDropE : array of Integer;
  RoDropCount : Integer;
  RoPieceCount : Integer;
  RoImageLen   : Integer;  { R segment length, from dataBase }
  RwFileStart  : Integer;  { first RW byte's FILE offset from the data start }
  RwFileEnd    : Integer;  { one past the last RW byte, same coordinates }
  RwVaShift    : Integer;  { VA minus file position for an RW byte (ElfSegAlign) }
  { A 32-bit word IN Data[] holding the distance from itself to another data
    item (the RTTI layout descriptors' typeRef/baseTypeRef, decoded by the
    runtime as `pos + word`). Recorded so the writer can recompute it through
    DataRemap: the read-only split moves the two ends by different amounts. }
  DataRelFixPos, DataRelFixTarget : array of Integer;
  DataRelFixCount : Integer;

  BSSSize : Integer;
  { A HOLE PUNCHED OUT OF BSS AFTER DCE -- half-open [BssDropOff, BssDropOff+BssDropLen).
    BssDropLen = 0 means no hole and every remap below is identity, which is the
    state for every target and every profile but the one case that sets it.

    The SHAPE IS BORROWED FROM RoRange*/DataRemap ABOVE, deliberately and on
    frankz-e5's reading, and the borrowed part is the invariant rather than the
    code: offsets everywhere else stay in ORIGINAL BSS coordinates and resolve
    through BssRemap, so nothing that recorded an offset has to know the hole
    exists. The alternative -- walking Syms and GlobFix after DCE and rewriting
    stored offsets in place -- was written up first and is worse in a way that
    does not show in a diff: it has to get right WHICH stored offsets are BSS
    (GlobFix packs data offsets into the same field, see SymOffIsData) and it
    acquires a dependency on nothing having captured a BSS address before the
    rewrite. A remap cannot have either bug, because it changes no stored value.

    SAFE BY CONSTRUCTION FOR SLOTS ALLOCATED AFTER THE HOLE, which is the
    non-obvious half: BSS_SIG_ALTSTK, BSS_INTBUF, XtExcSlotOff and the rest are
    allocated during CODEGEN and therefore sit ABOVE a Pascal unit global. They
    shift down with everything else, which is correct -- the hole is being
    closed, not reserved around. Verified 2026-09-22 that this is sound for
    every one of them: EmitGlobRef (emit.inc:1150) is the single funnel for a
    BSS address, the per-backend helpers go through it (EmitLoadGlobAddrRISCV32
    -> EmitGlobRef), and elfwriter.inc's `bssBase + GlobFix[i].BSSoff` is the
    only place a BSS address is formed from an offset. }
  BssDropOff : Integer;
  BssDropLen : Integer;
  DbgDataBase : Integer; { absolute address of .data, for a DWARF location on a data-resident global (see DATA_SYM_BIAS); set beside DbgBssBase by the ELF writer }

  { Grown in InternStr. MAX_STRS was 65536 and COULD NOT BE REACHED: every entry
    costs at least 40 bytes of Data (a 32-byte managed-string header plus its
    8-aligned text), so the old 2 MB MAX_DATA capped this table at ~52108 and
    `Error('string table overflow')` was a guard that could not fire. Making
    Data dynamic (feature-dynamic-compiler-tables, same ticket) is what made
    this cap real -- the identical 66000-literal input moved from `data
    overflow` to `string table overflow` -- and is why this table is converted
    immediately after it rather than whenever.
    TStrEntry holds an AnsiString, so this is the first table here whose growth
    has to carry a MANAGED field through the realloc; probed before converting
    (5000 entries, 11 regrows, every earlier string intact). }
  Strs     : array of TStrEntry;
  StrCount : Integer;
  StrCap   : Integer;
  { Dedup index over Strs, added because removing MAX_STRS turned a hard error
    into a TIME ceiling: InternStr used to linear-scan the whole table on every
    literal. Open chaining -- StrHashHead[bucket] is the newest entry in that
    bucket or -1, StrHashNext[i] the next one. Parallel to Strs and grown with
    it, so index identity is preserved and the entries keep the numbers they
    would have had; this changes only which entries get COMPARED, never which
    one wins, because dedup makes at most one entry in a bucket match.
    feature-dynamic-compiler-tables }
  StrHashHead : array of Integer;
  StrHashNext : array of Integer;
  StrNamed    : array of Boolean;   { StrIsNamed }
  StrNoteUnit : Integer;            { the unit StrNoteOn is for }
  StrNoteOn   : Boolean;
  StrHashMask : Integer;
  { C string literals as C has them: the bytes and a NUL, unaligned, one copy
    per distinct text (InternCStr). A Strs entry is a static managed-string
    handle, with 32 bytes of header and 8-byte alignment in front of the text,
    and C reads only the text. feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
  CStrText : array of AnsiString;
  CStrOff  : array of Integer;
  CStrNext : array of Integer;
  CStrHead : array of Integer;
  CStrCount : Integer;

  { `uses` edge table (bug-pascal-uses-is-transitive measurement step): one
    entry per `uses X` clause actually parsed, recorded even when X was
    already compiled by an earlier importer (dedup does not happen here — a
    warn/count pass wants every clause, not just first-loads). From/To are
    Strs[] indices (-1 = the main program, which is never a valid To). Iface
    is True when the clause sits in an INTERFACE section (or is the program's
    own top-level `uses`, semantically the same: it re-exports nothing further
    since nothing ever imports "the program"). }
  UsesEdgeFrom  : array[0..MAX_USES_EDGES-1] of Integer;
  UsesEdgeTo    : array[0..MAX_USES_EDGES-1] of Integer;
  UsesEdgeIface : array[0..MAX_USES_EDGES-1] of Boolean;
  UsesEdgeCount : Integer;
  { the edges by their From unit, newest first (UsesRankOf) }
  UsesEdgePrev  : array[0..MAX_USES_EDGES-1] of Integer;
  UsesEdgeHead  : array[0..1023] of Integer;

  { Grown by FixupEnsure (util.inc) together with FixupPCRel and FixupPicDelta.
    ALL THREE MOVE AS ONE -- they are parallel BY INDEX, which is the same rule
    the two compaction sites obey (dce.inc, and compiler.pas's DATAREF_DROP arm
    since a8bfcb695). A grow that missed one would be the same defect as a
    compaction that missed one, and it would be silent in the same way.
    MAX_FIXUPS was 131072 and is REACHABLE: 200000 short C string literals
    answer `error: fixup overflow` -- found by pushing past the string-table cap
    this ticket had just lifted. feature-dynamic-compiler-tables }
  Fixups   : array of TFixup;
  FixCount : Integer;
  FixCap   : Integer;

  GlobFix  : array of TGlobFix;
  { Parallel to GlobFix: is entry i a rip-relative displacement rather than an
    absolute address? Parallel rather than a third field on TGlobFix because
    TGlobFix is a BOOTSTRAP record -- REC_TGLOBFIX, whose field count, names,
    offsets and total size are hardcoded in symtab.inc and asserted by
    CheckBuiltinRecSize -- so a field here would have to be added twice, in the
    Pascal declaration and in the compiler's description of its own layout, and
    the two arms would have to agree for the FPC seed and for pxx alike. }
  GlobFixPCRel : array of Boolean;
  { Bytes of the instruction that FOLLOW the 4-byte displacement -- an immediate
    on a C7/81/83 form. The rip-relative correction is -(4 + this). }
  GlobFixTrail : array of Integer;
  GlobFixBase : array of Integer;   { -1, or the import's own offset when BSSoff points inside it (asm %a of &var.field) }
  { 0, or an ELF TLS site (EmitElfTlsAddr): 1 = local-exec, R_X86_64_TPOFF32 on
    `lea rax,[rax+disp32]`; 2 = initial-exec, R_X86_64_GOTTPOFF on
    `mov rax,[rip+disp32]`; 3 = an undefined weak variable's GOT slot,
    R_X86_64_REX_GOTPCRELX on `mov rax,[rip+disp32]` (EmitWeakDataGotAddr,
    not TLS, but the same channel). Parallel by index; dce.inc carries it. 4 = an executable's
    thread-local base, gs or fs by the writer (EmitTlsVarBase). }
  GlobFixTls : array of Byte;
  { an undefined weak C variable whose address an EXECUTABLE lowered as the
    constant 0 (CWeakDataIsNull). Grown on demand; CheckUndefinedExternData
    refuses one a later declaration defined. bug-c-weak-data-references-bind-locally-and-skip-the-got }
  SymWeakNulled : array of Boolean;
  { Parallel to Fixups, same reason as GlobFixPCRel: TFixup is a bootstrap
    record (REC_TFIXUP, size asserted at 16). True = the site is a 4-byte
    rip-relative displacement from a rewritten `movabs`, not an 8-byte
    absolute address. }
  FixupPCRel : array of Boolean;   { grown with Fixups itself, never alone }
  { i386 --emit-obj: how far THIS fixup sits past its body's PC anchor. SHT_REL
    has no addend field, so the addend lives in the four bytes being patched and
    must be symOffset + (fixupPos - anchorPos) for the linker's S + A - P to come
    out as (symbol - anchorValue). Kept per fixup rather than read from
    X386PicAnchor at write time, because that global holds only the CURRENT
    body's anchor and the writer runs long after every body is emitted -- the
    same reason GlobFixTrail is per site rather than a constant. Zero for every
    absolute fixup, so it is inert unless GlobFix/FixupPCRel is also set. }
  FixupPicDelta : array of Integer;   { grown with Fixups itself, never alone }
  GlobFixPicDelta : array of Integer;
  { riscv32 --emit-obj: the fixup is a `lui rd; addi rd, rd` PAIR at CodePos,
    relocated R_RISCV_HI20 + R_RISCV_LO12_I, not a 32-bit literal word
    (RvHiLoRefs). Grown and moved with Fixups / GlobFix, never alone. }
  FixupHiLo, GlobFixHiLo : array of Boolean;
  { ...and the low half is a STORE's S-type immediate (R_RISCV_LO12_S), not an
    addi/load I-type one: `lui t0, %hi; sw a0, %lo(t0)`. Only with GlobFixHiLo. }
  GlobFixLoStore : array of Boolean;
  GlobFixCount : Integer;
  GlobFixCapacity : Integer;

  { EVERY internal direct call, not just the forward ones -- see CALLFIX_BASE.
    ApplyCallFixups re-patches the lot, which is a no-op for a call whose
    displacement was already right, and the one thing that makes a body
    relocatable when it is not. }
  CallFix  : array of TCallFix;
  { `procedure B; external name 'X';` beside `procedure A; [public, alias: 'X']`:
    B is A. The link names seen with their routine, and the routines bound to one.
    bug-p-an-external-name-that-is-a-public-alias-is-asked-of-the-loader }
  { {$linklib X}: the libraries an `external;` without a library is looked up
    in, with the source file that names them
    bug-p-linklib-is-ignored-and-external-asks-for-a-library-without-a-name }
  LinkLibCount : Integer;
  LinkLibName  : array of AnsiString;
  LinkLibSrc   : array of Integer;
  PubAliasCount : Integer;
  PubAliasSym, PubAliasRoutine : array of AnsiString;
  PubBindCount : Integer;
  PubBindName, PubBindTarget : array of AnsiString;
  PubBindUnit : array of Integer;
  { …and WHICH BODY each site was bound to. Parallel to CallFix (a separate
    array rather than a third field, so ProcAddrFix/IramCallFix — both static,
    both MAX_CALLFIX-sized, neither needing this — do not grow by a third).
    -1 means "the callee had no body yet, resolve from Procs[ProcIdx].BodyAddr".
    Anything else is the address the call was ALREADY emitted against, and it
    has to be remembered because Procs[].BodyAddr is not immutable: a C file
    with two same-named file-scope statics compiles both and the later body
    overwrites the row. Re-resolving every site from the row then re-aimed the
    FIRST function's callers at the SECOND body — which is how
    test/cstatic_same_module_dup.c went from "2 11" to "11 11" the moment
    already-resolved calls started being recorded here for DCE's sake. }
  CallFixTarget : array of Integer;
  { …and HOW WIDE the site's reserved slot is. Parallel to CallFix for the same
    reason CallFixTarget is. -1 is the ordinary three-byte slot and CodePos
    points at the CALLn to patch; anything else is a reserved LONG call under
    --xtensa-long-calls, CodePos points at its 32-bit .text-offset literal, and
    the patch is Patch32(CodePos, target - anchor). Only xtensa ever sets it. }
  CallFixAnchor : array of Integer;
  CallFixCount : Integer;
  CallFixCapacity : Integer;

  { Code->code references to a fixed code OFFSET rather than to a proc: stub
    calls and the entry jump. CodeRefPos is the offset of the SLOT;
    CodeRefTarget is the absolute code offset it names. Recorded by
    RecordCodeRef at the point of emission.

    NOT "rel32", which is what this comment said until 2026-09-18: that is the
    x86-64 SPELLING of the slot, and reading it as the definition is exactly
    what made DCE write a raw displacement over a riscv32 JAL. On x86-64 the
    slot is the 4-byte displacement field of a call/jmp; on riscv32 it is a
    TWO-WORD branch slot; on arm32/aarch64 a single branch word. PatchCodeRefSlot
    (ir_codegen.inc) owns the spelling and is the only thing that should know it.

    CodeRefLink is the LINK REGISTER the slot writes -- riscv32's JAL and JALR
    carry it in rd, so a re-patch that does not know it turns a call into a
    plain jump and the callee returns to whatever ra last held. Zero (x0 =
    reg_zero) on every target that has no such field and for a slot that is a
    jump rather than a call; the entry jump is the latter. }
  CodeRefPos    : array of Integer;
  CodeRefTarget : array of Integer;
  CodeRefLink   : array of Integer;
  { CodeRefAnchor -- xtensa only, and it is what makes that slot re-aimable.
    Xtensa has no PC-relative branch wide enough for an arbitrary code offset,
    so the long form leaves the whole displacement in a LITERAL, measured from
    an anchor PC that CALL0 deposits in a0. Re-aiming such a slot means
    rewriting the literal as `target - anchor`, and BOTH move when DCE compacts,
    so the anchor is a code offset that must be remapped exactly like the site.

    THREE STATES, and the third one is a guard rather than a value:
      >= 0                a long slot; patch the literal at CodeRefPos
      CODEREF_ANCHOR_J    a short xtensa `j`, re-encoded in place
      -1                  no anchor recorded

    -1 reaching the xtensa patcher is an ERROR, not a default. Every xtensa
    code->code slot is one of the two forms above; a third would otherwise be
    silently re-encoded as a `j`, which for a CALL site means the callee never
    returns to its caller -- a wrong answer with no crash at the patch site. A
    slot nobody taught the patcher about should say so.

    PARALLEL BY INDEX, LIKE EVERY OTHER COLUMN HERE, AND THAT IS A HAZARD WITH A
    DATED PRECEDENT: dce.inc's CallFix compaction dropped CallFixAnchor for
    exactly this reason until 2026-09-18, as the GlobFix one did before it.
    Anything added here must be compacted in DceRun's CodeRef loop too. }
  CodeRefAnchor : array of Integer;
  CodeRefCount  : Integer;
  CodeRefCapacity : Integer;

  { Procs an ENTRY STUB reaches by a hand-patched call rather than through
    CallFix. There is no edge to find: the C frontend emits its stub before
    `main` has a Procs[] row at all, patches the displacement afterwards with
    PatchEntryStubCall, and nothing in the graph ever says the stub called anything.
    A reachability pass reading only CallFix therefore concludes a C program's
    `main` is unreachable and deletes it -- measured, 43 of 792 bodies live and
    a SIGSEGV. Registered by RecordEntryRoot at the patch point, so a future
    hand-patched stub gets this without anyone remembering the rule.
    bug-a-dce-on-a-c-program-drops-main-because-nothing-roots-the-c-entry-path }
  EntryRootProc : array of Integer;
  EntryRootCount : Integer;
  EntryRootCapacity : Integer;

  { xtensa long entry jump: the code offset a0 holds after the entry stub's
    `call0`, i.e. the runtime PC anchor the entry literal is measured FROM.
    -1 = the short 3-byte `j` was emitted and jmpPatch is a `j` to patch.
    Two numbers are needed at patch time (the literal's position and the
    anchor) and PatchProgramEntryJump is handed only the first, so the second
    rides here rather than widening a signature every backend shares.
    bug-a-xtensa-entry-jump-cannot-reach-a-main-body-past-128kb }
  XtEntryPcAnchor : Integer;

  { Code offset of the bare xtensa exception vector table, or -1 if this image
    has no `interrupt;` routine and therefore emits none. Set by
    EmitBareVectorTableAfterDce -- after DceRun, which is the last thing that
    moves code, so the offset is final the moment it is written. Read once
    afterwards, by the ELF writer, which patches the install's data word with
    it and asserts its alignment. }
  BareVecTableAt : Integer;

  { Data offset of the word the VECBASE install reads, or -1. The install is
    emitted while parsing (it is part of the main body) but the table's address
    is not known until after DCE has finished moving code, so the two are
    joined through a DATA word rather than a code offset: data does not move
    under DCE, and the writer patches the word once the final layout exists. }
  BareVecBaseDataOff : Integer;

  { The one `interrupt;` routine this bare image installs, or -1. Recorded when
    the install is emitted so the ELF writer can assert what it needs to assert
    about the handler's FINAL address -- on riscv32 that address goes into
    mtvec, whose low two bits are a MODE field, so a body that is not 4-aligned
    installs a different mode at a different address and nothing says so. }
  BareIsrProcIdx : Integer;

  { --- reachability-gated dead-code elimination (dce.inc) --------------------
    Sized by MAX_PROCS: one entry per emitted routine, never per instruction. }
  DceEnabled    : Boolean;   { --dce: drop unreachable routine bodies }
  DceReport     : Boolean;   { --dce-report: print what it found (implies --dce) }
  DceWhyReport  : Boolean;   { --dce-why: print WHY each live body lived }
  DceWhyFilter  : AnsiString;{ --dce-why=<substr>: name those bodies too, not just the biggest }
  { --dce-cost=<substr>: what the VMT/RTTI slots of the named methods actually
    COST, as a differential -- the live total with those slots withheld,
    subtracted from the real live total.

    IT IS NOT A SUBTREE SUM, AND THE DIFFERENCE IS THE ENTIRE POINT. Measured
    2026-09-22 on examples/esp32/nilpy-c3: the `vmt/rtti slot` bucket is
    174,350 B, and `main` IS IN IT -- `--dce-why=main` answers
    `8289B main <- [vmt/rtti slot]`. A sum over what a slot reaches counts every
    body once per root that reaches it, so it charges a slot for bodies the
    entry point holds anyway, and there is no arrangement of sums that does not.
    A differential charges it for exactly the bodies that stop being live, and
    answers ZERO for a slot whose whole reach is held elsewhere -- which is the
    true answer and the one a sum cannot express.

    Attribution in the --dce-why table is FIRST-reason, so the bucket totals are
    not upper bounds on a saving in either direction. This is the instrument for
    that question; the table is not.
    feature-a-unreferenced-class-rtti-keeps-every-method-alive }
  DceCostFilter : AnsiString;
  DceCostBytes  : Integer;   { live bytes with the named slots withheld }
  DceCostBodies : Integer;   { live bodies, likewise }
  DceOff        : Boolean;   { --no-dce: keep every body even at -O3 }
  { --dce-reach-from=<name>: walk the call graph FORWARD from one named body
    and print what it can reach. Every other DCE query runs BACKWARD -- from a
    live body up to the root that kept it -- which answers "why is this in the
    image" and cannot answer "what can this one call".

    THE QUESTION IT EXISTS FOR is the ISR restriction: a def handed to an
    interrupt must not reach the allocator. `--dce-why=PXXAlloc` cannot decide
    that, because PXXAlloc is live in EVERY image -- PXXStrLoadFile is called
    from unowned code and is therefore a root, so `x = 1` keeps the allocator
    alive too. Measured 2026-09-21, six programs across both frontends, all
    identical. An instrument that answers the same thing for the empty program
    cannot clear anything.

    DIRECT CALLS ONLY, AND THAT IS WHY IT PRINTS A SET AND NOT A VERDICT.
    CallFix holds every internal DIRECT call; an indirect call (@proc through a
    variable, a vmt/rtti slot) is not an edge here at all -- DCE treats those
    sites as conservative ROOTS, which is correct for keeping bodies and is
    silent for a forward walk. So an absent name means "no DIRECT path", never
    "cannot reach", and a caller that turns this into a safety guard must
    refuse on the presence of an indirect call rather than read a clean walk as
    proof. Naming the output a reachable SET rather than a yes/no is what keeps
    that distinction in front of whoever reads it. }
  DceReachFrom  : AnsiString;
  DceLive       : array of Boolean;
  { Whether DceLive actually MEANS anything, i.e. DceRun got far enough to
    finish marking. The native twin of WasmDceActive, and it exists because
    `DceEnabled` answers a DIFFERENT question: it is the OPTION, and DceRun
    opts out at runtime for six further reasons (-g, --shared, an unwired
    frontend, an .asm entry override...) long after the option said yes.

    DceLive is SetLength'd in symtab.inc beside every other per-proc array, so
    after an opt-out it is allocated, sized and ALL FALSE -- which reads as
    "every proc is dead" to anything that consults it. A reader guarding on
    `procIdx >= Length(DceLive)` is therefore not protected at all; that test
    only ever fires when the array was never sized, which does not happen.
    Measured 2026-09-23: `-g` on a bare ESP profile dropped the 64 KiB heap
    arena on exactly this reading, while -g had also turned the pass off, so
    the code that reads the arena was still emitted -- and BssRemap refused the
    live reference into the dropped region. Consult THIS before DceLive.
    bug-s-dwarf-g-on-a-bare-esp-profile-drops-the-heap-arena-it-still-references }
  DceLiveValid  : Boolean;
  { WHY a body is live: the FIRST thing that reached it, and through whom.
    `--dce-report` answers which bodies DIED; nothing answered this, and
    without it every size question about a big image is guesswork
    (bug-a-a-static-nilpy-program-links-the-runtime-eval-interpreter measured
    624,684 B of a runtime eval() the program never calls, with no way to ask
    what holds it).

    DceWhy[p] is one of the DCE_WHY_* codes below; DceVia[p] is the proc that
    marked p (a caller, for DCE_WHY_CALL) or -1 when p is a root. Following
    DceVia to -1 is the CHAIN -- a root KIND alone names a category, not a
    mechanism.

    FIRST, not only: a body reachable four ways records the way that reached it
    first, which is a property of the mark order and not of the program. So
    this says why the PASS kept a body; it does not say the program can reach
    it, and a report that blurs those two decides nothing. }
  DceWhy        : array of Integer;
  DceVia        : array of Integer;
  DceWhyNow     : Integer;   { what DceMark should record for the next mark }
  DceViaNow     : Integer;
  DceWork       : array of Integer;   { mark worklist }
  DceWorkCount  : Integer;
  DceOrder      : array of Integer;   { bodied procs, sorted by BodyAddr }
  DceOrderCount : Integer;
  DceLimit      : array of Integer;   { next body's start, per DceOrder slot }
  DceRemStart   : array of Integer;   { removed code ranges, ascending, disjoint }
  DceRemEnd     : array of Integer;
  DceRemDrop    : array of Integer;   { bytes removed before range i }
  DceRemCount   : Integer;
  { Distinct code offsets that something jumps or calls WITHOUT naming a proc --
    the runtime stubs and the entry jump, gathered from CodeRefTarget. A range
    holding one of these is never removed, whoever emitted it: that is what
    keeps the pass safe against a stub kind nobody remembered to list here. }
  DceStubTgt    : array[0..MAX_DCE_STUBS-1] of Integer;
  DceStubCount  : Integer;
  { The call graph, materialised by counting sort: DceCallOwner is the proc that
    contains each CallFix site (-1 = the always-live region), DceEdgeTo holds the
    callees grouped by caller, and DceEdgeHead[p] is the END of p's group (p-1's
    is its start) -- the standard counting-sort layout read backwards instead of
    shifting the array. }
  DceCallOwner  : array of Integer;
  DceEdgeTo     : array of Integer;
  DceEdgeHead   : array of Integer;
  { The body owning each ProcAddrFix SITE, computed once: an @proc inside a
    live body is an edge, and only an @proc no body owns is a root. }
  DceProcAddrOwner : array of Integer;
  { CONDITIONAL ROOTS (DceCondRoots in dce.inc). An @Full taken in unowned
    code roots Full only once the witness body is live; otherwise the site is
    re-aimed at Lite. Per ProcAddrFix: -1 = an ordinary site, -2 = a
    conditional site not yet decided, >= 0 = re-aimed at that proc. }
  DceProcAddrLite  : array of Integer;
  DceCondFull, DceCondLite : array[0..1] of Integer;
  DceCondMark, DceCondN    : Integer;

  { @proc: code-side `mov rax, imm64` placeholders patched at finalize with the
    absolute runtime address of an internal proc (entry + BodyAddr). }
  ProcAddrFix : array[0..MAX_CALLFIX-1] of TCallFix;
  { i386 --emit-obj: `mov eax, @proc` became `lea eax,[anchor+disp32]`. Same
    meaning as DynCallPCRel/DynCallPicDelta, for the .text-symbol fixups. }
  ProcAddrPCRel    : array[0..MAX_CALLFIX-1] of Boolean;
  ProcAddrPicDelta : array[0..MAX_CALLFIX-1] of Integer;
  ProcAddrFixCount : Integer;
  { Cross-section internal calls (a flash<->iram pair). The call is emitted as an
    indirect load of a 32-bit literal slot (like an external call); the literal
    at CodePos is relocated R_*_32 against the target proc's own local symbol so
    the linker fills the final absolute address. }
  IramCallFix : array[0..MAX_CALLFIX-1] of TCallFix;
  IramCallFixCount : Integer;

  { Syms + the ~30 parallel Sym* arrays are DYNAMIC (grown by EnsureSymCapacity at
    the Alloc* chokepoints). Indexed by symbol id; no @Syms[i] is held across a grow
    (audited), so realloc is safe. Was array[0..MAX_SYMS-1] (131072). }
  Syms      : array of TSymbol;
  SymCaseSensitive : array of Boolean; { match this symbol name case-sensitively }
  SymUnitIdx : array of Integer; { Strs[] unit name, or -1 for main/local compiler-generated symbols }
  SymDeclImpl : array of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  SymDynDepth : array of Integer; { dynamic-array nesting: 0=not dynamic, 1=array of T, 2=array of array of T, ... }
  { `parallel for` capture support: for a var/param declared with a SINGLE named
    type (`x: TGrid`), the type NAME's TokChars span (0 = anonymous/unnamed type).
    Lets ParseParallelFor emit a `capj: ^TGrid` accessor for a non-scalar capture.
    Reset to 0 in EVERY Alloc* (recycled slots would else leak a stale name);
    set only in ParseVarSection. }
  SymDeclTypeNOff : array of Integer;
  SymDeclTypeNLen : array of Integer;
  SymElemDynDepth : array of Integer; { for a FIXED array whose ELEMENT is itself a dynamic array (`array[..] of TDynAlias`): the element's dyn depth (0 = element not dynamic). Element base type/rec live in ElemType/ElemRecName; each slot is pointer-sized. }
  SymDynElemRowLen : array of Integer; { for a depth-1 DYNAMIC array (or open-array param) whose ELEMENT is a named FIXED array (`array of T`, T = array[lo..hi] of Base): elements per row (flattened). 0 = scalar element. d[i]'s stride = RowLen*base size; d[i][j] indexes within the row. }
  SymDynElemRowLo  : array of Integer; { the row's low bound (T's lo) for normalising d[i][j]'s inner index. Only meaningful when SymDynElemRowLen > 0 and the row is 1-D. }
  SymDynElemRowAi  : array of Integer; { the row's ArrType row PLUS ONE when it has two or more dimensions (`array of array[0..1,0..2] of T`), else 0: SymDynElemRowLen is then the flat count, SymDynElemRowLo 0, and d[i] indexes as that array type does (NodeArrShape). }
  SymFixedArrParam : array of Boolean; { a PARAMETER of a fixed array type (`a: T5`): ArrLen and ConstVal are its real length and low bound. An open-array parameter's ArrLen is a placeholder, so only this says which it is }
  SymGenSlot  : array of Integer; { stackless generator: persistent-slot index for a local that must survive yields; -1 = not persisted }
  GenForInInstSeq: Integer;      { uniquifier for the `$slgen.<gpi>.<n>` instance locals (ParseForInGeneratorAST) }
  SymIsExcBinder : array of Boolean; { NilPy `except C as e` binder. Its reference is BORROWED from the in-flight exception and only becomes OWNED when the handler completes normally, so the UNWIND LANDING PAD -- which runs exactly when it did not -- must not release it. See SymSkipScopeExitRelease. }
  SymProcSig  : array of Integer; { procedural-type var/param: signature proc index (Procs[] entry, BodyAddr=-1) for indirect-call marshalling; -1 = not a proc-typed value }
  SymElemProcSig : array of Integer; { array-of-proctype var: signature proc index of the ELEMENT proc type, for an indexed indirect call `arr[i](args)`; -1 = element not proc-typed }
  SymSetEnumId : array of Integer; { set var: element enum type index for `set of TEnum`, else -1. Drives `for e in set` range }
  SymSemId : array of Integer; { THIS VAR'S OWN semantic identity, else SEM_NONE — the enum it is a member of, or the width of the sized boolean it is. Was SymEnumId, holding an enum index; enum SemIds are numerically unchanged, so a reader still asking `>= 0` keeps meaning "is an enum" and is correct. Set at decl sites (NOT inside AllocVar — LastTypeSemId may be stale there); drives enum-identity diagnostics, the logical/bitwise split on `not`, and boolean rendering. Its subject is the VALUE: an array var's element identity is SymElemEnumId's job, never this one. }
  SymAliasIdx : array of Integer; { the alias row a var/param was DECLARED THROUGH, else -1. Not the same question as its TypeKind: `var x: TMyB` and `var b: byte` are both tyByte and only this says which name was written. Stamped at the declaration sites from LastTypeAlias, the way SymSemId is stamped from LastTypeSemId and for the same reason -- NOT inside AllocVar, where the LastType* channel may be stale. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  SymElemEnumId : array of Integer; { ARRAY var whose ELEMENT is an enum: that enum type index, else -1. An array symbol's TypeKind IS its element kind, so an enum element leaves TypeKind=tyInteger and SymSemId would be the wrong slot to reuse — every reader of SymSemId means "this VALUE is an enum", which an array is not. Set at the array decl sites beside SymSemId's scalar arm; drives `WriteLn(a[i])` printing the member name. }
  SymSetElemTk : array of Integer; { set var: element TTypeKind ordinal (tyChar/tyInteger/enum-as-integer), else 0 }
  { The element SUBRANGE bounds of `set of 1..10`. SymSetElemTk answers the
    element KIND and SymSetEnumId the enum identity, which between them cover
    `set of Byte` and `set of TE` — an anonymous subrange element collapses to
    tyInteger and its bounds were simply dropped, so Low/High could not answer
    the one shape whose bounds are written down in the source.
    Hi < Lo means "no subrange recorded"; init is 0 / -1.
    bug-p-low-and-high-of-a-set-do-not-answer-the-element-bounds }
  SymSetElemLo : array of Int64;
  SymSetElemHi : array of Int64;
  SymStrCap : array of Integer; { see decl below }
  SymFileElemTk : array of Integer;  { the element TTypeKind ordinal of a `file of T` symbol, 0 = none. The twin of SymFileRecSize beside it — see LastTypeFileElemTk for why a width alone is not enough. }
  SymFileRecSize : array of Integer; { this symbol was declared `file of T` (or untyped `file`): T's width in bytes, 0 = not a file variable. A PARALLEL ARRAY, not a TSymbol field (project_tsymbol_field_landmine). Read at the `Assign(f, name)` call to stamp f.RecSize once, which is the only place the compiler has to know it -- every later Seek/FilePos/FileSize reads the record. feature-pascal-typed-and-untyped-files }
  SymPtrElemStrTk : array of Integer; { pointer SYMBOL whose pointee is a managed string: the pointee's element width ord; 0 = not one. Distinct from SymStrElemTk, which is the width of the string the symbol IS (or its array's elements); this is the width of the string it POINTS AT. `Length(p^)` and `p^[i]` read it. }
  SymStrElemTk : array of Integer; { managed-STRING element width, as a TTypeKind ordinal; 0 = unset (read as tyChar). Double duty exactly as SymStrCap above, disambiguated by IsArray: for an `array of WideString` it is the ELEMENTS' width, because Syms[].ElemType is occupied by the array's own element kind (tyAnsiString) and cannot also hold the level below it. A scalar wide string keeps its width in Syms[].ElemType, which for a string genuinely IS its element. feature-unicodestring-model }
  SymIsSub : array of Boolean; { symbol declared via a named SUBRANGE type (T = lo..hi): {$R+} checks stores against SymSubLo/Hi. BSS-false default = unchecked (feature-pascal-range-checks-r-plus). }
  SymSubLo : array of Int64;
  SymSubHi : array of Int64; { frozen fixed-string capacity (max chars) for tyFixedString/tyShortString slots; 0 = use the kind default (DEFAULT_STR_CAP) }
  SymPtrDepth : array of Integer; { typed pointer depth: P^^ / char** = 2. 0 = unknown/not a pointer. }
  { NilPy FRAME CELL: for a local (or parameter) that some nested def declares
    `nonlocal`, the index of a hidden pointer symbol holding the ONE shared
    heap cell; -1 = not a cell. The name's own slot is then unused — every read
    and every write goes through `hidden^`, which is what makes the enclosing
    frame and every closure over it see one storage, as CPython's cell does
    (bug-nilpy-an-escaped-nonlocal-cell-is-not-shared-with-the-enclosing-frame).
    The symbol keeps its LOGICAL TypeKind so everything that asks what the name
    holds still gets the right answer; only the access shape changes. }
  SymCellPtr : array of Integer;
  SymPtrBaseTk : array of Integer; { typed pointer ultimate base TTypeKind ordinal, tyUnknown if unset. }
  SymPtrBaseRec : array of Integer; { typed pointer ultimate base record id, REC_NONE if unset. }
  SymPtrElemArrLen : array of Integer; { pointer-to-array — C's `elem (*p)[N]` and Pascal's `PFixed = ^TFixed`, one slot for one concept: the pointee is a fixed array of N; row length N (elem stride = PtrElemTk size). 0 = pointee is not an array. Drives `p[i][j]` flatten (i*N+j). For a multi-dim pointee (`elem (*p)[A][B]`) this holds the FLATTENED product A*B (p+1 stride) and SymPtrElemNDims/SymArrDimSpan carry the per-dim shape for multi-subscript indexing. }
  SymPtrElemDynDepth : array of Integer; { `PDyn = ^TDyn` where TDyn is a named DYNAMIC-array type: the pointee's `array of` nesting (1 for `array of T`), else 0. A dyn pointee has no compile-time extent -- SymPtrElemArrLen stays 0 for it -- so this is the slot that says `p^` is a dyn-array VALUE at all, and it is what lets NodeDynDepth answer for an AN_DEREF. bug-p-length-of-a-pointer-to-a-dynamic-array-answers-one }
  SymPtrElemAlias  : array of Integer; { ...and the POINTEE's own pointer alias, when the pointee is one (`pp: TPP` where `TPP = ^TP`): that alias index, else -1. The symbol-side mirror of AliasPtrElemAlias, and what lets NodePtrAlias answer for `pp^` -- an AN_DEREF has no symbol of its own, so the chain has to be walked one link at a time. }
  SymPtrElemArrAi  : array of Integer; { the pointee's ArrType ROW, when the pointee is a named array type (fixed or dynamic) -- else -1. The row the five SymPtrElem* copies above were derived FROM, kept beside them because a copy cannot answer a question nobody thought to copy: the per-dimension shape of an ARRAY-OF-POINTER's element pointee has nowhere to live, since SetPtrElemArrayInfo parks the pointee's dims in SymArrDimLo/Span and on an ARRAY symbol those slots already describe the array's OWN dimensions. One integer, no collision, and it is what DerefPtrElemArrAi answers with for a plain identifier and for `ap[0]^` alike. bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
  SymPtrElemNDims  : array of Integer; { C pointer-to-multidim-array `elem (*p)[A][B]..`: number of pointee array dims (0 or 1 = single-dim / scalar-pointee, uses SymPtrElemArrLen only). >1 -> the dim spans live in SymArrDimSpan[idx*MAX_ARR_DIMS + d] (a pointer symbol has SymArrNDims=0, so those slots are otherwise unused). Drives the >2-subscript `p[i][j][k]` flatten. }
  SymCVla : array of Integer; { C `T a[n][m]` with a bound known only at run time -- the symbol is a plain T*, this is its row in CVlaRank/CVlaDim, 0 = none. feature-c-a-multi-dimensional-variable-length-array }
  CVlaRank : array of Integer;   { the dimensions behind the first }
  CVlaUpSym : array of Integer;  { a hidden pointer CVlaTemp made ... }
  CVlaUpFrom : array of Integer; { ... and the pointer whose element it is, for `&a[i]` }
  CTypeRowRank : Integer;        { `T (*p)[n]..` with run-time bounds: how many, }
  CTypeRowPos : array[0..MAX_ARR_DIMS-1] of Integer;  { and the token before each }
  CTypeRowInParam : Boolean;     { such a declarator may name a parameter }
  CVlaDim  : array of Integer;   { at [row * MAX_ARR_DIMS + k]: the hidden local with that bound }
  CVlaCount: Integer;
  SymPtrArrElemPteTk : array of Integer; { a pointer to an array OF POINTERS (`short *(*q)[16]`, `T *q` over `typedef short *T[16]`, and the depth-2 `**` forms): the ELEMENT's own pointee type (short), else 0. Nothing else carries it: the pointee and the base are both `pointer` there, so `*(*q)[5]` loaded 8 bytes. bug-c-an-element-of-a-pointer-to-an-array-of-pointers-has-no-pointee-type }
  SymPtrElemStrCap : array of Integer; { THE FROZEN CAPACITY N BEHIND A POINTER, in either of the two shapes that have one: the ELEMENT's N for a pointer-to-array (`PA = ^array[0..3] of string[7]`), and the POINTEE's own N for a direct `PStr = ^string[8]`. 0 = unset. The two are disjoint -- a pointer is to an array or to a string, never both -- so they share one slot deliberately rather than growing a third convention for "the N behind a pointer" (two is a smell, three is a design flaw). Both are filled by SetPtrElemArrayInfo, which is the one procedure all four allocators call. SymStrCap is the capacity of the string the symbol IS and stays 0 on a pointer, so nothing else carried it -- and the index path needs it for the per-element SLOT STRIDE, which is the whole of why `p^[1]` on such an array read a byte at the wrong offset and printed empty. Filled from ArrTypeElemStrCap by SetPtrElemArrayInfo. bug-a-indexing-through-a-pointer-to-an-array-is-wrong-for-several-element-kinds }
  { 2-D fixed array flattened to 1-D storage: m[i,j] / m[i][j] index as
    (i-lo1)*span2 + (j-lo2). Default False/0 (single-dimension array). }
  { N-D fixed array flattened to 1-D storage; element [i0..iN-1] linearises to
    Horner( (i_d - lo_d) over span_d ). NDims=0 means single-dimension. Per-dim
    lo/span live in flat side tables indexed [sym*MAX_ARR_DIMS + d]. }
  SymArrNDims  : array of Integer;
  SymArrAi     : array of Integer; { array VARIABLE declared through a NAMED array type: that ArrType row PLUS ONE, 0 = none. A symbol otherwise records an array's SHAPE (element kind, dyn depth, bounds) and not its IDENTITY, and shape is the wrong key for a helper: `TA = array of LongInt` and `TB = array of LongInt` are the same shape and a `record helper for TA` must not attach to a TB. Written only at the two var-declaration Alloc*Array sites, from VDArrAi -- params, record fields and the C frontend leave it 0, which is the same scoping SymArrIdxTk beside it documents. bug-p-self-in-a-record-helper-for-a-dynamic-array-types-as-integer }
  SymArrIdxTk  : array of Integer; { array VARIABLE: the INDEX type of dimension 0, as Ord(TTypeKind); same convention as ArrTypeIdxTk -- 0 means nothing recorded, i.e. a plain Integer index. Written only at the var-declaration AllocArray site (from VDIdxTk), so params, record fields and the C frontend leave it 0 and keep their previous answer. }
  SymArrIdxEnumId : array of Integer; { the enum type index when SymArrIdxTk is Ord(tyInteger). Guarded exactly like ArrTypeIdxEnumId: 0 is a real enum id, so the tk is the only thing that says whether this slot means anything. }
  SymArrDimLo  : array of Integer;
  SymArrDimSpan: array of Integer;
  SymRTTIOff  : array of Integer; { Data[] offset of layout RTTI descriptor, -1 if none }
  SymStaticLocal     : array of Boolean; { routine-LOCAL typed const: BSS storage (FPC's local typed consts are static and persist across calls) while staying block-scoped for lookup; exempt from the decl-order gate, which only makes sense for file-scope globals }
  SymIsOverlay       : array of Boolean; { declared `absolute`: the storage is another symbol's, which sets it up and releases it }
  SymConstCast       : array of Byte;    { an untyped constant whose whole value is one cast, `const A = Word(1)`: Ord of the cast's kind, which a use of the name has; 0 = none }
  SymAbsAliased      : array of Boolean; { this symbol's STORAGE is named by a second symbol index -- set on BOTH sides of an `absolute` overlay. The only alias in the language that takes no address, so the IR_LEA/IR_SLOTADDR scan every residency/inlining guard runs cannot see it; SymSlotEscapes is the one predicate that asks both halves (bug-a-an-absolute-overlay-of-a-by-value-parameter-is-lost). Slots are RECYCLED by SymRollbackTo, so every Alloc* clears it. }
  SymNestedWrites : array of Boolean; { Nil Python: a nested def writes this local through a by-ref `nonlocal` capture, so any call may change it (PyOrdNote) }
  SymIsHiddenArgTemp : array of Boolean; { compiler-synthesised owning managed local created during IR lowering (materialised managed-string call argument, or an `array of const` TVarRec dyn-array temp); allocated after the parser's prologue zero-init pass, so codegen nil-inits it before the body }
  SymHeldBox : array of Integer; { Nil Python: 0 = nothing; 1 = a temp released when its statement ends (PyHoldGenValue); n + 2 = ...and the variant temp n an untyped parameter's argument boxed it in goes with it }
  SymIsCtorResultTemp : array of Boolean; { the CONDUIT local a NilPy construction is lowered through (`inst := PXXObjAlloc(size)`, VMT stamp, ctor call, then LOAD_SYM as the expression's value). It holds the construction's rc=1 for whoever consumes the expression and never releases it, so a load of it is an OWNED reference and a slot storing it must MOVE, not retain -- which is what IRNodeOwnsManagedObj asks. Without the flag the spill hides the construction from every consumer: the AST-level arms see AN_CALL and are right, the IR-level variant store sees IR_LOAD_SYM and retained a second time (feature-nilpy-object-reclamation). }
  SymBlockId : array of Integer;
  SymDeclTok : array of Integer; { token index where a global var was declared (decl-order gating); 0 = unstamped/always-visible }
  { feature-a-typeref-migrate-consumers lane 1 (see devdocs/dev/type-identity-as-substrate.md).
    ONE TTypeRef per symbol, mirroring TypeKind/RecName/ElemType/ElemRecName/
    IsArray+ArrLen/PtrElemTk/PtrElemRec/SymProcSig/SymDynDepth. A PARALLEL ARRAY,
    NOT a new TSymbol field: adding a field directly to TSymbol breaks the
    self-hosting bootstrap (confirmed by measurement 2026-08-01 — a single new
    TSymbol field, written through an indexed helper proc call from exactly one
    Alloc* site, reproducibly corrupts the self-built binary's own symbol table
    during its very first AddConst; writing an EXISTING field the same way is
    fine, so the break is specific to a newly-declared TSymbol field, not the
    call pattern. Matches the older project_tsymbol_field_landmine finding).
    Kept in sync by SymSyncTypeRef at every site that writes the old fields it
    covers. ADDITIVE ONLY: nothing reads SymTR yet. }
  SymTR : array of TTypeRef;
  SymCount  : Integer;
  { Symbols below this index are the compiler's predefined System consts
    (MaxInt, StdErr, ...), set in compiler.pas right after they are added. A
    routine the program declares shadows them; see the const-call refusal in
    ParseFactorCore. }
  SysConstSymTop : Integer;
  { where the main program's own declarations start in the tables of symbols,
    routines, string and set constants (DeclVisibleSect); 0 = not there yet }
  ProgOwnSym, ProgOwnProc, ProgOwnStrConst, ProgOwnSetConst : Integer;
  SymCapacity : Integer;   { allocated length of the dynamic Syms/Sym* parallel arrays (grown by EnsureSymCapacity) }
  FrameSize : Integer;

  Procs     : array of TProc;   { grown by EnsureProcCapacity (about 3 KB an entry: a fixed MAX_PROCS table was 190 MB of BSS, over NetBSD's 256 MB default data limit). feature-a-procs-and-its-parallel-tables-grow-on-demand }
  { FindProc hash index (perf-compiler-hotspots-algorithmic): buckets keyed on
    the case-FOLDED name so exact and case-insensitive candidates share one
    chain. Chains are FIFO (= registration order), so every walker keeps the
    linear scan's first-match / overload-order semantics exactly. Procs are
    append-only (ProcCount never rolls back), so there is no unlink path. }
  ProcHashHead : array[0..PROC_HASH_SIZE-1] of Integer;
  ProcHashTail : array[0..PROC_HASH_SIZE-1] of Integer;
  ProcHashNext : array of Integer;
  { FindSym hash index: same folded-name bucketing, but chains are NEWEST-
    FIRST (head = most recent) because FindSym scans innermost-scope-out —
    walking head->older is exactly the linear `downto` order. Scope exits
    truncate SymCount; SymRollbackTo pops the removed range off the chain
    heads (descending idx = each is its bucket's current head), so chains
    never hold dead indices. }
  SymHashHead : array[0..SYM_HASH_SIZE-1] of Integer;
  SymHashPrev : array of Integer;   { next-older same-bucket idx }
  SymHashBkt  : array of Integer;   { the bucket the slot was FILED in, which
                                      is not always the one its CURRENT name
                                      hashes to -- see SymHashInsert }
  ProcOverloadDirective : array of Boolean;
  ProcFlexColumn : array of Boolean; { `flexcolumn` directive: call args accept write-style `:width[:decimals]` modifiers; each value arg expands to three actuals (value, width, decimals; defaults 0 / -1), so the routine declares (v; w, d) triples. }
  ProcCount : Integer;
  ProcCapacity : Integer;   { allocated length of the parallel Proc*/ProcParam* tables — see EnsureProcCapacity }
  CurProc   : Integer;   { -1 = main }
  { i386 callee-saved spill slots (ebx/esi/edi), base frame offset per active
    routine. A LIFO, not a scalar: prologue emission NESTS (measured depth 2 on
    test_zig_advanced.zig), so a single global would make an outer routine's
    epilogue reload an inner routine's slots.
    bug-a-i386-clobbers-ebx-across-a-cdecl-exported-function
    arm32 uses the SAME LIFO for its r4-r10 spill -- one concept, the psABI's
    callee-saved set, and one stack of its per-routine save areas.
    bug-a-arm32-clobbers-r4-r10-across-a-callback-from-c }
  I386CsSaveOff : array[0..I386_CS_SAVE_MAX - 1] of Integer;
  I386CsSaveTop : Integer;
  { i386 regparm C, -O1+: the body's register words were stored into frame
    slots by the prologue (I386ParamsToFrame), not pushed back under the
    return address, so its returns pop nothing. By proc index. }
  I386PInFrame : array of Boolean;
  { every begin..end of the compilation gets an id (lazy var scoping); the
    compiler itself passed 32767 on 2026-12-09 }
  BlockParent: array[0..MAX_BLOCK_IDS] of Integer;
  BlockCount: Integer;
  CurBlockId: Integer;
  ProcExternal : array of Boolean;
  { `weakexternal` rather than `external`: an OPTIONAL import. The symbol is
    emitted STB_WEAK UND, so a loader that cannot resolve it leaves the GOT slot
    at zero and the program still loads -- where a STB_GLOBAL UND it cannot
    resolve is a hard `symbol lookup error` at startup. The call site is then
    obliged to test `@f <> nil` before calling; the compiler does not insert
    that test, exactly as FPC does not.

    THE POINT IS "USE THIS C FACILITY IF THE PROGRAM ALREADY HAS IT". A weak
    import adds its library to DT_NEEDED like any other, so it is not a way to
    avoid a dependency you actually took -- it is a way for one unit to reach a
    symbol that MAY be present, without every program that includes the unit
    failing to start when it is not. A fully static link bakes the same zero.
    feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  ProcWeakExternal : array of Boolean;
  ProcCVis : array of Byte;   { a C declaration's visibility attribute, as ELF st_other (0 default) -- the object's symbol carries it }
  ProcCWeakDef : array of Boolean;   { a C DEFINITION said __attribute__((weak)): the object binds it STB_WEAK }
  { This proc row has NO Self parameter although it IS a method -- the `static`
    directive. Read by GenMakeStaticMethodCall so that every call site building
    a metaclass Self argument is corrected in ONE place rather than seven.
    bug-p-a-static-class-functions-address-carries-a-hidden-self }
  ProcNoSelf : array of Boolean;
  ProcObjRuntimeCopy : array of Boolean;   { this proc's BODY came from lib/crtl -- see SymObjRuntimeCopy }
  ProcCEmptyList : array of Boolean;   { declared only as `f ()` in a pre-C23 mode: the parameters are not known }
  ProcCInlineDef : array of Boolean;   { a C DEFINITION was a C99 INLINE DEFINITION (`inline`, neither static nor extern): it provides no external definition (6.7.4p7), so the object binds it LOCAL unless ProcCExtDecl. bug-c-a-c99-inline-function-in-a-header-is-a-strong-symbol-in-every-object }
  ProcCExtDecl : array of Boolean;     { some file-scope declaration of the function asked for the external definition (`extern`, or no `inline`): ProcCInlineDef no longer makes it local }
  ProcCGnuExtInline : array of Boolean; { a gnu_inline `extern inline` DEFINITION: never the external one, whatever else is declared (gcc's gnu_inline rule) }
  { a C `static` function whose whole body is `return <integer constant>;`,
    and that constant: a call to it folds (ParseCBlockAST's caller records
    it, the call site in the C expression parser uses it) }
  ProcConstRetSet : array of Boolean;
  ProcConstRetVal : array of Int64;
  ProcCStaticLink : array of Boolean;   { C `static` on a FUNCTION: internal linkage, so a LOCAL symbol, never exported -- the proc-side twin of SymCStaticLink }
  ProcCModule : array of Integer;   { the C .c MODULE whose text defined this proc's body (KeyStrs[] index, -1 = the main source / not C). Two definitions from different modules are not a same-TU duplicate -- see CModRange* below. bug-c-static-functions-in-different-crtl-modules-collide }
  ProcCaseSensitive : array of Boolean; { match this proc name case-sensitively (C imports, or Pascal in case-sensitive mode) }
  ProcPasExtern : array of Boolean; { `external` in Pascal source: Pascal's rule for the name, unlike a C header's }
  ProcLibrary  : array of Integer; { Strs[] entry for DT_NEEDED name }
  ProcExtName  : array of Integer; { Strs[] link symbol from `external 'lib' name 'sym'`; -1 = use the Pascal routine name }
  ProcCRecParams : array of Boolean; { Pascal: by-value records of this routine travel as C passes them (SetCdeclRecParams) }
  ProcParamConstVal : array of Boolean; { Pascal, per parameter: a `const` (not `constref`) record of a cdecl routine, which C is given by value (NoteCdeclConstRecs) }
  ProcWinCb    : array of Boolean; { --os=nt, a routine declared `stdcall`: a callback Windows calls. Every address taken of it (@R, into a variable or a record field such as lpfnWndProc) is winabi's PxxWinCallback adapter, which takes the Microsoft convention; direct calls stay internal. feature-port-windows-pe }
  ProcConv386  : array of Integer; { i386 C calling convention, C-declared procs only: 64 = a C function or C function-pointer signature (the convention applies); +8+N = regparm(N); +16 = cdecl (caller pops); +32 = stdcall (callee pops). The defaults come from -mregparm=N / -mrtd (C386Regparm, C386Rtd); I386ConvOf answers both sides. feature-c-i386-regparm-and-rtd }
  ProcMsAbi    : array of Boolean; { a C function-pointer signature declared __attribute__((ms_abi)): an x86-64 indirect call through it is made in the Microsoft x64 convention (rcx, rdx, r8, r9, 32 bytes of shadow space) -- EFI firmware entry points. }
  ProcCdecl    : array of Boolean; { signature uses the C (System V AMD64) convention. Set for a `... cdecl` PROC TYPE so an INDIRECT call through it marshals SysV (int->rdi.., float->xmm0..) instead of PXX's internal all-integer convention — needed for dlsym'd C functions with float args. }
  ProcVariadic : array of Boolean; { C function with a trailing `...` — needs the System V register-save prologue so va_arg can read the variadic args. }
  ProcNamedGP  : array of Integer; { count of named (non-variadic) GP params, for va_start's initial gp_offset }
  ProcNamedFP  : array of Integer; { count of named (non-variadic) FP/XMM params, for va_start's initial fp_offset }
  ProcUnitIdx : array of Integer; { Strs[] unit name, or -1 for main }
  { The routine this one is lexically NESTED IN (CurProc at registration; -1 =
    top level). Nested routines are lambda-LIFTED to flat top-level routines by
    ParseNestedRoutine, which destroys the only record of the nesting -- and
    three name tables need it to answer "is a declaration owned by routine X
    visible from here". Recorded at RegisterProc because that is the one place
    every Proc* table is written, and captured from the in-place `forward` the
    lift leaves behind, which is parsed while CurProc is still the ENCLOSING
    routine. Widening is the safe direction if a stream ever registers a routine
    under an unrelated CurProc: the reachability test then admits a declaration
    it should not, which is exactly what the flat tables did before this.
    bug-p-routine-local-name-scoping-is-implemented-in-one-of-three-tables }
  ProcLexParent : array of Integer;
  ProcDeclImpl : array of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  { ONE-BASED token index of a NilPy module-level `def`, or 0 for "not one".
    One-based because the sentinel and a real position would otherwise collide
    at token 0, and token 0 is not a rare case: it is the `def` of a file whose
    FIRST statement is a def, which is how most modules start. The collision
    reads as "visible everywhere", which is accidentally right for a def at the
    top of the file and silently wrong the moment two defs share a name and the
    first one is at position 0 -- it drops out of every positional comparison.
    Exactly the overload this array was introduced to REPLACE (see the note in
    PyRegisterDefShells about ProcPyDefTok's predecessor dropping a def that was
    the module's first statement); it survived one level down in the encoding.
    Readers compare `ProcPyDefTok[i] - 1` against TokPos.
    bug-nilpy-redefining-a-def-rebinds-calls-that-came-before-it

    The token index of a NilPy module-level `def` that SHADOWS a builtin, or 0.
    Python rebinds the name when the `def` STATEMENT runs, so a call ABOVE it
    still reaches the builtin — `print(min(3,1,2))` before a `def min(a,b,c,d,e)`
    is the builtin's 1, and only the call below it is the user's. The shell that
    makes the name visible at all has to be registered up front, so the POSITION
    is carried here and PyUserShadowsProc compares it against the call site.
    A parallel array rather than a TProc field, per project_tsymbol_field_landmine.
    Deliberately NOT ProcHdrTok: that one is compared against CurBodyHdrTok under
    RequireForward and means something else. }
  ProcPyDefTok: array of Integer;
  { The token index of the first MODULE-LEVEL ASSIGNMENT that rebinds this
    def's name after its own `def` statement, or -1 for none; -2 = not computed
    yet. The other half of ProcPyDefTok's question.

    `def f(): ...` followed by `f = D().f` or `f = lambda: 2` is two bindings of
    one name, exactly as two `def f`s are, and Python's answer at any point is
    whichever statement ran last. The def side of that comparison has had a
    position since ProcPyDefTok; the ASSIGNMENT side had none, so a rebinding
    written after a def could never win and `f("q")` still reached the def.

    Filled lazily by PyDefRebindTok on first ask and reused, so a module whose
    every identifier occurrence asks the question scans its token stream once
    per def rather than once per occurrence.
    bug-n-a-module-level-rebinding-still-loses-to-a-def-of-the-same-name }
  ProcPyRebindTok: array of Integer;
  { Token index of an `import ... as <this proc's name>` that rebinds the name in
    the module being compiled, or -1. SEPARATE from ProcPyRebindTok, which caches
    a TOKEN SCAN: an import alias's rebinding is a SYNTHESISED assignment
    (PyFlushImportAliases emits `ALIAS = NAME` into the module body) and so has
    no `g =` tokens for that scan to find. Two different records because they
    answer the same question from two different sources, and folding the stamp
    into the scan's cache would make "explicitly recorded" and "computed and
    cached" indistinguishable.
    bug-n-an-import-alias-binds-to-a-same-named-member-of-the-source-module }
  ProcPyAliasRebindTok: array of Integer;
  ProcHdrTok  : array of Integer; { SOffset of a MAIN-program top-level header (pre-scan/forward stamp); 0 = always visible (builtins, units, interface, methods, nested). Compared against CurBodyHdrTok under RequireForward. }
  ProcRetRecId : array of Integer; { record id for tyRecord results }
  { A Pascal function's class result is a FRESH (+1, caller-owned) reference:
    every value its body returns is a construction or a call to a function
    that is itself fresh. False (borrowed, or not provable) otherwise --
    Self, a parameter, a field, an element, a local. Read by NilPy's discard
    binder (PyDiscardedCallIsOwned), which releases a dropped result only when
    this is set, so a wrong False leaks and a wrong True cannot arise from a
    borrowed spelling. Set by ClassifyProcResultFresh (pasparser_proc.inc). }
  ProcResultFresh : array of Boolean;
  { ...and its sibling: which PARAMETER the proc hands back, if any --
    `Result := l` in pylist_mark_list, `Result := Self` in TPyList.add.
    -1 = none is returned; j >= 0 = only parameter j is; -2 = a parameter is
    returned but not one identifiable slot; -3 = no parameter, but a field
    or global (`Result := other`) -- borrowed storage. Read by
    IRCallReturnsBorrowedArg. }
  ProcResultArgIdx : array of Integer;
  { Every value the body returns is FRESH or parameter ProcResultArgIdx --
    `if v > 0 then Exit(Self); Result := TA.Create`. Neither verdict above
    holds, and the caller can decide only at run time (IRCallFreshOrArgSym). }
  ProcResultFreshOrArg : array of Boolean;
  { Bit j: the routine's class-typed value parameter j never gets out of its
    body -- no store, cast or return of it, and every call it is handed to
    keeps it in the same way. Self is parameter 0 of a method, so
    `r.append(x)` on a local leaves that local unescaped (LocalUseEscapes), and
    a routine that builds its result through such calls (pylist_concat) reads
    as fresh. Set by ClassifyParamStays; 0 until then, which is an escape. }
  ProcParamStays : array of LongWord;
  { LocalUseEscapes: treat `Exit(local)` and `Result := local` as escapes
    too. Set only while ClassifySelfStays asks about Self. }
  LocalUseStrictExit : Boolean;
  PyArrayArgSlot : Boolean;  { NilPy: parsing an argument for a Pascal ARRAY parameter (PyRefuseDynArrayResult) }
  PyArrayArgTok : Integer;   { ...and the token that argument starts at (valid while PyArrayArgSlot) }
  { NilPy names bound to a Pascal dynamic-array call result (`a = MakeArr(4)`),
    with the CurProc they were bound in: PyCheckDynArrBoundRead }
  PyDynArrBoundName : array of AnsiString;
  PyDynArrBoundProc : array of Integer;
  PyDynArrBoundCount : Integer;
  BuiltinDirCache : AnsiString;   { compiler/builtin/ as ResolveToolchainDirs spells it; '' until ParseUsesUnitBody first needs it }
  IRFoASkipPlus1 : Integer;  { IRLowerAST's fresh-or-arg wrap: node+1 being lowered unwrapped, 0 = none }
  ProcAggregateDestSym : array of Integer; { hidden caller-result pointer local, or -1 }
  ProcLdRetPtrSym : array of Integer;  { riscv32 C long double result: the a0 pointer's local, or -1 }
  ProcVaOverflowSym : array of Integer; { C variadic: this proc's `__va_overflow` LOCAL, or -1. Recorded because wasm32 receives the variadic area as a TRAILING PARAMETER and has to store it into that local at body entry, and by then the C scope that FindSym('__va_overflow') would need is long closed. Every register target sets the local from its own prologue instead and never reads this. bug-c-hosted-c-on-wasm32-needs-environ-and-va-arg-so-stdio-programs-still-refuse }
  ProcRetIsDynArray : array of Boolean; { result is `array of T` (pointer-sized heap handle) }
  { ...and how many `array of` levels that handle carries, so a dyn-array-valued
    CALL can answer NodeDynDepth the way a dyn-array VARIABLE does. Without it
    the call node was a bare tyPointer to every reader, and `Copy(MkI)` /
    `SumI(MkI)` disagreed with `Copy(dy)` / `SumI(dy)` on the same value.
    bug-p-a-call-result-is-refused-as-a-const-open-array-argument }
  ProcRetDynDepth : array of Integer;
  ProcRetFixedArrBytes : array of Integer; { result is a FIXED array (`array[0..N] of T`): its byte size, returned via the hidden caller destination like a record. 0 = not one. See abi.inc / bug-a-set-and-array-function-results-come-back-empty }
  { ...and WHICH array type it is. ProcRetFixedArrBytes keeps only a byte
    count, which is enough to return the value and not enough to SHAPE a
    temp like it -- indexing a call result needs the element kind and the
    dimension spans, which live in the ArrType entry. The parser already
    computes this as retArrAi; it simply was not stored per-proc. -1 = the
    result is not an array type.
    feature-a-index-an-array-returning-call-directly }
  ProcRetArrAi : array of Integer;
  ProcIsAsync     : array of Boolean;   { `; async;` routine — non-viral hint; legalises `await` in the body (stackful: documentary; stackless transform later) }
  ProcIsGenerator : array of Boolean;   { `; generator;` routine — compiled as a stackful-coroutine body (see coroutine.pas) }
  ProcIsStackless : array of Boolean;   { `; generator; stackless;` — compiled as a state-machine step fn (see slgen.pas) }
  ProcIram        : array of Boolean;   { `; iram;` — body placed in the ELF .iram1.text section (ESP IRAM) }
  { A C routine whose body holds inline asm this target has no reader for, or
    calls a function nothing declares (__builtin_ffs's crtl helper with newlib
    as the libc), met while importing a header (ESP-IDF's static inline
    helpers): the
    body is ACCEPTED with the asm dropped, and the refusal moves to where a call
    to it is lowered. '' = clean, else the refusal text. A header routine that
    calls one inherits the poison instead of failing, so only a call from code
    that is really compiled for use refuses. }
  ProcAsmPoison : array of AnsiString;
  { A C static body is compiled AFTER the routines calling it (the deferral in
    cparser.inc), so its poison is not known yet when such a call is lowered.
    While LatePoisonOn, each direct call to a routine not poisoned yet is
    recorded; CCheckLatePoison resolves them once every body is compiled. A
    call it did not catch silently dropped the asm (a btsl in Linux's bitops
    on i386). }
  LatePoisonOn : Boolean;
  LatePoisonN : Integer;
  LatePoisonCaller, LatePoisonCallee, LatePoisonLine, LatePoisonTok : array of Integer;
  LatePoisonMay : array of Boolean;
  ProcIsInterrupt : array of Boolean;   { `; interrupt;` — raw hardware interrupt handler. THE CODEGEN IS COMPLETE, and this
                                          comment said "reserved; full reg-save/iret not yet emitted" until 2026-09-21, which
                                          would have sent a reader to build what already works. Verified by disassembling
                                          test/test_esp_interrupt.pas --emit-obj on both ISAs: riscv32 saves t0-t6/a0-a7 (+ra/s0),
                                          restores them and returns via `mret`; xtensa Call0 saves a2-a13 in 48 bytes (+a0/a15),
                                          restores and returns via `rfe`; the body lands in .iram1.text on both.
                                          WHAT IS ACTUALLY MISSING IS THE INSTALL PATH, NOT THE CODEGEN — writing mtvec (riscv32)
                                          or vecbase (xtensa) is not expressible from Pascal or from inline asm (measured: `csrw`
                                          parses but EmitAsmRv32 has no encoding; the only CSR write in the tree is hardwired to
                                          mstatus for the atomics' interrupt-disable), so no such handler can currently be entered
                                          by a trap on any instrument. Note esp_intr_alloc is NOT that path: the IDF dispatcher
                                          calls its handler as an ordinary function, so a handler registered there must be `iram;`
                                          and NOT `interrupt;` — an `interrupt;` proc would mret/rfe out of a normal call.
                                          devdocs/dev/esp32-hardening-map.md }
  ProcSectionName : array of AnsiString;  { a C function's __attribute__((section("x"))), '' if none: its --function-sections cut is that section (ObjCutFull) }
  ProcEntryStubLen : array of Integer;  { bytes of an entry stub that calls the body right after it (CEmitFrameAlignStub, the ms_abi one); the body gets a symbol of its own }
  ProcBodyEnd     : array of Integer;   { Code[] offset just past this proc's body (set at proc end); the iram byte-range is [BodyAddr, ProcBodyEnd) }
  ProcDbgMain     : array of Boolean;   { DWARF -g: proc defined in the main source file (gets a DW_TAG_subprogram DIE) }
  ProcGenElemTk   : array of TTypeKind; { stackless: declared (yielded) element type; the proc's own RetType is Boolean (has-next) }
  ProcGenElemRec  : array of Integer;   { stackless: record id when the element type is a record (REC_NONE otherwise); CURRENT then holds a POINTER to a record region at the instance tail }
  ProcGenParamCnt : array of Integer;   { stackless: declared param count (the ABI param is the single hidden instance ptr) }
  ProcGenInstSize : array of Integer;   { stackless: instance byte size (header + persistent slots) }
  ProcGenArgOff   : array of Integer;   { stackless: [proc*(SL_MAX_PARAMS+1) + k] = instance offset of declared param k, PLUS ONE (0 = not recorded); see GenArgSlotOff }
  ProcRetElemTk : array of TTypeKind;    { element type of a dyn-array result }
  ProcRetElemRec : array of Integer;     { element record id of a dyn-array result }
  ProcRetStrElemTk : array of Integer; { managed-string RESULT: the element width as a TTypeKind ord -- Ord(tyChar) for a byte string, Ord(tyWideChar) for a wide one; 0 = not a managed string. The return half of the fifth carrier (see ProcParamStrElemTk); a call node has no symbol and no field to ask, so the callee's row is the only place the width can live -- the same argument ProcRetSemId makes for an enum-typed result. Read by ASTStrElemTkOf's AN_CALL arm. Normalised on the way in, so 0 means "not a managed string" and never doubles as "narrow". feature-unicodestring-model }
  ProcRetStrCap : array of Integer; { frozen-string RESULT: the declared capacity N of a `string[N]` result; 0 = no declared N (a plain ShortString, or not a frozen string at all). The capacity twin of ProcRetStrElemTk above and the RETURN-side twin of ProcParamStrCap, added for the reason that one's own comment gives -- a call node has no symbol to read the N back off, so the callee's row is the only place it can live. THE CONSUMER IS CONVERSION-OPERATOR IDENTITY: `class operator Explicit(...): String[80]` and `: String[90]` were ONE result type, because both the duplicate check and the lookup asked only Ord(RetType), which is tyFixedString for every capacity. Measured 2026-09-07: pxx refused the pair with `duplicate conversion operator` while fpc 3.2.2 compiles it and sends each explicit cast to its own operator. READ AT BOTH DECISION POINTS OR NEITHER -- teaching the duplicate check alone would let three operators register under one lookup key and hand every cast the first of them, which is a silent wrong answer in place of a loud refusal. bug-p-a-conversion-operators-result-capacity-is-not-part-of-its-identity }
  ProcRetPtrElemTk : array of Integer;   { pointed-at TTypeKind ord when the result is a typed pointer (tyUnknown otherwise) }
  { ...and the POINTEE's element width when that pointee is a managed string:
    `function F: PW` where `PW = ^WideString` -- Ord(tyWideChar), else 0. The
    RESULT member of the pointee-side carrier set, and the last of the four: a
    call node has no symbol and no field to ask, so the callee's row is the only
    place this can live -- the same argument ProcRetPtrElemTk itself makes one
    fact over, and ProcRetSemId one type over.

    Written wherever ProcRetPtrElemTk is: seven sites in pasparser_proc.inc
    (the plain routine, both of its late stores) and twelve in
    pasparser_decl.inc (a record method, a class-type method, an interface
    method), plus the recycled-slot reset in AllocProc. The C frontend's two
    write sites are deliberately NOT paired -- C has no WideString, so the
    reset is the whole correct answer there, and adding a C store would be a
    line that can only ever write 0.

    Read by ASTStrElemTkOf's AN_DEREF arm for a call base, which is what makes
    `Length(F^)` answer 4 for 'abcd' instead of 8.
    feature-unicodestring-model }
  ProcRetPtrElemStrTk : array of Integer;
  ProcParamSubAi : array of Integer;    { the alias row of a PARAMETER of a subrange type, else -1 }
  ProcRetSubAi : array of Integer;      { the alias row of a RESULT of a subrange type, else -1: R+ checks what is stored }
  ProcRetSemId : array of Integer;      { enum-typed RESULT: its enum type index, else -1. A call node has no symbol and no field to ask, so the callee's row is the only place the identity can live; read by NodeSemIdOf's AN_CALL arm. }
  ProcRetSetEnumId : array of Integer;   { `set of TEnum` RESULT: the element enum type index, else -1. THE SIXTH CARRIER OF ONE FACT, and it did not exist until 2026-09-06. A set's element identity is carried once per carrier -- SymSetEnumId (variable), UFldSetEnumId (record field), UPropSetEnumId (property), ProcParamSetEnumId (parameter), AliasSetElemTk (type alias) -- and the RESULT had no column at all, so `function F: TMs` lost its element type on the way out and `for m in F` could not be lowered even once the container dispatch learned to accept it. Five copies in four files, all agreeing with each other, and a sixth that was never conceived: an ABSENT copy has no diff, so reading the five against one another could never have produced it. Note ProcParamStrElemTk's own comment already NAMES this family in prose ("the five-carrier set") for a different fact, and the sixth member was missing anyway -- an enumeration nothing is forced to walk is a comment. bug-p-for-in-over-a-set-returning-function-call-is-refused }
  ProcRetSetElemTk : array of Integer;   { ...and the element KIND beside it: Ord(tyChar) for `set of Char`, Ord(tyInteger) for an ordinal or enum element, 0 = not a set result. The pair is SymSetEnumId/SymSetElemTk's twin and is read the same way -- the identity alone cannot type an inline `for var c in F`, because tyChar and an enum are both "not -1" on the id channel. Stored at the three sites that store ProcRetElemTk, computed ONCE beside the tyInteger and tyAnsiString return arms; if a fourth store site ever appears, move the trio into one routine rather than adding a fourth copy. }
  { ...and the rest of the returned pointer's identity, so `GetQ^` on a
    `function GetQ: ^PChar` knows a level remains. The pointee alone cannot say
    it: PChar and ^PChar have the SAME immediate pointee once you only look one
    step. feature-a-typeref-migrate-consumers }
  ProcRetPtrDepth : array of Integer;
  ProcRetPtrBaseTk : array of Integer;
  ProcRetPtrBaseRec : array of Integer;
  { A C function returning a POINTER TO AN ARRAY -- `vec4 *f(void)`,
    `mat4 *f(void)`, `int (*f(void))[4]` -- and the pointee's shape: its total
    element count (0 = not a pointer to an array), dim count, and per-dim spans
    at [procIdx * MAX_ARR_DIMS + k]. The call-result twin of SymPtrElemArrLen /
    SymPtrElemNDims and of the field carrier: a call node has no symbol to ask,
    so the callee's row is the only place the shape can live. Read by ir.inc
    CPtrToArrShape's AN_CALL arm, which feeds `sizeof *f()`, `f() + 1`, `*f()`
    and `f()[i][j]` at once.
    bug-c-a-function-returning-a-pointer-to-an-array-has-no-pointee-shape }
  ProcRetPtrElemArrLen : array of Integer;
  ProcRetPtrElemNDims  : array of Integer;
  ProcRetPtrArrPteTk   : array of Integer;   { the elements' pointee when they are pointers, else 0 }
  ProcRetPtrElemDims   : array of Integer;
  ProcRetPtrElemProcSig : array of Integer;   { the POINTEE's call signature when the result is a pointer to a function pointer (`ft *get(void)`), so `(*get())(args)` loads and calls; -1 otherwise }
  ProcRetProcSig   : array of Integer;   { call signature when the result is itself a function pointer (`fty go(void)`), so `go()(args)` is an indirect call; -1 otherwise }
  CProcHasLocalDef : array of Boolean;   { a local (in-TU) function body for this proc was seen in pass 1; a later redundant prototype (guardless header re-included by several .c) must NOT re-mark it external — keeps the pass-2 forward call internal, not a dynamic import }
  ProcRetPtrElemRec : array of Integer;  { pointed-at record id when the result is a typed pointer-to-struct }
  ProcParamPtrDepth : array of Integer; { C interop: pointer depth for parameters }
  ProcRetPtrAlias : array of Integer;   { a POINTER-returning routine declared through a named pointer alias (`function GetP: TPD`): that alias index, else -1. The result mirror of UFldPtrAlias, and there for the same two reasons: the alias may still be an unresolved FORWARD when the result type is parsed, and it is the only handle back to the pointee's ArrType row -- without which `GetP^[i]` fell out of the array path entirely and HUNG. One integer rather than a copy of the pointee's ArrLen/NDims/StrCap/DynDepth, per ArrTypeAliasOf's own argument. Read only through NodePtrAlias. bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
  ProcParamPtrElemTk : array of Integer;  { pointed-at TTypeKind ord when the PARAMETER is a typed pointer (tyUnknown otherwise) -- the parameter mirror of ProcRetPtrElemTk, and durable for the fourth statement of the same reason ProcParamRecId/ProcParamSetEnumId/ProcParamProcSig give: a param symbol does not outlive the callee's scope. Reading it from Syms[Params[j].SymIdx] instead is not merely unreliable, it is reliably WRONG once any later scope reuses the slot -- measured: GetPropInfo's `cls` at sym 363 read back as the caller's own variable `o`. And because tyUnknown doubles as the untyped-pointer sentinel, the stale read fails OPEN. bug-p-a-parameters-pointer-element-type-is-lost-between-registration-and-overload-matching }
  ProcParamPtrElemRec : array of Integer; { rec id of the pointee when ProcParamPtrElemTk is a record/class/interface; REC_NONE otherwise }
  ProcParamRecId : array of Integer; { record/class/interface rec id per param (param syms are reused across procs, so this must persist); REC_NONE if not a record/class }
  ProcParamSetEnumId : array of Integer; { `set of TEnum` param: the element enum type index, -1 otherwise. A PARALLEL ARRAY rather than a TParam field, and durable for the same reason ProcParamRecId is: RegisterProc leaves Params[].SymIdx = -1 and a param symbol does not outlive the callee's scope, so a CALLER parsing `f([...])` cannot ask the symbol what the set's element type is. Read by the set-literal element check. }
  ProcParamSetElemTk : array of Integer; { set PARAMETER: the element kind, 0 = not a set or not known yet (a method above its body) }
  ProcParamAliasIdx : array of Integer; { the alias row a PARAMETER was declared through, else -1. A parallel array and durable for the reason ProcParamRecId and ProcParamSetEnumId above both state: RegisterProc leaves Params[].SymIdx = -1 and a param symbol does not outlive the callee's scope, so a CALLER matching an argument cannot ask the symbol. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  ProcParamSemId : array of Integer; { a PARAMETER's SEMANTIC IDENTITY -- an enum's type index, or the width of the sized boolean it is; SEM_NONE otherwise. A parallel array and durable for the reason ProcParamRecId, ProcParamSetEnumId and ProcParamAliasIdx above all state in turn: RegisterProc leaves Params[].SymIdx = -1 and a param symbol does not outlive the callee's scope, so a CALLER cannot ask the symbol. Staged as ptypesSem and persisted at all three registration sites. Read where an argument is marshalled: `P(True)` into a `b: ByteBool` must store ALL BITS SET, which is what the callee's own `Ord(b)` reports and what a value crossing to C means by true. decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
  ProcParamStrElemTk : array of Integer; { managed-string PARAMETER: the element width as a TTypeKind ord -- Ord(tyChar) for a byte string, Ord(tyWideChar) for a wide one; 0 = not a managed string. The param member of the five-carrier set (symbol / record field / type alias / array element / param-return) that Option B needs, because tyAnsiString names the KIND and no longer implies the WIDTH. A PARALLEL ARRAY rather than a TParam field for the reason ProcParamRecId/ProcParamSetEnumId/ProcParamPtrElemTk each state: param syms are reused across procs, so a CALLER cannot read the width back off Syms[Params[j].SymIdx] -- it would read whatever the next scope allocated there. Note 0 is the "not a managed string" sentinel AND the value a path that forgot to store leaves behind, so a missed write reads as a NARROW string rather than as an error; see bug-a-an-external-routines-pointer-param-pointee-is-never-recorded-so-a-class-argument-is-accepted for what that same double duty cost the pointer twin. }
  ProcParamStrCap : array of Integer; { frozen-string PARAMETER: the declared capacity N of a `string[N]`; 0 = no declared N (a plain ShortString, or not a frozen string at all). The capacity twin of ProcParamStrElemTk above and durable for the reason every member of that family states: a param symbol does not outlive the callee's scope, so a CALLER cannot read the N back off Syms[Params[j].SymIdx] -- it reads whatever the next scope allocated in that slot. Measured 2026-09-06: with `procedure sst(st: String4)` and String4 = string[4], the call site read SymStrCap through Params[0].SymIdx and got 4 in a small program and 255 in the SAME program with one earlier call added, because a hidden argument temp had already recycled the slot. 4 is the right answer, which is why the stale read looked correct until a second call site existed. The consumer is the managed->frozen argument temp in IRLowerCallArg, which sized itself 255 unconditionally and so never truncated: `sst('literalfar')` gave Length(st)=10 against fpc's 4, while SizeOf(st) said 5 in both.
  bug-p-a-string-n-value-parameter-does-not-truncate-to-its-own-capacity }
  ProcParamDynDepth : array of Integer; { named dynamic-array param: dyn nesting depth (>0); 0 = not a named dynarray param. Persists because param syms are reused across procs. Distinguishes a resizable `TDynArr=array of T` param from an open `array of T` param at the call site. }
  ProcParamIsConst : array of Boolean; { param declared `const` (read-only by-ref). Persists because param syms are reused across procs. At a call site, a `const` record param may bind a non-lvalue temporary (FPC behaviour) — the temp is materialized into a hidden local and its address passed; a `var`/`out` param still requires a true lvalue for write-back. }
  ProcParamExplicitByRef : array of Boolean; { param was EXPLICITLY declared by-ref (`var`/`out`/`const`) at the source level, before the >8-byte record ABI forces IsRef. Lets a call site tell a genuine `var`/`out` record param (needs a real lvalue for write-back) from a plain by-value record passed by-ref only for ABI (a temporary is fine — the callee copies). const records carry their own ProcParamIsConst flag. }
  ProcParamPyListAnn : array of Boolean; { NilPy: this parameter is annotated `list` (`xs: list`, `xs: list[int]`). Its class identity is deliberately NOT recorded in ProcParamRecId, because that would make overload matching refuse a duck-typed argument CPython accepts. PyFixIterableArgs reads this flag instead: a user object implementing `__iter__` passed here is drained into a list, where it used to be read through TPyList's layout and crashed. bug-n-pyfixiterableargs-is-inert-its-own-test-passes-with-it-disabled }
  ProcParamCapRef : array of Boolean; { NilPy: this trailing CAPTURE parameter stands for an enclosing local the nested body declares `nonlocal`, so it is passed by REFERENCE and a write lands in the enclosing frame. Persists because the def's body is parsed later, and that parse rebuilds Params[].IsRef from the header types alone. }
  ProcParamProcSig : array of Integer; { param is PROCEDURAL: signature Procs[] index, -1 = not proc-typed. A PARALLEL ARRAY rather than a TParam field, following ProcParamUntyped below — and because a param SYMBOL cannot answer this from a caller: RegisterProc leaves Params[].SymIdx = -1 and the symbol does not outlive the callee's scope. Read by IRProcVarAutoCall's call-argument sink. }
  ProcParamUntyped : array of Boolean; { param declared untyped (`var x`/`const x`/`out x`, no type) — an untyped by-ref param. Overload matching accepts ANY argument type for this slot; the caller passes the argument's address. Underpins Move/FillChar-style routines. }
  ProcParamHasDefault : array of Boolean; { param has a default value (`b: Integer = 10`). Trailing params only. A call omitting trailing args supplies these; overload matching accepts nArgs in [required..ParamCount]. }
  ProcParamElemRowLen : array of Integer; { open-array param whose element is a named FIXED array (`a: array of T`): the row's flattened element count; 0 = scalar element. Drives the call-site `[..]` ctor stride and static-array copy-in count. }
  ProcParamFixedArr   : array of Boolean; { a param of a FIXED array type (`var a: T5`), not an open array: its length is static, so the argument's own address will do }
  ProcParamElemRowLo  : array of Integer; { the row's low bound, paired with ProcParamElemRowLen }
  ProcParamArrAi : array of Integer; { the parameter's named array type: its row PLUS ONE, 0 = none or not known. bug-p-overloads-over-two-array-types-of-one-element-are-one-routine }
  ProcParamElemDynDepth : array of Integer; { open-array param whose element is a named DYNAMIC array (`a: array of TRow`): the element's dyn depth; 0 = element not dynamic. Mutually exclusive with ProcParamElemRowLen. Drives the call-site `[..]` ctor temp's nesting. }
  ProcParamDefaultVal : array of Int64;   { the constant-folded default ordinal value (when ProcParamHasDefault). }
  ProcParamDefaultIsStr : array of Boolean; { default is a STRING literal (`msg: string = ''`), not an ordinal; the text is (SOff,SLen) below. }
  ProcParamDefaultIsNone: array of Boolean;
  ProcParamDefaultIsFloat: array of Boolean; { the default is a FLOAT; DefaultVal holds its IEEE 754 bits, as a float TOKEN does. } { NilPy `= None` (or a non-constant default, which is treated as one) — distinct from the ordinal 0 a False/absent default records. }
  ProcParamDefaultIsBool : array of Boolean; { NilPy: default is a BOOLEAN (`b=True`), not the ordinal 1 it is recorded as — a variant parameter must be boxed tyBoolean or `print(b)` says 1. }
  ProcParamDefaultSym : array of Integer;  { NilPy: symbol of the hidden global holding a NON-CONSTANT default's def-time value (-1 = none). Python evaluates such a default ONCE, where the def stands, which is what makes the shared-mutable-default idiom observable; the call site therefore reads this global rather than rebuilding a value. A PARALLEL ARRAY, not a TSymbol/Proc field — see project_tsymbol_field_landmine. }
  { NilPy: the interned NAME of that hidden global, captured where it is
    AUTHORITATIVE -- at the header parse, before any rollback can recycle the
    symbol index. ProcParamDefaultSym alone is not a safe key for anything
    outside the parse that wrote it: a rolled-back trial parse frees the index
    and a LATER def's parameter gets it, so two unrelated parameters end up
    naming the same symbol. Measured: `r.s` and `outer.inner.b` in one file both
    answered symbol 451, so the second overwrote the first's signature-defaults
    slot and the first reported "no recorded default" for an ordinary
    `s="hi"`. Same recycled-index landmine as
    project_tsymbol_field_landmine, one level up. }
  ProcParamDefaultGName : array of Integer;
  ProcParamDefaultIsSet : array of Boolean; { default is a SET (`opts: TOpts = []` / `= DefaultFormat`), not an ordinal: ProcParamDefaultVal holds the Data[] OFFSET of the baked 32-byte mask, and the call rebuilds an AN_SET_CONST_REF from it. }
  ProcParamDefaultSOff  : array of Integer; { char-pool offset of the string default's text. }
  ProcParamDefaultSLen  : array of Integer; { its length. }
  CurrentCLibrary : AnsiString;
  CTypeBaseVoid : Boolean; { ...its base is void, pointer or not }
  CSigRetLoose : Boolean;  { the next CParseFnSigGroup cannot read its result type from the CType* globals }
  CTypeIsVoid : Boolean; { last ParseCDeclType saw bare void (no pointer) }
  CTypeBaseIsEnum : Boolean; { last ParseCDeclType's BASE type was an unsigned `enum`. Only consulted for BITFIELDS: C leaves the signedness
                               of an enum bitfield implementation-defined, and gcc makes it
                               UNSIGNED when no enumerator is negative -- c-testsuite 00218
                               depends on exactly that (`enum tree_code code : 8` with a value
                               of 148 must NOT come back sign-extended). A plain `int x : 8`
                               IS signed, so the two cannot be told apart from the TTypeKind
                               alone -- hence this flag. }
  CTypePtrDepth : Integer;   { pointer-star count of the last ParseCDeclType (0 = not a pointer) }
  CTypeTopConst : Boolean;   { the last ParseCDeclType's last star had a const after it (`T *const`) }
  CTypeTdPtrFolded : Boolean;   { the last ParseCDeclType added a POINTER TYPEDEF's own level under its stars (`Line *l` = `Glyph **l`) }
  CTypeSpelledStars : Integer;  { `*` tokens the last ParseCDeclType consumed after its base -- the stars WRITTEN, apart from any a pointer typedef carries. `typedef P T[16]; T x;` (P a pointer typedef) writes none and is an array; `TA *x` writes one and is a pointer to the array. bug-c-an-array-typedef-of-pointers-is-read-as-a-pointer-to-the-array }
  CTypeTdLvl : Integer;  { the levels a `T **`-or-deeper POINTER TYPEDEF put into the last ParseCDeclType's CTypePtrDepth (`PPD q` = 2, `PPD *x` = 2 of 3); 0 = none. CTypePtrDepth = CTypeTdLvl means no star was written, so a multi-declarator must not read the depth as the first declarator's own stars. bug-c-pointer-to-pointer-struct-member-reads-offset-0 }
  CTypeElemTk : Integer;     { pointed-at TTypeKind ordinal when CTypePtrDepth>0 (tyPointer for depth>=2) }
  CTypeElemRec : Integer;    { pointed-at record id when the element is a struct, else REC_NONE }
  CTypePtrBaseTk : Integer;  { ultimate pointed-at base TTypeKind ordinal when CTypePtrDepth>0 }
  CTypePtrBaseRec : Integer; { ultimate pointed-at base record id when CTypePtrDepth>0 }
  CTypeBaseRec : Integer;    { record id of the base type before any pointer suffix, else REC_NONE }
  CTypeSpecTk : Integer;     { Ord of the base type kind before any pointer suffix (with CTypeBaseRec) }
  CTypeProcSig : Integer;    { fn-pointer typedef signature Procs[] index of the last ParseCDeclType (CTypePtrDepth=0), else -1 }
  { CParseFnSigGroup's outputs. A fn-pointer's PARAMETER LIST is parsed in
    exactly one place now and reached from two declarator shapes -- `ret
    (*name)(params)` and a parameter written with FUNCTION type, `ret
    name(params)`, which C 6.7.5.3p8 adjusts to the same pointer. They are
    globals rather than var-parameters because the caller in ParseCDeclType
    needs them AFTER the call, to register a second signature when the pointee
    itself returns a function pointer. }
  CFnSigNParams : Integer;
  CFnSigVariadic : Boolean;
  CFnSigPTypes : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  CFnSigPNames : array[0..MAX_PROC_PARAMS-1] of AnsiString;
  CFnSigPRecIds : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypePtrElemProcSig : Integer; { POINTER-to-fn-ptr (`ft *`): sig of the pointee fn-pointer, so `(*pf)()`/`(**(ft*)x)()` can find the callee sig CTypeProcSig drops. -1 = pointee not a fn-ptr }
  CTypeTypedefVlaSym : Integer; { a block-scope VLA typedef (`typedef char T[n]`): the hidden Int64 local holding its extent, else -1 (feature-c-a-block-scope-vla-typedef) }
  CInBlockTypedef    : Boolean; { ParseCTypedef was entered from a statement: a run-time extent is a VLA typedef }
  CBlockTypedefStmt  : Integer; { ...and the statement that evaluates its extent, or -1 }
  CVlaTypedefSeq     : Integer; { hidden-local counter for those extents }
  CTypeTypedefUnsized : Boolean; { the last ParseCDeclType named an UNSIZED 1-D array typedef (`typedef T name[]`) }
  CTypeTypedefArrLen : Integer; { array-typedef (`typedef float v4[4]`) inherent length of the FIRST dim of the last ParseCDeclType, else -1 }
  CTypeTypedefAlign : Integer; { __attribute__((aligned(N))) the typedef named in the last ParseCDeclType carries; 0 = none }
  CTypeTypedefNDims : Integer; { how many dims that typedef has; 0 = not an array typedef }
  CTypeTdDimsOuter : Integer; { pointer levels OUTSIDE the array dims above when they came from typeof: 0 for typeof(arr), 1 for typeof(&arr); -1 = from a typedef, derive from CTypePtrDepth - CTypeTdLvl. Only __builtin_types_compatible_p's key reads it (bug-c-typeof-of-an-array-object-is-its-element-type) }
  CTypeTypedefDims : array[0..MAX_ARR_DIMS-1] of Integer; { its dims, outermost first -- `typedef int T[2][3]' gives 2 then 3 }
  CTypeFnPtrName : AnsiString; { fn-pointer declarator name `ret (*Name)(..)` captured by the last ParseCDeclType, else '' }
  CTypeFnPtrNameOff, CTypeFnPtrNameLen : Integer; { token-char off/len of CTypeFnPtrName (for struct-member field registration) }
  CTypeFnPtrArrLen : Integer; { array length of an inline fn-ptr-ARRAY declarator `ret (*Name[N])(..)`: -2 = not an array, -1 = `[]` unbounded, >=0 = sized }
  CTypeFnPtrNDims  : Integer; { how many `[..]` that declarator had: `(*h[16][4])(void)` is 2 (Gibux irq.c) }
  CTypeFnPtrDims   : array[0..7] of Integer;  { their spans, outermost first; [0] = CTypeFnPtrArrLen }
  CTypePtrArrElemPteTk : Integer; { `elem (*Name)[N]` whose elem is a pointer (`short *(*q)[16]`): that pointer's pointee (short), else 0. bug-c-an-element-of-a-pointer-to-an-array-of-pointers-has-no-pointee-type }
  CTypePtrElemArrLen : Integer; { pointer-to-array declarator `elem (*Name)[N]`: the pointee is a fixed array of N (row length). For a multi-dim pointee `(*Name)[A][B]` it holds the FLATTENED product A*B. 0 = not a pointer-to-array. }
  CTypePtrElemNDims  : Integer; { pointer-to-array declarator: number of pointee array dims (1 for `[N]`, >1 for `[A][B]..`); the spans are in CTypePtrElemDim[0..NDims-1]. }
  CTypePtrElemDim    : array[0..MAX_ARR_DIMS-1] of Integer; { pointee per-dim spans for a `(*Name)[A][B]..` declarator }
  CTypeFnRetIsFunc : Boolean; { last ParseCDeclType saw `ret (*Name(params))(...)`: a real function returning a fn pointer, not a fn-pointer variable }
  CTypeFnRetParamCount : Integer;
  CTypeFnRetPTypes : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  CTypeFnRetPNames : array[0..MAX_PROC_PARAMS-1] of AnsiString;
  CTypeFnRetPDepths : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPBaseTk : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPBaseRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPElemTk : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPElemRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPRecId : array[0..MAX_PROC_PARAMS-1] of Integer;
  CTypeFnRetPProcSig : array[0..MAX_PROC_PARAMS-1] of Integer;
  { A block-scope array initialised from a STRING literal, one AST node per
    character. Growable and unit-scope because the per-declarator arrElems in
    ParseCLocalDeclAST is a 256-element STACK array, and 256 characters is a
    length real C exceeds without trying: busybox's networking/httpd.c stopped
    a 400-translation-unit build on a 331-byte `static const char suffixTable[]'
    while the IDENTICAL declaration at file scope compiled, because the
    file-scope path was never capped.
    Safe as shared state despite ParseCLocalDeclAST being re-entrant: the
    string arm walks TOKENS and never calls ParseCExpr, so nothing can begin a
    nested declaration between the fill below and the store loop that drains
    it. The brace-initialiser arm, which can recurse, keeps using arrElems. }
  CStrInitElem : array of Integer;
  CStrInitCount : Integer;
  { FILE-SCOPE array-initialiser element pool, the sibling of CStrInitElem one
    scope up. ParseCGlobalVarDecl held these as 256-element STACK arrays and,
    past 256 elements, set nArrElems := -1 and took the whole-array SKIP path:
    no diagnostic, an array sized to ONE element, and its initialiser gone.
    Measured 2026-09-02: busybox's generated include/applet_tables.h defines
    `int (*const applet_main[])(int, char**)' with one entry per applet, so the
    257-applet build linked all 400 objects and then segfaulted in every applet
    that did real work, while 141 applets had been byte-identical to gcc. 256
    is not a number the generated table knows about. Growable and unit-scope
    for the same reason CStrInitElem is, and safe on the same grounds:
    ParseCGlobalVarDecl is called only from the two top-level declaration
    loops and never re-enters itself, so there is no nesting to interleave. }
  { BLOCK-SCOPE array-initialiser element pool, the same columns one scope down.
    ParseCLocalDeclAST held these as 256-entry STACK arrays too, and past 256 it
    refused loudly in one arm and gave up SILENTLY in three: two guards in the
    string-ROW arm stopped copying mid-row and left the tail zero, and two bails
    dropped the whole initialiser. Unlike the file-scope pool this arm IS
    re-entrant -- the brace arm calls ParseCExpr, which can reach a GNU
    statement-expression holding another declaration -- so the pool is a STACK:
    each declarator takes cliBase := CLIArrTop, reserves its slot before the
    element expression is parsed (so a nested declaration starts above it), and
    the procedure restores CLIArrTop on the way out. There is exactly one exit;
    the procedure contains no `Exit'. }
  CLIArrElem : array of Integer;
  CLIArrIdx  : array of Integer;
  CLIArrTop  : Integer;
  CGIArrOffs : array of Integer;
  CGIArrLens : array of Integer;
  CGIArrKind : array of Integer;
  CGIArrSym  : array of Integer;
  CGIArrTgt  : array of Integer;
  CLocalStaticDecl : Boolean; { current block-scope C declaration had `static`;
    allocate its storage globally while still parsing it in statement position }
  CLocalThreadDecl : Boolean; { ...and `__thread` too: CAllocDeclVar/CAllocDeclArray and
    CWrapStaticInitOnce record the symbols they make in CLocalThreadSyms, and
    CAssignLocalThreadStorage gives them per-thread slots once the declaration
    is complete. feature-c-a-function-scope-thread-local-gets-real-per-thread-storage }
  CLocalThreadSyms : array of Integer;
  CLocalThreadSymCount : Integer;
  CHeaderMode : Boolean; { parsing C in header/FFI mode }
  { The MAIN module's docstring, as a SPAN into the source buffer rather than a
    copied string — an AN_STR_LIT node carries exactly SOffset/SLen, so `__doc__`
    emits through the same mechanism a written-out literal does and inherits its
    de-quoting (triple quotes included) for free. ParsePyProgram used to consume
    this token and drop it, which is why `__doc__` was an undefined variable.
    Seen is separate from a zero length because `""` is a real docstring and a
    module without one must answer None: the call site in the field is
    `print(__doc__.strip())`, where '' prints a blank line and None raises.
    feature-n-the-module-docstring-is-consumed-and-discarded-so-doc-is-undefined }
  { docstrings of defs: the proc, the span of the string in TokChars }
  PyDocProc, PyDocOff, PyDocLen: array of Integer;
  PyDocN: Integer = 0;
  { headers of defs: the proc and the text PyNoteHdr makes of its parameters }
  PyHdrTxProc: array of Integer;
  PyHdrTx: array of AnsiString;
  PyHdrTxN: Integer = 0;
  PyHdrTxWant: Integer = -1;    { PyProgramReadsHdr's answer, -1 = not asked }
  PyModuleDocSeen    : Boolean;
  { the program gives sys.stdout or sys.stderr another object (PyNoteStreamsMove):
    print and the two names ask for the current one }
  PyStreamsMove      : Boolean;
  PyModuleDocSOffset : Integer;
  PyModuleDocSLen    : Integer;
  PyRawSetattr: Boolean;  { the setattr being parsed is object.__setattr__ }
  PySetattrNames: AnsiString;  { `:A:B:`, the classes with a __setattr__, own or inherited (PySubSetattr) }
  PyDeleterNames: AnsiString; { `:x:y:`, the properties with a deleter, a method _pxxdel_x (PySubAccessors) }
  PyDescrNames: array[0..2] of AnsiString; { `:A:B:`, the classes with a __get__, __set__, __set_name__, own or inherited (PySubDescriptors) }
  { A class of the program has a __del__ (PySubDels): what a statement made and
    nothing keeps goes when the statement ends. Two markers round it, calls
    with these numbers, tell the lowering which of its temps those are. }
  PyHasDel: Boolean = False;
  PyMarkSym: array[0..255] of Integer;
  PyMarkTop: Integer = 0;
  PyMarkNode: Integer = -1;   { the compound statement IRLowerAST has just wrapped }
  PyFnAttrNames: AnsiString;   { `:calls:reset:`, stored on a def (PySubFnAttrs) }
  PyEnumMixed: Boolean;      { an enumeration with int, str or float mixed in }
  PyModStores: AnsiString;   { `:mod.x:`, for each `mod.x = ..` seen (PySubModStores) }
  PyMockUsed: Boolean;       { the program uses unittest.mock (PySubMockProgram) }
  PyClsStores: AnsiString;   { `:mod.K:`, classes that are stored over }
  PyLibStores: AnsiString;   { `:time.sleep:`, library functions that are stored over (PySubLibStores) }
  PyStoredNames: AnsiString; { `:x:y:`, stored over in a class body or an object where no def of the file has the name (PySubReassigned) }
  PyValueNames: AnsiString;   { `:T:U:`, the classes over str, int or float (PySubValues) }
  PyMadeNames: AnsiString = ':';   { `:A:B:`, the classes whose metaclass has a __call__ }
  PyReNames, PyNewNames, PyPlainNames: AnsiString; { `:A:B:`, the classes with a __new__, own or inherited, and those whose bases are ordinary ones (PySubNew) }
  PyInitSubNames: AnsiString; { `:A:B:`, the classes with an __init_subclass__, own or inherited (PySubInitSub) }
  PyMainFile: AnsiString;    { NilPy: the program's own file }
  PyHasMarks: Boolean;       { NilPy: PyHasLower gave the program `_pxx_has_n` marks; pylib is told at its start }
  PyOpenSetattr: Boolean;      { some module stores to objects of others by computed names: no method is known to be missing }
  PyOpenFieldNames: AnsiString; { `:A:B:`, the classes whose fields a computed setattr may write (PySubOpenFields) }
  PyNtNames: AnsiString;  { ':P:Q:', the namedtuples the token pass wrote }
  PyNtFrozen: Boolean;    { some namedtuple exists: its fields are frozen as well }
  PyAnyFrozen: Boolean;   { some @dataclass(frozen=True) exists }
  PyDcOpt: array[0..MAX_UCLASS-1] of Integer;   { PYDC_* bits per class }
  PyProgramMode : Boolean; { compiling a Nil-Python .npy program. Python's `//`
    and `%` FLOOR (quotient rounds toward -inf, remainder takes the DIVISOR's
    sign) where Pascal's div/mod TRUNCATE. Same tokens (tkDiv/tkMod), opposite
    answers for mixed signs, so the lowering needs to know which language it
    is compiling. NilPy has no `div` keyword, so this never shadows a
    deliberate Pascal truncating divide. }
  CProgramMode : Boolean; { compiling a C .c program (vs importing a header):
    a `{...}` function body is a LOCAL definition (internal), so the pass-1
    signature scan must mark it ProcExternal=False even while skipping the body,
    or a caller compiled before the callee's definition emits an external call. }
  CUnitOfPascalProgram : Boolean; { the C source in front of us is a UNIT that a
    PASCAL program uses, not a standalone C program. CProgramMode cannot answer
    this -- ParseCUnit sets it True exactly as ParseCProgram does, because it
    means "the source is C", so at a callee prologue it is True in both
    populations and discriminates nothing (measured with a probe: every function
    of a C unit reached from a Pascal program reports cprog=1).

    The distinction WAS a convention one, read on both sides of a call by
    CProcUsesCAbi. It is NOT any more, and nothing reads this flag today: Track U
    ruled 2026-08-31 that a C function ALWAYS uses the C ABI, so ProcCdecl alone
    answers it and the clause naming this flag is gone from symtab.inc. The flag
    is still set by ParseCUnit and is still an accurate statement about the
    source; it is kept because it is cheap, correct and the one thing that can
    tell the two C populations apart if a later question needs to.
    Do not restore it to CProcUsesCAbi: making a C function's ABI depend on who
    included its unit is the answer that was measured wrong at a gcc -m32
    boundary.
    decide-does-a-c-function-always-use-the-c-abi-or-only-when-a-pascal-program-uses-it
    bug-c-a-c-function-s-calling-convention-depends-on-the-target }
  CHasWideBitfield : Boolean; { the current C translation unit declared a bitfield
    of width 33..63. gcc treats such a field as an integer of EXACT bit-precision
    = width; +,-,*,<< wrap mod 2^width. Gates the CMakeBinop normalize so normal C
    (no wide bitfields) pays only one boolean test. bug-c-long-long-bitfield-promotion. }
  CTypedefCount : Integer;
  CTypedefNameOff : array[0..MAX_CTYPEDEF-1] of Integer;
  CTypedefNameLen : array[0..MAX_CTYPEDEF-1] of Integer;
  CTypedefTk    : array[0..MAX_CTYPEDEF-1] of Integer; { resolved TTypeKind ordinal }
  CTypedefElemTk : array[0..MAX_CTYPEDEF-1] of Integer; { pointer typedef: pointed-at TTypeKind ordinal }
  CTypedefRec   : array[0..MAX_CTYPEDEF-1] of Integer;  { struct typedef: record id; pointer typedef: elem record id }
  CTypedefProcSig : array[0..MAX_CTYPEDEF-1] of Integer; { fn-pointer typedef: signature Procs[] index (BodyAddr=-1) for indirect-call marshalling; -1 = not a fn pointer }
  CTypedefPtrElemProcSig : array[0..MAX_CTYPEDEF-1] of Integer; { POINTER-to-fn-pointer typedef (`typedef ft *ftl;`): the pointee's signature, so `ftl p; (*p++)(a)` / `p[i](a)` resolve the callee like `ft *p` does; -1 = none }
  CTypedefIsFnType : array[0..MAX_CTYPEDEF-1] of Boolean; { True for a function-TYPE typedef `typedef R N(args);` (vs a fn-POINTER typedef): a following `*` in a declarator DECAYS (pointer-to-function) rather than adding a level, so `N *p` is the callable, matching C function/pointer-to-function equivalence }
  { ...and, for one, WHERE its spelling is: the return-type tokens [RetTok,
    NameTok) and the parameter list [LParTok..RParTok]. `d_open_t yopen;`
    declares a FUNCTION (C 6.9.1p2 forbids it only as a definition), and the
    C parser expands it back into `R yopen(args);` from these tokens
    (CExpandFnTypedefDecl). Valid only while CTypedefIsFnType is True. }
  CTypedefFnRetTok, CTypedefFnNameTok, CTypedefFnLParTok, CTypedefFnRParTok : array[0..MAX_CTYPEDEF-1] of Integer;
  CTypedefVlaSym : array[0..MAX_CTYPEDEF-1] of Integer; { see CTypeTypedefVlaSym }
  CTypedefUnsized : array[0..MAX_CTYPEDEF-1] of Boolean; { `typedef T name[]`: an object of it is sized by its initialiser, as `T x[] = {..}` (bug-c-an-unsized-array-typedef-declares-one-element) }
  CTypedefArrLen : array[0..MAX_CTYPEDEF-1] of Integer; { array typedef `typedef ELEM name[N]`: inherent length of the FIRST dim; -1 = not an array typedef. Read CTypedefNDims beside it -- this alone cannot tell `T[2]' from `T[2][3]', and answering as if it could is what corrupted neighbouring locals (bug-c-a-multi-dimensional-array-typedef-is-half-modelled-and-corrupts-neighbouring-locals). }
  CTypedefAlign : array[0..MAX_CTYPEDEF-1] of Integer; { `typedef int T __attribute__((aligned(16)))`: the alignment the NAME carries beyond its type's own; 0 = none. bug-c-an-aligned-typedef-member-does-not-align-the-member }
  CTypedefNDims : array[0..MAX_CTYPEDEF-1] of Integer; { how many dimensions the array typedef has; 0 = not an array typedef. The count is the discriminator: CTypedefArrLen was ONE integer and the parser dropped every dimension after the first SILENTLY, so `typedef int T[2][3]' allocated 2 elements and indexed with a 2-wide row. }
  CTypedefPtrArrNDims : array[0..MAX_CTYPEDEF-1] of Integer; { a POINTER-TO-ARRAY typedef (`typedef int (*rowp)[4]`, `typedef row4 *rowp`): how many dims the pointee array has; 0 = none. Without it a use `rowp q` was a pointer to the ELEMENT: q++ stepped 4 bytes, sizeof *q was 4. bug-c-a-pointer-to-array-typedef-loses-the-row }
  CTypedefPtrArrPteTk : array[0..MAX_CTYPEDEF-1] of Integer; { its elements' pointee when they are pointers, else 0 }
  CTypedefPtrArrDims : array[0..MAX_CTYPEDEF*MAX_ARR_DIMS-1] of Integer; { ...and those dims, flat as CTypedefDims }
  CTypedefDims : array[0..MAX_CTYPEDEF*MAX_ARR_DIMS-1] of Integer; { the dimensions themselves, flat: typedef i, dim d is at i*MAX_ARR_DIMS + d. Flat rather than 2-D because nothing else in this file is 2-D and the self-host subset is the thing that has to compile it. }
  CTypedefLongRank : array[0..MAX_CTYPEDEF-1] of Integer; { 0 = not a long-family base, 1 = `long`, 2 = `long long`. TTypeKind COLLAPSES these -- both are tyInt64 on a 64-bit target -- so the kind alone cannot tell `typedef long T` from `typedef long long T`, and gcc rejects that pair at BOTH widths. Same distinction SymCLongRank already keeps for _Generic. }
  CTypedefFromCrtl : array[0..MAX_CTYPEDEF-1] of Boolean; { defined by crtl's tokens (a crtl header or an auto-pulled crtl source); see CTypedefMoveToCrtl }
  CTypedefDefTok : array[0..MAX_CTYPEDEF-1] of Integer; { the token before the name at the last definition (-1: none), to ask which file defined it }
  CTypedefFromProg : array[0..MAX_CTYPEDEF-1] of Boolean; { defined by a typedef statement in the program's own tokens, not crtl's: a crtl-side definition that differs gets its own entry. bug-c-crtl-source-typedefs-leak-into-the-program }
  CTypedefIsUEnum : array[0..MAX_CTYPEDEF-1] of Boolean; { the typedef names an ENUM (no pointer) whose body has no negative enumerator: a bitfield of it is UNSIGNED, as gcc lays it out (LVGL's `lv_draw_sw_mask_line_side_t side : 2` holding 2 read back -2). bug-c-a-typedef-enum-bitfield-reads-back-sign-extended }
  { C23 6.7.2.2 `enum E : T`: the tags declared with a fixed underlying type, so a
    later bare `enum E` (FreeBSD's __enum_uint8(name)) has T's size too.
    feature-c-c23-enum-with-a-fixed-underlying-type }
  { ...and since 2026-12-23 every tagged enum with a body, with the type gcc gives
    it (CEnumTypeOfBody). The latest entry of a tag wins; a block drops its own.
    bug-c-an-enum-without-negative-values-is-signed }
  CEnumFixedTag : array of AnsiString;
  CEnumFixedTk  : array of TTypeKind;
  CEnumFixedPrev : array of Integer;                { the next older entry of the same hash, or -1 }
  CEnumFixedHead : array[0..1023] of Integer;       { newest entry of a hash + 1, 0 = none }
  CEnumFixedCount : Integer;
  CTypedefVolatile : array[0..MAX_CTYPEDEF-1] of Boolean; { the typedef statement said `volatile` (or named such a typedef): `typedef volatile int vint`. A body naming it keeps its loads and stores (CRangeHasVolatile). bug-c-volatile-is-dropped-by-the-lexer }
  CTypedefVolatileCount : Integer;   { how many are set; 0 skips the per-identifier look in CRangeHasVolatile }
  CTypedefPendingVolatile : Boolean; { ParseCTypedef -> AddCTypedefEx, as CTypedefPendingRank }
  CTypedefPtrDepth : array[0..MAX_CTYPEDEF-1] of Integer; { a POINTER typedef's own star count (`typedef struct D **PPD` = 2); 0 = not a pointer typedef or not recorded. CTypedefElemTk alone says only `pointer to pointer`, so every use of PPD lost the struct and `q[0]->w` read a stray word. bug-c-pointer-to-pointer-struct-member-reads-offset-0 }
  CTypedefPtrBaseTk : array[0..MAX_CTYPEDEF-1] of Integer; { with CTypedefPtrDepth >= 2: the kind under ALL the stars (tyRecord for PPD; its record is CTypedefRec) }
  { a C function's or function pointer's type as text, by Procs index: the
    result and the parameters. '' is not known, a '?' in it is a part not told
    apart. Read by CSigsMatch only (_Generic, __builtin_types_compatible_p) }
  CSigRetKey, CSigParKey : array of AnsiString;
  CEnumBodyU64 : Boolean;   { ...and one of them is 2^63 or more }
  CEnumBodyMin, CEnumBodyMax : Int64;  { the range of the last ParseCEnumBody's enumerators, 0 included }
  CEnumBodyPacked : Boolean;  { the last body's enum carries __attribute__((packed)), before its brace or after it up to the `;` }
  CTypedefRedefArmed : Boolean; { set only while a C `typedef` STATEMENT is registering a name, so the conflicting-redefinition check fires for source typedefs and never for builtin/crtl registration. Consumed and cleared by AddCTypedefEx. }
  CTypedefPendingRank : Integer; { long rank for the row AddCTypedefEx is about to write; consumed and cleared with the flag above }
  { Open-addressed name->index hash for O(1) FindCTypedef. Stores idx+1 so the
    zero-initialised state means "empty" (no -1 fill needed). Size is a power of
    two > 2*MAX_CTYPEDEF for a <=0.5 load factor. }
  CTypedefHash  : array[0..16383] of Integer;
  { C struct/union tag namespace (separate from typedefs): tag name -> record id.
    Lets `struct Tag` resolve, bare tagged structs lay out, and a struct
    self-reference (`struct Node *next;` inside Node) work via forward tags. }
  CTagCount   : Integer;
  CTagNameOff : array[0..MAX_CTYPEDEF-1] of Integer;
  CTagNameLen : array[0..MAX_CTYPEDEF-1] of Integer;
  CTagRec     : array[0..MAX_CTYPEDEF-1] of Integer;  { REC_UCLASS_BASE + ci }
  { grows (AddCTag): a C++ unit lowered to C names its tags by their
    mangled spellings, and nlohmann's unit-regression2 filled the fixed
    512 KB pool before the 8192-tag table }
  CTagChars   : array of Char;
  CTagCharLen : Integer;
  CTagHash    : array[0..16383] of Integer;  { name->idx+1 (0=empty), O(1) tag lookup }
  { Block scope for tags (C11 6.2.1p4): a tag DEFINED inside a block shadows an
    outer binding of the same name until that block's closing brace. CTagDepth is
    the block depth an entry is bound at (0 = file scope; plain references that
    create a forward stay at 0). Each shadowing definition pushes the binding it
    replaced onto the undo log; leaving the block pops back to its mark. A rec of
    -1 in CTagRec means "bound only in a block that has closed" -- not visible. }
  CTagDepth     : array[0..MAX_CTYPEDEF-1] of Integer;
  CBlockDepth   : Integer;
  CTagUndoIdx   : array[0..4095] of Integer;
  CTagUndoRec   : array[0..4095] of Integer;
  CTagUndoDepth : array[0..4095] of Integer;
  CTagUndoCount : Integer;
  { File-scope objects whose struct/union type was still incomplete when pass 1
    reserved them: re-checked once pass 1 has seen the whole file (a tentative
    definition may be completed later). Token index of the name, and its record. }
  CIncGlobTok   : array[0..1023] of Integer;
  CIncGlobRec   : array[0..1023] of Integer;
  CIncGlobCount : Integer;
  CTypedefChars : array[0..524287] of Char;
  CTypedefCharLen : Integer;
  { C11 _Generic type-descriptor pool (see cgXxx consts). Index 0 is reserved
    "unknown" (zero-init means unset), so parallel Sym/typedef descriptor arrays
    need no explicit fill. }
  CGKindA   : array[0..MAX_CGTYPE-1] of Integer;  { cgXxx kind }
  CGConstA  : array[0..MAX_CGTYPE-1] of Boolean;  { this level is const-qualified }
  CGRecA    : array[0..MAX_CGTYPE-1] of Integer;  { struct rec id (cgStruct) }
  CGSubA    : array[0..MAX_CGTYPE-1] of Integer;  { pointee (cgPtr) / element (cgArray) descriptor idx }
  CGArrLenA : array[0..MAX_CGTYPE-1] of Integer;  { array length (cgArray), -1 = unsized }
  CGCount   : Integer;                            { next free pool slot (starts at 1); reset per _Generic }
  CTypeBaseConst : Boolean;  { last ParseCDeclType: the BASE type carried `const` (=> pointee-const once a star follows). Additive, C-mode only. }
  CTypeLongLong  : Boolean;  { last ParseCDeclType: base was `long long` (TTypeKind collapses it into tyInt64; _Generic needs the distinction). }
  CTypeLong      : Boolean;  { last ParseCDeclType: base was exactly one `long` (on ILP32 TTypeKind collapses it onto tyInt32 = int; _Generic needs the distinction). }
  { A C object whose own type is const (`static const char g[] = "x";`, no
    star in its declarator): gcc puts it in .rodata, and an ESP object puts it
    there too (ObjRoAdoptDeadTypedConsts), referenced or not.
    bug-c-xtensa-object-data-puts-a-dead-runtime-string-and-const-arrays-ahead-of-user-data }
  SymCConstObj : array of Boolean;
  SymCDeclAlign : array of Integer;  { a C global's __attribute__((aligned(N))), 0 if none (ObjDCutAlign) }
  { An initialiser store into this global could not be baked and runs as
    code (CTryBakeGlobalInit answered False for it), so its bytes are
    written at start-up and it must stay writable even when const.
    feature-c-const-objects-go-to-rodata-in-x86-64-objects }
  SymCInitByCode : array of Boolean;
  { An ESP object reserves the fixed low block of .data (INTBUF, '-', #10)
    as 32 bytes, not 26, so that dropping it when nothing references it
    (ObjRoDropDeadStrings) keeps every later offset's residue mod 16. }
  DataResvLen : Integer;
  DataResvDrop : Boolean;
  SymPtrPointeeConst : array of Boolean; { C pointer symbol whose pointee is const (`const T *p`); for _Generic lvalue-converted matching. }
  SymCVis : array of Byte;   { a C global's visibility attribute, as ELF st_other -- see ProcCVis }
  { C integer symbol's LONG RANK, for _Generic: 0 = none, 1 = `long`, 2 = `long long`.
    TTypeKind cannot carry this. On ILP32 `long` is 32-bit, so it collapses onto the
    same tyInt32 as `int`; on LP64 `long long` collapses onto the same tyInt64 as
    `long`. Either way _Generic would silently pick the wrong association. The width
    is not in question (sizeof is correct) — only the C-level type identity.
    C-mode only: Pascal symbols keep rank 0 (AllocVar zeroes it). }
  SymCLongRank : array of Integer;
  { C FILE-SCOPE LINKAGE, accumulated over EVERY declaration of the name in the
    translation unit, for --emit-obj's data symbols.

    Per name and not per declaration, because C 6.9.2 decides it that way:
    `extern T n;` followed by a bare `T n;` is a DEFINITION -- the tentative
    definition wins and the extern only supplied linkage. That is busybox's
    dominant shape (libbb.h declares, appletlib.c defines, the header is
    included), so a per-declaration rule emits UND for the one name every
    translation unit imports and nothing defines: a clean compile and one
    unresolved symbol at the final link.

    SymObjDataExternOnly stays True only while EVERY declaration seen said
    `extern`. C-NAMED NO LONGER, because two frontends set it: Pascal's
    `var x: Integer; cvar; external;` means exactly the same thing and reaches
    the same writer. The rule above is still C 6.9.2's, because Pascal has no
    tentative definition -- a Pascal declaration either says `external` or does
    not, so the fold is trivially the single declaration's answer.
    False is the safe default and is what AllocVar zeroes it to, which is also
    exactly today's behaviour -- every global a definition.
    bug-a-an-object-neither-exports-nor-imports-data-symbols-and-links-silently-wrong }
  SymObjDataExternOnly : array of Boolean;
  SymObjDataWeak : array of Boolean;  { a C `__attribute__((weak))` global: WEAK in the object
                                       (an undefined one resolves to 0). bug-c-a-weak-extern-object-is-a-strong-undefined-symbol }
  { Some IR loads, stores or takes the address of this global. Set by IRAppend
    for every target, so an executable can refuse a C `extern` variable
    that nothing defines but something uses, as ld does ("undefined reference"),
    instead of quietly giving it a private zero slot.
    See CheckUndefinedExternData. }
  SymIRReached : array of Boolean;
  SymCStaticLink : array of Boolean;   { `static` seen: internal linkage, LOCAL, never UND }
  SymCModule : array of Integer;   { the C .c MODULE whose text DEFINED this global (KeyStrs[] index, -1 = the main source / not C). The data-side twin of ProcCModule: C gives a file-scope `static` INTERNAL linkage, so the same name in two modules is two distinct objects, and without this they share one Syms[] row and alias. bug-c-two-same-named-file-scope-static-variables-share-one-syms-row-and-alias }
  { MEMBERSHIP in the object's linkable data surface, which the two flags above
    cannot express. Both default to False, and False is a meaningful LINKAGE
    answer ("a definition with external linkage"), so neither can distinguish a
    file-scope variable from the several thousand runtime globals that share
    Syms. Without this the export pass has no set to walk: it would either
    export the entire runtime or guess from a name.

    Set by BOTH frontends, each reading its OWN language's rule for what has
    external linkage: the C parser marks every file-scope variable a translation
    unit declares, excluding crtl's own (CDeclIsFromCrtl), because C 6.9.2 says
    a file-scope variable HAS external linkage; the Pascal parser marks only a
    global carrying an explicit `cvar`/`public` directive, because Pascal gives
    a var block no linkage concept at all and the compiler must be told. Not
    named SymC* any more for exactly that reason -- it was, while it was C-only,
    and a name that says C on a set containing Pascal globals is the kind of
    80%-accurate label that gets trusted because the part you sample confirms it.
    bug-a-an-object-neither-exports-nor-imports-data-symbols-and-links-silently-wrong
    bug-a-a-pascal-cdecl-program-emits-no-data-symbols-either }
  SymObjDataScope  : array of Boolean;
  { The same membership question for pxx's OWN C runtime, kept SEPARATE from the
    one above because the two get different LINKAGE, not different treatment of
    the same kind. A crtl entry point and a crtl file-scope variable are carried
    wholesale into every --emit-obj object, so any two objects define all 116 of
    them and the link is refused; and the state -- errno, optind, environ -- had
    no linkage at all, so two objects that both touch it silently kept separate
    copies. Both halves are emitted WEAK: the linker keeps one definition of
    each and every caller reaches the same code AND the same state.
    bug-a-every-object-defines-the-whole-of-crtl-globally-so-no-two-objects-link }
  SymObjRuntimeCopy : array of Boolean;
  { The BYTES actually reserved for a global, recorded where the reservation
    happens. The object writer needs `st_size`, and recomputing it at write time
    from the type and ArrLen would be a second implementation of a number that
    already exists -- free to drift, and drifting silently, since a wrong size
    still links. Three reservation sites write this and they are the only
    authority on it. Zero for anything that never took global storage.
    bug-a-an-object-neither-exports-nor-imports-data-symbols-and-links-silently-wrong }
  SymAllocSize   : array of Integer;
  { A `threadvar`'s byte offset INSIDE the TLS block, or -1 for every other
    symbol -- which is every symbol in every program that declares none.

    A FLAG, DELIBERATELY, AND NOT A FOURTH TSymKind. The census in
    feature-p-threadvar-is-not-supported-at-any-scope counted 175 `Kind =
    skGlobal` tests tree-wide, every one of them written as `if Kind = skGlobal
    then <absolute/RIP> else <rbp-relative>`. A fourth kind falls into the
    `else` at every site nobody taught, so a threadvar would be addressed as a
    LOCAL -- a plausible wrong address inside the current frame, no crash and no
    link error. Keeping the symbol skGlobal with real (unused) BSS storage means
    an untaught path answers process-wide instead: wrong, but it links and it is
    findable. Nothing should reach that path today -- ThreadVarRewriteRange
    rewrites the reference before any consumer sees it -- and this is the
    failure mode if one ever does. }
  SymTlsOffset   : array of Integer;
  { A C `__thread` in an x86-64 object: real ELF TLS, a .tdata.<name> cut and
    STT_TLS, reached through fs as gcc's code reaches it (EmitElfTlsAddr).
    SymTlsOffset stays -1 for it -- pxx's own gs block is not involved.
    feature-c-thread-local-in-x86-64-objects }
  SymElfTls      : array of Boolean;
  { A C file-scope declaration of this name had an initialiser. With -fcommon
    the rest (tentative definitions) are SHN_COMMON in an x86-64 object.
    feature-c-fcommon-tentative-definitions-are-common-symbols }
  SymCHasInit    : array of Boolean;
  ExternalProc   : array[0..MAX_EXTERNAL-1] of Integer;
  ExternalGotOff : array[0..MAX_EXTERNAL-1] of Integer;
  ExternalCount  : Integer;
  DynCallCodePos : array[0..MAX_CALLFIX-1] of Integer;
  DynCallExtIdx  : array[0..MAX_CALLFIX-1] of Integer;
  { --os=windows: where SysV put each argument of the external call about to
    be emitted (WinCallNote), so EmitExternalIndirectCall can move every one
    to its Microsoft x64 slot. WinCallArgN = 0: not described (the
    integer-only adapter applies). }
  WinCallArgN    : Integer;
  WinCallDestFirst: Boolean;   { the next WinCallNote has a hidden result pointer as argument 0 }
  WinCallArgSse  : array[0..MAX_CALL_ARGS-1] of Boolean;
  WinCallArgReg  : array[0..MAX_CALL_ARGS-1] of Integer;   { SysV register index; -1: on the stack }
  WinCallArgStk  : array[0..MAX_CALL_ARGS-1] of Integer;   { the stack slot, leftmost 0 }
  { riscv32 --emit-obj: the site is `auipc t0; jalr ra, t0` relocated as one
    R_RISCV_CALL_PLT, not a literal word (RvHiLoRefs). Moved with the two
    arrays above. }
  DynCallIsCall  : array[0..MAX_CALLFIX-1] of Boolean;
  { i386 -fno-pic --emit-obj: a direct `call rel32` to the external, relocated
    R_386_PC32 against its symbol (addend -4), not a call through its GOT slot }
  DynCallDirect  : array[0..MAX_CALLFIX-1] of Boolean;
  { i386 --emit-obj: this call site was rewritten to reach its GOT slot through a
    PC anchor, so its relocation is R_386_PC32 and its addend carries the
    distance past the anchor. Parallel to FixupPCRel/FixupPicDelta; see
    TryI386PcRelLoad. False and 0 on every other target and mode. }
  DynCallPCRel    : array[0..MAX_CALLFIX-1] of Boolean;
  DynCallPicDelta : array[0..MAX_CALLFIX-1] of Integer;
  DynCallCount   : Integer;
  DynamicInterpOff : Integer;
  DynamicInterpSize: Integer;
  DynamicStrOff    : Integer;
  DynamicStrSize   : Integer;
  DynamicSymOff    : Integer;
  DynamicHashOff   : Integer;
  DynamicRelaOff   : Integer;
  DynamicOff       : Integer;
  DynamicSize      : Integer;
  DynamicNeededCount : Integer; { distinct DT_NEEDED libraries }
  { the program's own definitions the executable's .dynsym exports, because a
    DT_NEEDED library names them (PlanDynamicExports, elfwriter.inc) }
  DynExportProc : array of Integer;
  DynExportCount : Integer;
  DynExportSymOff : Integer;   { Data[] offset of the first exported Elf64_Sym }
  { variables imported from a shared library by COPY relocation: the program
    owns CopyRelSize bytes of .bss at the symbol's offset, ld.so copies the
    library's initial value in and binds the library to it.
    bug-c-an-executable-cannot-import-a-variable-from-a-shared-library }
  CopyRelSym : array of Integer;    { Syms[] index }
  CopyRelLib : array of Integer;    { Strs[] index of the soname (a DT_NEEDED) }
  CopyRelSize : array of Int64;
  { the entry is a thread-local variable (STT_TLS) of the library: not a copy
    but an 8-byte .bss slot at the symbol's offset that ld.so fills with the
    variable's offset from the thread pointer (R_X86_64_TPOFF64), read
    initial-exec style by EmitElfTlsAddr. bug-cxx17-async-and-call-once-need-
    tls-variables-of-libstdcxx }
  CopyRelTls : array of Boolean;
  CopyRelCount : Integer;
  CopyRelSymOff : Integer;          { Data[] offset of the first copy Elf64_Sym }
  CopyRelRelaOff : Integer;         { Data[] offset of the first R_X86_64_COPY }
  CSourceIsCxx : Boolean;           { the source is .cpp/.cc/.cxx: libstdc++.so.6 is a candidate library }
  CxxNoExceptions : Boolean = False;  { -fno-exceptions: --cxx17 lowers no try/throw and links no lib/cxxrt }
  CxxNoRTTI       : Boolean = False;  { -fno-rtti: the preprocessor predefines __PXX_NO_RTTI__ (the gxx15 predefs header then leaves __GXX_RTTI out) }
  { ===== The LastType* side channel: A RETURN CHANNEL, NOT STORAGE =========
    ParseTypeKind returns a bare TTypeKind, which cannot describe a type whose
    kind is not the whole story — `string[N]`'s capacity, `PWideChar`'s element,
    a subrange's bounds, a set's element. Those travel here, set at the moment
    the kind is decided.

    THE LIFETIME IS ONE CALL, and it is shorter than the reset at
    pasparser_decl.inc:135 suggests. ParseTypeKind is RECURSIVE — it calls
    itself at pasparser_decl.inc:268 for a pointer's element type — so every
    nested parse re-runs that reset and clobbers the OUTER declaration's values
    unconditionally. The pointer arm survives only by harvesting the child's
    values into locals immediately on return and then re-establishing its own
    (pasparser_decl.inc:271-280). That harvest IS the mechanism; the reset line
    on its own would tell you these are per-declaration storage with a clean
    lifetime, and they are not.

        Read a LastType* value in the window immediately after the
        ParseTypeKind that set it. If the value must outlive that window,
        it needs a DURABLE PER-ENTITY SLOT, not a longer-lived global.

    Treating one as storage is not a style question; it is a known bug class
    with three instances in this compiler, all silent wrong values read by a
    consumer far from the declaration:

      bug-pascal-array-of-pointer-deref-loses-the-record-type  LastTypePointerElemRec
      bug-p-typed-constants-cannot-hold-a-pointer-...          LastTypePointerElemTk
      bug-a-nd-array-function-result-indexes-the-wrong-slot    LastTypeStrCap

    The second is told in full at ArrTypePtrElemTk below: `TAp = array[0..1] of
    PChar`, then `a[0] := 'hey'; WriteLn(a[0])` printed 4304310 — the POINTER —
    because every consumer of the alias read whatever the last unrelated pointer
    declaration in the unit had left behind.

    THE FIX WAS NEVER TO ABANDON THE CHANNEL. It was to capture the value into a
    per-entity slot at definition time — which is what AliasElemTk,
    ArrTypePtrElemTk, UFldPtrElemTk, ptypesPtrElemTk/ProcRetPtrElemTk and
    Syms[].PtrElemTk are. Five carriers, because five kinds of entity can hold a
    type whose kind does not describe it fully. Adding a new LastType* means
    asking which of those five must capture it.

    Individual entries below restate this where it bit (LastArrIdxTk, SymSemId,
    UFldSemId, ArrTypeElemStrCap). Stated once here because a fact about a
    mechanism recorded only on one member of it is a fact nobody searching for
    the mechanism will find. }
  LastTypeRecId : Integer;
  LastTypeElemDynDepth : Integer; { set when a fixed-array element type resolves to a dynamic-array alias; consumed by AllocArray to lay the element out pointer-sized and record SymElemDynDepth, then reset }
  LastTypeDynElemRowLen : Integer; { set when a dynamic array's element resolves to a named FIXED-array alias (`array of T`): the row's flattened element count; consumed by AllocDynArray into SymDynElemRowLen, then reset }
  LastTypeDynElemRowLo : Integer;  { the row's low bound, paired with LastTypeDynElemRowLen; consumed by AllocDynArray into SymDynElemRowLo }
  LastTypeDynElemRowAi : Integer;  { ditto, consumed by AllocDynArray into SymDynElemRowAi }
  LastTypeStrCap : Integer; { see decl below }
  LastTypeFileElemTk : Integer; { `file of T`: Ord(T's TTypeKind), 0 = the type just parsed is not a file (or is an untyped `file`, which has no element type). The WIDTH beside it is what the RTL needs; the KIND is what `Write(f, i * 10)` needs, because an expression of the wrong width has to be narrowed to the element type before it goes on disk and a width alone cannot say signed from unsigned. feature-pascal-typed-and-untyped-files }
  LastTypeFileRecSize : Integer; { `file of T` / untyped `file`: the ELEMENT WIDTH in bytes that Seek/FilePos/FileSize count in, 0 = the type just parsed is not a file. The record the type resolves to (RTL `FileRec`) is ONE record for every element type, exactly as `Text` is, so the element width has no carrier in the type itself -- this is the channel Alloc*/RegisterTypeAlias read it off, on the same window rule as LastTypeStrCap beside it. 128 for an untyped `file`, which is FPC's default block size. feature-pascal-typed-and-untyped-files }
  LastTypeIsSub : Boolean; { ParseTypeKind resolved a named subrange alias — Alloc* stamps SymIsSub/Lo/Hi from the pair below; reset at ParseTypeKind entry like LastTypeStrCap }
  LastTypeSubLo : Int64;
  LastTypeSubHi : Int64; { frozen fixed-string capacity from the most recent string[N] type parse (0 = default); consumed by AllocVar/AllocArray, then reset }
  TVarRecId : Integer;   { record id of builtinheap.TVarRec (`array of const`
                           element), or REC_NONE if the unit isn't loaded }
  MethodPtrRecId : Integer; { record id of the method-pointer layout
                           {Code@0, Data@TARGET_PTR_SIZE} -- two target
                           pointers, 16 bytes on 64-bit and 8 on 32-bit, NOT a
                           fixed 16 (that literal was the defect in
                           bug-a-method-pointer-record-is-hard-sized-16-bytes-on-32-bit-targets)
                           minted on first `of object` proc
                           type; REC_NONE until then }
  LastTypePointerElemTk : TTypeKind;
  { The ELEMENT kind of a managed STRING type just parsed — tyWideChar for
    `WideString`/`UnicodeString`, tyChar (or tyUnknown, read as tyChar) for a
    byte string. The string twin of LastTypePointerElemTk above: tyAnsiString
    is the KIND for both widths, so the width cannot ride in ParseTypeKind's
    return value and travels here instead. Obeys the window rule at the head of
    this block — durable captures are Syms[].ElemType, UFldStrElemTk and
    AliasStrElemTk. feature-unicodestring-model }
  LastTypePointerStrCap : Integer; { POINTEE's frozen `string[N]` CAPACITY for a general `^T`; 0 = the pointee is not a `string[N]`. The capacity twin of LastTypePointerStrElemTk beside it, under the same window rule, and it exists because the pointee's N had NO carrier at all: `p: ^string[8]` recorded the pointee KIND and nothing else, so `p^ := <16 chars>` wrote sixteen characters into an eight-character slot and clobbered the neighbour's length prefix on every target. Normalised like SymStrCap: a PLAIN frozen `string` pointee records 0, never DEFAULT_STR_CAP, so 0 keeps its one meaning. bug-a-a-store-through-a-pointer-loses-the-shortstring-capacity-clamp }
  LastTypePointerStrElemTk : Integer; { POINTEE's managed-string element width as a TTypeKind ord (Ord(tyChar)/Ord(tyWideChar)); 0 = the pointee is not a managed string. The pointee-side companion to LastTypeStrElemTk, and a RETURN CHANNEL under the same window rule: valid only between the ParseTypeKind that set it and the next one entering. `p: ^WideString` is the shape that needs it -- the pointee kind is tyAnsiString for both widths, so the kind alone no longer says how wide `p^` is. feature-unicodestring-model }
  LastTypeStrElemTk : TTypeKind;
  LastArrIdxTk     : Integer;  { set by ParseArrayDimBounds on every call: the INDEX type of the dimension it just parsed, as Ord(TTypeKind), or 0 for an ordinary integer range. The one producer of ArrTypeIdxTk/SymArrIdxTk. Valid only immediately after the call -- the next dimension overwrites it, which is why the callers capture it for dimension 0 and drop the rest. }
  LastArrIdxEnumId : Integer;  { its enum type index when LastArrIdxTk is Ord(tyInteger), else -1. }
  LastTypePointerElemRec : Integer;
  LastTypePointerAlias : Integer;  { set by ParseTypeKind when a pointer type resolves through a NAMED alias: that alias index, else -1 (see UFldPtrAlias) }
  LastTypeAlias : Integer;  { set by ParseTypeKind when a GENERAL (non-pointer) type resolves through a NAMED alias: that alias index, else -1. The twin of LastTypePointerAlias above, and it did not exist -- which is why a value declared through `type TMyB = type byte` reached overload matching as a bare tyByte with nothing carrying the name that produced it. Reset at the top of ParseTypeKind like every other LastType* channel. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  DeclDistinctNow : Boolean;  { the type declaration currently being parsed carried FPC's `type` keyword on its right-hand side (`T = type Base`). Read by AliasCommit only. A GLOBAL rather than a parameter because the keyword is consumed ahead of the whole binding chain -- every RHS shape then takes the arm it would have taken without it, which is the property that kept the parse fix from teaching a new case to eleven arms. }
  LastTypePointerElemAlias : Integer;  { set by ParseTypeKind's `^` arm when the POINTEE is itself a named POINTER alias (`TPP = ^TP`): that alias index, else -1. The one fact `pp^^` needs and no carrier held: the outer deref yields a TP, and without a handle back to TP nothing downstream could say what the SECOND caret dereferences. Same one-integer shape as AliasPtrElemArrAi, one level up. bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
  LastTypePointerElemArrAi : Integer;  { set by ParseTypeKind when a pointer's POINTEE is a named FIXED-array type: that ArrType index, else -1. Carries the pointee's extent so Length/High/SizeOf of `p^` can fold it. }
  LastTypePointerDepth : Integer;
  LastTypePointerBaseTk : Integer;
  LastTypePointerBaseRec : Integer;
  LastTypeProcSig : Integer;  { set by ParseTypeKind when a name resolves to a procedural type: signature proc index, else -1 }
  ErrorIdent : AnsiString;
  { Recovered (non-fatal) diagnostics reported so far. Nonzero after the parse
    means the compile FAILED -- the driver halts before any output is written.
    feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
  ErrCount : Integer;
  { The symbols PoisonSym minted as stand-ins for names that did not resolve.
    A LIST and not a per-symbol flag on purpose: recovery is capped at
    MAX_REPORTED_ERRORS, so there are at most twenty of these in any compile and
    a linear scan is cheaper than a parallel array over every symbol plus its
    three initialisation sites. Consulted by ASTIsPoisoned, so a check does not
    complain about a TYPE THE COMPILER INVENTED -- `Length(NoSuchVar)` reported
    the undefined name and then `Length needs a string, not Integer`, which
    names the stand-in rather than anything the user wrote.
    feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
  PoisonSyms : array[0..MAX_REPORTED_ERRORS - 1] of Integer;
  PoisonSymCount : Integer;
  { Nested `def` (feature-nilpy-nested-defs). A def inside another def cannot be
    emitted where it is written — single-pass emission would drop its body into
    the middle of the enclosing routine's code — so the statement parser
    registers a SHELL (the header is enough for the enclosing body's calls to
    resolve), remembers the token position, and PyParseDef compiles the queued
    bodies after its own epilogue. Same lift-and-defer shape the Pascal path
    uses for nested routines, minus the token re-injection: a NilPy def is
    already just a proc, so re-entering PyParseDef at the saved token is enough.
    The name is qualified with the enclosing def's (`outer.inner`) so two
    parents may each define a `helper` without the first one winning every
    lookup — FindProc's hash chain is registration-ordered. }
  PyNestPrefix: AnsiString;                 { qualifier for defs nested in the body being parsed }
  { PyAugMulNode built an IN-PLACE repeat (`xs *= 2` mutates the list), so the
    augmented sites must NOT wrap it in an assignment: storing the same handle
    back through a FIELD target released the list before the append ran and
    `h.xs *= 2` came out EMPTY. Set on every call to PyAugMulNode, read
    immediately after — never live across one. }
  PyAugMulInPlace: Boolean;
  PyPendNestTok: array[0..PY_MAX_NESTED-1] of Integer;   { token index of each queued nested def }
  PyPendNestPfx: array[0..PY_MAX_NESTED-1] of AnsiString;{ the qualifier it must register under }
  { CurSelfClass in force where the nested def was WRITTEN. Its body is compiled
    after the enclosing METHOD's epilogue, which restores CurSelfClass first — so
    `self.<field>` in a nested def had no class to resolve against and its
    RETURN TYPE was inferred wrong, silently: `def draw(v): return v + self.n`
    inside a method printed an empty line where CPython printed 17, while an
    explicit `-> int` made it correct
    (bug-nilpy-nested-def-capturing-self-called-from-a-sibling-returns-nothing).
    Carried per entry for the same reason PyPendNestPfx is. }
  PyPendNestSelf: array[0..PY_MAX_NESTED-1] of Integer;
  PyPendNestCount: Integer;
  { A LIFTED LAMBDA's body, queued exactly like a nested def's: a lambda whose
    shape the lifter accepts becomes a real proc whose body is compiled once the
    enclosing routine's code is complete (feature-nilpy-lambda-compiled-closure).
    The body is an EXPRESSION, so the queue records its token span rather than a
    `def` token, plus the proc the header already registered. }
  PyPendLamTok: array[0..PY_MAX_NESTED-1] of Integer;    { token index of the body expression }
  PyPendLamProc: array[0..PY_MAX_NESTED-1] of Integer;   { the proc registered for it }
  { The NEST PREFIX in force where the lambda was written. A lifted lambda's
    body is compiled long after its enclosing def's prefix has been popped, so
    without carrying it a call to a SIBLING NESTED def could not be qualified
    and reported "undefined variable" — the nested-def queue beside this one
    carries PyPendNestPfx for exactly the same reason
    (bug-nilpy-lambda-over-a-capturing-nested-def-does-not-compile). }
  PyPendLamPfx: array[0..PY_MAX_NESTED-1] of AnsiString;
  PyPendLamSelf: array[0..PY_MAX_NESTED-1] of Integer;  { ...and the same for a lifted lambda }
  PyPendLamCount: Integer;
  PyLamSeq: Integer;                        { serial for the synthetic lambda name }
  { A CALLABLE-VALUE WRAPPER's body, queued on the SAME lambda queue (same
    timing requirement: CurProc must be safely restorable, i.e. after the
    enclosing routine's own compile finishes). PyPendLamTok[i] = -1 marks a
    wrapper entry (a real lambda's token span is always >= 0): its body is
    hand-built AST (`return REALPROC(a0)`), not parsed from source, and
    PyPendLamWrapReal[i] names the real proc the wrapper calls.
    feature-nilpy-callable-value-unified-dispatch }
  PyPendLamWrapReal: array[0..PY_MAX_NESTED-1] of Integer;
  PyWrapSeq: Integer;                       { serial for the synthetic wrapper name }
  PyStmtAteBlock: Boolean;   { last statement consumed its own indented block AND the DEDENT (nested def) }
  { Syms[] index of the innermost enclosing loop's `else` flag, or -1 when that
    loop has no else clause (or we are not in a loop). A `break` assigns True
    to it before jumping. Saved/restored around every loop body, so a nested
    loop's break cannot touch the outer loop's flag.
    bug-nilpy-for-else-and-while-else-not-supported }
  PyLoopElseFlag: Integer;
  { Enclosing locals a nested def READS, lifted to trailing by-value parameters
    the call site fills in (feature-nilpy-nested-defs). Python reads a closed-over
    name at CALL time, and a nested def is only callable from inside its parent
    here, so passing the value at each call site is exactly Python's answer for
    reads. Writes need `nonlocal` and are not this. }
  PyCapCount : array of Integer;
  { The `global` / `nonlocal` names declared by the def body CURRENTLY being
    parsed. Python's scoping rule is that assigning a name anywhere in a
    function makes it local for the whole function UNLESS one of these
    declarations says otherwise, so an assignment target has to consult this
    set before it is allowed to bind a module global
    (bug-nilpy-function-local-assignment-clobbers-module-global). Filled by
    PyScanDefGlobals from the body's tokens (the body is not parsed yet when
    the answer is first needed) and saved/restored around each def, so a nested
    def's declarations do not leak into its enclosing one. `nonlocal` is kept
    in the same list because a nonlocal name must not become a fresh local
    either — its write propagation is feature-nilpy-nonlocal-write-propagation. }
  PyDefGlobals : AnsiString;   { the names one def body declares `global`/`nonlocal`: ':a:b:', '' without }
  { 1 + token index of a NESTED def's `def` token, 0 = none. Recorded so the
    def taken AS A VALUE (`target.native = does_runtime`) can be re-lowered as
    a pyeval closure binding its default-arg/captured values at that point
    (uforth's DOES>). }
  PyDefTokOf : array of Integer;
  { A nested def REDEFINED in the same scope. Python rebinds the name, so the
    later body wins from its `def` statement onward; pxx registered the first
    under `outer.name` and every later one collided with it, so the second body
    was compiled and then unreachable — silently, with no diagnostic. uforth
    defines `w_include` twice inside build_base_vm and registers each into its
    word table; pxx ran the FIRST one and the whole ANS FILE word set failed
    (bug-nilpy-uforth-file-word-set-include-redefinition).

    The first binding keeps the plain qualified name, so nothing changes for a
    program that never redefines. Each later one registers under
    `outer.name$<defTok>` and lands here; PyQualifyNested then resolves a bare
    reference to the LAST binding whose `def` precedes the reference — which is
    what makes the statements BETWEEN two defs still see the earlier body.
    Keyed by the def token rather than a sequence counter so the answer is
    identical on the trial/typing pass and the real one.

    128 entries, spelled as a literal bound like its neighbours here; past that
    the extra redefinitions keep the old first-wins behaviour rather than
    misresolving. }
  PyRedefN : Integer;
  PyRedefQName : array[0..127] of AnsiString;   { 'outer.name' — the plain qualified name }
  PyRedefTok   : array[0..127] of Integer;      { the `def` token of this binding }
  PyRedefProc  : array[0..127] of AnsiString;   { the name it actually registered under }
  { `*args` / `**kwargs`: the parameter INDEX of the def's star-list and
    star-dict parameter, or -1 when it has none. The callee side is ordinary —
    one TPyList and one TPyDict parameter — and these say which, so each CALL
    site can pack its surplus positional arguments into the list and its
    unmatched keyword arguments into the dict (PyPackStarArgs). }
  { A PASCAL declaration marked `{$PYSTAR}` — its LAST parameter is the Python
    `*args` collector. Separate from ProcPyStarIdx because the two are written at
    different times: RegisterProc knows the marker (PasHdrPyStar, captured at the
    header's first token) and does NOT yet know ParamCount, so the INDEX is
    resolved later, once, by PyPascalStarIdx. Every existing reader tests
    `ProcPyStarIdx >= 0` and must keep working, which is why this does not become
    a second thing to test — it is a pending write, not a parallel channel. }
  ProcPyStarPascal : array of Boolean;
  { Set at each ParseSubroutine entry from the `{$PYSTAR}` marker list and
    consumed by the RegisterProc that follows. A one-shot: every entry
    overwrites it, so a marker cannot travel to the next declaration. }
  PasHdrPyStar : Boolean;
  ProcPyStarIdx : array of Integer;
  ProcPyKwIdx   : array of Integer;
  { the index of the first parameter behind a bare `*`, or -1 }
  ProcPyKwOnly  : array of Integer;
  { Data[] offset of proc pi's SIGNATURE record (PYSIG_SIZE bytes), -1 = none.
    Emitted by EmitPySignatures for every NilPy `def`, so a callable VALUE can
    carry ONE pointer and still answer "how many parameters, which are required,
    where is the *args slot, what are the defaults".

    Why this exists: a boxed callable used to carry a bare code address and
    nothing else, so a call through the value could not tell that a parameter
    had been omitted, let alone what to put there. `al = g; al(1)` over
    `def g(x, lo=7)` answered empty where CPython says 7 -- silently -- and
    passing the def as an argument and calling it short SEGFAULTED. Supplying
    every argument worked precisely because nothing had to be filled in.
    feature-n-a-callable-value-carries-its-signature-type }
  ProcSigOff    : array of Integer;
  { Data[] offset of proc pi's defaults ARRAY (TotN variants), -1 = none. }
  ProcSigDfltOff: array of Integer;
  { One entry per default that cannot be baked into .data as a constant: a
    string (its payload is a managed AnsiString ref, built at run time) or any
    non-constant expression. PyDfltPendSym is the interned NAME of the hidden `$pdef.*` global that
    identifies the (def, param) pair -- unique, because the name is fully
    qualified by class, nesting prefix, def and param. Keyed on the NAME rather
    than the symbol INDEX because a rolled-back trial parse re-allocates the
    symbol at a different index -- see PyDfltPendFor. PyDfltPendOff is the data
    offset EmitPySignatures resolves it to, or -1 while unresolved. }
  PyDfltPendSym : array[0..PY_MAX_DFLT_PEND-1] of Integer;
  PyDfltPendOff : array[0..PY_MAX_DFLT_PEND-1] of Integer;
  PyDfltPendCount : Integer;
  { 48 zero bytes of scratch .data -- one variant slot for an orphaned def-time
    store to write into, and a zeroed SIGNATURE RECORD (TotN = 0, so nothing is
    filled) for a callable value whose callee never got one. A trial
    parse that is rolled back leaves pending entries naming symbols the real
    parse then re-allocates, so an unresolved store is EXPECTED and must not be
    an error here. Sending it to a bit bucket keeps the array slot at
    PYSIG_DFLT_UNSET, which is where the loud complaint belongs -- at the
    consumer, which knows the param name. }
  PyDfltScratchOff : Integer;
  { CLASS ATTRIBUTES: an unannotated class-level `name = <literal>` in a plain
    (non-dataclass) class. Python makes it a shared class attribute; NilPy holds
    it as a per-class COMPILE-TIME CONSTANT, which is exactly right for the
    read-only use every corpus has (`self.name` naming a detector) and is
    REFUSED on assignment rather than silently diverging. Keyed by class ci and
    the attribute's name span in the token char pool. }
  PyClsAttrCi   : array[0..255] of Integer;
  PyClsAttrNOff : array[0..255] of Integer;
  PyClsAttrNLen : array[0..255] of Integer;
  PyClsAttrKind : array[0..255] of Integer;    { PYDC_INT / _FLOAT / _STR / _BOOL / _NIL }
  PyClsAttrIVal : array[0..255] of Int64;
  PyClsAttrSOff : array[0..255] of Integer;
  PyClsAttrSLen : array[0..255] of Integer;
  PyClsAttrCount: Integer;
  { REDECLARATION table (PyClsAttrRedeclScan): which class-level attribute names
    are declared by MORE THAN ONE class in the same inheritance chain. Such an
    attribute cannot use the copy-at-construction lowering — that lowering's
    soundness argument ("indistinguishable unless something writes through the
    class name") silently assumed one declaration per chain, and a redeclaration
    breaks it with no class write anywhere. Built from TOKENS, before any class
    is registered, because the answer depends on classes declared LATER in the
    module than the one being lowered. Token indices, not strings, in the idiom
    of the other whole-module scans. }
  PyRdClsTok  : array[0..MAX_PYRD_CLS - 1] of Integer;    { token idx of the class NAME }
  PyRdBaseTok : array[0..MAX_PYRD_CLS - 1] of Integer;    { token idx of its base name, -1 = none }
  PyRdCount   : Integer;
  PyRdAtCls   : array[0..MAX_PYRD_AT - 1] of Integer;   { index into PyRdClsTok }
  PyRdAtTok   : array[0..MAX_PYRD_AT - 1] of Integer;   { token idx of the attribute NAME }
  PyRdAtCount : Integer;
  PyRdScanned : Boolean;
  PyRdGen, PyRdToks: Integer;  { TokSpliceGen and TokCount the table is of }
  PyRdOverflow: Boolean;   { table full — answer conservatively, never silently }
  PyCapName  : array of AnsiString;
  { Scratch for PyCollectCalleeCaps — the names a call to a sibling nested def
    must forward, computed from TOKENS so a callee defined LATER in the same
    body answers as well as one already registered
    (bug-nilpy-nested-def-capture-sets-are-not-final). Single-use: the scan runs
    inside PyQueueNestedDef's capture loop and is not reentrant. }
  PyFwdCapN  : Integer;
  PyFwdCapNm : array[0..PY_MAX_FWD-1] of AnsiString;
  PyFwdWlN   : Integer;                          { def-name worklist of that scan }
  PyFwdWl    : array[0..15] of AnsiString;

  { Candidate list built by MatchProcCall when overload resolution fails, so the
    caller can append it AFTER its own error line instead of MatchProcCall
    writing raw internals to stdout ahead of the diagnostic
    (bug-overload-mismatch-dumps-internals-to-stdout). }
  { Set by the C constant-expression evaluator when it met a name that is not
    a compile-time constant. Callers that cannot accept a runtime value — an
    array DIMENSION above all — check it and reject, instead of silently taking
    the 0 the evaluator contributes (bug-cfront-vla-stack-corruption). }
  CConstExprSawNonConst : Boolean;
  { The C constant folder's current value type (cparser CConstConv). }
  CConstUns, CConstWide : Boolean;
  { Set ONLY around an array DIMENSION's fold (ParseCDecl's VLA site). A
    declared FUNCTION in a constant expression is a hard error everywhere else
    -- gcc's "initializer element is not constant" -- but in a dimension it is
    simply a VLA bound, which the site re-parses as an expression. Without the
    scope, `strlen(s) + 25' as a bound and `static int x = f();' at file scope
    are the same token shape and the fix for one silently un-fixes the other. }
  CConstExprAllowCall : Boolean;

  OverloadReport : AnsiString;
  WarnCount : Integer;     { number of non-fatal warnings emitted via Warn }
  LibWarnings : Boolean;   { --lib-warnings: also those about Python modules of our own library }
  WarnSaid : array[0..1023] of AnsiString;   { the Nil Python warnings printed so far, a line each }
  ShimsUsed : AnsiString;  { the Python modules our own library answered for }
  WarnAsError : Boolean;   { -Werror: promote the next Warn to a fatal Error }
  NoAssertionsFlag : Boolean; { --no-assertions: start every source with assertions OFF, as if {$ASSERTIONS OFF} led the file. The CLI half of feature-p-assertions-directive-and-position; -Sa is the opposite direction and is a no-op because ON is already our default. Read at lexer reset, so a per-file {$ASSERTIONS ON} still overrides it. }
  { Label fixup scratch for the machine-code emit pass. One shared set: only the
    active target's IREmitMachineCode* runs per compile, and it runs once (not
    reentrant), so a single global set is safe. Moved off the stack — as locals
    these were array[0..MAX_IR-1] (512 KB each, ~1.5 MB/frame) in EVERY backend,
    bloating the compiler's own frames (feature-warn-oversized-stack-frame). }
  LabelPositions : array[0..MAX_IR-1] of Integer;
  { One growable flag-per-index scratch, shared by the IR passes that need a
    "seen this index" bit vector (IRVerify over label ids, IRDump over node
    indices). Contract: the USER clears the range it is about to read, and no
    two users are live at once — IRVerify runs to completion before IRDump.
    It exists because both were `array[0..MAX_IR-1] of Boolean` STACK locals,
    which is 256 KB per call and, now that the IR tables are dynamic and
    IRNewLabel has no cap, an out-of-bounds write rather than a hard error
    (bug-a-dynamic-tables-left-their-fixed-size-shadows-behind). }
  IRScratchFlag : array of Boolean;
  IRScratchCapacity : Integer;

  LabelFixupPos : array[0..MAX_IR-1] of Integer;
  LabelFixupTarget : array[0..MAX_IR-1] of Integer;
  { How many of the two arrays above are live. It was a LOCAL of the codegen
    body loop until 2026-09-02, which was fine while only that loop appended to
    it; IR_LABELADDR is a VALUE node, emitted from IREmitNode, and needs the
    same list -- a forward `&&label' is patched by the same pass that patches a
    forward `jmp'. A count living apart from the arrays it indexes is the split
    that goes stale, so it moved here rather than being passed around. Still
    reset per body, in the same place it always was. }
  LabelFixupCount : Integer;

  { The ADDRESS-OF-A-LABEL fixups, kept apart from the branch fixups above on
    purpose. A branch fixup patches a relative DISPLACEMENT inside a branch
    instruction and the patch loop tells the shapes apart by sniffing the
    placeholder's opcode byte; a `&&label' site is a bare word or an
    instruction pair with no opcode to sniff, so putting it on the same list
    would mean choosing a byte value that no branch placeholder happens to use
    -- a guard that works until someone adds a fourth branch shape. Two lists,
    two loops, no sniffing.
    Used by the backends that cannot reach a label PC-relatively in ONE
    instruction (i386, arm32, riscv32); x86-64's `lea` and aarch64's `adr` sit
    on the branch list because there they ARE a single displacement. }
  LabelAddrFixPos    : array[0..MAX_IR-1] of Integer;
  LabelAddrFixTarget : array[0..MAX_IR-1] of Integer;
  LabelAddrFixCount  : Integer;
  { Xtensa only. A forward jump reserves its slot before the label exists, so
    the slot's WIDTH is a guess: -1 here means the guess was the three-byte J
    and LabelFixupPos points at the J; anything else is the anchor PC of a
    reserved LONG form, LabelFixupPos points at its 32-bit .text-offset
    literal, and the patch is Patch32(pos, target - anchor).
    XtWideLabel carries the guess between attempts -- IREmitMachineCodeXtensa
    emits the body, and if a three-byte slot turned out not to reach, marks
    that label wide and emits the body AGAIN. Keyed by label rather than by
    fixup index because a label id is stable under any traversal, and the
    retry's whole premise is that the second pass is the same walk at
    different sizes. }
  LabelFixupAnchor : array[0..MAX_IR-1] of Integer;
  XtWideLabel : array[0..MAX_IR-1] of Boolean;
  { Xtensa only, the same retry for CONDITIONAL branches: a compare that
    decides a jump branches straight to its label (bxx, bxxz, bxxi) when it
    reaches, else over a J. A forward one is a guess like a J slot: recorded
    in XtBrFix* (position, label, the pending branch packed as
    br*256 + bs*16 + bt, the IR index) and checked after the pass; one that
    does not reach marks XtBrFar[IR index] and the body is emitted again with
    the skip-over form there. Keyed by IR index, which every pass walks alike.
    feature-xtensa-codegen-density-before-register-allocation }
  XtBrFar : array[0..MAX_IR-1] of Boolean;
  XtBrFixPos, XtBrFixLbl, XtBrFixEnc, XtBrFixIR : array[0..MAX_IR-1] of Integer;
  XtBrFixCount : Integer;
  MaxStackFrameSize : Integer; { effective oversized-stack-frame warn threshold in
                                 bytes (0 = disabled). Init to MAX_STACK_FRAME_SIZE;
                                 overridable via --max-stack-frame=N / {$MAXSTACKFRAME n}. }
  WarnSelfResult : Boolean; { warn when a paramless function's bare own name is
                             read as a value. ON by default (--no-warn-self-result
                             silences it): it is the one construct whose meaning
                             DIFFERS between reference dialects — objfpc reads the
                             Result, delphi makes a recursive call — so the same
                             source means two things and neither is announced. }
  LastExprTk : TTypeKind;
  InInterface : Boolean;
  { Textually inside a unit's IMPLEMENTATION section (ParseUnit owns it, saves
    and restores it around nested `uses`). NOT the complement of InInterface:
    InInterface is also False for the main program and for every
    compiler-injected registration that runs with CurrentUnitIdx set to a unit
    name (the PXX* runtime stubs pre-register under `builtinheap` exactly that
    way), and those must stay visible. Read only through DeclInImplNow. }
  InUnitImpl : Boolean;
  WarnUsesLeak : Boolean; { --warn-uses-leak: warn whenever a name resolves through
                            a unit not reachable from the resolving unit's own
                            `uses` (transitively closed over INTERFACE-section
                            uses only). Measurement step for
                            bug-pascal-uses-is-transitive — `uses` is one flat
                            global namespace today; this counts what a real
                            non-transitive rule would break, without changing
                            resolution. Opt-in: an ordinary build is unaffected. }
  { Memoized visibility row for VisibilityAllows. The BFS is over the whole edge
    table and lookups are hot once StrictUses enforces, so the answer is cached
    per (curUnit, UsesEdgeCount) — the edge count is part of the key because
    clauses are appended AS parsing proceeds, so a row computed earlier in the
    same unit can be stale. }
  { Units the COMPILER injected rather than any source clause naming them —
    builtin/builtinheap for Pascal, pylib/pyeval for every .npy, and the
    conditional helpers (textfile, math, promocore, softfloat, pxxcio,
    palpthread, mimic_*). They hold the runtime helpers codegen emits calls to,
    so they are System-ambient by exactly the argument builtin already was: the
    program never asked for them and therefore cannot be leaking THROUGH them.
    Marked at the injection call site, because the same ParseUsesUnit serves
    real `uses`/`import` clauses too. }
  AmbientUnitIdx   : array[0..MAX_UNITS - 1] of Integer;   { was 32: ambience became transitive over the compiler-injected runtime graph, which is deeper than the handful of roots }
  AmbientUnitCount : Integer;
  { Every PASCAL unit a NilPy `import` pulled in. Python's `import math` binds
    exactly ONE name — `math` — and does NOT put the module's contents into the
    importing module's namespace; that is what `from math import *` is for, and
    nobody writes it. NilPy implements the import as ParseUsesUnit, which is
    Pascal's `uses`, so lib/rtl/math's Abs/Min/Max/Round/Sqrt joined the
    candidate set for every Python builtin of the same name — and which one won
    was decided by overload ranking over a file the user never opened
    (bug-nilpy-import-leaks-the-units-names-into-the-python-namespace).
    Marked at the Pascal branch of the unit resolver, so a `.py` MODULE import
    and every Pascal `uses` are untouched. Read by DeclVisible, which skips
    these rows while NilPy USER code is being compiled; QualNameLookup turns
    that off for the frontend's own by-name lookups (`math.pow` -> Power). }
  QualOnlyUnitIdx   : array[0..MAX_UNITS - 1] of Integer;
  QualOnlyUnitCount : Integer;
  { Units that declared `{$MODE PXX}` — "this file is written in the pxx dialect,
    do not re-judge it by another language's rules". The strict-* parity flags
    (--strict-fpc and friends) exist to check that code written for FPC behaves
    as FPC would; our own RTL is not that code, and a command-line flag has no
    business changing how already-written library code is judged.

    THE AXIS IS OURS-VS-THEIRS, not program-vs-unit. The old spelling was
    `CurrentUnitIdx < 0` — "the main program" — which exempted EVERY unit, ours
    and Synapse's alike, and policed only the one file that is not FPC code.
    Backwards for a parity flag: Synapse IS the code --strict-fpc is for.
    Same wrong axis NilPyUserCode was introduced to fix (see symtab.inc's note),
    now fixed a second time in a different place.

    A unit with NO marking is POLICED. Anything else makes the flag silently
    weaker as the tree grows, which is the failure this replaces. }
  PxxDialectUnitIdx   : array[0..MAX_UNITS - 1] of Integer;
  PxxDialectUnitCount : Integer;
  MainPxxDialect      : Boolean;   { the MAIN program said {$MODE PXX} — explicit opt-out, not the default }
  PyImportPending   : Boolean;   { a NilPy plain `import` is resolving right now }
  QualNameLookup    : Boolean;   { this lookup IS the qualified one — do not hide }
  { Every C TRANSLATION UNIT the program pulled in. C has no `uses`: its
    external-linkage names live in ONE flat namespace shared by every TU, and
    an `extern` prototype in one .c binding to a definition in another .c is
    the language rule, not a leak. So Pascal's non-transitive-uses rule must
    not apply BETWEEN C TUs — a Pascal unit saying
    `uses 'pyruntime.c', 'fmt_ext_host.c'` gives the second no edge to the
    first, and the reference to pyruntime.c's __pxx_PyErr_Message stayed a
    real external and died at LOAD.
    bug-c-sibling-translation-units-cannot-see-each-other }
  CTUnitIdx        : array[0..MAX_UNITS - 1] of Integer;
  CTUnitCount      : Integer;
  { NILPY MODULE PROVENANCE. Which units came from a `.py` MODULE (ParsePyUnit)
    rather than from Pascal source. Needed because "the routine lives in another
    unit" was being used as a PROXY for "the routine is a Pascal library facade",
    and a user's imported .py module satisfies the proxy while wanting the
    opposite treatment for its parameter defaults — see DefaultArgValueNode in
    pasparser_*.inc. A PARALLEL ARRAY on the CTUnitIdx pattern, not a field: a new
    TProc/TSymbol field is the known self-host landmine
    (project_tsymbol_field_landmine).
    bug-n-a-default-argument-is-dropped-on-every-cross-module-call }
  PyModUnitIdx     : array[0..MAX_UNITS - 1] of Integer;
  PyModUnitCount   : Integer;
  { C TRANSLATION-UNIT PROVENANCE. The preprocessor inlines every #include into
    ONE buffer and crtl's modules are pulled into the SAME buffer, so by parse
    time `fcntl.c` and `unistd.c` are one translation unit as far as pxx is
    concerned. C says otherwise about a file-scope `static`: it has INTERNAL
    linkage, so the same name in two modules is two distinct functions, and the
    duplicate-definition warning fired on legal code
    (bug-c-static-functions-in-different-crtl-modules-collide).

    CModRange* records, per token index, which top-level `.c` MODULE the tokens
    came from — the innermost enclosing `.c` on the include stack, so a static
    defined in a header is attributed to the module that included it, which is
    exactly the TU it would belong to in a real build. Filled from the
    preprocessor's `# <line> "<path>"` markers by the C lexer. }
  CModRangeStart : array[0..MAX_DBG_RANGES-1] of Integer;
  CModRangeId    : array[0..MAX_DBG_RANGES-1] of Integer;   { KeyStrs[] index of the .c path — a compile-time key, never emitted (see KeyStrs) }
  CModRangeCount : Integer;
  { Token ranges from a LIBRARY header: pxx's crtl include dir or a host system
    root (/usr/include, /usr/local/include). Marked at each line marker, in
    every build (not gated on -g), collapsed on an unchanged answer. A struct
    whose two bodies come from crtl and the host is pxx mixing two libcs, not a
    program redefinition (CCheckStructRedef). }
  CLibRangeStart : array[0..MAX_DBG_RANGES-1] of Integer;
  CLibRangeIsLib : array[0..MAX_DBG_RANGES-1] of Boolean;
  CLibRangeCount : Integer;
  { PasSrcRange* — the same idea for PASCAL, and NOT gated on -g, because a
    DIAGNOSTIC needs to name the file whether or not the user asked for debug
    info. Filled from the same `# <line> "<path>"` markers, by PasLexLineMarker.
    Kept separate from DbgRange* on purpose: that table decides what lands in
    DWARF (the RTL is deliberately left out of it, or it swamps the line table),
    and "which file do I blame in an error message" is a different question with
    a different answer. bug-a-a-parse-error-in-a-used-unit-reports-a-line-in-no-file }
  PasSrcRangeStart : array[0..MAX_DBG_RANGES-1] of Integer;
  PasSrcRangeId    : array[0..MAX_DBG_RANGES-1] of Integer;   { KeyStrs[] index of the path — a compile-time key, never emitted (see KeyStrs) }
  PasSrcRangeCount : Integer;
  LexMarkDbgLines  : Boolean;   { while True, a consumed line marker ALSO registers a DWARF range. False while lexing a `uses`d unit — see PasLexLineMarker. }
  Lexing           : Boolean;   { True inside LexAll/LexAppend: an Error raised here is at token TokCount, not at the parser's TokPos }
  DeclVisibilityProbe : Boolean;   { while True, DeclVisible answers True for everything. For DIAGNOSTICS ONLY -- asking "does a confusable name exist ANYWHERE" is a different question from "may this scope use it", and a compiler that refuses a call should still be able to say WHY. Never set around anything that RESOLVES. }
  { PXXDBG=p.implleak -- report an implementation-section leak instead of
    closing it, so the blast radius of the visibility rule can be COUNTED over a
    corpus in one pass rather than discovered one failing build at a time. The
    default is enforcement; this is the measuring instrument, not a fallback. }
  ImplLeakReport : Boolean;
  ImplLeakReportInit : Boolean;

const
  { Which name table a DeclVisibleSect row came from. INTEGERS, so a call site
    pays nothing when the report is off -- the name is only materialised inside
    the report branch. }
  IMPLTAB_NONE     = 0;
  IMPLTAB_ALIAS    = 1;
  IMPLTAB_ARRTYPE  = 2;
  IMPLTAB_ENUMTYPE = 3;
  IMPLTAB_UCLS     = 4;
  IMPLTAB_STRCONST = 5;
  IMPLTAB_SETCONST = 6;
  IMPLTAB_SYM      = 7;
  IMPLTAB_PROC     = 8;
  { The Specializations[] table. Behaves like IMPLTAB_UCLS in
    ImplPrivateApplies -- a minted specialization name has no builtin chain to
    outrank, so the ambient exemption applies to it -- and has its own tag only
    so the p.implleak report names the right row.
    bug-p-a-specialization-minted-in-a-units-implementation-is-seen-by-the-importers-duplicate-test }
  IMPLTAB_SPEC     = 9;
  { The Templates[] table. Same shape as IMPLTAB_SPEC one level up: a template
    minted in a unit's implementation section must not be nameable by importers.
    bug-p-a-generic-template-declared-in-a-units-implementation-is-visible-to-its-importers }
  IMPLTAB_TEMPLATE = 10;
var
  UsesInjected     : Boolean;   { set only around a compiler-injected load }
  VisCacheUnit  : Integer;
  VisCacheEdges : Integer;
  { Indexed by UNIT (`declUnit + 1`, `curUnit + 1`), never by string — it was
    sized by MAX_STRS (a constant that no longer exists: the string table grows
    on demand since 2026-09-06), which is a different quantity that merely
    happened to be larger. That coupling was not a live overflow (units cap at 256, so the
    array was ~8x oversized) but VisibilityAllows CLEARS THE WHOLE THING on
    every cache miss and is called from every name lookup, so raising the string
    table would have made a hot-path clear proportionally longer for a reason
    with nothing to do with strings. Sized by units, that clear is ~32x cheaper
    than it was before the raise, not 8x more expensive.
    bug-a-string-table-cap-refuses-a-14k-line-c-program }
  VisCacheVis   : array[0..VIS_CACHE_UNITS] of Boolean;
  WarnIgnoredDirectives : Boolean; { --warn-ignored-directives: a routine
                            directive that is accepted and then dropped is
                            reported, with WHY it could not be honored, so the
                            source stops claiming something the build does not
                            do. Diagnostic only; codegen is unchanged. }
  { Declaration pre-scan (whole-section forward visibility): pass 1 registers
    every top-level routine header (and all types/consts/vars) with bodies
    skipped, so a routine may call another declared later (and mutual recursion
    needs no `forward`). Pass 2 replays the recorded subroutine spans to emit the
    bodies. See devdocs/progress/*/feature-declaration-prescan. }
  PreScanPass : Boolean;        { True while registering headers (pass 1) }
  GenericMethodBuffered : Boolean; { set by ParseSubroutine when it consumed a generic
    class-method impl (`procedure TBox.Meth` for a template TBox) via
    BufferGenericMethod and Exited. The pass-1 driver then must NOT record it as a
    replayable DeclItem — the method is buffered once and streamed by specialize;
    replaying it in pass 2 would double-buffer and corrupt the token stream. }
  DeclItemStart : array[0..MAX_DECL_ITEMS-1] of Integer; { token index of each recorded subroutine }
  DeclItemEnd   : array[0..MAX_DECL_ITEMS-1] of Integer; { token index just past it }
  { -1 for an item the source wrote at top level; the enclosing routine for one
    FlushPendingNestedProcs appended. Only the lift can produce a non -1 row. }
  DeclItemOwnerProc : array[0..MAX_DECL_ITEMS-1] of Integer;
  DeclItemOwnerCi   : array[0..MAX_DECL_ITEMS-1] of Integer;   { with DeclItemOwnerProc >= 0: PendNestRtnCi }
  LiftedScopeCi     : Integer;   { with LiftedScopeProc >= 0: that item's DeclItemOwnerCi }
  { the plain routine an implementation item is, or -1; see LazyPark }
  DeclItemProc      : array[0..MAX_DECL_ITEMS-1] of Integer;
  PreScanProc       : Integer;
  { ===== Bodies compiled on demand =====
    A Nil Python program parses the whole runtime, and two thirds of its bodies
    are dropped again as dead. Of the runtime units (LazyUnit) the plain
    routines are parked at pass 2 and compiled at the end, once something that
    was compiled names them. The state a body is parsed in is one per unit. }
  LazyBodies        : Boolean;
  LazyCount         : Integer;
  LazyTok           : array of Integer;   { the first token of the routine }
  LazyProc          : array of Integer;   { its Procs row; -1 once compiled }
  LazyOfUnit        : array of Integer;   { its row in the four tables below }
  LazyUnits         : Integer;
  LazyUnitIdx       : array[0..LAZY_UNIT_MAX - 1] of Integer;
  LazyUnitSrc       : array[0..LAZY_UNIT_MAX - 1] of AnsiString;
  LazyUnitDir       : array[0..LAZY_UNIT_MAX - 1] of AnsiString;
  { The routine a lifted DeclItem was written inside, in force only while that
    item is being replayed and only until its own body sets CurProc. -1 means
    "no lift in progress", which is every other moment of the parse -- it is
    assigned explicitly rather than left to BSS, because 0 is a real proc index. }
  LiftedScopeProc : Integer;
  DeclItemCount : Integer;
  { Body-pass (pass 2) token-stream tracking. A nested routine lifted during the
    body pass edits the token stream (forward-rewrite removes the inner body, and
    FlushPendingNestedProcs appends the lifted definition as a fresh DeclItem). Those
    edits shift the indices the pass-2 driver still relies on: the remaining recorded
    DeclItem spans and the program/unit body-begin marker. Pass2Active gates the
    span adjustment so the (nested-routine-free) compiler self-build is untouched;
    Pass2BodyTok is the single live body-begin index, kept in sync by AdjustPass2Spans. }
  Pass2Active   : Boolean;
  Pass2BodyTok  : Integer;
  { Pascal SCOPE HIDING (bug-p-uses-order-does-not-decide-which-unit-wins).
    HIDE_RANK_SELF is above any CompiledUnits position, so the compiling scope
    always outranks every used unit. The rest is ProcHideRank's one-entry
    memo — MatchElig runs over the whole proc table for a single name, so
    recomputing the winning rank per candidate would make matching quadratic. }
  HideRankName : AnsiString;
  HideRankFlags : Integer;
  HideRankProcCount : Integer;
  HideRankUnit : Integer;
  HideRankVal : Integer;
  HideRankValid : Boolean;
  CompiledUnits : array[0..MAX_UNITS - 1] of Integer;
  { The FILE each compiled unit actually resolved to (Strs[] idx of the path),
    -1 when it did not come from a file we can key on. CompiledUnits is keyed on
    the unit NAME, but a Python module reached by two spellings arrives under two
    names — relative `from .sub import X` passes bare `sub`, dotted
    `from pkg.sub import X` passes `pkg_sub` — so the name key deduped neither
    and the same file was compiled TWICE. Its body ran twice (CPython guarantees
    once) and every class in it existed as two distinct copies that fail
    isinstance against each other.
    bug-a-a-python-module-s-identity-is-its-name-not-its-file (symptom 1). }
  CompiledUnitFile : array[0..MAX_UNITS - 1] of Integer;
  { The COMPILE-TIME string table CompiledUnitFile indexes into — deliberately
    NOT Strs[].

    InternStr does two jobs at once: it hands back a stable index, and it
    APPENDS the text to Data[], the emitted string pool. That is right for a
    string the compiled program will read at runtime and wrong for a key the
    compiler only compares against itself. Interning a resolved unit PATH
    through it baked that path into every binary we emit — and the path carries
    ExeDir, which comes from ParamStr(0), so the same compiler compiling the
    same source emitted DIFFERENT bytes depending on how it had been invoked
    (`./compiler/pascal26` vs an absolute path: 32 data bytes apart). That is
    what made the --threadsafe self-host job red while the plain one stayed
    green — the plain chain happens to run both generations from the same
    directory with equal-length names, so its interned paths matched by luck.
    bug-a-the-compilers-output-depends-on-argv0

    A key table has no Data[] side: same identity semantics, nothing emitted,
    and the emitted binary stops depending on where the compiler binary sits. }
  { --- declaration type descriptor (see ParseDeclTypeDesc in pasparser_decl.inc) ---
    One parsed type, held between "read the type" and "allocate a symbol for
    each name". Global for the same reason the LastType* side channel is: the
    two steps are adjacent by construction, so there is nothing to nest. Fill it
    with ParseDeclTypeDesc, consume it with AllocFromDeclTypeDesc, do not carry
    it across another type parse. }
  VDTk           : TTypeKind;
  VDElemTk       : TTypeKind;
  VDIsArr        : Boolean;
  VDIsDyn        : Boolean;
  VDIsArrND      : Boolean;
  VDArrLo        : Integer;
  VDArrHi        : Integer;
  VDDynDepth     : Integer;
  VDElemDynDepth : Integer;
  VDElemRowLen   : Integer;
  VDElemRowLo    : Integer;
  VDElemRowAi    : Integer;
  VDElemProcSig  : Integer;
  VDAliasIdx     : Integer;  { the alias row the declared type resolved through, else -1. Captured from LastTypeAlias at the END of ParseDeclTypeDesc rather than read at the allocation site, because the two are separated by AllocVar/AllocArray/AllocDynArray -- any of which may parse nothing but does call into code that runs ParseTypeKind for an initializer. A LastType* read at the far end is the stale-channel shape this file's own comments warn about for LastTypeSemId. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  VDElemEnumId   : Integer;  { array element's enum type index, else -1 -> SymElemEnumId }
  VDArrAi        : Integer;  { the ArrType row a variable's named array type resolved to -> SymArrAi, PLUS ONE; 0 when the type was spelled inline or is not an array. Biased for the reason AliasSemId and UClsHelperArrAi are: SetLength zero-fills, 0 is a VALID ArrType row, and every symbol that is not a declared array variable would otherwise read as row 0. Reset per declaration beside VDIdxTk. }
  VDIdxTk        : Integer;  { the declared array's dimension-0 INDEX type -> SymArrIdxTk. Reset per declaration beside VDElemEnumId; filled either from the named type's ArrTypeIdxTk or from LastArrIdxTk after the inline `[..]` list. }
  VDIdxEnumId    : Integer;  { its enum type index when VDIdxTk is Ord(tyInteger) -> SymArrIdxEnumId. }
  VDNdCnt        : Integer;
  VDNdDimLo      : array[0..MAX_ARR_DIMS-1] of Integer;
  VDNdDimSpan    : array[0..MAX_ARR_DIMS-1] of Integer;

  { Scratch for ArrTypeDimList: a named FIXED array type's dimensions in
    NORMALISED form -- N entries for an N-D type, one entry for a 1-D one -- so
    the declaration paths that merge a named array type into an enclosing
    dimension list never repeat the `NDims >= 2` branch. Global rather than a
    var parameter because the three callers each keep their own dim list in a
    differently-named local array, and read this one straight after the call. }
  ArrDimListCnt  : Integer;
  ArrDimListLo   : array[0..MAX_ARR_DIMS-1] of Integer;
  ArrDimListSpan : array[0..MAX_ARR_DIMS-1] of Integer;

  KeyStrs  : array[0..MAX_KEYS-1] of AnsiString;
  KeyCount : Integer;
  { The IDENTITY each compiled unit is deduped on, which is not always its name.
    A path-form reference (`uses './x.c'`, `#include "r1/math.pas"`) is keyed on
    the normalised path it resolves to, because the base name it would otherwise
    key on is shared with any other directory's file of that name — and with the
    ENCLOSING unit, which is how `unit hello_ext` pulling `./hello_ext.c` hit the
    already-compiled guard against itself and silently never loaded the C.
    Split out of CompiledUnits so that array can go on meaning the unit NAME: the
    C mangled-name collision check and the scope-rank scan both read it as one,
    and the old `@cpath:` key space made it lie for .c/.h path forms.
    refactor-a-one-resolved-file-identity-for-a-translation-unit. }
  CompiledUnitKey : array[0..MAX_UNITS - 1] of Integer;
  CompiledUnitCount : Integer;

  { ===== THE UNIT LOAD STACK, and the deferred implementation sections it
    makes possible =====

    A unit cycle CLOSED THROUGH AN `implementation` uses clause is the legal
    and standard form of mutual unit recursion -- it is the entire reason
    Pascal splits `uses` in two. `unit A`'s INTERFACE uses `B`; `unit B`'s
    IMPLEMENTATION uses `A`. Measured 2026-09-10 with
    tools/fpc_compiler_corpus_probe.sh: this is the FIRST failure of 158 of
    the 207 units of FPC's own compiler, 76% of the corpus, against 8 for the
    second-largest cause.

    NOTHING WAS BEING HIDDEN -- IT HAD NOT BEEN READ. The already-compiled
    guard in ParseUsesUnitBody marks a unit BEFORE parsing it, so on reaching
    `B`'s implementation `uses A` the loader correctly answers "A is already
    in hand" and exits. At that instant A's interface has been parsed only as
    far as its OWN `uses B` line, so A's declarations genuinely do not exist
    yet. That is why this was never a lookup fix: what makes the cycle legal
    in FPC is ORDER -- every interface is complete before any implementation
    is parsed.

    So B's implementation section is DEFERRED and replayed the moment A's
    interface completes, which is the narrowest point that restores FPC's
    order. UnitLoad* is the stack that answers "is A still in progress, and
    is its interface done"; DefImpl* is the parked section.

    WHY A SNAPSHOT AND NOT A RE-LOAD: by the time the replay runs, B's own
    per-unit modes have been restored to its CALLER's -- case sensitivity,
    Delphi mode, {$PACKRECORDS}, the range/overflow check flags -- and a body
    emitted under the wrong ones is wrong SILENTLY. Lexing is already done
    (the tokens are in the shared stream and B's own {$define}s were resolved
    against them), so what a replay needs is exactly this: a token position
    and the modes that outlive lexing. DefImplMode is one flat array with a
    stride rather than sixteen parallel ones; DefImplSaveModes/RestoreModes
    are its only readers.
    bug-p-a-unit-cycle-closed-through-an-implementation-uses-cannot-see-the-other-interface }
  UnitLoadIdx       : array[0..MAX_UNIT_LOAD_DEPTH - 1] of Integer;
  UnitLoadIfaceDone : array[0..MAX_UNIT_LOAD_DEPTH - 1] of Boolean;
  UnitLoadCount     : Integer;
  { Set by ParseUsesUnitBody when an ALREADY-MARKED unit turns out to still be
    on the load stack with an incomplete interface, read (and cleared) by the
    implementation-section `uses` arm in ParseUnit. -1 means no wait. It is a
    global rather than an out-parameter because the two sites are separated by
    ParseUsesClause, which parses a LIST and has no business carrying it. }
  CycleWaitUnit     : Integer;
  DefImplUnitIdx    : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplWaitOn     : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplTokPos     : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplPendPtr    : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplName       : array[0..MAX_DEFERRED_IMPLS - 1] of AnsiString;
  DefImplSrcBase    : array[0..MAX_DEFERRED_IMPLS - 1] of AnsiString;
  DefImplUnitDir    : array[0..MAX_DEFERRED_IMPLS - 1] of AnsiString;
  DefImplDone       : array[0..MAX_DEFERRED_IMPLS - 1] of Boolean;
  { where the parked unit's own initialization and finalization go in InitProcs
    and FiniProcs: the place it had when it parked; -1 = at the end }
  DefImplInitAt     : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplFiniAt     : array[0..MAX_DEFERRED_IMPLS - 1] of Integer;
  DefImplReplaying  : Integer;   { the slot being replayed + 1, 0 = none }
  { the rows past MAX_DEFERRED_IMPLS are the LazyUnits' }
  DefImplMode       : array[0..(MAX_DEFERRED_IMPLS + LAZY_UNIT_MAX) * DEFIMPL_MODE_STRIDE - 1] of Integer;
  DefImplCount      : Integer;
  CurrentUnitIdx : Integer; { Strs[] name while parsing an imported unit, else -1 }
  { `uses 'name' as alias` table: a qualifier `alias.Sym` resolves to the real
    unit's symbols. UnitAliasName[k] = Strs[] idx of the (lowercased) alias,
    UnitAliasReal[k] = Strs[] idx of the real unit (= its SymUnitIdx tag). }
  { 256, not 64: a real application's imports plus the shim substitutions fill
    the table, and an alias that does not fit is silently DROPPED — `from
    tkinter import ttk` then stopped registering, so every `ttk.Widget(...)`
    resolved somewhere else and failed at RUN time with no diagnostic. The
    overflow is now also reported (see ParseUsesUnit / PyParseOneImport).
    MAX_UNIT_ALIASES so the bound is named in one place. }
  UnitAliasName : array[0..MAX_UNIT_ALIASES-1] of Integer;
  UnitAliasReal : array[0..MAX_UNIT_ALIASES-1] of Integer;
  { 0: every module sees the row. Else the CurrentUnitIdx + 2 of the only one
    that does: `from . import json` in a package that has a json.py. }
  UnitAliasFor  : array[0..MAX_UNIT_ALIASES-1] of Integer;
  UnitAliasCount : Integer;
  { Multidim `SetLength(a, d1, d2, ...)` scratch: the parsed size-expr AST nodes
    for one SetLength call (not nested, so a single shared buffer is safe). }
  SetLenDimNode : array[0..31] of Integer;
  SetLenDimN : Integer;
  { Synthesized unit initialization procs, in dependency (post-uses) order.
    Called at program entry before the main body so unit globals get set up. }
  InitProcs : array[0..MAX_UNITS - 1] of Integer;
  InitProcCount : Integer;
  { wasm32 only: the program-body chunk before which the InitProcs run. The
    driver's EmitCallProc loop emits machine code, and a wasm32 `main` is
    synthesised from its chunks instead, so without this no unit's
    initialization section ran on wasm32 at all (textfile's Output.Handle
    stayed 0, and every Text write was EBADF on stdin: Runtime error 9). }
  WasmUnitInitSet : Boolean;
  WasmUnitInitAt : Integer;
  WasmMainChunkCount : Integer;   { ir_codegen_wasm32.inc's WasmMainChunk count }
  { wasm32 only: the finalizer runner `main` calls after the body's last chunk
    (-1 = none). The drivers' normal-exit call to it is EmitCallProc machine
    code, which wasm32 drops, so no unit finalization -- and so no Nil Python
    atexit handler -- ever ran there. }
  WasmFiniRunner : Integer;
  WasmFiniRunnerSet : Boolean;
  { Synthesized unit `finalization` procs, in registration (dependency) order;
    run in REVERSE at program exit — normal main-body fall-off AND Halt —
    mirroring FPC (bug-unit-finalization-not-executed). FiniRunnerProc is the
    __pxx_run_finalizers shell every exit path calls: registered lazily (a
    Halt site can lower before all units are parsed), body emitted after the
    main body, guarded by a BSS flag so a Halt inside a finalizer cannot
    recurse. }
  FiniProcs : array[0..MAX_UNITS - 1] of Integer;
  FiniProcCount : Integer;
  FiniRunnerProc : Integer;
  FiniGuardSym : Integer;
  { COM-interface `as`-cast temps materialised in the MAIN program body (CurProc<0,
    so skGlobal — no scope-exit cleanup). Each is AddRef'd on creation and released
    at program exit, matching FPC's end-of-main temp lifetime
    (bug-pascal-mainbody-ascast-temp-finalization-timing). }
  MainBodyIntfTempSym : array[0..1023] of Integer;
  MainBodyIntfTempCount : Integer;
  { By-value INTERFACE argument temps whose end-of-statement release has not
    been emitted yet. A STACK, not a list: entries are pushed while an
    expression's arguments are lowered and popped when the statement containing
    them is finished, so `f(a, g(b))` releases g's temp and f's temp at the same
    boundary rather than releasing one mid-expression. IRReset clears it per
    body, so nothing can name a symbol from another stack frame. }
  PostCallIntfSym : array[0..255] of Integer;
  { REC_NONE = a bare interface temp (released with PXXIntfRelease); a real
    record id = a by-value RECORD temp with managed fields, finalized with the
    zero-source IR_COPY_REC_MANAGED. Same queue, same boundary — the two differ
    only in what "release this temp" means.
    bug-a-by-value-record-arg-temp-outlives-the-call }
  PostCallIntfRec : array[0..255] of Integer;
  PostCallIntfCount : Integer;
  { NilPy names that a def can bind anew while another routine runs, as
    ':a:b:' -- declared `nonlocal`; declared `global`, or attributes assigned
    outside `__init__`. An argument read from one is held during the call. }
  PyRebindLocals, PyRebindShared : AnsiString;
  SourceFileDir : AnsiString;
  { The DOTTED spelling of the NilPy module path the next ParseUsesUnit call is
    about to resolve — `mypkg.core.bus` for the unit name `mypkg_core_bus`.
    The mangling that produces the unit name is lossy (`a.b_c` and `a_b.c` both
    give `a_b_c`), and a package on disk has to be found by PATH, so the
    resolver needs the original. Set by PyConsumeDottedModule, read and cleared
    by ParseUsesUnitBody, and used only when re-mangling it reproduces the unit
    name it arrived with — so a stale value (a module path consumed and then
    ignored, e.g. `import typing`) cannot steer a later, unrelated import.
    feature-nilpy-dotted-imports-resolve-to-source-files }
  PyDottedImport : AnsiString;
  { Leading-dot count of the relative import being resolved: 0 = absolute,
    1 = `from .mod`, 2 = `from ..mod`, N = N-1 package levels UP. Claimed and
    cleared by ParseUsesUnitBody exactly like PyDottedImport above, so a stale
    value cannot steer a later unrelated import.

    Level 1 needed nothing — "this package" is CurUnitDir, which the sibling
    probe already searches — so the dots were simply skipped, and the note on
    PyRelativeImportLevel called that "the closest available one for `..`".
    It is not close enough: `from ..constants import X` was then looked up in
    the SUBpackage's own directory, where it does not exist, and html5lib's
    filters/ and treewalkers/ reach their parent that way throughout.
    bug-a-package-and-sibling-module-resolution-is-the-corpus-wall }
  PyRelativeLevel : Integer;
  { WHICH LANGUAGE the `uses` about to be resolved was written in — and, more
    to the point, WHETHER it came from a NilPy `import` statement at all.

      ''    not a NilPy import: a Pascal `uses`, a C `#include`, the ambient
            and auto-injected units, the `mimic_` re-entry. Resolution is
            unchanged, byte for byte.
      'py'  a bare NilPy `import X`. Python only — .py/.npy, host headers and
            the mimic_ shims — with the .pas chain reachable only for the units
            PyRtlUnitServesPython lists.
      'pas' / 'c'  an explicit NilPy `import 'x.pas'` / `import 'x.c'`: that
            language's chain only, and the Python probes are skipped.

    Set by the NilPy import parser, claimed and cleared at the top of
    ParseUsesUnitBody exactly like PyDottedImport above, so the nested parse of
    whatever this resolves to cannot inherit it.

    A GLOBAL SET AT THE CALL SITE, and not a predicate, because the two
    predicates that look like they answer this do not. `isNilPy` is true for the
    WHOLE compilation — including the nested `uses` of every Pascal RTL unit a
    NilPy program drags in, so gating on it blocks lib/rtl/re.pas's own
    `uses sysutils` and fails nowhere near an import. `NilPyUserCode` is false
    while parsing an imported .py module, whose imports are just as Python as
    the main program's. The question is about the CALL SITE, so the call site
    records it. }
  PyImportLang : AnsiString;
  { Base name (no dir, no ext) of the source file currently being lexed; used to
    resolve the `*` in $R *.lfm / $R *.res to the current unit. }
  CurSrcBaseName : AnsiString;
  { Directory of the source file whose `uses` clause is being parsed; path-form
    unit references (uses './sub/unit') resolve relative to it. Saved/restored
    around each nested unit parse, like CurSrcBaseName. }
  CurUnitDir : AnsiString;
  { The PACKAGE-RELATIVE virtual path of the Python module being parsed, as
    `__file__` should report it: `mypkg/inner.py` for a module inside a package,
    `inner.py` for a top-level one, '' while not parsing a Python module.
    Saved/restored around each nested unit parse exactly like CurUnitDir, which
    is set beside it.

    WHY A SEPARATE GLOBAL RATHER THAN DERIVING IT AT THE LOWERING SITE. The unit
    NAME cannot answer this: dots are mangled to underscores when a module is
    reached by a dotted import (PyConsumeDottedModule, PyPackageSubmoduleKey), so
    `import mypkg.inner` registers `mypkg_inner` while `from . import inner`
    registers the bare `inner` -- and whichever spelling compiles the file FIRST
    wins, because the second hits the resolved-path dedupe and becomes an alias
    without re-parsing. Measured 2026-09-22, one program, two import orders:
    `__file__` came back `<dir>/mypkg_inner.py` or `<dir>/inner.py` for the SAME
    module, neither matching CPython's `<dir>/mypkg/inner.py`. Unmangling is not
    a repair either -- a module name may legitimately contain an underscore, so
    `mypkg_inner` is ambiguous between `mypkg/inner` and a top-level
    `mypkg_inner`. The resolved PATH is the only unambiguous source, and it is
    only in scope where the unit is parsed.

    RELATIVE, NEVER THE RESOLVED PATH. Interning a unit's absolute path baked
    ExeDir into every binary and made our output argv0-dependent
    (bug-a-the-compilers-output-depends-on-argv0; see CompiledUnitFile above).
    Only the fragment below SourceFileDir is emitted, so two builds of the same
    tree from different directories produce identical bytes. A module resolved
    from a -Fu library root has no meaningful fragment and falls back to its
    basename, which is the pre-2026-09-22 behaviour.

    The extension is forced to `.py` rather than taken from the file, because a
    NilPy source is `.npy` on disk and Python code that inspects `__file__`
    expects `.py`. test_nilpy_file_dunder asserts exactly that.
    decide-n-what-does-dunder-file-mean-for-a-module-inside-a-package }
  CurUnitPyRel : AnsiString;
  { The dotted names of the Python modules read, by unit: `|12=pkg.sub.mod|`. }
  PyUnitMods : AnsiString;
  { -fsigned-char / -funsigned-char: 1 = signed, 0 = unsigned, -1 = follow the
    target's psABI (see CPlainCharSigned in cparser.inc). }
  CCharSignedOpt : Integer;
  CWrapV : Boolean;   { -fwrapv / -fno-strict-overflow: int + - * and << wrap to 32 bits before they are widened }
  { Selected compile target (TARGET_*). Default TARGET_X86_64. }
  TargetArch : Integer;
  { Selected platform/OS (PLATFORM_*). Default PLATFORM_POSIX; derived from the
    target (esp targets / --esp-profile=bare -> PLATFORM_ESP) unless --platform=
    overrides. Set explicitly = PlatformExplicit True (suppresses derivation). }
  TargetPlatform : Integer;
  PlatformExplicit : Boolean;
  KernelExplicit : Boolean;   { an --os= was given; else the native OS applies (ApplyNativeKernel) }
  { RTL-over-libc lowering mode (--rtl-libc). Routes IR_SYSCALL through libc's
    syscall(3) instead of emitting the raw `syscall` instruction, so the binary
    reaches the kernel only through the system C library -- the supported
    boundary on every mainstream OS except Linux. OPT-IN: raw-syscall stays the
    default and must stay bit-identical, because it is what the self-host gate
    and the libc-free Linux identity rest on.
    The two synthetic imports the lowering needs. They are ordinary external
    Procs[] entries manufactured by EnsureLibcSyscallProcs -- no Pascal source
    declares them -- so the existing ExternalProc[]/ProcLibrary[] path emits the
    DT_NEEDED and PLT slot with no elfwriter change. -1 = not yet created.
    feature-port-rtl-over-libc }
  RtlOverLibc : Boolean;
  RtlRawExplicit : Boolean;     { --rtl-raw: --os=openbsd without libc }
  { --os=openbsd --rtl-libc: the translator's bottom calls libc's wrappers
    instead of making syscalls (PXX_OBSD_LIBC in obsdabi.pas), and the output
    is a dynamic executable on ld.so. The pxx TLS block is the executable's
    PT_TLS, so ld.so places it at fs - TlsLibcSpan (variant II) and libc
    keeps fs:0 for its own thread block. RtlOverLibc itself is cleared: the
    Linux syscall(3) thunk is not used. x86-64 only, no --threadsafe yet. }
  KernelLibc : Boolean;
  { The kernel the output runs on (KERNEL_*), independent of TargetPlatform,
    which picks the RTL's PAL directory. KERNEL_FREEBSD keeps the posix PAL and
    the Linux-ABI RTL unchanged: every kernel entry goes through the same
    shared thunk --rtl-libc uses, and the thunk calls PXXFbsdSyscall
    (compiler/builtin/fbsdabi.pas), which translates the Linux call to the
    FreeBSD one. x86-64 only. feature-port-freebsd-native }
  TargetKernel : Integer;
  { The in-program translator's proc (PXXFbsdSyscall or PXXObsdSyscall) when
    TargetKernel is not Linux. The name is historical: FreeBSD came first. }
  FbsdSyscallProcIdx : Integer;
  LibcSyscallProcIdx : Integer;
  LibcErrnoProcIdx : Integer;
  LibcFflushProcIdx : Integer;   { libc$fflush, see EnsureLibcFflushProc }
  { --rtl-libc emits `call <thunk>` at each syscall site and appends the ONE
    thunk after all code is emitted, patching these rel32 fields. Out-of-line
    rather than inline because the sequence is ~140 bytes: inlining it grew
    EmitSyscall from 2 bytes to ~140 and silently overflowed unrelated rel8 jump
    patches that span a syscall (bug-a-a-rel8-jump-patch-truncates-silently-
    when-its-span-grows). A 5-byte call moves no span, and the body exists once
    instead of at 43 sites. }
  LibcSyscallCallPos : array[0..MAX_CALLFIX-1] of Integer;
  LibcSyscallCallCount : Integer;
  LibcSyscallThunkAddr : Integer;
  { Xtensa ABI selector. Call0 remains the bare-target default; ESP-IDF uses
    the windowed ABI. }
  XtensaABI : Integer;
  { True once --xtensa-abi= was spelled. A NAMED xtensa chip on the IDF
    platform defaults to windowed only when it is False, so an explicit
    --xtensa-abi=call0 still means call0. }
  XtensaAbiExplicit : Boolean;
  { Xtensa integer divide policy. Default False was documented as "native
    quos/rems (LX7 / ESP32-S2/-S3 baseline)", True (via --xtensa-cpu=lx6) as
    routing div/mod through __pxx_divsi3/__pxx_modsi3 "for ESP32 classic (LX6),
    which has the multiply option but not the divide option".

    BOTH HALVES OF THAT ARE WRONG, measured 2026-09-28. (a) The LX6 HAS the
    divide option: Espressif's gcc emits quos/rems for esp32 at -O2 and its
    assembler accepts quos for esp32. Note the contradiction that was already
    sitting in this file -- the XtensaSoftMulHigh comment below says all eight
    qemu-xtensa cores "DO have the divide option", which cannot be true of a
    part that lacks it. (b) The "native quos/rems" default does not happen on
    ANY xtensa target: pxx emits no quos/quou/rems/remu for esp32, esp32s2 or
    esp32s3, with 32-bit operands and an unfoldable divisor, so the four
    codegen sites that read this flag are never reached and the flag changes
    nothing. Where div/mod ARE lowered is not yet identified.
    bug-a-xtensa-cpu-lx6-is-a-no-op-and-its-premise-is-wrong }
  XtensaSoftDivide : Boolean;
  { Xtensa 32-bit multiply-high policy, and a SIBLING of XtensaSoftDivide
    rather than a facet of it — that pairing is the finding, not a filing
    convenience. Default False = native `muluh` (the MUL32HIGH option, present
    on every shipping ESP32 LX6/LX7 part). True (via --xtensa-soft-mulhigh)
    expands high(a*b) into a shift/mask/mull sequence.

    It exists because NO qemu-xtensa core implements MUL32HIGH: measured
    2026-08-29 against qemu-xtensa 10.2.1, all EIGHT cores it exposes SIGILL on
    `muluh` while all eight run quos/rems. So the two gaps are INDEPENDENT, and
    that is why this is a capability flag and not a value on the --xtensa-cpu=
    axis. A cpu= value asserts a package of capabilities by naming a part, and
    the package is exactly what is false here — a bundled flag would have
    claimed something about divide that no core it named actually lacks. The
    next capability that splits would have wanted to attach to the same value
    and claimed more than was measured.

    Opt-in, because it is a property of the EMULATOR and of no chip: under it
    the oracle is not bit-identical to hardware for multiplies, so any verdict
    produced with it set must name the flag.
    feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle }
  XtensaSoftMulHigh : Boolean;
  { --xtensa-long-calls: reserve the ~20-byte long form at every FORWARD
    internal call instead of a three-byte CALLn. Off by default and the default
    path is byte-identical, because the cost is paid by every program including
    the ones that fit. See bug-a-xtensa-cannot-widen-a-forward-call-... }
  XtensaLongCalls : Boolean;
  { --xtensa-no-density: emit only 3-byte instructions. By default the six
    commonest instructions (movi, l32i, s32i, mov, addi, add) take their 2-byte
    density-option form when the operands fit; every ESP32 xtensa core (LX6,
    LX7) has the option. The switch exists for A/B size measurements and to
    rule density out when chasing a miscompile. }
  XtensaNoDensity : Boolean;
  { --xtensa-no-fp-rebias: keep every windowed body at the fixed a7 bias
    (XT_FP_BIAS) instead of the per-body choice (XtChooseFpBias). For A/B size
    measurements and for ruling the re-bias out of a miscompile. }
  XtensaNoFpRebias : Boolean;
  { Nesting depth of XtensaWideBegin/XtensaWideEnd: while > 0 every
    instruction is emitted in its 3-byte form. For hand-written sequences that
    branch by a fixed byte count over the instructions in between. }
  XtensaWideDepth : Integer;
  { Literal reuse inside one Xtensa body (-O2). EmitLoadConstXtensa,
    EmitLoadDataRefXtensa and EmitLoadGlobAddrXtensa record each inline
    literal they emit here, and a later load of the same (kind, value) in the
    same body is one L32R back to it instead of a jump, padding and a fresh
    word. XtLitOn is set per relaxation attempt of IREmitMachineCodeXtensa and
    cleared on its exit, so a literal is only reached from code emitted in
    the same contiguous pass: DCE removes whole bodies, and a rewound attempt
    or another body never sees a stale position. Literals patched after
    emission (frame size, alloca reserve, label deltas) do not go through the
    three helpers and are never shared. }
  XtLitOn : Boolean;
  XtLitCount : Integer;
  XtLitKind : array[0..255] of Byte;
  XtLitVal : array[0..255] of Int32;
  XtLitPos : array[0..255] of Integer;
  { --rv32-long-calls: keep the eight-byte auipc+jalr form at every FORWARD
    jump and every internal call on --platform=esp. Without it those sites are
    one four-byte JAL (+-1 MiB), and a site whose target turns out to be
    farther is a compile ERROR naming this flag -- never a truncated offset.
    Hosted riscv32 always uses the long form; see Rv32ShortSlots. }
  Rv32LongCalls : Boolean;
  { --rv32-short-calls: the four-byte form on --platform=esp for a NilPy
    program too, whose default is the pair (see Rv32ShortSlots). }
  Rv32ShortCalls : Boolean;
  { Code offset + 1 of the shared riscv32 epilogue tail (0 = none emitted):
    `mv sp,s0; lw s0,8(sp); lw ra,12(sp); addi sp,16; ret`, once, ahead of
    every body, so a proc's epilogue ends in one jal to it. See
    EmitRv32LeaveStub. }
  Rv32LeaveStubAt : Integer;
  { Per symbol: this scope exit already released it through
    PXXStrDecRefMask (Rv32ReleaseStringLocalsMasked), so the per-local
    PXXStrDecRef arm skips it. Rewritten at every scope exit. }
  Rv32MaskReleased : array of Boolean;
  { Xtensa single-precision hardware FPU. Default False = single-width float ops
    go through the soft kernels (correct on EVERY xtensa part, incl ESP32-S2
    which has NO FPU). True (via --xtensa-fpu) lowers single +,-,* to the
    hardware add.s/sub.s/mul.s (ESP32 / ESP32-S3 only); single /, comparisons and
    conversions stay soft (no HW single divide/compare-to-AR path wired). Opt-in
    because FPU presence can't be inferred from the cpu flag (S2 has none). }
  XtensaHasFpu : Boolean;
  { {$FASTDOUBLES ON} — compute Double +,-,* through the hardware single FPU
    (round-trip d2s/op.s/s2d) instead of the soft-double kernels. Lossy (single
    precision); default OFF. Only meaningful on xtensa with --xtensa-fpu (single
    HW, double soft); no-op on riscv (both soft) and double-native targets. }
  XtensaFastDoubles : Boolean;
  { Windowed-ABI expression stack: a constant-sp function keeps its stack
    pointer fixed (the window overflow/underflow handlers spill the caller's
    a0-a3 to [sp-16], so sp must not move). Temporaries live at sp-relative
    positive offsets inside a reserved frame region; XtSpillDepth is the
    current byte offset, reset per proc. Call0 keeps the moving-sp stack. }
  XtSpillDepth : Integer;
  { High-water mark of XtSpillDepth for the routine being emitted, so the
    prologue can reserve what this routine actually uses instead of the worst
    case. Reset by EmitProcPrologue, read by PatchProcPrologue — which runs
    after the body, and nested routines are emitted BEFORE their parent's
    prologue, so the two never interleave. }
  XtSpillMax : Integer;
  { Windowed-ABI exception frames: one 64-byte slot per lexical `try` depth in
    the body being emitted (slot 0 is the proc cleanup frame), allocated on
    first use and reset with XtSpillDepth. XtExcSlotOwner is the CurProc the
    table belongs to; -2 means empty. See XtensaExcFrameAddrW. }
  { Bytes XtensaLoadArgRegsWindowed lowered sp by for a call passing more
    argument words than XT_OUTARG_REGION holds; 0 for every ordinary call.
    XtensaCallDoneWindowed restores it after the call. }
  XtCallSpExtra : Integer;
  { Bytes of outgoing-argument space reserved at sp+0 of the windowed body
    being emitted; the expression stack starts right above it. A procedure
    reserves exactly what its widest call needs (XtCallOverflowMax, found by
    one emission pass and applied on the next), which for most is nothing, so
    their spill slots start at sp+0, inside the 0..60 reach of
    l32i.n/s32i.n. The main body's entry stub is never patched and keeps
    XT_OUTARG_REGION.

    NOT the sp-drop path instead: lowering sp around a call is unsafe when the
    callee raises. While sp is low, a window overflow spills the CALLER's
    a0-a3 below the lowered sp; longjmp restores sp with a plain move, so the
    next underflow reads them from below the original sp and restores a
    garbage frame pointer. Measured 2026-10-16: a NilPy sort key that raises
    (test_nilpy_sort_is_stable_and_n_log_n, windowed) segfaulted in
    pybound_pair_call_kw. }
  XtOutargRegion : Integer;
  { The windowed a7 bias IN FORCE at the current emission point: XT_FP_BIAS
    from the prologue, or the body's own choice once its start has moved a7
    (IREmitBodyXtensa, XtChooseFpBias). Every frame-slot helper reads this,
    never the constant. }
  XtFpBias : Integer;
  { First-pass record of the frame slots a body touches, for XtChooseFpBias:
    symbol offset and access width (0 = an address). }
  XtFpRec : Boolean;
  XtFpN : Integer;
  XtFpOff, XtFpSz : array of Integer;
  XtFpLastProbe : Integer;
  { Overflow argument words (past six) of the widest windowed call emitted in
    the current pass of the body. }
  XtCallOverflowMax : Integer;
  { IR_ALLOCA on xtensa (feature-a-port-alloca-to-xtensa). WINDOWED places each
    alloca's block just above the reserved expression/argument region, at
    new sp + XtSpillMax -- and XtSpillMax is final only after the body, so every
    alloca loads that offset from a LITERAL whose position is recorded here and
    which PatchProcPrologue fills in, as it does the frame size. Reset per body
    emission attempt (IREmitMachineCodeXtensa re-emits on relaxation). CALL0
    moves sp for every push, so it uses the riscv32 model instead: a frame word
    holding where the expression stack starts, a15-relative; 0 = no alloca. }
  XtAllocaLit : array[0..63] of Integer;
  XtAllocaLitCount : Integer;
  XtAllocaBaseOff : Integer;
  XtExcSlotOwner : Integer;
  XtExcSlotSet : array[0..XT_EXC_MAX_SLOTS - 1] of Boolean;
  XtExcSlotOff : array[0..XT_EXC_MAX_SLOTS - 1] of Integer;
  { Emit a relocatable ET_REL .o instead of a linked ET_EXEC image
    (--emit-obj, or inferred from a .o output name). esp32 targets only. }
  EmitObjMode : Boolean;
  { --link: consume pxx's own x86-64 .o files and write a static executable
    (Route 2 of feature-a-pxx-cannot-link-its-own-objects). elfreader.inc. }
  LinkMode : Boolean;
  LinkOutPath : AnsiString;   { --link -o <out>; '' means the LAST argument is the output }
  LinkEntryName : AnsiString; { --link -e <sym> / --entry=<sym>; '' = _start, else a synthesised one }
  LinkDefsyms : AnsiString;   { --link --defsym=NAME=EXPR, one per line: EXPR is symbols and numbers joined by + and - }
  LinkGcSections : Boolean;   { --link drops unreachable sections; --no-gc-sections keeps them }
  LinkWrapSyms : AnsiString;  { --link --wrap=SYM, ld's: '|SYM|SYM2|'; ElfLnkWrapName }
  { True while the x86-64 encoder is writing into AsmBytes (inline asm) rather
    than into Code. EmitGlobRef's rip-relative peephole must not look back at
    Code[CodeLen-1] then -- the ModRM/SIB it would be rewriting is not there.
    Lives here rather than in x64enc.inc because emit.inc is included first. }
  EncToAsmBuffer : Boolean;
  { --image-base: where an x86-64 static ET_EXEC (writeELF, and --link's
    writer) loads. LOAD_ADDR unless asked. Gibix needs >= 2^39: Ginux maps user
    memory only in [2^39, 2^40), and its ld.so already sits at 0x400000. }
  ImageBase      : Int64;
  ElfCodeVA      : Int64;   { code VA writeELF used; -1 until it runs (--proc-map) }
  PxxDbgIrDumps  : Integer; { bodies PXXDBG=a.ir dumped; 0 at the end = say so }
  { --load-offset: --link --freestanding writes p_paddr = p_vaddr - LoadOffset
    on every PT_LOAD and the PT_NOTE (GNU ld's AT(ADDR(sec) - KERNEL_VMA)), so
    a PVH loader places a kernel-half image at its physical address. 0 = off. }
  LoadOffset     : Int64;
  { --ldso-runnable: add the minimal PT_DYNAMIC (WriteLdsoBlock) so ld.so can
    start the static image as `ld.so prog args`. }
  LdsoRunnable   : Boolean;
  EmitSharedMode : Boolean;   { --shared: x86-64 ET_DYN .so output. NOT the .asm
                                frontend only, which is what this said until
                                0419bab94 taught writeELFSharedX64 about compiled
                                sources -- a Pascal, C or NilPy program reaches
                                it now and the stale half of that sentence is
                                what made the writer look narrower than it is. }

  { Code offsets of the init and fini thunks, or -1 when there are none (every
    build whose frontend has not emitted them, which is every non---shared,
    non---emit-obj one). A shared library has no ELF entry point by design and
    an object has none either: in both cases the initialisers are compiled in
    and nothing calls them unless the FILE says so, so every piece of pre-main
    state stayed unset while the code to set it sat in the image unreachable.
    Offsets and not addresses, because the writer is the only thing that knows
    where .text lands.

    ONE THUNK, TWO CARRIERS, AND THAT IS THE POINT. A .so is told through the
    dynamic section (DT_INIT / DT_FINI); an object has no dynamic section and is
    told through .init_array, which the LINKER aggregates and the host C runtime
    walks. The thunk itself is identical because the two carriers agree on the
    calling convention -- glibc calls a DT_INIT and an .init_array entry alike,
    under the ordinary C ABI with (argc, argv, envp). Naming these `Shared*` was
    accurate for one carrier and became wrong the moment the second arrived.
    bug-a-c-a-shared-library-never-runs-its-initialisation
    bug-a-c-an-emit-obj-object-linked-into-a-non-pxx-program-never-runs-its-initialisers }
  InitThunkOff  : Integer;
  FiniThunkOff  : Integer;
  EmitAsmTextMode : Boolean;  { -S: also write <outFile>.s, a best-effort x86-64
                                 disassembly of whatever codegen just produced
                                 (feature-asm-textual-emit-mode, head 2) }
  { ESP32 bare-metal profile (--esp-profile=bare): emit a self-contained
    ET_EXEC image targeting the SoC SRAM map (code/data/bss/stack in IRAM),
    bootable directly via `qemu-system-* -M esp32c3 -kernel`, with no ESP-IDF
    runtime. The entry stub sets sp; output (PutC) goes to UART0 MMIO from the
    program itself. Defines PXX_ESP_BARE for the source. xtensa/riscv32 only. }
  EspBareBoot : Boolean;
  EspFreestandingObj : Boolean;   { --freestanding --emit-obj on riscv32/xtensa:
                                    the bare runtime, the chip's own ABI, no
                                    app_main entry (compiler.pas) }
  { Set once the first write/writeln has been reported as a no-op on an ESP
    profile, so the diagnostic is one per compilation rather than one per
    statement. The no-op itself is INTENDED and documented (docs/targets/
    esp32.md:70, "writeln/readln are intentionally no-ops -- there is no
    console"); what was not intended is the SILENCE. Measured 2026-09-18:
    empty.pas and a writeln hello-world compile BYTE-IDENTICALLY on
    --esp-profile=bare for both esp32c3 and esp32s3, and the compiler prints
    `ok:` with exact byte counts either way, so a flashed image boots into
    nothing having been told it was fine. That is the same signature as the
    ENOSPC-lies-green case CLAUDE.md names: `ok:` plus exact byte counts is
    not evidence that anything was emitted.
    bug-a-uPXX_MANAGED_STRING-on-esp-bare-emits-an-empty-image-and-says-ok }
  EspWriteNoopWarned : Boolean;
  { --no-default-rtl: suppress the default standard-unit surface (textfile +
    its builtin numeric-format backing). Set for compiler self-build, where
    textfile would drag the PAL platform_backend onto a search path the
    bootstrap does not provide, and the compiler relies on builtins only. }
  NoDefaultRtl : Boolean;
  { writeELF32Rel scratch: per-proc / per-external .strtab name offsets
    (globals, not locals — 64KB each would strain the self-hosted stack). }
  ObjProcStrOff : array of Integer;
  { The data half of the object symbol table, indexed by SYMBOL index the way
    ObjProcStrOff is indexed by proc index. It cannot share ObjExtStrOff: that
    array is indexed by procIdx through ExternalProc[], so the existing
    externals group is function-only by construction and a data import needs a
    group of its own rather than a widening.
    -1 means "not in the object's symbol table".
    bug-a-an-object-neither-exports-nor-imports-data-symbols-and-links-silently-wrong }
  ObjDataStrOff : array of Integer;
  ObjExtStrOff  : array[0..MAX_EXTERNAL-1] of Integer;
  { The x86-64 object writer leaves a DEAD external (one only removed code
    called) out of the symbol table altogether. ObjExtNew[k] is external k's
    ordinal among the live ones, -1 if dead; ObjExtSym maps through it while
    ObjExtMapActive. See ObjPlanExtLive. }
  ObjExtMapActive : Boolean;
  ObjExtNew       : array of Integer;
  ObjExtLiveN     : Integer;
  { i386 objects: external k's GOT slot is read by nothing (every call to it
    is a direct one, -fno-pic), so Obj386DropDeadLiterals cut it and the
    writer emits neither its .rel.data row nor its zero }
  ObjGotDead      : array of Boolean;
  { .strtab offset of the LOCAL symbol that names external i's GOT slot in
    .data. arm32 only, and it exists because R_ARM_MOVW_ABS_NC's addend lives
    in the instruction's own split immediate field, which is SIGNED 16-BIT:
    relocating the movw/movt pair against the .data SECTION symbol with the
    slot's offset as the addend -- which is what the aarch64 writer does, where
    RELA carries the addend at full width -- overflows the moment .data grows
    past 32 KiB. Measured 2026-09-22: .data in the self-hosted compiler is
    607044 bytes with the GOT slots at 72% and 99% of it, eighteen times over.
    A local symbol PLACED AT the slot moves the offset into a 32-bit st_value
    and leaves the addend 0, so the ceiling is removed rather than raised.
    DO NOT "simplify" this back to a section-relative addend on the evidence
    that the test objects link: every probe in this repo has a .data small
    enough to fit, so that evidence is about the probe's SIZE and not about the
    writer. See feature-a-object-output-for-arm32-and-aarch64. }
  ObjGotStrOff  : array[0..MAX_EXTERNAL-1] of Integer;
  ObjProcSymIdx : array of Integer; { .symtab index of each proc (extended iram writer) }
  ObjProcIramOff: array of Integer; { offset of an iram proc's body within .iram1.text }
  { Directory of the compiler binary itself (from ParamStr(0)); RTL/LCL units are
    located relative to it so the compiler works from any CWD, not just the repo
    root. Empty if the path has no directory part (then CWD-relative is used). }
  ExeDir : AnsiString;
  CurASTNode : Integer;
  LoopNestDepth       : Integer;
  LoopBreakFixPos     : array[0..MAX_LOOP_FIXUPS-1] of Integer;
  LoopBreakFixCount   : Integer;
  LoopContinueFixPos  : array[0..MAX_LOOP_FIXUPS-1] of Integer;
  LoopContinueFixCount: Integer;
  LoopExceptionDepth  : array[0..MAX_LOOP_FIXUPS-1] of Integer;
  ExceptionCodegenDepth: Integer;
  ExceptionFinallyBody : array[0..MAX_LOOP_FIXUPS-1] of Integer;
  { The caught-exception temps an EXCEPT HANDLER BODY's region owns, parallel to
    ExceptionFinallyBody and read by the same IRLowerCleanupToDepth. -1 at every
    region that is not a handler body (a try body, a try/finally body), which is
    all of them except the one pushed around `on E: T do ...`.

    They exist because a handler body is a protected region like any other -- it
    has its own IR_EXC_ENTER, so the caught object survives an exception raised
    from inside it -- and an `exit`/`break`/`continue` OUT of it was the one exit
    path that emitted no IR_EXC_LEAVE and no free. The chain head then pointed at
    a frame in dead stack; the next UNHANDLED raise longjmped into whatever was
    there, which on a fresh stack is zeroes, so the process died at rip=rsp=rbp=0
    instead of printing its diagnostic.
    bug-a-a-return-out-of-an-except-handler-leaves-the-exception-frame-on-the-chain }
  ExceptionCaughtObjTmp: array[0..MAX_LOOP_FIXUPS-1] of Integer;
  ExceptionCaughtClsTmp: array[0..MAX_LOOP_FIXUPS-1] of Integer;
  { a NilPy handler body: the temps holding the exception that was being handled
    when its try began (-1: none kept), current again once the handler is left }
  ExceptionPrevObjTmp: array[0..MAX_LOOP_FIXUPS-1] of Integer;
  ExceptionPrevClsTmp: array[0..MAX_LOOP_FIXUPS-1] of Integer;
  { A unique id per protected region, parallel to ExceptionFinallyBody, so a
    `goto` can ask whether it and its label are in the SAME region. Depth alone
    cannot: two sibling `try` bodies share one depth. 0 = outside every region;
    ExceptionRegionNext only ever grows. Set by IRPushExcRegion. }
  ExceptionRegionId: array[0..MAX_LOOP_FIXUPS-1] of Integer;
  ExceptionRegionNext: Integer;
  ExceptionHandlerParseDepth: Integer;
  BareRaiseDepth: Integer;   { the handler depth of a bare `raise` in the try part being parsed, plus one; 0 = none }
  { The symbol index an open `on E: T do` handler's scope starts at, PLUS ONE,
    so a Pascal global's zero means "no handler scope is open" and nothing has
    to initialise it. Saved and restored around each handler, so nesting works.

    IT EXISTS BECAUSE A HANDLER IS A SCOPE AND NOTHING RECORDED THAT. A routine's
    scope is named by Procs[CurProc].ScopeBase; a handler's had no name at all,
    so any reader asking "were these two declared in the same scope" saw the
    binder as a program-scope declaration and answered YES for `on E: Exception`
    beside an outer `var e`. fpc accepts that pair -- measured, no warning -- and
    a fixture in this tree exists to assert it. a.casedup reported all eight such
    sites as samescope=1, and a refusal written on that flag would have rejected
    the fixture written to prove the construct legal.
    bug-p-a-parameter-and-a-local-that-differ-only-in-case-are-two-symbols }
  CurHandlerScopeBaseP1: Integer;
  WithStack: array[0..31] of Integer;
  WithStackDepth: Integer;
  AsmBytes: array[0..65535] of Byte;
  AsmBytesCount: Integer;
  AsmGlobFix: array[0..MAX_ASM_GLOBFIX-1] of TAsmGlobFix;
  { the named global's OWN offset, when the operand is an address inside it
    (`"i"(&boot_cpu_data.x86_capability[N])` as `%a`), else -1: an import is
    found by its start (ObjDataSymIndexForOff), and the rest is the addend }
  AsmGlobFixBase: array[0..MAX_ASM_GLOBFIX-1] of Integer;
  AsmGlobFixRip: array[0..MAX_ASM_GLOBFIX-1] of Boolean;   { the encoder wrote rm=101, no SIB (EncAsmRipForm) }
  AsmGlobPendingBase: Integer;   { the base EncModRMAbs's next fixup records, PLUS ONE: 0 is none }
  AsmGlobFixCount: Integer;
  { A label displacement an AT&T template resolved, in AsmBytes offsets: the
    rel32 field, the address it is measured from, and the label. Kept past the
    template because the blit (AsmBlitBuffered) can change the layout -- a
    global operand is buffered as the 8-byte absolute form and EmitGlobRef
    writes the 7-byte rip-relative one -- and must re-measure what crosses it.
    bug-c-an-asm-label-past-a-rip-relative-global-lands-one-byte-late }
  AsmLblFixPos, AsmLblFixEnd, AsmLblFixTgt: array[0..MAX_ASM_GLOBFIX-1] of Integer;
  AsmLblFixCount: Integer;
  { The GNU inline-asm block the C parser is reading right now. One set of
    globals, not a stack: an operand that holds an asm of its own, in a
    statement expression, has the outer block's state saved and restored
    around its parse (CAsmParseOperandSection). Reset at the top of every asm
    statement, so a refused block leaves nothing behind for the next.
    feature-c-gnu-inline-asm-with-a-non-empty-template }
  CAsmOps      : array[0..MAX_CASM_OPERANDS-1] of TCAsmOperand;
  CAsmOpCount  : Integer;
  { Local register variables, `register T x __asm__("reg")`: the name, the
    register, and SymCount when it was declared -- the variable is the first
    symbol of that name allocated from there (CRegVarOf). gcc guarantees the
    binding only where the variable is an operand of an inline asm, and that
    is the only place pxx honours it; elsewhere it is an ordinary local.
    feature-c-asm-register-variables }
  CRegVarName, CRegVarReg : array of AnsiString;
  CRegVarBase : array of Integer;
  CRegVarCount : Integer;
  { File-scope asm that defines code (xtensa): each `callN name` it makes,
    at a code position, resolved by name once the unit is parsed (the callee
    may be a C function defined further down) into an internal call fixup.
    feature-c-file-scope-asm-that-defines-code }
  CFsaCallPos : array of Integer;
  CFsaCallName : array of AnsiString;
  { the largest `.align N` x86 file-scope asm put before a global label
    (a static_call trampoline's 4): DCE keeps every hole a multiple of it,
    so the label's alignment survives the slide (DceCodeAlign). 1 = none }
  CFsaCodeAlign : Integer;
  CFsaCallSlot : array of Integer;   { 5 = exactly E8/E9 rel32 (`.byte 0xe9; .long f - (. + 4)`), an import too, objects only; 0 = five-byte call/jmp rel32; 6 = six-byte slot, filled by CFsaResolveCalls (nop+rel32 or [rip+GOT]) }
  CFsaCallCount : Integer;
  { ...and, once resolved, each slot's window increment (0..3), which the
    ApplyCallFixups patch keeps. Not reset per unit: positions stay valid
    for the whole image. }
  CFsaSlotPos : array of Integer;
  CFsaSlotN : array of Integer;
  CFsaSlotCount : Integer;
  CAsmOutCount : Integer;    { operands [0..CAsmOutCount) came from section 0 }
  CAsmTemplate : AnsiString; { adjacent string literals already concatenated }
  CAsmClobMem  : Boolean;    { "memory" }
  CAsmClobCC   : Boolean;    { "cc" }
  CAsmClobRegs : AnsiString; { the register clobbers, space-separated }
  CAsmIsGoto   : Boolean;    { `asm goto` — a 4th section of label names }
  CAsmGotoCount : Integer;   { its labels: token span for the AN_GOTO, and the name for %l[name] }
  CAsmGotoOff, CAsmGotoLen : array[0..15] of Integer;
  CAsmGotoName : array[0..15] of AnsiString;
  { aarch64 C inline asm (casm_a64.inc): what each block's codegen must move.
    An AN_ASM node with ASTIVal = b + 1 (IR_ASM with IRIVal = b + 1) is block
    b. Its bindings are CAsmA64Bind*[First .. First + In + Out): the first In
    are loaded from their temporary into the register before the words, the
    next Out stored from the register after them. ASTIVal 0 is a block
    with no bindings (and every x86 AN_ASM). }
  CAsmA64BindSym, CAsmA64BindReg: array of Integer;
  CAsmA64BindCount: Integer;
  CAsmA64BlkFirst, CAsmA64BlkIn, CAsmA64BlkOut: array of Integer;
  CAsmA64BlkCount: Integer;
  { Inline asm on cross targets (riscv32 first): the parser cannot encode at
    parse time like x86-64's AsmBytes path (the per-target EmitAsmXxx engines
    emit at CodeLen, where EmitGlobRef/EmitDataRef fixups are natively
    correct), so it captures the block as resolved TEXT lines here — Pascal
    local/param names already substituted to frame references, globals to
    @glob + a hole value — and the target's IR_ASM codegen case replays them
    through its EmitAsmXxx engine. InlineAsmLineHole0[i] is the index into
    InlineAsmHoleVal of line i's first hole value ('%' count in the line says
    how many). }
  InlineAsmLine: array[0..MAX_INLINE_ASM_LINES-1] of AnsiString;
  InlineAsmLineHole0: array[0..MAX_INLINE_ASM_LINES-1] of Integer;
  InlineAsmLineHoleN: array[0..MAX_INLINE_ASM_LINES-1] of Integer;
  InlineAsmLineCount: Integer;
  InlineAsmHoleVal: array[0..MAX_INLINE_ASM_HOLES-1] of Int64;
  InlineAsmHoleCount: Integer;
  { .asm frontend: code offset of a `global <label>` entry-point override
    (feature-asm-source-frontend); 0 = default (start of Code[], unchanged
    for every non-.asm compile). }
  AsmEntryOff: Integer;
  { .asm frontend -c (EmitObjMode): `call <extern>` emits a plain `call
    rel32` placeholder instead of the GOT-indirect ET_EXEC form, and records
    (code position of the rel32 field, ExternalProc[]/RegisterExternal index)
    here so writeELFRelX64 can turn it into an R_X86_64_PLT32 relocation for
    a real external linker to resolve. }
  AsmObjCallPos: array[0..MAX_ASM_OBJ_CALLFIX-1] of Integer;
  AsmObjCallExtIdx: array[0..MAX_ASM_OBJ_CALLFIX-1] of Integer;
  AsmObjCallCount: Integer;
  { .asm frontend: resolved `global <label>` symbols (name + offset into the
    single combined Code[] blob + whether the label was in `section .data`),
    for writeELFRelX64 to export as GLOBAL ELF symbols. Populated at the end
    of ParseAsmProgram; unused outside EmitObjMode. }
  AsmGlobalSymName: array[0..MAX_ASM_GLOBALS-1] of AnsiString;
  AsmGlobalSymOff: array[0..MAX_ASM_GLOBALS-1] of Integer;
  AsmGlobalSymIsData: array[0..MAX_ASM_GLOBALS-1] of Boolean;
  AsmGlobalSymCount: Integer;
  { writeELFRelX64 scratch: .strtab offset of each AsmGlobalSymName[i]/each
    extern's Procs[].Name (mirrors ObjProcStrOff/ObjExtStrOff's role in the
    xtensa/riscv32 ET_REL writer). }
  AsmGlobalSymStrOff: array[0..MAX_ASM_GLOBALS-1] of Integer;
  { .asm frontend --shared (EmitSharedMode): `call <extern>` needs
    position-independent GOT access (a fixed load address can't be assumed),
    so it emits `call qword ptr [rip+disp32]` (FF 15) instead of either the
    ET_EXEC absolute-GOT form or the -c PLT32-relocation form, and records
    (code position of the disp32 field, RegisterExternal index) here.
    writeELFSharedX64 resolves each disp32 the same way every other
    rip-relative site in this compiler is resolved: target-(patch_pos+4),
    once the GOT slot's (chosen-base-relative) virtual address is known --
    the GOT slot itself is the *same* ExternalGotOff[]/Data[] slot
    RegisterExternal already allocates for the ET_EXEC path, just filled by
    the dynamic linker's R_X86_64_GLOB_DAT relocation instead of by us. }
  AsmSoCallPos: array[0..MAX_ASM_OBJ_CALLFIX-1] of Integer;
  AsmSoCallExtIdx: array[0..MAX_ASM_OBJ_CALLFIX-1] of Integer;
  AsmSoCallCount: Integer;
  { -S (WriteDisassemblyX64): O(1) "does a proc start/does a branch land
    here" lookup table, one entry per possible Code[] position. A LOCAL
    `array of Integer` (SetLength-based) here previously triggered pxx's
    oversized-stack-frame warning at ~8MB (MAX_CODE) -- a global sidesteps
    it entirely (BSS, not stack), matching the warning's own suggestion.

    DYNAMIC, and sized to the code actually emitted rather than to MAX_CODE.
    Fixed, it was the single biggest static table in the compiler -- 67 MB of
    BSS reservation, 4 bytes per POSSIBLE code byte -- to serve one debug flag
    that no ordinary compile passes. WriteDisassemblyX64 SetLengths it; nothing
    else touches it, so it stays a nil handle in every other compile.
    feature-dynamic-compiler-tables }
  AsmDisProcAtPos: array of Integer;
  { Inline-asm operand scratch (slot 0 = dest, slot 1 = src, slot 2 = imm8).
    THREE slots, not two: the packed-SSE compare and shuffle forms take a
    trailing imm8 selector (`cmppd xmm0, xmm1, 2` = CMPLEPD, `shufpd x, y, 1`),
    and with two slots they are not merely unencodable, they are unsayable —
    the parser refuses a third operand before any encoder sees it. Widening
    here rather than special-casing the imm in the SSE arm keeps one operand
    model (feature-inline-asm-xmm-operands phase 3).

    FOUR slots since phase 4: an AVX compare is `vcmppd dst, src1, src2, imm8`
    — non-destructive three-operand form PLUS the predicate. Slot 3 is only ever
    an immediate today, but slot 2 is a REGISTER for the v-forms and an
    IMMEDIATE for the SSE ones, so no slot has a fixed meaning and the encoders
    must check AsmOpKind rather than assume by position. }
  AsmOpKind : array[0..3] of Integer;   { AOP_* }
  AsmOpReg  : array[0..3] of Integer;   { register number 0..15; AOP_MEMR base reg }
  AsmOpSize : array[0..3] of Integer;   { 1, 2, 4, 8 (bytes), 16 for xmm }
  AsmOpVal  : array[0..3] of Int64;     { immediate value, or mem disp for AOP_MEM/AOP_MEMR }
  AsmOpGBase, AsmOpGBaseOf: array[0..3] of Int64;   { AOP_GLOBAL: the global's own offset, valid while AsmOpGBaseOf = AsmOpVal }
  AsmOpIndex: array[0..3] of Integer;   { AOP_MEMR index reg, -1 = none }
  { Set while encoding ONE instruction that names a HIGH-byte register
    (%ah/%ch/%dh/%bh, which are register numbers 4..7 at size 1 WITHOUT a REX
    prefix). It exists because those four share their numbers with
    spl/bpl/sil/dil, which are the same numbers at size 1 WITH one -- so the
    number alone cannot say which register is meant, and the default reading is
    the REX one. Read by AsmPrefixAndREX and by nothing else; cleared per
    instruction by the AT&T operand loop, so it can never carry into the next.
    bug-a-the-x86-64-encoder-cannot-name-a-high-byte-register }
  AsmHigh8Operand : Boolean;
  { AsmBytes offset of the disp32 an AOP_RIPLBL operand just reserved, or -1.
    Set by AsmModRM, consumed (and reset) by the AT&T reader. }
  AsmRipFixPos : Integer;
  AsmOpScale: array[0..3] of Integer;   { AOP_MEMR scale: 1/2/4/8 }
  AssignPath : AnsiString;
  IncExpanded : AnsiString;
  IncIncluded : AnsiString;
  IncExpandDepth : Integer;   { ExpandIncludes recursion depth — an include inside
                                an include is ordinary Pascal, so the pre-pass
                                recurses; this is the cycle brake. }
  UnitContent : AnsiString;
  PyProtoList : AnsiString;   { `:Name=member member :` of the runtime_checkable Protocols met so far }
  PyCharNames : AnsiString;   { lib/rtl/unicodenames.txt once a `\N(..)` has been met }
  LoadPath : AnsiString;
  SavedLexSource : AnsiString;
  sysbuf : array[0..7] of Byte;

  { Ordered C `#include` search roots from `-I` (project / library dirs).
    Searched after the including file's own directory and before any system
    fallback, so a project header (e.g. our own zlib.h) wins over a host one. }
  CIncludeDirs    : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CIncludeDirCount: Integer;
  CAfterIncDirs: array of AnsiString;   { -idirafter DIR: searched after pxx's crtl headers (AddDefaultCIncludeDirs). feature-c-idirafter }
  CAfterIncCount: Integer;
  CAfterIncAdded: Boolean;

  { Auto-pull of pxx's own libc-free C runtime (lib/crtl). When a crtl `<header>`
    resolves, the compiler also pulls its sibling `lib/crtl/src/<name>.c` impl —
    pxx has no separate link step, so this IS the "link": a C program that
    `#include <math.h>` gets fabs/sqrt's libc-free bodies (bridged to the Pascal
    RTL) with no DT_NEEDED, instead of an unresolved libm extern. Each impl is
    pulled at most once (CrtlSrcPulled dedup, also breaks the cycle where the impl
    re-includes its own header). Bare `--system-libs` opts the whole program back
    to real shared-library externs; `--system-libs=m,pthread` does that only for
    selected soname stems and leaves the rest on the bundled crtl path. }
  WasmAllowGaps    : Boolean;   { --wasm-allow-gaps: write a wasm32 module whose entry traps }
  CUseSystemLibs   : Boolean;
  CSystemLibs       : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CSystemLibCount   : Integer;
  { Sonames the compiler SYNTHESISED from a header's file name and then could
    not find on this host. A DT_NEEDED on one of these is a binary that compiles
    green and dies at exec with `cannot open shared object file`.

    PROVENANCE IS THE WHOLE POINT OF THE LIST, and it is why this is not simply
    "every soname, checked against /etc/ld.so.cache". A name the USER wrote in
    an `external 'libfoo.so'` clause carries intent the compiler must not
    second-guess: `test_c_lazycasing.pas` and `test_c_argspill.pas` build their
    own .so and reach it through LD_LIBRARY_PATH -- deliberately hermetic, and
    deliberately absent from the cache -- and `lib/pcl/tk.pas` names
    libtcl8.6.so.0 / libtk8.6.so.0, which are not installed on this box and
    must still compile. Measured 2026-09-10: checking every soname would refuse
    all four. A name derived from a FILE NAME carries no intent at all; it is
    the compiler's own guess, and checking your own guess against the host is
    not second-guessing anybody.

    Recorded at import and consumed at RegisterExternal rather than checked at
    the import itself, because an import whose symbols are never REFERENCED
    emits no DT_NEEDED and runs fine -- `import "/usr/include/SDL2/SDL.h"` with
    only a print() is a working program, and diagnosing it would be a guard
    firing on a program that does not have the defect.
    bug-n-a-c-header-import-lowercases-the-library-name-so-gl-does-not-link }
  CSynthMissingLibs  : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CSynthMissingHdrs  : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  { The DIRECTORY the header came out of, parallel to the two arrays above, and
    the second chance this whole mechanism now gets. For a header in a
    subdirectory the directory names the library far better than the file does
    -- the subdirectory is usually the PACKAGE and the package is the library,
    while the file is one component of it. Measured 2026-09-10 over every .h in
    a /usr/include subdirectory on this box (7269 of them): the FILE stem
    resolves for 120 and the DIRECTORY resolves for 1472 more.

    EMPTY when the header was not in a subdirectory, which is the whole
    population this may not touch. `CSynthDirState` is 0 until asked, then 1
    (a native candidate was found, in CSynthDirLib/CSynthDirPath) or 2 (asked,
    nothing) -- so the cache scan and the ELF class check happen once per
    header rather than once per symbol. }
  CSynthDirName      : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CSynthDirLib       : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CSynthDirPath      : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  CSynthDirState     : array[0..MAX_C_INCLUDE_DIRS-1] of Integer;
  CSynthMissingCount : Integer;
  { One-entry memo for the .dynsym reader. A header that references fifty
    symbols asks the same library fifty times, and the answer is a 1.5 MB file:
    without this, `import SDL2/SDL.h` would re-read libSDL2-2.0.so.0 once per
    referenced function. One entry is enough because the queries arrive grouped
    by library -- they come from one header's externals in declaration order. }
  DynSymMemoPath     : AnsiString;
  DynSymMemoBody     : AnsiString;
  DynSymCachePath    : array[0..7] of AnsiString;   { ElfLoadMemo's recent libraries }
  DynSymCacheBody    : array[0..7] of AnsiString;
  DynSymCacheNext    : Integer;
  { the last symbol ElfSoFindSymbol matched: st_info type, st_size, defined }
  ElfLastSymType     : Integer;
  ElfLastSymSize     : Int64;
  ElfLastSymDefined  : Boolean;
  CrtlSrcPulled    : array[0..MAX_CRTL_PULLS-1] of AnsiString;
  CrtlSrcPulledCount : Integer;
  { Impl pulls DEFERRED to the top level, in the order they were requested.

    The splice point is the problem this exists to move. An impl is spliced
    where its header FINISHES, so a header included from the MIDDLE of another
    header splices its impl into the middle of that header -- ahead of
    everything the outer header declares below the include. <stdio.h> includes
    <sys/types.h> at line 9 and typedefs FILE at line 17, so every impl reached
    through that one line was emitted into a translation unit with no FILE.
    It has been true all along; what hid it is that src/pwd.c's own
    `#include <stdio.h>' used to pull src/stdio.c right there, and src/stdio.c
    repeats the FILE typedef. Working by a coincidence, one edit wide.

    So a pull requested while ANY header is still in flight is queued and run
    when the outermost one completes. At that moment no header is
    half-emitted, which is the property the splice needs and the only one that
    makes the point defensible. Impls are not counted as in flight: their
    includes sit at the top, so splicing there already is the top level. }
  CrtlPendingPull    : array[0..MAX_CRTL_PULLS-1] of AnsiString;
  CrtlPendingPullCount : Integer;
  { Crtl headers whose body is CURRENTLY being processed, innermost last. A
    header reached AGAIN from inside itself is skipped by its own include guard,
    and that empty body must NOT trigger the impl auto-pull: the outer instance
    has not defined its macros yet, so the impl would compile against a
    half-built header -- silently, because an undeclared identifier used as a
    value is a warning. Measured 2026-09-02: <sys/types.h> gained an
    `#include <sys/select.h>` (glibc has one), so src/sys/select.c was pulled
    from inside <unistd.h> line 6; select.c's own <unistd.h> was guard-empty,
    the pull fired anyway, and src/unistd.c compiled with every _SC_*, X_OK and
    no_argument still undefined -- sysconf(_SC_PAGESIZE) returned -1 and
    getopt_long compared required_argument = no_argument = 0. The outer
    instance does the pull when it completes, which is the only correct moment. }
  CrtlHdrInFlight    : array[0..MAX_CPREP_INCLUDES-1] of AnsiString;
  CrtlHdrInFlightCount : Integer;

  { Ordered Pascal-unit (`uses`) search roots from `-Fu<dir>` (FPC-style) and
    `-I<dir>`. Searched in LoadUnit after the including file's own directory and
    before the compiler-anchored builtin/RTL/LCL dirs — so a project or
    per-platform unit dir (e.g. lib/rtl/platform/posix/) can supply or override a
    unit by name (the PAL backend-selection mechanism). }
  PasUnitDirs     : array[0..MAX_PAS_UNIT_DIRS-1] of AnsiString;
  PasUnitDirCount : Integer;
  PasIncDirs      : array[0..MAX_PAS_UNIT_DIRS-1] of AnsiString;  { -Fi {$I} search roots }
  PasIncDirCount  : Integer;

  { C preprocessor state. Macro text is pooled to avoid string-array BSS cost. }
  CPrepOut      : AnsiString;
  { Amortized-growth bookkeeping for CPrepOut: CPrepOut carries geometric spare
    capacity (its physical Length), CPrepOutLen is the logical byte count. Without
    this, appending each output char via SetLength(len+1) reallocated+copied the
    whole (multi-MB) output per char — O(n^2), 33s to preprocess the GTK2 headers
    (perf-gtk-system-header-parse). CPrepLineExp is the per-line expansion scratch. }
  CPrepOutLen   : NativeInt;
  CPrepLineExp  : AnsiString;
  CPrepLine     : AnsiString;
  CPrepPath     : AnsiString;
  { One buffer per include depth. Sixteen separate globals until 2026-08-30,
    dispatched by three hand-written `case depth of 0..15` ladders in
    cpreproc.inc — one datum wearing sixteen names, and the shape that hid an
    unassigned function Result for as long as the three ladders happened to
    agree (bug-c-an-include-nested-deeper-than-16-is-silently-dropped).

    MAX_CPREP_INCLUDES is now the ONE limit. The slots are handles, not buffers —
    an unused depth costs a nil pointer, and only depths actually entered hold
    content, exactly as sixteen did.

    Raising the cap does NOT unblock busybox: that turned out to be runaway
    resolution of <sys/param.h>, filed separately as
    bug-c-the-preprocessor-runs-away-on-sys-param-h-resolved-from-the-host-fallback.
    This change stands on its own merits — three ladders and a latent
    out-of-bounds read deleted.
    bug-a-c-preprocessor-include-buffers-are-sixteen-globals-not-an-array }
  CPrepInclude  : array[0..MAX_CPREP_INCLUDES-1] of AnsiString;
  { CPrepChars grows on demand. MAX_CPREP_CHARS is gone with it -- the
    constant had exactly one code use, this table's bound.
    The old 8 MB fixed pool WAS a reachable ceiling, not merely BSS waste --
    measured 2026-09-05 on the pinned compiler: 30000 macros whose values are
    each ~430 bytes of text (13.8 MB total) answer
      pascal26:1: error: C preprocessor text overflow
    which is this table's own message and not the MAX_CPREP_MACROS cap (that
    one is 32768 and reports 'too many C macros'). Both limits are in range of
    one generated header, so which of the two you hit depends on the ratio of
    macro count to macro length -- an 18.5 MB file of 300000 SHORT macros trips
    the count cap first and says nothing about this pool.
    One writer (CPStoreRange), no address-taking, all other uses indexed reads.
    feature-dynamic-compiler-tables }
  CPrepChars    : array of Char;
  CPrepCharLen  : Integer;
  CPrepCharCap  : Integer;
  CPActiveMacros : array[0..CP_MAX_EXPAND_LEVEL + 63] of Integer;
  CPActiveMacroCount : Integer;
  { per expansion level, 0..CP_MAX_EXPAND_LEVEL (cpreproc.inc CPCheckLevel) }
  CPTempStrs     : array[0..CP_MAX_EXPAND_LEVEL] of AnsiString;
  CPExpandedArgs : array[0..CP_MAX_EXPAND_LEVEL] of AnsiString;
  PackRecordsVal : Integer;
  { {$PACKENUM n} / {$MINENUMSIZE n} / {$Zn}: the MINIMUM storage width of an
    enum type declared from here on, in bytes. A minimum and not a size -- an
    enum whose largest member does not fit still widens, which is why
    `TBig = (bA, bB = 300)` is TWO bytes under {$PACKENUM 1} and not one.
    Measured against fpc 3.2.2, 2026-09-05: legal values are 1, 2, 4, NORMAL
    and DEFAULT; 8, 3, ON and OFF are all `Illegal enum minimum-size specifier`
    there, so the value space is closed and not merely conventional. Default 4,
    which is fpc's with no directive. feature-p-packenum-and-h-minus-for-the-fpc-compiler-corpus }
  PackEnumVal : Integer;     { 1, 2 or 4, plus PACKENUM_MPLUS under $M+ }
  { {$H-} / {$LONGSTRINGS OFF}: a bare `string` is a 256-byte ShortString rather
    than the managed default, from here on. Line 3 of fpc's own fpcdefs.inc, so
    it is the FPC compiler corpus's string model. Same per-token discipline as
    PackEnumVal beside it -- see TokHMinus.
    feature-p-h-minus-makes-a-bare-string-a-shortstring }
  HMinusVal : Boolean;
  ScopedEnumsVal : Boolean;  { current {$SCOPEDENUMS} lexer state }
  { {$IMPLICITEXCEPTIONS OFF}: a routine whose body starts under it gets no
    implicit cleanup frame for its managed locals -- FPC's meaning. If it is
    unwound past while a managed local holds a reference, that reference
    LEAKS; so it is for hot leaf routines that cannot raise once one does
    (pylib's TPyList.at). Default off = frames as always. }
  ImplicitExcOffVal, DirBaseImplicitExcOff, ProbeSaveImplicitExcOff: Boolean;
  PasTypedAddrSeen : Boolean; { a T+ switch was read: @x is a typed pointer }
  QChecksVal : Boolean;      { current {$Q±} / {$OVERFLOWCHECKS} lexer state (default off) }
  AssertionsVal : Boolean;   { current {$C±} / {$ASSERTIONS} lexer state. DEFAULT ON, which is NOT FPC's default: FPC compiles Assert out unless -Sa, and flipping ours to match would turn every existing pxx assertion into dead code silently. -Sa is accepted and is a no-op for that reason (feature-p-assertions-directive-and-position). }
  RChecksVal : Boolean;      { current {$R±} / {$RANGECHECKS} lexer state (default off) }
  IChecksVal : Boolean;      { current {$I±} / {$IOCHECKS} lexer state. DEFAULT ON — PasInitDefines sets it True, per the user's dialect call of 2026-07-15 (feature-pascal-io-checks-i-plus). This line said "default off — flip pending the user" until 2026-09-01; the flip had already happened and only the comment still described the old state. Checked against PasInitDefines, which is the reset that decides it. }
  StmtRChecks : Boolean;     { {$R} state AT THE CURRENT STATEMENT'S FIRST TOKEN — a directive between the RHS and the statement end must NOT govern that assign (FPC semantics, trange4.pp: `x:=y {$R+} end`). Set on ParseStatementAST entry; AllocNode(AN_ASSIGN) reads it. }
  StmtIChecks : Boolean;     { {$I} state at the current statement's first token (same anchor rule as StmtRChecks) }
  { {$NILCHECKS ON/OFF} — TRI-state on purpose (NILCHK_DEFAULT/_ON/_OFF), unlike
    every other check directive here, because one directive governs two site
    classes with OPPOSITE defaults: a check on a CALL (nil receiver / procvar /
    interface) is on by default and costs ~2% (measured), while a check on a bare
    `p^` is off by default because it is a test in a possibly-tight loop and the
    MMU already catches it on the PC targets. A plain Boolean cannot express
    "the author said nothing", which is exactly the state those two defaults
    disagree about. feature-a-emitted-nil-checks }
  NChecksVal : Integer;      { current {$NILCHECKS} lexer state }
  StmtNChecks : Integer;     { {$NILCHECKS} state at the current statement's first token (same anchor rule as StmtRChecks) }
  { Inside a STATEMENT that ParseStatementAST hands to the ordinary expression
    parser because the statement IS a call expression whose result is discarded:
    `(o as T).M;` and `GetBox.Poke;` (a selector chain on a function result).
    ParseFactor's no-result-call check must not fire there — the whole point of
    those branches is a statement that looks like an expression. Only the
    statement's own expression is wrapped, never the RHS after a trailing `:=`,
    which is a real value context. Nested sub-expressions of such a statement do
    lose the check; that is the price of a one-flag guard, and the shape is rare.
    The second site was found by Track T, not by the local gate — see the
    comment at the check. }
  CompSeed : array[0..1] of Integer; { `a += e` read as `a := a + e`: the operands ParseFactor hands out without reading a token; -1 = none. See FinishCompoundAssign. }
  CompSeedOp : TTokenKind;
  SigArrOn : Boolean;    { SigArrAi holds the array types of the parameters for the next FindProcOverloadRec }
  SigArrAi : array[0..MAX_PROC_PARAMS-1] of Integer;
  SigNoSelf : Integer;   { for the next FindProcOverloadRec: 1 a `static` method, 0 one with a Self, -1 not a method. An instance F(R) and a static F(R1, R2) have the same parameter kinds. }
  CompSeedTok : Integer;             { the token after e }
  StmtCallDepth : Integer;
  CPMNameOff    : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMNameLen    : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMDeadLen    : array[0..MAX_CPREP_MACROS-1] of Integer;   { an #undef'd slot's name length, so a later #define of that name reuses it }
  CPMValueOff   : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMValueLen   : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMParamBase  : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMParamCount : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMFunction   : array[0..MAX_CPREP_MACROS-1] of Boolean;
  CPMVariadic   : array[0..MAX_CPREP_MACROS-1] of Boolean;   { `...` / __VA_ARGS__ }
  { True when the #define was read from a file under `crtl/include/`. Such a
    macro is crtl's OWN and stays visible while a crtl impl is pulled, even
    though the program's #include is what caused it to be defined and its index
    therefore lands inside the hidden window. Without this, sys/resource.c could
    not see the RLIM_INFINITY its own header defines: the program had already
    included <sys/resource.h>, so the entry sat above CPMUserBase and
    `narrow()' compared against a 0 that the frontend warned about and then
    used. Origin, not spelling, is what separates crtl's macros from the
    program's -- CPMacroVisibleInCrtl's name rule is the SECOND, independent
    reason an entry can stay visible and covers the opposite direction (a
    feature-test macro the PROGRAM defines and crtl's headers gate on). }
  CPMFromCrtl   : array[0..MAX_CPREP_MACROS-1] of Boolean;
  { Defined while a crtl impl was being pulled: the program does not see it
    until it includes the header that defines it (CPRevealHeader).
    CPMOwner is that header's row in CPHdrName, -1 none.
    bug-crtl-an-impl-pull-leaks-its-headers-macros-into-the-program }
  CPMHidden     : array[0..MAX_CPREP_MACROS-1] of Boolean;
  CPMOwner      : array[0..MAX_CPREP_MACROS-1] of Integer;
  CPMGuarded    : array[0..MAX_CPREP_MACROS-1] of Boolean;  { the definition follows a failed test of its own name (#ifndef X / #define X) }
  CPNoHide      : Boolean;      { the program included a crtl source itself }
  CPLastUndef   : AnsiString;   { the last name a pull tested and found undefined }
  CPPullDepth   : Integer;
  CPHdrCount    : Integer;
  CPHdrName     : array of AnsiString;   { crtl headers read or named during a pull }
  CPHdrShown    : array of Boolean;
  { header CPLinkHdr includes header CPLinkTo (kind 0), or found macro CPLinkTo
    already defined (kind 1): `#ifndef SEEK_SET` skips its own definition }
  CPLinkCount   : Integer;
  CPLinkHdr     : array of Integer;
  CPLinkTo      : array of Integer;
  CPLinkKind    : array of Integer;
  CPMCount      : Integer;
  { crtl's OWN implementation must not be preprocessed in the user program's
    macro environment. A libc shipped as source is still a separate translation
    unit, and a real toolchain's libc is immune by construction because it is
    already compiled. Measured: busybox poisons the whole ctype family in
    include/libbb.h (`#define isprint(a) isprint_is_ambiguous_dont_use(a)`), and
    that macro reached lib/crtl/src/fnmatch.c's own isprint call.
    CPMUserBase is the macro count after the command-line -D are applied; every
    entry from there up is the program's. CPMHideLo/Hi is the half-open range
    lookup skips while a crtl impl is being pulled -- see CPAutoPullCrtlImpl. }
  CPMUserBase   : Integer;
  CPMHideLo     : Integer;
  CPMHideHi     : Integer;
  { Macro-name hash index: without it CPFindMacro linear-scanned all CPMCount
    entries per lookup, so preprocessing a header that defines thousands of macros
    (GTK/glib) and expands ~1M identifiers was O(identifiers * macros). Chain is
    newest-first (redefine stacks, newest wins); #undef only tombstones NameLen so
    chains never need unlinking (a dead entry fails the name-equality check). }
  CPMHashHead   : array[0..CPREP_MACRO_HASH_SIZE-1] of Integer;
  CPMHashNext   : array[0..MAX_CPREP_MACROS-1] of Integer;
  { #pragma push_macro/pop_macro stack: each push snapshots the active macro
    index for a name; pop appends a fresh macro entry cloning that snapshot. }
  CPPushNameOff : array[0..255] of Integer;
  CPPushNameLen : array[0..255] of Integer;
  CPPushMi      : array[0..255] of Integer;   { snapshot macro idx, -1 = was undefined }
  CPPushCount   : Integer;
  CPPNameOff    : array[0..MAX_CPREP_PARAMS-1] of Integer;
  CPPNameLen    : array[0..MAX_CPREP_PARAMS-1] of Integer;
  CPPCount      : Integer;
  CPArgStart    : array[0..MAX_CPREP_ARGS-1] of Integer;
  CPArgEnd      : array[0..MAX_CPREP_ARGS-1] of Integer;
  CPCondParent  : array[0..MAX_CPREP_CONDS-1] of Boolean;
  CPCondActive  : array[0..MAX_CPREP_CONDS-1] of Boolean;
  CPCondTaken   : array[0..MAX_CPREP_CONDS-1] of Boolean;
  CPCondCount   : Integer;
  CPExprText    : AnsiString;
  { C99 6.10.1: a `#if` expression is evaluated in intmax_t/uintmax_t and the
    USUAL ARITHMETIC CONVERSIONS apply, so one unsigned operand makes the whole
    operation unsigned. The evaluator carries values as Int64 BIT PATTERNS, and
    18446744073709551615 and -1 are the same 64 bits -- only this flag tells
    them apart. It holds the signedness of the value most recently produced by
    an expression level. }
  CPExprUnsigned: Boolean;
  CPExprPos     : Integer;
  CPExprEnd     : Integer;
  CPExprDepth   : Integer;   { #if macro-atom recursion guard (chained #defines) }

  { Reserved BSS slot 0: initial rsp (for argv access) }
  BSS_INITIAL_RSP : Integer;  { always 0; set in ParseProgram init }
  BSS_INTBUF      : Integer;
  BSS_HEAP_PTR    : Integer;
  BSS_HEAP_END    : Integer;
  BSS_FREE_LIST   : Integer;  { head of GetMem/FreeMem free list; 0 = empty (BSS zero-init) }
  BSS_HEAP_LOCK   : Integer;  { spinlock for heap allocations }
  { BARE METAL ONLY: the arena ITSELF, reserved as BSS rather than mmapped.
    A hosted target asks the kernel for HEAP_ARENA_SIZE and publishes what it
    gets back; bare metal has no kernel to ask, so the arena has to BE part of
    the image's memory footprint. It stays 0 on every hosted target, where
    nothing reads it. See EmitBareHeapArenaInit for why this needs no new
    relocation kind: EmitGlobRef already patches bssBase + offset, so a ref to
    BSS_HEAP_ARENA yields &arena and a ref to BSS_HEAP_ARENA + size yields the
    end pointer with no runtime arithmetic at all. }
  BSS_HEAP_ARENA  : Integer;
  { REENTRANCY, added 2026-09-06 (feature-a-make-the-heap-lock-reentrant, owner
    decision arm (a)). BSS_HEAP_OWNER holds the OWNING THREAD'S tid, 0 = free,
    and it is the lock word -- the same shape BSS_IO_OWNER has had since the I/O
    statement lock landed. BSS_HEAP_LOCK above is what it replaced and is now
    read by nothing on the acquire path; it stays allocated because the deadlock
    diagnosis stub still spins on it for the NON-reentrant fallback.

    WHY AN OWNER AND NOT A DEPTH COUNTER AT THE CALLER: a wrapper-local counter
    still deadlocks, measured -- the nested PXXClassFinalize runs its kind-4
    pass whose FreeMem takes the lock at a DIFFERENT codegen site, so no single
    caller can see the nesting. Reentrancy has to live in the primitive.

    AND WHY THE TID IS NOT ENOUGH ON ITS OWN -- this is the part everyone
    re-derives: `gs:[0]` is INHERITED across clone, so a thread this program did
    not create (glibc pthread_create) reads the block of whoever created it and
    would take that thread's cached tid as its own, i.e. answer "the lock is
    already mine" for a lock it does not hold. Recording the tid harder at
    thread start does not help and is already done (TLS_SLOT_TID): a foreign
    thread has no thread-start of OURS at which to record anything. The
    stack-bounds check is not a cheaper way to get the id -- IT IS THE ONLY WAY
    TO DETECT THAT THE RECORDED ID IS NOT YOURS. See TLS_SLOT_STACK_LO/_HI. }
  BSS_HEAP_OWNER  : Integer;  { --threadsafe heap lock: owning thread id (gettid), 0 = free }
  BSS_HEAP_DEPTH  : Integer;  { that owner's nesting depth; released at 0 }
  BSS_EXC_TOP     : Integer;
  BSS_EXC_OBJ     : Integer;
  BSS_EXC_CLS     : Integer;
  PyGenMethNames  : AnsiString;   { `:items:walk:`, the generator methods with a __pxxgen_ twin }
  PyNotImplNames  : AnsiString;   { `:__add__:__eq__:`, the operator methods some class answers NotImplemented from }
  PySnippetDepth: Integer;   { > 0: a text of the compiler is lexed, no file }
  PyTypingPass: Boolean;   { a body is read to learn the types of its names; what it makes is thrown away }
  PyAbstractIn: AnsiString;     { `:Shape.area|file:`, the same with the file they are in }
  PyAbstractMeths: AnsiString;  { `:Shape.area:Shape.name:`, the @abstractmethod defs by class (PySubDecos, pysub.inc) }
  PyCmpObjSeen    : Boolean;   { a NilPy comparison dunder returns something that is not a bool }
  PyNeSeen: Boolean;            { some class has a `__ne__`: `!=` on variants asks it }
  BSS_EXC_ADDR    : Integer;  { code address of the RAISE SITE of the exception in flight — the return address the `call` to the raise stub pushed. Read by System/SysUtils ExceptAddr. }
  BSS_IO_OWNER    : Integer;  { --threadsafe I/O statement lock: owning thread id (gettid), 0 = free }
  BSS_IO_DEPTH    : Integer;  { --threadsafe I/O statement lock: reentrancy depth of the owner }
  SigBssAllocated : Boolean;
  { Twin of SigBssAllocated for EnsureSignalAltStack, which is separate
    because the 32 KB alt stack has a different condition than the 56 bytes
    of slots -- see EnsureSignalAltStack in ir_codegen.inc. }
  SigAltStackAllocated : Boolean;  { EnsureSignalBss ran — the BSS_SIG_* block is allocated. Every frontend driver reaches it through EmitProgramRuntimeStubsForTarget, but the Pascal driver also allocates early to keep its BSS layout, so the call must be idempotent. }
  BSS_SIG_HOOKS   : Integer;  { 64 qword slots: user handler proc address per signal 1..64 (slot = (sig-1)*8), 0 = none. Written by SetSignalHandler, read by the emitted signal dispatch stub. }
  BSS_SIG_SCRATCH : Integer;  { 32-byte kernel struct sigaction build area for the install/redefault stubs (handler, flags, restorer, mask) }
  BSS_SIG_CODE    : Integer;  { siginfo_t.si_code of the signal currently being dispatched, sign-extended to 64 bits (SA_SIGINFO, x86-64). Written by the dispatch stub BEFORE the hook runs, read by __pxxSigCode. THE reason SA_SIGINFO exists here: it is the only carrier of WHICH fault occurred — the MXCSR status flags read 0x00 in a handler because Linux hands it a clean FP state (measured, see feature-float-exception-mask-control). }
  BSS_SIG_ADDR    : Integer;  { siginfo_t.si_addr — the faulting address for SIGSEGV/SIGBUS/SIGFPE/SIGILL. Meaningless for a kill()-delivered signal (that union member is a pid there); the CALLER must know which signal it asked about. Read by __pxxSigAddr. }
  BSS_SIG_ALTSTK  : Integer;  { the signal ALT STACK (SIG_ALTSTACK_SIZE bytes). A stack-overflow SIGSEGV faults on the guard page with no usable stack left, so a handler on the FAULTING stack cannot run — the kernel just kills the process. SA_ONSTACK + sigaltstack(2) give the handler its own ground. Allocated by EmitSignalRuntime, next to its only user (the BSS_IO_OWNER lesson). }
  BSS_SIG_ALTSS   : Integer;  { the 24-byte kernel `stack_t` handed to sigaltstack: ss_sp(0), ss_flags(8, int), ss_size(16). }
  { The signal NUMBER currently being dispatched, zero-extended to 64 bits.
    Written by the dispatch stub from the kernel's first handler argument,
    before the hook runs; read by __pxxSigNum. Exists because the pxx hook ABI
    is deliberately PARAMETERLESS, so a handler that needs to serve several
    signals from one body — which is exactly what an FPC-compatible
    `Signal(sig, handler)` wrapper is — has no other way to learn which one
    fired. All five hosted targets park it as of 2026-08-31; until then it was
    x86-64 only and the intrinsic REFUSED elsewhere rather than answer 0, which
    would have sent every signal to handler 0 (feature-signal-siginfo-ucontext
    item 4). Allocated in EnsureSignalBss, NOT in one arch's emitter -- see the
    note there. }
  PeDllTlsIdxBss: Integer;       { --os=nt --shared: BSS offset of the word the loader writes the DLL's TLS index into (AddressOfIndex), or -1 before the first thread-local access asks for it. An executable's index is always 0; a DLL's is whatever the loader gives it. }
  CMainProgram    : Boolean;     { the program itself is C (or C++ through its C), its RTL units included. CProgramMode goes False inside a Pascal unit and again before the image is written; this does not. See TlsVarByLibc }
  TlsMainInstalled: Boolean;     { the entry-point code that installs the main thread's TLS block was emitted -- false for --emit-obj/--shared, which have no ELF entry, so anything reading gs: must fall back }
  ExcSlotsPerThread: Boolean;    { i386, aarch64, arm32: the exception slots are in the thread's block (StatusSlotTlsIndex). Decided once, with the main block: {$threadsafe off} further on must not split them }
  TlsBaseUsed     : Boolean;     { a non-x86-64 backend emitted IR_TLSBASE. Read by the ELF writer: in a DYNAMIC binary on those targets the one thread register belongs to the libc the loader brought in, so the read falls back to the main thread's block, one shared copy. See TargetHasTlsBlock. }
  TlsSharedWarned : Boolean;     { the dynamic-binary shared-copy warning was printed; ResolveSynthImportLibraries runs once per DT_NEEDED builder }
  TlsStrictUsed   : Boolean;     { a Pascal `threadvar` got a slot, or `__pxxTlsBase` was named. Neither has ever compiled with a shared copy, so the ELF writer REFUSES the dynamic fallback for these, where C's `__thread` only warns. }
  BSS_TLS_IMAGE   : Integer;     { the thread-local init image (TlsUserBytes), or -1 when there is none (offset 0 is a real address); see TLS_SLOT_INIT_IMAGE }
  BSS_TLS_MAIN    : Integer;     { the MAIN thread's TLS block (TlsBlockSize bytes); cloned threads carve theirs off their own stack }
  CObjCommon      : Boolean;     { -fcommon: tentative C definitions are COMMON symbols }
  { -ffile-prefix-map=OLD=NEW / -fmacro-prefix-map=OLD=NEW: __FILE__ starting
    with OLD reads NEW instead, so a build's bytes do not depend on its
    directory (reproducible builds). feature-c-ffile-prefix-map }
  CPrefixMapOld, CPrefixMapNew : array[0..15] of AnsiString;
  CPrefixMapIsFile : array[0..15] of Boolean;   { -ffile- (else -fmacro-) }
  CPrefixMapCount : Integer;
  { -fstack-protector-strong with -mstack-protector-guard=global (x86-64 C).
    CSspStrong is the flag; CSspGuardGlobal records that the guard is the global
    __stack_chk_guard, the only guard implemented. CSspProc is the C function
    being compiled when it IS protected (else -1), and CSspSlot its canary slot
    at rbp-8 -- read by EmitProcEpilog's check on every return.
    feature-c-stack-protector-strong-global-guard }
  CSspStrong      : Boolean;
  CSspGuardGlobal : Boolean;
  { gcc-driver spellings on a C compile line (feature-c-accept-rainydays-gcc-kernel-cflags) }
  CGccOutFile        : AnsiString;  { -o <file>; '' = positional output }
  CGccStdVersion     : AnsiString;  { -std=: __STDC_VERSION__ value, '' = pxx default }
  CGccStrictAnsi     : Boolean;     { -std=c..  (not gnu..): __STRICT_ANSI__ }
  CStdC89            : Boolean;     { -std=c89/c90/gnu89/gnu90 (and iso9899:199409): implicit int, gnu89 inline linkage, `restrict` a plain name; with CGccStrictAnsi also `inline`, `asm`, `typeof` plain names and no // comments. The user's own files only: crtl's use C99 throughout. feature-c-std-c89-and-gnu89 }
  CLexUserFile       : Boolean;     { the C lexer is in one of the user's files, not in crtl or a system header }
  CStdC23            : Boolean;     { -std=c23/gnu23 (c2x, gnu2x, iso9899:2024): bool/true/false/alignas/alignof keywords, [[attributes]]; feature-c-std-c23 }
  CGccHostedZero     : Boolean;     { -ffreestanding: __STDC_HOSTED__ 0 }
  CGccNoRedZone      : Boolean;     { -mno-red-zone }
  CGccGeneralRegs    : Boolean;     { -mgeneral-regs-only }
  C386Regparm        : Integer;     { -mregparm=N (0..3): a C function's first N integer words in eax, edx, ecx (i386) }
  C386NoPic          : Boolean;     { -fno-pic/-fno-pie: an i386 object addresses its data absolutely (R_386_32), no PC anchor }
  { -fcf-protection=branch|full: every body starts with endbr64 (i386:
    endbr32), the landing mark an IBT CPU wants at an indirect branch's
    target. Linux builds with it under CONFIG_X86_KERNEL_IBT; without the
    mark objtool warns "data relocation to !ENDBR" and such a CPU traps
    (#CP) at the first indirect call into the body.
    bug-c-no-endbr64-under-fcf-protection }
  CCfBranch          : Boolean;
  C386StackBound4    : Boolean;     { -mpreferred-stack-boundary=2 (or less): i386 calls keep 4-byte alignment }
  C386Rtd            : Boolean;     { -mrtd: a non-variadic C function pops its own stack arguments (i386) }
  C386RegStructRet   : Boolean;     { -freg-struct-return: a C struct of 1, 2, 4 or 8 bytes comes back in eax / edx:eax (i386) }
  CGccHardFloat      : Boolean;     { -msse/-msse2/-mhard-float: --freestanding code may use SSE float (Linux's CC_FLAGS_FPU) }
  CGccCmodelKernel   : Boolean;     { -mcmodel=kernel }
  CGccPie            : Boolean;     { -fPIE: another object's function address is a GOTPCRELX load, which ld relaxes to a lea }
  CRetpoline         : Boolean;     { -mindirect-branch=thunk-extern: an indirect call or jump goes through
                                      __x86_indirect_thunk_<reg> (EmitIndirectCallR11) }
  CGccCmodelSet      : Boolean;     { any accepted -mcmodel= }
  CVisHiddenDefault  : Boolean;     { -fvisibility=hidden: a C definition without a visibility attribute is STV_HIDDEN. See ObjSymVisOther. }
  CPicMode           : Boolean;     { -fPIC/-fpic: an object for a shared library. Initial-exec TLS, the pxx runtime's copies HIDDEN, calls PLT32. See ObjSymVisOther. }
  CStaticOnly        : Boolean;     { -static: a C program that would import a libc name crtl does not define is an ERROR, not a dynamic link (feature-c-a-static-build-refuses-a-host-libc-symbol). See CWarnImplicitSystemImports. }
  CTlsInitialExec    : Boolean;     { -ftls-model=initial-exec: a static C thread-local in an x86-64 object is reached through the GOT too, so the object can go into a shared library. See EmitElfTlsAddr. }
  CGccCmodelLarge    : Boolean;     { -mcmodel=large: an x86-64 object reaches an IMPORTED variable through a private 8-byte slot (R_X86_64_64), never PC32. See X64LargeImportSlot. }
  X64ImpSlotOf       : array of Integer;   { -mcmodel=large: per Syms index, 1 + its slot's .data offset, or 0 = none yet }
  CSspProc        : Integer;
  CSspSlot        : Integer;
  CSspAligned     : Boolean;     { CSspProc's body aligned rsp once (X64DepthOn), so its epilogue's failure call needs no realignment }
  { an initialised flexible array member (bug-c-an-initialised-flexible-array-
    member-is-dropped): while CInitFamOpen, the aggregate walker gives a FAM no
    bound and CInitFamMax records the bytes its elements reach }
  { A call returning a record with Initialize/Finalize, whose value is not
    stored straight into a variable, gets a named per-call-site temp from
    WrapManagementOps, so the local wrap initialises it at routine entry and
    finalises it at exit (FPC's rule). IR lowering finds it by node here;
    IRForcedRetTmp hands it to IRAppendCall (sym + 1; 0 = none).
    bug-a-a-managed-record-function-result-runs-neither-initialize-nor-finalize }
  CallRetTmpNode, CallRetTmpSym, CallRetTmpProc: array of Integer;
  CallRetTmpCount: Integer;
  CallRetTmpStmt: array of Integer;     { statement that last used the temp }
  CallRetStmtOpen: array of Boolean;    { by statement number: still being walked }
  CallRetStmtCount, CallRetCurStmt: Integer;
  IRForcedRetTmp: Integer;
  IRForcedPrefill: Integer;   { 1 + AST of `x` in `x := F`, 0 = none: copied into F's scratch first }
  CInitFamOpen: Boolean;
  CInitFamMax: Integer;
  ElfTlsUsed      : Boolean;     { a SymElfTls variable exists: ThreadVarRewriteRange must run }
  TlsUserUsed     : Integer;     { bytes of TlsUserBytes handed out to `threadvar` declarations so far; the bump allocator's only state }
  TlsUserBytes    : Integer;     { the source-declared `threadvar` area, in bytes. TLS_USER_BYTES_DEFAULT unless -dPXX_TLS_USER_<rung> asked otherwise; set ONCE by ApplyTlsUserBytesOption before EmitTlsMainInstall and never touched again during a compile -- that invariant is the whole reason the fold of __pxxTlsBlockSize is sound. }
  TlsBlockSize    : Integer;     { DERIVED, never spelled twice: TLS_USER_FIRST_OFF + TlsUserBytes. The slot map plus the threadvar area; what EmitTlsMainInstall reserves, what the clone stub carves, and what __pxxTlsBlockSize folds to. }
  TlsArrToImage: Boolean; { while True, IRAppend points a C `__thread` array's address at the INIT IMAGE (slot TLS_SLOT_INIT_IMAGE) instead of the calling thread's block. Set only by CompilePendingGlobalInits' second pass over a thread-local array's initialisers, which is how new threads see them. feature-c-thread-local-arrays }
  ThreadVarRewriteHigh: Integer; { how far into the PERMANENT AST region (below ASTArenaFloor) ThreadVarRewriteRange has swept. Never a high-water mark of ASTNodeCount: the arena is rolled back per statement and node indices are REUSED -- see the routine, which records the one-statement bug that came of assuming otherwise }
  ParsingThreadVar: Boolean;     { ParseVarSection is running for a `threadvar` section, not a `var` one }
  BSS_SIG_NUM     : Integer;
  BSS_SIG_INFO    : Integer;   { the kernel's siginfo_t pointer, parked by the dispatch stub; read by __pxxSigInfo (SA_SIGINFO C handlers) }
  BSS_SIG_CTX     : Integer;  { the ucontext_t* the kernel passed the handler. Parked for the fault-to-RAISE work (rewrite the saved RIP to a raise stub before returning), which is the rest of feature-signal-siginfo-ucontext; read by __pxxSigContext. }
  ExceptionUsed   : Boolean;
  ProcExceptionCleanupFrameActive: Boolean;
  { THE PER-PROCEDURE MANAGED-LOCAL SWEEP THUNK (x86-64 only, today).

    Every RETURN point inlines the whole scope-exit release sweep, so a
    procedure with R returns and S releasable slots emits R*S releases for S
    slots' worth of work. These three arrays let the sweep be emitted ONCE per
    body, out of line, and CALLed from the second return onward.

    THEY ARE INDEXED BY PROC AND VALIDATED AGAINST BodyAddr, which is what makes
    them safe without a save/restore in each frontend's body emitter. A nested
    procedure has its own index, so an inner body can never reach the outer
    body's thunk; and if a body is ever emitted twice, the recorded address is
    below the NEW BodyAddr and is rejected rather than called. Zero means "none
    recorded" -- BSS is zero-initialised and no thunk can sit at code offset 0,
    so no per-body reset pass is needed anywhere.

    A stale address here would not crash: it would CALL INTO THE MIDDLE of
    whatever body now occupies that range, which is the same failure the DCE
    header warns about. Hence the guard is on the read, not on a reset. }
  ProcSweepThunkAddr  : array[0..MAX_PROCS-1] of Integer;  { code offset of the out-of-line sweep, 0 = none }
  ProcSweepThunkRetSym: array[0..MAX_PROCS-1] of Integer;  { the retSymIdx it was built for; a different one must not use it }
  ProcSweepFirstRet   : array[0..MAX_PROCS-1] of Integer;  { code offset of this body's FIRST inline sweep, 0 = none yet }
  { THE UNWIND LANDING PAD, DECIDED AFTER LOWERING INSTEAD OF BEFORE PARSING.

    A proc that can be unwound past needs a landing pad or its managed locals
    are never released. The gate for it used to be asked in the prologue, from
    ProcHasManagedLocalCleanup, which walks Syms[] for skLocal entries -- and the
    HIDDEN ARGUMENT TEMPS it should be asking about do not exist yet at that
    point: IRLowerAST mints them while lowering the body, long after the
    prologue was emitted. The gate was not filtering temps out; it was asked
    before they existed, so it was structurally incapable of a different answer.
    That leaked one heap block per raise, unbounded, where FPC reports 0 unfreed
    (bug-a-a-managed-temp-in-a-frame-unwound-by-an-exception-is-never-released).

    So the question is asked a SECOND time, inside CompileAST between IRLowerAST
    and IREmitMachineCode: the temps exist by then and no machine code has been
    emitted for the body yet, which are the two things the answer needs. Wanted
    is the request (set only for a plain body -- asm and generator bodies keep
    the prologue decision), LateArmed and LatePatch carry the answer back out to
    the landing pad, which lives in the proc parser and cannot see in here. }
  ProcCleanupFrameWanted: Boolean;
  { TRUE only while EmitProcCleanupLandingPadForTarget is emitting. The pad and
    the ordinary epilogue share one release pass, and one symbol kind must be
    treated differently in the two -- see SymSkipScopeExitRelease. }
  InUnwindCleanupPad: Boolean;
  ProcCleanupFrameLateArmed: Boolean;
  ProcCleanupFrameLatePatch: Integer;
  InLValueWrite   : Boolean;
  CurWriteFd      : Integer; { fd a write/writeln syscall targets; STDOUT by default, 2 for writeln(StdErr,..) }
  WriteFdWrapped  : Boolean; { inside IREmitWriteFdWrap's re-entry for a StdErr write node (see IRWriteNodeToStdErr) }
  CAttrPacked     : Boolean;
  CAttrAligned    : Boolean;
  CAttrCleanupFn  : AnsiString;   { __attribute__((cleanup(fn))): rides to the next token }
  CLexCleanTok    : array of Integer;      { ...recorded per token: the token after the attribute }
  CLexCleanFn     : array of AnsiString;   {    and the function it names }
  CLexCleanOff, CLexCleanLine: array of Integer;   { that token's SOffset and Line: indices move, these do not }
  CLexCleanCount  : Integer;
  CAttrAlignValue : Integer;
  CLexSawInline   : Boolean;   { `inline`/`__inline`/`__inline__` was dropped before the next token: rides it as CAttrFlags bit $400 }
  CAttrGnuInline  : Boolean;   { __attribute__((gnu_inline)): rides the next token as CAttrFlags bit $800 }
  CAttrNaked      : Boolean;   { __attribute__((naked)): rides the next token as CAttrFlags bit $4000 }
  CAttrVis        : Integer;   { __attribute__((visibility("..."))): the ELF st_other value (1 internal, 2 hidden, 3 protected); rides the next token as CAttrFlags bits 12..13. bug-c-visibility-attribute-was-ignored }
  CAttrWeak       : Boolean;   { __attribute__((weak)): rides the next token as CAttrAlignValues bit 16 }
  { __attribute__((constructor)) = 1, ((destructor)) = 2: rides the next token
    as CAttrFlags bits 8..9. The parser files the function in CCtorProcs /
    CDtorProcs, and the object's init/fini thunk calls them.
    bug-c-constructor-and-destructor-attributes-were-dropped }
  CAttrCtor       : Integer;
  { __attribute__((used)): the lexer puts the mark on the token after the
    attribute, as with constructor, but CAttrFlags and CAttrAlignValues have
    no bit left, and the attribute is rare -- so the marked token indices are
    listed (CDeclUsed scans them), and the procs that carried it too
    (DceMarkAll roots them under --emit-obj). }
  CAttrUsed       : Boolean;
  CAttrUsedToks   : array of Integer;
  CAttrUsedTokCount : Integer;
  CUsedProcs      : array of Integer;
  CUsedProcCount  : Integer;
  { __attribute__((ms_abi)), listed the same way: GRUB declares every EFI
    protocol member `ret (__attribute__((ms_abi)) *name)(..)`, so the mark
    lands on the `*` inside the declarator group (CFnGroupIsMsAbi). }
  CAttrMsAbi      : Boolean;
  CAttrMsAbiToks  : array of Integer;
  CAttrConv386    : Integer;   { regparm(N)/cdecl/stdcall in the attribute just read (ProcConv386 bits) }
  CAttrConvToks, CAttrConvVals: array of Integer;   { the token each such attribute rides, and its bits }
  CAttrConvTokCount: Integer;
  CAttrMsAbiTokCount : Integer;
  CCtorProcs, CDtorProcs : array of Integer;
  CCtorCount, CDtorCount : Integer;
  CCtorInMain : Integer;   { constructors main's init proc calls (an executable) }
  CEspObjNoMain : Boolean;    { a C object for ESP-IDF without main or app_main: its app_main is an empty weak stub }
  CMainInitEmpty : Boolean;   { the last CEmitMainInitProc had nothing to initialise }
  { File-scope asm (`__asm(".weak a\na = b")`, NetBSD's __weak_alias /
    __strong_alias): the aliases and the .globl/.weak binds it named, for the
    object writer. feature-c-file-scope-asm-symbol-aliases }
  CFsaAliasName, CFsaAliasTarget : array of AnsiString;
  CFsaAliasCount : Integer;
  { a NAMED label inside a function's inline asm (Linux's alternative.c
    `int3_selftest_ip:`) is an alias too: the routine itself (CFsaAliasProc,
    -1 = find CFsaAliasTarget by name) and the label's code offset in it }
  CFsaAliasProc, CFsaAliasOff : array of Integer;
  { named labels of the template being encoded: name, AsmBytes position }
  AttNamedLblName : array of AnsiString;
  AttNamedLblPos : array of Integer;
  AttNamedLblCount : Integer;
  { an inline asm section's data symbol (__pxx_asmsec_N): the alignment
    its asm asked for (.balign, 1 by default as gas's), by Syms index; 0 =
    not one. The object writer gives the section exactly that. }
  CAsmSecSymAlign : array of Integer;
  { ...and its ELF section flags from the asm's flag string ("ax" is
    ALLOC+EXECINSTR = 6), by the same index; 0 = .data's default (WA).
    objtool decodes only executable sections: Linux's .altinstr_replacement
    as WA was "special: can't find new instruction" on vmlinux.o }
  CAsmSecSymFlags : array of Integer;
  { ...and its sh_entsize ("M",@progbits,N), 0 = none }
  CAsmSecSymEntSize : array of Integer;
  { __attribute__((alias("target"))) on a declaration, as the LEXER finds it
    (name = the declarator just before the attribute). ParseCProgram files
    them as file-scope asm aliases after it resets those, since lexing runs
    first. bug-c-the-alias-attribute-was-ignored }
  CLexAliasName, CLexAliasTarget : array of AnsiString;
  CLexAliasWeak : array of Boolean;
  CLexAliasCount : Integer;
  CFsaBindName : array of AnsiString;
  CFsaBindKind : array of Integer;   { 1 = .globl, 2 = .weak }
  CFsaBindCount : Integer;
  { asm labels (`int foo(int) __asm("bar");`, `T v asm("sym");` -- NetBSD's
    __RENAME, kern_tc.c's time_second): C name -> link name.
    feature-c-asm-labels-rename-the-symbol }
  CAsmLblFrom, CAsmLblTo : array of AnsiString;
  CAsmLblCount : Integer;
  { __attribute__((section("name"))): the lexer files the name in
    CAttrSecNames and the next token carries its index + 1 in CAttrAlignValues
    bits 17..23 (CDeclSectionName reads it). SymSectionName / ProcIram are
    where the parser puts it: a global gets a section of that name in an ESP
    object (writeELF32RelIram), a function named .iram1* is an IRAM routine.
    feature-c-section-attribute-on-esp }
  CAttrSection    : AnsiString;
  CAttrSecNames   : array of AnsiString;
  CAttrSecCount   : Integer;
  SymSectionName  : array of AnsiString;   { by Syms index; '' = the default section }
  CAttrVector     : Boolean;   { __attribute__((vector_size(N))) in a user file: rides the next token as CAttrAlignValues bit 30, log2 of N in bits 24..29 (63: not readable) }
  CAttrVecLog     : Integer;
  CVecText        : array[0..30] of AnsiString;   { vector_size attributes the lexer could not read (a sizeof of a typedef): marks 32..62 name one, and the parser reads it }
  CVecTextN       : Integer;
  CVecSeen        : Boolean;   { some token has the mark }
  CVecPend        : Integer;   { the typedef statement being parsed has the attribute: log2 of N for its base type, -1 none }
  CVecTmpStamp    : array of Integer;   { by symbol: 1 + the procedure CVecVar made it a temporary of }
  CVecN           : Integer;   { the vector types made so far (cvector.inc): record, element kind, size }
  CVecRec, CVecTk, CVecBytes : array of Integer;
  CTypedefStmtN   : Integer;   { > 0 inside a typedef statement }
  CAttrModeBytes  : Integer;   { __attribute__((mode(QI/HI/SI/DI/word))) width, 0 = none; rides the next token as CAttrFlags bit 128 + CAttrAlignValues bits 24..31 }
  CLexUnsignedSuffix : Boolean; { last C integer literal had a u/U suffix }
  CLexLongCount : Integer;      { last C integer literal's l/L suffix count (1=long, >=2=long long) }
  CLexHexOctal : Boolean; { last C integer literal was hex or octal (radix<>10) — C types these through the unsigned rungs of the constant ladder, decimals do not }
  CLexFloatSuffixF : Boolean; { last C float literal carried an f/F suffix — it has TYPE float, not double (sizeof, and the width its arithmetic is done in) }
  { Declaration-order gating for program/unit GLOBAL VARIABLES (declare-before-use,
    FPC-parity). The whole-program pre-scan registers every global before any body
    compiles, which otherwise lets a routine bind a global declared textually below
    it (a stray-name / reentrancy hazard, e.g. a shared loop counter). Each global
    var records the token index where it was declared; while compiling a routine
    body, FindSym hides a global whose declaration token is past the body's header
    token (i.e. declared after the routine). Token positions are absolute into the
    single expanded Tokens[] stream, so methods, forward decls and unit/builtin
    routines are all handled by real source position — no registration-order
    bookkeeping. Types/consts/procs stay forward-visible (legit mutual recursion). }
  CurBodyHdrTok    : Integer;    { token index of the routine body being compiled; high = see all (outside a body) }
  AllocStaticLocal : Boolean;    { while True, AllocVar/AllocArray place storage in BSS even inside a routine, and mark the symbol SymStaticLocal. Set only around a routine-LOCAL typed const, whose FPC semantics are static-and-persistent, never per-call }
  DeclOrderStrict  : Boolean;    { hide a global var declared after the current body's header }
  LaxDeclOrder     : Boolean;    { user opt-out (--lax-decl-order / {$DECLORDER OFF}): when True, ParseProgram sets DeclOrderStrict := False — restores the old lenient forward-visible-global behavior }
  RequireForward   : Boolean;    { --strict / --require-forward / {$STRICT ON}: enforce FPC's routine visibility (header above the call: full def / forward; / interface / method) instead of the pre-scan's auto-forward. Default off; --mimic-fpc implies. The FPC-free seed-ordering proxy (feature-require-forward-strict-mode). }
  NilSelfMethods   : AnsiString; { '|tfoo.find|..': Pascal methods whose body compares Self with nil, so a nil receiver is legal -- see RecordNilSelfMethods }
  NoNilCheck       : Boolean;    { user opt-out (--no-nil-check): skip the emitted nil check at CALL-SHAPED sites (a call through a nil procvar / method pointer today). Default ON, following --no-div-check's model rather than --fpc-float-errors': the check does not change what a working program computes, only whether a program that was already dead dies usefully — before the fault, from ordinary call context, so a hook can raise a catchable EAccessViolation and a target with no signal runtime at all (xtensa) gets the only mechanism it can have. feature-a-emitted-nil-checks }
  NoDivCheck       : Boolean;    { user opt-out (--no-div-check): skip the pre-divide zero check on integer div/mod (FPC-style runtime error 200 is the default; without the check x86 raw-SIGFPEs, ARM silently yields 0 and RISC-V yields all-ones). Emitted by every backend EXCEPT xtensa (bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only landed the other five; xtensa's remainder is bug-a-the-div-by-zero-check-is-still-missing-on-xtensa). }
  FpcFloatErrors   : Boolean;    { --fpc-float-errors: emulate FPC's float error behaviour — unmask exInvalidOp/exZeroDivide/exOverflow at entry (FPC's own default, measured) and install a SIGFPE hook that reports runtime error 205/206/207/208. OPT-IN: pxx's default is quiet IEEE (inf/NaN propagate), a user decision from 2026-07-02, and this flag is the whole point of feature-float-exception-mask-control — being ABLE to emulate FPC without becoming it. x86-64 only, needs the signal runtime. }
  FpcMemErrors     : Boolean;    { --fpc-mem-errors: hook SIGSEGV/SIGBUS so a memory fault reports FPC's runtime error 216 and exits 216, instead of dying on the kernel default with no message and exit 139. OPT-IN, mirroring --fpc-float-errors: installing it changes how EVERY binary dies (no core dump unless the handler declines), which is a decision rather than a detail — decide-segv-runtime-error-default. x86-64 only, needs the signal runtime. }
  NoSignals        : Boolean;    { user opt-out (--no-signals): skip the default signal runtime (SIGINT/SIGTERM dispatch + SetSignalHandler support). Default ON, no auto-detection — user decision, see feature-signal-handlers. The signal runtime is NOT x86-64-only (measured 2026-09-04 on all five hosted targets: install, deliver, read the number, revert to the default disposition and die of it); TargetHasSignalRuntime is the axis. }
  { The AST arena is per-proc scratch: a body compiles and ASTNodeCount goes
    back to the floor, handing those nodes out again. That holds while ONE
    parse is live — but a NilPy module accumulates its import-time statements
    across the whole file, and parsing it compiles other units (tkinter, a
    sibling .py) whose bodies reset the arena underneath it. The module's own
    statement list was then re-allocated as something else: its init proc
    compiled whatever the later parse had put there, and rejected the build at
    the module's last line. Raised while such a parse is live so a nested reset
    cannot drop below it. See
    bug-nilpy-module-ast-recycled-by-nested-unit-compile. }
  ASTArenaFloor    : Integer;
  StrictIR         : Boolean;    { DEFAULT ON (--no-strict-ir opts out): IRVerify hard-errors on any IR_UNSUPPORTED node (a frontend could not lower an AST node). Turns "frontend gap -> silent nondeterministic self-host miscompile" into an immediate compile error naming the AST kind. All frontends incl. Rust measured 0 before the flip. See feature-selfhost-guard-ir-unsupported / bug-selfhost-multifn-ifelse-miscompile. }
  ExcSetJmpAddr   : Integer;
  ExcSpillAddr    : Integer;  { xtensa windowed only: the register-window spill chain }
  ExcLongJmpAddr  : Integer;
  ExcRaiseAddr    : Integer;
  ExcAdoptAddr    : Integer;  { x86-64: the helper a `try` entry calls when this thread does not own the gs block (TLS_SLOT_OWNER_FS); -1 = not emitted, no check }
  CoroutineUsed   : Boolean;
  CoSwitchAddr    : Integer;  { code address of the bare CoSwitch context-switch stub }
  CloneStubAddr   : Integer;  { code address of the bare clone+trampoline thread-spawn stub; 0 = not yet emitted (lazy) }
  CurProcIsAsync  : Boolean;  { parsing the body of an `; async;` routine (legalises `await`) }
  CurProcIsGenerator : Boolean; { parsing the body of a `; generator;` routine }
  CurGenSelfSym   : Integer;  { sym idx of the generator body's hidden self-pointer local }
  CurGenSeenYield : Boolean;  { a yield was seen in the current generator body (validation) }
  GenTryDepth     : Integer;  { try-nesting while parsing a generator body (yield-in-try is illegal in v1) }
  CurProcIsStackless : Boolean; { parsing the body of a `; generator; stackless;` routine }
  CurGenStateCtr  : Integer;  { next state number to assign to a yield in the current stackless body }
  CurGenSlotNext  : Integer;  { next persistent-slot index (offset = SL_OFF_SLOTS + 8*idx) }
  CurGenScopeBase : Integer;  { first sym idx of the current stackless generator's scope (save/restore only its own slots, never leaked globals) }
  CurGenElemOff   : Integer;  { record element: byte offset of the CURRENT record region in the instance (-1 = scalar element) }
  CurGenElemRecId : Integer;  { record element: record id of the yielded record type }
  CurGenElemIsVariant : Boolean; { variant element: the CURRENT region holds a 16-byte variant, stored by ARC-correct assignment (Nil Python's values are variants) }
  CurGenElemFloatBytes : Integer;  { float element: 4/8, the width its bits ride the CURRENT word at (SLFloatSlotBytes); 0 otherwise }
  CurGenElemFloatTk : TTypeKind;   { the element kind, for the yield's conversion temp }
  GenStateLabelIdx : array[0..MAX_GEN_STATES-1] of Integer; { resume label (GotoLabel slot) per state }
  SigRestorerAddr : Integer;  { code offset of the SA_RESTORER stub (rt_sigreturn) — x86-64 requires a userspace restorer }
  SigDispatchAddr : Integer;  { code offset of the shared signal dispatch handler (hook table -> call, else redefault + re-raise) }
  SigInstallAddr  : Integer;  { code offset of the callable install routine: edi = signal number -> rt_sigaction(sig, dispatch) }
  FpcFloatErrStubAddr : Integer; { code offset of the --fpc-float-errors SIGFPE decoder stub: reads BSS_SIG_CODE, prints the matching FPC runtime error (205/206/207/208, plus 200/215 for the integer FPE causes) and exit_group()s with it. Installed as the SIGFPE hook at program entry; never returns, because returning would re-run the faulting instruction with the kernel-restored unmasked MXCSR forever. feature-float-exception-mask-control }
  FpcMemErrStubAddr : Integer;  { code offset of the --fpc-mem-errors SIGSEGV/SIGBUS decoder stub: reads BSS_SIG_NUM + BSS_SIG_CODE, prints `Runtime error 216 (...)` and exit_group(216). Installed as the hook for both signals at program entry; never returns, because returning would re-run the faulting instruction forever. }
  SigSetHookAddr  : Integer;  { code offset of the SetSignalHandler stub: edi = signal, rsi = handler address -> store hook slot, fall through into SigInstallAddr }
  IOLockAddr  : Integer;  { code offset of the --threadsafe I/O statement-lock acquire stub (reentrant owner-tid spinlock over BSS_IO_OWNER/DEPTH) }
  IOUnlockAddr: Integer;  { code offset of the matching release stub }
  HeapLockAddr  : Integer; { code offset of the --threadsafe heap-lock acquire stub (reentrant owner-tid spinlock over BSS_HEAP_OWNER/DEPTH). 0 = not emitted; the acquire site falls back to the old ownerless inline loop rather than calling address 0. }
  HeapUnlockAddr: Integer; { code offset of the matching release stub }
  HeapLockSlowAddr : Integer; { code offset of the --threadsafe heap-lock CONTENDED path
                                (EmitHeapLockSlowStub, ir_codegen.inc). The fast path stays
                                inline and byte-identical; only the branch that used to enter
                                an unbounded spin now calls here, which is what gives the
                                deadlock diagnosis one place to live. 0 = not emitted, and
                                every acquire site tests that and falls back to the old
                                unbounded loop rather than calling address 0. }
  Div0StubAddr : Integer;  { code offset of the shared div-by-zero abort stub
                             (write "Runtime error 200 ..." + exit_group(200)),
                             emitted unconditionally on x86-64; the fallback
                             call target when builtinheap (PXXDivZero) is not
                             pulled in. See bug-integer-div-zero-sigfpe-uncatchable. }
  PyBitFloatErrStubAddr : Integer;  { code offset of the shared NilPy bitwise-on-
                             float TypeError abort stub (write the message +
                             exit_group(219)); emitted on the NilPy x86-64 path.
                             A bitwise op with a float variant operand raises in
                             Python rather than truncating — see
                             bug-nilpy-bitwise-on-float-variant-truncates. }
  AnsiStrReleaseAddr : Integer;
  { Scratch for Pascal Variant arithmetic operand coercion: two 16-byte variant
    slots plus two saved operand addresses (48 bytes), allocated on first use in
    EmitVarBinOp. One shared pair is sound for the same reason the per-node
    result slot is: both operands are fully evaluated before the binop runs, and
    the coercion helper cannot re-enter a variant binop. }
  VarCoerceScratchOff : Integer;
  VarCoerceScratchSet : Boolean;
  AnsiStrRetainAddr  : Integer;
  AnsiStrFromLiteralAddr : Integer;
  BytesEqAddr : Integer;        { x86-64: compare rcx bytes at rsi and rdi -- see EmitBytesCmpStubs }
  BytesOrderAddr : Integer;
  AnsiStrUniqueAddr : Integer;
  AnsiStrConcatAddr : Integer;
  AnsiStrAppendAddr : Integer;  { in-place `s := s + x` — see EmitAnsiStrAppend }
  VarStrAppendAddr  : Integer;  { the same, on a VARIANT slot (NilPy's shape) }
  AnsiStrLoadFileAddr : Integer;
  PyZeroedProc  : Integer;  { CompileAST mid-body tyClass zero-init watermark:
                              which proc the watermark belongs to (-2 = none) }
  PyZeroedUpTo  : Integer;  { first sym index NOT yet nil'd for that proc }
  PyPrologueTo  : Integer;  { ...and the first one its prologue did not know (PyInitVariantLocals) }
  PyPrologueBase: Integer;  { whose prologue that was: its ScopeBase }
  IRTempsZeroedTo: Integer; { CompileAST's pass over the unnamed temps reached to here }
  ObjBlobBodyEmitting: Boolean;  { EmitObjBlobBody's own call: EmitCallProc must not reroute it }
  ObjRetainBlobAddr  : Integer;  { reg-preserving wrapper over PXXObjRetain (rax = obj);
                                   population-tag guard + finalizer hook live in the
                                   Pascal proc (feature-nilpy-object-reclamation) }
  ObjReleaseBlobAddr : Integer;  { same, over PXXObjRelease }
  { The inline fast paths in front of those two blobs (EmitObjRefFastPath) read
    builtinheap's HeapLow/HeapHigh, which do not exist yet when the blobs are
    emitted: the GlobFix rows are recorded here and filled in by
    PatchObjRefFastPaths once every unit is parsed. }
  ObjFastFixIdx  : array[0..3] of Integer;
  ObjFastFixIsHi : array[0..3] of Boolean;
  ObjFastFixN    : Integer;
  ObjFastStart   : array[0..1] of Integer;   { first byte of each fast path }
  ObjFastSlow    : array[0..1] of Integer;   { ...and its slow-path landing }
  ObjFastN       : Integer;
  IntfRetainBlobAddr : Integer;  { same, over PXXIntfAddRefAny  (VT_INTF_TAG payloads) }
  IntfReleaseBlobAddr: Integer;  { same, over PXXIntfReleaseAny (VT_INTF_TAG payloads) }
  { The variant clear/retain pair, out of line for the same reason the
    ansistring and object pairs are. It used to be emitted INLINE at every site
    -- ~96 bytes x 9,859 sites on a zero-byte .npy, i.e. ~42% of the whole
    2.23 MB output, and 138,026 of the text assembler's 139,657 AsmTextLine
    calls (perf-a-every-npy-compile-still-rebuilds-the-whole-nilpy-runtime).
    Emitted by EmitVariantBlobs at the tail of EmitAnsiStringRuntime, which is
    exactly as conditional as the status quo: the body calls AnsiStrReleaseAddr
    and ObjReleaseBlobAddr, so any program that can reach it already ran that. }
  VariantClearBlobAddr  : Integer;  { rax = variant slot address; preserves rax }
  VariantRelPayloadBlobAddr : Integer;  { as above, minus the slot zeroing — the
                                         assignment path; bug-a-a-variant-assigned-to-itself-becomes-empty }
  VariantRetainBlobAddr : Integer;  { same }

  { grown by TokCharFits, up to TOKCHAR_CAP: a static pool of that size
    would be BSS past NetBSD's 256 MB default data limit (see Procs) }
  TokChars   : array of Char;
  TokCharLen : Integer;
  { File-read staging buffer for LoadFile. Global rather than a stack local: an
    8 MB frame overflowed a default 8 MB process stack (the FPC-seeded
    cold-bootstrap binary segfaulted in LoadFile's prologue). Single-use and never
    re-entered (include loads are sequential), so a shared global is safe here.

    DYNAMIC since 2026-09-05: 8 MB of BSS in EVERY self-hosted compiler for a
    buffer that self-hosted compiler never touches. `LoadFile` is intercepted in
    the parser as a builtin (pasparser_stmt.inc, backed by PXXStrLoadFile), so
    the Pascal body below is reached ONLY by the FPC-seeded bootstrap binary —
    measured, not read off the source: the pinned compiler loads a 30 MB unit
    correctly through an 8 MB buffer and a single 8 MB `sysread`, which is only
    possible because it never runs that code.

    On the seed path the fixed size was also a real ceiling. One `sysread` of at
    most STRING_CAP meant a file over 8 MB was read short and compiled as its
    first 8 MB with no diagnostic, and a truncated source usually still parses.
    LoadFile now loops to EOF and grows this. Narrow — the seed compiler is the
    cold-bootstrap one — but silent, and sqlite's amalgamation is already the
    same order of magnitude.

    It also stopped borrowing STRING_CAP, which is the TOKEN CHAR POOL's
    capacity and has ~40 overflow checks against it. One constant was sizing two
    unrelated things, so a bump for one silently moved the other.
    feature-dynamic-compiler-tables }
  LoadFileBuf : array of Byte;
  LoadFileCap : Int64;     { never shrinks across loads, like TokCapacity; 64-bit: gcc 14's libbackend.a is 1.2 GB }
  { Token stream — parallel arrays, DYNAMIC (grown by EnsureTokCapacity, called after
    every Inc(TokCount) append + once at startup). Indexed by token id; the parser only
    READS by index (no raw @Tokens[i] held across a grow — audited), so realloc is safe.
    Was array[0..MAX_TOKENS-1] (2M) — the single biggest BSS consumer (~80 MB) and the
    fixed cap sqlite's 257k-line amalgamation broke (feature-dynamic-compiler-tables). }
  Tokens     : array of TRawToken;
  TokPackRecords : array of Integer;
  TokQChecks : array of Boolean; { {$Q+}/{$OVERFLOWCHECKS ON} state at this token — the parser reads it at BINOP creation so the switch is lexically scoped (tint642 flips it between sections) }
  TokAssertions : array of Boolean; { {$C+}/{$ASSERTIONS ON} state at this token — read at the `Assert` soft-alias site in ParseStatementAST, which is the LAST point before the argument expressions are parsed into the AST. Off means the whole call is compiled out, condition included. }
  TokNChecks : array of Byte;    { {$NILCHECKS} tri-state at this token — read at AllocNode, lexically scoped like TokRChecks (feature-a-emitted-nil-checks) }
  TokRChecks : array of Boolean; { {$R+}/{$RANGECHECKS ON} state at this token — read at AN_ASSIGN creation (AllocNode), lexically scoped like TokQChecks (feature-pascal-range-checks-r-plus) }
  TokIChecks : array of Boolean; { {$I+}/{$IOCHECKS ON} state at this token — opt-in Text-I/O failure raising (feature-pascal-io-checks-i-plus; the FPC-DEFAULT flip is a user dialect call, see the ticket) }
  TokScopedEnums : array of Boolean;  { {$SCOPEDENUMS} state at each token }
  TokHMinus : array of Boolean;   { {$H} state at each token, for the reason TokPackEnum has one: directives run in the LEX pass, so a global read at parse time gives the LAST {$H} in the file to every declaration in it }
  TokPackEnum : array of Integer;  { {$PACKENUM} state at each token. Per-token for the reason TokScopedEnums is: directives run in the LEX pass, so by the time the parser reaches a type section the global holds the LAST value in the file, not the one in force at the declaration. A file with a single {$PACKENUM} cannot tell the two apart -- both readings give the same number -- which is why the parser must read the snapshot and not PackEnumVal. }
  { The token's SOURCE SPELLING -- offset and length into TokChars, exactly like
    SOffset/SLen but populated for EVERY token, and carrying no other meaning.
    A SEPARATE channel on purpose: SOffset/SLen is not a text field, it is a
    per-kind channel where emptiness is a flag. On tkInteger `SLen > 0` MEANS
    "wider than Int64" (asserted in pasparser_expr.inc, not in the lexer), on
    tkString empty is a legitimate '', and on tkIdent it is the NAME rather
    than the span (`&String` stores the bare name). Writing spellings into it
    makes every integer literal a promotable wide int and `writeln(42)` stops
    compiling -- measured.
    These two are read ONLY by diagnostics (the `near:` window, Expect's
    "before X"), so nothing can come to depend on their emptiness.
    bug-a-the-token-pool-stores-text-only-for-identifiers-and-strings }
  TokSrcOff : array of Integer;
  TokSrcLen : array of Integer;
  CAttrFlags : array of Word;   { bits 0..7 below; 256 = constructor, 512 = destructor (CAttrCtor); $2000 = carries __attribute__((cleanup)); $4000 = naked; $8000 = a `volatile` was dropped before this token }
  CAttrAlignValues : array of Integer;
  TokCount   : Integer;
  TokCapacity : Integer;   { current allocated length of the token parallel arrays (grown by EnsureTokCapacity) }
  TokPos     : Integer;
  MainProgramTokCount : Integer;
  { True only while parsing the TARGET of a NilPy `del`. The del lowering parses
    `c[k]` as an ordinary expression and then REWRITES the node it gets, rather
    than re-implementing the postfix grammar — so it depends on which node the
    subscript arms build. A class declaring only `__delitem__` has no
    `__getitem__`, and the not-subscriptable refusal (added for
    bug-nilpy-subscript-read-without-getitem-yields-garbage) replaced the plain
    AN_INDEX that rewrite looks for with a run-time TypeError call, so
    `del o[7]` stopped compiling — the red twatch filed as
    regression-test-nilpy-test-nilpy-delitem-dunder.

    A `del` target is not a read, so the refusal does not apply to it; this flag
    is how the arm can tell. Scoped to the one PyParseBoolExpr call in the del
    parser and restored after. }
  PyInDelTarget : Boolean;

  { variables that live in a shared library: the symbol here and the imported
    `procedure` whose address is theirs. feature-p-external-variables-in-executables }
  ExtVarSym: array of Integer;
  ExtVarProc: array of Integer;   { -1 until first used }
  ExtVarCount: Integer;
  StdRedirect : Boolean;   { the source opens Input or Output as something else: a bare Read or Write goes through the variable }
  StdBareRest : Integer;   { ParseTextWriteRest/ReadRest called for a statement that names no file: 1 = at its first argument, 2 = it has no parentheses }
  PasLexFileStart: Integer; { first token of the Pascal file being lexed: what a
                         conditional may see, beside the units the file names }
  PyExprMode : Boolean;  { True only while parsing Nil Python expressions: gives `and`/`or`/`not`
                           Python precedence (below comparison) via PyParseBoolExpr; suppressed
                           in Pascal RTL units pulled in by .npy programs }

  { THE ARGUMENT NODES PyFixIterableArgs REPLACED ON SPECULATION, per argument
    position, or -1.

    Its `procIdx < 0` arm drains every user-iterable argument so the overload
    match can be RETRIED once -- that is what gives `sum(bag)` the
    `sum(TPyList)` row. The retry is a guess, and a guess that fails has to be
    taken back: the drain rewrites the caller's AST in place, so a failed retry
    used to leave `f(bag)` calling f with `list(bag)` where the source said
    `bag`, silently, with no diagnostic anywhere.

    Measured 2026-09-14 -- the shape is a def with a DEFAULTED TRAILING
    PARAMETER called without it, where an argument's class declares __iter__:

      mt.x2(panels)        -> first match -1, drained, RETRY ALSO -1, and the
                              defaulted-arity path below then lowered a correct
                              two-argument call carrying the drained list
      mt.x2(panels, "T")   -> matched at once, nothing touched

    The callee received a TPyList, dispatched `panels.panel(key)` through
    TPyList's method table and called whatever data sat at slot 0x28. Same
    function, same binary; the CALL SITE alone decided.
    bug-n-a-failed-overload-retry-leaves-a-drained-argument-behind }
  PyIterDrainSaved : array[0..MAX_PROC_PARAMS-1] of Integer;

  { THE ONE TOKEN ParseClassRecordSelectors MUST NOT WALK THROUGH, or -1.

    `@a.b.Foo` needs the chain `a.b` parsed as a VALUE and `Foo` taken as a
    method REFERENCE, and the selector walker has no way to be told that: it
    consumes every `.` it can reach and the final one becomes a CALL. Setting
    this to the index of the last `.` in the designator stops the walk one
    selector short, which is the whole of the mechanism -- the `@` arm then
    resolves that last name itself and builds the AN_METHODREF.

    An ABSOLUTE token index and not a depth or a countdown, deliberately: a
    nested parse inside the chain (`@o.Items[i + 1].Ev`) runs the same walker
    over DIFFERENT tokens, and an absolute index can never collide with one of
    them, because the stop dot is at the outer level by construction. A flag or
    a counter would need saving and restoring at every nested entry, which is
    the shape this kind of parser state gets wrong.

    -1 = no stop, which is every path but the THREE arms that set it:
    pasparser_expr.inc's `@a.b.Foo` arm and its class-type sibling, and
    pasparser_call.inc's TryParseParenlessMethodRef. Each resets it to -1
    immediately after the walk it bounds. This line said "the one `@` arm" until
    2026-09-09 and had been stale since the parenless arm landed -- the count is
    what makes "safe by construction" checkable, so it is the part that must
    stay true.

    READ BY BOTH SELECTOR WALKERS since 2026-09-09: ParseClassRecordSelectors
    and ParseLValueAST. It was read by only the first, which is why callers grew
    a second hand-written route for a symbol-rooted receiver. }
  AtStopDotTok : Integer;
  { The token index of a member NAME that ParseClassRecordSelectors reads as if
    a `.` had just been consumed before it -- the bare name inside `with x do`
    that a helper of x declares. ParseLValueAST's with loop rewinds to the name
    (`TokPos := idx; Next`), sets this and calls the walker, which clears it at
    once. An absolute index for AtStopDotTok's reason above: a nested walk over
    the call's arguments runs over other tokens and can never match it. -1
    everywhere else. bug-p-with-rec-do-a-helper-member-is-undefined }
  AnyIntrinsicNamedMeth : Boolean;   { some class has a method NamesHardIntrinsic knows }
  SelMemberTok : Integer;
  { The Self node of an `inherited Prop`: the accessor called on it is the
    ancestor's own, not the virtual one (MakeAccessorCall). -1 elsewhere. }
  InhSelfNode : Integer;

  BLabelLineNums : array[0..255] of Int64;
  BLabelCodePoss : array[0..255] of Integer;
  BLabelCount    : Integer;

  { goto/label fixup tables for Pascal label declarations }
  GotoLabelNOff   : array[0..MAX_GOTO_LABELS-1] of Integer; { name offset in TokChars }
  GotoLabelNLen   : array[0..MAX_GOTO_LABELS-1] of Integer; { name length }
  GotoLabelCodePos: array[0..MAX_GOTO_LABELS-1] of Integer; { code position; -1 = not yet placed }
  GotoLabelBase : Integer;   { index where the CURRENT routine's labels start in the GotoLabel* tables. A routine used to reset GotoLabelCount to 0 and restore it on exit, which restored the COUNT but not the CONTENTS -- its labels were written over the enclosing program's slots, so `program p; label la; procedure Q; label lq; ...` lost `la` and the main body's `la:` died with "AN_LABEL: undeclared label". Every lookup scans [GotoLabelBase, GotoLabelCount) so a nested routine neither sees nor clobbers the enclosing scope's labels; a non-local goto stays impossible, which is the Pascal rule anyway. bug-p-a-routines-label-section-clobbers-the-enclosing-programs-labels }
  { The fresh-buffer temp an AN_DYN_COPY / AN_DYN_DELETE / AN_DYN_INSERT just
    yielded, or -1. Those three build a hidden dyn-array local, fill it and hand
    back its handle; the PARSER wraps the node in `arr := <handle>`, and the
    dyn-array store RETAINS. So the buffer was held twice — once by arr, once by
    the temp — and the temp's half was only dropped by the scope-exit release
    walk. Nothing leaked and nothing dangled, but `arr := nil` then destroyed
    nothing: the survivors of a Delete over a COM-interface array died at
    procedure exit instead, one scope late, which any destructor with a side
    effect can see (fpc-testsuite tarray11's CheckFreedArray).
    Cleared on entry to the AN_ASSIGN arm, set by the three arms, consumed and
    cleared right after that arm's store — so a dyn node lowered somewhere that
    is NOT an assignment RHS can never leave a value a later assignment picks up.
    bug-a-a-dynarray-delete-temp-holds-the-new-buffer-until-scope-exit }
  DynResultTempSym : Integer;
  FrozenStoreTmp   : Integer;   { this body's owner of computed strings on their way into a string[N], -1 = none yet }
  CEOrdTk  : TTypeKind; { WHICH ORDINAL the const expression just folded by ConstEval yielded. ConstEval collapses every ordinal (char, enum, bool) to a bare Int64 -- a genuine simplification that is why Ord/Succ/Pred need no code at all -- so the declaration site has no way to ask what kind came back and used to guess from the FIRST TOKEN. That is right for a bare literal and wrong for every folded form: `const X = eB` printed 1, `const Z = Low(TE)` printed 0, `const W = Low(TC)` printed 97. tyInteger unless an arm says otherwise; tyBoolean and tyChar are the two it can say. Propagated through the levels: a relational sets tyBoolean, and/or/xor keep tyBoolean only when BOTH operands were boolean, everything else clears to tyInteger. Read by the untyped-const declaration immediately after its own top-level ConstEval call. bug-p-the-constant-evaluator-erases-an-ordinals-type }
  CEEnumId : Integer;   { companion to CEOrdTk: the enum TYPE id when the folded value is an enum member, else -1. An enum is not a TTypeKind in this dialect -- an enum symbol is tyInteger with SymSemId >= 0 (see pasparser_decl.inc's VDTk handling) -- so the kind alone cannot carry it. }
  GotoLabelIRId   : array[0..MAX_GOTO_LABELS-1] of Integer; { IR label ID for IR path; -1 = unallocated }
  { The exception region a label was placed in, and the gotos seen before it,
    per GotoLabel slot. Valid only while the matching *Serial equals
    IRLowerSerial, so no frontend has to initialise them
    and a stale entry from another body can never match. A goto whose region is
    not its label's jumps into or out of a protected region with no
    IR_EXC_ENTER / IR_EXC_LEAVE: the frame chain then points into dead stack
    and the next unhandled raise longjmps into it. IRCheckGotoRegion. }
  GotoLabelRegion       : array[0..MAX_GOTO_LABELS-1] of Integer;
  GotoLabelRegionSerial : array[0..MAX_GOTO_LABELS-1] of Integer;
  GotoPendHead          : array[0..MAX_GOTO_LABELS-1] of Integer;   { first GotoRec* waiting on the slot's label }
  GotoPendSerial        : array[0..MAX_GOTO_LABELS-1] of Integer;
  { gotos seen before their label, a per-slot list in one pool (IRReset empties
    it). A LIST, not the first goto: with two forward gotos from different
    regions only the label can say which one crosses. }
  GotoRecRegion         : array[0..2*MAX_GOTO_LABELS-1] of Integer;
  GotoRecNode           : array[0..2*MAX_GOTO_LABELS-1] of Integer;
  GotoRecNext           : array[0..2*MAX_GOTO_LABELS-1] of Integer;
  GotoRecCount          : Integer;
  IRLowerSerial         : Integer;   { bumped by IRReset; 0 = no body lowered yet }

  { Scratch stack for IRLowerAST's statement-sequence lowering, which used to
    recurse down the AN_SEQ right spine — ONE FRAME PER STATEMENT. IRLowerAST's
    frame is ~6 KB, so a module with ~1700 statements needed ~10 MB of stack and
    the compiler SEGFAULTED at the 8 MB default with no diagnostic. Measured on
    html5lib: 1728 frames deep, and the crash landed in an unrelated leaf far
    from the cause.

    Used with stack discipline — each nesting level records its base index and
    restores it — so a sequence nested inside another sequence's statement
    reserves its own slots above and cannot disturb the outer one. Depth is now
    O(block nesting) instead of O(statements).

    Sized for one MILLION accumulated statements, which is far past any real
    input, and an overflow REPORTS rather than crashing — the property the old
    code could not offer at any size.
    bug-n-the-module-locals-cap-hides-a-compiler-stack-overflow }
  IRSeqSpine    : array of Integer;
  IRSeqSpineTop : Integer;
  IRSeqSpineCapacity : Integer;
  { C `lv OP= rhs` desugars in cparser to `lv = lv OP rhs` REUSING the one lvalue
    AST node, so lowering it twice ran its side effects twice (`*f() += 1` called
    f twice, `a[i++] += 1` stepped i twice). These pin that node to the address
    and the value it was lowered to ONCE, for the duration of the rewritten
    assignment; IRLowerAST and IRLowerDestAddress answer from them instead of
    walking it again. -1 when no compound assignment is being lowered; saved and
    restored around nesting (`a[i++] += (b[j++] += 1)`).
    bug-c-a-compound-assignment-evaluates-its-lvalue-twice }
  IRCompoundLvAST  : Integer;   { the shared lvalue AST node, or -1 }
  IRCompoundLvAddr : Integer;   { its address, lowered once }
  IRCompoundLvVal  : Integer;   { the load through that address, one value node }
  GotoLabelCount  : Integer;
  GotoFixupCodePos: array[0..255] of Integer; { code position of the jmp rel32 operand }
  GotoFixupNOff   : array[0..255] of Integer; { name offset }
  GotoFixupNLen   : array[0..255] of Integer; { name length }
  GotoFixupCount  : Integer;

  { Constant global-var initializers (`var x: T = v;` / `= (e0,e1,...)`). Each
    entry is one assignment `sym` or `sym[elem] := value`, compiled into the
    program entry just before `main begin`. }
  { DYNAMIC (grown at the append chokepoint via EnsurePendingInitCapacity):
    quickjs blows any fixed cap — and the C-side writers used to check the cap
    with `if count < MAX` and silently DROP the excess, leaving those globals
    zero at runtime (native_error_name all-NULL). }
  PendingInitSym  : array of Integer;  { target symbol }
  PendingInitElem : array of Integer;  { array index (MAY BE NEGATIVE), or PI_ELEM_NONE / PI_ELEM_ADDRG }
  PendingInitVal  : array of Int64;    { constant value }
  PendingInitValAux: array of Integer; { string length / spare }
  PendingInitKind : array of Integer;  { 0=int, 1=string literal, 2=proc addr,
    3=float, 4=addr-of-sym, 5=metaclass, 8=classref, 9=baked set mask,
    10=Val IS AN AST NODE INDEX. Kind 10 is the escape from an enumeration:
    the other nine each name a CONSTANT SHAPE the emitter knows how to
    rebuild, which is right for everything that bakes into Data[] and wrong
    for `var v: array of LongInt = (1, 2, 3)` -- a dynamic array is a heap
    object with no constant form at all, so the initialiser has to stay an
    EXPRESSION and run at program entry like the assignment it is. }
  PendingInitTk   : array of Integer;  { value type kind }
  { Record typed-const field: source span of the field name, so the emitter builds
    `sym.field := value` instead of `sym[elem]`. SOff = -1 when not a field. }
  PendingInitFOff : array of Integer;
  PendingInitFLen : array of Integer;
  { The target a pending init writes is a PATH, not a field: `C.p.x`, and
    `C.a[k].y`, are as ordinary in an FPC record constant as `C.f` is. FOff/FLen
    above carry the FIRST field span; every deeper step lives in the PIPath* pool, which the emitter walks as a loop
    instead of building one AN_FIELD.

    Adding an F2Off/F2Len pair instead would have made one-level nesting work in
    about ten lines and left `a.b.c.d` rejected for the next person to add F3 —
    the second path devdocs/dev/normalise-dont-special-case.md is about. A pool
    plus a start/count costs the same and has no depth in it at all.

    A step is a field name's span, or an index when its length is -1. }
  PendingInitPStart: array of Integer; { first PIPath* entry of this init's extra field spans }
  PendingInitPCount: array of Integer; { how many; 0 = the FOff field is the whole path }
  PendingInitCount: Integer;
  { The span pool PendingInitPStart/PCount index into. Append-only within a
    compile and reset with PendingInitCount; a nested field's prefix is COPIED in
    front of it for each leaf, so an init's spans are always contiguous. }
  PIPathOff : array of Integer;
  PIPathLen : array of Integer;
  PIPathCount: Integer;

  { Routine-LOCAL typed-const initializers (`const T: array[..] of X = (..)`
    inside a routine). Same shape as PendingInit but compiled into the routine's
    own prologue (after managed-local zero-init, before the body) so each call
    re-initializes its stack-resident table. Reset at routine entry. }
  LocalInitSym  : array[0..MAX_LOCAL_INITS-1] of Integer;
  LocalInitElem : array[0..MAX_LOCAL_INITS-1] of Integer;
  LocalInitVal  : array[0..MAX_LOCAL_INITS-1] of Int64;
  LocalInitKind : array[0..MAX_LOCAL_INITS-1] of Integer;  { 0=int, 1=string literal; mirrors PendingInitKind }
  LocalInitTk   : array[0..MAX_LOCAL_INITS-1] of Integer;
  LocalInitFOff : array[0..MAX_LOCAL_INITS-1] of Integer;  { record-field span (SOff=-1 if not a field) }
  LocalInitFLen : array[0..MAX_LOCAL_INITS-1] of Integer;  { field-name length, or (Kind=1) string literal length }
  { The nested-field path, mirroring PendingInitPStart/PCount and sharing the
    same PIPath* pool. A ROUTINE-LOCAL `var R: TMid = (q: (x:1; y:2); ...)` is
    the same declaration as the global one and has to reach the same emitter
    shape; without these it was refused by name while the identical global
    compiled — the second spelling this whole routine exists to keep in step. }
  LocalInitPStart: array[0..MAX_LOCAL_INITS-1] of Integer;
  LocalInitPCount: array[0..MAX_LOCAL_INITS-1] of Integer;
  { …and the string literal's LENGTH, which used to have to borrow FLen. That
    borrow is why a local record constant refused a string field outright: FLen
    was already the field NAME span the AN_FIELD target reads, so a string value
    could only have it by corrupting the target. Mirrors PendingInitValAux. }
  LocalInitValAux: array[0..MAX_LOCAL_INITS-1] of Integer;
  LocalInitCount: Integer;

  BFixupTargetLines : array[0..255] of Int64;
  BFixupCodePoss    : array[0..255] of Integer;
  BFixupIsGOSUBs    : array[0..255] of Boolean;
  BFixupCount       : Integer;

  { AST node pool — struct-of-arrays, DYNAMIC (grown by EnsureASTCapacity via the
    AllocNode chokepoint). Two regions share the arrays: the retained inline bodies
    live in the fixed low reserve [0..INLINE_AST_RESERVE) (allocated by
    AllocInlineNode, never cleared), and per-proc nodes live in [INLINE_AST_RESERVE..)
    growing on demand (AllocNode; ASTNodeCount resets to INLINE_AST_RESERVE per body).
    Was array[0..MAX_AST-1] with the inline reserve at the TOP — a fixed cap that a
    large single function overflowed (bug-pascal-ir-node-hard-limit-max-ir sibling;
    feature-dynamic-compiler-tables). The AST is a tree walked by node references, not
    a linear [0..ASTNodeCount) scan, so putting the inline reserve low is transparent. }
  ASTKind    : array of Integer;
  ASTIVal    : array of Int64;
  ASTSOffset : array of Integer;
  ASTProcCast : array of Integer;  { the procedural type (alias + 1) an lvalue was cast to; 0 = none }
  ASTSLen    : array of Integer;
  { C integer LITERAL's long rank (0/1/2), from the l/L suffix the lexer already
    counted into CAttrFlags. Same reason as SymCLongRank: `17L` on ILP32 and
    `17LL` on LP64 both lose their identity in TTypeKind. C-mode only. }
  ASTCLongRank : array of Integer;
  ASTLeft    : array of Integer;
  ASTRight   : array of Integer;
  ASTTk      : array of Integer;  { TTypeKind of expression }
  ASTLiftedVar : array of Integer; { symbol index of compiler-lifted variable, or -1 }
  { True on an AN_CALL the parser built from a BARE, PARENLESS name whose
    arguments are all compiler-filled defaults — `F` where `F(k: Integer = 3)`.
    Delphi mode's @-optional retry needs to tell that call apart from a written
    `F(2)`: the first may legitimately become @F when the sink is procedural,
    the second may not. Nothing else reads it.
    bug-p-bare-all-defaulted-routine-refused-in-argument-position }
  ASTCallParenless : array of Boolean;
  ASTSemId : array of Integer; { the semantic identity of the VALUE this node produces, else SEM_NONE. Was ASTEnumId: an enum member const folds to an AN_INT_LIT (its ordinal), which drops the symbol — and with it the only evidence of WHICH enum it came from — so cross-enum assignment stayed diagnosable only because of this slot. Widened to carry a sized boolean's identity through a cast and through the derived shapes (Succ/Pred, an explicit `T(i)`) it already covered for enums. Ask NodeSemIdOf, not this array: it is one of five places a node's identity can live and the only one that knows which of them applies to which node shape. }
  ASTLine    : array of Integer; { source line of this node (CurTok.Line at alloc), 0 if unknown — DWARF -g }
  ASTFile    : array of Integer; { .debug_line file index for that line (1 = main file); see DbgFileOfTok }
  ASTTok     : array of Integer; { TOKEN INDEX at alloc -- the only thing on a node that can name its SOURCE FILE for a `uses`d unit. NOT a duplicate of ASTFile: that is a DWARF file id, and paslexer.inc's LexMarkDbgLines guard DELIBERATELY gives a used Pascal unit none (the RTL would swamp the line table), so ASTFile is 0 for exactly the nodes corpus work is made of. PasSrcOfTok answers from PasSrcRange*, which IS populated for used units -- that is how the 3119 Error( sites already print `in:` correctly. bug-p-a-semantic-diagnostic-in-a-used-unit-names-no-file-at-all }
  ASTLogical : array of Boolean; { an AN_BINOP built for C's `&&` / `||`, which the AST spells as `&` / `|` (tkAnd/tkOr): only it may skip a right operand with side effects once the left decides (CFoldConstLocals). Reset in AllocNode. }
  ASTUnaligned : array of Boolean; { an AN_DEREF written as `Unaligned(p^)`: IRLowerAddress marks its address ragged so a strict-alignment backend (xtensa, arm32) takes the byte path. Reset in AllocNode, copied by CloneAST. bug-a-unaligned-dereference-bus-errors-on-xtensa }
  ASTQChk    : array of Boolean; { arithmetic BINOP built inside a {$Q+} region: overflow-checked (+,-,*). Reset in AllocNode, copied by the AST deep-copy — feature-pascal-overflow-checks-q-plus }
  ASTNilChk  : array of Byte;    { {$NILCHECKS} tri-state the node was born under (set centrally in AllocNode from StmtNChecks; copied by CloneAST) — read by IRWrapNilChk, which resolves it against the site class's default. feature-a-emitted-nil-checks }
  ASTRChk    : array of Boolean; { AN_ASSIGN built inside a {$R+} region: the value is range-checked against the DEST's ordinal bounds before the store (set centrally in AllocNode from TokRChecks; copied by CloneAST) — feature-pascal-range-checks-r-plus }
  { Was this node parsed from code the NilPy USER wrote (the .npy program or an
    imported .py module), as opposed to a Pascal RTL unit dragged into the same
    compilation by an `import`? The Python-semantics operator intercepts in
    ir.inc used PyProgramMode, which is true for the WHOLE program — so
    lib/rtl/math.pas's own `z / z` NaN idiom became a pytruediv_f call and
    raised ZeroDivisionError, and every `div`/`mod` in an imported RTL unit
    silently acquired Python's floor rule. NilPyUserCode is the parse-time
    predicate; this is how it survives to lowering.
    bug-n-math-pow-domain-error-raises-the-wrong-exception }
  ASTPyUser  : array of Boolean;
  ASTIChk    : array of Boolean; { AN_CALL built inside a {$I+} region: a Text-I/O callee gets a PXXIoCheck sequenced after it at IR lowering }
  { The ELEMENT TypeKind of a managed-string-typed EXPRESSION -- Ord(tyWideChar)
    for a UTF-16 string, 0 (tyUnknown) for everything else, which reads as the
    1-byte default. feature-unicodestring-model.

    A SYMBOL needs none of this: AllocVar already records a managed string's
    element in Syms[].ElemType (symtab.inc, deliberately tyChar for
    tyAnsiString). This array exists because an EXPRESSION has nowhere else to
    put it -- no other AST array carries an element type, and the wall this
    ticket removes, `WideChar(u1) + WideChar(u2)`, is an expression with no
    declaration to hang a width on.

    Note what the default buys, and it is the whole reason this is not the
    636-site problem wearing a different hat: 0 means NARROW, which is correct
    for every string expression that exists today and for every frontend that
    cannot produce a wide string at all. Sites do not need to be found and
    updated; only the handful of ways a wide string can be PRODUCED need to set
    it. A missed producer yields a narrow string, which is wrong -- but wide
    strings are unreachable until the alias in pasparser_lval breaks, so the
    producers are enumerable and testable at that point rather than silently
    live before it. }
  ASTStrElemTk : array of Integer;

  { How many subscripts an AN_INDEX over a FIXED N-D array consumed, when that
    is FEWER than the array has dimensions -- i.e. the node names a whole
    SUB-ARRAY (a row of a 2-D array, a plane of a 3-D one) rather than an
    element. 0 on every other node, including a FULLY subscripted N-D index.

    Stamped rather than derived because the two are structurally identical
    afterwards: both spellings collapse to one AN_INDEX whose Right is a
    flattened element offset and whose Tk is the ELEMENT's kind, so `pa[0]` and
    `pa[0,1]` differ only in the arithmetic inside Right. Sniffing that
    arithmetic (the partial form's top node is a tkStar, the full form's a
    tkPlus) is exactly the kind of name-shaped test that constant folding would
    quietly invert.

    ONE integer, not a copy of the row's shape: the base node is still at
    ASTLeft, so NodeArrNDInfo re-derives dims/lo/span on demand and the row is
    dims k..n-1. A copied shape would be a second set of columns to keep in
    step with the array symbol's (the argument ArrTypeAliasOf makes for storing
    a row index instead of six pointee fields).

    Read by NDRowSourceInfo, which is what lets a row reach a COPYING parameter
    mode. Without it the argument for `SumC(pa[0])` was lowered as a scalar --
    IR_INDEX to the row's address, then an IR_LOAD_MEM of the first 8 bytes --
    so the callee received element [0][0]'s VALUE where a pointer belonged and
    read it as an address: NULL for a zeroed array, on all five targets.
    `var`/`out` were unaffected because they never form a copy and so take
    IRLowerAddress, which was right all along.
    bug-a-2d-array-row-as-a-const-array-param-still-segfaults }
  { For an AN_ARRAY_CTOR: the dyn depth of the NAMED array type it was
    constructed through (`TDynArr.Create(1, 2, 3)`), 0 for an anonymous element
    list (`[1, 2, 3]`). Its own column rather than a second meaning packed into
    ASTSOffset/ASTSLen, which already carry a discriminated union keyed on
    ASTSOffset's sign: extending that union would make the key answer a
    question it was not chosen for, and this file records that failure often
    enough. Read at the CALL DOOR only, where `Test(TDynArr.Create(1,2,3))`
    must prefer the `TDynArr` overload and `Test([1,2,3])` the `array of T`
    one -- both are an AN_ARRAY_CTOR by the time the matcher sees them and the
    depth is the only thing that ever separated them.
    bug-p-an-open-array-and-a-named-dynamic-array-parameter-are-one-signature }
  ASTCtorDynDepth : array of Integer;
  ASTNDRowSubs : array of Integer;
  ASTNodeCount : Integer;
  ASTCapacity : Integer;   { current allocated length of the per-node AST arrays (grown by EnsureASTCapacity) }

  { The per-IR-node parallel arrays are DYNAMIC: one function body's IR at a time
    (IRReset zeroes IRCount per body), grown on demand by EnsureIRCapacity via the
    sole append chokepoint IRAppend. Capacity never shrinks, so it settles at the
    largest single function seen — not the whole program. Replaces a fixed
    MAX_IR-sized static array that both wasted ~11 MB always-resident and hard-
    capped one function's node count (bug-pascal-ir-node-hard-limit-max-ir). }
  IRKind  : array of Integer;
  IRA     : array of Integer;
  IRB     : array of Integer;
  IRC     : array of Integer;
  IRIVal  : array of Int64;
  IRTk    : array of Integer;
  { Hidden caller-destination for a call that returns an aggregate / frozen string
    by a caller-owned buffer. For IR_CALL the dest IR_LEA is in IRC; IR_VIRTUAL_CALL
    and IR_CALL_IND have no free operand, so their dest node lives here (-1 = none).
    bug-frozen-string-result-global-not-reentrant. }
  IRCallDest : array of Integer;
  { x86-64 IR_CALL_IND in a C program: a frame slot that keeps the caller's rsp
    across the call, else -1. The call sequence parks it below the argument
    area too, but a callee that returns twice (setjmp through a pointer)
    comes back after later calls have reused that stack.
    bug-c-a-setjmp-called-through-a-pointer-cannot-be-returned-to-on-x86-64 }
  IRCallRspSlot : array of Integer;
  CLexVolatilePending : Boolean;  { the C lexer dropped a `volatile`; the next token gets CAttrFlags $8000 }
  CBodyMentionsVolatile : Boolean;  { the C body being compiled says `volatile` (cparser ParseCSubroutine); the C reload pass skips it }
  { The RECORD IDENTITY of a by-value struct argument, carried on the VALUE node
    IRLowerCallArg returns (an IR_LEA over the private temp). REC_NONE = not a
    record argument.

    It exists for exactly one question the backends cannot otherwise answer: a
    struct in a call's VARIADIC TAIL. A fixed parameter recovers its record id
    from the callee declaration (ProcParamRecId), and a variadic slot has no
    declaration to recover it from -- while the temp's address is tagged
    tyPointer, so by the time an argument-placement loop reads
    IRTk[IRA[argNode]] the aggregate is gone and one pointer-sized slot is all
    it can emit. gcc puts the aggregate's own bytes there.
    bug-a-c-a-struct-through-the-variadic-tail-is-passed-as-a-pointer }
  IRArgRecId : array of Integer;
  { Class-instantiation IR_CALL (procIdx = -tkGetMem): the ctor proc the FRONTEND
    picked by argument types. Every backend used to re-resolve the ctor itself with
    a first-name-match FindUMeth(ci,'create'), which cannot see overloads, so an
    overloaded ctor set always called whichever Create was declared first. -1 =
    none selected, keep the old first-name-match. }
  IRCtorProc : array of Integer;
  IRSetLenBaseRec : array of Integer; { IR_SETLEN_DYN on a non-symbol (field) target: base element record id when IRIVal<0; -1/REC_NONE otherwise }
  IRSetLenBaseCap : array of Integer; { ...and the base element's frozen `string[N]` CAPACITY, 0 when it is not a frozen string or is unknown. A frozen string's STRIDE is not a function of its kind, and for a symbol root SymStrCap carries it -- a FIELD root had no carrier at all, so the allocation strode a pointer width while the store strode the real slot. bug-a-a-frozen-dynamic-array-field-records-a-junk-element-capacity }
  { Pending open-array copy-out (writeback) for a static array passed to a
    `var`/`out` open-array parameter. The call site copies the static array into
    a header'd dyn temp (so Length/High and indexing work over the param), then
    after the call copies the temp's data back to the static array. A small fixed
    stack, kept nested-call-safe by saving/restoring the count around each call's
    arg lowering. See IRLowerCallArg + the AN_CALL flush. }
  PendOAWBCount : Integer;
  PendOAWBTemp  : array[0..63] of Integer;  { hidden dyn-array temp sym }
  PendOAWBDest  : array[0..63] of Integer;  { static-array argument AST node, re-lowered via IRLowerAddress for the copy-out destination (simple var or record/class field) }
  PendOAWBSize  : array[0..63] of Integer;  { byte count to copy back }
  { Marks an IR node as a statement root (its result is discarded). The top-
    level emitter only emits roots; calls whose value is consumed are emitted
    via their parent. Needed for IR_VIRTUAL_CALL, whose IRIVal holds the VMT
    slot and so cannot double as the IR_CALL=1 statement flag. }
  IRStmtRoot : array of Boolean;
  { -O3 store→reload elimination (feature-opt-accumulator-value-tracker): set on
    an IR_LOAD_SYM node whose value is PROVEN to be in rax already, because the
    immediately preceding top-level statement stored that very symbol and
    NOTHING AT ALL was emitted in between. Stronger than "nothing wrote rax" on
    purpose: it is checkable by reading one basic block instead of by trusting
    every emitter site, and rax is written from hundreds of scattered raw EmitB
    sites. Computed per body by IRMarkRedundantReloads (after IROptimize and the
    residency passes, so it sees the final IR); read only by IREmitNode's
    IR_LOAD_SYM arm, which re-extends rax to the symbol's width instead of
    loading. Always False below -O3 and on every non-x86-64 backend. }
  IRLoadRedundant : array of Boolean;
  { The mark above is a PREDICTION of emitter behaviour; this is the check that
    the prediction held. IREmitMachineCode sets it to CodeLen at the top of every
    IR node's iteration, so inside a statement it holds "CodeLen when this
    statement began emitting". The redundant-load arm elides only when CodeLen is
    still equal to it — i.e. when the load really is the first thing this
    statement emits, which is exactly the premise the mark asserts.

    It exists because IRFirstEvaluated is a hand-maintained MIRROR of
    IREmitNode's operand-order guard chain, and a mirror drifts: the -O3 W1
    slice 9 arm (both subtrees pure -> park the RIGHT value and evaluate it
    FIRST) was added to the emitter and not to the mirror, so `h := h * 31 xor
    qword(c)` marked the load of h redundant, the emitter evaluated qword(c)
    into rax first, and the load vanished into a value that was never loaded.
    Four oracles said 635218 and -O3 alone said 222, silently
    (bug-a-o3-drops-the-first-of-two-chained-qword-multiply-xor-statements).
    With this check a mirror that drifts costs a MISSED optimisation instead of
    wrong code, which is what the mirror's own comment already claimed. }
  ReloadRaxCodeLen : Integer;
  IRLine  : array of Integer; { source line of this IR instr (from CurLowerLine), 0 if unknown — DWARF -g }
  IRFile  : array of Integer; { .debug_line file index of that line (from CurLowerFile) }
  IRCount : Integer;
  IRCapacity : Integer;   { current allocated length of the per-node IR arrays (grown by EnsureIRCapacity) }

  { DWARF -g (Tier 1): address→line rows collected at emit, and a single byte
    buffer that all .debug_* section bytes are built into. e_shoff stays 0 unless
    DebugInfo. See feature-dwarf-debug-info.md. }
  DwarfRowAddr : array[0..MAX_DWARF_ROWS-1] of Integer; { raw Code[] offset of the statement }
  DwarfRowLine : array[0..MAX_DWARF_ROWS-1] of Integer; { source line at that offset }
  DwarfRowPrologueEnd : array[0..MAX_DWARF_ROWS-1] of Boolean; { first row of a proc body → DW_LNS_set_prologue_end (gdb skips the prologue to here) }
  DwarfRowFile : array[0..MAX_DWARF_ROWS-1] of Integer; { .debug_line file index (1 = the main file) }
  DwarfRowCount : Integer;
  DwarfLastLine : Integer;   { dedup tracker, reset per proc }
  DwarfProcFirstRow : Boolean;  { next recorded row is this body's first → mark prologue_end }
  DbgBuf : array of Byte;   { grown by GrowDbg (elfwriter.inc), exactly as Code is by GrowCode }
  DbgCapacity : Integer;    { allocated bytes of DbgBuf[] }
  DbgLen : Integer;
  { Section metadata filled by BuildDwarfSections — offsets/sizes are WITHIN
    DbgBuf; name fields are byte offsets into the .shstrtab span. }
  DbgLineSecOff, DbgLineSecSize : Integer;
  DbgInfoSecOff, DbgInfoSecSize : Integer;
  DbgAbbrevSecOff, DbgAbbrevSecSize : Integer;
  DbgFrameSecOff, DbgFrameSecSize : Integer;
  DbgShStrSecOff, DbgShStrSecSize : Integer;
  DbgNmLine, DbgNmInfo, DbgNmAbbrev, DbgNmFrame, DbgNmShStr : Integer;
  DbgNmText, DbgNmData, DbgNmBss : Integer;
  DbgShFlags, DbgShAddr, DbgShAlign : Int64;  { per-section header fields for writeShdr64 (avoids the >6-param call landmine) }
  DbgSrcName : AnsiString;   { source filename recorded in the line table + CU DIE }
  DbgMainTokEnd : Integer;   { token index just past the main source file; nodes from appended units (TokPos beyond this) get ASTLine 0 UNLESS the range was marked with DbgMarkTokFile }
  { Multi-file line table. An appended source (an imported `.py` module today)
    registers its token range here and gets its own .debug_line file entry, so
    a breakpoint inside it resolves and its frames show real lines. Ranges that
    are NOT registered — the Pascal RTL, pylib, every appended unit we do not
    want in the table — keep the old line-0 treatment, which is what stops the
    whole runtime landing in the line table. Index 1 is the main file (DWARF
    numbers file entries from 1). }
  DbgFileCount    : Integer;
  DbgFileName     : array[0..MAX_DBG_FILES-1] of AnsiString;
  { Token RANGES, separate from the file table. A NilPy import is one contiguous
    range per module, but a C header's tokens INTERLEAVE with the main file's —
    every #include boundary starts a new range — so ranges must be far more
    numerous than files. Sorted ascending by StartTok; the file of a token is
    the file of the last range that starts at or before it. }
  DbgRangeCount   : Integer;
  DbgRangeStart   : array[0..MAX_DBG_RANGES-1] of Integer;
  DbgRangeFile    : array[0..MAX_DBG_RANGES-1] of Integer;
  UnitDeclIdx : array of Integer;      { a unit's CurrentUnitIdx and the name its header gives it }
  UnitDeclName : array of AnsiString;
  DbgProgName : AnsiString;  { program name → main-body DW_TAG_subprogram }
  DbgMainBodyStart, DbgMainBodyEnd : Integer;  { Code[] range of the program body }
  DbgGlobalScopeBase : Integer;  { Syms[] index after runtime units, before main decls — globals above this are the program's own }
  DbgBssBase : Int64;            { runtime base address of BSS, for global-var DW_OP_addr locations }
  { Per-target DWARF parameters (set by DbgSetArchParams). x86-64 + aarch64 use
    8-byte addresses; i386 + arm32 use 4. esp targets get no -g. }
  DbgPtrSize : Integer;          { address byte width: 8 (x86-64/aarch64) or 4 (i386/arm32) }
  DbgRegFrame : Integer;         { DWARF reg of the frame base (rbp=6, ebp=5, x29=29, r11=11) }
  DbgRegRA : Integer;            { DWARF return-address column (rip=16, i386=8, x30=30, lr=14) }
  DbgRegSP : Integer;            { DWARF reg of the stack pointer (rsp=7, esp=4, sp=31, sp=13) }
  DbgRegLR : Integer;            { DWARF reg of the link register saved in the prologue (aarch64/arm32) }
  DbgFrameSavesLR : Boolean;     { prologue stores the return reg in the frame (aarch64/arm32) vs `call` pushed it (x86) }
  DbgPrologAdv1, DbgPrologAdv2 : Integer;  { byte lengths of the two prologue steps for FDE advance_loc }

  { DWARF Tier 3 side tables. Symbol slots recycle across procs (SymCount is
    restored at each proc's end), so per-proc params/locals must be snapshotted
    during compilation — they are gone by writeELF time. DbgVarProc = owning
    Procs[] index, or -1 for a program-body global. }
  DbgVarProc    : array[0..MAX_DBG_VARS-1] of Integer;
  DbgVarName    : array[0..MAX_DBG_VARS-1] of AnsiString;
  DbgVarTk      : array[0..MAX_DBG_VARS-1] of Integer;
  DbgVarRec     : array[0..MAX_DBG_VARS-1] of Integer;
  DbgVarOff     : array[0..MAX_DBG_VARS-1] of Integer;   { rbp-relative (local/param) or BSS offset (global) }
  DbgVarIsParam : array[0..MAX_DBG_VARS-1] of Boolean;
  DbgVarIsGlobal: array[0..MAX_DBG_VARS-1] of Boolean;
  DbgVarIsRef   : array[0..MAX_DBG_VARS-1] of Boolean;   { by-ref param: location needs a trailing deref }
  DbgVarIsArray : array[0..MAX_DBG_VARS-1] of Boolean;
  DbgVarArrLen  : array[0..MAX_DBG_VARS-1] of Integer;   { >=0 fixed array; <0 dynamic }
  DbgVarElemTk  : array[0..MAX_DBG_VARS-1] of Integer;
  DbgVarElemRec : array[0..MAX_DBG_VARS-1] of Integer;
  DbgVarCount   : Integer;
  { Type-DIE dedup map (cat, recId, aux) -> .debug_info offset. }
  DbgTypeCat    : array[0..MAX_DBG_TYPES-1] of Integer;
  DbgTypeRecId  : array[0..MAX_DBG_TYPES-1] of Integer;
  DbgTypeAux    : array[0..MAX_DBG_TYPES-1] of Integer;
  DbgTypeOff    : array[0..MAX_DBG_TYPES-1] of Integer;
  DbgTypeCount  : Integer;
  IRLabelCount : Integer;
  IRLoopStackBreak    : array[0..63] of Integer;
  IRLoopStackContinue : array[0..63] of Integer;
  IRLoopStackExceptionDepth : array[0..63] of Integer;
  IRLoopStackDepth    : Integer;

  { User-defined class/field/method tables - integer-only for fixedpoint safety }
  UClsNOff   : array[0..MAX_UCLASS-1] of Integer;
  UClsNLen   : array[0..MAX_UCLASS-1] of Integer;
  UClsSize_  : array[0..MAX_UCLASS-1] of Integer;
  UClsAlign  : array[0..MAX_UCLASS-1] of Integer;
  UClsPlacedAlign : array[0..MAX_UCLASS-1] of Integer;   { a Pascal record as a FIELD of another: what its own fields' places ask for, above UClsAlign in a packed one }
  RecPlacedAlign  : Integer;   { the same, of the record being laid out }
  UClsFBase  : array[0..MAX_UCLASS-1] of Integer;
  UClsFCount : array[0..MAX_UCLASS-1] of Integer;
  UClsMBase  : array[0..MAX_UCLASS-1] of Integer;
  UClsMCount : array[0..MAX_UCLASS-1] of Integer;
  UClsParent : array[0..MAX_UCLASS-1] of Integer;
  { BASES THAT ARE NOT THE PARENT. NilPy multiple inheritance keeps one real
    parent and FLATTENS every other base into the class (its body is replayed
    against it), so UClsParent cannot answer "is a D a C?" for a flattened C.
    One row per (class, flattened base), never a layout fact: IsClassDescOrSelf
    and the RTTI blob's +112/+120 words read it, so is/as/except agree with
    CPython's isinstance. Pascal never writes a row. }
  IRMatchLayout: Boolean;   { IRLowerClassMatch's input, from AST_IS_LAYOUT }
  UClsFlatN : Integer;
  UClsFlatOwner : array[0..MAX_UCLS_FLAT-1] of Integer;
  UClsFlatBase  : array[0..MAX_UCLS_FLAT-1] of Integer;
  UClsBaseIx : array[0..MAX_UCLASS-1] of Word;   { see RTTI_FLAT_BASEIX_SHL }
  UClsUnitIdx : array[0..MAX_UCLASS-1] of Integer; { Strs[] idx of the unit that DECLARES this class/record (CurrentUnitIdx at parse), -1 = main program. The access-control unit scope for private/protected under StrictVisibility. }
  UClsDeclImpl : array[0..MAX_UCLASS-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  UClsVirtCount : array[0..MAX_UCLASS-1] of Integer;
  { the class's own `FreeInstance; override` (a UMeth index), or -1. Not a
    VMT slot: an overriding class and its descendants carry an EXTENDED
    CLASS DATA block below the VMT's backlinks (ext slot i at VMT-24-8*i;
    ext slot 0 = the block's slot count, ext slot 1 = the effective
    FreeInstance), flagged by RTTI flatCount bit 25 (RTTI_FLAT_HAS_EXT).
    Owner's design, 2026-12-10; decide-a-tobject-freeinstance-needs-a-root-slot }
  UClsFreeInstMth : array[0..MAX_UCLASS-1] of Integer;
  { the class's own override of TObject.AfterConstruction / BeforeDestruction (a
    UMeth index), or -1: no VMT slots either, see EXT_SLOT_AFTERCONSTR. After is
    called where the object is constructed (IRAfterConstruct) }
  UClsAfterMth  : array[0..MAX_UCLASS-1] of Integer;
  UClsBeforeMth : array[0..MAX_UCLASS-1] of Integer;
  UClsDefHMth   : array[0..MAX_UCLASS-1] of Integer;   { ...of DefaultHandler and Dispatch: }
  UClsDispMth   : array[0..MAX_UCLASS-1] of Integer;   { virtual from this class on }
  { `property G: I read FG implements I`, one row each: the class, the
    interface, the names of its two getters. DelegToks = the getters' bodies,
    waiting for the end of the type section.
    feature-p-a-property-may-implement-an-interface }
  DelegCount    : Integer;
  DelegCls, DelegIntf: array of Integer;
  DelegFn, DelegPr: array of AnsiString;
  DelegToks     : array of TRawToken;
  DelegTokCount : Integer;
  IMTDeleg      : array[0..MAX_IMT-1] of Integer;   { by IMT row: its DelegCls row + 1, 0 = the class implements it }
  { mode Delphi: the headers of declared routines, for a body that leaves its
    out (`function T.F; begin ... end;`). See NoteDeclHeader }
  DeclHdrCount  : Integer;
  DeclHdrName   : array of AnsiString;
  DeclHdrUnit, DeclHdrStart, DeclHdrLen: array of Integer;
  DeclHdrToks   : array of TRawToken;
  DeclHdrTokCount: Integer;
  { `bitpacked record`: the record body being parsed is one; the unused high
    bits of the last byte taken so far. BitPackNext: set by whoever consumed
    the word, read by ParseRecordFields. feature-p-bitpacked-records }
  BitPackNext, BitPackOn: Boolean;
  BitPackSpare  : Integer;
  BitUnitWanted : Boolean;    { IRLowerAddress: the caller wants a bit field's storage unit, not an address of the field }
  MsgMethCount  : Integer;    { methods declared `message N`, by class }
  MsgMethCls, MsgMethIdx: array of Integer;
  MsgMethId     : array of Int64;     { `message 'text'`: -(1 + the text's index in MsgTxt) }
  MsgTxt        : array of AnsiString;
  MsgTxtCount   : Integer;
  AfterConstrMet : Boolean;   { some class overrides AfterConstruction }
  MetaNewPlain   : Boolean;   { a construction through a class reference was lowered before one did }
  UClsVMTOffset : array[0..MAX_UCLASS-1] of Integer;
  UClsPBase  : array[0..MAX_UCLASS-1] of Integer;
  UClsPCount : array[0..MAX_UCLASS-1] of Integer;
  UClsIsRecord : array[0..MAX_UCLASS-1] of Boolean;
  UClsAccPaths  : array[0..MAX_UCLASS-1] of Integer;   { the hidden record of property accessor paths; 0 = none (ParseAccessorPath) }
  UClsIsRowWrap : array[0..MAX_UCLASS-1] of Boolean;   { a hidden record around ONE fixed array, the element of a dynamic array: RowWrapRec }
  { Was a BRACED BODY ever seen for this record? NOT the same question as
    `UClsFCount > 0', and the difference is the whole reason this exists: the C
    frontend deliberately drops the layout of a body it cannot lay out
    (SkipBraceBlock -- an unparsed alignment attribute is one route), so a
    struct the programmer fully DEFINED can reach the field tables with zero
    fields, exactly like a tag that was never defined at all. Anything that
    refuses on "this record has no such field" must consult this first, or it
    refuses valid C. }
  UClsBodySeen : array[0..MAX_UCLASS-1] of Boolean;
  { The token index of the opening brace of the body ParseCStructInto laid
    out, 0 = none. A second body for the same record is compared with it:
    the same text is the driver re-reading the stream (or a C23-compatible
    redefinition); different text is a redefinition gcc refuses.
    bug-c-a-struct-redefinition-in-one-scope-is-silently-ignored }
  UClsBodyTok : array[0..MAX_UCLASS-1] of Integer;
  { A prototype parameter of a struct type whose body had NOT been seen yet
    (`typedef struct S S; size_t f(S s);` and the body later, as zstd's
    zstd.h / zstdmt_compress.h / zstd_compress_internal.h do). Its by-value
    decision could not be made then: ABICRecordParamByValue refuses an
    unsized record, so the signature said by-REFERENCE and every call passed a
    pointer to a callee that reads the bytes. Each such (proc, param) is noted
    here, and ParseCStructInto settles the notes for its record when the body
    is laid out. bug-c-a-struct-parameter-declared-before-its-body-is-passed-as-a-pointer }
  CPendRecParamProc, CPendRecParamIdx, CPendRecParamRec: array of Integer;
  CPendRecParamCount: Integer;
  { ...and the body the frontend DECLINED to lay out, which is a third state
    and not a shade of the other two. `struct S { int a; int b; }
    __attribute__((aligned));' takes this arm: the tag is kept, the layout is
    dropped, and the record then looks exactly like an undefined tag AND
    exactly like an empty one. Measured 2026-09-24 -- sizeof answers 0 against
    gcc's 16 and every member reads at offset 0, so `v.a=7; v.b=9' prints 9 9
    where gcc prints 7 9. A member access here cannot be made to work; it can
    only be refused with an honest message, which is what this flag is for. }
  UClsLayoutDropped : array[0..MAX_UCLASS-1] of Boolean;
  UClsSealed : array[0..MAX_UCLASS-1] of Boolean;   { `class sealed`: no descendants, and no abstract methods (there could never be an override to supply them) }
  UClsAbstractCls : array[0..MAX_UCLASS-1] of Boolean; { `class abstract`: cannot be instantiated. Distinct from a method's `abstract`. }
  UClsForward : array[0..MAX_UCLASS-1] of Boolean; { forward stub `TFoo = class;` — the full decl reuses this entry (else its base/fields land on a shadowed duplicate; FindUClass returns the first match) }
  UClsEnclosingCi : array[0..MAX_UCLASS-1] of Integer;
  { The routine that declared it (CurProc at AddUClass; -1 = unit/global). The
    FIFTH table to need this key and the last one a routine-local `type` section
    can reach: `type TRec = record ... end` inside a routine is a UCls row, not
    an alias row, so the alias table's scope key does not cover it and the two
    look identical in the source. See AliasOwnerProc, StrConstOwner,
    SetConstOwner, and ScopeReachesProc for the one rule all five share. }
  UClsOwnerProc : array[0..MAX_UCLASS-1] of Integer;
  { The type this one was declared INSIDE, or -1 at unit level. Written where
    the two class/record body parsers already save the previous
    ParsingClassBodyCi, so it is the same chain those `savedPCB` locals form on
    the parser's call stack -- just written down, because a lookup needs it
    after the frame that held it is gone.

    It exists so alias visibility can follow LEXICAL NESTING instead of a list
    of ranges. AliasVisibleHere had grown to four arms, each one a range
    somebody discovered the hard way, and a nested record's FIELD list was a
    fifth: parsing a nested type's body sets ParsingClassBodyCi to that nested
    type, so for exactly the span of its fields the ENCLOSING class stopped
    being visible and `TVMT = record f: TFacClass; end` inside a class could
    not see the `TFacClass` declared two lines above it.
    bug-p-a-nested-record-field-cannot-see-a-sibling-nested-type }
  UClsIsInterface : array[0..MAX_UCLASS-1] of Boolean; { interface type: methods are slot signatures (no bodies/fields); a var of it is ONE MACHINE WORD -- the instance pointer, FPC's ABI. Measured 2026-09-09: SizeOf(IIntf) = 8, same as fpc 3.2.2. It was a 16-byte fat pointer {IMT, instance} and this line said so for long enough that a ticket was designed against it -- see the note on IMTClass below. }
  { The `enumerator MoveNext` / `enumerator Current` MEMBER DIRECTIVES (FPC):
    a type may nominate any method to play MoveNext and any property to play
    Current, so `function StepForward: Boolean; enumerator MoveNext;` makes
    StepForward the one for-in calls. Two rows because they name DIFFERENT
    member tables -- a UMth index and a UProp index -- and -1 means "no
    directive, use the literal name", which is what every existing type has.
    Read ONLY through EnumeratorMoveNextMeth / the Current arm of
    GenMakeCurrentRead, so the name and the directive cannot disagree about
    which member the loop calls. tforin9 (an interface declaring its own
    enumerator protocol) is what these are for. }
  UClsEnumMoveNextM : array[0..MAX_UCLASS-1] of Integer;
  UClsEnumCurrentP  : array[0..MAX_UCLASS-1] of Integer;
  UClsHelperTk : array[0..MAX_UCLASS-1] of Integer;  { record/type HELPER: Ord(target TTypeKind), -1 = not a helper }
  UClsHelperArrAi : array[0..MAX_UCLASS-1] of Integer;  { record/type HELPER whose target is a named ARRAY type (`record helper for TArr`): that ArrType row index PLUS ONE, 0 = the target is not an array. THE THIRD CARRIER, and it exists because there is no tyArray in TTypeKind at all -- a helper's target was representable as a scalar kind (UClsHelperTk) or a record id (UClsHelperRec) and an array is NEITHER, so ParseTypeKind answered its unknown-name default (tyInteger) and every consumer then read Self as an Integer. STORED +1 for exactly the reason AliasSemId is: 0 is a VALID ArrType index, so an unwritten row would read as "the helper targets array type 0" -- and an unwritten row is precisely how the fact went missing the first time. With the bias, a row nobody wrote means NONE and the omission is inert. bug-p-self-in-a-record-helper-for-a-dynamic-array-types-as-integer }
  UClsHelperSem : array[0..MAX_UCLASS-1] of Integer; { helper whose target is an ENUM: that enum's SemId, else SEM_NONE. An enum's kind is an integer's, so by kind alone its helper served every Integer }
  { helper whose target is a set: the element enum (-1 = none), element kind and
    subrange. Every set is one kind.
    bug-p-a-helper-of-one-set-type-serves-every-set }
  UClsHelperSetEn : array[0..MAX_UCLASS-1] of Integer;
  UClsHelperSetTk : array[0..MAX_UCLASS-1] of Integer;
  UClsHelperSetLo : array[0..MAX_UCLASS-1] of Int64;
  UClsHelperSetHi : array[0..MAX_UCLASS-1] of Int64;
  UClsHelperRec : array[0..MAX_UCLASS-1] of Integer; { helper target's rec id (REC_NONE for scalars/strings) }
  { Class-name aliases (`TOptionList = TList;`) — FindUClass resolves the alias
    to the target class row, so every class-name consumer (var decls,
    X.Create, casts, is/as) sees the alias transparently. }
  UClsAliasNOff : array[0..MAX_TYPEALIAS-1] of Integer;
  UClsAliasNLen : array[0..MAX_TYPEALIAS-1] of Integer;
  UClsAliasCi   : array[0..MAX_TYPEALIAS-1] of Integer;
  { The declaring unit, so a re-declared alias name resolves by SCOPE instead of
    by registration order. Without it the first row registered captured the name
    for the whole program: builtinheap declares `IUnknown = IInterface`, so a
    user `IUnknown = TMine` was silently discarded and `var v: IUnknown` bound
    to builtinheap's IInterface with no diagnostic.
    bug-p-a-unit-redeclaring-a-builtin-interface-alias-types-it-as-a-record }
  UClsAliasUnitIdx : array[0..MAX_TYPEALIAS-1] of Integer;
  { …and the CLASS BODY it was declared in, -1 at unit level. The sibling table
    Alias* has carried AliasOwnerCi for a long time and this one carried nothing,
    so a class-body `TInner = TSomething;` was visible to the whole unit and beat
    another class's own nested type of the same name. That is how two
    specializations of one generic came to share a nested type: the second
    instantiation's in-class declaration collapses to an alias of the first's
    hoisted class, the alias is registered unit-globally, and `TOther.TInner`
    then resolves through it.
    bug-p-a-nested-specialization-is-named-by-its-alias-so-one-name-serves-every-outer-specialization }
  UClsAliasOwnerProc : array[0..MAX_TYPEALIAS-1] of Integer; { the declaring ROUTINE, -1 at unit level }
  UClsAliasOwnerCi : array[0..MAX_TYPEALIAS-1] of Integer;
  UClsAliasCount : Integer;
  UClsIsComInterface : array[0..MAX_UCLASS-1] of Boolean; { COM/ARC interface ({$interfaces com}): reference-counted via the IMT _Release slot (slot 2). Compiler inserts _AddRef/_Release at assign/param/result/scope-exit/unwind. Default ON (COM, as FPC); {$interfaces corba} declares a non-refcounted one. }
  { An interface's GUID literal (`['{...}']`), which the parser used to discard.
    Stored as the 16 raw bytes in TGuid memory order (D1:u32, D2:u16, D3:u16,
    D4:8 bytes), so a compile-time blob and a runtime `TGuid` compare byte for byte.
    Needed by TObject.GetInterface, which looks an interface up BY GUID at runtime —
    with nothing recorded there was nothing to look up. }
  UClsHasGuid : array[0..MAX_UCLASS-1] of Boolean;
  UClsGuidB   : array[0..MAX_UCLASS*16-1] of Byte;
  UClsMPlus : array[0..MAX_UCLASS-1] of Boolean;   { declared under $M+, or below such a class: unmarked members are published }
  UClsCaseSensFields : array[0..MAX_UCLASS-1] of Boolean; { field names match case-SENSITIVELY (C structs/unions; C distinguishes `b` and `B`). Default off = case-insensitive Pascal fields. }
  UClsCount  : Integer;
  PxxFUCCalls: Int64;   { -dPXX_UCLS_STATS only }
  PxxFUCIters: Int64;   { -dPXX_UCLS_STATS only }
  PxxFUCReal : Int64;   { -dPXX_UCLS_STATS only: TRUE loop steps, all scans }

  { Name index over UCls. FindUClass ran THREE full scans of this array per
    call, and the first never breaks early because it picks a BEST match rather
    than a first one. Measured 2026-09-21 on lekkerzeilen: 3.86 MILLION calls
    against UClsCount=411, at least 1,449,667,904 iterations, 27% of the build
    (devdocs/perf/lekkerzeilen-build-time.md).
    UClsCount is the IMPORT CLOSURE's class count, so this grows with what a
    program imports -- which is the import-penalty mechanism itself.
    The index yields CANDIDATES ONLY. Selection and ranking are unchanged and
    must stay that way: duplicate names are real (lekkerzeilen has `error` x3,
    `exception` x2, plus `sheet`, `event`, `action`), and pylib's and sysutils'
    `Exception` merging is a behaviour a first-wins lookup would silently break.
    Chains are kept in ASCENDING row order so the documented tie-break -- a tie
    keeps the FIRST row -- is preserved exactly. }
  UClsBHead  : array[0..1023] of Integer;
  UClsBTail  : array[0..1023] of Integer;
  UClsBNext  : array[0..MAX_UCLASS-1] of Integer;
  UClsIdxN   : Integer;    { rows already indexed; appends are picked up incrementally }
  UClsIdxDirty: Boolean;   { a row was RENAMED or the table reset: rebuild from scratch }

  { Per-(class, interface) Interface Method Table: a Data[] array of code
    addresses, one per interface method slot, filled (like the VMT) via
    MethodFixups to the class's implementing methods.

    IT IS NO LONGER PART OF AN INTERFACE VALUE, and this line said it was until
    2026-09-09: `a class->interface assignment captures IMTOff as the fat
    pointer's first word`. An interface value is ONE WORD, the instance pointer,
    and a call recovers its IMT from the instance's RTTI by interface id
    (PXXIntfIMTOf; RTTI_IFACE_SIZE above states the same thing and is the
    comment that stayed right). IMTOff is read by the RTTI emitter, and by
    FindIMT's compile-time check that a class implements the interface it is
    being assigned to. It was also read by IR_IMTADDR, retired 2026-09-09.

    THE STALE VERSION COST A TICKET. bug-p-a-variant-cannot-hold-an-interface
    was filed and ranked on `pxx spells it tyRecord (a 16-byte fat pointer)`,
    and prescribed widening the 8-byte variant payload to 16 -- work that is not
    needed, against a representation that had already moved. The measurement
    that retires any future version of this claim is one line:
    `writeln(SizeOf(IIntf))`.

    WHAT WAS MEASURED, EXACTLY, so the next reader knows the edge of it: the
    WIDTH, in every aggregate context -- SizeOf(IIntf) = 8, a record of two is
    16, an array of three is 24, and fpc 3.2.2 answers identically to all three.
    That the one word is the INSTANCE POINTER is read off IRIntfInstanceWord's
    body and RTTI_IFACE_SIZE above, not measured here.

    RECONCILED 2026-09-09: the ~35 comments across nine files that narrated a
    16-byte fat pointer have been corrected, each against the path it describes
    rather than against a neighbour's wording -- ir.inc's lowering arms, the
    AN_INTF_CALL header (which contradicted the line directly beneath it),
    RecIsReferenceShaped, the interface parameter's by-ref rule in
    pasparser_proc.inc (whose "no-op on 64-bit" parenthetical had become false
    while the code stayed right), and the PXXIntfAddRef/Release header, which
    named a parameter `fatptr` that its own body has read as the instance for
    longer than that. The few surviving mentions are deliberate: each says what
    the comment USED to claim, at the site that claimed it.
    refactor-p-the-fat-pointer-interface-representation-left-two-dead-node-kinds }
  IMTClass : array[0..MAX_IMT-1] of Integer;  { implementing class ci }
  IMTIntf  : array[0..MAX_IMT-1] of Integer;  { interface ci }
  IMTOff   : array[0..MAX_IMT-1] of Integer;  { Data[] offset of the IMT }
  IMTMthBase : array[0..MAX_IMT-1] of Integer;  { first of its slots' rows in IMTMth }
  IMTMth   : array of Integer;  { per IMT slot: the class method (UMeth row) behind it }
  IMTMthCount : Integer;
  IMTCount : Integer;

  { METHOD RESOLUTION CLAUSES: `function IFoo.SomeMethod = MyImpl;` in a class
    body, which says that interface IFoo's SomeMethod slot is served by the
    class's MyImpl rather than by the same-named method the IMT build would
    find. It exists because a class implementing two interfaces that both
    declare `Execute` needs two different bodies, and there is no other way to
    spell that.

    Names rather than resolved method indices, and TokChars slices rather than
    strings, for the reason the UMth* columns are: the clause is parsed inside
    the class body, where the implementing method may not have been declared
    yet -- it legally appears after the clause -- so nothing can be bound here.
    The IMT build resolves them, which is the point at which every member is in.
    feature-p-interface-method-resolution-clauses }
  MethResolCls    : array[0..MAX_METHRESOL-1] of Integer;  { implementing class ci }
  MethResolIntf   : array[0..MAX_METHRESOL-1] of Integer;  { interface ci }
  MethResolMNOff  : array[0..MAX_METHRESOL-1] of Integer;  { interface METHOD name }
  MethResolMNLen  : array[0..MAX_METHRESOL-1] of Integer;
  MethResolINOff  : array[0..MAX_METHRESOL-1] of Integer;  { IMPLEMENTING method name }
  MethResolINLen  : array[0..MAX_METHRESOL-1] of Integer;
  MethResolCount  : Integer;

  UFldNOff   : array of Integer;
  UFldNLen   : array of Integer;
  UFldOff_   : array of Integer;
  UFldTk     : array of Integer;
  UFldRec_   : array of Integer;
  UFldDcExtra: array of Boolean;  { NilPy: an attribute a @dataclass's METHOD introduces -- not one of its fields }
  UFldAnonRec : array of Integer; { C anonymous-member promotion: for a field flattened in from an anonymous struct/union member (C11 6.7.2.1), the source sub-record id (REC_UCLASS_BASE+subci) shared by all fields of that one anon member; REC_NONE otherwise. Lets the aggregate-init walker re-group a promoted anon member for a nested inner brace initializer. }
  UFldPtrElemTk : array of Integer;
  { The pointee's ELEMENT WIDTH when a field points at a managed string:
    `type PW = ^WideString; TR = record p: PW; end` -- Ord(tyWideChar) for a
    UTF-16 pointee, Ord(tyChar) or 0 otherwise. The field member of the
    POINTEE-side carrier set, and the twin of UFldStrElemTk one level down:
    that one says how wide the field's OWN string is, this one how wide the
    string it POINTS AT is, and a pointer is not a string so neither can stand
    in for the other.

    Read by ASTStrElemTkOf's AN_DEREF arm for an AN_FIELD base, which is what
    makes `Length(r.p^)` answer 4 for 'abcd' instead of 8. Written at FOUR
    sites, and the third and fourth are the ones a fresh reading would miss:
    the declaration capture, the non-pointer reset beside it, the forward-alias
    BACKFILL pass (a `PNode = ^TNode` field declared before TNode exists), and
    the class-INHERITANCE copy, where a descendant duplicates its base's field
    rows. Miss the copy and an inherited wide-pointee field reads narrow.
    feature-unicodestring-model }
  UFldPtrElemStrTk : array of Integer;
  UFldPtrElemRec : array of Integer;
  { The pointee's EXTENT when a field points at an ARRAY: `int (*fp)[4]` --
    the FLATTENED product, so `int (*fp2)[2][3]` records 6 and one multiply
    sizes both. The field twin of SymPtrElemArrLen, and the column the field
    side simply never had: without it `sizeof(*s.fp)` could only ever answer
    the pointee's ELEMENT size. 0 when the pointee is not an array, which is
    also what makes the read a plain `if > 0 then multiply`.
    Write sites follow UFldPtrElemStrTk's list above -- the C struct builder's
    parenthesised-declarator arm, the reset beside it, and the class-
    INHERITANCE copy. Miss the copy and a descendant sizes an inherited field
    smaller than the base does.
    bug-c-sizeof-of-a-pointer-to-array-struct-field-answers-the-pointer-size }
  UFldPtrElemArrLen : array of Integer;
  { ...and that array pointee's per-dim shape, the field twin of a symbol's
    SymPtrElemNDims + spans: `mat4 *p;` points at a float[4][4], and the flat 16
    alone cannot say where the rows are. In their own arrays, not in
    UFldArrDimSpan, because an ARRAY-of-pointers field (`mat4 *m[3];`) needs
    both its own dims and its elements' pointee dims at once. 0 = one dim (the
    flat length is the whole shape).
    bug-c-a-struct-field-that-points-at-an-array-typedef-has-no-pointee-dims }
  UFldPtrElemNDims : array of Integer;
  UFldPtrArrPteTk : array of Integer;   { ...and its elements' pointee when they are pointers (SymPtrArrElemPteTk's field twin), else 0 }
  UFldPtrElemDimSpan : array of Integer;   { MAX_ARR_DIMS per field }
  { ...and the rest of a pointer FIELD's identity. The pointee alone cannot tell
    a `PChar` field from a `^PChar` field -- both point at something whose
    immediate kind is the same one step down -- so `r.F^` printed the address.
    Fourth table to grow this triple; see decide-typeref-gains-a-pointer-depth-field. }
  UFldPtrDepth : array of Integer;
  UFldPtrBaseTk : array of Integer;
  UFldPtrBaseRec : array of Integer;
  UFldPtrPointeeConst : array of Boolean; { C pointer member whose pointee is const (`const char *m`), the member twin of SymPtrPointeeConst; _Generic matches on it. Set by the C struct builder; False for Pascal fields. bug-c-generic-on-a-pointer-member-matches-no-association }
  UFldPtrElemAlias : array of Integer; { field `p: ^T` with no name for the pointer type: T's pointer alias or its identity, as SymPtrElemAlias; else -1 }
  UFldPtrElemArrAi : array of Integer; { field `p: ^T5` with no name for the pointer type: T5's array type row, else -1 (a named one has it on UFldPtrAlias) }
  UFldPtrAlias : array of Integer; { pointer field declared via a named pointer alias: that alias index, else -1. A field of type `PNode` inside `TNode` captures PtrElemRec BEFORE ResolvePendingPointerAliases fixes the forward `PNode = ^TNode` up, so it would keep REC_NONE forever and every `p^.next^.f` resolved at offset 0. Keeping the alias lets the same pass re-read it. }
  UFldProcSig : array of Integer; { procedural-type field: signature proc index (Procs[] entry) for an indirect call `rec.field(args)`; -1 = not proc-typed }
  UFldElemProcSig : array of Integer; { POINTER-to-fn-ptr field (`ft *pf`): sig of the pointee fn-pointer, so `(*s.pf)(args)` finds the callee sig UFldProcSig drops; -1 = field not ptr-to-fn-ptr }
  UFldIsArray : array of Boolean;
  UFldArrLen  : array of Integer;
  UFldElemDynDepth : array of Integer; { FIXED-array field whose ELEMENT is a dynamic array (`parts: array[1..3] of TDyn`): the element's dyn depth, 0 = element not dynamic. The field twin of SymElemDynDepth: UFldIsArray/UFldArrLen describe the fixed outer array, UFldTk/UFldRec_ the element's BASE type, and each slot is a pointer-sized handle. Kept apart from UFldDynDepth because every reader of that one takes it to mean the field itself is a handle. bug-p-a-record-field-of-a-named-fixed-array-of-dynamic-arrays-loses-its-element-depth }
  UFldDynDepth : array of Integer; { dynamic-array field nesting: 0 = not a dynamic array, 1 = array of T, 2 = array of array of T, ... (UFldArrLen = -1 also marks dynamic, mirroring the symbol convention) }
  UFldPub    : array of Integer;  { 1 = published, 0 = other }
  UFldVis    : array of Integer;  { member visibility: VIS_PUBLIC/PROTECTED/PRIVATE/STRICT_PROTECTED/STRICT_PRIVATE. Enforced only under StrictVisibility. }
  UFldStrCap : array of Integer;  { see decl above }
  UFldIsSub : array of Boolean; { field declared via a named SUBRANGE type: {$R+} checks stores against UFldSubLo/Hi (feature-pascal-range-checks-r-plus) }
  UFldSubLo : array of Int64;
  UFldSubHi : array of Int64;  { frozen fixed-string field capacity: N for a `string[N]` field (stored as tyString with an N+8 slot), 0 = plain `string` field (LOCAL_STR_CAP slot) or not a string field. Drives the truncating store clamp. }
  UFldSemId : array of Integer; { FIELD whose type is an enum — or whose ELEMENT type is, for an array field, since UFldTk is the element kind there too: that enum type index, else -1. A reader that means "this field's VALUE is an enum" must therefore check `not UFldIsArray[fi]` first. The record/class twin of SymSemId, set at the Pascal field-decl site (never inside AddUField — the C frontend calls that with tyInteger constantly and LastTypeSemId would be stale). Drives `WriteLn(r.f)` printing the member name. }
  UFldSetEnumId : array of Integer; { set field: element enum type index for `set of TEnum`, else -1. Drives `for e in obj.field` range }
  UFldSetElemTk : array of Integer; { set field: element TTypeKind ordinal (tyChar/enum-as-integer), else 0 }
  { managed-STRING field: element TTypeKind ordinal -- Ord(tyWideChar) for a
    UTF-16 field, else 0, which reads as the 1-byte default. The record/class
    twin of Syms[].ElemType (which AllocVar already stamps tyChar for a
    tyAnsiString symbol) and of ASTStrElemTk (the expression twin). Without it
    `rec.w[i]` indexes a wide string at stride 1, silently -- UFldTk says
    tyAnsiString and nothing else on a field carries an element for a string.
    Note UFldTk holds the ELEMENT kind for an ARRAY field, so this is only ever
    consulted when not UFldIsArray. feature-unicodestring-model }
  UFldStrElemTk : array of Integer;
  UFldBitWidth : array of Integer; { C named bit-field width in bits; 0 = ordinary field }
  UFldBitShift : array of Integer; { C named bit-field least-significant bit offset within storage unit }
  UFldBitPas   : array of Integer; { a bit field of a Pascal `bitpacked record`: 1 signed, 2 of a type without negative values (`0..7`, an enum), whatever its kind says; 0 = C's }
  UFldBitBytes : array of Integer; { C named bit-field storage bytes used for masked RMW }
  { 2-D fixed-array fields: `m: array[a..b, c..d] of T`, flattened to 1-D
    storage; r.m[i,j] / r.m[i][j] index via (i-lo1)*span2 + (j-lo2). }
  UFldArrNDims  : array of Integer;
  UFldArrDimLo  : array of Integer;
  UFldArrDimSpan: array of Integer;
  UFldCount  : Integer;
  UFldCapacity : Integer;   { allocated length of the dynamic UFld* arrays (grown by EnsureUFieldCapacity; the ArrDim arrays hold UFldCapacity*MAX_ARR_DIMS) }

  UMthNOff   : array[0..MAX_UMETH-1] of Integer;
  UMthNLen   : array[0..MAX_UMETH-1] of Integer;
  UMthProc_  : array[0..MAX_UMETH-1] of Integer;
  UMthVirSlot : array[0..MAX_UMETH-1] of Integer;
  UMthIsStatic : array[0..MAX_UMETH-1] of Boolean;
  { The `static` DIRECTIVE, which is NOT what UMthIsStatic above means.
    UMthIsStatic is set from `isClassMethod` / RecordMethodClassPrefix, i.e. it
    answers "is this a CLASS method" -- and an ordinary FPC `class function` DOES
    carry a hidden Self (the metaclass), which pxx passes as a real argument
    because `class function TAssert.Suite` depends on seeing the runtime class.
    FPC's `static` means the opposite: NO Self at all, and a body that may not
    name one. Conflating them is invisible for every ordinary call -- the
    compiler emits the Self it also expects -- and diverges the moment the
    ADDRESS escapes into a plain function pointer, which is exactly how
    rtl-generics dispatches its comparers.
    bug-p-a-static-class-functions-address-carries-a-hidden-self }
  UMthNoSelf : array[0..MAX_UMETH-1] of Boolean;
  { This method HIDES every inherited method of its name — Object Pascal's rule
    for a method declared in a descendant without `overload`. Set only at the
    Pascal CLASS-BODY declaration site, so it is False for the other frontends'
    methods (NilPy, C, Rust, Zig have no such rule and their resolution is
    unchanged), for interface methods (an interface's parent chain is its IMT
    layout, not a hiding relation) and for record methods (pxx's records do not
    inherit, so there is nothing to hide). `override` clears it too: an override
    CONTINUES the inherited method rather than introducing a new one, so it must
    not hide the parent's other overloads of the same name.
    bug-p-a-descendant-method-does-not-hide-the-inherited-one }
  UMthHidesInherited : array[0..MAX_UMETH-1] of Boolean;
  UMthIsCtor   : array[0..MAX_UMETH-1] of Boolean; { declared `constructor` — TClass.AnyCtor(args) builds a metaclass-new, not a method call }
  UMthPub    : array[0..MAX_UMETH-1] of Integer;  { 1 = published, 0 = other }
  UMthVis    : array[0..MAX_UMETH-1] of Integer;  { member visibility (see UFldVis) }
  UMthCount  : Integer;

  UPropNOff   : array[0..MAX_UPROP-1] of Integer;
  UPropNLen   : array[0..MAX_UPROP-1] of Integer;
  UPropTk     : array[0..MAX_UPROP-1] of Integer;
  UPropRec    : array[0..MAX_UPROP-1] of Integer;
  UPropReadFOff : array[0..MAX_UPROP-1] of Integer;
  UPropReadFLen : array[0..MAX_UPROP-1] of Integer;
  UPropReadMOff : array[0..MAX_UPROP-1] of Integer;
  UPropReadMLen : array[0..MAX_UPROP-1] of Integer;
  UPropWriteFOff: array[0..MAX_UPROP-1] of Integer;
  UPropWriteFLen: array[0..MAX_UPROP-1] of Integer;
  UPropWriteMOff: array[0..MAX_UPROP-1] of Integer;
  UPropWriteMLen: array[0..MAX_UPROP-1] of Integer;
  UPropPub    : array[0..MAX_UPROP-1] of Integer;  { 1 = published, 0 = other }
  UPropEnumId : array[0..MAX_UPROP-1] of Integer;  { enum type index if prop is enum-typed, else -1 }
  UPropTiCat  : array[0..MAX_UPROP-1] of Integer;  { TypeInfo of its type: TYPEINFO_REQ_CAT_* and key; 0 = unknown }
  UPropTiKey  : array[0..MAX_UPROP-1] of Integer;
  UPropRttiOff: array[0..MAX_UPROP-1] of Integer;  { its TPropInfo in Data[], 0 = none }
  UPropSetEnumId : array[0..MAX_UPROP-1] of Integer;  { element enum type index if prop is set-typed, else -1 }
  UPropIsIndexed : array[0..MAX_UPROP-1] of Boolean;  { array property: `property Items[i: TIdx]: T` — getter/setter take the index as an extra arg }
  UPropIsClass  : array[0..MAX_UPROP-1] of Boolean;  { `class property` }
  UPropVis      : array[0..MAX_UPROP-1] of Integer;  { VIS_* of the section it stands in }
  { ...and what those index parameters are: how many (0 = not recorded) and the
    kinds of the first eight, a byte each, lowest first }
  UPropIdxCnt : array[0..MAX_UPROP-1] of Integer;
  UPropIdxSig : array[0..MAX_UPROP-1] of Int64;
  UPropHasIndex : array[0..MAX_UPROP-1] of Boolean;  { `property P: T index N read GetO write SetO` — a COMPILE-TIME constant passed to the accessor as its first argument, so several properties can share one getter/setter (fcl-json's scanner: `Strict: Boolean index joStrict read GetO write SetO`). Distinct from UPropIsIndexed, whose index is a runtime SUBSCRIPT. }
  UPropIndexVal : array[0..MAX_UPROP-1] of Int64;    { that constant }
  UPropIsDefault : array[0..MAX_UPROP-1] of Boolean;  { `default;` indexed property: `obj[i]` lowers through it }
  UPropDef      : array[0..MAX_UPROP-1] of Integer;   { TPropInfo.Default }
  UPropStored   : array[0..MAX_UPROP-1] of Integer;   { stored: 0 True, 1 False, 2 the field or method UPropStOff/Len }
  UPropStOff    : array[0..MAX_UPROP-1] of Integer;
  UPropStLen    : array[0..MAX_UPROP-1] of Integer;
  { what ParsePropertyTailDirectives read; -1 = no such clause }
  PropTailStored, PropTailStOff, PropTailStLen, PropTailHasDef, PropTailDef: Integer;
  UPropCount  : Integer;

  { Named enum types (ordinal<->name). This table records identity + value names
    for RTTI/streaming AND, since {$PACKENUM}, the type's STORAGE WIDTH: an enum
    var is no longer always integer-sized. EnumTypeSize is frozen at the
    declaration from the PackEnumVal in force there, never recomputed at a use
    site -- the directive governs the declarations that FOLLOW it, so an enum
    declared under {$PACKENUM 1} keeps its byte after {$PACKENUM 4}. }
  EnumTypeNOff    : array[0..MAX_ENUMTYPE-1] of Integer;  { type name in TokChars }
  EnumTypeUnitIdx : array[0..MAX_ENUMTYPE-1] of Integer; { Strs[] idx of the DECLARING unit (CurrentUnitIdx at registration), -1 = compiler-registered. One more name table that has to know, or the non-transitive uses rule holds for routines and leaks here (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
  EnumTypeOwnerProc : array[0..MAX_ENUMTYPE-1] of Integer; { the declaring ROUTINE, -1 at unit level }
  EnumTypeDeclImpl : array[0..MAX_ENUMTYPE-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  EnumTypeNLen    : array[0..MAX_ENUMTYPE-1] of Integer;
  EnumTypeValBase : array[0..MAX_ENUMTYPE-1] of Integer;  { into EnumVal* arrays }
  EnumTypeValCount: array[0..MAX_ENUMTYPE-1] of Integer;
  EnumTypeRTTIOff : array[0..MAX_ENUMTYPE-1] of Integer;  { Data[] off, -1 }
  EnumTypeHasHoles: array[0..MAX_ENUMTYPE-1] of Boolean;   { explicit `= N` broke 0..n-1 contiguity — for-in over the type is invalid (FPC) }
  EnumTypeScoped  : array[0..MAX_ENUMTYPE-1] of Boolean;   { {$SCOPEDENUMS ON}: members visible only as TEnum.member }
  EnumTypeSize    : array[0..MAX_ENUMTYPE-1] of Integer;   { storage width in bytes (1/2/4) -- see EnumStorageTypeKind; frozen at declaration from PackEnumVal }
  EnumTypeCount   : Integer;
  EnumValNOff     : array[0..MAX_ENUMVAL-1] of Integer;   { value name in TokChars }
  EnumValNLen     : array[0..MAX_ENUMVAL-1] of Integer;
  EnumValOrd      : array[0..MAX_ENUMVAL-1] of Integer;   { member ordinal (explicit `= N` honored) }
  EnumValCount    : Integer;

  { TypeInfo(T) widened beyond enums (feature-pascal-corpus-generics): one
    request per DISTINCT (category, key) TypeInfo() use, deduped at parse
    time by RegisterTypeInfoReq. AN_TYPEINFO's ASTLeft=1 marks a request-based
    use (ASTIVal = reqIdx); EmitTypeInfoHeaders (rtti_emit.inc, runs right
    after EmitRTTI so UClsRTTIOff is known) fills TypeInfoReqOff with the
    Data[] address of a small, uniform "PTypeInfo" header {Kind:Int64;
    NamePtr:PString; DataPtr:Pointer} that lib/rtl/typinfo.pas reads
    generically regardless of category — see typinfo.pas TTypeInfoHdr.
    Existing TypeInfo(TEnum) (ASTLeft stays -1, the legacy path) is
    UNTOUCHED: it still yields the bare TEnumRTTI blob address, so fpjson's
    GetEnumName/GetEnumNameCount keep working exactly as before (no
    byte-layout parity needed, but also no reason to disturb a GREEN gate).
    Category/base constants (TYPEINFO_REQ_CAT_*, MAX_TYPEINFO_REQ,
    TYPEINFO_REQ_DATAREF_BASE) live in the const section above, by the other
    *_DATAREF_BASE sentinels. }
  TypeInfoReqCat : array[0..MAX_TYPEINFO_REQ-1] of Integer;
  TypeInfoReqKey : array[0..MAX_TYPEINFO_REQ-1] of Integer;
  TypeInfoReqOff : array[0..MAX_TYPEINFO_REQ-1] of Integer;  { Data[] off of the header, filled post-EmitRTTI }
  TypeInfoReqCount : Integer;

  { Class variables (`class var x: T`): one shared global storage slot per class,
    addressed as TClass.x or instance.x. Registry maps (owning class ci, name) ->
    the global var sym; inherited (a subclass sees a parent's class var). }
  ClassVarCi      : array[0..MAX_TYPEALIAS-1] of Integer;   { owning class ci }
  ClassVarNOff    : array[0..MAX_TYPEALIAS-1] of Integer;   { name in TokChars }
  ClassVarNLen    : array[0..MAX_TYPEALIAS-1] of Integer;
  ClassVarSym     : array[0..MAX_TYPEALIAS-1] of Integer;   { global var sym idx }
  ClassVarPtrAliasP1 : array[0..MAX_TYPEALIAS-1] of Integer;   { a pointer variable's alias + 1 until the type section ends, 0 = none }
  { NilPy only: this slot backs a class ATTRIBUTE that is written through the
    class name AND through an instance, so an instance read has to fall through
    to the slot only when that instance has no override of its own. A parallel
    array rather than a field, so nothing outside the NilPy paths sees it and a
    Pascal `class var` (always False) keeps its single-slot lowering. }
  ClassVarVis     : array[0..MAX_TYPEALIAS-1] of Integer;  { VIS_* }
  ClassVarPyOvr   : array[0..MAX_TYPEALIAS-1] of Boolean;
  ClassVarCount   : Integer;
  { The SEMANTIC IDENTITY of the type ParseTypeKind just resolved, or SEM_NONE.
    Was LastTypeEnumId and held only an enum type index; it is the same channel
    with a wider domain, and an enum SemId is still exactly that index (see
    SEM_NONE in this file for why the other families are negative).

    A WINDOW, like every LastType* channel here: reset at ParseTypeKind entry,
    read by the allocation site that follows. NEVER read it inside AllocVar --
    the note above SymSemId says why, and it applies unchanged to the wider
    domain. Read it through SemKindMatches (pasparser_decl.inc), which is what
    stops `set of TCol` inheriting its ELEMENT's identity. }
  LastTypeSemId  : Integer;
  LastTypeSetEnumId : Integer;  { set by ParseTypeKind for set types: element enum index or -1 }
  { Set-literal element accounting, filled while `[...]` is parsed and read once
    at the `]`. A set literal folds every element to a bare ordinal, which throws
    away the only evidence of WHICH enum minted it — so the identity is tallied
    here instead. SetLitEnumId = the one enum every constant enum-member element
    came from (-1 = none seen); SetLitMixed = two DIFFERENT enums appeared;
    SetLitHasPlain = a constant element that is not an enum member at all (an
    integer, a char, True). Saved/restored around a nested literal parse.
    bug-p-set-literal-elements-are-not-type-checked }
  SetLitEnumId   : Integer;
  SetLitMixed    : Boolean;
  SetLitHasPlain : Boolean;
  { …and one element that CANNOT be a set member at all: a string longer than a
    character. `[...]` has to parse before anything knows the target, and the
    same brackets spell a dynamic-array constructor -- `s := ['Alpha','Beta']`
    is FPC-legal and is what fpc-testsuite tarray15/16 declare. Refusing at the
    element (the old `set item must be one character`) made a legal array
    literal unparseable, so the element is kept as an expression and the
    refusal moves to the SET lowering, which is the consumer that actually
    cannot use it. AN_SET_LIT carries the flag in ASTSLen. }
  SetLitNonSet   : Boolean;
  MatchSystemOnly : Boolean;  { a `System.X(...)` call is matched: only the runtime's own units count }
  PromoIntNamed  : Boolean;   { some source names a promotable-int type }
  LastTypeSetElemTk : Integer;  { set by ParseTypeKind for set types: element TTypeKind ordinal }
  LastTypeSetElemLo : Int64;    { …and the element subrange bounds, when it is one (Hi < Lo = none) }
  LastTypeSetElemHi : Int64;

  { Named type aliases. Phase 2: pointer aliases (PFoo = ^TFoo) carry an element
    type so the deref/index machinery knows what they point at. }
  AliasNOff    : array[0..MAX_TYPEALIAS-1] of Integer;  { alias name in TokChars }
  AliasNLen    : array[0..MAX_TYPEALIAS-1] of Integer;
  AliasTk      : array[0..MAX_TYPEALIAS-1] of Integer;  { resolved TTypeKind ordinal }
  AliasElemTk  : array[0..MAX_TYPEALIAS-1] of Integer;  { pointer element TTypeKind ordinal }
  AliasSetElemTk : array[0..MAX_TYPEALIAS-1] of Integer;  { set alias: element TTypeKind ordinal (AliasElemTk holds the enum id there) }
  AliasSetElemLo : array[0..MAX_TYPEALIAS-1] of Int64;    { …and the element subrange bounds (Hi < Lo = none) }
  AliasSetElemHi : array[0..MAX_TYPEALIAS-1] of Int64;
  AliasElemRec : array[0..MAX_TYPEALIAS-1] of Integer;  { pointer element record/class id }
  AliasPtrElemAlias : array[0..MAX_TYPEALIAS-1] of Integer; { pointer alias whose POINTEE is itself a named pointer alias (`TPP = ^TP`): that alias index, else -1. The alias-side mirror of SymPtrElemAlias; together they let NodePtrAlias walk `pp^^` one caret at a time. }
  AliasPtrElemArrAi : array[0..MAX_TYPEALIAS-1] of Integer; { pointer alias whose POINTEE is a named array type, FIXED or DYNAMIC (`PArr = ^TArr`): that ArrType index, else -1. Said FIXED-only until 2026-08-31: both `^TArr` arms excluded a dynamic pointee, which is bug-a-a-pointer-to-a-dynamic-array-indexes-with-a-4-byte-stride; the slot itself was always written for either. An array alias is not in the scalar alias table, so ParseTypeKind answers its unknown-name default for the pointee; without this the pointer kept a 4-byte stride whatever the real element was. }
  AliasPtrDepth : array[0..MAX_TYPEALIAS-1] of Integer; { pointer alias depth, 0 for non-pointer/unknown }
  AliasPtrStrCap : array[0..MAX_TYPEALIAS-1] of Integer; { `PStr = ^string[8]`: the POINTEE's frozen capacity N, 0 = the pointee is not a `string[N]`. Captured at alias registration and handed back on alias USE, for the same reason AliasPtrStrElemTk beside it is -- an alias is where a pointer type is almost always spelled, and the var/field/param that later uses it sees only the name. Read from LastTypeStrCap and NOT from LastTypePointerStrCap at registration: both arms there parse the POINTEE directly, so the live channel describes the pointee itself (the note above AliasPtrStrElemTk's own assignment makes this argument at length). }
  AliasPtrStrElemTk : array[0..MAX_TYPEALIAS-1] of Integer; { `PWStr = ^WideString`: the POINTEE's element width ord, 0 = pointee is not a managed string. Captured at alias registration and handed back on alias USE, exactly as AliasStrElemTk does one level down -- because an alias is where a pointer type is almost always spelled, and the entity that later uses it (var / field / param) sees only the alias name. }
  AliasPtrBaseTk : array[0..MAX_TYPEALIAS-1] of Integer; { pointer alias ultimate base TTypeKind ordinal }
  AliasPtrBaseRec : array[0..MAX_TYPEALIAS-1] of Integer; { pointer alias ultimate base record/class id }
  AliasProcSig : array[0..MAX_TYPEALIAS-1] of Integer;  { procedural-type alias: signature proc index (Procs[] entry, BodyAddr=-1); -1 = not a proc type }
  AliasStrCap : array[0..MAX_TYPEALIAS-1] of Integer; { named frozen-string alias (T = string[N]): the capacity N, which the alias table used to DROP — so a variable of the alias truncated at DEFAULT_STR_CAP instead of N (bug-a-string-n-type-alias-loses-its-capacity). 0 = not one. }
  AliasFileElemTk : array[0..MAX_TYPEALIAS-1] of Integer; { the element kind of a named file alias, 0 = not a file alias. AliasFileRecSize's twin, same window, same reason. }
  AliasFileRecSize : array[0..MAX_TYPEALIAS-1] of Integer; { named file alias (`TIntFile = file of Integer`): the element width, 0 = not a file alias. AliasStrCap's problem one type over and for the identical reason -- a USE of the alias is far from where `file of T` was parsed, so LastTypeFileRecSize is whatever the last unrelated declaration left behind. Without it `var f: TIntFile` records no width and FileSize(f) divides by zero. feature-pascal-typed-and-untyped-files }
  AliasSemId : array[0..MAX_TYPEALIAS-1] of Integer; { named ENUM alias (`type TDays = D`): the enum type index PLUS ONE, 0 = not an enum alias. The sixth fact in RegisterGeneralAlias's list and the one that was missing -- a variable declared through the alias printed its ORDINAL (`1`) where fpc prints the member name (`tue`), because an enum is tyInteger plus an id and the alias table had no column for the id. The `case` statement still worked, since members resolve globally, which is what hid it. STORED +1 ON PURPOSE, unlike its five neighbours: they use 0 as "not one" because 0 is not a valid capacity or kind, but 0 IS a valid enum index, so a row that nobody wrote would read as enum 0 -- and a row nobody wrote is exactly how this fact went missing in the first place. With the bias, an unwritten row means NONE and the omission is inert. MEASURED 2026-09-05: SIX procedures bump AliasCount and exactly ONE writes this column, so five alias kinds leave it at whatever the global array holds -- which is 0, because AliasCount never decreases and no row is ever recycled, so an unwritten row has never been written. That is the bias paying off rather than luck, but it is only true WHILE rows are not recycled: if anything ever resets AliasCount or reuses a row, every one of the five becomes a stale read that fails OPEN (a set or file alias inheriting a previous enum alias's identity). Do not add five copies of the write -- a rule spelled once per allocator is the missing-copy shape this column already documents. Clear the row at the allocation, once, or keep the no-recycle invariant. bug-p-a-type-alias-drops-the-enum-identity-and-a-set-drops-its-char-element-kind }
  AliasStrElemTk : array[0..MAX_TYPEALIAS-1] of Integer; { named managed-STRING alias (`TW = WideString`): the ELEMENT TTypeKind ordinal, 0 = unset (read as tyChar). Exactly AliasStrCap's problem one type over — a USE of the alias is far from where the string type was parsed, so LastTypeStrElemTk is whatever the last unrelated declaration left behind. Without it `type TW = WideString; var x: TW; x[i]` indexes a UTF-16 string at stride 1, silently. feature-unicodestring-model }
  AliasIsSub : array[0..MAX_TYPEALIAS-1] of Boolean; { named SUBRANGE alias (T = lo..hi): bounds retained for {$R+}. BSS-false default keeps every other Register*Alias site honest without touching them (feature-pascal-range-checks-r-plus). }
  AliasPtrIsSub : array[0..MAX_TYPEALIAS-1] of Boolean; { a pointer alias whose POINTEE is a subrange: its bounds are in AliasSubLo/Hi }
  AliasSubLo : array[0..MAX_TYPEALIAS-1] of Int64;
  AliasSubHi : array[0..MAX_TYPEALIAS-1] of Int64;
  AliasTargetNOff : array[0..MAX_TYPEALIAS-1] of Integer;
  AliasTargetNLen : array[0..MAX_TYPEALIAS-1] of Integer;
  AliasUnitIdx : array[0..MAX_TYPEALIAS-1] of Integer; { Strs[] idx of the DECLARING unit (CurrentUnitIdx at registration), -1 = main program / compiler-registered. What lets FindTypeAlias apply the non-transitive uses rule the routine and class tables already apply — without it an enum or scalar type alias stayed globally visible while a record type beside it was correctly hidden (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
  AliasOwnerCi : array[0..MAX_TYPEALIAS-1] of Integer; { the class/record ci whose BODY declared this alias, -1 = declared at unit level. Inside a class body the name is not the unit's: `TA.PCell` and `TB.PCell` are two legal distinct types, exactly as AddClassLikeType already treats a nested CLASS or RECORD. Without this column they were one flat row and the second declaration inherited the first's pointee -- and the error followed declaration ORDER, which is the tell for a shared slot. -1 AND NOT `ci + 1`: class 0 is a real class (TGuid), and ResetDeclScopeSentinels' own header records what a 0 default cost here before -- every top-level class in an imported unit became a nested type of TGuid, silently. Set by AliasCommit for every row, so a new Register*Alias cannot forget it. bug-p-a-pointer-to-a-generic-nested-type-is-shared-across-specializations }
  AliasIsDistinct : array[0..MAX_TYPEALIAS-1] of Boolean; { declared as `T = type Base` -- FPC's strong typedef: layout-identical to Base and a DIFFERENT type for overload resolution and var-parameter matching. Set by AliasCommit from DeclDistinctNow, so a new Register*Alias cannot forget it, exactly as AliasOwnerCi above. READ AT THE COMPARISON, NEVER AT REGISTRATION: an ordinary `type TInt = Integer` registers the same row shape and must keep accepting an Integer, so distinctness is a property of the QUESTION being asked and not of the row. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  { The routine that declared it (CurProc at AliasCommit; -1 = unit/global).
    The alias table was FLAT, so a routine-local type stayed visible to every
    routine parsed afterwards and, because the lookup keeps the FIRST match,
    even beat a later routine's OWN type of the same name. Same sentence as
    StrConstOwner one table over, which is the point: the rule was written once
    and the siblings were never grepped. }
  AliasOwnerProc : array[0..MAX_TYPEALIAS-1] of Integer;
  AliasDeclImpl : array[0..MAX_TYPEALIAS-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  { Every type a Pascal routine declares, whichever table its row is in
    (NoteLocalType / NearestLocalType): the name with a hash of it, and the
    routine. A name is bound by the innermost routine that declares it, and
    that is a question over ALL the tables: `type TT = record` inside a routine
    hides the `type TT = array` around it. }
  LTyName : array of AnsiString;
  LTyHash : array of Integer;
  LTyProc : array of Integer;
  LTyCount : Integer;
  AliasCount   : Integer;

  { Named fixed-array types: `type TA = array[lo..hi (, lo2..hi2)] of T`.
    Resolved when a var/field/param uses the name. Flattened bounds in Lo/Hi
    (0..span1*span2-1 for 2-D); 2-D dims in the Arr2* fields. }
  ArrTypeName   : array[0..MAX_TYPEALIAS-1] of AnsiString;
  ArrTypeUnitIdx : array[0..MAX_TYPEALIAS-1] of Integer; { Strs[] idx of the DECLARING unit (CurrentUnitIdx at registration), -1 = compiler-registered. One more name table that has to know, or the non-transitive uses rule holds for routines and leaks here (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
  ArrTypeOwnerProc : array[0..MAX_TYPEALIAS-1] of Integer; { the declaring ROUTINE, -1 at unit level }
  ArrTypeOwnerCi   : array[0..MAX_TYPEALIAS-1] of Integer; { the class whose body declares it, -1 outside one }
  ArrTypeDeclImpl : array[0..MAX_TYPEALIAS-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  ArrTypeLo     : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeHi     : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeElemTk : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeIdxTk : array[0..MAX_TYPEALIAS-1] of Integer; { named array type: the INDEX type of dimension 0, as Ord(TTypeKind). 0 (tyUnknown) means "nothing recorded", which reads as a plain Integer index and is what every row that predates this holds -- so an unwritten slot keeps the old answer instead of claiming a type. Only ParseArrayDimBounds writes it, via LastArrIdxTk. Read by Low/High to type the folded bound: `array['a'..'e']` must answer 'a', not 97. Dimension 0 is the only one stored because Low/High report dim 0 and nothing else asks. }
  ArrTypeIdxEnumId : array[0..MAX_TYPEALIAS-1] of Integer; { the enum type index when ArrTypeIdxTk is Ord(tyInteger) -- an enum-indexed `array[TE] of T`. Meaningless (and possibly a stale 0, which IS a valid enum id) unless ArrTypeIdxTk says so; never read it without that guard. }
  ArrTypeElemIsSub : array[0..MAX_TYPEALIAS-1] of Boolean; { the element is of a subrange type, with these bounds }
  ArrTypeElemSubLo : array[0..MAX_TYPEALIAS-1] of Int64;
  ArrTypeElemSubHi : array[0..MAX_TYPEALIAS-1] of Int64;
  ArrTypeElemEnumId : array[0..MAX_TYPEALIAS-1] of Integer; { named array type whose ELEMENT is an enum: that enum type index, else -1. Threaded to SymElemEnumId via VDElemEnumId when a var is declared with the alias, so `WriteLn(a[i])` prints the member name through the alias too. }
  ArrTypeElemRec: array[0..MAX_TYPEALIAS-1] of Integer;
  { A named array type whose element is itself a POINTER (`TPropList = array[..]
    of PPropInfo`) needs the pointee record id too -- ArrTypeElemRec above only
    ever holds a record id for a RECORD element. Without a dedicated slot, the
    pointee id computed by ParseTypeKind while parsing the element type
    (LastTypePointerElemRec) was simply dropped at alias-definition time, and
    every later consumer of this alias (`var lst: TPropList`, a field, a param)
    read whatever LastTypePointerElemRec happened to still hold from the LAST
    unrelated pointer-typed declaration parsed anywhere earlier -- a global
    leaking across the alias's definition and every one of its uses
    (bug-pascal-array-of-pointer-deref-loses-the-record-type: `lst[j]^.Kind`
    resolved against whatever pointer type was parsed last in the unit, e.g. a
    local var in the last routine, instead of the array's real element type). }
  ArrTypePtrElemRec: array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeElemProcSig: array[0..MAX_TYPEALIAS-1] of Integer; { the element procedural type's signature, else -1 }
  { ...and the pointee's TYPE KIND, which was dropped in exactly the same way and
    for exactly as long. The comment above explains the Rec half's leak; the Tk
    half leaked identically and more visibly: `TAp = array[0..1] of PChar` then
    `a[0] := 'hey'; WriteLn(a[0])` printed 4304310 — the POINTER — because every
    consumer of the alias read whatever LastTypePointerElemTk the last unrelated
    pointer declaration anywhere in the unit had left behind, so IsNodePChar's
    "element of an array of typed pointers" arm never recognised the element.
    Fixing only the Rec half in 2026 and leaving this one is precisely the second
    path devdocs/dev/normalise-dont-special-case.md is about; both halves are now
    written and read together, at every site.
    bug-p-typed-constants-cannot-hold-a-pointer-a-nested-aggregate-or-storage }
  ArrTypePtrElemTk : array[0..MAX_TYPEALIAS-1] of Integer;
  { ...and the POINTEE's element width when that pointee is a managed string:
    `TArr = array[0..1] of PW` where `PW = ^WideString` -- Ord(tyWideChar), else
    0. The array-TYPE member of the pointee-side carrier set, and NOT the same
    fact as ArrTypeStrElemTk below: that one is how wide the array's own string
    ELEMENTS are, this one how wide the string those elements POINT AT is. An
    array of pointers has no string elements at all, so the two never both
    apply and neither can stand in for the other.

    Why the type row and not the symbol row, when the INLINE `a: array[0..1] of
    PW` needs no carrier at all: for an inline array the pointee width is still
    live in LastTypePointerStrElemTk when AllocArray runs, so the symbol picks
    it up for free. A USE of a NAMED array type is arbitrarily far from where
    that type was parsed, and by then LastTypePointerStrElemTk describes
    something else entirely -- the same staleness argument ArrTypeStrElemTk
    gives, one level of indirection down. Measured: the inline form answered
    Length 4 and the named form 8, for the identical declaration.

    Written at the TWO array-type creation sites and read back into
    LastTypePointerStrElemTk everywhere ArrTypePtrElemTk is read into
    LastTypePointerElemTk -- the reads are the cost here, not the writes.
    feature-unicodestring-model }
  ArrTypePtrElemStrTk : array[0..MAX_TYPEALIAS-1] of Integer;
  { ...and the pointee's DEPTH and ULTIMATE BASE, the last two members of the
    carrier set, dropped in exactly the same way as the Rec and Tk halves above
    and for exactly as long. `PPC = ^PChar` is depth 2 over tyChar, and a
    `TGrid = array[..] of array[..] of PPC` recorded neither -- so every USE of
    the named type read whatever LastTypePointerDepth/BaseTk the last unrelated
    pointer declaration anywhere in the unit had left behind.

    That made an UNUSED type line change an unrelated expression: adding
    `PInt = ^Integer` (or `PRec = ^TRec`) after the array type, and never
    mentioning it again, made `g[1][0]^` print the POINTER instead of the
    string, because the globals now described PInt's pointee rather than PPC's.
    Deleting the line fixed it. Measured; `pinned` agrees, so it predates the
    2026-08-30 deref work that found it.
    bug-a-an-unused-pointer-to-record-alias-changes-an-unrelated-deref

    THE SIXTH COLUMN IS WHY THE PAIR OF HELPERS EXISTS. Three columns were
    added one ticket at a time, each with ~19 read sites to update, and each
    time one site was missed or a later column was added and the sites diverged
    -- which is exactly the failure ArrTypeAliasOf's comment predicts for a
    field list that has to be enumerated. LoadPointeeFromArrType /
    StorePointeeToArrType (symtab.inc) are now the only readers and writers of
    this whole set, so a SEVENTH column costs two lines and no sweep. }
  { ...and the SEVENTH column the note above predicted would cost two lines:
    when that pointer ELEMENT points at a named ARRAY type (`TAp = array[..] of
    PArr`, PArr = ^TArr), that ArrType row, else -1. Its absence was a live
    wrong-value bug, not a gap: LoadPointeeFromArrType restored the other six
    and left LastTypePointerElemArrAi holding whatever the last unrelated
    declaration had put there, so `var a: TA` over `array of PInteger` picked
    up the pointee shape of a `^TDyn` alias declared earlier in the same type
    section and every consumer that asked believed `a`'s elements pointed at a
    dynamic array. It read as CORRECT for `array of ^TDyn` -- the stale value
    was the right one there -- which is why it survived: a right answer from a
    stale global, order-dependent and invisible until the declarations move.
    bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
  ArrTypePtrElemArrAi : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypePtrElemAlias : array[0..MAX_TYPEALIAS-1] of Integer; { as SymPtrElemAlias, for elements that are pointers }
  ArrTypePtrDepth   : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypePtrBaseTk  : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypePtrBaseRec : array[0..MAX_TYPEALIAS-1] of Integer;
  { WHICH ALIAS the pointer element was declared through (`TArr = array[..] of
    TIter`), else -1. The array-type mirror of UFldPtrAlias, and there for the
    one reason that column exists: the alias may still be an unresolved FORWARD
    when the element type is parsed, so the pointee snapshotted into
    ArrTypePtrElemRec is REC_NONE and ResolvePendingPointerAliases needs a
    handle back to the row that will know. One integer rather than a re-read of
    the pointee's fields, per ArrTypeAliasOf's own argument.
    bug-p-an-alias-of-a-forward-pointer-alias-never-gets-its-pointee }
  ArrTypePtrAlias   : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeNDims  : array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeDimLo  : array[0..MAX_TYPEALIAS*MAX_ARR_DIMS-1] of Integer;
  ArrTypeDimSpan: array[0..MAX_TYPEALIAS*MAX_ARR_DIMS-1] of Integer;
  ArrTypeIsDyn  : array[0..MAX_TYPEALIAS-1] of Boolean;   { `array of T` alias }
  ArrTypeAliasOf : array[0..MAX_TYPEALIAS-1] of Integer; { `TB = TA` where TA is a named ARRAY type: the row TA occupies, else -1. The row is a NAME and a visibility, nothing else -- FindArrayType resolves through it and returns the SOURCE row, so every consumer reads TA's real fields and an alias row is never seen raw. Deliberately an indirection rather than a copy of the other 22 ArrType* columns: a clone enumerates a field list that goes stale the day a 23rd column is added, which is precisely how ProcParamPtrElemTk came to be written on one registration path of three (bug-a-an-external-routines-pointer-param-pointee-is-never-recorded-...). One integer cannot go stale, and TC = TB chains for free. }
  ArrTypeDynDepth: array[0..MAX_TYPEALIAS-1] of Integer;
  ArrTypeElemRowLen: array[0..MAX_TYPEALIAS-1] of Integer; { dyn alias whose element is a named FIXED array (`TDA = array of T`): the row's flattened element count; 0 = scalar element }
  ArrTypeElemRowLo : array[0..MAX_TYPEALIAS-1] of Integer; { the row's low bound, paired with ArrTypeElemRowLen }
  ArrTypeElemRowAi : array[0..MAX_TYPEALIAS-1] of Integer; { the row type's own ArrType row plus one when it is multi-dimensional, else 0; see SymDynElemRowAi }
  ArrTypeElemDynDepth: array[0..MAX_TYPEALIAS-1] of Integer; { FIXED alias whose element is a named DYNAMIC array (`TFD = array[0..1] of TRow`): the element's dyn depth; 0 = element not dynamic. Each slot is pointer-sized. Threaded to SymElemDynDepth via VDElemDynDepth when a var is declared with the alias. }
  ArrTypeStrElemTk: array[0..MAX_TYPEALIAS-1] of Integer; { `array[..] of WideString`: the ELEMENT string's width as a TTypeKind ordinal, 0 = unset (read as tyChar). ArrTypeElemStrCap's twin one type over — a USE of the array type is far from where the string type was parsed, so LastTypeStrElemTk is stale by then. feature-unicodestring-model }
  ArrTypeElemStrCap: array[0..MAX_TYPEALIAS-1] of Integer; { frozen-string element (`array[..] of string[N]`): N. Nothing else carries it — a USE of the alias is far from where `string[N]` was parsed, so LastTypeStrCap is whatever the last unrelated declaration left behind. bug-a-nd-array-function-result-indexes-the-wrong-slot }
  ArrTypeRowWrap : array[0..MAX_TYPEALIAS-1] of Integer;   { a FIXED array type used as the element of a dynamic one: rec id of the hidden record that holds it (RowWrapRec), 0 = none yet }
  ArrTypeElemWrap : array[0..MAX_TYPEALIAS-1] of Integer;  { a dyn alias with ArrTypeElemRowLen > 0: the same record for its row, used where the alias is an element or a field }
  LastRowAi : Integer;   { the ArrType row EatRowElement last consumed }
  ArrTypeCount  : Integer;

  { Untyped string constants `const Name = 'literal'`. Stored as the literal's
    source span; a use of the name builds an AN_STR_LIT over that span. }
  StrConstName : array[0..MAX_TYPEALIAS-1] of AnsiString;
  StrConstUnitIdx : array[0..MAX_TYPEALIAS-1] of Integer; { Strs[] idx of the DECLARING unit (CurrentUnitIdx at registration), -1 = compiler-registered. One more name table that has to know, or the non-transitive uses rule holds for routines and leaks here (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
  StrConstDeclImpl : array[0..MAX_TYPEALIAS-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  StrConstSOff : array[0..MAX_TYPEALIAS-1] of Integer;
  StrConstSLen : array[0..MAX_TYPEALIAS-1] of Integer;
  { The routine that declared it (CurProc at registration; -1 = unit/global level). The
    table used to be FLAT, so a `const S = 'x';` inside one routine stayed visible to every
    routine parsed after it -- and the lookup returned the FIRST match, so the leaked one
    even beat a later routine's OWN const of the same name, substituting the wrong text
    silently. bug-pascal-string-const-not-scoped. }
  StrConstOwner: array[0..MAX_TYPEALIAS-1] of Integer;
  StrConstCount: Integer;

  { Named set constants (`const S = [1,2,3]` / `const S: TS = [..]`). The 32-byte
    bitmask is baked into Data[] at decl time; a use resolves to AN_SET_CONST_REF
    carrying the data offset (lowered via IR_SET_LIT, like a literal). }
  SetConstName : array[0..MAX_TYPEALIAS-1] of AnsiString;
  SetConstUnitIdx : array[0..MAX_TYPEALIAS-1] of Integer; { Strs[] idx of the DECLARING unit (CurrentUnitIdx at registration), -1 = compiler-registered. One more name table that has to know, or the non-transitive uses rule holds for routines and leaks here (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
  SetConstDeclImpl : array[0..MAX_TYPEALIAS-1] of Boolean; { declared in a UNIT IMPLEMENTATION section -- see DeclInImplNow }
  SetConstOff  : array[0..MAX_TYPEALIAS-1] of Integer;   { Data[] offset of the mask }
  SetConstEnumId : array[0..MAX_TYPEALIAS-1] of Integer; { element enum type id, or -1 }
  SetConstOwner : array[0..MAX_TYPEALIAS-1] of Integer;   { declaring routine; -1 = unit/global. See AliasOwnerProc. }
  SetConstCount: Integer;

  { Class-scoped consts (`type TFoo = class const Max = 5; ...`). A class const is
    NOT a global: two classes may each declare `Max`, and a class const must not
    clobber a same-named unit global (bug-pascal-class-const-visibility). The
    backing value still lives in the ordinary const tables (Syms skConst /
    StrConst / SetConst) but under a MANGLED key (ClassConstMangle: '$cc$<ci>$<name>')
    so the bare name never collides globally. This registry maps (owning class ci,
    bare name) -> that entry, and carries visibility for --strict-visibility.
    Resolution: a bare name in a method body, or a qualified `TFoo.Max`, walks the
    class chain here (own -> ancestors) BEFORE unit globals, FPC scope order. }
  ClassConstCi   : array[0..MAX_TYPEALIAS-1] of Integer;   { owning UClass index }
  ClassConstName : array[0..MAX_TYPEALIAS-1] of AnsiString; { bare declared name }
  ClassConstVis  : array[0..MAX_TYPEALIAS-1] of Integer;    { VIS_* for --strict-visibility }
  ClassConstCount: Integer;
  { Set >= 0 (to the class ci) only while ParseConstSection is parsing a class-body
    `const` section, so sibling class consts resolve during decl and the section
    tags each entry with its owner + visibility. -1 everywhere else. }
  ParsingClassConstCi  : Integer;
  ParsingClassConstVis : Integer;

  { NESTED TYPES declared inside a class body. Exactly the shape of the class-const
    registry above, and for the same reason: the class tables are one flat per-unit
    namespace, so `touter.tinner` and `tother.tinner` — two legal, distinct types —
    collided, and a generic's nested type re-materialized per specialization read as
    a redeclaration of the first one's
    (bug-a-duplicate-class-name-check-is-scope-blind).

    The FIRST nested type of a bare name keeps that bare name, so every existing
    unqualified use of one resolves exactly as it did; a later same-named one is
    registered under the qualified `Outer.Inner` instead of being rejected. This
    registry is what makes both reachable: (owning class ci, bare name) -> ci,
    consulted for a qualified `TOuter.TInner` and for a bare name inside the
    declaring class's own body. }
  NestedTypeOwner : array[0..MAX_TYPEALIAS-1] of Integer;   { owning UClass index }
  NestedTypeName  : array[0..MAX_TYPEALIAS-1] of AnsiString; { bare declared name }
  NestedTypeCi    : array[0..MAX_TYPEALIAS-1] of Integer;   { the nested type's own UClass index }
  NestedTypeCount : Integer;
  { Set >= 0 (to the class ci) only while a class BODY is being parsed, so a type
    declared there registers against it. -1 everywhere else. }
  ParsingClassBodyCi : Integer;

  { The unit a SPECIALIZATION WAS WRITTEN IN, while its method body is being
    parsed as the template's DECLARING unit; SPEC_HOST_NONE outside one.

    Those two units are both real and neither is redundant. The body is the
    declaring unit's code -- that is what ParseSubroutine's CurrentUnitIdx
    switch is for -- but a specialization's SYNTHESIZED rows (the class minted
    for `TFPGListEnumeratorSpec = specialize TFPGListEnumerator<T>`) are minted
    where the specialization is WRITTEN, which is the importing program. So the
    body needs to reach both, and this remembers the second one.
    bug-p-a-generic-template-body-resolves-its-symbols-at-the-specialization-site }
  SpecBodyHostUnitIdx : Integer;
  CPHeaderImport : Boolean;   { CPreprocess works on a .h that a uses clause names }
  { The other half of the same scope. A class's own body is TWO ranges of
    source: the declaration, and the out-of-line method implementations. This
    one is the class ci while a `TOuter.Meth` header and body are being parsed
    (ParsingClassBodyCi is -1 there), so a bare nested-type name resolves
    through the owner in both. Saved/restored across ParseProcDecl, including
    its three early exits. }
  MethImplOwnerCi : Integer;
  { The THIRD range of source a nested declaration is reachable from: a
    QUALIFIED name written outside the owner entirely -- `var a: TOuter.TAlias`.
    Set to the owner's ci while ParseTypeKind resolves the member of a
    `TClass.TMember` spelling, -1 otherwise. Nested CLASSES and RECORDS never
    needed it because that path rewrites the name to the qualified one
    FindNestedType returns; an ALIAS has no such rewrite -- the qualifier is
    stripped and the bare name looked up -- so without this the owner-scoped
    row is invisible to the one spelling that names its owner explicitly.
    regression-test-core-test-record-nested-type-section }
  QualTypeOwnerCi : Integer;

  { Scratch filled by CPtrToArrShape (ir.inc): what a C pointer-to-array VALUE
    points at -- the element, the flat length, and the per-dim spans -- whether
    the description lives on a symbol or on a struct field. Callers copy what
    they need before parsing further, as with NDInfo* below.
    bug-c-a-struct-field-that-points-at-an-array-typedef-has-no-pointee-dims }
  CPAElemTk  : TTypeKind;
  CPAElemPteTk : Integer;   { the element's pointee type when the element is a pointer (SymPtrArrElemPteTk), else 0 }
  CPAElemRec : Integer;
  CPAArrLen  : Integer;
  CPANDims   : Integer;
  CPASpan    : array[0..MAX_ARR_DIMS-1] of Integer;

  { Scratch filled by NodeArrNDInfo for the multidim array a node references. }
  NDInfoNDims : Integer;
  NDInfoLo    : array[0..MAX_ARR_DIMS-1] of Integer;
  NDInfoSpan  : array[0..MAX_ARR_DIMS-1] of Integer;
  { ...and WHAT AN ELEMENT IS, which the spans alone never said. The function
    resolves the array through four arms -- ident, record field, and the two
    halves of a deref (the pointer SYMBOL, and the pointee's ArrType row) --
    and every caller that needed the element re-opened that same spelling
    question immediately afterwards, with its own AN_IDENT/AN_FIELD pair.
    Track C's CNodeArrayShape was literally that: a wrapper whose whole body
    was the second switch, run again. THREE SHIPPED C BUGS WERE ALL A MISSING
    FIELD HALF OF THAT SECOND SWITCH -- a struct field's partial index using
    the outer row stride, a multi-dim array field decaying with the element
    stride, and sizeof of a partial index answering the element rather than the
    row. One switch, filled where the symbol is already in hand.
    NDInfoElemSize IS 0 WHEN UNKNOWN AND THE ZERO IS LOAD-BEARING: the natural
    thing to write is TypeStorageSize(tyUnknown, REC_NONE), which is 4 -- the
    same 4 as sizeof(LongInt), so a caller could not tell a real answer from a
    blank one. Callers must test it. Same reason NDInfoElemRec starts REC_NONE
    rather than 0.
    refactor-p-nodearrndinfo-yields-spans-but-not-the-element }
  NDInfoElemTk   : Integer;   { TTypeKind ord of the element; Ord(tyUnknown) when the arm cannot say }
  NDInfoElemRec  : Integer;   { the element's record/class id, REC_NONE when it is not one }
  NDInfoElemSize : Integer;   { the element's storage size in bytes; 0 = NOT KNOWN, never a default }
  { THE FROZEN-STRING CAPACITY IS DELIBERATELY NOT A FOURTH COLUMN HERE, and
    the reason is this group's own subject. Two of the four arms can fill it
    (SymPtrElemStrCap on the pointer symbol, ArrTypeElemStrCap on the ArrType
    row) and two cannot: a plain array symbol and a record array field record
    their OWN cap (SymStrCap, RecFieldStrCap) and no column anywhere holds
    their ELEMENT's. A column two arms fill and two leave at zero is a
    PARTIALLY CONSULTED RECORD -- the exact shape whose staleness is
    indistinguishable from a defect in a neighbouring subsystem, and the one
    an absence-hunting grep cannot find, because every reader compiles and the
    two filled arms make the two blank ones look like arrays of plain strings.
    Add the two missing columns first, or ask DerefPtrArrayElem, which is
    honest about serving only the deref spelling. }
  NDIdxNode   : array[0..MAX_ARR_DIMS-1] of Integer; { parsed index exprs for a multidim ref }

  CurSelfClass : Integer;

  { > 0 while parsing the ELEMENT type of a `^`. A pointer alias may legitimately name
    a type that does not exist yet (`PNode = ^TNode;` before TNode) — that is what
    ResolvePendingPointerAliases fixes up afterwards, by name. So an unknown name is
    only tolerable HERE; everywhere else it is the silent-Integer trap
    (bug-pascal-unknown-type-silently-integer). }
  PtrElemDepth : Integer;
  PtrTargetPending : Boolean;   { the pointee ParseTypeKind just read is not declared yet }

  { Owning class of the method body being parsed, set even for a STATIC method
    (`class procedure`), which has no Self and so leaves CurSelfClass unset.
    Only class-level members — a `class var` — are reachable through it. }
  CurMethClass : Integer;
  { The VMT slot of the class method GenMakeStaticMethodCall is about to build a call for, or
    -1 when it is not virtual. A side channel rather than a parameter because the builder has
    several callers and only the UMeth index knows the slot; every caller sets it immediately
    before calling, and the builder consumes and clears it. }
  GenVirtSlot : Integer;

{ A kernel whose every entry goes through an in-program Linux-ABI translator
  (x86-64 only; the --os refusals in compiler.pas keep it there). }
function KernelTranslated: Boolean;
begin
  KernelTranslated := (TargetKernel = KERNEL_FREEBSD) or (TargetKernel = KERNEL_OPENBSD)
                      or (TargetKernel = KERNEL_NETBSD) or (TargetKernel = KERNEL_DRAGONFLY)
                      or (TargetKernel = KERNEL_MINIX) or (TargetKernel = KERNEL_WINDOWS);
end;

{ The translator's unit and entry proc, and the --os spelling for messages. }
function KernelAbiUnit: AnsiString;
begin
  if TargetKernel = KERNEL_OPENBSD then KernelAbiUnit := 'obsdabi'
  else if TargetKernel = KERNEL_NETBSD then KernelAbiUnit := 'nbsdabi'
  else if TargetKernel = KERNEL_DRAGONFLY then KernelAbiUnit := 'dfbsdabi'
  else if TargetKernel = KERNEL_MINIX then KernelAbiUnit := 'minixabi'
  else if TargetKernel = KERNEL_WINDOWS then KernelAbiUnit := 'winabi'
  else KernelAbiUnit := 'fbsdabi';
end;

function KernelAbiProc: AnsiString;
begin
  if TargetKernel = KERNEL_OPENBSD then KernelAbiProc := 'PXXObsdSyscall'
  else if TargetKernel = KERNEL_NETBSD then KernelAbiProc := 'PXXNbsdSyscall'
  else if TargetKernel = KERNEL_DRAGONFLY then KernelAbiProc := 'PXXDfbsdSyscall'
  else if TargetKernel = KERNEL_MINIX then KernelAbiProc := 'PXXMinixSyscall'
  else if TargetKernel = KERNEL_WINDOWS then KernelAbiProc := 'PXXWinSyscall'
  else KernelAbiProc := 'PXXFbsdSyscall';
end;

{ The segment-override byte of pxx's x86-64 TLS block: gs ($65) everywhere,
  because glibc owns fs -- except --os=openbsd, where userland cannot set the
  GS base at all (no sysarch for it) but __set_tcb sets FS, and a pxx
  OpenBSD binary links no libc to own it. The translator turns
  arch_prctl(ARCH_SET_GS) into __set_tcb, and every gs: access is emitted
  as fs: -- the assembler's `gs:` operands and the hand-written bytes alike. }
{ --os=openbsd --rtl-libc: the bytes ld.so reserves below fs for the pxx
  block (its PT_TLS memsz): the block plus the 16-byte rlimit scratch
  EmitTlsMainInstall uses past its end, 16-aligned so that the variant-II
  offset roundup(memsz, align) is exactly this. }
function TlsLibcSpan: Integer;
begin
  TlsLibcSpan := (TlsBlockSize + 16 + 15) and (not 15);
end;

{ --os=openbsd --target=aarch64 --rtl-libc: the pxx block's offset from
  tpidr_el0. OpenBSD/arm64 is TLS variant I: tpidr_el0 points to libc's
  2-word TCB {dtv, private} and the executable's PT_TLS (16-aligned) starts
  right after it, on every thread. obsdabi's OB_A64_TLS_OFF is the same. }
const
  TLS_A64_LIBC_OFF = 16;

{ What every TLS-segment displacement is shifted by: the block starts at
  fs - TlsLibcSpan under KernelLibc, at the segment base everywhere else. }
function TlsSegDispBias: Integer;
begin
  if KernelLibc then TlsSegDispBias := -TlsLibcSpan
  else TlsSegDispBias := 0;
end;

function TlsSegPrefix: Integer;
begin
  if (TargetKernel = KERNEL_OPENBSD) or (TargetKernel = KERNEL_NETBSD) then TlsSegPrefix := $64
  else TlsSegPrefix := $65;   { NetBSD: fs too -- setcontext restores the fs base (_mc_tlsbase) }
end;

{ --os=windows: no segment register can be pointed at the block (gs is the
  TEB, fs is not settable). The block is the executable's PE TLS data
  (pewriter.inc), which the loader allocates for every thread: the TEB's
  ThreadLocalStoragePointer (gs:[0x58]) names the per-thread array, and an
  executable's own index is 0 (winabi checks it at startup). So the block's
  address is two loads (EmitTlsSelfLoad) and a slot a third, where Linux
  needs one. A `gs:` operand in the text assembler is refused there. }
function TlsViaTeb: Boolean;
begin
  TlsViaTeb := TargetKernel = KERNEL_WINDOWS;
end;

{ The platform THIS compiler binary was built for: what a compile targets
  when no --target / --os says otherwise ("native mode"), and what
  --version reports. Decided by the defines the build of the compiler had,
  so a compiler built with --os=windows makes Windows programs by default
  and one built with --target=aarch64 makes aarch64 ones. The Linux x86-64
  build (and an FPC-built seed) answers what it always did. }
function NativeArch: Integer;
begin
{$ifdef CPUAARCH64}
  NativeArch := TARGET_AARCH64;
{$else}
{$ifdef CPUI386}
  NativeArch := TARGET_I386;
{$else}
{$ifdef CPUARM}
  NativeArch := TARGET_ARM32;
{$else}
  NativeArch := TARGET_X86_64;
{$endif}
{$endif}
{$endif}
end;

function NativeKernel: Integer;
begin
  NativeKernel := KERNEL_LINUX;
{$ifdef PXX_OS_WINDOWS}
  NativeKernel := KERNEL_WINDOWS;
{$endif}
{$ifdef PXX_OS_FREEBSD}
  NativeKernel := KERNEL_FREEBSD;
{$endif}
{$ifdef PXX_OS_NETBSD}
  NativeKernel := KERNEL_NETBSD;
{$endif}
{$ifdef PXX_OS_OPENBSD}
  NativeKernel := KERNEL_OPENBSD;
{$endif}
{$ifdef PXX_OS_DRAGONFLY}
  NativeKernel := KERNEL_DRAGONFLY;
{$endif}
{$ifdef PXX_OS_MINIX}
  NativeKernel := KERNEL_MINIX;
{$endif}
end;

function ArchName(a: Integer): AnsiString;
begin
  if a = TARGET_I386 then ArchName := 'i386'
  else if a = TARGET_AARCH64 then ArchName := 'aarch64'
  else if a = TARGET_ARM32 then ArchName := 'arm32'
  else ArchName := 'x86-64';
end;

function KernelOsNameOf(k: Integer): AnsiString;
begin
  if k = KERNEL_OPENBSD then KernelOsNameOf := 'openbsd'
  else if k = KERNEL_NETBSD then KernelOsNameOf := 'netbsd'
  else if k = KERNEL_DRAGONFLY then KernelOsNameOf := 'dragonfly'
  else if k = KERNEL_MINIX then KernelOsNameOf := 'minix'
  else if k = KERNEL_WINDOWS then KernelOsNameOf := 'nt'
  else if k = KERNEL_FREEBSD then KernelOsNameOf := 'freebsd'
  else KernelOsNameOf := 'linux';
end;

function KernelOsName: AnsiString;
begin
  KernelOsName := KernelOsNameOf(TargetKernel);
end;

{$ifdef FPC}
function sysopen(const path: AnsiString; flags: Integer): Integer;
begin
  Result := fpOpen(path, flags, &644);
end;

function syswrite(fd: Integer; const buf; count: Integer): Integer;
begin
  Result := fpWrite(fd, buf, count);
end;

function sysread(fd: Integer; var buf; count: Integer): Integer;
begin
  Result := fpRead(fd, buf, count);
  if Result < 0 then
    writeln('fpRead fd=', fd, ' count=', count, ' failed with errno=', fpGetErrno);
end;

function sysclose(fd: Integer): Integer;
begin
  Result := fpClose(fd);
end;

procedure sysfchmod(fd: Integer; mode: Integer);
begin
  fpChmod(AssignPath, mode);
end;
{$endif}

{ ===== PXXDBG — compiler-side debug topics ==================================

    PXXDBG=locals ./compiler/pascal26 prog.py out
    PXXDBG=help   ./compiler/pascal26 prog.py out     (lists the topics)

  Why this exists: until now there was NO GetEnv anywhere in the compiler, so
  every parser/typing probe cost edit-source + a ~90s self-compile + remember
  to strip it. That round trip is how a wrong root-cause premise ended up
  recorded in bug-nilpy-slice-of-variant-local-returned-is-unusable: the cheap
  move was to reason instead of measure. Both topics below are probes that were
  hand-patched in during that hunt.

  sysopen/sysread/sysclose are compiler INTRINSICS (tkSysOpen &c), so one
  implementation serves the FPC-bootstrap and self-hosted builds alike.

  Matching is on comma-separated TOKENS, not a raw substring: a substring test
  would make `locals` silently match a future `modulelocals`, which is the same
  class of surprise this project keeps paying for. `all` enables everything.

  Off by default and read once — with PXXDBG unset the compiler is
  byte-identical, which the self-host fixedpoint gate would catch anyway. }
var
  PxxDbgTopics : AnsiString;
  PxxDbgLoaded : Boolean;
  { a.casebind's and a.casedup's decisions, cached — see DbgCaseBindMaybe and
    DbgCaseDupMaybe in symtab.inc. 0 is "not asked yet" because a Pascal global
    starts at zero, and neither FindSym nor SymHashInsert may pay a topic-string
    parse per call; 1 is asked-and-off. }
  DbgCaseBindMode : Integer;
  DbgCaseDupMode : Integer;
  { a.casebind's population, so a SILENT channel can say WHICH silent it is:
    0 of 0 and 0 of 4127 are different answers and both print as no lines.
    Counted only while the channel is on. }
  DbgCaseBindSeen, DbgCaseBindFold, DbgCaseBindMoved : Integer;
  { a.wholearr — the population of a NARROWING that has not been landed yet.
    A whole-array assignment destination is never type-checked (the funnel bails
    because an array's TypeKind IS its element's kind), so `sa := s` on an
    array of AnsiString compiles and SIGSEGVs. The refusal is easy; the reason
    it is a ticket and not a commit is that nobody has enumerated the programs
    the refusal would start rejecting. This channel reports every whole-array
    destination and whether the candidate rule would keep it, so the census can
    be taken with a COMMITTED compiler.
    Same 0/1/2 convention as the two above: 0 is not-asked-yet, 1 is
    asked-and-off, so an unset PXXDBG costs one integer compare per AN_ASSIGN. }
  DbgWholeArrMode : Integer;
  { seen = whole-array destinations; keep = the candidate rule accepts the RHS;
    refuse = the candidate rule would REFUSE it. refuse is the narrowing's cost
    and it is the only number this channel exists to produce. }
  { a.datamap — where the DATA SEGMENT's bytes went, by category.

    WHY IT EXISTS: an ESP image's SRAM is `.data` + `.bss`, and neither carries
    OBJECT symbols in our objects, so `readelf` sees two anonymous lumps and
    can attribute nothing. The read-only-segment ticket's REMAINING list (NilPy
    VMTs, prop/method arrays, IMTs, dispatch tables, float constants) is
    blocked on exactly this: "each after its own never-written measurement",
    and nothing could take the measurement.

    ACCOUNTED REGARDLESS OF RoRttiWanted, which is the point. On ESP
    (`--emit-obj`) RoRttiWanted is FALSE by design — an ISR reads a VMT through
    an instance with the flash cache off — so the RoRangeAdd calls do not run
    and a census keyed on them would report zero for the very structures being
    priced. These counters ask "how big is it", never "was it marked".

    UNATTRIBUTED IS PRINTED AND IS THE USEFUL ROW: it is DataLen minus what the
    noted sites claim, i.e. the part of the segment no category has named yet.
    A census whose categories sum to the total is a census that has stopped
    being able to surprise you. }
  DataMapLit, DataMapRttiHdr, DataMapRttiArr, DataMapVmt : Int64;
  DmPrinted : array[0..15] of Integer;   { a.datamap's already-printed BSS rows }
  DbgWholeArrSeen, DbgWholeArrKeep, DbgWholeArrRefuse : Integer;

{ ===== a.derefwalk — arm census for ResolveDerefShapeAt ====================

  Which ARM of the deref walk answered, per compile, under PXXDBG=a.derefwalk.
  It exists for one decision: whether the two NodePtrElem fallbacks inside
  ResolveDerefShapeAt still answer anything the ten typed arms do not, i.e.
  whether NodePtrElem can be collapsed into the walk it is only reached from
  (refactor-a-collapse-nodeptrelem-into-the-deref-walk).

  Counting rather than reasoning because the previous attempt at this question
  measured NO CHANGE twice and the instrument, not the hypothesis, was what was
  wrong. A zero here is only worth something beside the arms-DISABLED control
  build, which is the positive control: it must make these same counters fire.
  A counter that has never been seen nonzero is not evidence of absence. }
  DwElseHits   : Int64;   { the final `else` — no arm claimed the node kind }
  DwElseAns    : Int64;   { …of those, how many NodePtrElem actually answered }
  DwBackHits   : Int64;   { the `tk = tyUnknown` backstop — an arm claimed it and gave up }
  DwBackAns    : Int64;   { …of those, how many NodePtrElem actually answered }
  DwTotalCalls : Int64;   { every entry to the walk, so the hits have a denominator }
  DwArmsOff    : Boolean; { PXXDBG=a.derefwalk:noarms — the positive control (see DwDispatchKind) }

{ The process environment, read ONCE from /proc/self/environ and kept as the
  raw NUL-separated block. sysopen/sysread/sysclose are compiler INTRINSICS, so
  this serves the FPC-bootstrap and self-hosted builds alike and needs no PAL
  entry point. One owner: PXXDBG, PXX_HOME and PXX_LIBPATH all read through
  PxxGetEnv rather than each hand-rolling the same scan. }
  PxxEnvBlock  : AnsiString;
  PxxEnvLoaded : Boolean;

{ ===== pxx.cfg — tier 3 of the search-path order ===========================

  Tiers, highest first: CLI flags (-Fu/-I) > env (PXX_HOME/PXX_LIBPATH) >
  pxx.cfg > the defaults guessed from the binary's own directory. `pxx --where`
  prints all four as resolved, which is the only way any of this is debuggable.

  ONE file wins — the first found of $PXX_CONFIG, ./pxx.cfg,
  $HOME/.config/pxx/pxx.cfg, <ExeDir>pxx.cfg — rather than a merge across all
  four. A merge means the answer to "where did this path come from" is "several
  places, in an order you have to know", and this project has paid for that shape
  before (feature-dynamic-include-paths-config).

  Deliberately PATHS ONLY for now: `home`, `unitpath`, `incpath`. Defines, undefs
  and dialect mode belong to the per-directory library manifest slice of the same
  ticket, where they are scoped to a library's own tree — a GLOBAL define switch
  is the viral-leak shape that slice exists to avoid, and shipping it here first
  would make the scoped version a migration instead of a design. }
{ /etc/ld.so.cache, read once and kept raw. The self-hosted compiler has no
  execve, so pkg-config and ldconfig are not reachable — but the answer they
  would give is sitting in a file the loader itself uses, and reading a file we
  can do. See feature-dynamic-soname-discovery. }
  LdCacheLoaded : Boolean;
  LdCacheBody   : AnsiString;

{ ---- one directory scanner's output (PxxListDir, elfwriter.inc) ----------
  A single global result buffer rather than a returned array: the two callers
  are the case-insensitive path fallback and `--list-libraries`, neither
  re-entrant and neither on a hot path. DirEntTruncated is not decoration — a
  scan that silently stopped at the cap would make a MISSING unit look like a
  case mismatch, so the fallback refuses to answer when it is set. }
  DirEntNames     : array[0..MAX_DIRENT-1] of AnsiString;
  DirEntCount     : Integer;
  DirEntTruncated : Boolean;
  { What ResolveCaseInsensitivePath has listed already: every unit name that is
    not found asks every search directory. Names joined by '/', '' = truncated.
    bug-a-a-missing-unit-lists-every-search-directory-again }
  DirSeenPath  : array[0..MAX_DIR_SEEN-1] of AnsiString;
  DirSeenNames : array[0..MAX_DIR_SEEN-1] of AnsiString;
  DirSeenCount : Integer;

  { The host system `<>` fallback search list — see BuildCSysIncludeDirs. }
  CSysIncludeDirs  : array[0..MAX_C_SYS_INCLUDE_DIRS-1] of AnsiString;
  CSysIncludeCount : Integer;
  CSysIncludeBuilt : Boolean;

  PxxCfgLoaded    : Boolean;
  PxxCfgPath      : AnsiString;   { the file in effect, '' when none was found }
  PxxCfgHome      : AnsiString;   { `home <dir>` — a config-file PXX_HOME }
  PxxCfgUnitPaths : array[0..MAX_PAS_UNIT_DIRS-1] of AnsiString;
  PxxCfgUnitCount : Integer;
  PxxCfgIncPaths  : array[0..MAX_C_INCLUDE_DIRS-1] of AnsiString;
  PxxCfgIncCount  : Integer;

{ ===== pxxlib.cfg — the PER-LIBRARY manifest ==============================

  A build profile that applies ONLY to units under one directory tree: defines,
  undefs and dialect mode for a third-party library, without CLI flags at every
  invocation and without editing the library's source.

  The scope follows the unit BEING COMPILED (its own directory), never the
  caller, which is what makes cross-`uses` clean by construction: a library unit
  and our own code each compile under their own directory's manifest, and
  sibling libraries never see each other's defines.

  **This is a safety mechanism before it is a convenience.** `PasApplyMimicDefines`
  (lexer.inc) carries the rule "NEVER call during a self-build — the compiler's
  own {$ifdef FPC} means real FPC, not PXX", a landmine enforced by remembering.
  A manifest under external/synapse/** cannot reach compiler/**, so the hazard
  stops being REACHABLE rather than stopping being stepped on.

  Nearest ancestor wins, and the walk stops before the current working directory:
  a relative unit path resolves upward through its own components and no further,
  so a stray pxxlib.cfg in whatever directory pxx happens to be invoked from
  cannot silently redefine somebody's build.

  The cache is keyed on the directory ASKED ABOUT, not on the manifest found —
  the miss is the common case (every RTL unit, every user unit) and it is the one
  worth not re-walking. }
  PxxLibCacheDir  : array[0..MAX_PXXLIB_CACHE-1] of AnsiString;
  PxxLibCacheMan  : array[0..MAX_PXXLIB_CACHE-1] of AnsiString;  { '' = no manifest above it }
  PxxLibCacheCount: Integer;

{ ===== `unitalias` — Delphi dotted unit-scope names ==========================

  `uses System.Classes` names the unit our tree calls `classes`. Delphi resolves
  the dotted spelling through unit SCOPE NAMES; fpc 3.2.2 does not (measured:
  `Can't find unit System.SysUtils`, and neither -Ua nor -FN helps), so this is
  reach into the Delphi half of the real-world corpus rather than FPC parity.

  A row is `unitalias System.Classes=classes` in a pxxlib.cfg, and it is
  DELIBERATELY AN EXPLICIT TABLE rather than "strip any dotted prefix". Stripping
  would silently merge two units a Delphi program keeps apart, and the symptom
  would be a wrong unit rather than a diagnostic — the failure shape this repo
  is least able to see. The table also documents, per corpus target, exactly
  which mappings that target needed.

  SCOPED BY THE MANIFEST THAT DECLARED IT, not globally: a row is honoured only
  while resolving a `uses` written in a unit whose own nearest manifest is that
  same file. That is the same rule the define/undef/mode directives already
  follow — the scope follows the unit being compiled — and it needs no unwind,
  because the manifest path is stored alongside the row instead of the table
  being saved and restored per unit. Two vendored libraries can therefore map
  the same dotted name to different units without seeing each other's answer.

  A row is registered once. PxxLibApply runs per unit, so the same manifest is
  re-read many times and a duplicate row is a no-op rather than a leak. }
  PxxUnitAliasMan  : array[0..MAX_UNIT_ALIAS-1] of AnsiString;  { manifest that declared it }
  PxxUnitAliasFrom : array[0..MAX_UNIT_ALIAS-1] of AnsiString;  { lowercased dotted spelling }
  PxxUnitAliasTo   : array[0..MAX_UNIT_ALIAS-1] of AnsiString;  { the unit name to resolve }
  PxxUnitAliasCount: Integer;

{ PXXDBG=help. Deliberately does NOT enumerate the topics: a list duplicated in
  source drifts from the real probes, and a drifted list is worse than none.
  devdocs/dev/debug-switches.md is the authority. }
{ ---- the capability accessors. Ask these, never the chip name. ----------

  Every row is a documented hardware fact:

    chip      ISA          cores  atomic primitive
    esp32     Xtensa LX6     2     S32C1I
    esp32s2   Xtensa LX7     1     S32C1I
    esp32s3   Xtensa LX7     2     S32C1I
    esp32c2   RV32IMC        1     none in ISA -> interrupt mask
    esp32c3   RV32IMC        1     none in ISA -> interrupt mask
    esp32c6   RV32IMAC       1     AMO / LR-SC
    esp32h2   RV32IMAC       1     AMO / LR-SC
    esp32p4   RV32IMAFC      2     AMO / LR-SC

  Note there is no "no atomic ISA AND 2 cores" row: that combination would have
  no correct primitive at all (masking interrupts does not stop the other core,
  and a spinlock needs an atomic to build on), and no ESP part is in it. The
  table is what makes that provable rather than assumed. }

function SocName(soc: Integer): AnsiString;
begin
  case soc of
    SOC_ESP32:   SocName := 'esp32';
    SOC_ESP32S2: SocName := 'esp32s2';
    SOC_ESP32S3: SocName := 'esp32s3';
    SOC_ESP32C2: SocName := 'esp32c2';
    SOC_ESP32C3: SocName := 'esp32c3';
    SOC_ESP32C6: SocName := 'esp32c6';
    SOC_ESP32H2: SocName := 'esp32h2';
    SOC_ESP32P4: SocName := 'esp32p4';
  else
    SocName := '';
  end;
end;

function TargetArchName(arch: Integer): AnsiString;
{ The spelling `--target=` accepts, so a diagnostic can name the target the user
  actually typed. Exists because one did not: the external-symbol refusal in
  elfwriter.inc said "target esp32" for BOTH xtensa and riscv32, and hosted
  riscv32 Linux is a first-class target with its own qemu rows in the suite, not
  the ESP32-C3 profile's spelling. A user who typed `--target=riscv32` was told
  about a chip they were not targeting.
  bug-a-a-riscv32-diagnostic-names-the-wrong-target }
begin
  case arch of
    TARGET_X86_64:  TargetArchName := 'x86-64';
    TARGET_I386:    TargetArchName := 'i386';
    TARGET_AARCH64: TargetArchName := 'aarch64';
    TARGET_ARM32:   TargetArchName := 'arm32';
    TARGET_XTENSA:  TargetArchName := 'xtensa';
    TARGET_RISCV32: TargetArchName := 'riscv32';
    TARGET_WASM32:  TargetArchName := 'wasm32';
  else
    TargetArchName := '<unknown target>';
  end;
end;

function TargetHasObjectWriter(arch: Integer): Boolean;
{ The ONE statement of which targets `--emit-obj` can write an object for.
  compiler.pas's dispatch tests THIS, and the refusal text is built from it by
  EmitObjTargetList, so a diagnostic naming a target set cannot drift from the
  set the dispatch enforces.

  It drifted twice in two days when the two were written separately: the
  message said "only xtensa/riscv32" while x86-64 had had a writer for hours
  (bug-a-the-emit-obj-refusal-names-a-target-set-that-excludes-x86-64), was
  hand-corrected to name x86-64 -- and was false again the same day, because
  i386 got writeELFRel386General while the sentence still said "i386, arm32 and
  aarch64 have no object writer". Measured, not read: `--emit-obj --target=i386`
  exits 0 and writes an object while that message claims it cannot.

  Adding a writer means changing this function, and the diagnostic follows. }
begin
  TargetHasObjectWriter :=
    (arch = TARGET_X86_64) or (arch = TARGET_I386) or
    (arch = TARGET_XTENSA) or (arch = TARGET_RISCV32) or
    (arch = TARGET_AARCH64) or (arch = TARGET_ARM32);
end;

function EmitObjTargetList: AnsiString;
{ The supported set, spelled the way `--target=` accepts it, ENUMERATED through
  TargetHasObjectWriter rather than written out beside it. A hand-written list
  is a second statement of the set and is the one that goes stale. }
var
  a: Integer;
begin
  { Result, not the bare own name. Reading `EmitObjTargetList` to accumulate is
    legal and works, and it warns on every build -- three times, in the build
    log every other lane reads. }
  Result := '';
  for a := 0 to TARGET_LAST do
    if TargetHasObjectWriter(a) then
    begin
      if Result <> '' then
        Result := Result + ', ';
      Result := Result + TargetArchName(a);
    end;
end;

function TargetDisplayName: AnsiString;
{ …and the SoC name when one is selected, since `--target=esp32c6` implies the
  ISA and the chip is the more useful half to hear back. Falls back to the ISA
  spelling on a hosted target.

  Result, not the bare own name, and the READ on the fallback test is the
  load-bearing one -- `if TargetDisplayName = ''` is a recursive CALL to FPC and
  a result-read to us, so the seed build and the self-host build disagree about
  what this line MEANS. TWELVE LINES ABOVE, EmitObjTargetList carries the same
  note for the same reason: that fix was written here, in this file, and did not
  look down. Two instances, one screen apart, and only one was repaired. }
begin
  Result := '';
  if SocExplicit then Result := SocName(TargetSoc);
  if Result = '' then
    Result := TargetArchName(TargetArch);
end;

function SocFromName(const nm: AnsiString): Integer;
{ IDF's own spelling, exactly. SOC_NONE when it is not an ESP chip name. }
var i: Integer;
begin
  SocFromName := SOC_NONE;
  for i := 1 to SOC_LAST do
    if SocName(i) = nm then
    begin
      SocFromName := i;
      Exit;
    end;
end;

function SocIsXtensa(soc: Integer): Boolean;
begin
  SocIsXtensa := (soc = SOC_ESP32) or (soc = SOC_ESP32S2) or (soc = SOC_ESP32S3);
end;

function SocCoreCount(soc: Integer): Integer;
{ 2 only for the dual-core parts. This is what decides whether masking
  interrupts is a SUFFICIENT atomic: on one core it is, on two it is not. }
begin
  if (soc = SOC_ESP32) or (soc = SOC_ESP32S3) or (soc = SOC_ESP32P4) then
    SocCoreCount := 2
  else
    SocCoreCount := 1;
end;

function SocHasAtomicISA(soc: Integer): Boolean;
{ True when the core can do a read-modify-write in hardware: every Xtensa
  LX6/LX7 part via S32C1I (+SCOMPARE1), and the RISC-V parts that carry the `A`
  extension. NOT the C3/C2 — those are RV32IMC, no `A`, which is why
  `compiler/rv32enc.inc` has no AMO or LR/SC encoders to emit. }
begin
  { NOT the ESP32-S2 either, which this said until 2026-09-24: its core config
    (IDF's esp32s2 core-isa.h) has XCHAL_HAVE_S32C1I = 0, so S32C1I and the
    ATOMCTL write are illegal instructions there -- a silent wrong build, not a
    refusal, the moment a program used an atomic (the scheduler does). The
    esp32 and esp32s3 configs have it = 1. }
  SocHasAtomicISA := (SocIsXtensa(soc) and (soc <> SOC_ESP32S2)) or
                     (soc = SOC_ESP32C6) or (soc = SOC_ESP32H2) or
                     (soc = SOC_ESP32P4);
end;

function SocNilPyArenaSize(soc: Integer): Integer;
{ How much SRAM a bare-metal program may keep as its NilPy heap arena.

  A CAPABILITY and not a constant, per this table's own rule, even though every
  part answers the same today -- because the thing it is really derived from is
  the SRAM region between SocIramBase(soc) and the stack top, and that is
  uniform today only because ESP_BARE_STACK_TOP is. That constant documents
  itself as valid for C3 and S3 and is used for all six, so the moment a part
  with a different map is measured, the divergence belongs HERE rather than in
  a seventh top-level constant.

  THIS IS NOT THE 64 KiB IN A BARE PASCAL IMAGE'S BSS, AND THE NAME IS WHY
  SOMEONE ALREADY THOUGHT IT WAS. Reached only inside `if withHeapArena`
  (frontend_prologue.inc), whose sole True caller is pyparser.inc -- so it is
  ZERO for Pascal and C, and changing it moves nothing in a Pascal build.
  Measured 2026-09-18 by differential: halving THIS left a bare Pascal hello's
  bss at 70,936 unchanged, while halving HEAP_ARENA in
  compiler/builtin/builtinheap.pas moved it to 38,168. **The 64 KiB a bare
  Pascal program carries is that one -- the RTL's `EspArena` buffer -- not this
  one.** Two things called "the arena", both 64 KiB, and a grep reaches this
  one first. elfwriter.inc:1758 already carried a warning against exactly this
  confusion and it did not help, because a warning cannot reach a reader who
  never gets to it.

  THE SIZING ARGUMENT BELOW IS PRICED AGAINST QEMU'S MAP, NOT A CHIP'S, and
  that is recorded rather than silently fixed because the conclusion happens to
  survive. "64 KiB against a 256 KiB region (C3: 0x40380000..0x403C0000)
  leaves the image, its data and the stack the remaining three quarters" -- the
  256 KiB is the bare profile's region, and defs.inc's own SRAM-map comment
  says that single RWX region is how *qemu* models the C3. A real C3 has
  ~400 KB of SRAM, and under IDF 340,124 B of it is free after IDF's own cost
  (measured 2026-09-18, measure-what-idf-itself-costs-in-sram-on-a-c3). So the
  true fraction is ~16%, not 25% -- the default is more conservative than its
  own justification claimed, not less. **Re-derived, unchanged.**

  It is also not a guess that has to be right, though the guard is narrower
  than it reads: CheckBareImageFitsSram refuses the build if the image plus
  this arena plus a minimum stack does not fit, so being wrong about FIT is a
  compile-time error. It does NOT bound heap ADEQUACY -- an arena that fits and
  is too small for the program is not a compile-time error, and on bare that
  used to be a silent hang until PXXHeapExhausted learned to write the UART
  (builtinheap.pas, 2026-09-18). }
begin
  SocNilPyArenaSize := 64 * 1024;
end;

function SocIramBase(soc: Integer): Int64;
{ Bare-metal load org. Was two constants selected by ISA; the chip owns it now.
  C3: SRAM_IRAM_START(0x4037C000) + ICACHE(0x4000). S3: SRAM_DIRAM_I_START. }
begin
  if SocIsXtensa(soc) then SocIramBase := ESP_BARE_IRAM_BASE_XT
  else SocIramBase := ESP_BARE_IRAM_BASE;
end;

procedure PxxDbgHelp;
begin
  WriteLn('PXXDBG: comma-separated topics, `<lane>.*` for a whole lane, or `all`.');
  WriteLn('Topics are listed in devdocs/dev/debug-switches.md');
end;

procedure PxxEnvLoad;
var buf: array[0..16383] of Byte; fd, n, i: Integer; pth: AnsiString;
begin
  if PxxEnvLoaded then Exit;
  PxxEnvLoaded := True;
  PxxEnvBlock := '';
  pth := '/proc/self/environ';   { sysopen takes a string VAR, not a literal }
  fd := sysopen(pth, 0);
  if fd < 0 then Exit;
  { to the end, not one 16 KiB read: a variable past the first 16 KiB of a
    big environment (a CI job's, a build's with long PATHs) was not seen, so
    PXX_HOME set there was silently ignored.
    feature-compiler-finds-pxx-home-without-argv0 }
  repeat
    n := sysread(fd, buf, SizeOf(buf));
    for i := 0 to n - 1 do PxxEnvBlock := PxxEnvBlock + Chr(buf[i]);
  until n <= 0;
  sysclose(fd);                  { statement form, like elfwriter's LoadFile }
end;

{ One NAME=VALUE lookup over that block. Returns '' for absent AND for empty —
  every caller here treats "set to nothing" as "not set", which is what a user
  clearing a variable means. }
function PxxGetEnv(const name: AnsiString): AnsiString;
var i, j, k, n, nlen: Integer; ok: Boolean; val: AnsiString;
begin
  PxxGetEnv := '';
  PxxEnvLoad;
  n := Length(PxxEnvBlock);
  nlen := Length(name);
  if (n = 0) or (nlen = 0) then Exit;
  i := 1;
  while i <= n do
  begin
    j := i;
    while (j <= n) and (PxxEnvBlock[j] <> Chr(0)) do Inc(j);
    { does this record read NAME=... ? }
    if j - i > nlen then
    begin
      ok := PxxEnvBlock[i + nlen] = '=';
      k := 1;
      while ok and (k <= nlen) do
      begin
        if PxxEnvBlock[i + k - 1] <> name[k] then ok := False;
        Inc(k);
      end;
      if ok then
      begin
        val := '';
        for k := i + nlen + 1 to j - 1 do val := val + PxxEnvBlock[k];
        PxxGetEnv := val;
        Exit;
      end;
    end;
    i := j + 1;
  end;
end;

{ A whole small file through the same intrinsics PxxEnvLoad uses. 16 KB is the
  cap on purpose: this reads CONFIG, and a pxx.cfg that does not fit in 16 KB is
  a bug in the config, not a limit worth engineering around. Returns False for
  "not there", which is the normal case for every candidate but one. }
function PxxReadSmallFile(const path: AnsiString; var dst: AnsiString): Boolean;
var buf: array[0..16383] of Byte; fd, n, i: Integer; pth: AnsiString;
begin
  PxxReadSmallFile := False;
  dst := '';
  if Length(path) = 0 then Exit;
  pth := path;                   { sysopen takes a string VAR, not a literal }
  fd := sysopen(pth, 0);
  if fd < 0 then Exit;
  n := sysread(fd, buf, SizeOf(buf));
  sysclose(fd);
  if n < 0 then n := 0;
  for i := 0 to n - 1 do dst := dst + Chr(buf[i]);
  PxxReadSmallFile := True;      { an EMPTY pxx.cfg still counts as "in effect" }
end;

{ `directive argument` per line, '#' or ';' to end of line is a comment, blank
  lines ignored. An unknown directive WARNS rather than dying: a config file is
  read by a binary the user did not build, so a newer file meeting an older pxx
  must still compile — but it must not do so in silence, which is how a typo'd
  `unitpaths` costs an afternoon. }
procedure PxxCfgApplyLine(const line: AnsiString; lineNo: Integer);
var i, n: Integer; word_, arg: AnsiString;
begin
  n := Length(line);
  i := 1;
  while (i <= n) and ((line[i] = ' ') or (line[i] = Chr(9))) do Inc(i);
  if (i > n) or (line[i] = '#') or (line[i] = ';') then Exit;
  word_ := '';
  while (i <= n) and (line[i] <> ' ') and (line[i] <> Chr(9)) do
  begin
    word_ := word_ + line[i];
    Inc(i);
  end;
  while (i <= n) and ((line[i] = ' ') or (line[i] = Chr(9))) do Inc(i);
  arg := '';
  while (i <= n) and (line[i] <> '#') and (line[i] <> ';') do
  begin
    arg := arg + line[i];
    Inc(i);
  end;
  { trailing whitespace off the argument }
  while (Length(arg) > 0) and ((arg[Length(arg)] = ' ') or (arg[Length(arg)] = Chr(9))) do
    arg := Copy(arg, 1, Length(arg) - 1);
  if Length(arg) = 0 then
  begin
    WriteLn(PxxCfgPath, ':', lineNo, ': warning: `', word_, '` needs an argument — ignored');
    Exit;
  end;
  if arg[Length(arg)] <> '/' then arg := arg + '/';
  if word_ = 'home' then
    PxxCfgHome := arg
  else if word_ = 'unitpath' then
  begin
    if PxxCfgUnitCount < MAX_PAS_UNIT_DIRS then
    begin
      PxxCfgUnitPaths[PxxCfgUnitCount] := arg;
      Inc(PxxCfgUnitCount);
    end;
  end
  else if word_ = 'incpath' then
  begin
    if PxxCfgIncCount < MAX_C_INCLUDE_DIRS then
    begin
      PxxCfgIncPaths[PxxCfgIncCount] := arg;
      Inc(PxxCfgIncCount);
    end;
  end
  else
    WriteLn(PxxCfgPath, ':', lineNo, ': warning: unknown directive `', word_,
            '` — this pxx knows home/unitpath/incpath');
end;

procedure PxxCfgLoad;
var body, line, cand: AnsiString; i, n, lineNo: Integer; got: Boolean;
begin
  if PxxCfgLoaded then Exit;
  PxxCfgLoaded := True;
  PxxCfgPath := '';
  PxxCfgHome := '';
  PxxCfgUnitCount := 0;
  PxxCfgIncCount := 0;
  { First found wins — see the header note on why this is not a merge. }
  cand := PxxGetEnv('PXX_CONFIG');
  got := False;
  if Length(cand) > 0 then
  begin
    got := PxxReadSmallFile(cand, body);
    { A named file that is not there is a TYPO, not a fallback. Falling through
      to ./pxx.cfg silently would answer a question the user did not ask, and
      the wrong config file is the hardest kind of wrong to see. }
    if not got then
      WriteLn('warning: PXX_CONFIG names ', cand,
              ', which cannot be read — searching the default candidates instead');
  end;
  if not got then
  begin
    cand := 'pxx.cfg';
    got := PxxReadSmallFile(cand, body);
  end;
  if not got then
  begin
    cand := PxxGetEnv('HOME');
    if Length(cand) > 0 then
    begin
      if cand[Length(cand)] <> '/' then cand := cand + '/';
      cand := cand + '.config/pxx/pxx.cfg';
      got := PxxReadSmallFile(cand, body);
    end;
  end;
  if (not got) and (Length(ExeDir) > 0) then
  begin
    cand := ExeDir + 'pxx.cfg';
    got := PxxReadSmallFile(cand, body);
  end;
  if not got then Exit;
  PxxCfgPath := cand;
  n := Length(body);
  line := '';
  lineNo := 1;
  for i := 1 to n do
  begin
    if body[i] = Chr(10) then
    begin
      PxxCfgApplyLine(line, lineNo);
      line := '';
      Inc(lineNo);
    end
    else if body[i] <> Chr(13) then
      line := line + body[i];
  end;
  if Length(line) > 0 then PxxCfgApplyLine(line, lineNo);
end;

procedure PxxDbgLoad;
begin
  if PxxDbgLoaded then Exit;
  PxxDbgLoaded := True;
  PxxDbgTopics := PxxGetEnv('PXXDBG');
  if PxxDbgTopics = 'help' then PxxDbgHelp;
end;

{ The ARGUMENT of a parameterised topic: PxxDbgArg('a.ir') returns 'foo' for
  PXXDBG=a.ir:foo, '*' for a.ir:*, and '' when the topic is absent. Lets a topic
  name one routine instead of dumping every body in the program — the whole
  point of `--dump-ir <proc>` over `--dump-ir`. }
function PxxDbgArg(const prefix: AnsiString): AnsiString;
var i, start, plen: Integer; cur: AnsiString;
begin
  PxxDbgArg := '';
  PxxDbgLoad;
  if PxxDbgTopics = '' then Exit;
  plen := Length(prefix);
  start := 1;
  for i := 1 to Length(PxxDbgTopics) + 1 do
    if (i > Length(PxxDbgTopics)) or (PxxDbgTopics[i] = ',') then
    begin
      cur := Copy(PxxDbgTopics, start, i - start);
      if (Length(cur) > plen + 1) and (Copy(cur, 1, plen) = prefix) and
         (cur[plen + 1] = ':') then
      begin
        PxxDbgArg := Copy(cur, plen + 2, Length(cur) - plen - 1);
        Exit;
      end;
      start := i + 1;
    end;
end;

function PxxDbgEnabled(const topic: AnsiString): Boolean;
var i, start: Integer; cur: AnsiString;
begin
  PxxDbgEnabled := False;
  PxxDbgLoad;
  if PxxDbgTopics = '' then Exit;
  start := 1;
  for i := 1 to Length(PxxDbgTopics) + 1 do
    if (i > Length(PxxDbgTopics)) or (PxxDbgTopics[i] = ',') then
    begin
      cur := Copy(PxxDbgTopics, start, i - start);
      { exact topic, the catch-all, or a LANE wildcard `n.*` matching n.<x>.
        Namespaced by owning lane so a frontend can add a probe without
        colliding with another's — see debug-switches.md. }
      if (cur = topic) or (cur = 'all') then
      begin
        PxxDbgEnabled := True;
        Exit;
      end;
      if (Length(cur) > 2) and (cur[Length(cur)] = '*') and
         (cur[Length(cur) - 1] = '.') and
         (Copy(topic, 1, Length(cur) - 1) = Copy(cur, 1, Length(cur) - 1)) then
      begin
        PxxDbgEnabled := True;
        Exit;
      end;
      start := i + 1;
    end;
end;

function IntToTokenKind(val: Integer): TTokenKind;
begin
  {$ifdef FPC}
  Result := TTokenKind(val);
  {$else}
  Result := val;
  {$endif}
end;

function IntToTypeKind(val: Integer): TTypeKind;
begin
  {$ifdef FPC}
  Result := TTypeKind(val);
  {$else}
  Result := val;
  {$endif}
end;

{ The SPELLING of a TTypeKind, for diagnostics only. Beside IntToTypeKind
  because they are the same concern -- the two directions across the one enum --
  and keeping them together is why this is not a third partial copy. There were
  already three: WasmTypeKindName (ir_codegen_wasm32.inc), RScalarTypeName
  (rparser.inc) and DbgTypeDisplayName (elfwriter.inc), each covering only the
  kinds its own backend emits, which is exactly the shape
  devdocs/dev/normalise-dont-special-case.md warns about. This one is TOTAL, so
  a caller never has to know whether its kind is covered.

  Written because `annotate the type / too dynamic [a=11 b=22]` made every
  reader open this file and COUNT ENUM MEMBERS to learn that 11 is tyInt32 and
  22 is tyVariant. Measured cost: one evening, in
  bug-n-a-field-assigned-a-class-or-none-in-two-methods-wont-widen.

  Diagnostics only -- do NOT parse these back into kinds, and do not use them in
  generated code or mangled names. The name-to-kind direction already has ONE
  owner, BuiltinTypeNameTk in pasparser_lval.inc, whose own comment records
  three separate fixes for having had more than one. }
function TypeKindName(tk: TTypeKind): AnsiString;
begin
  case tk of
    tyUnknown:     Result := 'tyUnknown';
    tyInteger:     Result := 'tyInteger';
    tyBoolean:     Result := 'tyBoolean';
    tyChar:        Result := 'tyChar';
    tyString:      Result := 'tyString';
    tyRecord:      Result := 'tyRecord';
    tyClass:       Result := 'tyClass';
    tyInt8:        Result := 'tyInt8';
    tyUInt8:       Result := 'tyUInt8';
    tyInt16:       Result := 'tyInt16';
    tyUInt16:      Result := 'tyUInt16';
    tyInt32:       Result := 'tyInt32';
    tyUInt32:      Result := 'tyUInt32';
    tyInt64:       Result := 'tyInt64';
    tyUInt64:      Result := 'tyUInt64';
    tyNativeInt:   Result := 'tyNativeInt';
    tyNativeUInt:  Result := 'tyNativeUInt';
    tyPointer:     Result := 'tyPointer';
    tySingle:      Result := 'tySingle';
    tyDouble:      Result := 'tyDouble';
    tyExtended:    Result := 'tyExtended';
    tySet:         Result := 'tySet';
    tyVariant:     Result := 'tyVariant';
    tyAnsiString:  Result := 'tyAnsiString';
    tyAuto:        Result := 'tyAuto';
    tyShortString: Result := 'tyShortString';
    tyFixedString: Result := 'tyFixedString';
    tyPromoInt32:  Result := 'tyPromoInt32';
    tyPromoInt64:  Result := 'tyPromoInt64';
    tyBool8:       Result := 'tyBool8';
    tyUCS4Char:    Result := 'tyUCS4Char';
    tyWideChar:    Result := 'tyWideChar';
    tyInt128:      Result := 'tyInt128';
    tyUInt128:     Result := 'tyUInt128';
  else
    { Not reachable through the enum, and printed rather than raised on purpose:
      a DIAGNOSTIC helper that halts turns a reportable error into a crash and
      loses the message it was called to format. A new kind appended without a
      row here lands as a visible '?' instead. }
    Result := 'ty?';
  end;
end;

{ Case-insensitive string equality. Bails on the FIRST differing character —
  it used to set `match := False` and keep scanning to the end, which cost the
  full length on every miss, and misses are the common case: this is the
  primitive every keyword/mnemonic/register/overload-name chain in the compiler
  is built out of, ~18.6M calls while compiling an EMPTY .npy.
  See bug-a-every-nilpy-compile-pays-a-fixed-nine-second-cost. }
function CaseEqual(const s1, s2: AnsiString): Boolean;
var i, len: Integer; c1, c2: Char;
begin
  Result := False;
  len := Length(s1);
  if len <> Length(s2) then Exit;
  i := 1;
  while i <= len do
  begin
    c1 := s1[i];
    c2 := s2[i];
    if (c1 >= 'A') and (c1 <= 'Z') then c1 := Chr(Ord(c1) + 32);
    if (c2 >= 'A') and (c2 <= 'Z') then c2 := Chr(Ord(c2) + 32);
    if c1 <> c2 then Exit;
    Inc(i);
  end;
  Result := True;
end;

function ModeReadsAsDelphi(const m: AnsiString): Boolean;
{ `$mode delphi`, delphiunicode and tp: a routine's bare name is its address
  where a procedure type is wanted, and comments do not nest. }
begin
  Result := CaseEqual(m, 'delphi') or CaseEqual(m, 'delphiunicode') or CaseEqual(m, 'tp');
end;

function IsPWideCharTypeName(const nm: AnsiString): Boolean;
{ The built-in PWideChar, under either of FPC's names: the system unit declares
  `PUnicodeChar = ^UnicodeChar` and UnicodeChar is an alias of WideChar, so the
  two are one type. Asked by every site that recognises the name, so an alias
  cannot answer differently from the original at one of them -- the shape
  `unicodechar` already has beside `widechar` (pasparser_lval.inc). FPC's
  widestr.pas:43 (`function asconstpunicodechar: PUnicodeChar`) was the first
  failure of 12 corpus units. }
begin
  IsPWideCharTypeName := CaseEqual(nm, 'pwidechar') or CaseEqual(nm, 'punicodechar');
end;

{ TRUE when a parameterised topic selects `name` — an exact (case-insensitive)
  match or `*`. }
function PxxDbgWants(const prefix, name: AnsiString): Boolean;
var a: AnsiString;
begin
  a := PxxDbgArg(prefix);
  PxxDbgWants := (a <> '') and ((a = '*') or CaseEqual(a, name));
end;


const
  MAX_WS_STACK = 64;   { Whitespace frontend compile-time expression stack }

var
  isC, isCpp, isBasic, isNilPy, isAsm, isGas, isRust, isAda, isZig, isLol, isWs, isF90, isAlgol, isErl: Boolean;
  { NOT one of the above — i.e. the source is Pascal. Spelled ONCE, in
    compiler.pas beside the extension tests, because the hand-written
    negation chain was maintained in three places and had already drifted:
    the {$I}-expansion guard listed NilPy but not Rust, so every .rs file
    was handed to the Pascal include pre-pass, which since the -g line
    markers landed prepends `# 1 "path"` — and the Rust lexer reads a
    leading # as an attribute. Eleven jobs went red on one missing term.
    Add a frontend by adding a term to the ONE assignment. }
  IsPascalFrontend: Boolean;
  { ...and the same for C, spelled in the same place for the same reason. A
    POSITIVE test, not another negation chain: everything downstream asks "is
    this C", and `not IsPascalFrontend` answers "is this any of eleven other
    languages" -- a different question that merely agrees on a two-frontend
    build. }
  IsCFrontend: Boolean;
  { ...and the same for NilPy, spelled in the same ONE place for the same
    reason. Exists because DceRun needs to ask "is this NilPy" rather than
    "is this not Pascal and not C", which is a question about eleven other
    languages that merely agrees on a three-frontend build. }
  IsNilPyFrontend: Boolean;
  { PyLexAll is APPENDING to the token stream (a `.py` MODULE pulled in by an
    import) rather than lexing the main program: it must not reset TokCount or
    the shared token-char buffer (feature-nilpy-py-module-loader). }
  PyLexAppending: Boolean;
  { A USER decorator, `@d` over `def g(...)`, is lowered by the lexer as
    `def <hidden>(...)` followed by `g = d(<hidden>)` after the body -- which
    is all a decorator IS in Python. PyDecTok* is one store for both halves:
    the decorator lines held back until their def arrives (PyDecPend*), and
    the finished assignment lines waiting for the DEDENT that closes each body
    (PyDecClose*, a stack, so a decorated def inside a decorated def closes
    innermost first). See PyLexAll. feature-nilpy-user-defined-decorators }
  PyDecTokK: array[0..4095] of TTokenKind;
  PyDecTokI: array[0..4095] of Int64;
  PyDecTokS: array[0..4095] of AnsiString;
  PyDecTokCount: Integer;
  PyDecPendLo: array[0..127] of Integer;   { each held decorator's first token }
  PyDecPendHi: array[0..127] of Integer;   { ...and one past its last }
  PyDecPendCount: Integer;
  PyDecCloseLevel: array[0..255] of Integer;   { IndentStackTop at the def }
  PyDecCloseLo: array[0..255] of Integer;
  PyDecCloseHi: array[0..255] of Integer;
  PyDecCloseLine: array[0..255] of Integer;
  PyDecCloseCount: Integer;
  PyDecSeq: Integer;   { hidden-name counter, never reset: names stay unique across modules }
  { First token of the NilPy compilation unit being parsed. 0 for the main
    program; the module's first token while a `.py` import is parsed, so the
    top-level pre-passes (def shells, class fields, imports) scan that module
    and not the program again. MainProgramTokCount is its upper bound and is
    likewise re-pointed for the module. }
  PyScanLo: Integer;
  PyTbLo : Integer = -1;   { the first token of the Python file whose token passes run }
  PyTextUnit2: Integer;     { unit + 2 of the text a mix-in's body is replayed from, or 0 }
  PyModBinds: AnsiString;   { `|unit.name=unit`: a name an import binds to a module }
  PyDocWanted: Boolean;   { a file read so far asks for a `__doc__` (PySubClassDocs) }

const
  { SysV x86-64 eightbyte classes (psABI 3.2.3), answered by abi.inc's
    classifier and read by the record-return epilogue in symtab.inc. Here
    rather than in abi.inc because the FPC seed build is single-pass and
    symtab.inc is included first. }
  SYSV_CLS_NONE    = 0;
  SYSV_CLS_INTEGER = 1;
  SYSV_CLS_SSE     = 2;
  SYSV_CLS_MEMORY  = 3;
  SYSV_CLS_X87     = 5;   { a long double's mantissa... }
  SYSV_CLS_X87UP   = 6;   { ...and its sign and exponent }
  SYSV_CLS_SSEUP   = 4;   { the upper half of the SSE register eightbyte 0 is in: a 16-byte vector }
