{ SPDX-License-Identifier: MPL-2.0 }
{$ifdef FPC}
procedure LoadFile(const path: AnsiString; var dst: AnsiString); forward;
procedure LoadFileCI(const path: AnsiString; var dst: AnsiString); forward;
{$endif}
{ Without this forward, `LowerCase` at pasparser_expr.inc:1927 (and the later
  uses in pasparser_expr and cparser) binds to FPC's OWN sysutils routine in the
  SEED build and to this codebase's routine at pasparser_proc.inc:2384 in the
  self-hosted build — two different implementations of the same call, chosen by
  which compiler is doing the building. It compiles both ways, which is why it
  was a forwardlint NOTE rather than an error.

  The two were measured to agree exhaustively before this was added (Track T on
  `seven`, FPC 3.2.2): 0 differing over all 256 single bytes, 0 over all 65536
  ordered byte PAIRS, 0 over the call site's own 'Unit'+<byte>+'Name.Sub' shape.
  The pair sweep is the load-bearing one — a single-byte sweep cannot tell a
  per-character implementation from a sequence-aware one, which is exactly where
  locale handling would have diverged. So no behaviour changes here; what changes
  is that the binding is now STATED instead of coincidental, and it stops being
  the one permanent note on a clean forwardlint tree.
  bug-a-lowercase-resolves-to-two-different-routines-depending-on-the-seed }
function LowerCase(const s: AnsiString): AnsiString; forward;
function TokSliceStr(off, len: Integer): AnsiString; forward;
{ Real body in rtti_emit.inc, beside the RTTI emitters that are its other
  callers -- it builds a string from a name slice in TokChars, which is where
  every identifier the lexer saw already lives, so it belongs with the one
  reader that walks those slices in bulk rather than being copied toward the
  parser. pasparser_expr.inc's TypeInfo(<variable>) arm asks it for a symbol's
  declared type name (SymDeclTypeNOff/NLen). Caught by gate.sh quick's FPC SEED
  CANARY and by nothing else: pxx prescans headers so the self-host build and
  --tier quick both passed, while FPC is single-pass and had not seen it. }
function GetFilePath(const path: AnsiString): AnsiString; forward;
procedure ResolveToolchainDirs(var cdir, bdir, rtldir, lcldir, asmdir: AnsiString); forward;
function PyRtlUnitServesPython(const lo: AnsiString): Boolean; forward;
function PyRelativeDir(const dir: AnsiString; level: Integer): AnsiString; forward;
procedure PyTryPackageSource(const root, relPath: AnsiString;
                             const wantModuleFile: Boolean;
                             var path: AnsiString; var content: AnsiString); forward;
function GetFileBaseName(const path: AnsiString): AnsiString; forward;
{ ONE lowering for `__file__`, forwarded because BOTH expression parsers reach
  it -- pyparser.inc and pasparser_expr.inc held byte-identical copies of this
  block, differing only by a NilPyUserCode guard, until 2026-09-22. That is the
  sibling-spelling shape normalise-dont-special-case warns about: two arms of
  one construct, so a fix to either leaves the other broken. Body beside
  PyDunderFileRel in pasparser_proc.inc, with the rest of the __file__ logic. }
procedure PyEmitDunderFile; forward;
procedure NormalizePath(var p: AnsiString); forward;
function PySubmoduleUnit(u: Integer; const sub: AnsiString): Integer; forward;
function PySourceExists(const path: AnsiString): Boolean; forward;
function PyQualClassName(const name: AnsiString; u: Integer): AnsiString; forward;
procedure ExpandIncludes(var src: AnsiString; const baseDir, selfPath: AnsiString); forward;
function IRRangeChkStrIdx(baseNode, idx: Integer): Integer; forward;
{$ifndef PXX_NO_CFRONT}
{ cpreproc.inc is included AFTER cparser.inc, so a cparser call into it needs
  the signature stated up here. CDeclIsFromCrtl asks whether a declaration's
  module path sits under lib/crtl, and the substring search it uses lives with
  the preprocessor. pxx prescans and FPC does not, so this compiled and
  self-hosted cleanly and only the FPC seed canary saw it. }
function CPFindSub(const s, sub: AnsiString): Integer; forward;
procedure ParseCUnit; forward;
{ IRPointerStride (ir.inc) asks these what a C expression points at }
function CNodePtrDepth(node: Integer): Integer; forward;
function CNodePtrBaseTk(node: Integer): Integer; forward;
function CNodePtrElemRec(node: Integer): Integer; forward;
procedure RegisterCMacroConsts; forward;
{$endif}
procedure EmitAnsiStringRuntime; forward;

{ ParseArgExpr (pyforwards.inc, included at compiler.pas:169) diverts a Delphi
  bare routine name in argument position through this, and the body is in
  pasparser_lval.inc, five includes later. FPC's seed is single-pass, so the
  forward is load-bearing rather than tidy.
  bug-p-a-bare-routine-name-is-refused-as-a-method-argument }
function TryDelphiBareProcArg: Integer; forward;
function TryStaticMethodValue: Boolean; forward;   { pasparser_expr.inc }
function InvokeSuffix(node: Integer; stmt: Boolean): Integer; forward;   { pasparser_anon.inc }
procedure EmitVariantBlobs; forward;   { emitted at EmitAnsiStringRuntime's tail; defined after the two bodies it splices }
procedure EmitHeapLockSlowStub; forward;
procedure EmitHeapLockStubs; forward;   { the reentrant owner+depth layer; planted by EmitHeapLockSlowStub so every driver gets both }
procedure EmitDiv0Stub; forward;
procedure EmitFpcFloatErrStub; forward;
procedure EmitFpcMemErrStub; forward;
{ EmitCodeAbsToRdx's forward is in thread_emit.inc, which is included before this file and calls it (--os=freebsd thr_new leg). }
procedure EmitPyBitFloatErrStub; forward;
procedure EmitSignalRuntime; forward;
procedure EmitIoLockStubs; forward;
{$ifndef PXX_NO_I386}procedure EmitIoLockStubs386; forward;{$endif}
{$ifndef PXX_NO_AARCH64}procedure EmitIoLockStubsA64; forward;{$endif}
{$ifndef PXX_NO_AARCH64}procedure EmitSignalRuntimeA64; forward;{$endif}
procedure EmitSignalRuntimeRISCV32; forward;
{$ifndef PXX_NO_ARM32}procedure EmitSignalRuntimeArm32; forward;{$endif}
{$ifndef PXX_NO_I386}procedure EmitSignalRuntime386; forward;{$endif}
{$ifndef PXX_NO_ARM32}
procedure EmitIoLockStubsArm32; forward;
{$endif}
{ The per-arch dispatcher every frontend driver must call instead of picking a
  stub itself — see its body in ir_codegen.inc for why that is not optional. }
procedure EmitIoLockStubsForTarget; forward;
procedure EmitBareHeapArenaInit; forward;
procedure EmitProgramEntryForTarget(withHeapArena: Boolean; var jmpPatch: Integer); forward;
procedure PatchProgramEntryJump(jmpPatch: Integer); forward;
{ Called from pasparser_prog.inc immediately after PatchProgramEntryJump, which
  is included EARLIER in compiler.pas than the ir_codegen.inc body — so PXX
  (which prescans) accepts it without this line and FPC, single-pass, does not.
  Caught by gate.sh quick's FPC seed canary and by nothing else, including the
  self-host fixedpoint. Same class as bug-a-fpc-seed-drift-emitasmx64-forward. }
procedure EmitBareVectorInstallForTarget; forward;
procedure EmitParamSpillsForTarget(procIdx, nparams: Integer); forward;
procedure EmitZeroLocalSlotForTarget(symIdx, nbytes: Integer); forward;
{ TargetHasSignalRuntime's forward MOVED to compiler.pas, above {$include lexer.inc}, on 2026-09-04 -- it is still ONE declaration, just earlier. lexer.inc's PasApplyPlatformDefines turns it into the PXX_HAS_SIGNALS define, and lexer.inc is included at compiler.pas:66 while this file is included at :153. Declaring it in both places builds fine under PXX (which prescans) and FPC rejects it single-pass with "Function is already declared Public/Forward" -- caught by gate.sh quick's FPC seed canary, which is the only gate that can see this class. }
{ Both live in ir.inc, which compiler.pas includes AFTER the Pascal parser, so
  the __pxxSigPCPtr / __pxxSigSPPtr guards in pasparser_expr.inc need them
  forwarded here or the FPC bootstrap seed cannot resolve them -- pxx resolves
  across the unit, FPC resolves in source order, so the gap self-hosts green and
  breaks `make bootstrap` alone. }
function  UContextPCOffset: Integer; forward;
function  UContextSPOffset: Integer; forward;
procedure EmitSignalRuntimeForTarget; forward;   { its sibling: the one place the per-arch signal runtime is chosen }
procedure EnsureSignalBss; forward;                        { the BSS_SIG_* block, idempotent }
procedure EmitDefaultSignalInstallForTarget; forward;       { SIGINT/SIGTERM install at program start }
procedure EmitProgramRuntimeStubsForTarget; forward;        { THE finish-the-runtime step every driver calls }

{ pxx pre-scans declarations, so a routine may be CALLED above its definition; FPC
  cannot, and the cold-bootstrap seed is built by FPC. Anything defined later in this
  file but used earlier needs a forward here, or `make bootstrap` breaks while every
  pxx-built stage stays perfectly green -- a gap only the fpc-bootstrap job sees. }
function ParamIsVarRecArray(procIdx, argNo: Integer): Boolean; forward;
function ParseObjectMethodArgAST(ptrNode: Integer; isCtor: Boolean; const which: string): Integer; forward;   { body in pasparser_stmt.inc; the statement New/Dispose arms and the expression-form New in pasparser_expr.inc parse the extended `New(p, Init(..))` / `Dispose(p, Done)` argument through it. feature-p-legacy-value-object-types }
function BuildObjectCtorFailTail(ptrNode, ctorCall: Integer): Integer; forward;   { body in pasparser_stmt.inc }
procedure ResetLastTypeChannel; forward;   { body in pasparser_decl.inc; BuildDisposeStmt and the expression-form New type a hidden pointer temp with these two }
procedure RetagSetLitArgsForProc(procIdx, nArgs, argsHead: Integer); forward;   { real body beside ParamIsVarRecArray in pasparser_lval.inc, because it asks that question and ParamElemKind in the same breath. pasparser_call.inc's TryFillTrailingDefaults is the SECOND door onto it: a free call that omits a trailing defaulted argument never reaches MatchCallDelphiProcAddr, so a retag wired only there left that spelling passing a set literal into an open-array parameter (bug-p-an-array-constructor-in-argument-position-is-typed-as-a-set) }
{ The per-CANDIDATE form. ParamIsVarRecArray above asks the whole visible
  overload SET by name, which is right for deciding how to PARSE a `[...]`
  and wrong for ranking one candidate against another -- it answers the same
  for every member of the set. FindUMethOverloadAhead needs the other one. }
function ParamIsVarRecArrayAt(procIdx, argNo: Integer): Boolean; forward;
function ParamIsOpenArrayScalar(procIdx, argNo: Integer): Boolean; forward;
function ProcValueCalled(node: Integer): Integer; forward;   { pasparser_call.inc }
function ParamWantsProcValue(pi, slot: Integer): Boolean; forward;
function ClassMethodCallOn(recv, ci, mmi: Integer): Integer; forward;
function CallResultSuffixed(node, pi: Integer): Integer; forward;   { pasparser_lval.inc }
function NestBodyBeginAt(hdrEnd: Integer): Integer; forward;
procedure ResolveDerefShape(node: Integer; var tk: TTypeKind; var recName: Integer;
                            var remDepth, ptrBaseTk, ptrBaseRec: Integer); forward;
function BareTClassCreate(var node: Integer; const nm: AnsiString; var tk: TTypeKind): Boolean; forward;
procedure NestTok(var buf: array of TRawToken; var n: Integer; k: TTokenKind; const nm: AnsiString; v: Int64; ln: Integer); forward;
function MemberBeatsIntrinsic(var node: Integer; var tk: TTypeKind): Boolean; forward;
function RecPropByteSize(rec: Integer; const nm: AnsiString): Integer; forward;
function FindClassVar(ci: Integer; const name: AnsiString): Integer; forward;
function QWordConstBelowZero(op: TTokenKind; l, r: Int64; lU, rU: Boolean): Boolean; forward;
procedure NoteQWordConstBelowZero(node: Integer); forward;
function ConstApplyCast(r: Int64; bytes: Integer; signed: Boolean): Int64; forward;
function BuiltinScalarSemId(const nm: AnsiString): Integer; forward;
function ConstUseNode(idx, node: Integer): Integer; forward;
function SelfMemberTakesName(const nm: AnsiString; qUnit: Integer): Boolean; forward;
procedure ExpandUnitProperty(asTarget: Boolean); forward;
function CastTargetBytes(node: Integer): Integer; forward;
function ArrayBitsNode(n: Integer; castTk: TTypeKind): Integer; forward;
function OpenArrayCtorRowLen(procIdx, argNo: Integer): Integer; forward;
{ The bracket door itself, not just its two predicates. pasparser_call.inc is
  included BEFORE pasparser_lval.inc, so the call path that reaches it first
  needs the signature stated here; the other callers sit after the body. FPC's
  seed is single-pass, so this forward is load-bearing rather than tidy.
  bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
function TryParseBracketArgForSlot(procIdx, slotIdx: Integer): Integer; forward;
function ByRefArgStartsExpression(constVariantParam: Boolean): Boolean; forward;
function ParamIsConstVariant(pi, slot: Integer): Boolean; forward;
function ParamBindsAnExpression(pi, slot: Integer): Boolean; forward;
function ParseClassRecordSelectors(node, recId: Integer; var outTk: TTypeKind): Integer; forward;
function TypeHelperOnValue(valNode: Integer; var tk: TTypeKind): Integer; forward;  { `<value>.HelperMethod` (pasparser_lval.inc) }
function NodeIsFixedArrayCallResult(node: Integer): Boolean; forward;  { ditto }
procedure ParseFuncReturnTypeShape(var retType: TTypeKind; var retIsDynArr: Boolean; var
  retDynDepth: Integer; var retElemTk: TTypeKind; var retElemRec: Integer; var retFixedArrBytes:
  Integer; var retArrAi: Integer; var retSem: Integer; var retSetEnumId: Integer; var retSetElemTk:
  Integer; var retStrElemTk: Integer; var retStrCap: Integer; var retRecId: Integer; var retProcSig:
  Integer; var retPtrElemTk: Integer; var retPtrStrElemTk: Integer; var retPtrElemRec: Integer; var
  retPtrDepth: Integer; var retPtrBaseTk: Integer; var retPtrBaseRec: Integer; var retPtrAlias:
  Integer); forward;  { ParseRecordMethodDecl is above it }
function ASTIsPoisoned(node: Integer): Boolean; forward;  { value came from a name that did not resolve (pasparser_lval.inc) }
function ParseMetaclassMemberTail(node, mcCi: Integer; var outTk: TTypeKind;
                                  var outRec: Integer; var finished: Boolean): Integer; forward;  { the ONE member-on-a-class-reference parser -- see its body }
function PyParseClassRecordSelectors(node, recId: Integer; var outTk: TTypeKind): Integer; forward;  { NilPy twin (pyparser.inc) }
function PyOwnImportMissing(const path: AnsiString; const src: AnsiString): Boolean; forward;
{ PyParseRelImportNames (pyparser.inc) factors the `from . import a, b` name
  loop that used to be duplicated in PyParseOneImport and PyParseImportRun. It
  sits far above PyParseImportUnit's body, which FPC has therefore not seen;
  its other callee, PyBindImportUnitAlias, IS declared above it and needs no
  forward here. Caught by gate.sh quick's FPC seed canary and by nothing else
  -- the fixedpoint build and --tier quick were both green, because pxx
  prescans the unit. }
procedure PyParseImportUnit(const name: AnsiString); forward;
procedure ParseFactor; forward;   { body in pasparser_expr.inc — called from
                                  pasparser_lval.inc's ParseClassRecordSelectors, which parses
                                  `inst.TNested(x)` by handing the bare type name back to the
                                  factor parser's cast arms. Moved here from the top of
                                  pasparser_expr.inc rather than duplicated: see the note below
                                  on why a repeated forward breaks the seed just as hard. }
procedure ParseExpr; forward;   { body in pasparser_expr.inc — called from pasparser_call.inc,
                                  which compiler.pas includes first. pxx pre-scans and does not
                                  need this; FPC does, so dropping it breaks ONLY the seed build
                                  (bug-a-fpc-seed-drift-emitasmx64-forward). }
{ Same seed-only hazard, same file, recurrence of 2026-08-30: 3ee9a672f uses
  QualArgAliasName and EmitQualAliasDecl at pasparser_generic.inc:844/:1022 and
  defines them at :1476/:1525. pxx pre-scans, so `make compiler/pascal26` stayed
  green and the break was invisible to the per-fix loop — it surfaces ONLY in
  `make bootstrap`, the cold-start path a fresh box takes.
  Their forwards are NOT here: they live in pasparser_generic.inc beside the
  bodies they describe. Declaring them here as well is what broke the seed a
  SECOND time the same day — FPC rejects a repeated forward ("already declared
  Public/Forward") as hard as it rejects a missing one, and pxx tolerates it, so
  the duplicate is just as invisible to the self-host loop as the absence was.
  Two lanes fixed the absence independently and both fixes landed. Do not
  re-add them here. }

{ ===== Where the Pascal parser went =========================================

  This file was `parser.inc`: 37,249 lines, the second-busiest file in the
  compiler and the ONE file Tracks A and P had to serialize on. It is now the
  forward-declaration header above and nothing else, and it was renamed because
  the old name was the actual defect — `parser.inc` reads as "the parser",
  which is how a Pascal-only file came to hold the C frontend's forwards, the
  NilPy frontend's ~200 forwards, the AST arena and the DWARF file table. The
  user's framing (2026-08-18): *"parser.inc was intended as pasparser.inc ...
  what is shared is AST and IR, not the parser."*

  Every slice below is a CONTIGUOUS range of the original, re-included from
  compiler.pas in the exact position it occupied. That is deliberate and it is
  what let the self-host fixedpoint prove each move: emitted code size did not
  change by a byte across any of the fourteen cuts.

  Track P — the Pascal frontend, in compiler.pas include order:

    pasparser_name.inc      names, unit qualifiers, set constants
    pasparser_class.inc     class/record member declaration support
    pasparser_generic.inc   generics: templates and specialization
    pasparser_call.inc      operators, arguments, overloads, directives
    pasparser_lval.inc      designators and the selector chain
    pasparser_expr.inc      the precedence chain and constant expressions
    pasparser_stmt.inc      statements, for-in, generators, parallel for
    pasparser_decl.inc      type/const/var declarations, nested routines
    pasparser_proc.inc      the procedure/function parser
    pasparser_prog.inc      ParseProgram and the unit drivers

  Track N — the Nil-Python frontend:

    pyforwards.inc          the Py* forwards, and ParseArgExpr, the hook that
                            sends a call argument down the PYTHON precedence
                            chain rather than Pascal's

  Track A — language-agnostic core that had no business in a frontend's file:

    dbg_filetable.inc       DWARF -g: which file a token came from
    ast_arena.inc           the AST arena: capacity, allocation, cloning
    inline_expand.inc       inline routine expansion (also Track O)
    ast_syminfer.inc        symbol typing, stack layout, DWARF var snapshot

  The rule these files exist to enforce, in one line: share the AST and the IR,
  DUPLICATE the parser and the lexer per language. Two similar-looking routines
  in pasparser_*.inc and pyparser.inc are the intended end state, not debt —
  a shared parser helper couples two specs and is then wrong in both.
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md

  They are listed flat in compiler.pas rather than `{$include}`d from here
  because compiler.pas is compiled by the PINNED binary, and recursive include
  expansion only landed in the compiler today
  (bug-a-a-nested-include-is-silently-dropped). Flat is also how every other
  frontend is spelled there. }

{ A managed string's ELEMENT WIDTH, as a TTypeKind ord: Ord(tyWideChar) for a
  UTF-16 string, Ord(tyChar) or 0 for a byte string. The body is in ir.inc,
  which is included AFTER pasparser_lval.inc, and NodeIsWideCharVal there needs
  it to answer whether `w[i]` is a WideChar value.

  Forwarded rather than moved, and rather than reimplemented at the asking
  site: it resolves six different entities (symbol, record field, pointee,
  call result, concat, array element) and every one of those answers has been
  wrong at least once during feature-unicodestring-model. A second copy in the
  parser would be a seventh place to get them wrong -- and the width IS a
  shared-substrate fact, which is the side of
  the-substrate-is-ast-and-ir-not-the-parser.md that says to share the AST. }
function ASTStrElemTkOf(node: Integer): Integer; forward;
{ real body in ir.inc beside IRArrayElemStride, which it measures with;
  pasparser_prog.inc's CompilePendingGlobalInits asks it before compiling each
  global initialiser store, and cparser.inc's two replays do too. See
  CStaticDataMode in defs.inc. }
function CTryBakeGlobalInit(asn: Integer): Boolean; forward;
function PyModuleNameOfUnit: AnsiString; forward;
function PyDynClassStores: Boolean; forward;
function PyTypeNotUnit(const nm: AnsiString): Boolean; forward;
function PyDcParamDefault(procIdx, slot: Integer; var node: Integer): Boolean; forward;
procedure PyDefaultSymFix(slot: Integer); forward;
function ASTCharArrayCap(node: Integer): Integer; forward;
function VariantToTk(n: Integer; target: TTypeKind): Integer; forward;
procedure NodeArrTypeOf(n: Integer; var ai, bytes, dyn, row: Integer); forward;
function FindLiftDesc(const nm: AnsiString): Integer; forward;
function IsNestedTypeTail: Boolean; forward;
function IntrinsicTypeCastName(var name: AnsiString): Boolean; forward;
procedure FuseAngleShift; forward;
function ClassHomeUnit(ci: Integer): Integer; forward;
function NestIsRoutineDecl(idx: Integer): Boolean; forward;
function NestRoutineEndAt(startIdx: Integer): Integer; forward;
procedure ReserveLineBreak; forward;
function AppendStrInitText(var sLen: Integer): Boolean; forward;
function FindLiftDescAt(const nm: AnsiString; sOff: Integer): Integer; forward;
function PointerTypePointeeSize(var bytes: Integer): Boolean; forward;   { pasparser_expr.inc }
function BracketArgElemClass(lp, slot: Integer): Integer; forward;   { pasparser_call.inc }
function BracketCandRank(pi, pj, cls: Integer): Integer; forward;   { pasparser_call.inc }
