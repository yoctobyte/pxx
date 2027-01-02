{ SPDX-License-Identifier: MPL-2.0 }
{$mode objfpc}{$H+}
{ Pascal26 Compiler — hand-rolled recursive-descent, zero external deps }

program Pascal26;

{ The compiler is written case-sensitively and relies on it (identifiers that
  differ only in case, speculative FindProc/FindSym lookups). User .pas defaults
  to case-insensitive; we opt in. }
{$CASESENSITIVE ON}
{$NESTEDCOMMENTS ON}

{ A duplicate case label in the compiler is always a mistake: the first arm
  silently wins and the second is dead. pxx's dialect keeps first-match for
  user code on purpose (306a75277f, --strict-case is opt-in), so the compiler
  opts in for its OWN source, and the self-host build now catches what only
  the FPC seed canary used to (two `IR_ASM:` arms in IREmitNodeAarch64,
  2026-11-14). Real FPC rejects duplicates anyway, hence the ifndef.
  bug-p-a-duplicate-case-label-compiles-and-the-first-arm-wins }
{$ifndef FPC}{$STRICT_CASE ON}{$endif}

{ The compiler relies on builtins only and must not pull the default
  standard-unit surface (textfile drags the PAL platform_backend onto a search
  path the bootstrap does not provide). This define opts out, the same as the
  --no-default-rtl flag; it travels with the source so every self-build path
  (bootstrap, cross-bootstrap, stabilize, manual) is covered. Harmless under
  real FPC (the logic that reads it is PXX-only). }
{$define PXX_NODEFAULTRTL}

{ Real FPC only: the FPC-seeded bootstrap pulls SysUtils/BaseUnix. Under PXX
  self-host these were always a no-op (builtins cover what little is used), and
  must stay unloaded now that `uses sysutils` can resolve a real
  lib/rtl/sysutils.pas — the compiler must not drag a user RTL unit into its own
  build. {$ifdef FPC} is true only under real FPC (never under PXX). }
{ asmcore (lib/asmcore) is compiled INTO the compiler so the .asm frontend can
  encode through the real library (feature-asm-mvp-frontend). Both real FPC
  (the bootstrap) and PXX self-host process this uses; only the SysUtils/
  BaseUnix host shims are FPC-only. {$UNITPATH} makes the FPC side find
  lib/asmcore with no -Fu flag needed -- "self-host when pointed to the
  right source, dependencies implicit" (PXX never needed the flag: its own
  ParseUsesUnit already resolves lib/asmcore via the same exe-anchored
  search chain as lib/rtl/lib/pcl, see compiler/pasparser_proc.inc; {$UNITPATH} is
  an FPC-only directive, silently ignored by PXX like any other directive
  it doesn't recognize). Path is relative to this source file's own
  directory (compiler/), not CWD -- portable to any checkout location. }
{$UNITPATH ../lib/asmcore}
{$ifdef FPC}
uses SysUtils, Math, BaseUnix, asmcore_base, asmcore_x64;
{$else}
uses asmcore_base, asmcore_x64;
{$endif}

{$include defs.inc}
{$include zdefs.inc}
{ The exact decimal <-> double core, ahead of every lexer that converts a float
  literal. ONE conversion for both build paths: the FPC-seeded bootstrap used
  Val and the self-host used its own rational scaler, so the two disagreed about
  what a literal MEANS — a divergence that cost nothing only because the
  compiler's own float constants are few. }
{$include exdec.inc}
function DbgFileId(const path: AnsiString): Integer; forward;   { real body in dbg_filetable.inc, included after lexer.inc and clexer.inc use it (regression-fpc-seed-drift-b1976-stale) }
function CPathIsLibHeader(const path: AnsiString): Boolean; forward;   { dbg_filetable.inc; clexer.inc marks library-header tokens with it }
procedure CMarkTokLib(startTok: Integer; isLib: Boolean); forward;
procedure DbgMarkTokFile(startTok, fileId: Integer); forward;   { real body in dbg_filetable.inc, ditto }
procedure PasMarkTokFile(startTok: Integer; const path: AnsiString); forward;   { real body in dbg_filetable.inc; lexer.inc plants marks and Error reads them back }
procedure AdjustSrcRanges(atPos, delta: Integer); forward;   { real body in dbg_filetable.inc; lexer.inc's token-stream edits must move the file ranges with the tokens }
function GetTokenStr(idx: Integer): AnsiString; forward;   { real body in ast_syminfer.inc; lexer.inc's PXXDBG=a.srcmap dump names the tokens on each file boundary (bug-a-fpc-seed-drift-emitasmx64-forward) }
function TokenCaseEqual(idx: Integer; const nm: AnsiString): Boolean; forward;   { non-allocating CaseEqual(GetTokenStr(idx), nm); body beside GetTokenStr in ast_syminfer.inc }
function RowWrapIsPlain(rec: Integer): Boolean; forward;
function PasSrcIdOfTok(t: Integer): Integer; forward;   { real body in dbg_filetable.inc; the nested-routine lift records its file (pasparser_decl/_stmt) }
function DbgFileOfTok(t: Integer): Integer; forward;     { ditto }
function PasSrcOfTok(t: Integer): AnsiString; forward;                          { ditto }
procedure CMarkTokModule(startTok: Integer; const path: AnsiString); forward;    { real body in parser.inc; clexer.inc/cparser.inc call it (bug-a-fpc-seed-drift-emitasmx64-forward) }
function CPathIsCModule(const path: AnsiString): Boolean; forward;   { ditto }
procedure CMarkTokModuleId(startTok, modId: Integer); forward;   { ditto }
procedure CMarkTokNoModule(startTok: Integer); forward;          { ditto }
function CModuleOfTok(t: Integer): Integer; forward;   { real body in dbg_filetable.inc; lexer.inc asks which C translation unit a token came from, and lexer.inc is included first (ditto) }
procedure XtensaInlineMem(n: Integer; isCopy: Boolean); forward;   { real body in ir_codegen_xtensa.inc; symtab.inc's aggregate-result epilogue copies inline with it when there is no RTL (EspBareBoot) }
procedure MarkUnitPxxDialect(unitIdx: Integer); forward;   { real body in symtab.inc; lexer.inc's {$MODE PXX} handler calls it (ditto) }
function IsNilLiteralNode(node: Integer): Boolean; forward;   { real body in ast_arena.inc; symtab.inc's overload matcher asks it about a call argument (ditto) }
function NodeDynDepth(node: Integer): Integer; forward;   { real body in ast_arena.inc; symtab.inc's IsNodeArray asks it, and used to carry a second copy of the walk that drifted (ditto) }
function FindNestedType(ci: Integer; const nm: AnsiString): Integer; forward;   { real body in pasparser_class.inc; symtab.inc's ResolvePendingPointerAliases asks it, so a deferred `^T` inside a class body resolves to THAT body's T rather than to whichever class won the bare name (ditto) }
function TargetHasSignalRuntime: Boolean; forward;   { real body in ir_codegen.inc, which is THE one predicate for "can this build install a signal handler"; lexer.inc's PasApplyPlatformDefines turns it into the PXX_HAS_SIGNALS define, and a second copy there would be the sixth signal site and the one that goes stale (ditto) }
function PasCondOrdBoundOfTypeName(const nm: AnsiString; wantHigh: Boolean; var v: Int64): Boolean; forward;   { the VALUE twin of PasCondSizeOfTypeName below, and forwarded for the identical reason: it asks OrdinalNameToTk + OrdinalTypeBound, the pair the constant evaluator already uses, so no range table is ever written into paslexer.inc. `{$if declared(X) and (X<>RS_INVALID)}` with `RS_INVALID = high(tsuperregister)` (FPC cgbase.pas:400) is what needs it }
function PasCondSizeOfTypeName(const nm: AnsiString): Int64; forward;   { real body beside BuiltinTypeNameTk in pasparser_lval.inc, which is THE one name-to-kind table; paslexer.inc's `{$if sizeof(Extended) <> sizeof(Double)}` asks it, and paslexer.inc is included here. A width table written into paslexer.inc would be a SECOND SOURCE OF SIZE TRUTH, which is the defect BuiltinTypeNameTk's own comment records three separate fixes for -- so this forwards a QUESTION and carries no answer (ditto) }
function PasCondNameDeclaredInUses(const nm: AnsiString; arity: Integer): Boolean; forward;   { real body in pasparser_proc.inc beside ResolveUsesUnitSource, because answering `{$if declared(X)}` for a name in a USED unit means resolving that unit's source, and the search chain is one copy that lives with the parser. paslexer.inc asks the question; it holds no chain of its own, same reason as PasCondSizeOfTypeName above (bug-p-declared-cannot-see-a-used-units-declarations) }
function PasCondProbeUsedUnits(const nm: AnsiString; arity, question: Integer): Boolean; forward;   { the SAME walk as the line above and now its only body: it lexes each used unit and points a range predicate at the result, and there are three predicates -- declared / const value / type alias (PCQ_* in paslexer.inc). Generalised rather than copied because the walk is the expensive and subtle half (ResolveUsesUnitSource, the probe-depth guard against a legal `a uses b, b uses a`, the define/directive reset per unit) and a second copy of it would be the drift this file's other forwards each record; the answers a Boolean cannot carry come back in PasCondProbeInt/PasCondProbeStr, read immediately beside the call (bug-p-a-conditional-directive-cannot-read-a-constant-or-a-type-the-source-declares) }
function CSynthMissingHeaderFor(const soname: AnsiString; var header: AnsiString): Boolean; forward;   { real body beside the ld.so.cache reader in pasparser_proc.inc, which is included AFTER symtab.inc. ResolveSynthImportLibraries is the choke point where an external becomes a real DT_NEEDED and so is where a soname the compiler invented from a file name has to be refused — it runs from the three DT_NEEDED builders in elfwriter.inc, NOT from RegisterExternal, which is where it sat until 2026-09-10 and is one parse away from the last write to ProcLibrary (bug-c-an-unresolvable-synthesised-soname-still-reaches-dt-needed) — but the list it asks about is written during header IMPORT, three includes later. Forwarded rather than duplicating the five-line scan into symtab.inc: two lookups over one array is the second-path smell normalise-dont-special-case.md is about, and PXX prescans headers while FPC is single-pass, so getting this wrong self-hosts cleanly and is caught only by gate.sh's FPC seed canary }
function CSynthDirAnswersFor(const soname, sym: AnsiString; var better: AnsiString): Boolean; forward;   { same reason and same place as the line above — but this one ANSWERS rather than refuses. the caller knows the symbol; the header's directory names a candidate library; the candidate's own .dynsym says whether it defines that symbol. Forwarded because the two halves of the question are three includes apart, exactly as CSynthMissingHeaderFor's note describes }
function CSynthDirCandidateFor(const soname: AnsiString; var cand: AnsiString): Boolean; forward;   { diagnostic only: names the directory-derived library that was tried and did NOT answer, so the net/if.h shape reads as a diagnosis instead of a dead end }
function AIntToStr(n: Integer): AnsiString; forward;   { real body in util.inc, which is included AFTER lexer.inc because it needs AppendChar. paslexer.inc's declared() warning names how many units it could not read, and FPC is single-pass -- the seed canary caught this one, which is the whole reason it exists }
procedure RetagSetLitAsArrayCtor(node: Integer; elemTk: TTypeKind; depth, strCap: Integer); forward;   { real body in ir.inc, beside the AN_ASSIGN arm that is its other caller; pasparser_expr.inc's `TDynArr.Create(...)` arm calls it too, so the DELPHI CONSTRUCTOR SPELLING AND THE LITERAL SPELLING RETAG THROUGH THE SAME CODE. A second copy in the parser is the shape normalise-dont-special-case names: the two would agree today and the nested-row recursion, the AN_ARRAY_CTOR depth encoding in ASTSOffset and the elemTk write would then have to be kept in step by hand (ditto) }
function SetLitElemsArePlain(node: Integer): Boolean; forward;   { real body in ir.inc beside RetagSetLitAsArrayCtor above, because the two are asked TOGETHER at every door -- may this set literal be retagged, and then retag it. pasparser_expr.inc's concatenation gate (DynConcatOperandsEligible) is the third caller. Caught by gate.sh quick's FPC SEED CANARY and by nothing else: pxx prescans headers so `make compiler/pascal26` and --tier quick both passed, while FPC is single-pass and had not seen the declaration -- the exact defect class CLAUDE.md says the canary is the only instrument for (ditto) }
function IsVarArgLvalueCast(n: Integer): Boolean; forward;   { real body in pasparser_call.inc; symtab.inc's CheckVarArgWidth asks it so an explicit `P(Int64(a))` keeps the cast's width (ditto) }
function TakeStrInitSpan(var sOff, sLen: Integer): Boolean; forward;   { real body in pasparser_decl.inc. Forward-declared because _expr.inc is included FIRST (188) and _decl.inc second (190), and TryParseInitValForm -- in _expr.inc -- is the one door every initialiser form goes through, so it must be able to ask the same question the _decl.inc callers ask. The alternative was a second copy of the FindStrConst lookup inside the helper, which is the shape normalise-dont-special-case names: two spellings of "take a string initialiser span" that agree today and drift the first time one of them learns something (the one-character-const arm is exactly such a thing, learned once already) }
function IRCallFreshOrArgSym(n: Integer): Integer; forward;   { real body in ir.inc; pyparser.inc's discard binder asks it so a dropped fresh-or-argument call is bound exactly when the lowering makes it owned }
function NodeProcSlotSig(node: Integer): Integer; forward;   { real body in ir.inc, where it is read by the procedural-slot store guard. pyparser.inc's NilPy assignment builder asks the SAME question for the SAME reason -- is this lvalue a procedural slot -- across all three shapes (symbol, array element, field), so a second copy would be a second answer to one question. FIFTH forward on this exact seam, every one a parser file reaching into ir.inc; pxx prescans headers so `make compiler/pascal26` and --tier quick both pass with it missing, and gate.sh quick's FPC SEED CANARY is the only instrument that sees it (ditto) }
function PySigDisplayName(const nm: AnsiString): AnsiString; forward;   { rtti_emit.inc; PyGenNameArg asks }
function PyProcIsNilPyDef(pi: Integer): Boolean; forward;   { real body in rtti_emit.inc, which is included AFTER pyparser.inc; the callable-value wrapper (PyCallableValueArity, PyCopyPascalDefaultsToWrapper, the box's signature pick) asks it. Moved here from rtti_emit.inc's own forward, since FPC refuses a second one }
function PyProcHasSig(pi: Integer): Boolean; forward;
function FrozenStrElemCapOf(base: Integer): Integer; forward;   { real body in ir.inc; SetLength's frozen-string clamp (pasparser_stmt.inc, FrozenSetLenCap) asks it for an array element's N }
function IRArrayResultToTemp(callAST, callIR: Integer; var storeOut: Integer): Integer; forward;   { real body in ir.inc }
function TokCharsAppend(const s: AnsiString): Integer; forward;   { real body in pasparser_class.inc }
function ParamOpenArrayRec(procIdx, argNo: Integer): Integer; forward;   { real body in pasparser_lval.inc }
function NodeArrElemDynDepth(node: Integer): Integer; forward;   { ditto }
function NodeIsOneRecord(node: Integer): Boolean; forward;   { real body in pasparser_call.inc }
function ParamGoesByAddress(tk: TTypeKind; rec: Integer; isArr: Boolean): Boolean; forward;   { real body in pasparser_proc.inc }
procedure ParseAccessorPath(ci: Integer; const first: AnsiString; var nOff, nLen: Integer); forward;   { real body in pasparser_decl.inc }
function RowNeedsWrap(tk: TTypeKind; rec: Integer): Boolean; forward;   { real body in pasparser_decl.inc }
function ArgKindOf(node: Integer): TTypeKind; forward;   { real body in pasparser_lval.inc }
function NodeDynElemRowLen(node: Integer): Integer; forward;
function NodeDynElemRowLo(node: Integer): Integer; forward;   { real body in ir.inc beside the other two above, and asked in the same breath as them: pasparser_stmt.inc's Insert arm must know whether the destination's ELEMENT is a fixed ROW before it retags an element list, because a row is bytes inside the outer block rather than a handle and the array constructor has nothing to build for it (the limit tarray15 records). THIRD forward added here today for the same reason and by the same instrument -- every one was a parser file reaching into ir.inc, and pxx prescans headers so `make compiler/pascal26` and --tier quick pass all three (ditto) }
function FixedArrayAsArrayCtor(srcNode, rowLen, rowLo: Integer): Integer; forward;   { real body in ir.inc beside the three above, and it is the same door: `d := s` and `Insert(s, d, i)` both need a FIXED-length array turned into the element list the array constructor already knows how to materialise, because a fixed array is bare bytes with no [len:8] header and the bare store put its ADDRESS in the handle slot. pasparser_stmt.inc's Insert arm is the parser-side caller. FOURTH forward on this seam -- every one a parser file reaching into ir.inc, and pxx prescans headers so the canary is again the only instrument that sees it (ditto) }
function StaticArraySourceInfo(argAST: Integer; var cnt: Integer; var elemTk: TTypeKind; var elemRec: Integer; var elemSz: Integer): Boolean; forward;   { real body in ir.inc. pasparser_stmt.inc's Finalize desugar and Dispose must know whether the argument is a WHOLE FIXED ARRAY: the node's type tag is the ELEMENT's, so without asking, `Finalize(arrOfStr)` desugared to `arr := ''` and `Finalize(arrOfRec)` finalized element 0 only. }
function FinalizeArrayInfo(argAST: Integer; var cnt: Integer; var elemTk: TTypeKind; var elemRec: Integer; var elemSz: Integer): Boolean; forward;   { real body in ir.inc: the one above, for any number of dimensions }
{$include lexer.inc}
{$include paslexer.inc}   { the Pascal lexer, carved out of lexer.inc 2026-09-04. HERE, not
                            down with the other frontend lexers below: this is the offset the
                            code occupied, and keeping it makes the cut byte-identical. }
{$include util.inc}   { shared helpers owned by no frontend/backend — AIntToStr lived in aparser.inc until 2026-08-19. AFTER lexer.inc, not before: AppendChar is defined there. }
function CPGnucMajor: Integer; forward;   { cpreproc.inc; clexer.inc maps the _FloatN names by it }
{$ifndef PXX_NO_CFRONT}{$include clexer.inc}{$endif}
{$ifndef PXX_NO_BASIC}{$include blexer.inc}{$endif}
{ PXX_NO_NILPY builds (2026-11-20). The Py* routines the shared Pascal parser
  still calls are stubbed in frontend_stubs.inc, one per name: most raise (their
  call sites sit behind isNilPy / PyExprMode, which this build cannot set), and
  the dozen the shared argument loops and lvalue paths reach for EVERY call carry
  the real body's non-NilPy answer. Checked: no stub raises across the 3,618
  test/*.pas, test/*.c and lib/rtl/*.pas sources; a sample of 191 programs
  compiles byte-identical to the default compiler; and the reduced compiler
  rebuilds the full compiler byte-identical. ~16% smaller (9.88 -> 8.33 MB).
  A new Py* call in shared code breaks this build again -- the fix is one more
  stub, and a stub that RAISES is the right default.
  feature-a-build-a-reduced-compiler-by-selecting-frontends-and-targets }
{ real body in pyparser.inc; pylexer.inc's decorator rewrite names its hidden
  def with it, and pylexer.inc is included HERE, ahead of forwards.inc. pxx
  prescans so it self-hosted; FPC is single-pass and the seed canary caught it. }
{$ifndef PXX_NO_NILPY}function PyIntLiteralText(n: Int64): AnsiString; forward;{$endif}
{ (pysub.inc) its token passes start with this one }
procedure PySubLower(lo: Integer); forward;
{$ifndef PXX_NO_NILPY}{$include pylexer.inc}{$endif}
{$ifndef PXX_NO_RUST}{$include rlexer.inc}{$endif}
{$ifndef PXX_NO_ADA}{$include alexer.inc}{$endif}
{$ifndef PXX_NO_ZIG}{$include zlexer.inc}{$endif}
{$ifndef PXX_NO_LOLCODE}{$include llexer.inc}{$endif}
{$ifndef PXX_NO_FORTRAN}{$include flexer.inc}{$endif}
{$ifndef PXX_NO_ALGOL}{$include glexer.inc}{$endif}
{$ifndef PXX_NO_ERLANG}{$include elexer.inc}{$endif}
{ emit.inc and symtab.inc emit through the x86-64 text assembler, which is
  defined in asmtext.inc further down. Only the array-of-const overload
  is called from there. Beside DbgFileId / AddDefaultCIncludeDirs, which exist
  for exactly this reason: PXX's own prescan is order-agnostic, so a missing
  forward is invisible until the FPC-seeded cold-start bootstrap
  (bug-a-fpc-seed-drift-emitasmx64-forward). }
procedure EmitAsmX64(const items: array of const); overload; forward;
{ Scope labels (asmtext.inc): converted raw-byte blocks in symtab.inc and the
  emitters after it open a scope around jumps whose target is written in a
  later EmitAsmX64 call. }
procedure AsmScopeBegin; forward;
procedure AsmScopeEnd; forward;
{ The i386 regions of emit.inc, symtab.inc, cparser.inc and the runtime stub
  emitters (exception/coroutine/thread_emit.inc) write through EmitAsm386,
  defined in asmtext_386.inc further down: same FPC-seed reason as
  EmitAsmX64 above. A -dPXX_NO_I386 build has no i386 assembler, and those
  regions are unreachable there (--target=i386 is refused), so it gets two
  refusing stubs instead. }
{$ifndef PXX_NO_I386}
procedure EmitAsm386(const items: array of const); overload; forward;
procedure EmitAsm386(const s: AnsiString); overload; forward;
{$else}
procedure EmitAsm386(const items: array of const); overload;
begin
  Error('EmitAsm386: this compiler was built without the i386 backend (-dPXX_NO_I386)');
end;
procedure EmitAsm386(const s: AnsiString); overload;
begin
  Error('EmitAsm386: this compiler was built without the i386 backend (-dPXX_NO_I386)');
end;
{$endif}
{$include emit.inc}
{$include rel8.inc}   { range-checked rel8 displacements — after emit.inc: EmitRel8 calls EmitB }
procedure AsmB(b: Integer); forward;
procedure AsmI16(v: Int64); forward;
procedure AsmI32(v: Int64); forward;
procedure AsmI64(v: Int64); forward;
{$include x64enc.inc}
{$include rv32enc.inc}
{ wasm32's module writer. Peer of the encoders above, but it emits a whole
  CONTAINER rather than instructions into Code[] — a .wasm is not an ELF, so
  there is no writeELF* for it to share (feature-a-wasm32-module-writer-wiring). }
{$include wasmenc.inc}
{$include xtensaenc.inc}
{ Forward decls needed by the single-pass FPC seed (and --require-forward).
  PXX_NEED_FORWARDS := FPC or PXX_REQUIRE_FORWARD. PXX without it prescans and
  skips this; placed before symtab.inc so it is above every use it covers. }
{$ifdef FPC}{$define PXX_NEED_FORWARDS}{$endif}
{$ifdef PXX_REQUIRE_FORWARD}{$define PXX_NEED_FORWARDS}{$endif}
{$ifdef PXX_NEED_FORWARDS}{$include forwards.inc}{$endif}
{ Hoisted above symtab.inc (from beside its siblings after ir.inc) because the
  per-target EmitProcEpilog arms in symtab.inc need a dyn-array descriptor for
  the scope-exit release. Same reason as the forwards above: PXX's own prescan
  is order-agnostic, so being late is invisible until the FPC-seeded bootstrap.
  bug-a-no-dyn-array-scope-exit-release-on-four-backends }
function GetOrAllocSymRTTI(symIdx: Integer): Integer; forward;
{ symtab.inc's EmitLeaveExceptionFrameX64 WRITES the exception chain head, and
  the head is per-thread now, so it must use the same addressing as every other
  site. Forwarded rather than moved because the body belongs beside the runtime
  it serves (exception_emit.inc, two includes down). Missing this one arm was a
  measured bug, not a hypothetical: reads went to gs: and this store went to
  BSS, and every NilPy `try` segfaulted while the Pascal ones passed.
  bug-a-the-exception-shadow-chain-is-process-wide-so-two-threads-crash }
procedure EmitStatusSlotX64(reg, bssSlot: Integer; store: Boolean); forward;
{$include symtab.inc}
{$include abi.inc}      { the ABI oracle — after symtab.inc: it uses TypeIsFrozenString }
{$include exception_emit.inc}
{$include coroutine_emit.inc}
{$include thread_emit.inc}
{$include asmenc.inc}
{$include asmatt.inc}   { the AT&T reader for GNU templates — needs asmenc's AsmDispatch and AsmOp* }
{ asmtext.inc's one question to the compiler (the standalone .inc harnesses
  answer it False): does --freestanding refuse an SSE instruction emitted for
  the code at the current token? Yes for the user's own sources, no for the
  units the compiler appends (compiler/builtin/), which dead-code elimination
  drops when unused. feature-c-freestanding-vla-frame-slots-and-sse-refusal }
function AsmFreestandingRefusesSSE: Boolean;
begin
  Result := FreestandingMode and not CGccHardFloat and
            not PathIsAppendedBuiltin(PasSrcOfTok(TokPos - 1));
end;
{$include asmtext.inc}
{$ifndef PXX_NO_I386}{$include asmtext_386.inc}{$endif}
{$include asmtext_rv32.inc}
{$ifndef PXX_NO_AARCH64}{$include asmtext_a64.inc}{$endif}
{$ifndef PXX_NO_AARCH64}{$include casm_a64.inc}{$endif}   { GNU C inline asm templates for aarch64 }
{$ifndef PXX_NO_ARM32}{$include asmtext_arm32.inc}{$endif}
{$include asmtext_xtensa.inc}
{$include asmtext_wasm.inc}
{$ifndef PXX_NO_CFRONT}procedure CPreprocess(var src: AnsiString; const baseDir: AnsiString); forward;{$endif}
{$ifndef PXX_NO_CFRONT}procedure CAddHostedBuiltins(var src: AnsiString); forward;{$endif}
procedure AddDefaultCIncludeDirs; forward;   { the C unit pull in pasparser_proc.inc needs it too }
{ ExpectCallRParen (pasparser_call.inc) absorbs an elided `array of const` tail,
  but the two routines that decide what such a vector IS live in
  pasparser_lval.inc, which is included after it. }
function AbsorbVariadicTailArgs(mpi, lastArg: Integer): Boolean; forward;
procedure BuildCSysIncludeDirs; forward;    { the host `<>` fallback table — cpreproc.inc fills it, --where prints it }
{ stubs for any frontend omitted from this build; no-op in the default }
{$include frontend_stubs.inc}
{ Cross-frontend forward declarations the FPC seed needs, and the map of where
  the old parser.inc went. }
{$include frontend_forwards.inc}
{$include output_guard.inc}   { LoadInput: LoadFile plus the refusal of an input that IS the output -- after the LoadFile forward above, before every file that reads an input }
{ The slices of the old 37,249-line parser.inc, listed in their ORIGINAL order
  — each is a contiguous range re-included where it sat, which is what makes the
  carve-out provable by the self-host fixedpoint rather than by reading it.
  Track A owns the first four (AST and debug-info machinery that was never
  Pascal), Track N owns pyforwards.inc, Track P owns the pasparser_* set; the
  map is in frontend_forwards.inc. Flat rather than nested: this file is
  compiled by the PINNED binary, so it can only use include forms that binary
  already understands. }
{$include dbg_filetable.inc}
{$include ast_arena.inc}
{$include inline_expand.inc}
{$include ast_syminfer.inc}
{$include pyforwards.inc}
{$include pasparser_name.inc}
{$include pasparser_class.inc}
{$include pasparser_generic.inc}
{$include pasparser_call.inc}
{$include pasparser_lval.inc}
{$include pasparser_expr.inc}
{$include pasparser_stmt.inc}
{$include pasparser_decl.inc}
{$include pasparser_anon.inc}
{$include elfdynsym.inc}   { the ELF .dynsym reader — BEFORE pasparser_proc.inc, whose LdCacheDirCandidate calls ElfIsNative64/ElfLoadMemo to pick a candidate library of this machine's own architecture. Its own file so test/test_elfdynsym.pas can include it standalone and assert the refusal arm, which no header on this box can reach }
{$include pasparser_proc.inc}
{$include pasparser_prog.inc}
{ "is this a call to user code", the shared core of the three ownership
  questions below. Forwarded for the same reason they are: the cross backends
  are included BEFORE ir_codegen.inc, and their thirteen inline dyn-array
  guards each hand-rolled a copy that listed IR_CALL only. Body in
  ir_codegen.inc. }
function IRNodeOwnsFreshCallResult(n: Integer): Boolean; forward;
{ "does this operand already own its +1" — the ONE predicate for managed-string
  ownership, body in ir_codegen.inc. Forwarded here because the cross backends
  are included BEFORE it and each had hand-rolled a narrower copy that listed
  IR_BINOP only, so every `'lit' + F(x)` leaked F's result on all four targets
  (bug-a-a-string-function-result-in-a-concat-leaks-on-every-cross-target).

  MOVED above ir.inc 2026-09-01: IRParkManagedStr needs the same predicate to
  decide whether a value needs parking at all, and a SECOND forward is a
  duplicate the FPC seed rejects. One declaration, earlier. }
function IRNodeOwnsManagedStr(n: Integer): Boolean; forward;
{$include x80num.inc}
{$include ir.inc}
{ Track C's C-EXCLUSIVE lowering, carved out of ir.inc (slice 1 of
  refactor-a-c-exclusive-lowering-has-no-carved-out-file-so-track-c-cannot-be-staffed).
  AFTER ir.inc, not before: cir.inc calls IRLowerAST, which ir.inc already
  forward-declares -- putting cir.inc first would need a second forward for it
  and that is a duplicate the FPC seed rejects. So ir.inc carries five forwards
  for what it calls the other way. }
{$include cir.inc}
function GetOrAllocNodeDynDesc(node: Integer): Integer; forward;
function GetOrAllocDynUniqueDesc(node: Integer): Integer; forward;
{ The object twin, forwarded for the same reason and with a sharper version of
  the same history: aarch64's variant-store object arm retained unconditionally
  and i386's did too, so a construction was double-retained on all three
  backends that have an inline arm. Body in ir_codegen.inc. }
function IRNodeOwnsManagedObj(n: Integer): Boolean; forward;
{ Same mechanism, same reason: the wasm32 backend needs IRTopLevelStmt to tell
  a statement from a value node, and it is defined in ir_codegen.inc, included
  after the cross backends. Forwarding is what this file already does for that
  situation — a second mechanism would be the special case. }
function IRTopLevelStmt(k: Integer): Boolean; forward;
{ "does this comparison reach the bare integer cmp" — the ONE predicate for
  which ops the -O3 W1 operand folds may touch, body in ir_codegen.inc.
  Forwarded here for the same reason as the line above, and with the same
  history behind that reason: aarch64's port of W1 slices 5+7 needs it, the
  cross backends are included BEFORE ir_codegen.inc, and a second hand-rolled
  copy of "which comparisons are safe to fold" is how the string arms get
  quietly included on one target and not another. }
function CmpFusible(node: Integer): Boolean; forward;
{ "is this store the accumulation shape `s := s + x`" — the ONE recogniser for
  the in-place append, body in ir_codegen.inc. Forwarded here for the same
  reason as the four above, and it is the reason stated in the sharpest form
  yet: this predicate and its emitter lived in ir_codegen.inc and NOWHERE else,
  so `s := s + x` was O(n) on x86-64 and O(n^2) on every other backend --
  identical 19780 allocations on i386, arm32, aarch64 and riscv32 where x86-64
  needs 10 (bug-o-the-in-place-string-append-is-x86-64-only-so-every-other-
  backend-is-quadratic). The cross backends are included BEFORE ir_codegen.inc;
  a second hand-rolled copy of "which stores may append in place" is how the
  guards get quietly weakened on one target and not another. }
function IRIsSelfStrAppend(symIdx, valueNode: Integer): Boolean; forward;
{ "is this indexed base a managed string, so an lvalue write needs COW" — the
  ONE spelling of that rule, body in ir_codegen.inc, forwarded for the same
  reason as the five above. Its history is the sharpest illustration yet of why
  a hand-copied predicate is a hazard rather than a tidiness complaint: it was
  written out in all SEVEN backends, six spelled the stride test one way and
  aarch64 another, so grepping the common spelling found six files and silently
  omitted the seventh — and separately, only the x86-64 copy guarded `>= 0`
  before indexing Syms, so the other six could read Syms[-1]. Two independent
  drifts in one rule, neither visible to a grep for the other. }
function IRIndexNeedsStrCOW(base, elemSize: Integer): Boolean; forward;
{$ifndef PXX_NO_AARCH64}{$include ir_codegen_aarch64.inc}{$endif}
{$include i386decode.inc}   { the i386 decoder: the backend, DCE's shrinker and -m16 use it }
{$ifndef PXX_NO_I386}{$include ir_codegen386.inc}{$endif}
{$ifndef PXX_NO_ARM32}{$include ir_codegen_arm32.inc}{$endif}
{$include ir_codegen_riscv32.inc}
{$include ir_codegen_xtensa.inc}
{$include ir_codegen_wasm32.inc}
{$include ir_codegen.inc}
{ The shared program-driver prologue/epilogue every frontend calls. After
  ir_codegen.inc (the emitters), pasparser_prog.inc (the Register* helpers) and
  symtab.inc (ApplyCallFixups); before every driver that calls it. }
{$include frontend_prologue.inc}
{$include asmdisasm_x64.inc}
{ Generated crtl function -> header map (tools/gen_crtl_map.py). Must precede
  cparser.inc, whose CCrtlHeaderForName reads it. Regenerate after adding a crtl
  function; lib-test runs gen_crtl_map.py --check and fails when it is stale. }
{$include crtl_names.inc}
{$ifndef PXX_NO_CFRONT}{$include cparser.inc}{$endif}
{$ifndef PXX_NO_CFRONT}{$include cxxfront.inc}{$endif}
{$ifndef PXX_NO_CFRONT}{$include cxx_ast.inc}{$include cxx_parse.inc}{$include cxx_parse_expr.inc}{$include cxx_parse_decl.inc}
  {$include cxx_template.inc}{$include cxx_overload.inc}{$include cxx_traits.inc}{$include cxx_constexpr.inc}
  {$include cxx_abi.inc}{$include cxx_abi_bridge.inc}{$include cxx_sema.inc}{$include cxx_emit.inc}{$include cxx_eh.inc}{$include cxx_lambda.inc}{$endif}
{$ifndef PXX_NO_BASIC}{$include bparser.inc}{$endif}
{$ifndef PXX_NO_NILPY}{$include pyparser.inc}{$endif}
{$ifndef PXX_NO_RUST}{$include rparser.inc}{$endif}
{$ifndef PXX_NO_ADA}{$include aparser.inc}{$endif}
{$ifndef PXX_NO_ZIG}{$include zparser.inc}{$endif}
{$ifndef PXX_NO_LOLCODE}{$include lparser.inc}{$endif}
{$ifndef PXX_NO_WHITESPACE}{$include wparser.inc}{$endif}
{$ifndef PXX_NO_FORTRAN}{$include fparser.inc}{$endif}
{$ifndef PXX_NO_ALGOL}{$include gparser.inc}{$endif}
{$ifndef PXX_NO_ERLANG}{$include eparser.inc}{$endif}
{$include elfwriter.inc}
{$include pewriter.inc}   { --os=windows: PE32+; uses writeELF's layout helpers and ApplyImageFixups }
{$include elfreader.inc}   { reads an ELF64 relocatable object. AFTER elfwriter.inc: it uses LoadFile, whose body lives there, and AIntToStr from util.inc. Route 2 of feature-a-pxx-cannot-link-its-own-objects starts here -- the reader is the one stage whose correctness every later stage depends on and none can check. }
{$include dce.inc}      { reachability-gated dead-code elimination — after every emitter, before the writer RUNS.
                          AFTER elfwriter.inc in DECLARATION order, which is a different thing: under --emit-obj
                          the pass's root set has to be the object's export surface, and that surface is decided
                          by ObjProcIsExported. Asking it, rather than restating `ProcCdecl and not
                          ProcCStaticLink` here, is the point -- a second copy of an export policy is a copy that
                          drifts, and the one it would drift from is what the symbol table emits. elfwriter.inc
                          names nothing from dce.inc, so the edge only points one way. }
{$include rtti_emit.inc}
{$include resources_emit.inc}
{$ifndef PXX_NO_CFRONT}{$include cpreproc.inc}{$endif}
{$include asmfront.inc}
{$include gasfront.inc}   { GNU as sources (.S/.s) -> ET_REL; reads instructions through asmatt.inc }

{ ===== Toolchain CLI: --version / --where / --list-targets / --list-libraries
        / --doctor / --help =====

  Every one of these is a FLAG on the compiler binary rather than a helper
  script, because a flag is always present after an install, needs no PATH of its
  own, and documents itself in --help. feature-toolchain-cli-ux.

  They answer before any source file is required — `pxx --where` with no
  arguments is exactly the case someone reaches for when units are not found. }

procedure ApplyNativeKernel;
{ Native mode: with no --os=, a hosted build for this compiler's own CPU
  targets this compiler's own OS -- the compiler built for Windows makes
  .exe files, the one built for FreeBSD makes FreeBSD programs. Another
  --target= (or an ESP/WASI platform) keeps Linux, the cross default. On
  the Linux build NativeKernel is KERNEL_LINUX and this changes nothing. }
begin
  if KernelExplicit then Exit;
  if (TargetPlatform = PLATFORM_POSIX) and (TargetArch = NativeArch) then
    TargetKernel := NativeKernel;
end;

procedure DeriveTargetPlatform;
{ Settle TargetPlatform from the target, unless --platform= set it explicitly.

  Shared by the real compile path and by `pxx --where` for the same reason
  AddDefaultPasUnitDirs itself was extracted: --where must report the list a
  real compile builds, and the way that promise breaks is a second copy of the
  rule. --where answers from INSIDE the argument loop (it Halts there), so
  without this call it saw the pre-derivation default POSIX and reported the
  posix PAL for `--target=xtensa`, which really compiles against the esp one.

  Idempotent: PlatformExplicit gates it, and re-deriving yields the same value.

  bug-a-the-posix-pal-dir-is-added-on-esp-platform-targets }
begin
  if PlatformExplicit then Exit;
  { riscv32 is dual-role: bare ESP32-C3 (--esp-profile=bare) OR hosted linux
    (qemu-user) -- only the bare profile is esp. xtensa has no hosted leg. }
  { A NAMED chip (`--target=esp32c3`) is esp too. decide-esp-soc-axis-and-
    capability-table ratified exactly that -- "the SoC target IMPLIES arch +
    platform=esp + the capability row" -- and this rule never learned it, so
    the chip name fell through to POSIX and built a hosted-linux object with
    raw ecalls: measured 2026-09-24, `--target=esp32c3 --emit-obj` of a printf
    hello had ZERO undefined symbols, i.e. nothing an IDF image could supply.
    Only the GENERIC riscv32 is dual-role. }
  if EspBareBoot or (TargetArch = TARGET_XTENSA) or SocExplicit then
    TargetPlatform := PLATFORM_ESP
  else if TargetArch = TARGET_WASM32 then
    TargetPlatform := PLATFORM_WASI
  else
    TargetPlatform := PLATFORM_POSIX;
end;

procedure AddMainPackageParentDir;
{ `pkg/__main__.py` is how a package is RUN (`python3 -m pkg`), and CPython then
  has the directory ABOVE pkg on sys.path, so `from pkg.sub.mod import X` --
  an absolute import of the program's own package -- resolves. pxx put only the
  main file's own directory in reach, so every absolute self-import missed and
  surfaced far away: That Space Program's tsp/ephem/__init__.py,
  `from tsp.ephem.spk import (SPK, ...)`, was "undefined variable (SPK)".
  Only when the main file is named __main__ and its directory really is a
  package (has __init__), so an ordinary script gains no search root. Appended
  after any user -Fu, before the defaults. }
var dir, parent: AnsiString;
begin
  if (CurSrcBaseName <> '__main__') then Exit;
  dir := SourceFileDir;
  if dir = '' then dir := './';
  if not (PySourceExists(dir + '__init__.py') or
          PySourceExists(dir + '__init__.npy')) then Exit;
  parent := dir + '../';
  NormalizePath(parent);
  if parent = '' then parent := './';
  AddPasUnitDir(parent);
end;

procedure AddDefaultPasUnitDirs;
{ The PAL search roots the default RTL needs (platform_backend lives under
  lib/rtl/platform/<pal>/), appended AFTER any user -Fu so an explicit override
  still wins. BARE ESP targets have no RTL at all and are excluded; every other
  platform gets the PAL its TargetPlatform names -- see the `pal` note below.

  Extracted from the main body so `pxx --where` reports the same list a real
  compile builds — a diagnostic that re-derives the search path is a diagnostic
  that goes stale silently (feature-toolchain-cli-ux). Idempotent enough for
  --where's purposes: it is called once per process either way. }
var libpath, one, home, pal: AnsiString;
    i: Integer;
begin
  { Tier 2a: PXX_LIBPATH — colon-separated extra unit roots. Added HERE, which
    puts them after any -Fu (parsed earlier) and before the exe-dir defaults
    below: exactly the tier order the ticket specifies, with no sorting pass. }
  libpath := PxxGetEnv('PXX_LIBPATH');
  if Length(libpath) > 0 then
  begin
    one := '';
    for i := 1 to Length(libpath) + 1 do
    begin
      if (i > Length(libpath)) or (libpath[i] = ':') then
      begin
        if Length(one) > 0 then
        begin
          if one[Length(one)] <> '/' then one := one + '/';
          AddPasUnitDir(one);
        end;
        one := '';
      end
      else
        one := one + libpath[i];
    end;
  end;

  { Tier 3: pxx.cfg `unitpath` lines, below the env tier and above the defaults. }
  PxxCfgLoad;
  for i := 0 to PxxCfgUnitCount - 1 do
    AddPasUnitDir(PxxCfgUnitPaths[i]);

  if NoDefaultRtl or TargetIsEspClass then Exit;

  { WHICH PAL this platform wants. The axis is TargetPlatform; it is NOT
    TargetIsEspClass, which has meant "bare metal, no RTL" since cbfdb5de8.
    The two agree everywhere except the non-bare ESP profile -- xtensa under
    IDF, riscv32 --platform=esp -- which wants the esp backend and was
    silently handed the posix one, whose raw Linux syscalls under FreeRTOS are
    the failure bug-esp-idf-heap-linux-mmap-ecall already recorded once.

    Selected once into `pal` rather than branched at each of the four
    spellings below: the four are the same decision, and the way this stays
    correct is that there is one place to change, not four that can drift
    (devdocs/dev/normalise-dont-special-case.md).

    Bare ESP never reaches here -- it took the Exit above -- so this is only
    ever choosing between a hosted-POSIX and an ESP-platform build.

    bug-a-the-posix-pal-dir-is-added-on-esp-platform-targets }
  if TargetPlatform = PLATFORM_ESP then pal := 'esp/'
  else if TargetPlatform = PLATFORM_WASI then pal := 'wasi/'
  else pal := 'posix/';

  { An explicit -Fu for another platform's PAL wins, by design; say so, because
    what follows is an unknown SYS_ constant deep inside the RTL.
    bug-a-an-explicit-pal-dir-that-contradicts-the-target-platform-fails-deep-in-the-rtl-with-no-diagnostic }
  for i := 0 to PasUnitDirCount - 1 do
  begin
    one := '';
    if Pos('/rtl/platform/esp/', '/' + PasUnitDirs[i]) > 0 then one := 'esp/'
    else if Pos('/rtl/platform/wasi/', '/' + PasUnitDirs[i]) > 0 then one := 'wasi/'
    else if Pos('/rtl/platform/posix/', '/' + PasUnitDirs[i]) > 0 then one := 'posix/';
    if (one <> '') and (one <> pal) then
      writeln(StdErr, 'pascal26: warning: -Fu', PasUnitDirs[i], ' is not the platform directory of this target, which is lib/rtl/platform/', pal);
  end;

  { Tier 2b: PXX_HOME's PAL dir, matching ResolveToolchainDirs' override. Same
    all-or-nothing rule — when PXX_HOME is set, the exe-dir guesses below are
    not appended as a silent second chance. }
  home := PxxGetEnv('PXX_HOME');
  if Length(home) = 0 then home := PxxCfgHome;   { tier 3, same all-or-nothing }
  if Length(home) > 0 then
  begin
    if home[Length(home)] <> '/' then home := home + '/';
    AddPasUnitDir(home + 'lib/rtl/platform/' + pal);
    Exit;
  end;

  { ExeDir-anchored (the installed layout: <root>/compiler/ -> ../lib/...) plus
    a CWD-relative fallback, mirroring ParseUsesUnit's own search chain. The
    latter covers the self-host tests, which run a /tmp copy of the compiler
    with CWD at the repo root, so ExeDir-relative ('/tmp/../lib/...') misses. }
  if ExeDir <> '' then
  begin
    AddPasUnitDir(ExeDir + '../lib/rtl/platform/' + pal);
    { The STABLE binary lives at <root>/stable_linux_amd64/<profile>/, two
      levels down, so its '../lib' misses. Add the two-levels-up spelling as
      well rather than probe: an extra non-existent search dir costs one
      failed open, and getting this wrong made `uses SysUtils` resolve and
      then die on its own `uses platform_backend`
      (bug-a-uses-sysutils-silently-no-ops-when-the-rtl-is-not-on-the-search-path). }
    AddPasUnitDir(ExeDir + '../../lib/rtl/platform/' + pal);
  end;
  AddPasUnitDir('lib/rtl/platform/' + pal);
end;

{ BUILD IDENTITY — which compiler this is, for a bug report.

  The binary cannot carry its own hash, and embedding a source sha at build
  time would make the bytes depend on the git state, so a tarball rebuilt by
  selfcheck.sh (no .git) would no longer reproduce MANIFEST.sha256. So the
  identity is computed at run time instead: the SHA-256 of /proc/self/exe,
  which is exactly what `sha256sum` of the binary prints, then looked up in
  the ledgers that already name binaries by that hash:

    a checkout   stable_linux_amd64/default/pin.log (one line per pin: the
                 version, the binary's sha256, the source commit), and
                 compiler/.pascal26.fixedpoint (the last `make` build);
    a tarball    MANIFEST.sha256 (the shipped binaries) and RELEASE-ID
                 (tag, codename, source commit, pin), both written by
                 tools/release.sh.

  Nothing is claimed that a ledger does not confirm by hash: a binary that
  matches none of them says so rather than borrowing a nearby VERSION file. }

var
  BidBuf: array[0..65535] of Byte;
  BidW: array[0..63] of Int64;
  BidH: array[0..7] of Int64;

const
  BidK: array[0..63] of Int64 = (
    $428a2f98, $71374491, $b5c0fbcf, $e9b5dba5, $3956c25b, $59f111f1, $923f82a4, $ab1c5ed5,
    $d807aa98, $12835b01, $243185be, $550c7dc3, $72be5d74, $80deb1fe, $9bdc06a7, $c19bf174,
    $e49b69c1, $efbe4786, $0fc19dc6, $240ca1cc, $2de92c6f, $4a7484aa, $5cb0a9dc, $76f988da,
    $983e5152, $a831c66d, $b00327c8, $bf597fc7, $c6e00bf3, $d5a79147, $06ca6351, $14292967,
    $27b70a85, $2e1b2138, $4d2c6dfc, $53380d13, $650a7354, $766a0abb, $81c2c92e, $92722c85,
    $a2bfe8a1, $a81a664b, $c24b8b70, $c76c51a3, $d192e819, $d6990624, $f40e3585, $106aa070,
    $19a4c116, $1e376c08, $2748774c, $34b0bcb5, $391c0cb3, $4ed8aa4a, $5b9cca4f, $682e6ff3,
    $748f82ee, $78a5636f, $84c87814, $8cc70208, $90befffa, $a4506ceb, $bef9a3f7, $c67178f2);

{ 32-bit words held in Int64 and masked, so the arithmetic is the same under
  FPC (the seed) and under pxx, whatever each does with Cardinal overflow. The
  rotations are written out inline rather than called: a call per rotation was
  600 calls a block and most of the time --version took. }
procedure BidBlock(off: Integer);
var i: Integer; a, b, c, d, e, f, g, h, t1, t2, x: Int64;
begin
  for i := 0 to 15 do
    BidW[i] := (Int64(BidBuf[off + 4 * i]) shl 24) or (Int64(BidBuf[off + 4 * i + 1]) shl 16) or
               (Int64(BidBuf[off + 4 * i + 2]) shl 8) or Int64(BidBuf[off + 4 * i + 3]);
  for i := 16 to 63 do
  begin
    x := BidW[i - 15] or (BidW[i - 15] shl 32);
    t1 := ((x shr 7) xor (x shr 18) xor (BidW[i - 15] shr 3)) and $FFFFFFFF;
    x := BidW[i - 2] or (BidW[i - 2] shl 32);
    t2 := ((x shr 17) xor (x shr 19) xor (BidW[i - 2] shr 10)) and $FFFFFFFF;
    BidW[i] := (BidW[i - 16] + t1 + BidW[i - 7] + t2) and $FFFFFFFF;
  end;
  a := BidH[0]; b := BidH[1]; c := BidH[2]; d := BidH[3];
  e := BidH[4]; f := BidH[5]; g := BidH[6]; h := BidH[7];
  for i := 0 to 63 do
  begin
    { a 32-bit rotate right by n is bits n..n+31 of the word doubled }
    x := e or (e shl 32);
    t1 := (h + (((x shr 6) xor (x shr 11) xor (x shr 25)) and $FFFFFFFF) +
           ((e and f) xor ((e xor $FFFFFFFF) and g)) + BidK[i] + BidW[i]) and $FFFFFFFF;
    x := a or (a shl 32);
    t2 := ((((x shr 2) xor (x shr 13) xor (x shr 22)) and $FFFFFFFF) +
           ((a and b) xor (a and c) xor (b and c))) and $FFFFFFFF;
    h := g; g := f; f := e;
    e := (d + t1) and $FFFFFFFF;
    d := c; c := b; b := a;
    a := (t1 + t2) and $FFFFFFFF;
  end;
  BidH[0] := (BidH[0] + a) and $FFFFFFFF; BidH[1] := (BidH[1] + b) and $FFFFFFFF;
  BidH[2] := (BidH[2] + c) and $FFFFFFFF; BidH[3] := (BidH[3] + d) and $FFFFFFFF;
  BidH[4] := (BidH[4] + e) and $FFFFFFFF; BidH[5] := (BidH[5] + f) and $FFFFFFFF;
  BidH[6] := (BidH[6] + g) and $FFFFFFFF; BidH[7] := (BidH[7] + h) and $FFFFFFFF;
end;

{ Lower-case hex SHA-256 of a file, as sha256sum prints it; '' if unreadable. }
function BidFileSha256(const path: AnsiString): AnsiString;
const HexD: AnsiString = '0123456789abcdef';
var fd, got, fill, off, i, j: Integer; total: Int64;
begin
  BidFileSha256 := '';
  fd := sysopen(path, 0);
  if fd < 0 then Exit;
  BidH[0] := $6a09e667; BidH[1] := $bb67ae85; BidH[2] := $3c6ef372; BidH[3] := $a54ff53a;
  BidH[4] := $510e527f; BidH[5] := $9b05688c; BidH[6] := $1f83d9ab; BidH[7] := $5be0cd19;
  total := 0;
  fill := 0;
  repeat
    got := sysread(fd, BidBuf[fill], 65536 - fill);
    if got < 0 then begin sysclose(fd); Exit; end;
    total := total + got;
    fill := fill + got;
    off := 0;
    while fill - off >= 64 do
    begin
      BidBlock(off);
      off := off + 64;
    end;
    { carry the partial block to the front }
    for i := 0 to fill - off - 1 do BidBuf[i] := BidBuf[off + i];
    fill := fill - off;
  until got = 0;
  sysclose(fd);
  { padding: 0x80, zeros, the 64-bit big-endian bit length }
  BidBuf[fill] := $80;
  fill := fill + 1;
  if fill > 56 then
  begin
    while fill < 64 do begin BidBuf[fill] := 0; fill := fill + 1; end;
    BidBlock(0);
    fill := 0;
  end;
  while fill < 56 do begin BidBuf[fill] := 0; fill := fill + 1; end;
  total := total * 8;
  for i := 0 to 7 do BidBuf[56 + i] := (total shr (8 * (7 - i))) and $FF;
  BidBlock(0);
  for i := 0 to 7 do
    for j := 7 downto 0 do
      BidFileSha256 := BidFileSha256 + HexD[((BidH[i] shr (4 * j)) and $F) + 1];
end;

{ A whole small text file ('' if absent). The ledgers are a few hundred lines. }
function BidReadText(const path: AnsiString): AnsiString;
var fd, got: Integer; chunk: AnsiString;
begin
  BidReadText := '';
  fd := sysopen(path, 0);
  if fd < 0 then Exit;
  repeat
    got := sysread(fd, BidBuf[0], 65536);
    if got > 0 then
    begin
      SetLength(chunk, got);
      Move(BidBuf[0], chunk[1], got);
      BidReadText := BidReadText + chunk;
    end;
  until got <= 0;
  sysclose(fd);
end;

{ The whitespace-separated fields of the line of `text` that contains `key`
  as a whole field; '' if no line does. }
function BidLineWith(const text, key: AnsiString): AnsiString;
var i, st: Integer; line: AnsiString;
begin
  BidLineWith := '';
  i := 1;
  while i <= Length(text) do
  begin
    st := i;
    while (i <= Length(text)) and (text[i] <> #10) do i := i + 1;
    line := ' ' + Copy(text, st, i - st) + ' ';
    if (Pos(' ' + key + ' ', line) > 0) then
    begin
      BidLineWith := line;
      Exit;
    end;
    i := i + 1;
  end;
end;

{ Field n (1-based) of a space/tab-separated line. }
function BidField(const line: AnsiString; n: Integer): AnsiString;
var i, k, st: Integer;
begin
  BidField := '';
  i := 1; k := 0;
  while i <= Length(line) do
  begin
    while (i <= Length(line)) and ((line[i] = ' ') or (line[i] = #9) or (line[i] = #13)) do i := i + 1;
    if i > Length(line) then Exit;
    st := i;
    while (i <= Length(line)) and not ((line[i] = ' ') or (line[i] = #9) or (line[i] = #13)) do i := i + 1;
    k := k + 1;
    if k = n then begin BidField := Copy(line, st, i - st); Exit; end;
  end;
end;

{ The value after `key` in a RELEASE-ID line `key value...`. }
function BidRelVal(const text, key: AnsiString): AnsiString;
var line: AnsiString; p: Integer;
begin
  line := BidLineWith(text, key);
  BidRelVal := '';
  if (line = '') or (BidField(line, 1) <> key) then Exit;
  p := Pos(key, line) + Length(key);
  while (p <= Length(line)) and (line[p] = ' ') do p := p + 1;
  BidRelVal := Copy(line, p, Length(line) - p);
end;

{ Prints the `build:` lines. `indent` lines them up under the caller's report. }
procedure PrintBuildIdentity(const indent: AnsiString);
var sha, dir, root, text, line, ver, src, rel: AnsiString; i, n: Integer; found: Boolean;
begin
  sha := BidFileSha256('/proc/self/exe');
  if sha = '' then sha := BidFileSha256(ParamStr(0));
  if sha = '' then sha := BidFileSha256(ParamStr(0) + '.exe');
  if sha = '' then
  begin
    WriteLn(indent, 'build:       (cannot find this binary to hash it: no /proc/self/exe, and argv[0] is not a path to it)');
    Exit;
  end;
  WriteLn(indent, 'build:       sha256 ', Copy(sha, 1, 12), '   (sha256sum of this binary, first 12)');
  found := False;
  dir := GetFilePath(ParamStr(0));
  { <root>/compiler/<binary> in a checkout or a tarball; the pinned binary is
    one level deeper, <root>/stable_linux_amd64/default/<binary>. }
  for n := 1 to 2 do
  begin
    if n = 1 then root := dir + '../' else root := dir + '../../';
    text := BidReadText(root + 'stable_linux_amd64/default/pin.log');
    line := BidLineWith(text, sha);
    if line <> '' then
    begin
      ver := ''; src := '';
      i := 1;
      while BidField(line, i) <> '' do
      begin
        if BidField(line, i + 1) = sha then ver := BidField(line, i);
        i := i + 1;
      end;
      src := BidField(line, i - 1);
      if Length(src) <> 40 then src := '';
      WriteLn(indent, 'pin:         ', ver, '   (stable_linux_amd64/default/pin.log names this binary)');
      if src <> '' then WriteLn(indent, 'source:      ', Copy(src, 1, 12), '   (the commit that pin was cut from)');
      found := True;
      Break;
    end;
    text := BidReadText(root + 'MANIFEST.sha256');
    if BidLineWith(text, sha) <> '' then
    begin
      text := BidReadText(root + 'RELEASE-ID');
      rel := BidRelVal(text, 'tag');
      if rel = '' then
        WriteLn(indent, 'release:     a release bundle''s binary   (MANIFEST.sha256 names it; no RELEASE-ID)')
      else
      begin
        line := BidRelVal(text, 'codename');
        if line <> '' then rel := rel + ' "' + line + '"';
        WriteLn(indent, 'release:     ', rel, '   (MANIFEST.sha256 names this binary)');
        line := BidRelVal(text, 'pin');
        if line <> '' then WriteLn(indent, 'pin:         ', line);
        line := BidRelVal(text, 'source');
        if line <> '' then WriteLn(indent, 'source:      ', Copy(line, 1, 12), '   (the commit the release was built from)');
      end;
      found := True;
      Break;
    end;
    text := BidReadText(root + 'compiler/.pascal26.fixedpoint');
    if BidLineWith(text, sha) <> '' then
    begin
      WriteLn(indent, 'local:       the last `make compiler/pascal26` in this checkout (not a pin or release)');
      WriteLn(indent, 'sources:     srchash ', Copy(BidField(BidLineWith(text, 'srchash'), 2), 1, 12),
              '   (compiler/.pascal26.fixedpoint)');
      found := True;
      Break;
    end;
  end;
  if not found then
    WriteLn(indent, 'local:       not a pin or a release binary (no ledger next to it names this hash)');
end;

procedure PrintVersionInfo;
begin
  WriteLn('pxx (pascal26) — self-hosting Pascal-dialect compiler');
  WriteLn('  generation:  ', PXX_GENERATION, '   (the value {$IF PXX_VERSION >= n} tests)');
  WriteLn('  frontends:   pascal c nilpy rust zig ada basic fortran algol erlang lolcode whitespace');
  WriteLn('  host:        ', ArchName(NativeArch), ' ', KernelOsNameOf(NativeKernel),
          '   (what this binary runs on, and the default target)');
  PrintBuildIdentity('  ');
end;

function WhichOnPath(const what: AnsiString): AnsiString; forward;

function ObjOrSoWord: AnsiString;
begin
  if EmitSharedMode then ObjOrSoWord := 'shared-library output (--shared, .so)'
  else ObjOrSoWord := 'object output (--emit-obj, .o)';
end;

procedure PrintTargetList;
{ Honest about the ways a target can be missing: a backend can be COMPILED
  OUT (-dPXX_NO_I386 / -dPXX_NO_ARM32), and a target that emits perfectly well
  may still not RUN here. The "runs here" column is answered for THIS host
  (the compiler's own CPU and OS, see NativeArch/NativeKernel) and probes PATH
  for the tool that would run it (qemu-user, Wine), so it is the same answer
  `--doctor` gives, not a recital that only holds on an x86-64 Linux box. }
var i: Integer;
  function ListPad(const s: AnsiString; w: Integer): AnsiString;
  var r: AnsiString;
  begin
    r := s;
    while Length(r) < w do AppendChar(r, ' ');
    ListPad := r;
  end;
  function CpuRuns(arch: Integer; const qemu: AnsiString): AnsiString;
  begin
    if arch = NativeArch then CpuRuns := 'yes'
    else if (arch = TARGET_I386) and (NativeArch = TARGET_X86_64)
            and (NativeKernel = KERNEL_LINUX) then CpuRuns := 'yes'
    else if NativeKernel <> KERNEL_LINUX then CpuRuns := 'no'
    else if Length(WhichOnPath(qemu)) > 0 then CpuRuns := 'via ' + qemu
    else CpuRuns := 'needs ' + qemu;
  end;
  procedure CpuRow(arch: Integer; const name, qemu, notes: AnsiString);
  var n: AnsiString;
  begin
    n := name;
    if arch = NativeArch then n := n + ' (default)';
    WriteLn(ListPad(n, 24), ListPad(CpuRuns(arch, qemu), 20), notes);
  end;
  procedure OsRow(k: Integer; const name, cpus, notes: AnsiString);
  var n, runs: AnsiString;
  begin
    n := name;
    if k = NativeKernel then n := n + ' (default)';
    if k = NativeKernel then runs := 'yes'
    else if (k = KERNEL_WINDOWS) and (Length(WhichOnPath('wine64')) > 0) then runs := 'via wine64'
    else if (k = KERNEL_WINDOWS) and (Length(WhichOnPath('wine')) > 0) then runs := 'via wine'
    else if k = KERNEL_WINDOWS then runs := 'needs wine, or Windows'
    else if k = KERNEL_LINUX then runs := 'no (a Linux box or VM)'
    else runs := 'no (a VM)';
    WriteLn(ListPad(n, 24), ListPad(runs, 24), ListPad(cpus, 16), notes);
  end;
begin
  WriteLn('target                  runs on this host   notes');
  CpuRow(TARGET_X86_64, 'x86_64', 'qemu-x86_64', 'native');
{$ifdef PXX_NO_I386}
  WriteLn('i386                    (not built)         backend compiled out (-dPXX_NO_I386)');
{$else}
  CpuRow(TARGET_I386, 'i386', 'qemu-i386', '32-bit');
{$endif}
  CpuRow(TARGET_AARCH64, 'aarch64', 'qemu-aarch64', '');
{$ifdef PXX_NO_ARM32}
  WriteLn('arm32                   (not built)         backend compiled out (-dPXX_NO_ARM32)');
{$else}
  CpuRow(TARGET_ARM32, 'arm32', 'qemu-arm', '');
{$endif}
  CpuRow(TARGET_RISCV32, 'riscv32', 'qemu-riscv32', '');
  WriteLn('xtensa                  no                  ESP32/S2/S3 — flash it');
  if Length(WhichOnPath('wasmtime')) > 0 then
    WriteLn('wasm32                  via wasmtime        WebAssembly (WASI): Pascal, C and Nil Python')
  else
    WriteLn('wasm32                  needs wasmtime      WebAssembly (WASI): Pascal, C and Nil Python');
  WriteLn;
  WriteLn('--os=                   runs on this host       CPUs            notes');
  OsRow(KERNEL_LINUX, 'linux', 'all of the above', '');
  OsRow(KERNEL_FREEBSD, 'freebsd', 'x86_64 aarch64', 'EXPERIMENTAL');
  OsRow(KERNEL_OPENBSD, 'openbsd', 'x86_64 aarch64', 'EXPERIMENTAL; libc, or --rtl-raw');
  OsRow(KERNEL_NETBSD, 'netbsd', 'x86_64 aarch64', 'EXPERIMENTAL');
  OsRow(KERNEL_DRAGONFLY, 'dragonfly', 'x86_64', 'EXPERIMENTAL');
  OsRow(KERNEL_MINIX, 'minix', 'i386', 'EXPERIMENTAL; no threads');
  OsRow(KERNEL_WINDOWS, 'nt', 'x86_64', 'EXPERIMENTAL; alias windows; .exe');
  WriteLn;
  WriteLn('default: ', ArchName(NativeArch), ' ', KernelOsNameOf(NativeKernel),
          ' (this compiler''s own platform; --target= and --os= choose another)');
  WriteLn;
  WriteLn('ESP SoC names (imply their arch, and --platform=esp):');
  Write('  ');
  for i := 1 to SOC_LAST do
  begin
    Write(SocName(i));
    if i < SOC_LAST then Write(' ');
  end;
  WriteLn;
end;

function WhereDirExists(const dir: AnsiString): Boolean;
{ open(O_RDONLY) on a directory succeeds on Linux — we never read it, so that is
  the whole existence test, and it needs no new PAL surface. }
var f: Integer;
    p: AnsiString;
begin
  p := dir;
  WhereDirExists := False;
  if Length(p) = 0 then Exit;
  f := sysopen(p, 0);
  if f >= 0 then
  begin
    sysclose(f);
    WhereDirExists := True;
  end;
end;

procedure ShowWhereDir(const dir, tag: AnsiString);
begin
  Write('  ', dir);
  if not WhereDirExists(dir) then Write('   [MISSING]');
  if Length(tag) > 0 then Write('   ', tag);
  WriteLn;
end;

procedure PrintWhere;
{ What the compiler ACTUALLY resolves, not a second copy of the rule. Every path
  below comes from calling the same routines a real compile calls
  (AddDefaultPasUnitDirs / ResolveToolchainDirs / AddDefaultCIncludeDirs), so
  this cannot drift from the search it describes — which is the whole value: a
  "unit not found" is nearly always this list not containing what was expected,
  and a stale diagnostic sends the reader hunting in the wrong place.

  Non-existent entries are printed too, and marked. The two-levels-up spellings
  exist because the pinned stable binary sits one directory deeper than
  compiler/pascal26; seeing which of the pair resolved is the diagnosis. }
var i: Integer;
    whereExe, cdir, bdir, rtldir, lcldir, asmdir: AnsiString;
begin
  whereExe := ParamStr(0);
  ExeDir := GetFilePath(whereExe);
  { Before the first line of the report, so a config file's own warnings sit
    above the report rather than inside it. }
  PxxCfgLoad;
  WriteLn('binary:      ', whereExe);
  if ExeDir = '' then
    WriteLn('exe dir:     (none — invoked by bare name; all roots fall back to CWD-relative)')
  else
    WriteLn('exe dir:     ', ExeDir);
  WriteLn;

  WriteLn('Environment (tier 2 — overrides the exe-dir defaults, loses to -Fu/-I):');
  whereExe := PxxGetEnv('PXX_HOME');
  if Length(whereExe) = 0 then
    WriteLn('  PXX_HOME     (unset)   [exe-dir defaults in effect]')
  else
    WriteLn('  PXX_HOME     ', whereExe);
  whereExe := PxxGetEnv('PXX_LIBPATH');
  if Length(whereExe) = 0 then
    WriteLn('  PXX_LIBPATH  (unset)')
  else
    WriteLn('  PXX_LIBPATH  ', whereExe, '   [colon-separated extra unit roots]');
  whereExe := PxxGetEnv('PXX_CONFIG');
  if Length(whereExe) = 0 then
    WriteLn('  PXX_CONFIG   (unset)   [else ./pxx.cfg, ~/.config/pxx/pxx.cfg, <exe dir>/pxx.cfg]')
  else
    WriteLn('  PXX_CONFIG   ', whereExe);
  WriteLn;

  PxxCfgLoad;
  WriteLn('Config file (tier 3 — first of the four candidates that exists wins):');
  if Length(PxxCfgPath) = 0 then
    WriteLn('  (none found — exe-dir defaults in effect)')
  else
  begin
    WriteLn('  ', PxxCfgPath);
    if Length(PxxCfgHome) > 0 then
      WriteLn('    home      ', PxxCfgHome);
    for i := 0 to PxxCfgUnitCount - 1 do
      WriteLn('    unitpath  ', PxxCfgUnitPaths[i]);
    for i := 0 to PxxCfgIncCount - 1 do
      WriteLn('    incpath   ', PxxCfgIncPaths[i]);
    if (Length(PxxCfgHome) = 0) and (PxxCfgUnitCount = 0) and (PxxCfgIncCount = 0) then
      WriteLn('    (no directives — nothing from this file is in effect)');
  end;
  WriteLn;

  ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);
  WriteLn('Library roots (as ParseUsesUnit resolves them):');
  ShowWhereDir(rtldir, '[RTL]');
  ShowWhereDir(lcldir, '[PCL]');
  ShowWhereDir(asmdir, '[asmcore]');
  ShowWhereDir(bdir, '[builtin units]');
  ShowWhereDir(cdir, '[compiler-local units]');
  WriteLn;

  { Settle the platform first: --where runs from inside the argument loop,
    before the main body's derivation, so without this it reports the PAL
    of a pre-derivation default rather than the one a compile would use. }
  DeriveTargetPlatform;
  ApplyNativeKernel;
  AddDefaultPasUnitDirs;
  WriteLn('Pascal unit search roots, in order (-Fu goes in FRONT of these):');
  if PasUnitDirCount = 0 then
    WriteLn('  (none — default RTL is off: --no-default-rtl, or an ESP target)');
  for i := 0 to PasUnitDirCount - 1 do
    ShowWhereDir(PasUnitDirs[i], '');
  WriteLn;

{$ifndef PXX_NO_CFRONT}
  AddDefaultCIncludeDirs;
  WriteLn('C <> include roots, in order (-I goes in FRONT of these):');
  if CIncludeDirCount = 0 then
    WriteLn('  (none — -nostdinc)');
  for i := 0 to CIncludeDirCount - 1 do
    ShowWhereDir(CIncludeDirs[i], '');
  WriteLn;

  { …and the tier BELOW those: the host's own headers, searched last and only
    for a native build. Listed because two of these entries are DISCOVERED
    (gcc's and clang's versioned freestanding roots) rather than written into
    the source, and a search list you cannot see is one you cannot debug — the
    hardcoded versions they replaced had gone stale without anyone noticing.
    feature-dynamic-include-paths-config }
  BuildCSysIncludeDirs;
  WriteLn('Host system <> fallback roots, searched LAST (native only, off under -nostdinc or --no-host-include):');
  if (TargetArch <> TARGET_X86_64) or NoStdInc then
    { …and then say NOTHING else. Printing the note and the list together reads
      as a contradiction, and a reader chasing a missing header would take the
      list as the answer. }
    WriteLn('  (not searched: cross target, or -nostdinc)')
  else if NoHostInc then
    WriteLn('  (not searched: --no-host-include / PXX_NO_HOST_INCLUDE=1)')
  else
    for i := 0 to CSysIncludeCount - 1 do
      ShowWhereDir(CSysIncludeDirs[i], '');
  WriteLn;
{$endif}

  WriteLn('Tier order: -Fu/-I  >  PXX_HOME/PXX_LIBPATH  >  pxx.cfg  >  exe-dir defaults.');
  WriteLn('pxx.cfg knows home/unitpath/incpath. Defines and dialect mode are NOT a tier:');
  WriteLn('they come from a pxxlib.cfg in a library root (define/undef/mode), applying to');
  WriteLn('units under that tree only, and so cannot be listed here - the answer depends');
  WriteLn('on which unit is being compiled, not on this command line.');
  WriteLn('Note: -Fu / -I given BEFORE --where on this command line are listed;');
  WriteLn('ones given after it are not, because --where answers where it is read.');
end;

{ The first executable named `what` on $PATH, or '' — the whole of "is this
  tool installed?", answered without execve (the self-hosted compiler has none).
  sysopen(O_RDONLY) succeeds on an executable file, and a tool nobody may READ
  is not one this compiler could hand work to either. }
function PathListSep: Char;
begin
{$ifdef PXX_OS_WINDOWS}
  PathListSep := ';';
{$else}
  PathListSep := ':';
{$endif}
end;

function WhichOnPath(const what: AnsiString): AnsiString;
var pathVar, cand: AnsiString; i, start, f: Integer;
begin
  WhichOnPath := '';
  pathVar := PxxGetEnv('PATH');
  if Length(pathVar) = 0 then Exit;
  start := 1;
  for i := 1 to Length(pathVar) + 1 do
  begin
    if (i > Length(pathVar)) or (pathVar[i] = PathListSep) then
    begin
      if i > start then
      begin
        cand := '';
        while start < i do
        begin
          AppendChar(cand, pathVar[start]);
          Inc(start);
        end;
        if cand[Length(cand)] <> '/' then AppendChar(cand, '/');
        cand := cand + what;
        f := sysopen(cand, 0);
{$ifdef PXX_OS_WINDOWS}
        if f < 0 then
        begin
          cand := cand + '.exe';
          f := sysopen(cand, 0);
        end;
{$endif}
        if f >= 0 then
        begin
          sysclose(f);
          WhichOnPath := cand;
          Exit;
        end;
      end;
      start := i + 1;
    end;
  end;
end;

{ DirEntNames[0..DirEntCount-1], sorted, keeping only names ending in `ext` and
  with that extension stripped. Insertion sort: getdents order is the
  filesystem's, so an unsorted listing would differ between two machines
  holding identical trees, and a listing you cannot diff is a listing you
  cannot check. }
procedure DirEntKeepSorted(const ext: AnsiString);
var i, j, n, elen, dlen: Integer; tmp, nm: AnsiString; keep: Boolean;
begin
  elen := Length(ext);
  n := 0;
  for i := 0 to DirEntCount - 1 do
  begin
    nm := DirEntNames[i];
    dlen := Length(nm);
    keep := dlen > elen;
    if keep then
      for j := 1 to elen do
        if nm[dlen - elen + j] <> ext[j] then keep := False;
    if keep then
    begin
      SetLength(nm, dlen - elen);
      DirEntNames[n] := nm;
      Inc(n);
    end;
  end;
  DirEntCount := n;
  for i := 1 to DirEntCount - 1 do
  begin
    tmp := DirEntNames[i];
    j := i - 1;
    while (j >= 0) and (DirEntNames[j] > tmp) do
    begin
      DirEntNames[j + 1] := DirEntNames[j];
      Dec(j);
    end;
    DirEntNames[j + 1] := tmp;
  end;
end;

{ The sorted names in five 16-wide columns. A name too wide for its column
  ends the line rather than shifting every name after it: lib/pcl carries a
  29-character `mimic_reportlab_lib_pagesizes`, and one such entry would
  otherwise misalign the whole rest of the listing. }
procedure PrintDirEntColumns;
var i, col, pad: Integer; nm: AnsiString;
begin
  col := 0;
  for i := 0 to DirEntCount - 1 do
  begin
    nm := DirEntNames[i];
    Write('  ', nm);
    if Length(nm) >= 15 then
    begin
      WriteLn;
      col := 0;
    end
    else
    begin
      for pad := Length(nm) to 14 do Write(' ');
      Inc(col);
      if col = 5 then
      begin
        WriteLn;
        col := 0;
      end;
    end;
  end;
  if col <> 0 then WriteLn;
  if DirEntTruncated then
    WriteLn('  ... (listing truncated at ', MAX_DIRENT, ' entries)');
end;

procedure ShowLibraryDir(const dir, what: AnsiString);
begin
  WriteLn;
  if not WhereDirExists(dir) then
  begin
    WriteLn(what, ': ', dir, '   [MISSING]');
    Exit;
  end;
  PxxListDir(dir);
  DirEntKeepSorted('.pas');
  WriteLn(what, ' — ', DirEntCount, ' units in ', dir);
  PrintDirEntColumns;
end;

procedure PrintLibraries;
{ What can I `uses`? Answered by SCANNING the directories the compiler actually
  resolves, never from a list in this file: a hardcoded inventory drifts the
  first time somebody adds a unit, and a drifted inventory is worse than none
  because it is believed. The cost is that this says nothing about what each
  unit DOES — that is docs/'s job, and a one-line purpose per unit kept here
  would drift for the same reason. }
var cdir, bdir, rtldir, lcldir, asmdir: AnsiString;
begin
  ExeDir := GetFilePath(ParamStr(0));
  PxxCfgLoad;
  ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);
  WriteLn('libraries pxx can find from this binary');
  WriteLn('  (paths and their resolution order: pxx --where)');
  ShowLibraryDir(rtldir, 'RTL (Pascal runtime + stdlib)');
  ShowLibraryDir(lcldir, 'PCL (widgets / GUI)');
  ShowLibraryDir(bdir, 'builtin (linked into every program)');
  WriteLn;
  WriteLn('C: -I roots come from lib/crtl (headers in include/, sources in src/);');
  WriteLn('   system libraries are resolved by soname through /etc/ld.so.cache.');
  WriteLn;
  WriteLn('external integrations (not units in this tree — each needs its own toolchain):');
  WriteLn('  ESP-IDF     --target=xtensa|riscv32 --platform=esp --emit-obj, then build');
  WriteLn('              the .o into an IDF component; see examples/esp32/.');
  WriteLn('              bare-metal (no IDF) is --esp-profile=bare.');
  WriteLn('  Synapse     networking via the Delphi/Posix path — in progress; needs a');
  WriteLn('              Synapse checkout, see test/manual/try_synapse_compile.sh.');
end;

procedure ShowDoctorRow(const capability: AnsiString; have: Boolean;
                        const detail, needs: AnsiString);
var i: Integer;
begin
  Write('  ', capability);
  for i := Length(capability) to 27 do Write(' ');
  if have then Write('yes  ') else Write('NO   ');
  if have then WriteLn(detail) else WriteLn(needs);
end;

procedure PrintDoctor;
{ Capability, not inventory: every row is something you might TRY TO DO with
  this compiler, and the answer is what happens when you do. A row that is NO
  says what to install, because "qemu-aarch64: not found" three commands later
  is the same information delivered at the worst moment.

  Nothing here is fatal. pxx compiles and runs native programs with every row
  below missing — which is why the first row is stated rather than probed. }
var home, cdir, bdir, rtldir, lcldir, asmdir, p: AnsiString;
    f: Integer;
begin
  ExeDir := GetFilePath(ParamStr(0));
  PxxCfgLoad;
  ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);
  home := PxxGetEnv('HOME');
  WriteLn('pxx doctor — what this box can do with this binary');
  PrintBuildIdentity('');
  WriteLn;
  WriteLn('compile and run, this host:');
  ShowDoctorRow('native ' + ArchName(NativeArch) + ' programs', True,
                'always (' + KernelOsNameOf(NativeKernel) + ') — pxx writes the executable directly, no as/ld needed', '');
  ShowDoctorRow('Pascal RTL units', WhereDirExists(rtldir), rtldir,
                'RTL not found — set PXX_HOME, or `home <dir>` in pxx.cfg (pxx --where)');
  ShowDoctorRow('builtin units', WhereDirExists(bdir), bdir,
                'builtin/ not found — same fix as above; every program needs these');
  ShowDoctorRow('C system headers', WhereDirExists('/usr/include'), '/usr/include',
                'no /usr/include — the C frontend can still compile self-contained sources');
  p := '/etc/ld.so.cache';
  f := sysopen(p, 0);
  if f >= 0 then sysclose(f);
  ShowDoctorRow('C library discovery', f >= 0, '/etc/ld.so.cache (sonames resolved from it)',
                'no /etc/ld.so.cache — `uses` of a C shared library falls back to a built-in table');
  WriteLn;
  WriteLn('run programs built for another target (`--target=`):');
  p := WhichOnPath('qemu-i386');
  ShowDoctorRow('i386', Length(p) > 0, p, 'qemu-i386 not on PATH (qemu-user); i386 binaries still EMIT fine');
  p := WhichOnPath('qemu-aarch64');
  ShowDoctorRow('aarch64', Length(p) > 0, p, 'qemu-aarch64 not on PATH (qemu-user)');
  p := WhichOnPath('qemu-arm');
  ShowDoctorRow('arm32', Length(p) > 0, p, 'qemu-arm not on PATH (qemu-user)');
  p := WhichOnPath('qemu-riscv32');
  ShowDoctorRow('riscv32', Length(p) > 0, p, 'qemu-riscv32 not on PATH (qemu-user)');
  WriteLn;
  WriteLn('run programs built for another OS (`--os=`):');
  p := WhichOnPath('wine64');
  if Length(p) = 0 then p := WhichOnPath('wine');
  if NativeKernel = KERNEL_WINDOWS then
    ShowDoctorRow('nt (Windows .exe)', True, 'this host', '')
  else
    ShowDoctorRow('nt (Windows .exe)', Length(p) > 0, p, 'wine not on PATH; .exe files still EMIT fine');
  WriteLn('  the BSDs and Minix need that system (a VM: tools/vm/ in the source tree)');
  WriteLn;
  WriteLn('ESP32 (xtensa / riscv32 SoC targets):');
  ShowDoctorRow('ESP-IDF', WhereDirExists(home + '/esp/esp-idf'), home + '/esp/esp-idf',
                'no ~/esp/esp-idf — needed only to LINK and FLASH; --emit-obj works without it');
  ShowDoctorRow('Espressif toolchain', WhereDirExists(home + '/.espressif'), home + '/.espressif',
                'no ~/.espressif — cross gcc/qemu for the SoCs, installed by the IDF setup');
  WriteLn;
  WriteLn('development of pxx itself:');
  p := WhichOnPath('fpc');
  ShowDoctorRow('FPC seed', Length(p) > 0, p,
                'fpc not on PATH — needed ONLY for a cold bootstrap from source;');
  if Length(p) = 0 then
    WriteLn('                              `make compiler/pascal26` uses the pinned pxx binary');
  p := WhichOnPath('gdb');
  ShowDoctorRow('gdb (for -g)', Length(p) > 0, p, 'gdb not on PATH; -g still emits DWARF');
  p := WhichOnPath('gcc');
  ShowDoctorRow('gcc (differential oracle)', Length(p) > 0, p,
                'gcc not on PATH; only the C-vs-gcc comparison tests need it');
  WriteLn;
  WriteLn('nothing above is required to compile and run a program: every NO row');
  WriteLn('costs one capability, and the row says which.');
end;

{ An option nothing accepted. One we know by name has a bad VALUE, and saying
  "unknown option" sent the reader hunting for a typo in the name. }
procedure ReportBadOption(const option: AnsiString);
var p: Integer; nm, vals: AnsiString;
begin
  p := 1;
  while (p <= Length(option)) and (option[p] <> '=') do Inc(p);
  vals := '';
  if p <= Length(option) then
  begin
    nm := Copy(option, 1, p - 1);
    if nm = '--target' then
      vals := 'x86_64, i386, aarch64, arm32, riscv32, xtensa, wasm32, or an ESP chip such as esp32c3'
    else if nm = '--os' then vals := 'linux, freebsd, dragonfly, netbsd, openbsd, minix, nt'
    else if nm = '--platform' then vals := 'posix, esp, wasi'
    else if nm = '--xtensa-abi' then vals := 'call0, windowed'
    else if nm = '--xtensa-cpu' then vals := 'lx6'
    else if nm = '--esp-profile' then vals := 'bare'
    else if nm = '--gtk' then vals := '2, 3, 4';
  end;
  if vals = '' then
    writeln(StdErr, 'unknown option: ', option)
  else
    writeln(StdErr, 'bad value for ', nm, ': "', Copy(option, p + 1, Length(option) - p),
            '" (expected ', vals, ')');
end;

procedure PrintHelp;
begin
  PrintVersionInfo;
  WriteLn;
  WriteLn('usage: pxx [options] <source> [output]');
  WriteLn;
  WriteLn('information (no source file needed):');
  WriteLn('  --help, -h            this text');
  WriteLn('  --version             generation, frontends, host');
  WriteLn('  --where, --config     every path the compiler resolves, and where each came from');
  WriteLn('  --list-targets        the --target= values, and which run on this host');
  WriteLn('  --list-libraries      the units this binary can find, by directory');
  WriteLn('  --doctor              what this box can do — cross-run, ESP, gdb, FPC seed');
  WriteLn;
  WriteLn('common options:');
  WriteLn('  -O0 -O1 -O2 -O3       optimisation level (-O2 is the proven default)');
  WriteLn('  --function-sections   --emit-obj (x86-64): one .text.<name> section per function,');
  WriteLn('                        every cross-function reference a relocation, so a linker');
  WriteLn('                        can drop what the program never reaches (ld --gc-sections).');
  WriteLn('                        C globals and literals get .data.<name>/.bss.<name> the same');
  WriteLn('                        way, and C initialisers are baked (--c-static-data) unless');
  WriteLn('                        --no-c-static-data. The object''s symbols and exports are unchanged.');
  WriteLn('  --shared-runtime      --emit-obj (C): the object carries only its own code; the');
  WriteLn('                        C runtime is compiled once into a runtime object that');
  WriteLn('                        --link builds, caches (~/.cache/pxx) and adds itself. For');
  WriteLn('                        multi-object projects; default objects are self-contained.');
  WriteLn('  --freestanding        --emit-obj (C): code with no runtime under it, a kernel.');
  WriteLn('                        No .init_array/.fini_array, no crtl implementation pulled');
  WriteLn('                        in by a header, no signal stack; implies --function-sections');
  WriteLn('                        and --no-signals. Initialised C globals are placed in');
  WriteLn('                        .data with their values (and relocations); one that would');
  WriteLn('                        need run-time code is refused (nothing would run it).');
  WriteLn('  --private-runtime     --emit-obj: the object''s runtime is LOCAL, exports nothing');
  WriteLn('                        (as on ESP), for objects a loader loads (GRUB modules).');
  WriteLn('  --c-static-data       x86-64 C: initialised file-scope variables are .data at load');
  WriteLn('                        time, not stores run before main (implied by --freestanding,');
  WriteLn('                        and by --emit-obj --function-sections; --no-c-static-data).');
  WriteLn('  -OO                   source 1:1 -- emit what the source says, no folding at all.');
  WriteLn('                        A diagnostic reference, not a shipping mode: it emits calls');
  WriteLn('                        the program cannot reach, which -O0 and above prune.');
  WriteLn('  -g                    DWARF line info (x86-64)');
  WriteLn('  --target=<t>          cross-compile; see --list-targets. Without');
  WriteLn('                        --target/--os: this compiler''s own CPU and OS');
  WriteLn('                        (--version shows it as host:)');
  WriteLn('  -Fu<dir>              add a Pascal unit search root');
  WriteLn('  -Fi<dir>              add a {$I} include search root');
  WriteLn('  -I<dir>               add a C include search root');
  WriteLn('  -include <file>       preprocess <file> before the primary C source');
  WriteLn('  -d<NAME> -u<NAME>     define / undefine a conditional symbol');
  WriteLn('  -Mobjfpc              FPC objfpc mode by default');
  WriteLn('  --os=linux            Linux output (the default of the Linux build)');
  WriteLn('  --os=freebsd          FreeBSD/amd64 or arm64 output (EXPERIMENTAL): raw');
  WriteLn('                        syscalls via an in-program Linux-ABI translator;');
  WriteLn('                        alias --platform=freebsd');
  WriteLn('  --os=openbsd          OpenBSD 8.0/amd64 or arm64 output (EXPERIMENTAL):');
  WriteLn('                        the same design plus a syscall pin table');
  WriteLn('  --os=netbsd           NetBSD 11.1/amd64 or arm64 output (EXPERIMENTAL):');
  WriteLn('                        the same design');
  WriteLn('  --os=dragonfly        DragonFly BSD 6.4/x86-64 output (EXPERIMENTAL):');
  WriteLn('                        the same design');
  WriteLn('  --os=minix            Minix 3.4/i386 output (EXPERIMENTAL): the same');
  WriteLn('                        design over Minix message passing; no threads');
  WriteLn('  --os=nt, --os=windows Windows x64 console .exe (EXPERIMENTAL): the same');
  WriteLn('                        design over kernel32 and ws2_32; the default');
  WriteLn('                        output name gets .exe');
  WriteLn('  --rtl-libc            reach the kernel through libc syscall(3) rather');
  WriteLn('                        than the raw instruction (x86-64, opt-in). For');
  WriteLn('                        hosts that forbid raw syscalls outside libc;');
  WriteLn('                        rt_sigreturn and clone''s child stub stay raw.');
  WriteLn('  --rtl-raw             --os=openbsd: a static executable calling the');
  WriteLn('                        kernel directly instead of the default dynamic');
  WriteLn('                        one through libc');
  WriteLn('  --emit-obj            emit a relocatable .o instead of an executable');
  WriteLn('  --link [-o <out>] <obj>... [<out>]');
  WriteLn('                        link x86-64 objects that pxx --emit-obj wrote into a');
  WriteLn('                        static executable, with no external linker and no libc.');
  WriteLn('                        Supplies _start unless an object defines one. Drops');
  WriteLn('                        every section the entry cannot reach, as ld --gc-sections');
  WriteLn('                        does (--no-gc-sections keeps them); with --function-sections');
  WriteLn('                        objects that leaves one copy of the runtime. SCOPE:');
  WriteLn('                        pxx''s OWN objects -- a gcc/fpc object, an archive (.a)');
  WriteLn('                        or a shared object is refused by design, not missing.');
  { DERIVED, not transcribed. This line said "general objects:
    --target=xtensa|riscv32 only. on x86-64 only .asm sources" for months after
    x86-64 got a general writer and i386 got one after that -- a THIRD copy of
    the target set, stale in the place a user looks first, and still stale after
    the refusal message beside it had been hand-corrected. One copy of a set is
    maintained; three are not.
    bug-a-the-emit-obj-refusal-names-a-target-set-that-excludes-x86-64 }
  WriteLn('                        general objects: ' + EmitObjTargetList);
  WriteLn('                        (.asm sources: x86-64 only)');
  WriteLn('  --shared              emit a shared library');
  WriteLn('  --threadsafe          lock the heap and the I/O paths');
  WriteLn('  --native-int          Nil Python: every int has 64 bits, and more raises OverflowError;');
  WriteLn('                        leaves the big-integer code out (for small targets)');
  WriteLn;
  WriteLn('diagnostics:');
  WriteLn('  --strict-case --strict-overload --strict-operator --strict-python');
  WriteLn('  --strict-visibility   enforce private/protected across units');
  WriteLn('  --strict-fpc          all of the above at once (the FPC-parity umbrella)');
  WriteLn('  --mimic-fpc           adopt FPC''s define set for identity-probing headers');
  WriteLn('  --no-type-inference   Nil Python: keep every unannotated value dynamic (slower)');
  WriteLn('  --lib-warnings        Nil Python: also show warnings about pxx''s own modules');
  WriteLn('  --no-shims            a NilPy import resolves as if we shipped nothing of');
  WriteLn('                        our own for that name: BOTH the mimic_<module>');
  WriteLn('                        substitution AND the curated lib/rtl unit that serves');
  WriteLn('                        a Python module (math, json, re, zlib, ...). A host C');
  WriteLn('                        header is then reachable by its bare name.');
  WriteLn('  --debug --dump-ir --dump-rtti --dump-cpp --dump-pp --cxx17 --cxx17-ast');
  WriteLn;
  WriteLn('environment:');
  WriteLn('  PXX_HOME=<root>       install root; its lib/ and compiler/builtin/ replace');
  WriteLn('                        the ones guessed from the binary''s own directory');
  WriteLn('  PXX_LIBPATH=a:b       extra Pascal unit roots, after -Fu, before the defaults');
  WriteLn('  PXX_CONFIG=<file>     use this pxx.cfg instead of searching for one');
  WriteLn('  PXXDBG=<topics>       compiler-internal probes; PXXDBG=help lists the form');
  WriteLn('  --where prints every one of these as resolved, so start there.');
  WriteLn;
  { NAME THE FILE. "lives in docs/" sent a reader checking a flag to a tree
    of ~300 pages, and the cheaper check -- this text -- then said the flag
    did not exist. tools/help_coverage.py (gate) holds every accepted flag to
    this text UNION that file, and refuses if this line stops naming it.
    bug-a-help-does-not-advertise-flags-the-compiler-accepts }
  WriteLn('These are the ones worth remembering. EVERY accepted flag is listed in');
  WriteLn('docs/reference/cli.md; a flag missing here is not a flag that does not exist.');
end;

{ THE `ok:` LINE IS THE ONE INSTRUMENT EVERY HARNESS AND EVERY AGENT TRUSTS,
  AND UNTIL 2026-09-07 IT WAS COMPUTED ENTIRELY FROM THE IN-MEMORY IMAGE.
  `pascal26 src.pas /nonexistent-dir/out` printed
  `ok: /nonexistent-dir/out  [code=249624B ...]` and exited 0 having written
  nothing at all. The verb, the four byte counts and the exit status are three
  signals that agree because ALL THREE are read off Code[]/Data[] before the
  write -- one reading wearing three faces, which is exactly the corroboration
  CLAUDE.md says does not count, since a second source only counts if it FAILS
  DIFFERENTLY.

  It cost the finder a false regression in the hour they found it: a reaped
  scratch directory turned every compile into a silent no-op that still printed
  `ok:`, and the missing binary then presented as a test FAILING rather than as
  a build that never happened.

  The asymmetry is the tell and it was already half-written: main() probes its
  INPUT with sysopen and refuses when it cannot be read (`cannot read input
  file`). Nothing made the same statement about the output. This closes that.

  DELIBERATELY MINIMAL -- it asserts the artefact EXISTS and is NON-EMPTY, not
  that its length matches CodeLen. There is no lseek/fstat in the sysopen family
  the compiler carries, and reading an 11MB image back to check a number would
  put a second full read in every build. Existence-and-non-empty catches the
  reported defect (no file), the empty-file case, and any writer that silently
  no-ops. A short WRITE is caught separately and exactly, by OutWriteShort. }
function OutputArtefactLanded(const path: AnsiString): Boolean;
var fd, got: Integer; probe: array[0..0] of Byte;
begin
  OutputArtefactLanded := False;
  fd := sysopen(path, 0);            { O_RDONLY }
  if fd < 0 then Exit;
  probe[0] := 0;
  got := sysread(fd, probe, 1);
  sysclose(fd);
  OutputArtefactLanded := got > 0;
end;

{ Was the file CREATED at all, regardless of how much landed in it? This is the
  one question that separates the two ways a write can come up short, and it
  needs no path parsing: every genuine short write -- a file-size limit, a full
  disk, a second writer -- has already opened the file, so it exists and can be
  opened again. Only a failed open leaves nothing to open, and a failed open is
  a missing or unwritable directory. Distinct from OutputArtefactLanded, which
  answers about BYTES: a 0-byte file is created but has not landed. }
function OutputPathWasCreated(const path: AnsiString): Boolean;
var fd: Integer;
begin
  fd := sysopen(path, 0);            { O_RDONLY }
  OutputPathWasCreated := fd >= 0;
  if fd >= 0 then sysclose(fd);
end;

function OutputPathIsWritable(const path: AnsiString): Boolean;
var fd: Integer;
begin
  fd := sysopen(path, 1);            { O_WRONLY: EISDIR on a directory, EACCES }
  OutputPathIsWritable := fd >= 0;
  if fd >= 0 then sysclose(fd);
end;

{ Refuse in the writer's own voice: name the path, and say the one thing the
  caller cannot see -- that the compile itself was fine. Halt(1) so a harness
  reading rc gets the same answer as a harness reading the text. }
function ParseImageBaseOption(const s: AnsiString): Int64;
{ --image-base=<n>: 0x.. or $.. hex, or decimal, `_` ignored. Refused unless
  page-aligned, non-zero and below 2^47 (the x86-64 user half).
  feature-a-x86-64-image-base-option-and-musl-loadable-static-output-for-gibix }
var k, d: Integer; base: Int64; t: AnsiString; c: Char;
begin
  Result := 0; t := s; base := 10;
  if (Length(t) > 2) and (t[1] = '0') and ((t[2] = 'x') or (t[2] = 'X')) then
  begin t := Copy(t, 3, Length(t) - 2); base := 16; end
  else if (Length(t) > 1) and (t[1] = '$') then
  begin t := Copy(t, 2, Length(t) - 1); base := 16; end;
  if t = '' then ErrorNoPos('--image-base: no number in "' + s + '"');
  for k := 1 to Length(t) do
  begin
    c := t[k];
    d := -1;
    if (c >= '0') and (c <= '9') then d := Ord(c) - Ord('0')
    else if (base = 16) and (c >= 'a') and (c <= 'f') then d := Ord(c) - Ord('a') + 10
    else if (base = 16) and (c >= 'A') and (c <= 'F') then d := Ord(c) - Ord('A') + 10
    else if c <> '_' then ErrorNoPos('--image-base: not a number: "' + s + '"');
    if d >= 0 then
    begin
      if base = 16 then
      begin
        { all 64 bits, so the kernel half (0xFFFFFFFF80100000) can be written }
        if (Result shr 60) <> 0 then
          ErrorNoPos('--image-base: too large: "' + s + '"');
        Result := (Result shl 4) or d;
      end
      else
      begin
        if Result > ($7FFFFFFFFFFF div base) then
          ErrorNoPos('--image-base: too large: "' + s + '"');
        Result := Result * base + d;
      end;
    end;
  end;
  { The kernel half, 0xFFFF800000000000 and up, is negative as an Int64 and is
    accepted here; only --link --freestanding may use it (checked after the
    option loop, which has not seen every option yet). }
  if ((Result <= 0) and ((Result < -$800000000000) or (Result = 0)))
     or (Result >= $800000000000) or ((Result and $FFF) <> 0) then
    ErrorNoPos('--image-base: must be page-aligned, non-zero and below 2^47 '
               + '(or in the kernel half, 0xFFFF800000000000 and up, for --link --freestanding): "' + s + '"');
end;

function ParseLoadOffsetOption(const s: AnsiString): Int64;
{ --load-offset=<n>: 0x.. or $.. hex (all 64 bits, so 0xFFFFFFFF80000000 can be
  written), or decimal; `_` ignored. Page-aligned. }
var k, d: Integer; t: AnsiString; c: Char; hex: Boolean;
begin
  Result := 0; t := s; hex := False;
  if (Length(t) > 2) and (t[1] = '0') and ((t[2] = 'x') or (t[2] = 'X')) then
  begin t := Copy(t, 3, Length(t) - 2); hex := True; end
  else if (Length(t) > 1) and (t[1] = '$') then
  begin t := Copy(t, 2, Length(t) - 1); hex := True; end;
  if t = '' then ErrorNoPos('--load-offset: no number in "' + s + '"');
  for k := 1 to Length(t) do
  begin
    c := t[k];
    d := -1;
    if (c >= '0') and (c <= '9') then d := Ord(c) - Ord('0')
    else if hex and (c >= 'a') and (c <= 'f') then d := Ord(c) - Ord('a') + 10
    else if hex and (c >= 'A') and (c <= 'F') then d := Ord(c) - Ord('A') + 10
    else if c <> '_' then ErrorNoPos('--load-offset: not a number: "' + s + '"');
    if d >= 0 then
    begin
      if hex then
      begin
        if (Result shr 60) <> 0 then ErrorNoPos('--load-offset: too large: "' + s + '"');
        Result := (Result shl 4) or d;
      end
      else
      begin
        if Result > ($7FFFFFFFFFFF div 10) then ErrorNoPos('--load-offset: too large: "' + s + '"');
        Result := Result * 10 + d;
      end;
    end;
  end;
  if (Result and $FFF) <> 0 then
    ErrorNoPos('--load-offset: must be page-aligned: "' + s + '"');
end;

procedure RequireOutputArtefact(const path: AnsiString);
begin
  { `-o /dev/null` means "tell me whether it COMPILES" and is a legitimate
    idiom -- gcc has it, and a user asking for it is not asking for an
    artefact. The write genuinely succeeded; the kernel discarded it. Reading
    it back yields 0 bytes, which is indistinguishable from a failed write by
    the test below, so the discard sink is named rather than inferred. This is
    an exception the OS defines, not one this design introduces: nothing else
    in the filesystem answers "I accepted your bytes and kept none". }
  if path = '/dev/null' then Exit;
  { A SHORT write is the case the existence probe below cannot see: the file
    is there and non-empty, just truncated. Measured 2026-09-19 with a file-size
    limit: `ok:` with exact byte counts over a 40960-byte prefix of hello, which
    then segfaulted -- a full disk does the same. Every writer syswrite reports
    through OutWrote (util.inc), so this is exact, not a size guess. }
  { AND A SECOND-ORDER PROPERTY OF THIS TEXT, MEASURED 2026-09-21 THE DAY IT
    LANDED: a checklist quoted in a captured log READS AS EVIDENCE FOR THE
    CONDITION IT EXPLAINS. test_trunc26 manufactures the short write on purpose
    (`ulimit -f 40`, XFSZ trapped), and when its output appeared in a tier
    report two seats read the `df -h` / `df -i` lines below as a FINDING about
    the test host, concluded borg was short on disk or inodes, and relayed it --
    one of them nearly building a "host transient" story on two of 955 archived
    reports that merely carried this string. Nothing here is a measurement: the
    compiler prints all four causes unconditionally and has checked none of
    them. What settled it was reading the failing STEP rather than the symptom.
    Keep the causes; do not let a future edit phrase any of them as an
    observation. }
  if OutWriteShort then
  begin
    { A MISSING OUTPUT DIRECTORY ARRIVES HERE, not at the artefact check below:
      the open fails, so every write reports short and OutWriteShort is true.
      None of the four causes under this is that one, so the reader was sent to
      measure four healthy things -- measured 2026-09-27 on the incident that
      produced this fix: df -h 90 G free, df -i 1 %, ulimit -f unlimited, no
      second writer, and the directory simply gone (a reaped scratchpad).

      REORDERING THE TWO BRANCHES WOULD BE WRONG, and that was this fix's first
      draft. A genuine short write leaves the file on disk AND NON-EMPTY, so
      OutputArtefactLanded answers True and the reordered form would Exit on a
      truncated artefact -- reintroducing exactly what a5d4348b22 added the
      short-write check for, which test_trunc26.1 pins verbatim. So the parent
      is not tested instead of this branch; it is tested INSIDE it, and only to
      redirect the message. }
    { AN OUTPUT PATH THAT EXISTS BUT IS NOT A WRITABLE FILE -- a directory
      (`-o build` where build/ is the tree), or a file without write
      permission -- opens read-only, so it passes the check below and was
      reported as a short write, sending the reader to df. O_WRONLY without
      O_TRUNC/O_CREAT changes nothing and fails on exactly those two. }
    if OutputPathWasCreated(path) and not OutputPathIsWritable(path) then
    begin
      writeln(StdErr, 'pascal26: error: the output path is a directory or not writable: ', path);
      writeln(StdErr, '  the compile itself succeeded; nothing was written.');
      Halt(1);
    end;
    if not OutputPathWasCreated(path) then
    begin
      writeln(StdErr, 'pascal26: error: could not create the output file: ', path);
      writeln(StdErr, '  the compile itself succeeded. The file was never created, so this is');
      writeln(StdErr, '  NOT a short write and the disk is not the suspect.');
      writeln(StdErr, '  usual cause: a missing or unwritable directory in that path.');
      Halt(1);
    end;
    writeln(StdErr, 'pascal26: error: a write to the output file stored fewer bytes than asked: ', path);
    writeln(StdErr, '  check all four -- the first is the commonest and the last is the one that fools people:');
    writeln(StdErr, '    df -h <dir>   free BYTES');
    writeln(StdErr, '    df -i <dir>   free INODES -- can hit 100% while df -h reads 9%');
    writeln(StdErr, '    ulimit -f     a file-size limit truncates at a plausible size');
    writeln(StdErr, '    another pascal26 writing THIS SAME PATH -- two writers interleave,');
    writeln(StdErr, '      and the file can then end up the RIGHT size, so its size proves nothing.');
    Halt(1);
  end;
  if OutputArtefactLanded(path) then Exit;
  writeln(StdErr, 'pascal26: error: compiled successfully but wrote no output file: ', path);
  writeln(StdErr, '  the code was generated; the artefact is not on disk or is empty.');
  writeln(StdErr, '  usual cause: a missing or unwritable directory in that path.');
  Halt(1);
end;

{ ===== Main ===== }

var inFile, outFile, option, exePath: AnsiString; readingOptions: Boolean; n, i, j, probeFd, emittedCode: Integer;
    fiArgs: array of AnsiString; fiI: Integer;                { the FreeInstance restart (FreeInstRestart) }
    drStatus, drTarget, drKind: Integer; drWhy: AnsiString;   { ResolveDataRefSentinel's four outputs }
    pmArg: AnsiString; pmEq: Integer;                          { -ffile-prefix-map=OLD=NEW being read }
    rlCi, rlK, rlFi, rlRecs, rlFlds: Integer;                 { PXXDBG a.reclayout's walk of the UClass/UFld tables }
    dmI, dmK, dmBest, dmRank: Integer; dmNamed, dmBestSz: Int64;   { PXXDBG a.datamap's walk of the global-symbol BSS rows }
    tlsR: Integer;                                            { loop index for the per-reason C __thread warn flags. A LOOP and not six assignments on purpose: TLSREFUSE_MAX is the one place the count is written, and an unrolled reset is a second spelling that goes stale the first time a sixth refusal reason is added. It is reset here rather than in cparser.inc because that file is behind {$ifndef PXX_NO_CFRONT} while the flags are declared in defs.inc, which is not. }
begin
  TokCharFits(TOKCHAR_INIT);   { the pool's first block: some writers index it unchecked }
{$ifdef FPC}
  { The exact-decimal core in exdec.inc is lib/rtl code, written for a runtime
    where float exceptions are MASKED — which is pxx's (see
    feature-float-exception-mask-control). Its decimal->double seed estimate
    deliberately overflows to Inf and is never trusted; the exact search that
    follows proves the answer. FPC unmasks by default, so the FPC-seeded
    bootstrap died with EOverflow while compiling a float literal. Masking here
    makes both build paths behave identically, which is the property the whole
    conversion exists to have. }
  SetExceptionMask([exInvalidOp, exDenormalized, exZeroDivide,
                    exOverflow, exUnderflow, exPrecision]);
{$endif}
  RaiseStackLimit;
  DebugTrace := False;
  DebugInfo := False;
  FpcFloatErrors := False;
  FpcMemErrors := False;
  DbgMainTokEnd := TOK_UNBOUNDED;   { every token is main-file until a unit is appended }
  CCharSignedOpt := -1;   { -1 = follow the target psABI; see CPlainCharSigned }
  { The pointee-shape carriers say "else -1" in their own declarations, and a
    Pascal global starts at 0 -- which is a VALID ArrType row and a VALID alias
    index, the same default/sentinel collision the four Alloc* sites already
    spell out ("-1, not 0: zero is a VALID ArrType row"). They were correct at
    every site that WRITES a symbol and wrong at the one place nobody looked:
    before anything has been parsed at all.
    Only ParseTypeKindInner ever sets them, so a compile that parses NO Pascal
    type -- a C program on a target whose prelude pulls no Pascal unit -- runs
    the whole way with 0, and SetPtrElemArrayInfo then reads ArrType row 0 for
    every pointer it records. That is why `*d = 0` on `char *d` refused only on
    xtensa: every other target parses the RTL first and is left holding -1 by
    accident. bug-a-xtensa-cannot-lower-a-store-through-a-pointer }
  LastTypePointerElemArrAi := -1;
  LastTypePointerElemAlias := -1;
  DumpIR := False;
  DumpProcMap := False;
  DceEnabled := False;
  DceReport := False;
  DceWhyReport := False;
  DceWhyFilter := '';
  DceCostFilter := ''; DceCostBytes := 0; DceCostBodies := 0;
  DceOff := False;
  EmitMapFile := True;   { default on; --no-map suppresses }
  MeasureRegcall := False;
  RegcallProcsWithParams := 0;
  RegcallTotalParams := 0;
  RegcallEligibleParams := 0;
  RegcallAddrTaken := 0;
  RegcallCapped2 := 0;
  RegcallCapped5 := 0;
  RegcallEligibleUses := 0;
  MeasureInline := False;
  ProcBodyUnresolvedValid := False;
  InlineASTNext := 0;
  ASTArenaFloor := INLINE_AST_RESERVE;  { raised while a NilPy module parse is live — see defs.inc }
  ASTNodeCount := INLINE_AST_RESERVE;   { per-proc AST starts above the low inline reserve; the per-body resets restore this, but the FIRST allocation (before any reset) must not land in [0..INLINE_AST_RESERVE) and collide with retained inline nodes }
  EnsureTokCapacity(65536);   { bootstrap the dynamic token arrays before any lexer runs }
  InliningActive := 0;
  OptLevel := 2;   { -O2 is the default (feature-optimization-levels): ~1.34x faster / ~11% smaller, self-host -O2 fixedpoint byte-identical. -O0 is still selectable; opt passes gate on OptLevel>=tier.
     -O0 IS NO LONGER THE BYTE-IDENTITY REFERENCE. It now prunes the dead arm of
     a constant-condition `if`/`while`, because gcc, clang and tcc all do at -O0
     and tcc has no optimiser at all, which makes it LOWERING rather than an
     optimisation (decide-should-unreachable-code-that-breaks-the-LOAD-be-pruned-at-O0).
     The 1:1 reference moves to `-OO`, a named flag, per part 3 of
     feature-a-fold-the-consensus-dead-branch-core-at-every-level. }
  OptLevelExplicit := False;
  SourceOneToOne := False;
  FunctionSections := False;
  RenameGlobalsPrefix := '';
  RenameGlobalsKeep := '';
  RedefineSyms := '';
  SharedRuntime := False;
  FreestandingMode := False;
  RcSuppressAssign := False;
  WarnedMissedFold := False;
  WarnedMissedFoldBranch := False;
  WarnMissedFold := False;
  DumpCpp := False;
  DumpPp := False;
  Cxx17Ast := False;
  Cxx17 := False;
  CxxGnuMode := False;
  FrameIntrinsicUsed := False;
  NoStdInc := False;
  NoHostInc := False;
  CUseSystemLibs := False;
  CSynthMissingCount := 0;
  CSystemLibCount := 0;
  CrtlSrcPulledCount := 0;
  CLIArrTop := 0;
  CrtlHdrInFlightCount := 0;
  CrtlPendingPullCount := 0;
  WarnSelfResult := True;   { on by default; --no-warn-self-result silences }
  WarnUsesLeak := False;
  AmbientUnitCount := 0;
  PxxDialectUnitCount := 0;
  MainPxxDialect := False;
  CTUnitCount := 0;
  CModRangeCount := 0;
  CLibRangeCount := 0;
  CGtkVersion := 3;   { the ruled default; --gtk=N overrides }
  DeclVisibilityProbe := False;
  UsesInjected := False;
  VisCacheUnit := -2;
  VisCacheEdges := -1;
  WarnIgnoredDirectives := False;
  UsesEdgeCount := 0;
  for i := 0 to 1023 do UsesEdgeHead[i] := -1;
  DumpRTTI := False;
  TargetArch := NativeArch;   { native mode: this compiler's own CPU unless --target= }
  XtensaABI := XTENSA_ABI_CALL0;
  XtensaSoftDivide := False;
  XtensaSoftMulHigh := False;
  XtensaLongCalls := False;
  XtensaNoDensity := False;
  XtensaNoFpRebias := False;
  XtensaWideDepth := 0;
  Rv32LongCalls := False;
  Rv32ShortCalls := False;
  Rv32LeaveStubAt := 0;
  XtensaHasFpu := False;
  XtensaFastDoubles := False;
  TARGET_PTR_SIZE := 8;
  EmitObjMode := False;
  LinkMode := False;
  LinkOutPath := '';
  LinkEntryName := '';
  LinkDefsyms := '';
  ImageBase := LOAD_ADDR;
  ElfCodeVA := -1;
  PxxDbgIrDumps := 0;
  LoadOffset := 0;
  LdsoRunnable := False;
  LinkGcSections := True;
  LinkWrapSyms := '';
  TlsMainInstalled := False;
  ExcSlotsPerThread := False;
  CMainProgram := False;
  PeDllTlsIdxBss := -1;
  TlsBaseUsed := False;
  BSS_TLS_IMAGE := -1;
  TlsStrictUsed := False;
  TlsSharedWarned := False;
  EmitSharedMode := False;
  InitThunkOff := -1;
  FiniThunkOff := -1;
  EmitAsmTextMode := False;
  CodePadStart := -1;   { no ELF page padding until the writer appends it }
  EspBareBoot := False;
  EspFreestandingObj := False;
  EspWriteNoopWarned := False;
  NoDefaultRtl := False;
  StrictIR := True;   { DEFAULT ON since 2026-07-11: IRVerify rejects any IR_UNSUPPORTED
                        node (frontend failed to lower an AST node) — fail loud instead of
                        the silent self-host miscompile it once caused. All frontends incl.
                        the Rust suite measure 0. --no-strict-ir opts out for in-development
                        frontend work. feature-selfhost-guard-ir-unsupported. }
  TargetPlatform := PLATFORM_POSIX;
  PlatformExplicit := False;
  RtlOverLibc := False;
  RtlRawExplicit := False;
  KernelLibc := False;
  TargetKernel := KERNEL_LINUX;   { ApplyNativeKernel settles it after the options }
  KernelExplicit := False;
  FbsdSyscallProcIdx := -1;
  LibcSyscallProcIdx := -1;
  LibcErrnoProcIdx := -1;
  LibcFflushProcIdx := -1;
  LibcSyscallCallCount := 0;
  LibcSyscallThunkAddr := -1;
  { Hand the pure byte encoder our lowering. x64enc.inc cannot reference
    EmitSyscall itself: it is also included by the standalone asm harnesses,
    which mock the byte sink and have no compiler policy at all. Nil there
    means "emit the two bytes", which is exactly what they want. }
  X64SyscallHook := @EmitSyscall;
  NoUnhandledHandler := False;
  ThreadSafeMode := False;
  SocExplicit := False;
  XtensaAbiExplicit := False;
  CompactClasses := False;
  CompactClassesExplicit := False;
  ProcExceptionCleanupFrameActive := False;
  ProcCleanupFrameWanted := False;
  ProcCleanupFrameLateArmed := False;
  ProcCleanupFrameLatePatch := 0;
  EnableAutoVar := True;
  EnableLazyVar := True;
  CIncludeDirCount := 0;
  PasUnitDirCount := 0;
  PasIncDirCount := 0;
  PasInitDefines;
  RoRtti := True;   { see the --no-ro-rtti arm }
  i := 1;
  readingOptions := True;
  while (i <= ParamCount) and readingOptions do
  begin
    option := ParamStr(i);
    PasCommandOption := option;
    if option = '--debug' then
    begin
      DebugTrace := True;
      Inc(i);
    end
    else if option = '--dump-ir' then
    begin
      DumpIR := True;
      Inc(i);
    end
    else if option = '--proc-map' then
    begin
      DumpProcMap := True;
      Inc(i);
    end
    else if option = '--dce' then
    begin
      { drop routine bodies nothing can reach — see compiler/dce.inc }
      DceEnabled := True;
      Inc(i);
    end
    else if option = '--no-dce' then
    begin
      DceOff := True; DceEnabled := False;
      Inc(i);
    end
    else if option = '--dce-report' then
    begin
      DceEnabled := True; DceReport := True;
      Inc(i);
    end
    else if Copy(option, 1, 17) = '--dce-reach-from=' then
    begin
      { Forward: what can THIS body call. Every other DCE query is backward,
        from a live body to the root that kept it, and backward cannot answer
        the ISR question -- see DceReachFrom in defs.inc for why
        --dce-why=PXXAlloc answers YES for a program that only assigns an
        integer. Prints a SET, deliberately not a verdict. }
      DceEnabled := True;
      DceReachFrom := Copy(option, 18, Length(option) - 17);
      { arm the per-body unresolved-call scan; without this the array is
        all-False and would read as "nothing unresolved anywhere" }
      ProcBodyUnresolvedValid := True;
      Inc(i);
    end
    else if Copy(option, 1, 10) = '--dce-why=' then
    begin
      { A named body rather than the biggest twenty. The top-20 listing answers
        "where is the weight"; this answers "why is THIS one here", which is
        the question a positive control asks and the one a reader has after
        grepping a map file. }
      DceEnabled := True; DceReport := True; DceWhyReport := True;
      DceWhyFilter := Copy(option, 11, Length(option) - 10);
      Inc(i);
    end
    else if Copy(option, 1, 11) = '--dce-cost=' then
    begin
      { What the named methods' VMT/RTTI slots COST, as a differential: the
        pass marks twice, once with those slots withheld, and reports the
        difference in live bytes.

        THIS IS THE QUESTION --dce-why CANNOT ANSWER AND LOOKS LIKE IT DOES.
        Its `vmt/rtti slot` total is FIRST-reason attribution, so it contains
        bodies something else also reaches -- on the nilpy-c3 demo it contains
        `main`. Summing what a slot reaches has the same defect and no fix;
        subtracting two live sets has neither.

        Costs a second marking pass, so it is opt-in and never on by default.
        feature-a-unreferenced-class-rtti-keeps-every-method-alive }
      DceEnabled := True; DceReport := True;
      DceCostFilter := Copy(option, 12, Length(option) - 11);
      Inc(i);
    end
    else if option = '--dce-why' then
    begin
      { implies --dce-report: the why-listing is an ADDITION to it, and asking
        for it while the pass is off would print nothing and look like an
        answer }
      DceEnabled := True; DceReport := True; DceWhyReport := True;
      Inc(i);
    end
    else if option = '--no-map' then
    begin
      EmitMapFile := False;
      Inc(i);
    end
    else if option = '--map' then
    begin
      EmitMapFile := True;
      Inc(i);
    end
    else if option = '--measure-regcall' then
    begin
      MeasureRegcall := True;
      Inc(i);
    end
    else if option = '--measure-inline' then
    begin
      MeasureInline := True;
      Inc(i);
    end
    else if option = '--warn-missed-fold' then
    begin
      WarnMissedFold := True;
      Inc(i);
    end
    else if option = '--function-sections' then
    begin
      FunctionSections := True;
      Inc(i);
    end
    else if Copy(option, 1, 22) = '--rename-globals-keep=' then
    begin
      RenameGlobalsKeep := Copy(option, 23, Length(option) - 22);
      Inc(i);
    end
    else if Copy(option, 1, 15) = '--redefine-sym=' then
    begin
      AddRedefineSym(Copy(option, 16, Length(option) - 15));
      Inc(i);
    end
    else if Copy(option, 1, 16) = '--redefine-syms=' then
    begin
      AddRedefineSymsFile(Copy(option, 17, Length(option) - 16));
      Inc(i);
    end
    else if Copy(option, 1, 17) = '--rename-globals=' then
    begin
      RenameGlobalsPrefix := Copy(option, 18, Length(option) - 17);
      if RenameGlobalsPrefix = '' then
        ErrorNoPos('--rename-globals= needs a prefix');
      Inc(i);
    end
    else if option = '--shared-runtime' then
    begin
      SharedRuntime := True;
{$ifndef PXX_NO_CFRONT}
      AddCmdInclude('pxx/shared_runtime.h');
{$endif}
      Inc(i);
    end
    else if option = '--freestanding' then
    begin
      { Kernel code: no runtime underneath. --function-sections so a link
        keeps only the runtime helpers the code really calls; --no-signals
        because there is no OS to deliver a signal (and its 32 KiB alternate
        stack was the bulk of every object's .bss). }
      FreestandingMode := True;
      FunctionSections := True;
      NoSignals := True;
      CStaticDataMode := True;   { initialised C globals are .data, not code }
      Inc(i);
    end
    else if option = '--private-runtime' then
    begin
      { The object's runtime (crtl and the pxx RTL) is LOCAL and exports no
        state, as on ESP (ObjRuntimeIsPrivate), instead of shared WEAK. For
        objects a host loads rather than links: GRUB's module loader and its
        gensyminfo.sh take every defined global as the module's export, and
        every module then "defined" PXXAlloc and the rest. }
      PrivateRuntime := True;
      Inc(i);
    end
    else if option = '--c-static-data' then
    begin
      { The --freestanding treatment of C file-scope initialisers, for any
        x86-64 build: values in .data at load time instead of stores run
        before main. See CStaticDataMode in defs.inc. }
      CStaticDataMode := True;
      Inc(i);
    end
    else if option = '--no-c-static-data' then
    begin
      { opts out of the default below (x86-64 --emit-obj --function-sections) }
      NoCStaticData := True;
      Inc(i);
    end
    else if option = '-OO' then
    begin
      { The 1:1 reference. Tested BEFORE the -O<digit> arm on purpose: that arm
        reads option[3] as a digit, and 'O' would come out as level 31. }
      OptLevel := 0;
      SourceOneToOne := True;
      OptLevelExplicit := True;
      Inc(i);
    end
    else if (option = '-O0') or (option = '-O1') or (option = '-O2') or (option = '-O3') then
    begin
      OptLevel := Ord(option[3]) - Ord('0');
      OptLevelExplicit := True;
      Inc(i);
    end
    else if option = '--cxx17' then
    begin
      Cxx17 := True;
      Inc(i);
    end
    else if option = '--cxx17-ast' then
    begin
      Cxx17Ast := True;
      Inc(i);
    end
    else if option = '--dump-cpp' then
    begin
      DumpCpp := True;
      Inc(i);
    end
    else if option = '--dump-pp' then
    begin
      DumpPp := True;
      Inc(i);
    end
    else if option = '--wasm-allow-gaps' then
    begin
      WasmAllowGaps := True;
      Inc(i);
    end
    else if option = '--system-libs' then
    begin
      { Opt out of the libc-free crtl auto-pull: resolve C library functions as
        real shared-library externs (DT_NEEDED libc/libm) instead, the way a
        normal toolchain links them. }
      CUseSystemLibs := True;
      Inc(i);
    end
    else if (Length(option) > 14) and
            (option[1] = '-') and (option[2] = '-') and
            (option[3] = 's') and (option[4] = 'y') and
            (option[5] = 's') and (option[6] = 't') and
            (option[7] = 'e') and (option[8] = 'm') and
            (option[9] = '-') and (option[10] = 'l') and
            (option[11] = 'i') and (option[12] = 'b') and
            (option[13] = 's') and (option[14] = '=') then
    begin
      { Granular opt-out: only the listed soname stems use real system shared
        libraries; every other crtl header keeps the bundled libc-free impl. }
      AddCSystemLibSpec(PasOptionTail(option, 15));
      Inc(i);
    end
    else if (option = '-nostdinc') or (option = '--nostdinc') then
    begin
      NoStdInc := True;
      Inc(i);
    end
    else if option = '--no-host-include' then
    begin
      { crtl's headers and -I directories stay; only the host's /usr/include
        fallback goes. A build that passes with it needs no host header,
        as on a target that has none (Nodisx on Rainyday).
        feature-c-no-host-include }
      NoHostInc := True;
      Inc(i);
    end
    else if option = '-g' then
    begin
      { DWARF Tier 1: emit .debug_line + a minimal CU stub, on x86-64, aarch64,
        i386 and arm32 (esp xtensa/riscv32 excluded — see DbgArchSupported in
        elfwriter.inc, whose comment is the correct statement of the set).
        Off by default → self-host / bootstrap byte-identical path untouched.
        Corrected 2026-08-30: said "x86-64 only". }
      DebugInfo := True;
      Inc(i);
    end
    else if (option = '--help') or (option = '-h') then
    begin
      PrintHelp;
      Halt(0);
    end
    else if option = '--version' then
    begin
      PrintVersionInfo;
      Halt(0);
    end
    else if (option = '--where') or (option = '--config') then
    begin
      { One report, two names. `--config` is what somebody types when the
        question is "which pxx.cfg is in effect?" and `--where` when it is
        "where are my units?" — but the answer is the same page, and a second
        report printing a subset of the first is how the two drift. }
      PrintWhere;
      Halt(0);
    end
    else if option = '--list-targets' then
    begin
      PrintTargetList;
      Halt(0);
    end
    else if option = '--list-libraries' then
    begin
      PrintLibraries;
      Halt(0);
    end
    else if option = '--doctor' then
    begin
      PrintDoctor;
      Halt(0);
    end
    else if option = '--dump-rtti' then
    begin
      DumpRTTI := True;
      Inc(i);
    end
    else if option = '--experimental-ir-codegen' then
    begin
      { Deprecated no-op: IR is the only backend. Accepted for compatibility. }
      Inc(i);
    end
    else if option = '--target=x86_64' then
    begin
      TargetArch := TARGET_X86_64;
      Inc(i);
    end
    else if option = '--target=i386' then
    begin
{$ifdef PXX_NO_I386}
      { A reduced build refuses the target at the OPTION, not deep in codegen:
        the omission is a property of this binary, so say so where the user
        typed it. }
      Error('--target=i386: this compiler was built without the i386 backend (-dPXX_NO_I386)');
{$endif}
      TargetArch := TARGET_I386;
      Inc(i);
    end
    else if option = '--target=aarch64' then
    begin
{$ifdef PXX_NO_AARCH64}
      Error('--target=aarch64: this compiler was built without the aarch64 backend (-dPXX_NO_AARCH64)');
{$endif}
      TargetArch := TARGET_AARCH64;
      Inc(i);
    end
    else if option = '--target=arm32' then
    begin
{$ifdef PXX_NO_ARM32}
      Error('--target=arm32: this compiler was built without the arm32 backend (-dPXX_NO_ARM32)');
{$endif}
      TargetArch := TARGET_ARM32;
      Inc(i);
    end
    else if option = '--target=xtensa' then
    begin
      TargetArch := TARGET_XTENSA;
      Inc(i);
    end
    { A SoC TARGET — `--target=esp32c6`. IDF's own spelling, so `$IDF_TARGET`
      passes straight through. It implies the ISA and selects the capability
      row; the generic `--target=riscv32` / `--target=xtensa` above keep meaning
      what they always have (esp32c3 / esp32s3 capabilities), which is why no
      existing command line changes behaviour. Carried in the target namespace
      rather than a second --esp-chip axis so an ISA/chip contradiction cannot
      be expressed at all.
      decide-esp-soc-axis-and-capability-table }
    else if (Length(option) > 9) and (Copy(option, 1, 9) = '--target=') and
            (SocFromName(Copy(option, 10, Length(option) - 9)) <> SOC_NONE) then
    begin
      TargetSoc := SocFromName(Copy(option, 10, Length(option) - 9));
      SocExplicit := True;   { NAMED, not derived — see TargetDisplayName }
      if SocIsXtensa(TargetSoc) then TargetArch := TARGET_XTENSA
      else TargetArch := TARGET_RISCV32;
      Inc(i);
    end
    else if option = '--rtl-raw' then
    begin
      { --os=openbsd: the static build with the kernel called directly (the
        translator's raw syscall), not the default libc one. Elsewhere raw is
        already the default and this changes nothing. }
      RtlRawExplicit := True;
      Inc(i);
    end
    else if option = '--rtl-libc' then
    begin
      { Reach the kernel through libc's syscall(3) rather than the raw
        instruction. Opt-in and x86-64 only for now; raw-syscall stays the
        default because the libc-free Linux build is the identity the self-host
        gate rests on. feature-port-rtl-over-libc }
      RtlOverLibc := True;
      Inc(i);
    end
    else if (option = '--os=nt') or (option = '--os=windows') then
    begin
      { EXPERIMENTAL: see KERNEL_WINDOWS in defs.inc. 'nt' is the name
        --version reports; 'windows' is the alias people search for. }
      TargetKernel := KERNEL_WINDOWS;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--os=minix' then
    begin
      { EXPERIMENTAL: see KERNEL_MINIX in defs.inc. }
      TargetKernel := KERNEL_MINIX;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--os=dragonfly' then
    begin
      { EXPERIMENTAL: see KERNEL_DRAGONFLY in defs.inc. }
      TargetKernel := KERNEL_DRAGONFLY;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--os=netbsd' then
    begin
      { EXPERIMENTAL: see KERNEL_NETBSD in defs.inc. }
      TargetKernel := KERNEL_NETBSD;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--os=openbsd' then
    begin
      { EXPERIMENTAL: see KERNEL_OPENBSD in defs.inc. }
      TargetKernel := KERNEL_OPENBSD;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if (option = '--os=freebsd') or (option = '--platform=freebsd') then
    begin
      { FreeBSD/amd64: raw syscalls through the in-program Linux-ABI
        translator (compiler/builtin/fbsdabi.pas). The PAL stays posix.
        feature-port-freebsd-native }
      TargetKernel := KERNEL_FREEBSD;
      KernelExplicit := True;
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--os=linux' then
    begin
      TargetKernel := KERNEL_LINUX;
      KernelExplicit := True;
      Inc(i);
    end
    else if option = '--platform=posix' then
    begin
      TargetPlatform := PLATFORM_POSIX;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--platform=wasi' then
    begin
      TargetPlatform := PLATFORM_WASI;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--platform=esp' then
    begin
      TargetPlatform := PLATFORM_ESP;
      PlatformExplicit := True;
      Inc(i);
    end
    else if option = '--xtensa-abi=call0' then
    begin
      XtensaABI := XTENSA_ABI_CALL0;
      XtensaAbiExplicit := True;
      Inc(i);
    end
    else if option = '--xtensa-abi=windowed' then
    begin
      XtensaABI := XTENSA_ABI_WINDOWED;
      XtensaAbiExplicit := True;
      Inc(i);
    end
    else if (option = '--xtensa-cpu=lx6') or (option = '--xtensa-soft-divide') then
    begin
      { MEASURED FALSE, 2026-09-28: the ESP32 classic LX6 DOES have the divide
        option. Espressif's own xtensa-esp32-elf-gcc emits `quos`/`rems` for
        a/b and a%b at -O2, and xtensa-esp32-elf-as assembles `quos` for esp32.
        This flag's premise was wrong, and it is also a NO-OP in practice: with a
        genuine runtime 32-bit div/mod, --target=esp32 gives a byte-identical
        object with and without it and registers no __pxx_divsi3. Kept, and kept
        harmless (software divide is correct everywhere), until the ticket says
        whether to fix it or delete it.
        bug-a-xtensa-cpu-lx6-is-a-no-op-and-its-premise-is-wrong }
      XtensaSoftDivide := True;
      Inc(i);
    end
    else if option = '--xtensa-soft-mulhigh' then
    begin
      { No qemu-xtensa core implements MUL32HIGH (all 8 SIGILL on `muluh`),
        though all 8 DO have the divide option — so this is a peer of
        --xtensa-soft-divide above and deliberately does not touch it. A
        capability, not a part: the emulator is the only thing it is true of.
        A verdict produced under it must name it. }
      XtensaSoftMulHigh := True;
      Inc(i);
    end
    else if option = '--rv32-long-calls' then
    begin
      { the eight-byte forward jump and internal call on --platform=esp; see
        Rv32ShortSlots (rv32enc.inc) }
      Rv32LongCalls := True;
      Inc(i);
    end
    else if option = '--rv32-rvc' then
    begin
      { RV32C compressed instructions on riscv32; see RvcOn (rv32enc.inc).
        The default on --platform=esp (the C3 is RV32IMC), opt-in elsewhere. }
      RvcOptRequested := True; RvcOptExplicit := True;
      Inc(i);
    end
    else if option = '--no-rv32-rvc' then
    begin
      RvcOptRequested := False; RvcOptExplicit := True;
      Inc(i);
    end
    else if option = '--rv32-short-calls' then
    begin
      Rv32ShortCalls := True;
      Inc(i);
    end
    else if option = '--xtensa-long-calls' then
    begin
      { Reserve the ~20-byte long form at every FORWARD internal call, so a
        callee more than 512 KiB ahead is reachable. OFF by default and the
        default path stays byte-identical: the cost is paid by every program,
        and every xtensa program that is not the compiler itself fits inside
        CALL0's range. This is the answer the forward-call error names.
        bug-a-xtensa-cannot-widen-a-forward-call-so-a-big-image-still-refuses-to-build }
      XtensaLongCalls := True;
      Inc(i);
    end
    else if option = '--xtensa-no-fp-rebias' then
    begin
      XtensaNoFpRebias := True;
      Inc(i);
    end
    else if option = '--xtensa-no-density' then
    begin
      { 3-byte instructions only: no movi.n/l32i.n/s32i.n/mov.n/addi.n/add.n.
        For A/B size measurements and for ruling density out of a miscompile. }
      XtensaNoDensity := True;
      Inc(i);
    end
    else if option = '--xtensa-fpu' then
    begin
      { ESP32 / ESP32-S3: single-precision hardware FPU present. Lower single
        +,-,* to add.s/sub.s/mul.s. NOT for ESP32-S2 (no FPU). }
      XtensaHasFpu := True;
      Inc(i);
    end
    else if option = '--target=riscv32' then
    begin
      TargetArch := TARGET_RISCV32;
      Inc(i);
    end
    else if option = '--target=wasm32' then
    begin
      { Registered, not implemented: the target exists so the dispatch chains
        name it, and each one errors with the facility it is missing rather
        than falling through to the x86-64 arm.
        feature-a-wasm32-target-registration-skeleton }
      TargetArch := TARGET_WASM32;
      Inc(i);
    end
    else if Copy(option, 1, 13) = '--image-base=' then
    begin
      { The load address of an x86-64 static image (writeELF and --link).
        Hex as 0x.. or $.., or decimal; page-aligned, below 2^47. Default
        LOAD_ADDR. feature-a-x86-64-image-base-option-and-musl-loadable-static-output-for-gibix }
      ImageBase := ParseImageBaseOption(Copy(option, 14, Length(option) - 13));
      Inc(i);
    end
    else if Copy(option, 1, 14) = '--load-offset=' then
    begin
      { p_paddr = p_vaddr - <n> in a --link --freestanding image (PVH boot) }
      LoadOffset := ParseLoadOffsetOption(Copy(option, 15, Length(option) - 14));
      Inc(i);
    end
    else if option = '--ldso-runnable' then
    begin
      LdsoRunnable := True;
      Inc(i);
    end
    else if option = '--gibix' then
    begin
      { Both of the above, for Gibix: Ginux maps user memory only in
        [2^39, 2^40), and a program written at runtime is started as
        `/lib/ld-musl-x86_64.so.1 prog args`. }
      ImageBase := $8000000000;
      LdsoRunnable := True;
      Inc(i);
    end
    else if option = '--link' then
    begin
      LinkMode := True;
      Inc(i);
    end
    else if LinkMode and (option = '-e') and (i < ParamCount) then
    begin
      { the entry symbol, as ld's -e: a kernel enters at its own start32 }
      LinkEntryName := ParamStr(i + 1);
      Inc(i, 2);
    end
    else if LinkMode and (Copy(option, 1, 9) = '--defsym=') then
    begin
      { ld's --defsym, for the values a linker script would compute: a
        kernel's image size and its UEFI header's offsets (Rainyday aarch64) }
      LinkDefsyms := LinkDefsyms + Copy(option, 10, Length(option) - 9) + #10;
      Inc(i);
    end
    else if LinkMode and (option = '--defsym') and (i < ParamCount) then
    begin
      LinkDefsyms := LinkDefsyms + ParamStr(i + 1) + #10;
      Inc(i, 2);
    end
    else if LinkMode and (Copy(option, 1, 8) = '--entry=') then
    begin
      LinkEntryName := Copy(option, 9, Length(option) - 8);
      Inc(i);
    end
    else if LinkMode and (Copy(option, 1, 7) = '--wrap=') and (Length(option) > 7) then
    begin
      { ld's --wrap=SYM, repeatable (Rainyday's GPU drivers): ElfLnkWrapName }
      if LinkWrapSyms = '' then LinkWrapSyms := '|';
      LinkWrapSyms := LinkWrapSyms + Copy(option, 8, Length(option) - 7) + '|';
      Inc(i);
    end
    else if LinkMode and (option = '--no-gc-sections') then
    begin
      { keep every section, as ld does without --gc-sections }
      LinkGcSections := False;
      Inc(i);
    end
    else if LinkMode and (option = '-o') and (i < ParamCount) then
    begin
      { the spelling every build system uses for a linker: `--link -o out a.o
        b.o`. Only under --link -- the compiler's own output is positional. }
      LinkOutPath := ParamStr(i + 1);
      Inc(i, 2);
    end
    else if option = '--emit-obj' then
    begin
      EmitObjMode := True;
      Inc(i);
    end
    else if option = '--shared' then
    begin
      { .asm frontend only (feature-asm-source-frontend task #6): x86-64
        ET_DYN shared-library output. }
      EmitSharedMode := True;
      Inc(i);
    end
    else if (Length(option) > 2) and (option[1] = '-') and (option[2] = 'M') then
    begin
      { FPC's `-M<mode>` (-Mdelphi, -Mobjfpc, -Mtp, ...). Real Delphi-targeting
        projects set the dialect in the BUILD rather than in each source, so
        their files carry no {$MODE} line at all — without this pxx compiled them
        in the default objfpc-ish dialect silently, and the deltas are the quiet
        kind (a bare paramless own-name read is a recursive call in delphi and a
        Result read in objfpc). compat-pascal-no-command-line-mode-switch.

        Same policy as the {$MODE} directive: only `delphi` changes behaviour,
        every other mode name maps to the default dialect and is accepted but
        inert, so a build script's -Mtp/-Miso does not fail on an unknown option.
        `delphiunicode` is delphi for our purposes.

        Safe to assign directly here: PasInitDefines (which resets DelphiMode)
        runs ONCE just above this loop, not per source, so nothing clobbers it
        afterwards — and a source-level {$MODE} still wins, because directives are
        honoured later during lexing. Both are gated. }
      DelphiMode := ModeReadsAsDelphi(Copy(option, 3, Length(option) - 2));
      NestedComments := not DelphiMode;
      Inc(i);
    end
    else if option = '-S' then
    begin
      { head 2 (feature-asm-textual-emit-mode): also write <out>.s, a best-
        effort x86-64 disassembly of whatever codegen just produced -- any
        source language, x86-64 only. Additive: the normal binary output
        (ET_EXEC/-c/--shared, whichever else was requested) still happens. }
      EmitAsmTextMode := True;
      Inc(i);
    end
    else if option = '--esp-profile=bare' then
    begin
      { Bare-metal ESP32 image: SoC SRAM map, sp-init startup, UART MMIO output,
        no ESP-IDF. Linked ET_EXEC (do NOT set EmitObjMode). xtensa/riscv32. }
      EspBareBoot := True;
      Inc(i);
    end
    else if option = '--no-default-rtl' then
    begin
      { Opt out of the default standard-unit surface (textfile + builtin).
        Used by the compiler self-build, which must not pull PAL units. }
      NoDefaultRtl := True;
      Inc(i);
    end
    else if option = '-static' then
    begin
      { gcc's spelling for "no shared libraries at run time". pxx's C
        programs are static already when crtl defines every libc name they
        use; -static makes the other case, a name only the host libc has,
        an error naming it instead of a silent ELF interpreter and NEEDED
        libc.so.6 (a binary that is "not found" on a target with no ld.so).
        feature-c-a-static-build-refuses-a-host-libc-symbol }
      CStaticOnly := True;
      Inc(i);
    end
    else if (option = '--werror') or (option = '-Werror') then
    begin
      { Promote any compiler-emitted warning to a fatal error. }
      WarnAsError := True;
      Inc(i);
    end
    else if option = '--lib-warnings' then
    begin
      LibWarnings := True;
      Inc(i);
    end
    else if option = '-Sa' then
    begin
      { FPC's assertion switch. It asks for assertions ON, which is ALREADY the
        pxx default -- so honouring it means doing nothing, and that is the
        honest reading rather than an accepted-and-ignored flag. FPC's own
        default is off; matching that would turn every existing pxx assertion
        into dead code with no diagnostic, which is the worse failure. The off
        direction is --no-assertions below.
        feature-p-assertions-directive-and-position }
      NoAssertionsFlag := False;
      AssertionsVal := True;   { PasInitDefines already ran; see its comment }
      Inc(i);
    end
    else if option = '--no-assertions' then
    begin
      { Start every source as if {$ASSERTIONS OFF} led the file: Assert calls
        are compiled OUT, condition included, so a side-effecting condition does
        not run. A later {$ASSERTIONS ON} in the source still wins. }
      NoAssertionsFlag := True;
      AssertionsVal := False;  { PasInitDefines already ran; see its comment }
      Inc(i);
    end
    else if PasOptHasPrefix(option, '--max-stack-frame=') then
    begin
      { Tune (or disable with =0) the oversized-stack-frame warning threshold in
        bytes. Default MAX_STACK_FRAME_SIZE. See feature-warn-oversized-stack-frame. }
      MaxStackFrameSize := PasOptionInt(option, 19);
      Inc(i);
    end
    else if (option = '--ro-rtti') or (option = '--no-ro-rtti') then
    begin
      { Every class RTTI header and every VMT (with its two backlink words) goes
        in the read-only segment by DEFAULT: measured never written at run time
        on 2026-09-19 -- test-core, lib-test, the pcl GUI suite and the i386 /
        aarch64 / arm32 tiers, each with the flag forced on, and a write into
        either faulting (test_ro_rtti_write). --no-ro-rtti puts them back in the
        RW segment; --ro-rtti is the default spelled out. See RoRttiWanted.
        feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
      RoRtti := option = '--ro-rtti';
      Inc(i);
    end
    else if option = '--no-ro-data' then
    begin
      { Keep every data byte in the one RW segment: the A/B control for the
        read-only segment, and the way out if a program is found writing to a
        literal it was handed. See RoRangeStart.
        feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
      NoRoData := True;
      Inc(i);
    end
    else if option = '--no-signals' then
    begin
      { Opt out of the default signal runtime (SIGINT/SIGTERM graceful dispatch
        + SetSignalHandler). Default on for PC targets; see
        feature-signal-handlers. }
      NoSignals := True;
      Inc(i);
    end
    else if option = '--fpc-float-errors' then
    begin
      { Emulate FPC's float error behaviour: unmask exInvalidOp / exZeroDivide /
        exOverflow at entry (FPC's own default mask, measured) and install a
        SIGFPE hook that prints the matching FPC runtime error and exits with
        it. OPT-IN — pxx's default is and stays quiet IEEE (inf/NaN propagate),
        which is the better default for measurement/streaming data with
        out-of-bounds inputs (user, 2026-07-02). See
        feature-float-exception-mask-control. }
      FpcFloatErrors := True;
      Inc(i);
    end
    else if option = '--fpc-mem-errors' then
    begin
      { Emulate FPC's MEMORY fault behaviour: hook SIGSEGV/SIGBUS so a nil read,
        a nil write, a call through a nil procvar, a method on a nil object or a
        wild array store prints `Runtime error 216 (...)` and exits 216, the way
        FPC does — instead of dying on the kernel default with no message at all
        and exit 139.

        OPT-IN, exactly like --fpc-float-errors above and for the same reason:
        installing a SIGSEGV handler changes how EVERY pxx binary dies, and
        suppresses the core dump a debugger would want. Whether it should become
        the DEFAULT is a live question for the user, parked as
        decide-segv-runtime-error-default; this flag is what makes the behaviour
        available either way.
        bug-a-a-memory-fault-is-a-raw-sigsegv-not-runtime-error-216 }
      FpcMemErrors := True;
      Inc(i);
    end
    else if option = '--no-div-check' then
    begin
      { Opt out of the integer div/mod pre-divide zero check (default on, FPC
        style: divide by zero = clean "Runtime error 200" instead of a raw
        SIGFPE core dump). See bug-integer-div-zero-sigfpe-uncatchable. }
      NoDivCheck := True;
      Inc(i);
    end
    else if option = '--no-nil-check' then
    begin
      { Opt out of the emitted nil check at call-shaped sites (default on).
        The check turns a jump-to-address-0 into "Runtime error 216" — or, with
        sysutils in, a catchable EAccessViolation — at a site the compiler
        knows, instead of a fault with no usable PC.
        feature-a-emitted-nil-checks }
      NoNilCheck := True;
      Inc(i);
    end
    else if option = '--strict-ir' then
    begin
      { Now the default; kept as an accepted no-op for existing invocations. }
      StrictIR := True;
      Inc(i);
    end
    else if option = '--no-strict-ir' then
    begin
      { Opt OUT of the self-host safety guard (IRVerify hard-error on any
        IR_UNSUPPORTED node) — for an in-development frontend that still
        emits it for unlowered constructs. See
        feature-selfhost-guard-ir-unsupported. }
      StrictIR := False;
      Inc(i);
    end
    else if option = '--auto-locals' then
    begin
      { Opt in to implicit (sloppy) locals: assignment to a previously-undeclared
        name declares a routine-local tyAuto var (type inferred from the RHS)
        instead of erroring. Off by default (masks typos). Equivalent to
        {$IMPLICITVARS ON}. See feature-implicit-locals-sloppy-switch. }
      ImplicitVars := True;
      Inc(i);
    end
    else if option = '--lax-decl-order' then
    begin
      { Opt out of declare-before-use gating for forward-visible global vars
        (strict/FPC-parity is the default). Restores the old lenient behavior.
        Equivalent to {$DECLORDER OFF}. }
      LaxDeclOrder := True;
      Inc(i);
    end
    else if option = '--warn-self-result' then
    begin
      { Kept for compatibility with scripts that passed it while it was opt-in;
        it is the default now. }
      WarnSelfResult := True;
      Inc(i);
    end
    else if option = '--no-warn-self-result' then
    begin
      { Silence the paramless bare-own-name warning. It is ON by default because
        that construct is the one place the reference dialects DISAGREE — objfpc
        reads the function's Result, delphi emits a recursive call — so the same
        line means two different things and pxx used to pick one silently. The
        idiom is legal and this is only a warning, so old sources still build;
        pass this when you have audited them and want the noise gone. }
      WarnSelfResult := False;
      Inc(i);
    end
    else if option = '--warn-uses-leak' then
    begin
      { bug-pascal-uses-is-transitive measurement step: warn whenever a name
        resolves through a unit not reachable via the real (non-transitive)
        Pascal uses rule. Opt-in and read-only — resolution itself is
        unchanged, this only counts what a real rule would break. }
      WarnUsesLeak := True;
      Inc(i);
    end
    else if (option = '--strict-uses') or (option = '--no-strict-uses') then
    begin
      { Accepted and IGNORED. The rule is unconditional as of 2026-08-15 and
        there is no switch for it, because a switch never made sense: a `uses`
        clause is in the namespace of the unit that wrote it, in every language
        that has the construct, and "should my imports leak into my importers"
        is not a dialect question (user). Kept only so an in-flight script or a
        ticket write-up that passes the old flag does not fail to compile;
        delete once those are gone. bug-pascal-uses-is-transitive. }
      Inc(i);
    end
    else if option = '--warn-ignored-directives' then
    begin
      { feature-pascal-warn-on-unfulfillable-directive: a routine directive that
        is accepted but cannot be honored is silently dropped, so the source
        keeps claiming something the build does not do. Opt-in and diagnostic
        only — nothing about codegen changes. Deliberately NOT covering the hint
        directives (deprecated/platform/...), which are meant to be inert until
        usage warnings exist and would fire on ordinary FPC source. }
      WarnIgnoredDirectives := True;
      Inc(i);
    end
    else if option = '--strict-overload' then
    begin
      StrictOverload := True;
      Inc(i);
    end
    else if option = '--strict-overload-width' then
    begin
      { FPC-parity NARROWEST-THAT-FITS choice among integer overloads. Standalone
        like --strict-overload, and for the same reason: it changes which body a
        call in the RTL and the corpora binds to, so enrolling it in the
        --strict-fpc umbrella is a separate, measured call.
        compat-pascal-strict-fpc-should-pick-the-narrowest-integer-overload }
      StrictOverloadWidth := True;
      Inc(i);
    end
    else if option = '--strict-operator' then
    begin
      { FPC-parity operator-overload rejections (= / <> on class operands).
        PXX's lax default allows value-equality operators on classes. }
      StrictOperator := True;
      Inc(i);
    end
    else if option = '--strict-case' then
    begin
      { FPC-parity case-label diagnostics (inverted ranges, duplicate/
        overlapping labels). PXX's lax default keeps first-match semantics. }
      StrictCase := True;
      Inc(i);
    end
    else if option = '--strict-python' then
    begin
      { CPython-parity umbrella for the NilPy frontend — the peer of
        --strict-fpc, and deliberately shipped BEFORE the rules that will use
        it (user, 2026-08-13): the dialect's laxities and its EXTENSIONS both
        need a declared place to be refused, and adding the flag with the first
        rule would mean the first rule also has to invent the flag. NilPy stays
        lax by default: CPython is strict for its own reasons, and where we
        have no reason of our own we do not copy the restriction.
        Wired rules live in devdocs/dev/nilpy-semantics-divergences.md; each
        lands with its own test and its own diagnostic through PyStrictRefuse. }
      StrictPython := True;
      Inc(i);
    end
    else if option = '--strict-visibility' then
    begin
      { FPC-parity member access control (private/protected/strict). PXX's lax
        default parses the markers but grants access from anywhere. }
      StrictVisibility := True;
      Inc(i);
    end
    else if option = '--strict-fpc' then
    begin
      { Umbrella: every FPC-parity behaviour flag at once (case, operator,
        visibility, overload, require-forward). Opt-in; the lax dialect is
        unchanged by default (override/overload freely stays first-class —
        platform softfloat-in-builtin, RTL, user code all override at will).
        --mimic-fpc = this + declaring FPC defined. }
      EnableStrictFpc;
      Inc(i);
    end
    else if option = '--native-int' then
    begin
      NilPyNativeInt := True;
      Inc(i);
    end
    else if option = '--threadsafe' then
    begin
      ThreadSafeMode := True;
      Inc(i);
    end
    else if (option = '--gtk=2') or (option = '--gtk=3') or (option = '--gtk=4') then
    begin
      { The RESOLVER half only. This selects which GTK's headers are searched
        and which soname the alias map names -- together, because moving one
        without the other is the exact hazard the decision ticket warned about
        (GTK 3 headers against a GTK 2 library). It does NOT port the PCL
        widget layer, which binds GTK 3 specifically.
        feature-a-gtk-version-selection-at-the-header-and-soname-layer }
      CGtkVersion := Ord(option[7]) - Ord('0');
      { PROBED, NOT HARDCODED AS UNAVAILABLE. GTK 4's runtime library is
        installed on this box and its headers are not, so a literal "4 is
        unsupported" would be a refusal that stays wrong after somebody
        installs libgtk-4-dev -- a fallback that expires silently, which is the
        same defect the versioned gcc include dirs above were fixed for. Ask
        the filesystem instead, and the diagnostic names the package. }
      if CGtkVersion = 4 then
      begin
        PxxListDir('/usr/include/gtk-4.0');
        if DirEntCount = 0 then
          Error('--gtk=4: no /usr/include/gtk-4.0 on this system, so GTK 4''s '
            + 'headers cannot be found (the runtime library may still be '
            + 'installed -- it is the -dev package that is missing). Install '
            + 'libgtk-4-dev, or build with --gtk=3, which is the default and '
            + 'is what lib/pcl targets.');
      end;
      Inc(i);
    end
    else if option = '--free-instance-dispatch' then
    begin
      { internal: the restart FreeInstOverrideMet asks for }
      FreeInstDispatch := True;
      Inc(i);
    end
    else if option = '--compact-classes' then
    begin
      { Reserve no leading VMT slots for TObject's root virtuals — the
        pre-2026-08-21 layout, ~24-32 bytes per class DECLARED cheaper (not per
        instance, not per call). Overriding Equals/GetHashCode/ToString is then
        a compile error naming this flag, never a silent non-virtual dispatch.
        Implied by --platform=esp; pass it after --platform=esp to opt back IN
        via --no-compact-classes. }
      CompactClasses := True;
      CompactClassesExplicit := True;
      Inc(i);
    end
    else if option = '--no-compact-classes' then
    begin
      CompactClasses := False;
      CompactClassesExplicit := True;
      Inc(i);
    end
    else if option = '--no-type-inference' then
    begin
      { Nil Python: a parameter, field or result whose type is not annotated is
        a variant, and every def and class is callable as a value. Slower; for a
        program that defeats the analysis, and to compare the two ways. }
      PyNoInfer := True;
      Inc(i);
    end
    else if option = '--no-shims' then
    begin
      { Resolve a bare NilPy import as if we shipped nothing of our own for that
        name. This is what turns "compiled without compatibility shims" from a
        claim into a checked property.

        BOTH OURS-FIRST SUBSTITUTIONS, AND THE WIDENING IS DELIBERATE. There
        are two, not one: the mimic_<module> fallback, and a curated lib/rtl
        unit that IS the Python module of that name (PyRtlUnitServesPython).
        Lifting only the first made the flag mean something different for
        `sqlite3` than for `zlib`, which nothing in its name or its refusal text
        distinguishes -- and a "provably shim-free build" that still linked our
        own zlib.pas for `import zlib` was not the property the flag advertises.

        THE NAME STILL FITS, and that is the reason not to rename it to
        --no-substitutions. lib/rtl/zlib.pas's Python surface IS a compatibility
        shim for CPython's zlib; the only thing separating it from
        mimic_zlib.pas is that the same unit also serves Pascal, which is a fact
        about where we put the code and not about what the import got. So the
        flag's NAME was always the broad claim and the implementation was the
        narrow half -- "the name is not the thing", with the name in the right.
        The help text above says which two gates it lifts, because a reader who
        knows only the name would expect zlib.pas to keep winning. }
      NoShims := True;
      Inc(i);
    end
    else if option = '--mimic-fpc-compiler' then
    begin
      { --mimic-fpc PLUS the build-config define profile FPC's makefile injects
        when compiling FPC's own COMPILER. Its sources are parameterised: every
        unit does `{$i fpcdefs.inc}`, which derives ~40 cpu* / SUPPORT_* defines
        from ONE build-time CPU define and derives nothing at all without it.
        The defines land at PasApplyMimicCompilerDefines below, once the target
        is known — the profile follows --target, so a cross probe gets the right
        one. Checked, not tested by proxy: pxx under this flag and a real
        `fpc -dx86_64` agree on all seven probed derivations.
        feature-mimic-fpc-compiler-define-profile }
      MimicFpcCompiler := True;
      MimicFpc := True;
      EnableStrictFpc;
      IChecksVal := True;
      { AND assertions OFF, which is FPC's default and not ours: FPC compiles
        Assert out unless -Sa. Without this, a program whose only difference
        from an FPC build is a failing Assert exits 1 under --mimic-fpc and 0
        under `fpc -Mobjfpc`, so the output is not bit-identical -- measured
        2026-09-09 on a probe whose main-unit Assert raised only under pxx.
        This sits in the mimic arms and NOT in EnableStrictFpc on the {$I+}
        precedent one line above: EnableStrictFpc carries COMPILE-TIME parity
        (case, operator, visibility, require-forward) and a RUNTIME-polarity
        default belongs to "claim to BE FPC", not to the strict umbrella --
        --strict-fpc on its own must not silently delete a user's assertions.
        A source-level {$ASSERTIONS ON} still wins (that is what the two corpus
        rows using Assert do), and a later -Sa on the command line still wins
        too, last-flag-wins like every other pair here.
        feature-p-assertions-switch-and-strict-default }
      NoAssertionsFlag := True;
      AssertionsVal := False;  { PasInitDefines already ran; see its comment }
      Inc(i);
    end
    else if option = '--mimic-fpc' then
    begin
      MimicFpc := True;
      { mimic == "behave like FPC" == the --strict-fpc umbrella (case / operator /
        visibility / require-forward — all validated green across fgl, Synapse,
        fpjson 203/203 and the conformance pass-set)... }
      EnableStrictFpc;
      { ...PLUS what makes pxx claim to BE FPC, which --strict-fpc alone does not:
        FPC defaults {$I+} ON (the pxx-lax default stays quiet pending the user's
        dialect call — feature-pascal-io-checks-i-plus), and the curated FPC define
        set installed at lex time by {$MIMIC FPC}/PasApplyMimicDefines.
        NOT included (in either --strict-fpc or here): StrictOverload — our RTL
        uses undirectived overloads by design, so it would fail to compile the
        very corpora --mimic-fpc exists to build; see EnableStrictFpc. }
      IChecksVal := True;
      { AND assertions OFF, which is FPC's default and not ours: FPC compiles
        Assert out unless -Sa. Without this, a program whose only difference
        from an FPC build is a failing Assert exits 1 under --mimic-fpc and 0
        under `fpc -Mobjfpc`, so the output is not bit-identical -- measured
        2026-09-09 on a probe whose main-unit Assert raised only under pxx.
        This sits in the mimic arms and NOT in EnableStrictFpc on the {$I+}
        precedent one line above: EnableStrictFpc carries COMPILE-TIME parity
        (case, operator, visibility, require-forward) and a RUNTIME-polarity
        default belongs to "claim to BE FPC", not to the strict umbrella --
        --strict-fpc on its own must not silently delete a user's assertions.
        A source-level {$ASSERTIONS ON} still wins (that is what the two corpus
        rows using Assert do), and a later -Sa on the command line still wins
        too, last-flag-wins like every other pair here.
        feature-p-assertions-switch-and-strict-default }
      NoAssertionsFlag := True;
      AssertionsVal := False;  { PasInitDefines already ran; see its comment }
      Inc(i);
    end
    else if (option = '--strict') or (option = '--require-forward') then
    begin
      { FPC-parity routine visibility: no pre-scan auto-forward — a routine must
        be defined above the call, be `forward;`-declared, sit in an interface
        section, or be a class method (feature-require-forward-strict-mode).
        `--strict` is the umbrella name; require-forward is its first check. }
      RequireForward := True;
      Inc(i);
    end
    else if option = '--permissive-overload' then
    begin
      StrictOverload := False;
      Inc(i);
    end
    else if (Copy(option, 1, 18) = '-ffile-prefix-map=') or
            (Copy(option, 1, 19) = '-fmacro-prefix-map=') then
    begin
      { gcc's prefix maps, for __FILE__ (pxx writes no debug info that names
        a directory): `__FILE__` that starts with OLD has it replaced by NEW,
        so a build reproduces byte for byte from any directory. Several may be
        given. As in gcc (checked against 15.2): a matching -ffile-prefix-map
        beats every -fmacro-prefix-map, and within one kind the LAST match
        wins.
        feature-c-ffile-prefix-map }
      if Copy(option, 1, 18) = '-ffile-prefix-map=' then
        pmArg := Copy(option, 19, Length(option))
      else
        pmArg := Copy(option, 20, Length(option));
      pmEq := Pos('=', pmArg);
      if (pmEq < 2) then
        Error(option + ': expected OLD=NEW');
      if CPrefixMapCount > 15 then
        Error('too many -f*-prefix-map options (16 at most)');
      CPrefixMapOld[CPrefixMapCount] := Copy(pmArg, 1, pmEq - 1);
      CPrefixMapNew[CPrefixMapCount] := Copy(pmArg, pmEq + 1, Length(pmArg));
      CPrefixMapIsFile[CPrefixMapCount] := Copy(option, 1, 18) = '-ffile-prefix-map=';
      Inc(CPrefixMapCount);
      Inc(i);
    end
    else if (option = '-fcommon') or (option = '-fno-common') then
    begin
      { -fcommon: a C tentative definition (`int x;` at file scope) is a COMMON
        symbol in an x86-64 object, so several objects may each have one, as
        NetBSD's net_stub.c relies on. Default -fno-common, as gcc 10+.
        feature-c-fcommon-tentative-definitions-are-common-symbols }
      CObjCommon := option = '-fcommon';
      Inc(i);
    end
    else if (option = '-fstack-protector-strong') or
            (option = '-fno-stack-protector') then
    begin
      { gcc's strong stack protector, x86-64 C, global guard only: a function
        with a local array (or a struct holding one), an address-taken local or
        alloca keeps a copy of __stack_chk_guard at rbp-8 and calls
        __stack_chk_fail() if it changed by the time it returns. The LAST of the
        two flags wins, as in gcc, so a Makefile can switch one file off.
        feature-c-stack-protector-strong-global-guard }
      CSspStrong := option = '-fstack-protector-strong';
      CSspProc := -1;
      Inc(i);
    end
    else if (option = '-fstack-protector') or (option = '-fstack-protector-all') or
            (option = '-fstack-protector-explicit') then
    begin
      { refused, not ignored: accepting a protector flag and protecting less
        than it says is the one failure a hardening flag must not have }
      writeln(StdErr, 'unsupported option: ', option,
              ' (only -fstack-protector-strong with -mstack-protector-guard=global is implemented)');
      Halt(1);
    end
    else if Copy(option, 1, 24) = '-mstack-protector-guard=' then
    begin
      if option <> '-mstack-protector-guard=global' then
      begin
        writeln(StdErr, 'unsupported option: ', option,
                ' (only -mstack-protector-guard=global is implemented)');
        Halt(1);
      end;
      CSspGuardGlobal := True;
      Inc(i);
    end
    { ---- gcc-driver spellings, so a C project's own compile line runs
      unchanged: `$(CC) $(CFLAGS) -c $< -o $@` with Rainyday's kernel CFLAGS.
      Each one either says what pxx already does or is refused; none is
      swallowed. feature-c-accept-rainydays-gcc-kernel-cflags ---- }
    else if option = '-c' then
    begin
      EmitObjMode := True;   { = --emit-obj }
      Inc(i);
    end
    else if option = '-o' then
    begin
      if i + 1 > ParamCount then
        begin writeln(StdErr, '-o: expected an output file name'); Halt(1); end;
      if CGccOutFile <> '' then
        begin writeln(StdErr, '-o given twice'); Halt(1); end;
      CGccOutFile := ParamStr(i + 1);
      Inc(i, 2);
    end
    else if option = '-ffreestanding' then
    begin
      { = --freestanding (kernel code, no runtime underneath), and gcc's
        __STDC_HOSTED__ 0 }
      FreestandingMode := True;
      FunctionSections := True;
      NoSignals := True;
      CStaticDataMode := True;
      CGccHostedZero := True;
      Inc(i);
    end
    else if (Copy(option, 1, 5) = '-std=') or (option = '-ansi') then
    begin
      CStdC23 := False;          { the last -std= wins, as in gcc }
      CxxGnuMode := False;
      CStdC89 := False;
      CGccStrictAnsi := False;
      if (option = '-std=c89') or (option = '-std=c90') or (option = '-ansi') or
         (option = '-std=iso9899:1990') then
        begin CGccStdVersion := ''; CGccStrictAnsi := True; CStdC89 := True; end
      else if option = '-std=iso9899:199409' then
        begin CGccStdVersion := '199409L'; CGccStrictAnsi := True; CStdC89 := True; end
      else if (option = '-std=gnu89') or (option = '-std=gnu90') then
        begin CGccStdVersion := ''; CStdC89 := True; end
      else if (option = '-std=c99') or (option = '-std=c9x') or (option = '-std=iso9899:1999') then
        begin CGccStdVersion := '199901L'; CGccStrictAnsi := True; end
      else if (option = '-std=gnu99') or (option = '-std=gnu9x') then
        CGccStdVersion := '199901L'
      else if (option = '-std=c11') or (option = '-std=c1x') or (option = '-std=iso9899:2011') then
        begin CGccStdVersion := '201112L'; CGccStrictAnsi := True; end
      else if (option = '-std=gnu11') or (option = '-std=gnu1x') then
        CGccStdVersion := '201112L'
      else if (option = '-std=c17') or (option = '-std=c18') or
              (option = '-std=iso9899:2017') or (option = '-std=iso9899:2018') then
        begin CGccStdVersion := '201710L'; CGccStrictAnsi := True; end
      else if (option = '-std=gnu17') or (option = '-std=gnu18') then
        CGccStdVersion := '201710L'
      { C23 (wlroots asks for it in every unit): bool/true/false, alignas,
        alignof, static_assert, thread_local and typeof as keywords, [[...]]
        attributes, __has_c_attribute, a <stdbool.h> that defines nothing.
        What is not implemented (nullptr, constexpr, auto, _BitInt, #embed,
        #elifdef) is an error where it is used, never another meaning.
        feature-c-std-c23 }
      else if (option = '-std=c23') or (option = '-std=c2x') or (option = '-std=iso9899:2024') then
        begin CGccStdVersion := '202311L'; CGccStrictAnsi := True; CStdC23 := True; end
      else if (option = '-std=gnu23') or (option = '-std=gnu2x') then
        begin CGccStdVersion := '202311L'; CStdC23 := True; end
      { a C++ dialect (--cxx17 compiles every one as C++17): c++NN is
        strict, __STRICT_ANSI__ as g++ (libstdc++'s numeric_traits takes
        __int128 there); gnu++NN predefines the __int128 INT_N macros.
        Without either the predefines were neither, and
        __numeric_traits_integer<__int128> neither mode's.
        bug-cxx17-predefs-are-neither-strict-nor-gnu-mode }
      else if (Copy(option, 1, 8) = '-std=c++') then CGccStrictAnsi := True
      else if (Copy(option, 1, 10) = '-std=gnu++') then CxxGnuMode := True
      else
      begin
        writeln(StdErr, 'unsupported option: ', option,
                ' (pxx C is C89 to C23: -std=c89/c99/c11/c17/c23 and their gnu forms are accepted)');
        Halt(1);
      end;
      Inc(i);
    end
    else if (Copy(option, 1, 4) = '-Wl,') or (Copy(option, 1, 4) = '-Wa,') or
            (Copy(option, 1, 4) = '-Wp,') then
    begin
      writeln(StdErr, 'unsupported option: ', option,
              ' (no external assembler/linker/preprocessor to pass it to)');
      Halt(1);
    end
    else if (Length(option) > 2) and (option[1] = '-') and (option[2] = 'W') then
    begin
      { -Wall, -Wextra, -Wno-x, -Werror=x: which DIAGNOSTICS to print. They
        change no code, and pxx has its own (smaller) warning set, so they are
        accepted and have no effect. -Werror itself is handled above. }
      Inc(i);
    end
    else if (option = '-fPIE') or (option = '-fpie') then
    begin
      { an --emit-obj object for a position-independent EXECUTABLE (Linux's
        decompressor, arch/x86/boot/compressed, linked -pie and asserting no
        run-time relocation): `&f` of another object's function is
        `mov f@GOTPCREL(%rip)` (R_X86_64_REX_GOTPCRELX), as gcc writes it,
        not a load of pxx's own slot holding an absolute R_X86_64_64; ld
        relaxes it to a lea when f is defined in the link. }
      CGccPie := True;
      Inc(i);
    end
    else if (option = '-fno-pic') or (option = '-fno-PIC') or
            (option = '-fno-pie') or (option = '-fno-PIE') then
    begin
      { what pxx objects already are: data is reached PC-relative or through
        absolute 64-bit relocations, never through a GOT. On i386 it drops
        the per-body PC anchor: data is addressed absolutely (R_386_32), as
        gcc -fno-pic does. 12 bytes a function and 6 a reference that
        Linux's 16-bit setup code cannot spare. An import from another
        object still goes through its slot, from an inline anchor. }
      C386NoPic := True;
      Inc(i);
    end
    else if (option = '-fno-asynchronous-unwind-tables') or
            (option = '-fno-unwind-tables') then
    begin
      Inc(i);   { pxx emits no .eh_frame }
    end
    else if (option = '-fno-rtti') or (option = '-frtti') then
    begin
      { C++: gcc builds with -fno-rtti. A vtable's type_info slot is then
        0 and no type_info is referenced (g++'s; the objects gcc's cc1
        links have no _ZTI* for its classes) }
      {$ifndef PXX_NO_CFRONT}CxaRTTI := option = '-frtti';{$endif}
      CxxNoRTTI := option = '-fno-rtti';
      Inc(i);
    end
    else if (option = '-fno-exceptions') or (option = '-fexceptions') then
    begin
      { C++ (--cxx17): with exceptions, every local with a destructor is
        registered with lib/cxxrt and try/throw are lowered onto it; gcc
        itself builds with -fno-exceptions, where none of that is wanted }
      CxxNoExceptions := option = '-fno-exceptions';
      Inc(i);
    end
    else if (option = '-fno-builtin') or (Copy(option, 1, 13) = '-fno-builtin-') then
    begin
      { pxx substitutes nothing for a call by its library NAME: memcpy(),
        strlen() and the rest are ordinary external calls already, which is
        all -fno-builtin asks. (`__builtin_memcpy` spelled out still means
        memcpy, as under gcc.) }
      Inc(i);
    end
    else if Copy(option, 1, 18) = '-mindirect-branch=' then
    begin
      { Spectre v2: the thunks are the program's own (thunk-extern), as Linux
        and Rainyday build. pxx's indirect calls always have their target in a
        register, and it makes no jump tables, so -mindirect-branch-register
        and -fno-jump-tables ask nothing more.
        feature-c-retpoline-indirect-branch-thunks }
      if option = '-mindirect-branch=thunk-extern' then CRetpoline := True
      else if option = '-mindirect-branch=keep' then CRetpoline := False
      else
      begin
        writeln(StdErr, option, ': pxx has thunk-extern (the program defines __x86_indirect_thunk_<reg>) and keep');
        Halt(1);
      end;
      Inc(i);
    end
    else if (option = '-fcf-protection') or (Copy(option, 1, 16) = '-fcf-protection=') then
    begin
      if (option = '-fcf-protection') or (option = '-fcf-protection=full') or
         (option = '-fcf-protection=branch') then CCfBranch := True
      else if (option = '-fcf-protection=none') or (option = '-fcf-protection=return') then
        CCfBranch := False   { return: shadow stacks, which ask nothing of the code }
      else if option <> '-fcf-protection=check' then
      begin
        writeln(StdErr, option, ': pxx has -fcf-protection=full, branch, return, none and check');
        Halt(1);
      end;
      Inc(i);
    end
    else if (option = '-mindirect-branch-register') or (option = '-mno-indirect-branch-register') or
            (option = '-fno-jump-tables') or (option = '-mfunction-return=keep') then
      Inc(i)
    else if option = '-mno-red-zone' then
    begin
      CGccNoRedZone := True;   { checked against --freestanding below }
      Inc(i);
    end
    else if option = '-mgeneral-regs-only' then
    begin
      CGccGeneralRegs := True;   { checked against --freestanding below }
      Inc(i);
    end
    else if option = '-ffixed-x18' then
    begin
      { the aarch64 platform register (Linux's shadow call stack, a kernel's
        per-CPU pointer): the backend never allocates x18, so the option is
        already true of everything it emits -- checked by the
        c_a64_freestanding_int row (no x18 in the object). Accepted on any
        target, as gcc accepts it for aarch64 only; elsewhere it is a no-op.
        feature-aarch64-kernel-mode-codegen }
      Inc(i);
    end
    else if (option = '-msse') or (option = '-msse2') or (option = '-mhard-float') then
    begin
      { SSE float in --freestanding code, which otherwise refuses it: Linux
        builds its FPU units (amdgpu's display core) with CC_FLAGS_FPU, the
        kernel bracketing them with kernel_fpu_begin/end, and a driver run as
        a process (Rainyday's drivers/gpu) owns its FPU state anyway. Hosted
        code uses SSE already, so there it changes nothing. The last of these
        and -mno-sse/-mno-sse2/-msoft-float wins, as with gcc.
        feature-c-freestanding-sse-float-on-request }
      CGccHardFloat := True;
      Inc(i);
    end
    else if (option = '-mno-sse') or (option = '-mno-sse2') or (option = '-msoft-float') then
    begin
      CGccHardFloat := False;
      Inc(i);
    end
    else if option = '-m16' then
    begin
      { gcc -m16: 32-bit code for real mode, every 32-bit operand and address
        behind 0x66/0x67 (gas .code16gcc). Linux's 16-bit setup. i386 objects;
        the re-encoding runs after DCE. feature-i386-m16-re-encoding }
      C386M16 := True;
      Inc(i);
    end
    else if Copy(option, 1, 10) = '-mregparm=' then
    begin
      { gcc -m32 -mregparm=N: a C function's first N integer argument words
        in eax, edx, ecx. GRUB i386-pc builds all its C so. i386 only, as gcc
        (which refuses it in 64-bit mode). feature-c-i386-regparm-and-rtd }
      if (Length(option) <> 11) or not (option[11] in ['0'..'3']) then
        Error('-mregparm=N takes N from 0 to 3, not ' + Copy(option, 11, Length(option) - 10));
      C386Regparm := Ord(option[11]) - Ord('0');
      Inc(i);
    end
    else if (option = '-freg-struct-return') or (option = '-fpcc-struct-return') then
    begin
      { gcc -m32: a struct result of 1, 2, 4 or 8 bytes in eax / edx:eax
        rather than through a hidden pointer (I386RegStructRet). GRUB
        i386-pc builds with it. The last of the two wins, as with gcc.
        feature-c-i386-regparm-and-rtd }
      C386RegStructRet := option = '-freg-struct-return';
      Inc(i);
    end
    else if Copy(option, 1, 27) = '-mpreferred-stack-boundary=' then
    begin
      { 2**N-byte stack alignment at a call. N <= 2 on i386 says 4 bytes,
        which a call site has without realigning: Linux's 16-bit setup and
        its decompressor build so, and the realignment cost 13 bytes a call
        against a 32 KB limit. Larger N keeps the SysV 16. }
      C386StackBound4 := (Length(option) = 28) and (option[28] >= '0') and (option[28] <= '2');
      Inc(i);
    end
    else if option = '-mrtd' then
    begin
      { a non-variadic C function pops its own stack arguments (i386) }
      C386Rtd := True;
      Inc(i);
    end
    else if (option = '-fPIC') or (option = '-fpic') then
    begin
      { An --emit-obj object that goes into a shared library: thread-locals
        are initial-exec, the runtime's copies (crtl, the pxx RTL) are HIDDEN
        so the library neither exports nor interposes them, and relocatable
        calls are PLT32. Meant for C built against the host libc's headers
        (-nostdinc and glibc's), where the runtime in an object is only pxx's
        own helpers. With crtl inside, each library would get its own heap.
        Data of DEFAULT visibility is reached through the GOT (CWeakDataViaGot).
        feature-c-emit-obj-objects-can-go-into-a-shared-library }
      CPicMode := True;
      CTlsInitialExec := True;
      Inc(i);
    end
    else if (option = '-fvisibility=hidden') or (option = '-fvisibility=default') then
    begin
      { gcc's default visibility for this unit's definitions. hidden keeps an
        unmarked definition out of a shared library's dynamic symbols; an
        explicit visibility("default") still exports. crtl's copies are not
        the unit's: they keep their own binding. }
      CVisHiddenDefault := option = '-fvisibility=hidden';
      Inc(i);
    end
    else if Copy(option, 1, 12) = '-ftls-model=' then
    begin
      { gcc's TLS models for an x86-64 object (--emit-obj). initial-exec makes a
        `static` thread-local go through the GOT (R_X86_64_GOTTPOFF) like an
        extern one already does, so the object can go into a shared library
        that is loaded at startup (systemd's libsystemd-shared). local-exec is
        the default. pxx has no general-dynamic: a dlopen()ed library still
        cannot use these objects.
        feature-c-emit-obj-objects-can-go-into-a-shared-library }
      if option = '-ftls-model=initial-exec' then CTlsInitialExec := True
      else if option = '-ftls-model=local-exec' then CTlsInitialExec := False
      else
      begin
        writeln(StdErr, 'unsupported option: ', option,
                ' (-ftls-model=initial-exec and local-exec are what pxx emits)');
        Halt(1);
      end;
      Inc(i);
    end
    else if Copy(option, 1, 9) = '-mcmodel=' then
    begin
      { pxx's x86-64 code reaches data and code PC-relative (R_X86_64_PC32)
        or through 64-bit absolutes (R_X86_64_64) -- never the zero-extended
        32-bit absolute (R_X86_64_32) that ties `small` to the low 2 GiB nor
        the sign-extended one kernel code may use. That is valid in the top
        2 GiB (kernel) and the low 2 GiB (small) alike. medium promises
        data BEYOND +-2 GiB of the code, which PC32 cannot reach: refused.
        large is accepted for one reason, GRUB's x86_64-efi modules: the
        module loader and its verifier allow PC32 only to a symbol of the
        same module, so every IMPORTED variable is reached through a private
        8-byte slot filled by R_X86_64_64 (X64LargeImportSlot), and calls to
        imports already go through such slots. A module's own code and data
        stay PC32, which GRUB allows: its sections are loaded as one block. }
      if option = '-mcmodel=kernel' then CGccCmodelKernel := True
      else if option = '-mcmodel=large' then CGccCmodelLarge := True
      else if option <> '-mcmodel=small' then
      begin
        writeln(StdErr, 'unsupported option: ', option,
                ' (-mcmodel=small, kernel and large are what pxx code satisfies)');
        Halt(1);
      end;
      CGccCmodelSet := True;
      Inc(i);
    end
    else if option = '-fsigned-char' then
    begin
      { Override the target psABI's plain-`char` signedness; real projects pass
        these. See CPlainCharSigned (cparser.inc), the single source. }
      CCharSignedOpt := 1;
      Inc(i);
    end
    else if (option = '-fwrapv') or (option = '-fno-strict-overflow') then
    begin
      CWrapV := True;
      Inc(i);
    end
    else if (option = '-fno-wrapv') or (option = '-fstrict-overflow') then
    begin
      CWrapV := False;
      Inc(i);
    end
    else if option = '-funsigned-char' then
    begin
      CCharSignedOpt := 0;
      Inc(i);
    end
    else if (option = '--no-unhandled-handler') or
            (option = '-fno-unhandled-handler') then
    begin
      NoUnhandledHandler := True;
      Inc(i);
    end
    else if (option = '--no-auto-var') or
            (option = '-fno-auto-var') then
    begin
      EnableAutoVar := False;
      Inc(i);
    end
    else if (option = '--no-lazy-var') or
            (option = '-fno-lazy-var') then
    begin
      EnableLazyVar := False;
      Inc(i);
    end
    else if (Length(option) > 3) and (option[1] = '-') and (option[2] = 'F') and (option[3] = 'u') then
    begin
      { -Fu<dir> (FPC-style): add a Pascal-unit (`uses`) search root only. }
      AddPasUnitDir(PasOptionTail(option, 4));
      Inc(i);
    end
    else if (Length(option) > 3) and (option[1] = '-') and (option[2] = 'F') and (option[3] = 'i') then
    begin
      { -Fi<dir> (FPC-style): add a {$I file} include search root. }
      AddPasIncDir(PasOptionTail(option, 4));
      Inc(i);
    end
    else if (option = '-include') or
            ((Length(option) > 8) and (Copy(option, 1, 8) = '-include')) then
    begin
      { -include <file> (gcc): preprocess <file> as if `#include "<file>"` were
        the first line of the primary source, WITHOUT shifting its line numbers.
        This is not a convenience: it is how kernel-style build systems inject
        their generated config header, and busybox's Makefile.flags puts
        `-include include/autoconf.h` on every one of its ~145 translation
        units. Without it, not one of them compiles from its own build system.

        Both spellings, because both are in the wild: `-include f` (a separate
        argument, what gcc documents and what every Makefile writes) and
        `-includef` / `-include=f` glued on. }
      if option = '-include' then
      begin
        if i + 1 > ParamCount then
          begin writeln(StdErr, '-include: expected a file name'); Halt(1); end;
{$ifndef PXX_NO_CFRONT}
        AddCmdInclude(ParamStr(i + 1));
{$endif}
        Inc(i, 2);
      end
      else
      begin
{$ifndef PXX_NO_CFRONT}
        if option[9] = '=' then AddCmdInclude(PasOptionTail(option, 10))
        else                    AddCmdInclude(PasOptionTail(option, 9));
{$endif}
        Inc(i);
      end;
    end
    else if (Length(option) >= 10) and (Copy(option, 1, 10) = '-idirafter') then
    begin
      { gcc's -idirafter DIR / -idirafterDIR: see AddAfterCIncludeDirs }
      if Length(option) = 10 then
      begin
        if i + 1 > ParamCount then Error('-idirafter needs a directory');
        SetLength(CAfterIncDirs, CAfterIncCount + 1);
        CAfterIncDirs[CAfterIncCount] := ParamStr(i + 1);
        Inc(CAfterIncCount);
        Inc(i, 2);
      end
      else
      begin
        SetLength(CAfterIncDirs, CAfterIncCount + 1);
        CAfterIncDirs[CAfterIncCount] := PasOptionTail(option, 11);
        Inc(CAfterIncCount);
        Inc(i);
      end;
    end
    else if (Length(option) > 2) and (option[1] = '-') and (option[2] = 'I') then
    begin
      { -I<dir>: add a search root for BOTH C `#include` and Pascal `uses`
        (project / library dir), per feature-dynamic-include-paths-config. }
{$ifndef PXX_NO_CFRONT}
      AddCIncludeDir(PasOptionTail(option, 3));
{$endif}
      { the Pascal half of -I runs in every configuration }
      AddPasUnitDir(PasOptionTail(option, 3));
      Inc(i);
    end
    else if (Length(option) > 2) and (option[1] = '-') and
            ((option[2] = 'd') or (option[2] = 'D')) then
    begin
      PasDefineCommandOption(3);
      { Also capture for the C preprocessor (raw, may carry `=value`). }
      if CCmdDefCount < MAX_C_CMD_DEFINES then
      begin
        CCmdDefRaw[CCmdDefCount] := PasOptionTail(option, 3);
        Inc(CCmdDefCount);
      end;
      Inc(i);
    end
    else if (Length(option) > 2) and (option[1] = '-') and
            ((option[2] = 'u') or (option[2] = 'U')) then
    begin
      PasUndefineCommandOption(3);
      { into the SAME list as -D, marked #1: gcc applies -D and -U in the order
        given, so `-U__GNUC__ -D__GNUC__=8` is 8 (pxx read it as undefined) }
      if CCmdDefCount < MAX_C_CMD_DEFINES then
      begin
        CCmdDefRaw[CCmdDefCount] := #1 + PasOptionTail(option, 3);
        Inc(CCmdDefCount);
      end;
      Inc(i);
    end
    else if (Length(option) > 2) and (option[1] = '-') and
            ((option[2] = 'm') or (option[2] = 'M')) then
    begin
      { Dialect modes are accepted now; semantics remain the current objfpc-like subset. }
      if not PasObjFpcModeOption then
        begin writeln(StdErr, 'unsupported Pascal mode: ', option); Halt(1); end;
      Inc(i);
    end
    else if (Length(option) > 0) and (option[1] = '-') then
    begin
      ReportBadOption(option);
      Halt(1);
    end
    else
      readingOptions := False;
  end;
  if (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) or
     (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) or
     (TargetArch = TARGET_WASM32) then
    TARGET_PTR_SIZE := 4
  else
    TARGET_PTR_SIZE := 8;
  { Default the SoC from the ISA when a generic target was named — exactly the
    assumption those spellings have always carried, now stated once instead of
    being implied in the validation message, the two IRAM constants and the
    encoder header. decide-esp-soc-axis-and-capability-table }
  if TargetSoc = SOC_NONE then
  begin
    if TargetArch = TARGET_XTENSA then TargetSoc := SOC_ESP32S3
    else if TargetArch = TARGET_RISCV32 then TargetSoc := SOC_ESP32C3;
  end;
  { A FREESTANDING ESP OBJECT is a piece of a kernel or firmware the user links
    with their own entry, vectors and linker script (Gibux on the ESP32-S3).
    It takes the bare profile's runtime -- no ESP-IDF underneath, so none of
    app_main's runtime, PXXIdfStdWrite or the lwip/stdio/heap_caps imports the
    IDF platform backend brings -- but NOT the bare IMAGE's constraints: the
    ABI stays the chip's (windowed on a named xtensa chip, gcc's default and
    what the kernel's own .S window handlers serve), and the SoC is not
    limited to the two whose memory map the bare image hardcodes, because an
    object has no map. feature-xtensa-freestanding-objects-carry-the-idf-application-runtime }
  if FreestandingMode and EmitObjMode and
     ((TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32)) then
  begin
    EspBareBoot := True;
    EspFreestandingObj := True;
  end;
  if EspBareBoot and (TargetArch <> TARGET_RISCV32) and (TargetArch <> TARGET_XTENSA) then
  begin writeln(StdErr, '--esp-profile=bare requires an ESP target: a SoC name '
        + '(--target=esp32c3, esp32s3, ...) or the generic --target=riscv32 / '
        + '--target=xtensa, which mean esp32c3 / esp32s3'); Halt(1); end;
  { The thread-safe runtime (heap/ARC locks, statement-atomic I/O) exists on
    x86-64 (hand-emitted lock blobs), i386 (Pascal softlock in builtinheap via
    PXX_TS_SOFTLOCK + the 386 I/O lock stubs), and aarch64/arm32 (IR_ATOMIC
    lowered to the load-exclusive/store-exclusive loop, plus each backend's own
    port of EmitIoLockStubs). On other targets --threadsafe would silently emit
    an UNLOCKED runtime, so fail clearly instead
    (feature-threadsafe-heap-contract / feature-i386-threadsafe-locks).

    TargetHasThreadSafeLocks (util.inc) IS THE AUTHORITY on which targets are
    supported, and the only place that list is written down. It used to be this
    condition, and was corrected 2026-08-30 when this comment named two targets
    while the code under it admitted four and two other sites had copied the
    narrower answer (builtinheap.pas PXXStrIncRef, ir_codegen_aarch64.inc
    EmitHeapAllocLockedA64 -- the latter inside the very backend that implements
    it). It became a function when `import threading` needed to ask the same
    question to tell a wasm32 user that threading is absent rather than
    prescribe this flag, which this line would then refuse. }
  { WHY THIS IS REFUSED AND NOT A TODO (it used to be the message itself, which
    told users about our allocator's internals): on a single-core target the
    existing lock would be UNSAFE rather than merely absent. PXXHeapSpin
    (builtinheap.pas) is a plain exchange spin with NO interrupt masking, so a
    task holding it that is preempted by an allocating interrupt handler
    DEADLOCKS -- the only code that can release the lock is the task the
    handler is standing on -- and the chip hangs with no output. That is
    strictly worse than the unlocked allocator it would replace. An acquire
    here must MASK INTERRUPTS, which is what ESP-IDF chose
    portENTER_CRITICAL_SAFE for. Do not add a target to the softlock list
    without that; see devdocs/dev/esp32-hardening-map.md. }
  if ThreadSafeMode and (not TargetHasThreadSafeLocks) then
  begin writeln(StdErr, '--threadsafe is available for x86-64, i386, aarch64 and arm32 only; it is refused for ' + TargetArchName(TargetArch) + '.'); Halt(1); end;
  { BARE IS C3 AND S3 ONLY, refused by name for every other NAMED chip. The bare
    image's load org and console are per-chip MMIO, and the table has them for
    exactly two parts: SocIramBase answers the S3's $40378000 for every xtensa
    chip and the C3's for every riscv32 one, and PutC writes UART0 at
    $60000000 -- right for the C3/S3, wrong for the classic ESP32 ($3FF40000)
    and the S2 ($3F400000), whose IRAM maps differ too. So `--target=esp32
    --esp-profile=bare` built an S3-shaped image and said ok. Measured
    2026-09-24; the IDF profile is unaffected (IDF owns the map there) and
    runs on the classic ESP32 under qemu -M esp32. }
  if EspBareBoot and (not EspFreestandingObj) and SocExplicit and (TargetSoc <> SOC_ESP32S3) and
     (TargetSoc <> SOC_ESP32C3) then
  begin writeln(StdErr, '--esp-profile=bare supports esp32s3 and esp32c3 only: the bare image hardcodes their load address and UART0 base, and ' + SocName(TargetSoc) + ' has a different memory map. Use the ESP-IDF profile (drop --esp-profile=bare), which works for ' + SocName(TargetSoc) + ' because IDF owns the map.'); Halt(1); end;
  if XtensaHasFpu and (TargetSoc = SOC_ESP32S2) then
  begin writeln(StdErr, '--xtensa-fpu: the esp32s2 has no FPU (XCHAL_HAVE_FP = 0); drop the flag -- Single and Double go through softfloat'); Halt(1); end;
  if EspBareBoot and (not EspFreestandingObj) and (TargetArch = TARGET_XTENSA) and (XtensaABI = XTENSA_ABI_WINDOWED) then
  begin writeln(StdErr, '--esp-profile=bare on xtensa requires Call0 (omit --xtensa-abi=windowed): the windowed ABI needs window-overflow exception handlers + vecbase that bare-metal does not install'); Halt(1); end;
  { Derive the platform from the target unless --platform= set it explicitly.
    esp targets (xtensa/riscv32) and bare-metal profiles are esp; all else is
    posix. The platform axis stays independent: an explicit --platform overrides
    this (e.g. a hosted RTOS on xtensa later). }
  DeriveTargetPlatform;
  ApplyNativeKernel;
  { A NAMED xtensa chip (--target=esp32 / esp32s2 / esp32s3) on the IDF
    platform means WINDOWED unless --xtensa-abi says otherwise. ESP-IDF on
    every xtensa chip enters app_main with CALLX8 and expects RETW, so the Call0
    default produced an object that linked and could not run -- the silent
    wrong build the esp32c3 hosted-linux fix (747054b6df) closed on riscv32.
    IDF is the assumed ESP profile and bare is a test vehicle (owner's standing
    ruling), so the chip name alone builds what IDF can call.
    SCOPE, deliberately: the NAMED chip only. Generic --target=xtensa keeps
    Call0 -- it is the qemu linux-user spelling every hosted xtensa row uses --
    and --esp-profile=bare keeps Call0 by requirement (refused windowed above,
    and excluded here so a bare chip build is not flipped INTO that refusal).
    bug-a-target-esp32s3-builds-a-call0-object-that-esp-idf-cannot-call }
  if SocExplicit and SocIsXtensa(TargetSoc) and (not XtensaAbiExplicit) and
     ((not EspBareBoot) or EspFreestandingObj) and (TargetPlatform = PLATFORM_ESP) then
    XtensaABI := XTENSA_ABI_WINDOWED;
  { ESP IMPLIES --compact-classes: memory is precious on that target (user,
    2026-08-21) and the root slots cost data per class declared. An explicit
    --compact-classes / --no-compact-classes anywhere on the command line wins,
    so an ESP build that wants a class-keyed default comparer can turn it back
    on. An implied flag that changes what COMPILES is a surprise unless
    documented -- and it is NOT yet: this comment said "documented in docs/"
    and on 2026-09-24 nothing under docs/ named it.
    HERE, after derivation, and not in the --platform=esp handler where it
    was: there it fired only for the SPELLED platform, so the derived ESP
    routes -- xtensa, --esp-profile=bare, a chip name -- built with full class
    slots. Measured 2026-09-24: `--target=esp32c3` and `--target=riscv32
    --platform=esp` differed by 56 bytes on a C hello for this reason alone. }
  if (TargetPlatform = PLATFORM_ESP) and (not CompactClassesExplicit) then
    CompactClasses := True;
  { --rv32-rvc: only meaningful once the target is settled }
  if not RvcOptExplicit then RvcOptRequested := TargetPlatform = PLATFORM_ESP;
  RvcOn := RvcOptRequested and (TargetArch = TARGET_RISCV32);
  { --os=openbsd goes through libc by default, on x86-64 and arm64 (OpenBSD
    supports only libc as its system-call interface); --rtl-raw keeps the static
    direct-syscall build. Decided before the defines: obsdabi selects its libc
    bottom with PXX_OBSD_LIBC. The refusals below say the rest. }
  if RtlRawExplicit and RtlOverLibc then
    ErrorNoPos('--rtl-raw and --rtl-libc contradict each other');
  if (TargetKernel = KERNEL_OPENBSD) and not RtlRawExplicit then
    RtlOverLibc := True;
  if RtlOverLibc and (TargetKernel = KERNEL_OPENBSD) and
     ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_AARCH64)) then
  begin
    KernelLibc := True;
    RtlOverLibc := False;
  end;
  PasApplyTargetDefines;
  PasApplyPlatformDefines;
  { AFTER PasApplyTargetDefines and after the target is settled: the compiler
    profile picks its CPU define from TargetArch. }
  if MimicFpcCompiler then PasApplyMimicCompilerDefines
  else if MimicFpc then PasApplyMimicDefines;
  { -g (DWARF Tier-1) implies -O0 unless the user explicitly chose an -O level:
    opt passes (inline, DCE, jump threading) relocate/elide source lines and small
    functions, so breakpoints and single-step break. `-g -O2` is still honoured for
    users who accept degraded debug info. See feature-optimization-levels. }
  if DebugInfo and not OptLevelExplicit then OptLevel := 0;
  { -O3 turns dead-code elimination on; -O2, the default, does NOT. Promotion to
    the default was ATTEMPTED TWICE on 2026-09-22 and REFUSED BOTH TIMES by a
    full tier. Do not spend the mechanical work again without reading both
    refusals -- bug-a-a-pascal-hello-world-is-63kb-after-emission-size-dce.

    PROMISE is not in dispute and is why this keeps being tried: over nine real
    examples/** programs, 4,424,828 -> 1,475,708 bytes, -66%, self-host
    fixedpoint converging at the promoted setting.

    ATTEMPT 2 (4949/4955 pass, RED): two CORRECTNESS regressions, both of the
    class bug-a-compiler-emitted-runtime-stubs-are-invisible-to-every-gate-we-run
    names in its own summary. `--fpc-float-errors` division by zero gives rc 139
    instead of 208, and `--fpc-mem-errors` nilread gives 139 instead of 216 --
    raw SIGSEGV where a controlled runtime error is owed, because the pass drops
    a handler that nothing in the call graph points at. Both reproduce in one
    line and both are correct under `--no-dce`. Plus wasm32, where the backend's
    own guard refuses the build: "--dce dropped slot 0 (PXXHdrInit) and
    something live still references it -- the live set is not closed under the
    call graph".

    AND THE FIXEDPOINT CANNOT SEE ANY OF IT. It converges at the promoted
    setting, in 2 rounds, and it would converge the same way if the pass dropped
    every handler in the tree: its discriminating power is exactly the set of
    constructs compiler.pas writes about itself, and the signal runtime is not
    one of them. A gate's authority is scoped to what it can DISCRIMINATE, and a
    green row cannot tell you which of the two it is.

    THE ARGUMENT THIS COMMENT USED TO MAKE FOR -O3 WAS FALSE AND IS KEPT HERE AS
    THE REASON THE PROMOTION TOOK TWO ATTEMPTS. It said: optdiff sweeps ~900
    programs demanding identical behaviour at -O0/-O2/-O3, so the opt tier IS a
    whole-corpus --dce differential. Every clause is true and the corpus does
    include test/*.c -- but optdiff BUILDS HOST-ONLY. It varies the -O level and
    holds the TARGET fixed, so it could not contain `--dce` miscompiling every C
    program on every cross target, which it had been doing since the day the
    pass landed here. The first promotion attempt found it: 101 hard FAILs, one
    cause, a seven-line hello world (bug-a-dce-breaks-every-c-program-on-every-
    cross-target, fixed 2026-09-22 -- the C entry stub's branch was rooted on
    all five targets and RECORDED as a relocation site on one).

    So do not read "the opt tier covers this pass" off this line. It covers the
    pass ON THE HOST. The cross-target evidence is test_dce_c_cross_entry.c and
    the per-target rows in the tier, and a completeness claim about a corpus
    says nothing about the axes the corpus holds fixed.

    --no-dce opts back out; --dce turns it on at any -O level.
    compiler/dce.inc, feature-emission-size-dce }
  if (OptLevel >= 2) and not DceOff and (TargetArch <> TARGET_WASM32) then
    DceEnabled := True;
  { WASM32 IS CARVED OUT OF THE -O DEFAULT, and this is a statement about the
    TARGET's consumption model rather than about our tests. MEASURED
    2026-09-22 (frankh-c0) by promoting the rule to `>= 2` and running
    test/wasm/check_all.sh: 38 PASS, 7 FAIL. SIX of the seven are the same
    shape -- `TypeError: inst.exports.<Name> is not a function` in
    check_phase2/3/4, check_data, check_calls, check_host.

    WHY THAT IS THE PRODUCT AND NOT THE HARNESS. ir_codegen_wasm32.inc exports
    EVERY routine (141 of 141 on a Pascal hello world) and the pass
    DELIBERATELY does not treat that blanket export as a root -- see dce.inc's
    own note, which is right that rooting it would make the pass a no-op here.
    The consequence is that a wasm function nothing INTERNAL reaches is
    dropped. That is exactly a wasm library: the host calls `inst.exports.f`
    from JS and no pxx code calls it at all. The failing checks are not
    mis-written; they are doing what every wasm consumer does.

    So `--no-dce` on those rows would have hidden a real usability
    regression, which is why the repair is here and not there. On ELF the same
    pass is export-preserving and measurably so -- an `--emit-obj` C TU keeps
    all 323 exports (312 WEAK FUNC, identical name sets, UND 0) while 269 local
    bodies go -- so this carve-out does not generalise to other targets and
    must not be copied to one.

    NOT SUPPRESSING A REAL BUG, checked rather than assumed: the SEVENTH
    failure, check_nilpy_generator_slot.sh, traps `memory access out of
    bounds` and is flag-INDEPENDENT -- it fails identically under `--no-dce`,
    under `--dce`, and at HEAD with this line unflipped. It is already filed as
    bug-a-a-nilpy-generator-slice-faults-out-of-bounds-under-wasm32 (p45), and
    carving out the default neither causes nor conceals it.

    `--dce` still turns the pass on for wasm32 explicitly, and
    test/wasm/check_dce.sh passes both flags by hand, so the target keeps its
    coverage. WHAT WOULD RETIRE THIS: a way to mark a wasm export as a root --
    then the default can come back and a library keeps its surface. }
  { AND ON A BARE ESP IMAGE, AT ANY -O LEVEL. This is not the -O3 convention
    being short-circuited; it is a different argument that happens to reach the
    same flag.

    A bare image has no external linker and no loader: whatever the pass does
    not drop is flashed. Measured 2026-09-19 at this commit, the same three
    fixtures test-esp-bare already boots, on both chips:

      test_esp_bare         esp32c3  59528 -> 5320    esp32s3  47872 -> 4836
      test_esp_bare_float   esp32c3 126384 -> 47400   esp32s3 103020 -> 39856
      test_esp_bare_atomic  esp32c3  62816 -> 8608    esp32s3  50416 -> 7380

    and an EMPTY program 46380 -> 732 (esp32s3), 13 live bodies of 104 in a
    program that uses a record, a Double, a dynamic array and a string. So an
    ESP image was ~87% code nothing in it could reach, on a part where flash is
    the binding constraint and which the owner ranks as the primary target.
    bug-a-the-esp32-bare-image-doubled-in-code-and-grew-half-again-in-bss

    WHAT MAKES IT SAFE HERE RATHER THAN EVERYWHERE: all six of those images were
    BOOTED under Espressif QEMU (tools/esp_run_bare.sh, both chips) with and
    without the pass, and the UART bytes are identical in all six. That is the
    real instrument for this target -- a hosted --platform=posix run does not
    exercise the bare startup or the PAL. The x86-64 whole-corpus differential
    that -O3 buys says nothing about xtensa, where --dce is one day old.

    `--no-dce` still opts out, and it is checked here rather than assumed from
    option order: this runs after the whole option loop. }
  if EspBareBoot and not DceOff then DceEnabled := True;

  { --emit-obj DEFAULTS THE PASS ON as of 2026-09-22, at the third attempt, and
    the two reverts below are why this line carries the whole history instead of
    a one-line note. Both walls that caused them are now in done/:

      2026-09-19  reverted: fnp_386, a two-object i386 link that linked cleanly
                  and crashed before main. FIXED 30898eef7 (ProcAddrFix/DynCall
                  lost their parallel PCRel/PicDelta arrays in DceRun's
                  compaction), guarded by a new fnp_386_dce row.
      2026-09-21  reverted: `--dce --emit-obj --platform=esp` on an IRAM-
                  attributed routine emitted an object that made GNU ld ITSELF
                  segfault, both ESP targets. FIXED; the exact repro now links
                  rc=0 on riscv32 and xtensa with the pass on, measured
                  2026-09-22 (ec8ce7192).

    The evidence FOR the default was never the problem and is unchanged: the
    pass roots an object at its exports via the writer's own predicate, ELF
    locals cannot resolve across objects, and measured on x86-64/riscv32/xtensa
    ZERO global defined symbols are lost while relocations roughly halve. What
    was missing was that the measurement was taken on objects with NO IRAM
    section, so it never covered the failing case. It does now.

    `--no-dce` still opts out, checked here rather than assumed from option
    order, exactly as the bare-profile line above does.

    WHAT WOULD RETIRE THIS LINE: `make test-emit-obj` going red at a row the
    pass causes. Two reverts is enough history to say plainly that a third is
    not a defeat -- revert it, name the wall here, and file it. Do not weaken
    the pass to keep the default. }
  if EmitObjMode and not DceOff then DceEnabled := True;

  { A gc-ready C object (x86-64 --emit-obj --function-sections) bakes its
    file-scope initialisers into .data (CStaticDataMode) by default. Run as
    stores in the init thunk instead, they made every crtl global and every
    literal they name reachable from an .init_array root, so the per-global
    data sections (ObjPlanDataCuts) could drop nothing: toybox 0.8.15 with
    default objects went 9.47 MB -> 1.69 MB with both (5.12 MB with the cuts
    alone). --no-c-static-data restores the stores.

    EVERY x86-64 C object now, not only a --function-sections one: run as
    stores, an initialiser is not there until .init_array has run, so a
    NetBSD link-set entry (`p1 = &lsv` in link_set_foo) read NULL to anything
    walking the set before constructors -- gcc's object has the bytes and the
    relocation at load. feature-c-plain-emit-obj-bakes-c-initialisers }
  if EmitObjMode and (TargetArch = TARGET_X86_64) and
     (not EmitSharedMode) and (not NoCStaticData) then
    CStaticDataMode := True;

  { HISTORICAL -- the note below described this line while it was OFF, and is
    kept because it records the two reverts and the reasoning that produced
    them. It is NOT a live refusal; see the block above.
    It was tried and reverted 2026-09-19 because `make test-emit-obj` died at
    fnp_386, a two-object i386 link that linked cleanly and crashed before
    main. That blocker is GONE (fixed 2026-09-21: the ProcAddrFix/DynCall
    parallel arrays in DceRun's compaction), and the default was tried again
    the same day.

    IT IS STILL OFF BECAUSE THE NEXT WALL IS WORSE AND IS NOT OURS TO SHIP
    AROUND: `--dce --emit-obj --platform=esp` on a fixture with an IRAM-
    attributed routine emits an object that makes GNU ld ITSELF SEGFAULT
    (`collect2: fatal error: ld terminated with signal 11`). Measured on BOTH
    ESP targets, riscv32 and xtensa; the `ro` and `--no-ro-data` variants of
    the same fixture link cleanly on both, so it is the IRAM path specifically.
    Pre-existing -- pin v415's binary reproduces it identically -- so it is a
    property of the pass under IRAM, not of defaulting it on.
    See bug-a-dce-under-emit-obj-emits-an-esp-iram-object-that-segfaults-the-linker.

    Do not re-enable this line on the strength of the i386 fix alone: the
    symbol-surface measurement everyone quotes (zero GLOBAL defined symbols
    lost, relocations roughly halved, x86-64/riscv32/xtensa) was taken on
    objects with no IRAM section and says nothing about this. `--dce` remains
    available explicitly, which is how the ESP bare profile already uses it.

    THE IRAM WALL ABOVE IS RETIRED -- MEASURED 2026-09-22 (frankh-c0), and the
    ticket it names is in done/. The exact repro links CLEANLY on both ESP
    targets now, with the pass on:

      esp_obj_rodata_iram.pas --emit-obj --platform=esp, then the tier's own
      emit_obj_stub_shim.sh + esp gcc link:
        riscv32  --no-dce rc=0   --dce rc=0
        xtensa   --no-dce rc=0   --dce rc=0

    So the sentence above -- "IT IS STILL OFF BECAUSE THE NEXT WALL IS WORSE"
    -- no longer states a live condition. It is left in place because it
    records WHY the line was reverted twice, and because the two reverts are
    the reason to be careful here; it is no longer a reason to refuse.

    A STALE HAZARD BLOCK IS THE EXPENSIVE KIND: obeying one produces no signal,
    so it cannot be refuted by the next measurement the way a stale fact is. It
    was found only because a promotion attempt had to read past it. What would
    retire THIS note in turn: the four rows above going nonzero again.

    Note this line is about an --emit-obj-SPECIFIC default. The `-O` rule
    further up is unconditional on output mode, so an object built at an -O
    level that enables the pass already gets it, and that is the path the rows
    above actually measured. }

  { PXXDBG=a.obj:<path> -- read an ELF64 relocatable object and report what is
    in it, then stop. HERE, before the usage check, because it takes its
    subject from the CHANNEL and not from argv: it is an introspection topic
    like a.ir and n.locals, not a compile mode, and giving it a command-line
    flag would be new user-facing surface for a stage that cannot yet link
    anything. When Route 2 of feature-a-pxx-cannot-link-its-own-objects grows a
    real --link, this stays as the way to ask what the reader SAW, which is a
    different question from what the linker DID. }
  if PxxDbgArg('a.obj') <> '' then
  begin
    ElfRdDump(PxxDbgArg('a.obj'));
    Halt(0);
  end;

  { PXXDBG=a.objmerge:<listfile> -- the symbol-table merge over a SET of
    objects: what does this set still need, and what does it define twice. }
  if PxxDbgArg('a.objmerge') <> '' then
  begin
    ElfLnkMergeDump(PxxDbgArg('a.objmerge'));
    Halt(0);
  end;

  { PXXDBG=a.objlayout:<listfile> -- stage 3, the section layout over that
    set: every output section's address and size, and the final address of
    every defined global. Checked against ld told to use the same addresses. }
  if PxxDbgArg('a.objlayout') <> '' then
  begin
    ElfLnkLayoutDump(PxxDbgArg('a.objlayout'));
    Halt(0);
  end;

  { PXXDBG=a.objlink:<listfile> -- stage 4: lay out, relocate, and write
    <listfile>.exe entered at main. The relocated bytes are compared against
    ld's; the entry contract is stage 5. }
  if PxxDbgArg('a.objlink') <> '' then
  begin
    ElfLnkLinkDump(PxxDbgArg('a.objlink'));
    Halt(0);
  end;

  { PXXDBG=a.objgclink:<listfile> -- a.objlink with section GC, plus the
    surviving layout, so the byte comparison against ld --gc-sections can
    force the same addresses. }
  if PxxDbgArg('a.objgclink') <> '' then
  begin
    ElfLnkGcLinkDump(PxxDbgArg('a.objgclink'));
    Halt(0);
  end;

  { PXXDBG=a.objgc:<listfile> -- the section GC's verdict, one dropped section
    per line in ld --print-gc-sections' wording, which is its oracle. }
  if PxxDbgArg('a.objgc') <> '' then
  begin
    ElfLnkGcDump(PxxDbgArg('a.objgc'));
    Halt(0);
  end;

  if ((ImageBase <> LOAD_ADDR) or LdsoRunnable) and (TargetArch <> TARGET_X86_64)
     and not ((TargetArch = TARGET_AARCH64) and LinkMode and FreestandingMode and not LdsoRunnable) then
    ErrorNoPos('--image-base / --ldso-runnable / --gibix: x86-64 static images only');

  { --link <obj>... <out>: stage 5, the user-facing mode. Here, after the
    option loop, because the loop stops at the first non-option and every
    argument from there on is an object except the last. }
  if (ImageBase < 0) and not (LinkMode and FreestandingMode) then
    ErrorNoPos('--image-base: a kernel-half base is for --link --freestanding only');
  if (LoadOffset <> 0) and not (LinkMode and FreestandingMode) then
    ErrorNoPos('--load-offset: for --link --freestanding only');
  { unsigned: the image base must not lie below the offset, or every p_paddr
    wraps (both may be kernel-half, which is negative as an Int64) }
  if (LoadOffset <> 0) and (ImageBase - LoadOffset < 0) then
    ErrorNoPos('--load-offset: larger than --image-base, so p_paddr would wrap');
  if LinkMode then
  begin
    if (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_AARCH64) then
      ErrorNoPos('--link: x86-64 and aarch64 only -- it links the objects '
                 + 'writeELFRelX64General writes, and the ' + TargetArchName(TargetArch)
                 + ' object writer is a different format');
    if LinkOutPath <> '' then
    begin
      if ParamCount < i then
        ErrorNoPos('--link: usage: pascal26 --link [-o <out>] <obj>... [<out>]');
      if ElfLnkLinkArgs(i, ParamCount, LinkOutPath, LinkGcSections) then
      begin
        { the linker writes through OutWrite too: an output it could not
          create was reported as success, rc 0 and no file (a -o naming a
          directory, Nodisx's mksh recipe) }
        RequireOutputArtefact(LinkOutPath);
        Halt(0);
      end;
    end
    else
    begin
      if ParamCount - i < 1 then
        ErrorNoPos('--link: usage: pascal26 --link [-o <out>] <obj>... [<out>]');
      if ElfLnkLinkArgs(i, ParamCount - 1, ParamStr(ParamCount), LinkGcSections) then
      begin
        RequireOutputArtefact(ParamStr(ParamCount));
        Halt(0);
      end;
    end;
    Halt(1);
  end;

  if ParamCount < i then
    begin
      writeln(StdErr, 'usage: pxx [options] <source> [output]');
      writeln(StdErr, '  pxx --help          the options worth remembering');
      writeln(StdErr, '  pxx --version       generation and frontends');
      writeln(StdErr, '  pxx --where         every path this binary resolves');
      writeln(StdErr, '  pxx --list-targets  the --target= values');
      writeln(StdErr, '  pxx --doctor        what this box can do (cross-run, ESP, gdb)');
      Halt(1);
    end;

  inFile  := ParamStr(i);
{$ifdef FPC}
  outFile := ChangeFileExt(inFile,'');
{$else}
  { Default output = input path with the extension stripped (foo.lpr -> foo).
    Never the input itself — that overwrote the source with the binary. }
  outFile := GetFilePath(inFile) + GetFileBaseName(inFile);
{$endif}
  if (TargetKernel = KERNEL_WINDOWS) and EmitSharedMode then outFile := outFile + '.dll'
  else if TargetKernel = KERNEL_WINDOWS then outFile := outFile + '.exe';
  { gcc's order, `-c src.c -o out.o`: the ONE thing allowed after the source
    is `-o <file>`; with -o anywhere, no positional output may follow.
    feature-c-accept-rainydays-gcc-kernel-cflags }
  if (ParamCount = i + 2) and (ParamStr(i + 1) = '-o') then
  begin
    if CGccOutFile <> '' then
      begin writeln(StdErr, '-o given twice'); Halt(1); end;
    CGccOutFile := ParamStr(i + 2);
  end
  else if (ParamCount > i) and (ParamStr(i + 1) = '-o') then
  begin
    writeln(StdErr, '-o after the source takes exactly one file name and ends the command line');
    Halt(1);
  end
  else if (CGccOutFile <> '') and (ParamCount > i) then
  begin
    writeln(StdErr, 'with -o, the source is the last argument (or is followed only by -o <file>)');
    for n := i + 1 to ParamCount do
      writeln(StdErr, '  IGNORED: ', ParamStr(n));
    Halt(1);
  end;
  if CGccOutFile <> '' then
  begin
    outFile := CGccOutFile;
    if (Length(outFile) > 0) and (outFile[1] = '-') then
    begin
      writeln(StdErr, 'output path may not start with "-": ', outFile);
      Halt(1);
    end;
  end
  else if ParamCount >= i + 1 then
  begin
    { An OUTPUT PATH that starts with `-` is a mistyped flag, not a filename.
      pxx takes the output positionally (`pxx <source> [output]`), so
      `pxx src.pas -o out` parsed `-o` as the output NAME and wrote a binary
      called `-o` in the current directory: exit 0, an `ok:` line, and the
      caller's harness then ran whatever `out` happened to be from a previous
      run. Two agents lost a measurement to it on 2026-08-31/09-01 -- one
      reported a real fix as "no change", the other reported 15 rows of
      EXIT-127 -- and the reason neither saw it coming is that `/-o` had been
      added to .gitignore, so `git status` stayed clean while the stray binary
      sat in the repo root. Both halves are gone now: the ignore line, and the
      silence here.

      A file whose name begins with `-` is also awkward to delete (`rm -o`
      parses as flags; it needs `rm ./-o`), which is exactly why ignoring it
      was the path of least resistance the first time.

      Refusing outright rather than warning: no working invocation writes an
      output whose name starts with a dash, and `./-o` remains available for
      anyone who genuinely wants one. }
    outFile := ParamStr(i + 1);
    { A LOCAL, not `ParamStr(i + 1)[1]` inline: indexing a call result inside a
      parenthesised sub-expression is rejected by this compiler --
      `(ParamStr(i)[1] = '-')` is "expected ')' before '['" while the same
      expression unparenthesised, and `WriteLn(F(1)[2])`, both compile.

      THE WORKAROUND IS STILL NEEDED -- re-measured 2026-09-01, `ParamStr`
      still rejects. Only the CITATION was wrong: the slug named here,
      `bug-a-indexing-a-call-result-inside-parentheses-is-rejected`, exists in
      no folder and never did, so this comment has been asserting that the
      limitation is tracked while nothing tracked it. The real ticket is
      bug-p-a-builtin-call-result-cannot-be-indexed-inside-parentheses, filed
      by frankA from this very workaround.

      The discriminator, measured rather than inferred: the SAME call flips
      from rejected to accepted purely by adding `uses sysutils` --
      `IntToStr`, `UpperCase`, `Trim` and `Concat` all parse once a real
      Pascal routine shadows the builtin. `ParamStr` has no sysutils twin, so
      it rejects either way, which is why this site is the one that had to
      change. bug-p-a-builtin-call-result-cannot-be-indexed-inside-parentheses }
    if (Length(outFile) > 0) and (outFile[1] = '-') then
    begin
      writeln(StdErr, 'output path may not start with "-": ', outFile);
      writeln(StdErr, '  pxx takes the output POSITIONALLY: pxx <source> [output]');
      writeln(StdErr, '  or gcc''s way:  pxx ', inFile, ' -o <output>');
      Halt(1);
    end;
    { ANYTHING AFTER THE OUTPUT WAS SILENTLY DISCARDED, INCLUDING FLAGS.
      The guard above catches a misplaced flag in the OUTPUT position and
      nothing caught one in the position AFTER it, which is the spelling a
      human actually reaches for: `pxx src.pas out.bin --target=aarch64`
      built x86-64, exit 0, with an `ok:` line, because only ParamStr(i) and
      ParamStr(i+1) are ever read.

      Measured 2026-09-22 (frankb-8e): a six-target blast-radius control
      written that way produced SIX BYTE-IDENTICAL NATIVE BINARIES and
      printed five of the six rows its author wanted to see. The cost is not
      a failed build -- it is a confident wrong ARTEFACT that every later
      instrument is correct about.

      Same reasoning as the dash guard: no working invocation passes a third
      positional, so refusing costs a retry and accepting costs a
      measurement. Named individually because "too many arguments" does not
      tell you WHICH word was thrown away. }
    if ParamCount > i + 1 then
    begin
      writeln(StdErr, 'too many arguments: pxx takes ONE source and ONE output');
      writeln(StdErr, '  source: ', inFile);
      writeln(StdErr, '  output: ', outFile);
      for n := i + 2 to ParamCount do
        writeln(StdErr, '  IGNORED: ', ParamStr(n));
      writeln(StdErr, '  flags go BEFORE the source: pxx [options] <source> [output]');
      Halt(1);
    end;
  end;
  { A DEFAULTED output equal to the source (`pxx g`, no extension to strip)
    gets `.out`: the user never named it. A NAMED output that is the source,
    under ANY spelling -- `g.pas`, `./g.pas`, `/abs/g.pas`, `a/../g.pas`, a
    symlink -- is refused by identity below, and so is one that is any other
    input the compile reads (LoadInput, output_guard.inc). The old guard here
    compared spellings only and renamed; every other spelling overwrote the
    source. bug-a-the-output-can-overwrite-the-source-under-another-spelling }
  if (ParamCount < i + 1) and (outFile = inFile) then outFile := inFile + '.out';
  PxxNoteOutput(outFile);
  if outFile = inFile then PxxRefuseOutputIs(inFile);   { without /proc too }
  PxxRefuseInputAsOutput(inFile);
  { A .o output name implies object emission (same as --emit-obj). }
  n := Length(outFile);
  if (n >= 2) and (outFile[n] = 'o') and (outFile[n-1] = '.') then
    EmitObjMode := True;
  { A .so output name implies shared-library emission (same as --shared). }
  if (n >= 3) and (outFile[n] = 'o') and (outFile[n-1] = 's') and (outFile[n-2] = '.') then
    EmitSharedMode := True;
  { ...and so does a .dll one, which is what --os=nt --shared writes. }
  if (TargetKernel = KERNEL_WINDOWS) and (n >= 4) and (outFile[n-3] = '.') and
     (LowerCase(Copy(outFile, n - 2, 3)) = 'dll') then
    EmitSharedMode := True;
  { --os=freebsd is measured for one shape only: an x86-64 executable through
    the raw-syscall translator. Refuse the rest in words rather than build
    something nobody has run (aarch64 used to die on "PXXFbsdSyscall not
    found"; --shared wrote a .so never loaded on FreeBSD; --rtl-libc would hand
    FreeBSD's libc Linux syscall numbers). docs/targets/freebsd.md }
  if KernelTranslated then
  begin
    if TargetKernel = KERNEL_MINIX then
    begin
      if TargetArch <> TARGET_I386 then
        ErrorNoPos('--os=minix is i386 only (--target=i386)');
      if ThreadSafeMode then
        ErrorNoPos('--os=minix: --threadsafe is not supported (Minix has no kernel threads)');
    end
    else if TargetKernel = KERNEL_WINDOWS then
    begin
      if TargetArch <> TARGET_X86_64 then
        ErrorNoPos('--os=windows is x86-64 only for now');
      if DebugInfo then
        ErrorNoPos('--os=windows: -g is not supported (no PDB or COFF debug info yet)');
    end
    else if (TargetArch <> TARGET_X86_64) and
       not ((TargetArch = TARGET_AARCH64) and
            ((TargetKernel = KERNEL_FREEBSD) or (TargetKernel = KERNEL_NETBSD)
             or (TargetKernel = KERNEL_OPENBSD))) then
      ErrorNoPos('--os=' + KernelOsName + ' is x86-64 only' +
        ' (FreeBSD, NetBSD and OpenBSD also take --target=aarch64); other CPUs are not supported yet');
    { Objects and libraries for the BSDs: the translator is ordinary code
      inside them, so the host's cc links them as it would a Linux one. }
    if (EmitSharedMode or EmitObjMode) and (TargetKernel = KERNEL_MINIX) then
      ErrorNoPos('--os=' + KernelOsName + ': ' + ObjOrSoWord + ' is not supported; build an executable');
    { --os=nt: --shared writes a DLL (pewriter.inc). An object would need a
      COFF writer and a Windows linker to check it against. }
    if EmitObjMode and (not EmitSharedMode) and (TargetKernel = KERNEL_WINDOWS) then
      ErrorNoPos('--os=' + KernelOsName + ': ' + ObjOrSoWord + ' is not supported; build an executable, or a DLL with --shared');
    { A DLL prefers a base of its own, away from the executable's: the loader
      would move it anyway (it carries .reloc), but needn't. }
    if EmitSharedMode and (TargetKernel = KERNEL_WINDOWS) and (ImageBase = LOAD_ADDR) then
      ImageBase := $10000000;
    { aarch64: an object runs its initialisation through .init_array as the
      x86-64 one does (EmitInitFiniThunks' aarch64 arm). A library is x86-64
      only on every kernel (RefuseSharedOffX86_64). Not Minix or NT, refused
      above. }
    if EmitSharedMode and (TargetArch <> TARGET_X86_64) then
      ErrorNoPos('--os=' + KernelOsName + ': ' + ObjOrSoWord + ' is x86-64 only');
    if EmitObjMode and (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_AARCH64) then
      ErrorNoPos('--os=' + KernelOsName + ': ' + ObjOrSoWord + ' is x86-64 and aarch64 only');
    { The aarch64 backend reaches .data/.bss through 4-byte literals
      (R_AARCH64_ABS32, elfwriter.inc): the program they are linked into must
      sit below 4 GiB, and it carries absolute relocations in its text.
      FreeBSD/arm64's cc links and runs it. NetBSD/arm64 puts text at
      0x200100000 and its linker refuses the ABS32s. OpenBSD/arm64 links PIE
      and refuses text relocations; with -nopie the program links and dies
      with SIGSEGV (not looked into). Measured 2026-11-15. }
    if EmitObjMode and (TargetArch = TARGET_AARCH64) and (TargetKernel = KERNEL_NETBSD) then
      ErrorNoPos('--os=' + KernelOsName + ' --target=aarch64: ' + ObjOrSoWord + ' is not supported:'
        + ' the object addresses its data with 32-bit absolute relocations, and NetBSD/arm64'
        + ' links programs above 4 GiB');
    if EmitObjMode and (TargetArch = TARGET_AARCH64) and (TargetKernel = KERNEL_OPENBSD) then
      ErrorNoPos('--os=' + KernelOsName + ' --target=aarch64: ' + ObjOrSoWord + ' is not supported:'
        + ' the object carries absolute relocations in its text, which OpenBSD''s PIE link refuses');
    if (EmitSharedMode or EmitObjMode) and (TargetKernel = KERNEL_OPENBSD) and not KernelLibc then
      ErrorNoPos('--os=openbsd --rtl-raw: ' + ObjOrSoWord + ' is not supported: OpenBSD takes a system call'
        + ' only from libc or the program''s own pinned table, and an object has neither;'
        + ' drop --rtl-raw (the default goes through libc)');
    if KernelLibc then
    begin
      { The translator calls OpenBSD's libc instead of the kernel. }
    end
    else if RtlOverLibc and (TargetKernel = KERNEL_WINDOWS) then
      ErrorNoPos('--os=windows: --rtl-libc is not supported; the program already reaches Windows through kernel32')
    else if RtlOverLibc then
      ErrorNoPos('--os=' + KernelOsName + ': --rtl-libc is not supported; the build calls the kernel directly' +
        ' (only --os=openbsd takes it)');
  end;
  n := Length(inFile);
  isC := (n >= 2) and (inFile[n] = 'c') and (inFile[n-1] = '.');
  { C++ (cxxfront.inc): the C path, with the source lowered to C after
    preprocessing. feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c }
  isCpp := ((n >= 4) and (Copy(inFile, n - 3, 4) = '.cpp')) or
           ((n >= 3) and (Copy(inFile, n - 2, 3) = '.cc')) or
           ((n >= 4) and (Copy(inFile, n - 3, 4) = '.cxx')) or
           { --cxx17 names the language: g++ compiles a .c file as C++
             (gcc builds libgcc's libgcov-util.c so) }
           (isC and (Cxx17 or Cxx17Ast));
  isC := isC or isCpp;
  CSourceIsCxx := isCpp;
  isBasic := (n >= 4) and (inFile[n] = 's') and (inFile[n-1] = 'a') and (inFile[n-2] = 'b') and (inFile[n-3] = '.');
  isNilPy := ((n >= 4) and (inFile[n] = 'y') and (inFile[n-1] = 'p') and (inFile[n-2] = 'n') and (inFile[n-3] = '.'))
             or ((n >= 3) and (inFile[n] = 'y') and (inFile[n-1] = 'p') and (inFile[n-2] = '.'));
  isAsm := (n >= 4) and (inFile[n] = 'm') and (inFile[n-1] = 's') and (inFile[n-2] = 'a') and (inFile[n-3] = '.');
  isGas := (n >= 2) and ((inFile[n] = 'S') or (inFile[n] = 's')) and (inFile[n-1] = '.');
  isRust := (n >= 3) and (inFile[n] = 's') and (inFile[n-1] = 'r') and (inFile[n-2] = '.');
  isAda := (n >= 4) and (inFile[n] = 'b') and (inFile[n-1] = 'd') and (inFile[n-2] = 'a') and (inFile[n-3] = '.');
  isZig := (n >= 4) and (inFile[n] = 'g') and (inFile[n-1] = 'i') and (inFile[n-2] = 'z') and (inFile[n-3] = '.');
  isLol := (n >= 4) and (inFile[n] = 'l') and (inFile[n-1] = 'o') and (inFile[n-2] = 'l') and (inFile[n-3] = '.');
  isWs := (n >= 3) and (inFile[n] = 's') and (inFile[n-1] = 'w') and (inFile[n-2] = '.');
  isF90 := (n >= 5) and (inFile[n] = '0') and (inFile[n-1] = '9') and (inFile[n-2] = 'f') and (inFile[n-3] = '.');
  isAlgol := (n >= 5) and (inFile[n] = 'g') and (inFile[n-1] = 'l') and (inFile[n-2] = 'a') and (inFile[n-3] = '.');
  isErl := (n >= 5) and (inFile[n] = 'l') and (inFile[n-1] = 'r') and (inFile[n-2] = 'e') and (inFile[n-3] = '.');
  { The ONE spelling of "this source is Pascal". See defs.inc for what the
    hand-copied negation chains cost. }
  IsPascalFrontend := not (isC or isBasic or isNilPy or isAsm or isGas or isRust or isAda
                           or isZig or isLol or isWs or isF90 or isAlgol or isErl);
  IsCFrontend := isC;
  IsNilPyFrontend := isNilPy;

  { NilPy string model: a NilPy `""` must be a real zero-length block, not nil,
    so `is None` can tell None from the empty string
    (bug-nilpy-empty-str-and-none-are-the-same-value; representation decided in
    decide-nilpy-none-str-representation). builtinheap's two collapse sites
    read this define.

    Whole-compilation, not per-callsite, because the producers are not only
    NilPy user code: pylib's ~260 `: AnsiString` functions return their empties
    as an ordinary Pascal `Result := ''`, which is the SAME empty-literal path,
    so scoping this to "source the NilPy user wrote" would leave every
    `.replace()` / `.join()` / slice result still answering `is None` True.
    A Pascal compilation never defines it, so Pascal's AnsiString keeps
    collapsing exactly as FPC does and the self-host binary is untouched BY
    CONSTRUCTION rather than by audit.

    Emitted HERE and not in PasApplyTargetDefines, which is where the other
    frontend-independent defines live: that runs at line ~1558, fifty lines
    BEFORE isNilPy is computed from the input file's extension, so a define
    placed there is always false and silently does nothing. }
  if isNilPy then
    PasDefine('PXX_NILPY_STR');
  { PXX_NILPY: "the program being compiled is Nil Python". A dual-surface unit
    (lib/rtl/platform/esp/espi2c.pas) guards its Python half with it, because
    that half needs pylib and a Pascal program that only wants the Pascal half
    should not link the Python runtime: on xtensa that is ~3 MB and a forward
    call past CALL8's reach. Its own name so that the string-model define
    above keeps meaning only that. }
  if isNilPy then
    PasDefine('PXX_NILPY');
  { PXX_PYKW: a Pascal routine's last parameter `pykw: TPyDict` takes the
    keywords no other parameter does. A library unit the pin compiles too asks. }
  PasDefine('PXX_PYKW');

  { EVERY define that is GLOBAL to this compilation has now been seeded: -d,
    PasApplyTargetDefines, and the frontend ones above. Freeze that as the
    baseline each used unit is compiled from -- FPC scopes {$define} to the unit
    that writes it and only `-d` crosses (see PasResetDefinesToBaseline).
    HERE and not in PasInitDefines, which runs BEFORE option parsing, and not
    later, because the next thing that happens is source being read. }
  PasSnapshotDefineBaseline;
  PasSnapshotDirectiveBaseline;

  { The MAIN input must EXIST. LoadFile answers "" for an unopenable path, which
    is indistinguishable from a genuinely empty file — and an empty NilPy source
    is a perfectly valid (empty) program, so `pxx typo.py out` reported `ok`,
    exited 0, and emitted a runnable binary that did nothing. A permission-denied
    source did the same, swallowing the EACCES entirely. Pascal only looked
    better by accident: the empty source fell through to the units path and
    failed with a bewildering complaint about `unit builtinheap`.
    Checked HERE, at the driver, rather than inside LoadFile: units and includes
    rely on empty-means-absent to drive their own search chains, and tightening
    the shared routine would break every one of them
    (bug-a-missing-source-file-compiles-to-an-empty-program). }
  probeFd := sysopen(inFile, 0);
  if probeFd < 0 then
  begin
    writeln('pascal26: error: cannot read input file: ', inFile);
    Halt(1);
  end;
  sysclose(probeFd);

  LoadInput(inFile, Source);
  DbgSrcName := inFile;   { -g: file name recorded in .debug_line + CU DIE }
  if DebugTrace then writeln('Loaded file length: ', Length(Source));
  SourceFileDir := GetFilePath(inFile);
  PyMainFile := inFile;
  { A GNU as source is assembled straight to an object and nothing else runs:
    there is no program to compile, only sections and symbols to write. }
  if isGas then
  begin
    if (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_I386) and
       (TargetArch <> TARGET_AARCH64) then
      ErrorNoPos('.S/.s sources are x86-64, i386 and aarch64 only');
    { aarch64: instructions through the inline-asm encoder (casm_a64.inc).
      feature-aarch64-kernel-mode-codegen }
    GasA64 := TargetArch = TARGET_AARCH64;
    { i386: an ELF32 object, starting in .code32 as gas --32 does.
      feature-gas-i386-objects }
    GasElf32 := TargetArch = TARGET_I386;
    GasAssemble(Source, inFile, outFile, SourceFileDir, inFile[Length(inFile)] = 'S');
    { the rump rename applies to NetBSD's .S files too (atomics, string
      routines); the C path calls it after its writers }
    if (RenameGlobalsPrefix <> '') or (RedefineSyms <> '') then
      ObjRenameGlobals(outFile);
    writeln('ok: ', outFile, '  [GNU as object]');
    Halt(0);
  end;
  CurUnitDir := SourceFileDir;
  CurSrcBaseName := GetFileBaseName(inFile);
  exePath := ParamStr(0);              { copy to a local; ParamStr result does not match the param overload directly }
  ExeDir := GetFilePath(exePath);
  { Default standard surface pulls textfile, which `uses platform` -> resolves
    platform_backend from the PAL dir. Anchor the POSIX backend dir to the
    compiler binary so a plain `pxx foo.pas` finds it with no -Fu. Appended
    last, so an explicit user -Fu (e.g. a per-platform override) still wins.
    BARE ESP targets have no RTL and are excluded; a non-bare ESP platform
    gets the esp PAL rather than this one. }
  AddMainPackageParentDir;
  AddDefaultPasUnitDirs;
  { lib/asmcore resolution (asmcore_base/asmcore_x64, both for the compiler's
    own .asm frontend / inline-asm branches and for any user program) is now a
    first-class peer of RTL/PCL in ParseUsesUnit's own search chain — no
    AddPasUnitDir needed here, see compiler/pasparser_proc.inc (asmdir). }
  CompiledUnitCount := 0;
  UnitLoadCount := 0;
  DefImplCount := 0;
  CycleWaitUnit := -1;
  UnitAliasCount := 0;
  InitProcCount := 0;
  FiniProcCount := 0;
  FiniRunnerProc := -1;
  FiniGuardSym := -1;
  InInterface := False;
  InUnitImpl := False;
  PreScanPass := False;
  DeclItemCount := 0;
  { Pascal-only, and BOTH calls are — the missing begin/end meant the macro
    pre-pass ran for every frontend regardless of the guard directly above it,
    which is exactly the shape the indentation claimed was already true. }
  if IsPascalFrontend then
  begin
    ExpandIncludes(Source, SourceFileDir, DbgSrcName);
  end;
  if DebugTrace then writeln('After include expansion: ', Length(Source));

  SrcPos   := 1; SrcLine  := 1;
  CurTok.Line := 1;
  ValidateBuiltinRecordLayout;
  CodeLen  := 0;
  X386InstrStart := -1;
  for tlsR := 0 to TLSREFUSE_MAX do CTlsWarnedReason[tlsR] := False;
  { The fixed low block of .data -- INTBUF, then the two single bytes below --
    is written at CONSTANT offsets, never through DataLen, so it is the one
    place that needs the buffer to exist before anything appends to it. With
    the old fixed array this was free; a grown array is nil until asked.
    feature-dynamic-compiler-tables }
  DataLen      := 0;
  DataEnsure(STR_INIT_OFFSET);
  DataLen      := STR_INIT_OFFSET;
  { an ESP object may drop this block (ObjRoDropDeadStrings): 32 bytes, so
    what follows keeps its residue mod 16. Zero elsewhere: nothing changes. }
  DataResvLen := 0;
  DataResvDrop := False;
  if EmitObjMode and (TargetPlatform = PLATFORM_ESP) and (not NoRoData) and
     ((TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32)) then
  begin
    DataResvLen := 32;
    DataEnsure(DataResvLen);
    while DataLen < DataResvLen do begin Data[DataLen] := 0; Inc(DataLen); end;
  end;
  SpacesOffset := -1;
  Data[MINUS_OFFSET]   := Ord('-');
  Data[NEWLINE_OFFSET] := 10;
  BSSSize  := 0;
  StrCount := 0; FixCount := 0;
  StrHashClear;   { the dedup index is indexed BY Strs slot, so it resets with StrCount }
  CStrClear;
  KeyCount := 0;
  GlobFixCount := 0; CallFixCount := 0; ProcAddrFixCount := 0;
  CallFixCapacity := 0; CodeRefCapacity := 0; GlobFixCapacity := 0;
  CodeRefCount := 0;
  EntryRootCount := 0;
  XtEntryPcAnchor := -1;
  BareVecTableAt  := -1;
  BareVecBaseDataOff := -1;
  BareIsrProcIdx  := -1;
  IramCallFixCount := 0;
  SymCount := 0; ProcCount := 0;
  { bootstrap the per-routine tables before anything can index them }
  ProcCapacity := 0; EnsureProcCapacity(128);
  ProcHashReset;   { heads/tails to -1 (BSS zero is a valid proc idx) }
  SymHashReset;
  CurrentUnitIdx := -1;
  CTypedefCount := 0;
  CEnumFixedCount := 0;
  CTypedefCharLen := 0;
  ExternalCount := 0; DynCallCount := 0; CurrentCLibrary := '';
  FrameSize := 0; CurProc := -1;
  TokCount := 0; TokPos := 0; TokCharLen := 0;
  AtStopDotTok := -1;   { no selector-walk stop; only the `@a.b.Foo` arm sets one }
  SelMemberTok := -1;   { no dotless member entry; only the with-helper arm sets one }
  InhSelfNode := -1; CompSeed[0] := -1; CompSeed[1] := -1; SigNoSelf := -1;
  MainProgramTokCount := TOK_UNBOUNDED;   { = not set yet; the frontends overwrite it }
  BLabelCount := 0;
  BFixupCount := 0;
  ASTArenaFloor := INLINE_AST_RESERVE;
  ASTNodeCount := INLINE_AST_RESERVE; CurASTNode := -1;   { per-proc AST above the low inline reserve (dynamic AST arrays) }
  IRCount := 0; IRLabelCount := 0;
  LoopNestDepth := 0; LoopBreakFixCount := 0; LoopContinueFixCount := 0;
  ExceptionCodegenDepth := 0; ExceptionHandlerParseDepth := 0; WithStackDepth := 0; AsmBytesCount := 0;
  AsmGlobFixCount := 0;
  InlineAsmLineCount := 0; InlineAsmHoleCount := 0;
  AsmEntryOff := 0;
  AsmObjCallCount := 0;
  AsmGlobalSymCount := 0;
  AsmSoCallCount := 0;
  InLValueWrite := False;
  UClsCount := 0; UFldCount := 0; UMthCount := 0; CurSelfClass := REC_NONE;
  RTTIResetClassOffsets;   { -1 until EmitRTTI writes them }
  UClsIndexInvalidate;   { the row's NAME changed / table reset: the name index must rebuild }
  MethodFixCount := 0; UPropCount := 0; IMTCount := 0; IMTMthCount := 0;
  DataPtrFixCount := 0;
  { the two Data[] relocation tables grow on demand; drop the reserve so a
    second compile in one process starts from the base again }
  MethodFixCapacity := 0; DataPtrFixCapacity := 0;
  RTTIRegistryOff := -1; RTTIRegistryCount := 0; RTTIRegRequested := False;
  AnonDynArrayCount := 0;
  ResPendCount := 0; ResourceTableOff := -1; ResourceCount := 0;
  EnumTypeCount := 0; EnumValCount := 0; LastTypeSemId := -1;
  TypeInfoReqCount := 0;
  AliasCount := 0;
  LTyCount := 0;
  AddConst('StdErr', tyInteger, 2);
  { Predefined System ordinal limits (FPC parity — System unit consts, always
    available, no `uses`). This AddConst block is pxx's System-const surface (cf.
    StdErr). 32-bit integer family; the 64-bit High/Low(Int64) go via the
    High/Low intrinsics. They sit in the OUTERMOST scope, as FPC's System unit
    does: a routine of the same name declared by the program shadows them
    (`function MaxInt(A, B: Integer)`, or `specialize Max<Integer> as MaxInt`
    in docs/language/generics.md) -- see SysConstSymTop. }
  AddConst('MaxInt', tyInteger, 2147483647);
  AddConst('MaxLongInt', tyInteger, 2147483647);
  AddConst('MaxSmallInt', tyInteger, 32767);
  { fpc's IInterface result codes, which a QueryInterface body returns without
    any `uses` }
  if IsPascalFrontend then
  begin
    AddConst('S_OK', tyInteger, 0);
    AddConst('S_FALSE', tyInteger, 1);
    AddConst('E_NOINTERFACE', tyInteger, -2147467262);
    AddConst('E_UNEXPECTED', tyInteger, -2147418113);
    AddConst('E_NOTIMPL', tyInteger, -2147467263);
  end;
  SysConstSymTop := SymCount;

  { The main thread's TLS block, at code offset 0 = the ELF entry point, so it is
    installed before any frontend's code runs. One call site rather than one per
    driver: each frontend emits its own entry sequence and only Pascal's puts
    anything in it, so the per-driver shape is the one that produced
    bug-a-threadsafe-segfaults-on-every-nilpy-program. Skipped for .asm, whose
    program IS the emitted bytes and whose entry point is overridable
    (AsmEntryOff). x86-64 only, inside the emitter. }
  { The threadvar area's size, fixed ONCE from argv, and it MUST be here: both
    EmitTlsMainInstall below and the __pxxTlsBlockSize fold capture the value,
    and a capture is safe exactly while the value cannot move afterwards. Not
    inside EmitTlsMainInstall, which returns early on every target but x86-64 --
    the cap in pasparser_decl.inc and the fold are target-independent and would
    read a zero. }
  ApplyTlsUserBytesOption;
  { FreeBSD/amd64 hands the argc/argv/envp block in rdi and starts rsp at
    ((block - 8) & ~15) + 8 -- 8 BELOW argc whenever the randomised block
    address is 16-aligned, so ParamCount read -1 on about half of all runs.
    Making rsp the block pointer gives every later entry stage the Linux
    layout ([rsp] = argc). First instruction of the image, before anything
    clobbers rdi (the TLS install below makes syscalls).
    feature-port-freebsd-native }
  { Not in an object or a library: there code offset 0 is the program body,
    called by the host's init array under the C ABI, so rdi/x0 is not the argc
    block and moving the stack there is a jump into the void (measured: an
    --os=freebsd --emit-obj object linked by cc died before main). }
  if (not isAsm) and (not (EmitObjMode or EmitSharedMode))
     and ((TargetKernel = KERNEL_FREEBSD) or (TargetKernel = KERNEL_DRAGONFLY))
     and (TargetArch = TARGET_X86_64) then
    EmitAsmX64(['mov rsp, rdi']);   { DragonFly's exec_setregs is FreeBSD's: rdi = the argc block }
  { --os=windows: the entry is called like a function (rsp = 8 mod 16, [rsp] a
    return address into kernel32) and there is no argc block at all. winabi
    builds the Linux one -- argc, argv[], NULL, envp[], NULL, AT_NULL -- from
    the command line and the environment block (the WIN_PXX_ARGBLOCK
    pseudo-call answers its address; the first qword is how many follow, an
    even number) and it is copied onto an aligned stack, so every later entry
    stage reads what it reads on Linux. feature-port-windows-pe }
  if (not isAsm) and (not (EmitObjMode or EmitSharedMode)) and (TargetKernel = KERNEL_WINDOWS) then
    EmitAsmX64([
      'mov eax, %', WIN_PXX_ARGBLOCK,
      'syscall',
      'mov rcx, [rax]',
      'lea rsi, [rax+8]',
      'and rsp, -16',
      'mov rdx, rcx',
      'shl rdx, 3',
      'sub rsp, rdx',
      'mov rdi, rsp',
      '.wargs:',
      'mov rdx, [rsi]',
      'mov [rdi], rdx',
      'add rsi, 8',
      'add rdi, 8',
      'dec rcx',
      'jnz .wargs']);
  { FreeBSD/arm64 does the same with x0 and sp = x0 & ~15, and sp must stay
    16-aligned, so the block comes down to sp instead: when x0 = sp + 8, the
    argc word, argv[] and envp[] with their NULLs and the auxv pairs up to
    AT_NULL move down 8 bytes (the strings stay; the pointers still reach
    them). Afterwards [sp] = argc, the Linux entry layout every later stage
    reads. feature-port-freebsd-native }
  if (not isAsm) and (not (EmitObjMode or EmitSharedMode))
     and (TargetKernel = KERNEL_FREEBSD) and (TargetArch = TARGET_AARCH64) then
  begin
    EmitI32($910003E9);       { mov  x9, sp }
    EmitI32($EB09001F);       { cmp  x0, x9 }
    EmitI32($54000160);       { b.eq .done   (+11) }
    EmitI32($D280000B);       { mov  x11, #0          NULLs seen }
    { .vec: argc, argv, envp }
    EmitI32($F840840A);       { ldr  x10, [x0], #8 }
    EmitI32($F800852A);       { str  x10, [x9], #8 }
    EmitI32($B5FFFFCA);       { cbnz x10, .vec  (-2) }
    EmitI32($9100056B);       { add  x11, x11, #1 }
    EmitI32($F100097F);       { cmp  x11, #2 }
    EmitI32($54FFFF63);       { b.lo .vec  (-5) }
    { .aux: (type, value) pairs, AT_NULL's included }
    EmitI32($A8C1300A);       { ldp  x10, x12, [x0], #16 }
    EmitI32($A881312A);       { stp  x10, x12, [x9], #16 }
    EmitI32($B5FFFFCA);       { cbnz x10, .aux  (-2) }
    { .done }
  end;
  if not isAsm then EmitTlsMainInstall;

  { Before ANY frontend runs -- see ResetDeclScopeSentinels. Only ParseProgram
    set these, so every non-Pascal driver started inside class 0's body. }
  ResetDeclScopeSentinels;

  if isNilPy then
  begin
{$ifdef PXX_NO_NILPY}
    writeln(StdErr, 'this compiler was built without the NilPy frontend (built with PXX_NO_NILPY); rebuild without that define to compile Nil-Python sources');
    Halt(1);
{$else}
    PyLoopElseFlag := -1;   { no enclosing loop yet; 0 is a real Syms index }
    for i := 0 to MAX_UCLASS - 1 do
    begin
      PyDcEqProc[i] := -1;
      PyDcReprProc[i] := -1;
    end;
    PyExpandFStrings;
    PyLexAll(False);
    { -g: main-file token boundary, exactly as the Pascal branch below sets it.
      Without it DbgMainTokEnd stayed TOK_UNBOUNDED, so every appended unit token
      counted as main-file and stamped ITS line number onto the nodes — a
      19-line .py reported `dbg1.py:5754` (a pylib line) for every frame, which
      made the line table useless and stepping meaningless. }
    DbgMainTokEnd := TokCount;
    MainProgramTokCount := TokCount;
    TokPos := 0;
    Next;
    ParsePyProgram;
{$endif}
  end
  else if isBasic then
  begin
{$ifdef PXX_NO_BASIC}
    writeln(StdErr, 'this compiler was built without the BASIC frontend (built with PXX_NO_BASIC); rebuild without that define to compile BASIC sources');
    Halt(1);
{$else}
    BLexAll(True);
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseBProgram;
{$endif}
  end
  else if isC then
  begin
{$ifdef PXX_NO_CFRONT}
    writeln(StdErr, 'this compiler was built without the C frontend (built with PXX_NO_CFRONT); rebuild without that define to compile C sources');
    Halt(1);
{$else}
    AddDefaultCIncludeDirs;   { pxx's crtl headers on the default <> path (unless -nostdinc) }
    { aarch64's default guard IS the global one (gcc and clang:
      -mstack-protector-guard=global unless sysreg is asked for) }
    if CSspStrong and (TargetArch = TARGET_AARCH64) then CSspGuardGlobal := True;
    if CSspStrong and not CSspGuardGlobal then
    begin
      { gcc's default guard is the TLS slot fs:0x28; only the global one is
        implemented, and protecting with a guard nobody set is no protection }
      writeln(StdErr, '-fstack-protector-strong needs -mstack-protector-guard=global (the TLS guard is not implemented)');
      Halt(1);
    end;
    if CSspStrong and (TargetArch <> TARGET_X86_64) and (TargetArch <> TARGET_AARCH64) then
    begin
      writeln(StdErr, '-fstack-protector-strong is implemented for x86-64 and aarch64 only');
      Halt(1);
    end;
    { -mno-red-zone / -mgeneral-regs-only are TRUE of x86-64 --freestanding
      code -- float is refused there, the va_list save skips the XMM half,
      alloca parks in frame slots, the fenv stubs are not emitted, and a
      disassembly of all 93 Rainyday kernel objects finds no access below rsp
      and no XMM register -- and are not of hosted code, whose runtime uses
      both. So they are accepted where they hold and refused where they do not.
      feature-c-accept-rainydays-gcc-kernel-cflags }
    { aarch64: -mgeneral-regs-only is gcc's own aarch64 option, and true of
      --freestanding code there too (float is refused, integer code uses no
      FP/SIMD register). feature-aarch64-kernel-mode-codegen }
    if (CGccNoRedZone or CGccCmodelSet or
        (CGccGeneralRegs and (TargetArch <> TARGET_AARCH64))) and
       (TargetArch <> TARGET_X86_64) then
    begin
      writeln(StdErr, '-mno-red-zone, -mgeneral-regs-only and -mcmodel= are x86-64 options (-mgeneral-regs-only: aarch64 too)');
      Halt(1);
    end;
    if CRetpoline and ((TargetArch <> TARGET_X86_64) or (not EmitObjMode) or CGccCmodelLarge) then
    begin
      writeln(StdErr, '-mindirect-branch=thunk-extern is for x86-64 objects (-c or --emit-obj), not with -mcmodel=large');
      Halt(1);
    end;
    if CGccHardFloat and CGccGeneralRegs then
    begin
      writeln(StdErr, '-mgeneral-regs-only and -msse/-msse2/-mhard-float contradict each other');
      Halt(1);
    end;
    if CGccHardFloat and (TargetArch <> TARGET_X86_64) then
    begin
      writeln(StdErr, '-msse, -msse2 and -mhard-float are x86-64 options here');
      Halt(1);
    end;
    if (CGccNoRedZone or CGccGeneralRegs) and not FreestandingMode then
    begin
      if CGccNoRedZone then
        writeln(StdErr, '-mno-red-zone needs -ffreestanding (or --freestanding): hosted pxx code and its runtime use the red zone')
      else
        writeln(StdErr, '-mgeneral-regs-only needs -ffreestanding (or --freestanding): hosted pxx code uses the SSE registers for float');
      Halt(1);
    end;
    CPreprocess(Source, SourceFileDir);
    if DumpPp then begin writeln(CPDumpPpMark); write(Source); Halt(0); end;
    { the C++ front end looks names up, so the overflow helper has to be there
      before it; a C source gets it below }
    if isCpp and (Cxx17Ast or Cxx17) then CAddOverflowHelpers(Source);
    if isCpp and Cxx17Ast then
    begin
      {$ifndef PXX_NO_CFRONT}CxxParse17(Source, inFile); CpDump;{$endif}
      Halt(0);
    end;
    if isCpp and Cxx17 then
    begin
      {$ifndef PXX_NO_CFRONT}CxtInstallParserHooks; CxeInstallHooks; CxtDecltypeOf := @CxsDecltypeIn; CxtResolveHook := @CxsResolveT; CxeNoexceptHook := @CxsNoexceptIn; CxeLayoutHook := @CxbLayout; CxeAnalyseHook := @CxsAnalyseConstexpr; { also while parsing: a constant folded there, sizeof (LargestSDNode) or alignof (APValue) over llvm AlignedCharArrayUnion, ran std::max's body unanalysed and `__l.begin ()` resolved to nothing } CxePrepHook := @CxsPrepClass; CxxParse17(Source, inFile); CxsAnalyze; CxgEhEnabled := not CxxNoExceptions;
       Source := CxgEmit; CxgEhAddRuntime(Source);{$endif}
    end
    else if isCpp then CxxLowerToC(Source, inFile);
    if FreestandingMode then CAddFreestandingBuiltins(Source)
    else CAddHostedBuiltins(Source);   { only helpers whose crtl declaration is absent }
    CAddLibBuiltinDecls(Source);       { __builtin_memcpy & co. with no header: the standard prototype }
    if CSspStrong then CAddSspDecls(Source);   { __stack_chk_guard / __stack_chk_fail }
    CAddAtomicBuiltins(Source);
    CAddOverflowHelpers(Source);   { the overflow builtins' helper where there is no __int128 }
    if DumpCpp then begin write(Source); Halt(0); end;
    CLexAll;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseCProgram;
{$endif}
  end
  else if isAsm then
    ParseAsmProgram
  else if isRust then
  begin
{$ifdef PXX_NO_RUST}
    writeln(StdErr, 'this compiler was built without the Rust frontend (built with PXX_NO_RUST); rebuild without that define to compile Rust sources');
    Halt(1);
{$else}
    RLexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseRustProgram;
{$endif}
  end
  else if isAda then
  begin
{$ifdef PXX_NO_ADA}
    writeln(StdErr, 'this compiler was built without the Ada frontend (built with PXX_NO_ADA); rebuild without that define to compile Ada sources');
    Halt(1);
{$else}
    ALexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseAProgram;
{$endif}
  end
  else if isZig then
  begin
{$ifdef PXX_NO_ZIG}
    writeln(StdErr, 'this compiler was built without the Zig frontend (built with PXX_NO_ZIG); rebuild without that define to compile Zig sources');
    Halt(1);
{$else}
    ZLexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseZigProgram;
{$endif}
  end
  else if isLol then
  begin
{$ifdef PXX_NO_LOLCODE}
    writeln(StdErr, 'this compiler was built without the LOLCODE frontend (built with PXX_NO_LOLCODE); rebuild without that define to compile LOLCODE sources');
    Halt(1);
{$else}
    LLexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseLProgram;
{$endif}
  end
  else if isWs then
  begin
{$ifdef PXX_NO_WHITESPACE}
    writeln(StdErr, 'this compiler was built without the Whitespace frontend (built with PXX_NO_WHITESPACE); rebuild without that define to compile Whitespace sources');
    Halt(1);
{$else}
    { Whitespace has NO token stream — the frontend reads Source directly
      (see wparser.inc's header for why that is the probe's point). }
    ParseWsProgram;
{$endif}
  end
  else if isF90 then
  begin
{$ifdef PXX_NO_FORTRAN}
    writeln(StdErr, 'this compiler was built without the Fortran frontend (built with PXX_NO_FORTRAN); rebuild without that define to compile Fortran sources');
    Halt(1);
{$else}
    FLexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseFProgram;
{$endif}
  end
  else if isAlgol then
  begin
{$ifdef PXX_NO_ALGOL}
    writeln(StdErr, 'this compiler was built without the ALGOL frontend (built with PXX_NO_ALGOL); rebuild without that define to compile ALGOL sources');
    Halt(1);
{$else}
    GLexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseGProgram;
{$endif}
  end
  else if isErl then
  begin
{$ifdef PXX_NO_ERLANG}
    writeln(StdErr, 'this compiler was built without the Erlang frontend (built with PXX_NO_ERLANG); rebuild without that define to compile Erlang sources');
    Halt(1);
{$else}
    ELexAll;
    MainProgramTokCount := TokCount;
    DbgMainTokEnd := TokCount;   { -g: see the NilPy branch above }
    TokPos := 0;
    Next;
    ParseEProgram;
{$endif}
  end
  else
  begin
    LexAll;
    DesugarAnonymousRoutines(0);
    DbgMainTokEnd := TokCount;   { -g: main-file token boundary (units appended after) }
    { -g: CLOSE the include-marker ranges. The last `{$I}` in the main file
      leaves its .inc as the open range, and DbgFileOfTok answers with the last
      range at or before a token — so without this, every token of every unit
      appended afterwards (the whole RTL) would report as that .inc, with its
      own line numbers, and land in the line table. Marking file 1 here restores
      the deliberate line-0 treatment for unmarked appended sources. }
    DbgMarkTokFile(TokCount, 1);
    TokPos := 0;
    Next;
    { Register the two libc imports BEFORE the frontend runs, not lazily at the
      first syscall. Registering them last put their Procs[] rows after every
      unit's externals and the emitted DT_NEEDED came out as a UNIT name
      ("builtinheap") rather than libc.so.6 -- the program then failed at LOAD,
      not at run. Creating them up front keeps the import table's order the same
      as it is for any ordinary `external` declaration.
      feature-port-rtl-over-libc }
    if RtlOverLibc and (TargetArch = TARGET_X86_64) then EnsureLibcSyscallProcs;
    ParseProgram;
  end;

  { ===== A PARKED IMPLEMENTATION SECTION THAT WAS NEVER REPLAYED =====
    Deferring a unit's implementation is the fix for a cycle closed through an
    `implementation uses` (defs.inc, UnitLoadIdx). Its failure mode if a drain
    is ever missed is the worst shape this repo has a rule about: the section
    is simply ABSENT -- no error, no missing symbol at parse time, and a
    program that links and runs with a unit's bodies quietly not in it. So the
    guard is here rather than in a comment, and it names the unit.

    IT CAN FAIL, and that was checked rather than assumed: forcing DefImplPark
    to record a waitOn no unit can supply makes this fire and names the unit,
    which is the positive control for it.
    bug-p-a-unit-cycle-closed-through-an-implementation-uses-cannot-see-the-other-interface }
  for i := 0 to DefImplCount - 1 do
    if not DefImplDone[i] then
      Error('internal: unit ' + DefImplName[i] + '''s implementation section was '
            + 'parked waiting for another unit''s interface to complete and was '
            + 'never replayed, so its bodies are not in this build');

  { ...and every `{$PYSTAR}` marker must have attached to a declaration. Same
    class of failure as the guard above and the same reason it is code: an
    unattached marker leaves the ordinary lowering in place, so the build
    succeeds and the call fails at RUN TIME with a message naming neither the
    marker nor its file. }
  PasCheckPyStarMarkersUsed;

  { Recovered diagnostics: the parse was allowed to continue past a name that
    did not resolve, so the file's other independent mistakes are reported in
    the same run. It still FAILED -- stop here, before RTTI, fixups or any
    output, so nothing downstream ever meets a poisoned symbol.
    feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
  if ErrCount > 0 then Halt(1);

  { A class overrides FreeInstance, but Free tails were already emitted
    inline before it was met (a unit's container freeing its items): those
    would bypass the override. Compile again with dispatch on from the start,
    once; the program without an override never gets here.
    decide-a-tobject-freeinstance-needs-a-root-slot }
  if FreeInstRestart then
  begin
    SetLength(fiArgs, ParamCount + 2);
    { options go before the source: the flag right after argv[0] }
    fiArgs[0] := ParamStr(0);
    fiArgs[1] := '--free-instance-dispatch';
    for fiI := 1 to ParamCount do fiArgs[fiI + 1] := ParamStr(fiI);
    if ElfRtRunSelf(fiArgs) then Halt(0) else Halt(1);
  end;

  { NilPy included: isinstance() resolves class identity through the same
    RTTI backlink chain (__pxxInheritsFrom) the Pascal `is` operator uses. }
  RttiSpanS := -1; RttiSpanE := -1; TiSpanS := -1; TiSpanE := -1;
  if IsPascalFrontend or isNilPy then
  begin
    RttiSpanS := DataLen;
    EmitRTTI;
    RttiSpanE := DataLen;
    ReportRTTIWeight;
    { After EmitRTTI so it shares the same static-data region and the same
      MethodFixups pass that patches code addresses into data. }
    EmitPySignatures;
    TiSpanS := DataLen;
    EmitTypeInfoHeaders;
    TiSpanE := DataLen;
    if DumpRTTI then DumpRTTITables;
    EmitResources;
  end
  else
    { Rust, BASIC and the other front ends get no class RTTI, but a record of
      theirs with a String field is still copied and finalized through its
      layout descriptor; without one every such program failed with "record
      reference to a record with no RTTI" (test_rust_traits.rs, since
      89b5c896e6). }
    EmitLayoutRTTIAlone;
  { Resolve every negative data-ref sentinel Fixups[] carries. The eight
    families and the order they must be tested in live in ONE place --
    ResolveDataRefSentinel in emit.inc -- because wasm32 needs the same chain
    for its Data[] cells and cannot use this loop at all (it has no code->data
    relocations). A second copy of an ordering whose branches are `<=` against
    descending bases does not fail loudly when it drifts; it resolves a PYSIG
    sentinel as a TypeInfo request and keeps compiling.

    DATAREF_DROP is the -100/-101 answer for a module with no RTTI registry or
    no resource table: remove the fixup and the intrinsic reads nil/0. }
  i := 0;
  while i < FixCount do
  begin
    drStatus := ResolveDataRefSentinel(Fixups[i].DataOff, drTarget, drKind, drWhy);
    if drStatus = DATAREF_RESOLVED then
      Fixups[i].DataOff := drTarget
    else if drStatus = DATAREF_DROP then
    begin
      { THE TWO PARALLEL ARRAYS MOVE WITH THE RECORD. FixupPCRel and
        FixupPicDelta are parallel to Fixups BY INDEX, so shifting the record
        alone hands every surviving fixup past i the relocation flags of
        whoever used to sit at its new index -- a wrong address with no
        diagnostic. FixupPCRel is False per entry and set True on the i386 PIC
        path, so it is genuinely heterogeneous inside one build.

        This was the ONLY compaction of Fixups that did not move them. The
        other one, DceCompactFixups in dce.inc, does, and states the rule in a
        comment -- but that comment is in the function that OBEYS the rule, and
        compiler.pas named neither array anywhere, so from inside this file
        there was nothing to notice: not a stale comment, not a wrong name, an
        ABSENCE. The rule is restated here for that reason. }
      for j := i to FixCount - 2 do
      begin
        Fixups[j]        := Fixups[j + 1];
        FixupPCRel[j]    := FixupPCRel[j + 1];
        FixupHiLo[j]     := FixupHiLo[j + 1];
        FixupPicDelta[j] := FixupPicDelta[j + 1];
      end;
      Dec(FixCount);
      continue;
    end
    else if drStatus = DATAREF_UNRESOLVED then
      Error(drWhy);
    Inc(i);
  end;
  { Dead-code elimination: after every emitter (RTTI included — its method
    slots are roots), before anything reads a final code offset. Off unless
    --dce; see compiler/dce.inc for what turns it off again. }
  PatchObjRefFastPaths;   { BEFORE DceRun, which renumbers GlobFix }
  { --os=freebsd: the syscall thunk calls PXXFbsdSyscall, but the thunk is
    emitted after DCE, so no CallFix can say so -- root it by hand.
    feature-port-freebsd-native }
  if KernelTranslated then
  begin
    FbsdSyscallProcIdx := FindProc(KernelAbiProc);
    if FbsdSyscallProcIdx < 0 then
      ErrorNoPos('--os=' + KernelOsName + ': ' + KernelAbiProc + ' not found (compiler/builtin/'
        + KernelAbiUnit + '.pas was not pulled)');
    RecordEntryRoot(FbsdSyscallProcIdx);
  end;
  DceRun;
  { a dead routine's asm section entries go with it: AsmSecGlob* }
  if DceLiveValid then
    for i := 0 to AsmSecGlobCount - 1 do
      if (AsmSecGlobOwner[i] >= 0) and (AsmSecGlobOwner[i] < Length(DceLive)) and
         not DceLive[AsmSecGlobOwner[i]] then
      begin
        { the name array grows only when a section is named: a symbol past
          its end has no name to clear }
        if (AsmSecGlobSym[i] >= 0) and (AsmSecGlobSym[i] < Length(SymSectionName)) then
          SymSectionName[AsmSecGlobSym[i]] := '';
        CBakeDropRelocsIn(AsmSecGlobPos[i], AsmSecGlobLen[i]);
      end;
  { a kept body that could not be compiled: see CProcDeferredErr }
  for i := 0 to Length(CProcDeferredErr) - 1 do
    if (CProcDeferredErr[i] <> '') and (i < ProcCount) and
       ((not DceLiveValid) or (i >= Length(DceLive)) or DceLive[i]) then
      ErrorNoPos(CProcDeferredErr[i]);
  { -m16: the finished code re-encoded for real mode, after DCE moved it }
  if C386M16 then I386M16Encode;
  { AFTER DceRun for the same reason as the vector table below, and BEFORE it
    so that nothing reads BSSSize between the two. Drops the 64 KiB bare-ESP
    heap arena when DCE has proved HeapMmap -- its only reader -- dead. No-op
    on every other profile and under --no-dce.
    feature-s-the-64-kib-esp-heap-arena-is-reserved-even-when-dce-proves-the-allocator-unreachable }
  DropEspArenaIfAllocatorDead;
  { AFTER DceRun, and that is the whole reason it is here rather than beside
    the rest of the bare-metal emission. The table has to be 1 KiB-aligned in
    the final image, and DCE removes bytes ahead of it -- so aligning it while
    parsing aligns it to a layout that no longer exists by the time anything
    reads it. Emitted last, when nothing moves again, its offset is final by
    construction rather than by repair. }
  EmitBareVectorTableAfterDce;

  if DebugTrace then
    for i := 0 to ProcCount - 1 do
      writeln('proc ', i, ': ', Procs[i].Name, ' at ', Procs[i].BodyAddr);
  if MeasureRegcall then
  begin
    writeln(StdErr, 'REGCALL-MEASURE: bodies-with-params=', RegcallProcsWithParams,
            ' total-params=', RegcallTotalParams,
            ' eligible=', RegcallEligibleParams,
            ' addr-taken-rejects=', RegcallAddrTaken);
    writeln(StdErr, 'REGCALL-MEASURE: capture@2reg=', RegcallCapped2,
            ' capture@5reg=', RegcallCapped5,
            ' eligible-param-loads+stores=', RegcallEligibleUses);
  end;
  if MeasureInline then InlineMeasureSummary;
  { PXXDBG a.reclayout — the aggregate layout each frontend actually DECIDED,
    read back out of the UClass/UFld tables that all five of them write into.

    It exists because there was no observable at all for three of the five.
    `bug-a-pascal-nilpy-rust-and-zig-over-align-an-8-byte-member-on-i386` says
    so in its own obstacle line: each frontend's i386 layout is self-consistent,
    so no pxx-only test can go red or green on the change, and NilPy, Rust and
    Zig have no `sizeof`/`offsetof` spelling to ask with — measured, the three
    parsers contain no size_of/offset_of/@sizeOf/@offsetOf at all. The C and
    Pascal halves were provable only because they can export a symbol a gcc
    `main` links against (test-record-abi-mixed-link); the other three cannot.

    What settled the Pascal half was not a better argument, it was ONE COMPILER
    DISAGREEING WITH ITSELF — `{int a; double y;}` came out 12/4 through
    TypeFieldAlign and 16/8 through TypeAlign, same target, same invocation
    family. This channel is that oracle made available to every frontend at
    once: compile the same aggregate through each and compare the lines. The C
    frontend's row is already pinned against gcc by test-record-abi-mixed-link,
    so `R/Z/N agree with C` chains to the platform ABI without needing rustc or
    zig on the box.

    ONE PROBE, IN compiler.pas, AND NOT FIVE IN THE FRONTENDS. The tables are
    the closed world here: whatever a frontend decided, it decided by writing
    UClsSize_/UClsAlign and a field window, so walking `0..UClsCount-1` cannot
    miss a frontend the way five hand-placed probes could. It is here rather
    than in symtab.inc for the reason the a.rel8max block above records —
    printing needs PxxDbgEnabled, and compiler.pas is the one file no mocked
    test harness includes.

    `falign` (member) and `salign` (storage) are BOTH printed beside `off`
    because the whole defect is the two being conflated: a field sitting at an
    offset its `falign` did not require, on a target where `salign` did, is the
    bug with its own evidence on the line. Reading `off` alone cannot show it.

    IT RUNS HERE, BEFORE THE WRITERS, AND THAT IS NOT A STYLE CHOICE. Field
    names are TokChars slices, and `elfwriter.inc`'s MapAppendLine reuses
    TokChars as a BOUNCE BUFFER for the .map file — deliberately, to keep the
    map writer linear. Placed after the writer dispatch (where a.rel8max and
    a.casebind legitimately sit, because they print only integers) every name
    came out as a slice of the ELF writer's own strings: `fld=x` with the pool
    around it reading `ess: 0x08048000`. It never errored and every OFFSET on
    the line was correct, so the reading looked like a naming bug in the
    frontends rather than a clobbered pool. Any future probe that renders a
    TokChars slice has the same constraint.

    TOTAL is the denominator, for the reason a.casebind's and a.wholearr's are:
    a run that prints no rec= lines has either compiled a file with no
    aggregates or died before layout, and those are different answers that both
    print as silence. A FAILING compile never reaches here at all, so an absent
    TOTAL means the file did not compile — it is not a zero. }
  { PXXDBG a.procretabi — every PROCEDURE (IsFunc False) whose RetType still
    routes through a hidden result destination. Callers that pick a call shape
    from IsFunc (pyeval's TVPr*, pylib's TPyCb*P) and the ABI, which reads
    RetType, disagree on exactly these; on windowed xtensa the destination is
    argument zero, so every argument shifts. A NilPy ctor was one (76d35e065f). }
  if PxxDbgEnabled('a.procretabi') then
  begin
    rlRecs := 0;
    for rlCi := 0 to ProcCount - 1 do
      if (not Procs[rlCi].IsFunc) and ABIRetViaHiddenDestProc(rlCi) then
      begin
        writeln(StdErr, 'pxxdbg a.procretabi: ', Procs[rlCi].Name, ' tk=',
                Ord(Procs[rlCi].RetType));
        Inc(rlRecs);
      end;
    writeln(StdErr, 'pxxdbg a.procretabi: TOTAL ', rlRecs);
  end;
  if PxxDbgEnabled('a.reclayout') then
  begin
    rlRecs := 0;
    rlFlds := 0;
    for rlCi := 0 to UClsCount - 1 do
      if UClsFCount[rlCi] > 0 then
      begin
        WriteLn('PXXDBG a.reclayout rec=',
                GetTokenStrFromRaw(UClsNOff[rlCi], UClsNLen[rlCi]),
                ' size=', UClsSize_[rlCi], ' align=', UClsAlign[rlCi],
                ' nf=', UClsFCount[rlCi]);
        Inc(rlRecs);
        for rlK := 0 to UClsFCount[rlCi] - 1 do
        begin
          rlFi := UClsFBase[rlCi] + rlK;
          { A window may legitimately extend PAST the tail mid-parse -- the C
            struct parser re-anchors UClsFBase while UClsFCount still holds a
            previous definition's count, which AddUField's own comment records
            and deliberately leaves alone. Nothing guarantees that state is
            settled for every row by the time a DIAGNOSTIC walks the table, and
            a debug channel that can index out of bounds is worse than no
            channel. Say which row was short rather than reading past. }
          if (rlFi < 0) or (rlFi >= UFldCount) then
          begin
            WriteLn('PXXDBG a.reclayout   fld=<out-of-window> idx=', rlFi,
                    ' tail=', UFldCount);
            Continue;
          end;
          WriteLn('PXXDBG a.reclayout   fld=',
                  GetTokenStrFromRaw(UFldNOff[rlFi], UFldNLen[rlFi]),
                  ' off=', UFldOff_[rlFi],
                  ' tk=', UFldTk[rlFi],
                  ' rec=', UFldRec_[rlFi],
                  ' slot=', TypeSlotSize(IntToTypeKind(UFldTk[rlFi])),
                  ' falign=', TypeFieldAlign(IntToTypeKind(UFldTk[rlFi])),
                  ' salign=', TypeAlign(IntToTypeKind(UFldTk[rlFi])));
          Inc(rlFlds);
        end;
      end;
    WriteLn('PXXDBG a.reclayout TOTAL classes=', UClsCount,
            ' with-fields=', rlRecs, ' fields=', rlFlds);
  end;
  { All code is emitted and CodeLen is final; the ELF writer below derives
    dataBase from it. This is the one point where the libc syscall thunk can be
    appended -- EmitSyscall fires mid-routine, so the body cannot be emitted
    where it is first needed without execution falling into it.
    feature-port-rtl-over-libc }
  EmitLibcSyscallThunk;
  { All code is emitted and DCE has run, so BodyAddr is final for every proc:
    the last point at which a method fixup can be asked whether its target has
    code, and the only one before the writers. }
  DropBodilessMethodFixups;
  CheckUndefinedExternData;
  if EmitSharedMode and (TargetKernel = KERNEL_WINDOWS) then
  begin
    EmitPeDllEntry;
    writePE(outFile);
  end
  else if EmitSharedMode then
    writeELFSharedX64(outFile)
  else if EmitObjMode then
  begin
    { Dispatch on what the object has to CARRY, not on the architecture.
      writeELFRelX64 is the .asm FRONTEND's writer -- one combined Code[] blob,
      symbols from `global` labels, relocations only for `call <extern>` -- and
      AsmGlobalSymCount is nonzero only when ParseAsmProgram populated it, so it
      is that shape's own signature. Everything a compiler BACKEND produces
      (procs, .data, .bss, backend relocations) goes to the general writer.
      Picking by TargetArch is what sent every Pascal/C/NilPy program on the
      DEFAULT target into a writer that could describe none of it.
      feature-a-a-general-x86-64-relocatable-object-writer }
    { Refuse HERE, where the predicate the dispatch below tests also names the
      set the user is told about. The refusal used to live inside writeELF32Rel,
      the writer everything unrecognised fell through to -- so an unsupported
      target was told about an "ELF32 object writer" even when it has no ELF at
      all (`--emit-obj --target=wasm32`, measured), and the sentence listing the
      set was maintained by hand and went stale twice.
      bug-a-the-emit-obj-refusal-names-a-target-set-that-excludes-x86-64 }
    { ErrorNoPos, not Error, and the difference is visible: this fires AFTER the
      parse, so the lexer is standing inside the last builtin unit it read, and
      `Error` passes withContext=True. The refusal came out naming
      ./compiler/builtin/builtinheap.pas with a `near:` window of a file the
      user never opened -- and once the appended-unit note landed it also told
      them their own file probably had an unterminated comment. All 31 checks
      in elfwriter.inc are ErrorNoPos for exactly this; so is the sibling
      refusal twelve lines below, `this object would define no linkable
      symbol`, which is what ErrorNoPos was written for. This one was its
      neighbour and was not grepped for.
      bug-p-a-brace-in-comment-prose-reports-the-wrong-line-and-sometimes-the-wrong-file }
    if not TargetHasObjectWriter(TargetArch) then
      ErrorNoPos('--emit-obj: no object writer for --target=' +
                 TargetArchName(TargetArch) + '; supported: ' + EmitObjTargetList);
    if TargetArch = TARGET_X86_64 then
    begin
      if AsmGlobalSymCount > 0 then
        writeELFRelX64(outFile)
      else
        writeELFRelX64General(outFile);
    end
    else if TargetArch = TARGET_AARCH64 then
      { aarch64 is a HOSTED ELF64 object and shares writeELFRelX64General's
        body: same class, same section layout, same symbol planning. Only
        e_machine, the absolute-pointer relocation type, and the .rela.text
        construction differ, and the writer takes those three from TargetArch.
        feature-a-object-output-for-arm32-and-aarch64 }
      writeELFRelX64General(outFile)
    else if (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) then
      { i386 is a HOSTED object like x86-64's, not an ESP firmware image: it
        exports the C-convention surface and reaches externals through a GOT
        slot in .data. writeELF32Rel does neither.
        arm32 joins it rather than writeELF32Rel for exactly the same reason,
        and shares the FORMAT besides -- ELF32, SHT_REL, nine sections. What it
        does not share is the external-call site (a movw/movt pair, not an
        absolute operand) and the group of local symbols that pair needs; both
        live in writeELFRel386General's arm32 arm.
        feature-a-object-output-for-i386-arm32-and-aarch64
        feature-a-object-output-for-arm32-and-aarch64 }
      writeELFRel386General(outFile)
    else
      writeELF32Rel(outFile);
    if (RenameGlobalsPrefix <> '') or (RedefineSyms <> '') then
      ObjRenameGlobals(outFile);
  end
  else if TargetArch = TARGET_WASM32 then
    writeWasm(outFile)
  else if (TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) or
     (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) then
    writeELF32(outFile)
  else if TargetKernel = KERNEL_WINDOWS then
    writePE(outFile)
  else
    writeELF(outFile);

  { --proc-map: one "HEXVADDR name" line per emitted routine, for feeding a
    profiler (perf script | awk lookup) -- pxx binaries carry no .symtab.
    x86-64 executables only. The base is the code VA writeELF actually used
    (ElfCodeVA), so a dynamic build (an external, -dPXX_LIBC_HEAP, --system-libs),
    a read-only segment, a FreeBSD note or an ldso block are all accounted
    for by the one routine that decides them. Until 2026-11-19 this site
    recomputed the offset from CODE_OFFSET and missed the dynamic header
    delta, so every line was 0x70 low and vgsym.py named the PRECEDING
    routine. bug-a-proc-map-emits-static-addresses-for-a-dynamic-build }
  { PXXDBG=a.ir:<name> that matched no body: say so, or a misspelled routine,
    a body the IR path never lowers and a wrong flag all print nothing.
    bug-a-pxxdbg-a-ir-star-silently-skips-a-program-main-body }
  if (PxxDbgArg('a.ir') <> '') and (PxxDbgIrDumps = 0) and not DumpIR then
    writeln(StdErr, 'PXXDBG a.ir: "', PxxDbgArg('a.ir'),
            '" matched no IR-lowered body (the main body is "main")');
  if DumpProcMap and (TargetArch = TARGET_X86_64) then
  begin
    if ElfCodeVA < 0 then
      writeln(StdErr, 'warning: --proc-map: this output kind has no executable code address; no PROC lines')
    else
      for i := 0 to ProcCount - 1 do
        if Procs[i].BodyAddr >= 0 then
          writeln(StdErr, 'PROC ', IntToHexStr(ElfCodeVA + Procs[i].BodyAddr, 8), ' ', Procs[i].Name);
  end;

  if EmitAsmTextMode then
  begin
    WriteDisassemblyX64(outFile + '.s');
    RequireOutputArtefact(outFile + '.s');
    writeln('ok: ', outFile + '.s', '  [-S disassembly]');
  end;

  AsmMemoReport;
  AsmCallMemoReport;
  { PXXDBG a.rel8max — how close the tightest one-byte jump displacement in this
    compile came to the ±128 limit. The counters are declared in rel8.inc; this
    reads them.

    It is the HEADROOM number, and a violation cannot give it to you: CheckRel8
    already hard-errors when a span stops fitting, so by the time anyone sees a
    failure the margin is already gone. A slack of 17 bytes and a slack of 90
    are the same clean build, and only one of them is one edit from breaking.

    INLINE HERE, IN compiler.pas, AND NOT IN AN .inc — that is the whole reason
    for this comment. rel8.inc cannot hold it: printing needs PxxDbgEnabled, and
    test_rel8_guard.pas includes the real rel8.inc behind exactly five mocks,
    which is the property that file exists to have. asmtext.inc was the first
    home and it lasted one gate run: test_asm_emit_x64.pas includes THAT one
    behind its own mock set and went red on `undefined variable
    (PxxDbgEnabled)` — the same rot rel8.inc's header records happening to
    test_asm_emit_rv32.pas three times. compiler.pas is the one file no harness
    includes, so a diagnostic placed here cannot cost anyone a mock. }
  if PxxDbgEnabled('a.rel8max') then
    if Rel8MaxAbs = 0 then
      WriteLn('PXXDBG a.rel8max none — no rel8 displacement was emitted')
    else
      WriteLn('PXXDBG a.rel8max max=', Rel8MaxAbs, ' (', Rel8MaxWhat,
              ') slack=', 128 - Rel8MaxAbs, ' bytes to the -128..127 limit');
  { PXXDBG a.casebind — the DENOMINATOR, always printed when the channel is on.
    An empty a.casebind log is two different findings: nothing moved, or nothing
    reached the site. Without this line they are the same silence, and the
    channel's own author read one as the other on the afternoon it landed --
    a fixture needing --threadsafe died inside palthread.pas before the program
    body was ever parsed, and the zero read as "clean". seen= is every name
    FindSym resolved, fold= those it resolved through the case-insensitive
    disjunct, moved= those of THOSE that had an exact candidate further out,
    i.e. the bindings the 99c416b54 reordering actually changed. }
  if DbgCaseBindMode > 1 then
    WriteLn('PXXDBG a.casebind TOTAL seen=', DbgCaseBindSeen,
            ' fold=', DbgCaseBindFold, ' moved=', DbgCaseBindMoved);
  { a.wholearr's denominator, for the reason a.casebind's exists: a run that
    prints no REFUSE lines has either measured a clean file or measured
    nothing, and those are different answers that both print as silence. A
    FAILING compile never reaches here, so an absent TOTAL means the file did
    not compile — it is not a zero. }
  if DbgWholeArrMode > 1 then
    WriteLn('PXXDBG a.wholearr TOTAL seen=', DbgWholeArrSeen,
            ' keep=', DbgWholeArrKeep, ' refuse=', DbgWholeArrRefuse);
  DerefWalkReport;
  TokPoolReport;
  RequireOutputArtefact(outFile);
  { code= IS EMITTED BYTES; codeseg= IS THE PADDED SEGMENT. Until 2026-09-18
    code= was CodeLen after the ELF writer had appended its filler, i.e. the
    page CEILING on every hosted target: `--no-signals` removes 405 bytes and
    read as a no-op in all seven configurations measured, because 405 bytes
    cannot cross a 4 KiB boundary, and a seat went looking for a parser bug.
    CodePadStart is where the writer's first filler byte went (-1 if it did not
    pad). codeseg= is kept for the readers that want the LAYOUT -- the
    esp-bare-*-data-align8 rows add the header to it to get the data offset.
    Appended rather than inserted, because size_canary.py's regex wants
    `code=NB  data=` adjacent.
    bug-t-code-is-page-quantised-so-there-is-no-instrument-for-size-work }
  if (CodePadStart >= 0) and (CodePadStart < CodeLen) then
    emittedCode := CodePadStart
  else
    emittedCode := CodeLen;
  { PXXDBG=a.datamap -- where the data segment's bytes went, by category.

    NOT DERIVABLE FROM THE OBJECT. pxx emits FUNC symbols and section symbols
    and no OBJECT symbols, so `readelf -s` on our .o sees `.data` and `.bss` as
    two anonymous lumps and can attribute nothing inside them. On ESP those two
    lumps ARE the SRAM cost, which is what makes the absence expensive:
    feature-a-there-is-no-read-only-load-segment-...'s REMAINING list defers
    every item "after its own never-written measurement", and this is the
    measurement that was missing.

    READ `data=` ON THE ok: LINE AS THE WHOLE SEGMENT, NOT AS SRAM. It is
    .data AND .rodata; under --emit-obj the read-only part carries no W flag
    and the IDF linker puts it in flash, so data+bss overstates ESP SRAM by
    the entire read-only pool (measured 2026-09-20 on the NilPy print demo:
    178,008 against 125,832, 42%). ro= below is that pool.

    unattributed= IS THE ROW THAT MATTERS and it is deliberately not zero: it
    is what no category has named yet. A census whose parts sum to the total
    has stopped being able to surprise anyone. }
  if PxxDbgEnabled('a.datamap') then
  begin
    WriteLn('PXXDBG a.datamap data=', DataLen, 'B  bss=', BSSSize, 'B');
    WriteLn('PXXDBG a.datamap   string-literal pool  ', DataMapLit, 'B');
    WriteLn('PXXDBG a.datamap   class RTTI headers   ', DataMapRttiHdr, 'B');
    WriteLn('PXXDBG a.datamap   prop/meth + IMT arrs ', DataMapRttiArr, 'B');
    WriteLn('PXXDBG a.datamap   Pascal VMTs          ', DataMapVmt, 'B');
    WriteLn('PXXDBG a.datamap   unattributed         ',
            DataLen - DataMapLit - DataMapRttiHdr - DataMapRttiArr - DataMapVmt, 'B');
    { Counted regardless of RoRttiWanted, so this row says what IS read-only
      and the rows above say how big each structure is -- two different
      questions, and on --emit-obj the answers differ. }
    WriteLn('PXXDBG a.datamap   of which marked ro   ', RoRangeBytes, 'B');
    { The spans around EmitRTTI and EmitTypeInfoHeaders, so the unattributed
      row has somewhere to point: the RTTI span holds the headers and arrays
      above plus record layout descriptors (EmitLayoutRTTI) and the class
      registry; Python signatures sit between the two spans. Each with its
      read-only share, because on ESP the writable part is the SRAM. }
    if RttiSpanE > RttiSpanS then
    begin
      WriteLn('PXXDBG a.datamap   RTTI span            ', RttiSpanE - RttiSpanS,
              'B (ro ', DataMapRoBytes(RttiSpanS, RttiSpanE), 'B; layout descs + registry ',
              RttiSpanE - RttiSpanS - DataMapRttiHdr - DataMapRttiArr, 'B of it)');
      WriteLn('PXXDBG a.datamap   py signatures        ', TiSpanS - RttiSpanE,
              'B (ro ', DataMapRoBytes(RttiSpanE, TiSpanS), 'B)');
      WriteLn('PXXDBG a.datamap   typeinfo headers     ', TiSpanE - TiSpanS,
              'B (ro ', DataMapRoBytes(TiSpanS, TiSpanE), 'B)');
    end;

    { BSS, which on ESP is the LARGER half of SRAM and which the rows above
      cannot see at all: .bss has no contents, so nothing marks it and no
      RoRangeAdd runs over it.

      ATTRIBUTED FROM SymAllocSize, which the global reservation paths in
      symtab.inc already record and which the object writers already use for
      st_size -- so this adds no bookkeeping and cannot drift from what is
      emitted. Two things it does NOT cover, both printed rather than assumed:
      the fixed runtime slots (BSS_SIG_*, BSS_TLS_MAIN, BSS_HEAP_*, BSS_IO_*
      and the ESP arena) have no Syms row at all, and ALIGNMENT PADDING between
      slots belongs to nobody. Both land in `unattributed`, which is therefore
      a real quantity and not a rounding error.

      SUM OF SIZES IS A LOWER BOUND ON WHAT REMOVING A ROW WOULD SAVE -- the
      same point a.impwaste makes for imports: a slot is aligned, so dropping
      one also frees the padding after it. Do not read a row as a saving. }
    { A typed const baked into .data (SymOffIsData) keeps its SymAllocSize but
      no BSS: TryBakeConstArrayIntoData gave the reservation back. Counting it
      here listed IPIO2's 480 B as .bss when it was .data. }
    dmNamed := 0;
    for dmI := 0 to SymCount - 1 do
      if (Syms[dmI].Kind = skGlobal) and (not SymOffIsData(Syms[dmI].Offset)) and (SymAllocSize[dmI] > 0) then
        dmNamed := dmNamed + SymAllocSize[dmI];
    WriteLn('PXXDBG a.datamap bss=', BSSSize, 'B  named globals ', dmNamed,
            'B  unattributed ', BSSSize - dmNamed,
            'B (fixed runtime slots + alignment)');
    { Top rows by size. A repeated max scan rather than a sort: this runs once,
      under a debug flag, and a sort here would be a second ordering of Syms
      that nothing else needs. }
    dmRank := 0;
    while dmRank < 15 do
    begin
      dmBest := -1; dmBestSz := 0;
      for dmI := 0 to SymCount - 1 do
        if (Syms[dmI].Kind = skGlobal) and (not SymOffIsData(Syms[dmI].Offset)) and (SymAllocSize[dmI] > dmBestSz) then
        begin
          { skip the ones already printed }
          dmK := 0;
          while (dmK < dmRank) and (DmPrinted[dmK] <> dmI) do Inc(dmK);
          if dmK >= dmRank then
          begin
            dmBest := dmI; dmBestSz := SymAllocSize[dmI];
          end;
        end;
      if dmBest < 0 then Break;
      DmPrinted[dmRank] := dmBest;
      WriteLn('PXXDBG a.datamap   bss ', dmBestSz, 'B  ', Syms[dmBest].Name);
      Inc(dmRank);
    end;
    { The typed consts baked into .data, in declaration order with their .data
      offset: on ESP these are SRAM too, and the rows above no longer show them. }
    for dmI := 0 to SymCount - 1 do
      if (Syms[dmI].Kind = skGlobal) and SymOffIsData(Syms[dmI].Offset) and (SymAllocSize[dmI] > 0) then
        WriteLn('PXXDBG a.datamap   data ', SymAllocSize[dmI], 'B  ', Syms[dmI].Name,
                ' @', SymOffDataPart(Syms[dmI].Offset));
  end;
  ReportShims;
  writeln('ok: ',outFile,'  [code=',emittedCode,'B  data=',DataLen,
          'B  bss=',BSSSize,'B  procs=',ProcCount,'  codeseg=',CodeLen,'B]');
end.
