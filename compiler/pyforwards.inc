{ ===== pyforwards.inc — the NilPy frontend's forward declarations ============

  Carved out of parser.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  **Owned by Track N (Nil-Python frontend)**, not by Track P — this is the one
  slice of the carve-out that changes who owns the lines rather than only which
  file they sit in. Nearly 200 `Py*` forwards had accumulated inside the Pascal
  parser because Pascal was the seed and its file was simply where declarations
  went. That is what made a NilPy-only compiler inexpressible: omitting the
  Pascal frontend meant omitting parser.inc, which is where the NilPy frontend
  declared itself
  ([[feature-a-build-a-reduced-compiler-by-selecting-frontends-and-targets]]).

  Included from compiler.pas at exactly the point it used to occupy, so include
  ORDER is unchanged — that is what makes the carve-out provable by the
  self-host fixedpoint rather than by reading it.

  Contents: the forwards for everything `pyparser.inc` defines but the shared
  parser calls, plus `ParseArgExpr` — the hook itself. A call argument under
  NilPy must be parsed by the PYTHON precedence chain, because Pascal binds
  `and`/`or` tighter than comparison and reads `in` as set membership. That
  routine is the shape this whole refactor is about: the shared parser knows
  WHERE an expression is legal, and the language's own file decides what it
  MEANS (devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md).

  Two strays ride along, declared here only because they sat between two Py
  forwards when the cut was made: `VariantCastToTemp` and `PromoDemoteToInt64`
  are shared, not NilPy. Moving them is a semantic change, not a move, so it is
  deliberately NOT part of a refactor whose whole guarantee is that it changed
  nothing. }

{ ---- PXX_NO_NILPY -------------------------------------------------------
  Everything below is a forward for something pyparser.inc defines, so it goes
  when pyparser.inc goes. THREE ISLANDS DO NOT: VariantCastToTemp and
  PromoDemoteToInt64 (the two strays named in the header — shared, and their
  bodies are in pasparser_expr.inc), and the two BODIES this file carries,
  ParseArgExpr and PyIsStrBaseTk, both of which the shared Pascal parser calls
  unconditionally. Each island is un-guarded where it sits rather than moved:
  moving them is the semantic change the carve-out deliberately refused, and
  it is still refused here.
  feature-a-build-a-reduced-compiler-by-selecting-frontends-and-targets }
{$ifndef PXX_NO_NILPY}
procedure PyParseBoolExpr; forward;  { Nil Python boolean layer (defined in pyparser.inc) }
function PyParseLValueAST(idx: Integer; identTokIdx: Integer): Integer; forward;  { the NilPy half of ParseLValueAST, carved out into pyparser.inc — ParseLValueAST dispatches here on PyExprMode }
function PyBuiltinIterBase(ci: Integer): Integer; forward;   { the pylib container class a class over one iterates as (pyparser.inc) }
function PyUClassIsIterable(ci: Integer): Boolean; forward;  { __iter__ OR the old-style __getitem__ sequence protocol; asked by every make-this-iterable site }
function PyBinOpDunderName(tk: TTokenKind): AnsiString; forward;  { raw-token operator -> dunder name; PyInferExprType asks it long before the body below }
procedure PyNarrowIntMinMax; forward;  { an all-int or all-float min/max call, lowered inline (pyparser.inc) }
procedure PyProcCallValueIsNone; forward;  { a Pascal PROCEDURE called in a NilPy expression yields None (pyparser.inc) }
procedure PyParseFactorCore; forward;  { the NilPy half of ParseFactorCore, carved out into pyparser.inc — ParseFactorCore dispatches here on PyExprMode }
function PyMakeNone: Integer; forward;  { the None VALUE (a VT_EMPTY variant) — pyparser.inc }
function PyBuildGeneratorValue(gpi: Integer): Integer; forward;  { a generator CALL in value position becomes a cursor object (pyparser.inc) }
function PyBuildGeneratorValueAt(gpi, recvNode: Integer): Integer; forward;  { ...with the cursor on its `(`, and a generator METHOD's receiver (pyparser.inc) }
function PyFindUClassExact(const nm: AnsiString): Integer; forward;  { the user class spelled exactly nm, or -1 (pyparser.inc) }
function PyProgSym(const name: AnsiString): Integer; forward;  { a name in the Nil Python PROGRAM's own scope, never a unit's (pyparser.inc) }
function PyParseSuite: Integer; forward;  { a Nil Python `: <suite>` block — the frontend tail of a for-in header (pyparser.inc) }
function PyNodeIsCallableValue(n: Integer): Boolean; forward;  { a bound method / lambda / function value — pyparser.inc }
function PyWrapHeapCallableCall(calleeNode, argsHead, n, defCall: Integer): Integer; forward;  { Callable-param call through a heap callable — pyparser.inc }
function PyBareNoneHere: Boolean; forward;  { a `None` with nothing after it that could continue an expression — pyparser.inc }
function PyNoneOperandHere: Boolean; forward;  { a `None` that is an OPERAND of the enclosing operator, whatever follows — pyparser.inc }
function PyMroCopyOf(const nm: AnsiString): AnsiString; forward;   { the class PySubMro copied (pyparser.inc) }
function PySubReadsThrough(const nm: AnsiString; lo: Integer): Boolean; forward;
function PyStoredOnADef(const nm: AnsiString): Boolean; forward;
function PySliceInKeyTuple(i: Integer): Boolean; forward;
function PySubInSubscript(i, lo: Integer): Boolean; forward;
procedure PyParseDirectMethArgs(mpi, node, selfArg, ci, mmi: Integer; const name: AnsiString); forward;
function PyMakeSuperCall(const name: AnsiString): Integer; forward;  { `super().m(args)` as a value (pyparser.inc) }
function PyRecIsCls(rec: Integer; const clsName: AnsiString): Boolean; forward;  { is this rec that pylib class, by identity OR inheritance? (pyparser.inc) }
function PyRecOverridesDunder(rec: Integer; const dunder: AnsiString): Boolean; forward;  { does this rec's own class DECLARE this dunder — an override a container fast-path must not step over? (pyparser.inc) }
function PySubscriptWantsDunder(mci, lbrackIdx: Integer): Boolean; forward;  { does this subscript belong to the class's own __getitem__/__setitem__ rather than to an INHERITED default property? (pyparser.inc) }
procedure PySuperConsumeArgs; forward;  { `super()` / `super(Cls, self)` argument list, either spelling (pyparser.inc) }
function PyDynAttrEverAssigned(const nm: AnsiString): Boolean; forward;  { is `.nm =` written anywhere? (pyparser.inc) }
function PyIndexCoerce(n: Integer): Integer; forward;  { Python __index__: an object used where an integer is required (pyparser.inc) }
function PyIndexNotIntKind(kind: AnsiString; idxNode: Integer): Integer; forward;  { …and the TypeError when it declares none (pyparser.inc) }
function PyIndexSeqKindCi(mci: Integer): AnsiString; forward;
function PyClassWantsIntIndex(ci: Integer): Boolean; forward;  { does a subscript of this class take an INTEGER (a sequence) rather than an object key? (pyparser.inc) }
function PyClsAttrSharedSym(const fname: AnsiString; var needsOvr: Boolean): Integer; forward;  { the one shared class-attribute slot of that name, for a VARIANT receiver (pyparser.inc) }
function PyClsAttrOvrSlot(ci: Integer; const fname: AnsiString): Integer; forward;  { that slot, when the attribute also needs per-instance overrides (pyparser.inc) }
function PyClsAttrOvrGet(baseNode: Integer; const fname: AnsiString; gsym: Integer): Integer; forward;  { instance read of an overridable class attribute: has? get : slot (pyparser.inc) }
function PyParseInputCall: Integer; forward;  { `input([prompt])` -> pyinput / pyinput_p, one builder for both intercepts (pyparser.inc) }
function PyParseFormatCall: Integer; forward; { `format(v[, spec])` -> pyformat_v, one builder for both intercepts (pyparser.inc) }
function PyParsePrint: Integer; forward;      { `print(...)`; a STATEMENT node — expression use wraps it in AN_COMMA (pyparser.inc) }
function PyIsClassNameChainAhead: Boolean; forward;   { CurTok begins `__class__ . __name__` (pyparser.inc) }
function PyIsBareClassRefAhead: Boolean; forward;     { CurTok is a bare `__class__` (pyparser.inc) }
function PyMakeClassRefOf(node: Integer): Integer; forward;  { x.__class__ as a VT_CLASSREF (pyparser.inc) }
function PyMakeClassNameOf(node: Integer): Integer; forward;   { ...consume it and answer pytype_name_v(node) (pyparser.inc) }
function PyMethNameFor(ci: Integer; const mname: AnsiString): AnsiString; forward;  { the name to look up on this class for a Python method spelling — pylib's alias when the class does not declare it as written (pyparser.inc) }
function PyForceVariant(node: Integer): Integer; forward;  { box a value into a variant (pyparser.inc) }
function PyFormatHoleNode(node, at: Integer): Integer; forward;  { a bare f-string hole over an object with __format__ (pyparser.inc) }
function PyMakeDynMethCall(baseNode: Integer; const mname: AnsiString): Integer; forward;  { `recv.m(...)` through the run-time dispatcher; CurTok is the `(` (pyparser.inc) }
function PyBindOwnedOperandInline(n: Integer): Integer; forward;  { a fresh class-result operand bound in place to a hidden local, so it is released (pyparser.inc) }
function PyEvalOnce(node: Integer): Integer; forward;  { bind a value to a hidden temp so it is evaluated once (pyparser.inc) }
function PyRenderCallOwned(procIdx, n: Integer): Integer; forward;  { a renderer call with an owned argument 0 bound and folded (pyparser.inc) }
function PyMakePercentFormat(fmtNode, argsNode: Integer): Integer; forward;  { `str % args` (pyparser.inc) }
procedure PyParseListLiteral; forward; { Nil Python [a, b, c] literal (pyparser.inc) }
function PyParseStrMethod(baseNode: Integer; const mname: AnsiString): Integer; forward; { Nil Python s.upper() etc (pyparser.inc) }
function PyStrMethodOwnsMember(recvTk: TTypeKind; const memb: AnsiString): Boolean; forward; { does NilPy's str surface own this spelling? -- the type-helper dispatch asks (pyparser.inc) }
function PyMakeDynCall(baseNode: Integer): Integer; forward; { Nil Python: call a callable stored in a variant (pyparser.inc) }
function PyClsMethCtorCall(node: Integer): Boolean; forward; { Nil Python: `cls(...)` in a classmethod of a class nothing derives from (pyparser.inc) }
function PyBoxCallableValue(node: Integer): Integer; forward; { Nil Python: box a closure/bound-fn pointer into a callable variant (pyparser.inc) }
function PyMakeCallDunder(baseNode: Integer): Integer; forward; { Nil Python: call a class instance's __call__ (pyparser.inc) }
function PyOwnedArg0NeedsBinding(n: Integer): Boolean; forward; { Nil Python: a receiver nothing owns (pyparser.inc) }
function PyWrapClosureFieldCall(fieldNode, argExpr, defCall: Integer): Integer; forward; { Nil Python: a Callable field may hold a pyeval closure (pyparser.inc) }
function PyMakeBoundMethod(mpi, selfNode: Integer): Integer; forward; { Nil Python: `obj.method` (no call) -> a bound-method value (pyparser.inc) }
procedure PyParseLambdaStub; forward; { Nil Python: lambda -> pyeval closure value (pyparser.inc) }
function PyNestedDefClosureValue(procIdx: Integer): Integer; forward; { Nil Python: nested-def-as-value with live bindings -> closure, or -1 (pyparser.inc) }
function PyIsIdent(const s: AnsiString): Boolean; forward; { (pyparser.inc) }
function PyTokIs(i: Integer; const s: AnsiString): Boolean; forward; { token i spelled exactly so (pyparser.inc) }
function PyMakeVariantGetItem(baseNode, idxNode: Integer): Integer; forward; { Nil Python v[key] on a variant (pyparser.inc) }
function PyMakeObjPtr(baseNode: Integer): Integer; forward; { Nil Python: object as a pointer for the dynattr store (pyparser.inc) }
function PyAugBinTok(k: TTokenKind): TTokenKind; forward; { Nil Python augmented-assign op (pyparser.inc) }
procedure PyNotImplOperands(const mine, theirs: AnsiString; var left, right: Integer); forward;  { box the operands of an operator whose method can answer NotImplemented (pyparser.inc) }
function PyMakePow(ppBase, ppExp: Integer): Integer; forward;  { Nil Python `**` lowering, shared with `**=` (pyparser.inc) }
function PyAugClassDunderNode(lhsNode: Integer; binTk: TTokenKind; rhsNode: Integer): Integer; forward; { Nil Python obj.field += x dunder dispatch (pyparser.inc) }
function PyIsVarGetitemCall(n: Integer): Boolean; forward;
procedure PyParseCmpRight; forward;
function PyZeroArgCtorIsContainer(const nm: AnsiString): Boolean; forward; { Nil Python: zero-arg ctor whose () is an empty literal (pyparser.inc) }
function PyIsZeroArgCtorName(const nm: AnsiString): Boolean; forward; { Nil Python: a builtin type ctor with a zero-argument form (pyparser.inc) }
function PyZeroArgScalarCtor(const nm: AnsiString): Boolean; forward; { Nil Python: str()/int()/float()/bool() with no argument -> that type's zero value (pyparser.inc) } { Nil Python: is this the pyvar_getitem read a non-lvalue receiver builds? (pyparser.inc) }
function PyReboundParamSlotType(bodyStart: Integer; const nm: AnsiString; declTk: TTypeKind): TTypeKind; forward; { Nil Python: the private-slot type a rebound parameter needs, or tyUnknown (pyparser.inc) }
function PyNodeListCi(n: Integer): Integer; forward; { Nil Python: TPyList class index of a node, else -1 (pyparser.inc) }
function PyUnitAliasRootName(const nm: AnsiString): AnsiString; forward;  { the module an import alias names (pasparser_name) }
function PySubIsClass(lo, n: Integer): Boolean; forward;
function PyCallHasStarArgAt(parenTok: Integer): Boolean; forward; { ArgListHasStarUnpack (pasparser_call.inc) asks }
function PyMakeDynAttrGet(baseNode: Integer; const fname: AnsiString): Integer; forward; { Nil Python obj.name dynamic read (pyparser.inc) }
function PyMakeScalarAttrMissingCall(tk: Integer; const attr: AnsiString): Integer; forward; { Nil Python <scalar>.name -> AttributeError raise (pyparser.inc) }
function PyMakeDynAttrSet(baseNode: Integer; const fname: AnsiString; valNode: Integer): Integer; forward; { Nil Python obj.name = v dynamic write (pyparser.inc) }
function PyMakeVariantSetItem(baseNode, idxNode, valNode: Integer): Integer; forward; { Nil Python v[key]=val on a variant (pyparser.inc) }
function PyMakeIdent(symIdx: Integer): Integer; forward; { Nil Python: ident AST node for a symbol (pyparser.inc) }
function PyHiddenName(const stem: AnsiString): AnsiString; forward; { hidden temp name (pyparser.inc) }
function PyMakeSubscriptRead(selfNode, idxArgs, ci, pri: Integer): Integer; forward; { the read half of `d[k] += v` (pyparser.inc) }
function PyCloneArgChain(head: Integer): Integer; forward;
function PyMakeStrIndex(baseNode, idxNode: Integer): Integer; forward; { Nil Python s[i] (pyparser.inc) }
function PyClassOfUnit(const name: AnsiString; u: Integer): Integer; forward;
function PyBuiltinFold(const nm: AnsiString): AnsiString; forward;
function PyUnitBringsClass(const nm: AnsiString; u: Integer): Boolean; forward;
function PySymHidesUnit(const nm: AnsiString): Boolean; forward;
function PyModuleAgain(const nm: AnsiString): Boolean; forward;
function PySubSeq(const s: AnsiString): AnsiString; forward;
function PyFromImportsModule(const nm: AnsiString): Boolean; forward;
function PySubOwnModule(const path: AnsiString; level: Integer): Boolean; forward;
function PyModuleOverSym(const nm: AnsiString; sym: Integer): Boolean; forward; { is `nm.x` the module nm here, not another module's variable? }
function PyImportsHere(const nm: AnsiString): Boolean; forward; { does the file at the cursor say `import nm`? }
function PyQualifyNested(const name: AnsiString): AnsiString; forward; { Nil Python nested-def name lookup (pyparser.inc) }
function PyNestedDefOutranksSym(const name: AnsiString): Boolean; forward; { Nil Python: a nested def shadows a module global (pyparser.inc) }
function PyListRepeatPair(a, b: Integer): Boolean; forward;              { Nil Python `xs * n` (pyparser.inc) }
function PyMakeListRepeat(a, b: Integer): Integer; forward;              { Nil Python `xs * n` (pyparser.inc) }
function PyAugValue(elem, rhs: Integer; binTk: TTokenKind; isPow: Boolean): Integer; forward;   { Nil Python: the value an augmented subscript stores }
function PyAugMulNode(left, right: Integer): Integer; forward;            { Nil Python `x *= n` on a sequence (pyparser.inc) }
function PyBytesRepeatPair(a, b: Integer): Boolean; forward;             { Nil Python `bytes * n` (pyparser.inc) }
function PyMakeBytesRepeat(a, b: Integer): Integer; forward;             { Nil Python `bytes * n` (pyparser.inc) }
function PyNodeIsPyBytes(n: Integer): Boolean; forward;                  { Nil Python: node typed TPyBytes? (pyparser.inc) }
function PyNodeEqLike(n: Integer; const base: AnsiString): Boolean; forward;
function PyNodeIsPyDeque(n: Integer): Boolean; forward;                  { Nil Python: node typed TPyDeque? (pyparser.inc) }
function PyMakeBytesBinCall(const fname: AnsiString; a, b: Integer; retTk: TTypeKind): Integer; forward; { bytes binop helper call (pyparser.inc) }
function PyMakeListBinCall(const fname: AnsiString; a, b: Integer): Integer; forward; { list binop -> TPyList call (pyparser.inc) }
function PyMakeDictBinCall(const fname: AnsiString; a, b: Integer): Integer; forward; { dict binop -> TPyDict call, PEP 584 `|` (pyparser.inc) }
function PyAugListNode(target: Integer; op: TTokenKind; rhs: Integer): Integer; forward;   { `xs += ys` and the set twins, in place (pyparser.inc) }
function PyDictPairFor(left, right: Integer; const direct, reflected: AnsiString): Boolean; forward;   { (pyparser.inc) }
function PyNodeIsListKin(n: Integer): Boolean; forward;                 { ..a list, tuple or set, or of a class over one (pyparser.inc) }
function PyListPairFor(left, right: Integer; const direct, reflected: AnsiString): Boolean; forward;   { (pyparser.inc) }
function PyNodeIsPyDict(n: Integer): Boolean; forward;                   { Nil Python: node typed TPyDict? (pyparser.inc) }
procedure ParsePyUnit(const uname: AnsiString); forward;   { a `.py` MODULE pulled in by an import (pyparser.inc) }
procedure PyEnumLateUses(lo: Integer); forward;   { enumerations used by a library module lexed at its import (pyenum.inc) }
procedure PyLexModuleForClosure(const src, path: AnsiString); forward;   { import-closure lexing: lex a module and, recursively, what it imports; parse nothing (pyparser.inc) }
function PyLexedRangeStart(const path: AnsiString): Integer; forward;    { the token a lexed source file starts at, or -1 (pyparser.inc) }
function PyEndOfGroup(openIdx, limit: Integer): Integer; forward;   { just past the bracket matching openIdx, or limit (pyparser.inc) }
function PyPyRangeAt(idx: Integer; var lo, hi: Integer): Boolean; forward;         { the idx-th Python source range of the token stream (pyparser.inc) }
procedure PyDynNamesSettle; forward;   { are the names read off untyped values callable (pyparser.inc) }
function PyDynAttrStore(asgNode: Integer): Integer; forward;
function PyPyRangeFile(idx: Integer): AnsiString; forward;                       { ...and that range's source file, for a diagnostic (pyparser.inc) }
function PyNameIsImportedModule(const q: AnsiString; lo, hi: Integer): Boolean; forward;   { is q bound by an import statement in [lo, hi) (pyparser.inc) }
{ PyCallMeth1's forward lives in forwards.inc (FPC-seed catch-all, gated on
  PXX_NEED_FORWARDS) — a second one here duplicated it and FPC rejects a
  Function declared Public/Forward twice (regression-fpc-seed-drift-b1976-
  stale). PXX itself needs neither copy (lenient prescan). }
function PyCallMeth2(ci: Integer; const mname: AnsiString;
                     selfNode, arg1, arg2: Integer): Integer; forward;   { two-arg method call (pyparser.inc) }
function PyMakeTupleFrom(firstNode: Integer): Integer; forward;   { build a tuple from an existing first element (pyparser.inc) }
function PyBareGenExprAhead: Boolean; forward;   { bare genexpr as a call arg (pyparser.inc) }
{ a user object with __iter__ handed to a pylib routine that wants a container
  (bug-nilpy-builtins-over-a-user-iterable-answer-empty) — body in pyparser.inc }
function PyFixIterableArgs(procIdx, argsHead, nArgs: Integer): Boolean; forward;
{ a builtin TYPE handed to a callback (Pointer) parameter — body in pyparser.inc }
function PyFixCallableTypeArgs(const nm: AnsiString; argsHead, nArgs: Integer): Boolean; forward;
function PyCoerceCallableArgsIn(procIdx, argsHead: Integer): Boolean; forward;
function PyStarForwardCall(procIdx, listNode, dictNode: Integer): Integer; forward;   { *args/**kwargs forwarding call (pyparser.inc) }
procedure PyEatKwNamed(const nm: AnsiString); forward;   { consume `nm` `=` when the next argument is spelled by that keyword (pyparser.inc) }
procedure PyEatEnumerateStartKw; forward;   { consume `start` `=` in enumerate's second argument — ONE copy for both spellings (pyparser.inc) }
function PyArgListHasStarElem: Boolean; forward;   { is any argument a `*`/`**` ELEMENT, wherever it sits? (pyparser.inc) }
function PyArgListHasStarElemAt(parenTok: Integer): Boolean; forward;   { ...the same question about a KNOWN '(' rather than about TokPos (pyparser.inc) }
function PyPascalStarIdx(pi: Integer): Integer; forward;   { a `{$PYSTAR}`-marked Pascal declaration's *args collector slot, resolved once (pyparser.inc) }
function PyPromoteOverloadByStarAt(ci, mmi, parenTok: Integer; const mname: AnsiString): Integer; forward;   { re-target a METHOD call with a star element onto the same-class `{$PYSTAR}` collector (pyparser.inc) }
function PyPromoteOverloadByStar(ci, mmi: Integer; const mname: AnsiString): Integer; forward;   { ...with CurTok on the '(' (pyparser.inc) }
function PyStarMixedForwardCall(procIdx: Integer): Integer; forward;   { the one generic collector for a forwarded argument list (pyparser.inc) }
function PyNewContainerTemp(const clsName, tag: AnsiString): Integer; forward;   { a hoisted, empty pylib container temp (pyparser.inc) }
{ merge any mapping expression into a hoisted TPyDict. FORWARDED because
  PyStarExpandKwArgs calls it ~2800 lines before its body: pxx resolves
  across the unit and FPC resolves in source order, so the omission
  self-hosts cleanly and breaks the bootstrap seed -- caught only by
  gate.sh's FPC seed canary, never by `make compiler/pascal26`. }
procedure PyHoistDictMergeAny(dstSym, srcNode: Integer); forward;
function PyEatKwSpreadStars(mpi: Integer): Boolean; forward;
function PyReprContainer(n: Integer): Integer; forward;   { repr() of a container node (pyparser.inc) }
function PyMakeTruthy(n: Integer): Integer; forward;   { Nil Python truthiness, shared by bool()/if/not (pyparser.inc) }
{$endif}
function VariantCastToTemp(n: Integer; target: TTypeKind): Integer; forward;   { a typecast of a VARIANT is the CONVERSION, not a reinterpret of the record; defined beside PromoDemoteToInt64 }
function VariantCastToIntfTemp(n, ci: Integer): Integer; forward;               { the INTERFACE twin of the above -- keyed on the rec id, because an interface is tyRecord to a kind test }
function VariantBoxToTemp(n: Integer): Integer; forward;   { the mirror: `Variant(x)` boxes into a tyVariant temp, so the expression has a TYPE without the store punning }
function IsUntypedVarParamSym(symIdx: Integer): Boolean; forward;   { the current routine's untyped var/const/out parameter (pasparser_stmt.inc): a cast of it reads at the CAST's width }
function TryScalarNamedCast(castTk: TTypeKind; semId, castCap: Integer): Boolean; forward;   { the shared CONSTRUCTION half of a named-type scalar cast: variant box, Explicit overload, ordinal narrow + SEMANTIC IDENTITY (an enum's, or a sized boolean's), float conversion. Declines tyPointer and the string kinds, whose continuation is door-specific }
function ConstEnumCastWidth(const nm: AnsiString; var bytes: Integer; var signed: Boolean): Boolean; forward;   { the enum arm of that door -- pxx has no tyEnum, so TypeIsOrdinal cannot answer for one and the alias arm misses it entirely }
function ConstCastWidth(const nm: AnsiString; var bytes: Integer; var signed: Boolean): Boolean; forward;   { the ONE const-cast width door: it owns the alias-before-builtin order so a call site cannot invert it }
function TryExplicitOpCast(n: Integer; castTk: TTypeKind; castCap: Integer): Integer; forward;   { `operator Explicit` on a record/class operand is the conversion CALL, not a reinterpret; shared by both name doors }
function FloatCastToTemp(n: Integer; castTk: TTypeKind): Integer; forward;   { a cast to a FLOAT type is a conversion through a hidden temp, not a reinterpret; shared by the alias door and the builtin-name door }
function PromoDemoteToInt64(n: Integer): Integer; forward;
function IRRecUnaryOpCall(recId, opKind, addr: Integer): Integer; forward;   { a one-operand management operator (AddRef/Finalize) called on the record at an address; defined beside IRRecCopyOpCall, below the by-value-argument and post-call-flush sites that use it }
function RecordHasFinalizeOp(recId: Integer): Boolean; forward;   { does this record declare `class operator Finalize`; the by-value argument temp must be QUEUED on exactly the condition the post-call flush later acts on }   { promo -> machine int for a value CAST; defined beside PromoWidenToDouble, below its three call sites (FPC is strict about declaration order, pxx is not — bug-a-fpc-seed-drift-emitasmx64-forward) }
function ArgTempTakesManagementOps(cpi, pathIdx: Integer; byValueCopy: Boolean): Boolean; forward;   { is this argument temp a BY-VALUE parameter -- the only event fpc runs AddRef/callee-Finalize for -- or merely an address for a const/var parameter given a non-lvalue }
{$ifndef PXX_NO_NILPY}
function PyWidenAug(a, b: TTypeKind): TTypeKind; forward;
function PyAugOperandGroup(n: Integer): Integer; forward;
function PyUnboxVariantForStore(varNode, ci: Integer): Integer; forward;
function PyAugKindGroup(tk: Integer): Integer; forward;
function PyAugFldTok(k: TTokenKind): TTokenKind; forward;
function PyWiden(a, b: TTypeKind): TTypeKind; forward;   { Nil Python numeric-kind widening (pyparser.inc) }
function PyAugMarkedTok(k: TTokenKind): Boolean; forward;   { Nil Python: does this augmented operator get PY_BINOP_AUGMENTED on a variant target? ONE definition, because pasparser_expr.inc's compound-assign arm is a THIRD site for the same rule and a second copy of the set is how the first two drifted (pyparser.inc) }
function PyRawName(off, len: Integer): AnsiString; forward;           { name text from the token pool (pyparser.inc) }                                   { Nil Python None literal node (pyparser.inc) }
function PyNodeIsPyList(n: Integer): Boolean; forward;                   { Nil Python: node typed TPyList? (pyparser.inc) }
function PySubscriptableSuffix(n: Integer): Boolean; forward; { Nil Python: may `[` follow this non-lvalue? (pyparser.inc) }
function PyDynAttrSuffix(n: Integer): Boolean; forward; { Nil Python: may `.attr` follow this non-lvalue, dispatched at run time? (pyparser.inc) }
function PyParseFactorPrefix: Boolean; forward; { Nil Python: type()/super()/lambda at the head of ParseFactor (pyparser.inc) }
function PyParseFactorForm(var stop: Boolean): Boolean; forward; { Nil Python: the FACTOR forms ParseFactorCore is the else of (pyparser.inc) }
procedure PyStrCallResultSuffix(var node: Integer; var tk: TTypeKind); forward; { Nil Python `f()[i]` / `f()[a:b]` on a str-returning CALL (pyparser.inc) }
function PyMakeSuffixIndex(baseNode, idxNode: Integer): Integer; forward; { Nil Python x[i] on a non-lvalue (pyparser.inc) }
procedure PyBoolSubscript; forward;
function PyMetaNamed(const w: AnsiString): Boolean; forward;
function PyParseSubscriptKey: Integer; forward;
function PyNotSubscriptableNode(ci: Integer): Integer; forward; { Nil Python: run-time TypeError for a class with no __getitem__ (pyparser.inc) }
function PyClassErrCallNode(const procName: AnsiString; ci: Integer): Integer; forward; { Nil Python: a run-time error call naming the class (pyparser.inc) }
function PyClassStrNode(node, argCi: Integer): Integer; forward; { Nil Python: __str__/__repr__ else an Exception's .msg (pyparser.inc) }
function PyIsSliceBase(n: Integer): Boolean; forward;
function PySliceBracketAt(i: Integer): Boolean; forward; { Nil Python: is the bracket group at i a SLICE? (pyparser.inc) }
function PyParseSliceTail(baseNode, loNode: Integer): Integer; forward; { Nil Python x[a:b], from the ':' (pyparser.inc) }
function PyIterArgAsList(n: Integer): Integer; forward; { Nil Python: explode a str arg to an iterable builtin (pyparser.inc) }
function PyShellForDefTok(const nm: AnsiString; tok: Integer): Integer; forward; { Nil Python: the def-shell registered at this `def` token (pyparser.inc) }
function PyIsIntBaseTk(tk: TTypeKind): Boolean; forward; { Nil Python: is this an int base for .to_bytes? (pyparser.inc) }
function PyParseToBytes(baseNode: Integer): Integer; forward; { Nil Python <int>.to_bytes(...) intrinsic (pyparser.inc) }
function PyParseIntMethod(baseNode: Integer; const nm: AnsiString): Integer; forward; { Nil Python intercepted int method (pyparser.inc) }
function PyParseFloatMethod(baseNode: Integer; const nm: AnsiString; asInt: Boolean): Integer; forward; { Nil Python intercepted float method (pyparser.inc) }
function PyIsFloatMethodName(const nm: AnsiString): Boolean; forward; { Nil Python: is_integer/hex/as_integer_ratio/conjugate (pyparser.inc) }
function PyIsFloatBaseTk(tk: TTypeKind): Boolean; forward; { Nil Python: a STATICALLY float receiver (pyparser.inc) }
function PyIsFloatMethodBaseTk(tk: TTypeKind; const nm: AnsiString): Boolean; forward; { ...plus int for the three names it shares }
function PyIsIntFloatSharedMethodName(const nm: AnsiString): Boolean; forward; { is_integer / as_integer_ratio / conjugate }
function PyParseFromBytes: Integer; forward; { Nil Python int.from_bytes(...) intrinsic (pyparser.inc) }
function PyIsFromBytesAhead: Boolean; forward; { Nil Python: at `int.from_bytes(`? (pyparser.inc) }
function PyAttrFieldIdx(recvNode: Integer; const attr: AnsiString): Integer; forward; { Nil Python hasattr/getattr field lookup (pyparser.inc) }
function PyMakeDynAttrSetByExpr(recvNode, nameNode, valNode: Integer): Integer; forward; { Nil Python setattr with a computed name (pyparser.inc) }
function PyExcFoldLit(const t: AnsiString): Integer; forward; { a Nil Python string literal node (pyparser.inc) }
{ getattr(o, "p") where p is a PROPERTY — the read `o.p` builds (pyparser.inc) }
function PyMakePropRead(recvNode: Integer; const attr: AnsiString): Integer; forward;
function PyAttrExists(recvNode: Integer; const attr: AnsiString): Boolean; forward; { Nil Python hasattr: field OR method OR str/int method (pyparser.inc) }
function PyHasAttrAnsweredBy(ci: Integer; const attr: AnsiString): Boolean; forward; { Nil Python: does class ci answer this Python attr name — field/property/method under either spelling (pyparser.inc) }
function PyHasAttrRuntimeChain(recvNode: Integer; const attr: AnsiString): Integer; forward; { Nil Python hasattr over a VARIANT receiver: run-time class + scalar-tag tests (pyparser.inc) }
function PyParseAttrName: AnsiString; forward; { Nil Python: the literal attr name in hasattr/getattr (pyparser.inc) }
function PyMakeDynAttrByExpr(recvNode, nameNode, dfltNode: Integer; wantHas: Boolean): Integer; forward; { ...and the COMPUTED-name form, resolved at run time (pyparser.inc) }
function PyTrueDivInts(left, right: Integer): Integer; forward;
function PyTupleParenAhead: Boolean; forward; { Nil Python: is this '(' a tuple? (pyparser.inc) }
procedure PyParseListLiteralT(opener, closer: TTokenKind; dedup: Boolean); forward; { Nil Python list/tuple literal (pyparser.inc) }
function PyMarkAsSeqKind(node: Integer; const marker: AnsiString): Integer; forward; { Nil Python: stamp a TPyList-producing node as list/tuple/set/frozenset (pyparser.inc) }
function PyIsListCompAhead: Boolean; forward; { Nil Python: is `[ ... for ... ]` a comprehension? (pyparser.inc) }
function PyParseCompExprValue(bracketed: Boolean): Integer; forward;
function PyIsParenCompAhead: Boolean; forward;      { `(x for x in xs)` (pyparser.inc) }
function PyNextOverListAhead: Boolean; forward;     { is `next(...)`'s argument a sequence? (pyparser.inc) }
function PyParseParenComp: Integer; forward;
function PyMakeZip(aNode, bNode, cNode, dNode: Integer): Integer; forward;   { `zip(a, b[, c[, d]])` as a value; -1 for an absent stream (pyparser.inc) }
function PyMakeZipN(listNode: Integer): Integer; forward;                    { `zip(*rows)` / zip past four — over a LIST of iterables (pyparser.inc) }
function PyZipStarOperand(node: Integer): Integer; forward;                  { the star operand of `zip(*rows)` as a TPyList (pyparser.inc) }
function PyStarIterableNode(listNode: Integer): Integer; forward;            { `max(*xs)`: the iterable to compare — the one element's contents, or the list (pyparser.inc) }
function PyZipTailList(a, b, c, d: Integer): Integer; forward;               { four parsed zip operands plus the rest, as a TPyList temp (pyparser.inc) }
function PyStarIsIterableForm(const nm: AnsiString): Boolean; forward;       { `max(*xs)` means max(xs) — the two names that is true of (pyparser.inc) }
function PyIsSetCompAhead: Boolean; forward;    { set comprehension (pyparser.inc) }
function PyParseSetComp: Integer; forward;
function PyParseClassMethodCall(baseNode, ci: Integer; const mname: AnsiString): Integer; forward; { `Cls().m(...)` (pyparser.inc) } { Nil Python expression-position comprehension (pyparser.inc) }
function PyNameBoundAsVarHere(const name: AnsiString): Boolean; forward;
function PyIsSysStreamAhead: Boolean; forward; { Nil Python: at `sys.stdout`/`sys.stderr`? (pyparser.inc) }
function PyStdlibCallAhead(var pname: AnsiString; var nTok: Integer): Boolean; forward; { Nil Python: at a mapped os./sys. call? (pyparser.inc) }
function PyUnboundStrMethodValue: Integer; forward; { Nil Python: `str.lower` as an unbound-method VALUE (pyparser.inc) }
function PyParseStarredList: Integer; forward;
function PyKwTakeArg(var last: Integer; value: Integer; tk: TTypeKind): Integer; forward;
function PyParseStdlibCall(const pname: AnsiString; nTok: Integer): Integer; forward; { Nil Python os./sys. call -> pylib shim (pyparser.inc) }
function PyParseVariadicMinMax(const nm: AnsiString): Integer; forward; { Nil Python min/max at 3+ args (pyparser.inc) }
function PyParseRangeList: Integer; forward;      { Nil Python: list(range(...)) materialised (pyparser.inc) }
function PyAnyProcWithArity(const nm: AnsiString; n: Integer): Boolean; forward; { any routine of this name with exactly n params (pyparser.inc) }
function PyParseSysStream: Integer; forward; { Nil Python sys.stdout/sys.stderr -> its fd (pyparser.inc) }
function PyIsIntMethodBaseTk(tk: TTypeKind; const nm: AnsiString): Boolean; forward; { Nil Python: may an int method claim this receiver? (pyparser.inc) }
function PyIsIntMethodName(const nm: AnsiString): Boolean; forward; { Nil Python: an intercepted int method name? (pyparser.inc) }
function PyIsIntMethodSuffixAhead: Boolean; forward; { Nil Python: at an intercepted int-method suffix? (pyparser.inc) }
function PyParseVariantMethod(baseNode: Integer; const mname: AnsiString): Integer; forward; { Nil Python obj.meth() on a VARIANT receiver (pyparser.inc) }
function PyMakeFuncValue: Integer; forward; { Nil Python bare def NAME as a value (pyparser.inc) }

{ Does proc pi declare any parameter with a DEFAULT? What decides whether a
  callable value has to carry a signature record rather than a bare code
  address -- see the call site in ParseFactorCore. }
function PyProcHasDefaultParam(pi: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (pi < 0) or (pi >= ProcCount) then Exit;
  for k := 0 to Procs[pi].ParamCount - 1 do
    if (k < MAX_PROC_PARAMS) and ProcParamHasDefault[pi * MAX_PROC_PARAMS + k] then
    begin
      Result := True;
      Exit;
    end;
end;
function PyTokenIsName(idx: Integer; const nm: AnsiString): Boolean; forward;
function PyMakeFuncValueFor(pi: Integer; const nm: AnsiString): Integer; forward; { the same pair for a KNOWN proc (pyparser.inc) }
function PyFindVariantParamOverload(const nm: AnsiString; wantArity, ofPi: Integer): Integer; forward; { Nil Python: same-arity all-Variant-param overload of nm, IN ofPi's OWN UNIT (pyparser.inc) }
function PyGetOrMakeCallableWrapper(realPi: Integer): Integer; forward; { Nil Python: Variant-ABI wrapper around realPi, cached by name (pyparser.inc) }
function PyMakeCallablePtrArg(node: Integer; const what: AnsiString): Integer; forward; { Nil Python: a callable VALUE heading for a Pointer parameter (pyparser.inc) }
function PyMcNamedTwice(const nm: AnsiString): Boolean; forward;
function PyClsAttrRedeclaredInChain(const clsName, attrName: AnsiString): Boolean; forward;
function PyClsAttrNamedTwice(const attrName: AnsiString): Boolean; forward;
function PyClsAttrRedeclaredCi(ci: Integer; const nm: AnsiString): Boolean; forward; { Nil Python: is this class attribute redeclared down the chain? (pyparser.inc) }
function PyMakeClsAttrInstGet(baseNode: Integer; const fname: AnsiString): Integer; forward; { Nil Python: read it off the RECEIVER's runtime class (pyparser.inc) }
function PyHoistPark: Integer; forward; { Nil Python: take the hoist queue away for a TRIAL parse (pyparser.inc) }
procedure PyHoistRestore(saved: Integer); forward; { Nil Python: put a parked queue back, dropping the trial's (pyparser.inc) }
procedure PyHoistMerge(saved, trial: Integer); forward; { Nil Python: re-queue a parked trial parse's hoists (pyparser.inc) }
function PyScalarWrappableRetType(tk: TTypeKind): Boolean; forward; { Nil Python: is tk a genuine scalar/string result worth wrapping (pyparser.inc) }
function PyMakeVariantField(baseNode: Integer; const fname: AnsiString; var tk: TTypeKind; var recName: Integer): Integer; forward; { Nil Python obj.field on a VARIANT receiver (pyparser.inc) }
function PyMakeVariantPropRecv(baseNode: Integer; const pname: AnsiString; var ci: Integer; forStore: Boolean; var ambig: Boolean): Integer; forward; { Nil Python obj.PROPERTY on a VARIANT receiver: the unboxed class-cast receiver (pyparser.inc) }
function PyKwArgIndex(mpi, firstParam: Integer): Integer; forward; { Nil Python `name=expr` call argument (pyparser.inc) }
function PyProcParamNamedFrom(mpi: Integer; const nm: AnsiString; firstParam: Integer): Boolean; forward;   { does this proc declare a parameter of that name? — used by the stdlib-call table's keyword refusal (pyparser.inc) }
function PyKwDictArgNode(mpi: Integer): Integer; forward; { Nil Python: `dict(a=1)` / `d.update(a=1)` keywords are KEYS (pyparser.inc) }
function PyKeywordsAreKeys(mpi: Integer): Boolean; forward; { Nil Python: is this the dict()/update() callee? (pyparser.inc) }
function PyDictKwArgsAhead: Boolean; forward; { Nil Python: at `name=` or `**expr` in an argument list? (pyparser.inc) }
function PyBuildKeywordDictHere: Integer; forward; { Nil Python: the dict `a=1, **e` describes, seeding it with a leading positional mapping when there is one (pyparser.inc) }
function PyKwDictArgsHere(mpi: Integer): Boolean; forward; { Nil Python: this callee's keywords are dict KEYS and a keyword run is in this argument list (pyparser.inc) }
function PyMinMaxDefaultAhead: Boolean; forward; { Nil Python: is there a `default=` keyword in this min/max call? (pyparser.inc) }
function PyBuiltinTypeCode(const nm: AnsiString): Integer; forward; { Nil Python: PYBT_* code for a builtin type NAME, else 0 (pyparser.inc) }
function PyMakeBuiltinTypeValue(code: Integer): Integer; forward; { Nil Python: a builtin type in VALUE position, as pybtype(code) (pyparser.inc) }
function PyDictKwOverloadAhead(ci: Integer; const name: AnsiString; starOnly: Boolean): Integer; forward; { Nil Python: the TPyDict.update arm a keywords-are-KEYS run resolves to; starOnly restricts it to the `**e` half, which is the half no dynamic call shape can carry (pyparser.inc) }
function PyKwNamesTokPos: Integer; forward; { Nil Python: '(' token index of the call at the current parse position, or -1 (pyparser.inc) }
function PyPromoteOverloadByKwAt(ci, mmi, parenTok: Integer; const mname: AnsiString): Integer; forward; { Nil Python: pick the UMeth overload a keyword argument names (pyparser.inc) }
function PyPromoteProcOverloadByKwAt(procIdx, firstParam, parenTok: Integer): Integer; forward; { Nil Python: pick the Procs[] overload a keyword argument names (pyparser.inc) }
procedure PyBindKwArgs(mpi: Integer; var argsHead, lastArg, nArgs: Integer); forward; { Nil Python keyword-argument reorder (pyparser.inc) }
procedure PyPackStarArgs(mpi: Integer; var argsHead, lastArg, nArgs: Integer;
                         selfSlots: Integer); forward; { Nil Python `*args`/`**kwargs` call-site packing (pyparser.inc) }
procedure PyParseStarMethodArgs(mpi, mcallNode: Integer; var mlastArg, mai: Integer); forward; { Nil Python varargs METHOD call (pyparser.inc) }
function PyStarArgAhead: Boolean; forward; { Nil Python: a `*expr` unpack left in this argument list (pyparser.inc) }
function PyTakeKwTailWithMapping(mpi, firstSlot: Integer; var headArg, lastArg: Integer): Boolean; forward; { `*xs` / `**d` argument tail (pyparser.inc) }
procedure PyStarUnpackMethodArgs(mpi, mcallNode: Integer; var mlastArg, mai: Integer); forward; { Nil Python `obj.m(*xs)` call-site unpack (pyparser.inc) }
procedure PyStarUnpackProcArgs(procIdx: Integer; var argsHead, lastArg, nArgs: Integer); forward; { Nil Python `f(1, *xs)` call-site unpack (pyparser.inc) }
function PyImportedThrough(const nm: AnsiString; unitIdx, srcUnit, depth: Integer): Boolean; forward;
function PyNcOpenOf(i: Integer): Integer; forward;
procedure PySubPropsOverFields(lo: Integer); forward;
function PyEnumRow(const nm: AnsiString; lo, hi, depth: Integer): Integer; forward;
function PySubForeignUnit(const nm: AnsiString): Boolean; forward;
function PyModuleNowhere(const nm: AnsiString; dotted: Boolean): Boolean; forward;
function PySubAtTop(i, lo: Integer): Boolean; forward;
function PySuperBadKw(const name: AnsiString): AnsiString; forward;
function PyIsSetCall: Boolean; forward;   { Nil Python `set(...)` builtin, user definition permitting (pyparser.inc) }
function PyParseEmptySet: Integer; forward; { Nil Python set() / set(iterable) (pyparser.inc) }

procedure PyParseArgValue; forward;   { the Python half of ParseArgExpr (pyparser.inc) }
{$endif}
procedure ParseArgExpr;
{ A call ARGUMENT under NilPy must be parsed by the Python precedence chain
  (or < and < not < comparison, and `in`/`is` with Python's meaning), not by
  the shared ParseExpr, which implements Pascal's -- where and/or bind TIGHTER
  than comparison and `in` is set membership. Without this `show(a in d)` and
  `show(x > 1 and y > 1)` were parse errors while the identical expressions
  worked in a statement, and every f-string hole is a call argument
  (bug-a-nilpy-and-or-in-unavailable-in-call-arguments).

  Same delegation PyParseListLiteral / PyParseStrMethod already use: the shared
  parser knows WHERE an expression is legal, pyparser.inc decides what it
  MEANS.

  A BARE generator expression — `f(x*2 for x in xs)` — is diverted HERE, which
  is the one place every call argument passes through. It must happen before
  the element expression is parsed, because that expression names the loop
  variable, which is not in scope until the `for`. The diversion used to sit at
  the ordinary-call argument loop and at the str-method path, so the same
  argument parsed one way for `sum(x for x in xs)` and failed with "undefined
  variable (x)" for `obj.take(x for x in xs)` and `f.writelines(s for s in xs)`
  — one construct, N argument loops, which is the shape
  devdocs/dev/normalise-dont-special-case.md is about
  (bug-nilpy-bare-genexpr-as-a-method-argument-does-not-parse). The ordinary
  site's own check is now redundant and harmless: it fires first and does the
  same thing. }
var delphiProcArg: Integer;
begin
  { A DELPHI BARE ROUTINE NAME as a whole argument -- `s.Run(MyCompare)` -- is
    diverted here for exactly the reason the bare genexpr below is, and the
    two are the same bug twice.

    It used to be tried only at the FREE-call argument loops
    (pasparser_expr.inc, pasparser_stmt.inc), so `FreeRun(MyCompare)` compiled
    and `s.Run(MyCompare)` answered `undefined variable (MyCompare)` -- the
    name never became a value at all on the method path. Measured against
    fpc 3.2.2 -Mdelphi, which accepts both, along with `v := MyCompare`,
    `FreeRun(@MyCompare)` and `s.Run(@MyCompare)`: five spellings, and the
    bare method one was the only cell that differed.

    There are SEVEN parameter-driven argument loops that reach an argument
    expression (two in pasparser_call.inc, four in pasparser_lval.inc, three
    in pasparser_expr.inc, counting the speculative probe), and five of them
    funnel through here. Adding the attempt to each was the alternative and it
    is the shape normalise-dont-special-case.md is about -- the loop nobody
    remembers is the one that stays broken, which is how this construct got
    here in the first place. The free sites' own calls are now redundant and
    harmless: they fire first and do the same thing, exactly as the genexpr
    note below says of its own site.

    Guarded to nothing outside its construct: TryDelphiBareProcArg exits
    unless DelphiMode is on, the token is an identifier that is NOT a variable
    but IS a routine, and the very next token closes or separates the argument
    -- so NilPy's 56 callers and every non-Delphi Pascal call reach it and
    return -1 without looking further.
    bug-p-a-bare-routine-name-is-refused-as-a-method-argument }
  delphiProcArg := TryDelphiBareProcArg;
  if delphiProcArg >= 0 then
  begin
    CurASTNode := delphiProcArg;
    Exit;
  end;
{$ifdef PXX_NO_NILPY}
  { No NilPy frontend: PyExprMode can never be True, so the hook IS ParseExpr.
    Spelled out rather than left to dead-code elimination, because the two
    branches it drops are the only references the shared parser makes to
    pyparser.inc's expression chain. }
  ParseExpr;
{$else}
  if PyExprMode then PyParseArgValue else ParseExpr;
{$endif}
end;

{ ---- a FRONTEND HOOK, and the pattern the region carve uses ---------------
  The shared Pascal parser selects the arm; the frontend owns the body. The
  selecting condition stays at the call site because it names nothing
  frontend-specific (PyExprMode is a plain flag in defs.inc), so only this
  trampoline has to know that pyparser.inc may be absent.

  Six NilPy references in pasparser_lval.inc became zero for six lines here,
  which is the ratio that decides whether the carve is worth doing at all: a
  hook PER SYMBOL would be the 176-stub answer wearing a different hat, and a
  hook per REGION is not.
  refactor-a-carve-the-nilpy-arms-out-of-the-shared-pascal-argument-loops }
function FrontendFactorPrefix: Boolean;
begin
{$ifdef PXX_NO_NILPY}
  FrontendFactorPrefix := False;
{$else}
  FrontendFactorPrefix := PyParseFactorPrefix;
{$endif}
end;

function FrontendFactorForm(var stop: Boolean): Boolean;
begin
  stop := False;
{$ifdef PXX_NO_NILPY}
  FrontendFactorForm := False;
{$else}
  FrontendFactorForm := PyParseFactorForm(stop);
{$endif}
end;

{ At a stdlib member the frontend MODELS as a value — `sys.stderr`, `sys.argv`
  — which names no symbol and no unit (a deferred stdlib import never becomes
  one), so the shared by-ref argument predicate cannot tell it from an
  undefined lvalue. Same region hook as the two above. }
function FrontendStdlibValueAhead: Boolean;
begin
{$ifdef PXX_NO_NILPY}
  FrontendStdlibValueAhead := False;
{$else}
  FrontendStdlibValueAhead := PyIsSysStreamAhead;
{$endif}
end;

procedure FrontendStrCallResultSuffix(var node: Integer; var tk: TTypeKind);
begin
{$ifdef PXX_NO_NILPY}
  Error('internal: a NilPy subscript arm was reached in a build without the NilPy frontend');
{$else}
  PyStrCallResultSuffix(node, tk);
{$endif}
end;

{ Types a NilPy str method may be called ON. tyChar is included because Python
  has NO character type: the shared lexer types a one-character literal like
  "b" (and `s[0]`) as tyChar, but to Python that is a str of length 1, so
  `"b".upper()` and `s[0].isspace()` must work. The pylib functions take
  AnsiString and the ordinary char->string conversion covers the argument. }
function PyIsStrBaseTk(tk: TTypeKind): Boolean;
begin
  PyIsStrBaseTk := (tk = tyString) or (tk = tyAnsiString) or (tk = tyChar);
end;
{$ifndef PXX_NO_NILPY}
procedure PyParseSetLiteral; forward;  { Nil Python {a, b} literal (pyparser.inc) }
function PyClassCreateExpr: Integer; forward; { Nil Python ClassName(args) ctor (pyparser.inc) }
function PyIsExactCtorName(const nm: AnsiString): Boolean; forward; { Nil Python: `Name(` is a ctor only on an EXACT-case class match (pyparser.inc) }
function PyIsClassTypeExact(const nm: AnsiString): Boolean; forward; { Nil Python: is this name a class, matched EXACTLY (Python is case-sensitive)? (pyparser.inc) }
function PyBuiltinBaseCi(const nm: AnsiString): Integer; forward; { Nil Python: the pylib class a BUILTIN type name (list/dict/set/bytes) stands for, or -1 (pyparser.inc) }
function PyIsDictCompAhead: Boolean; forward; { Nil Python dict comprehension lookahead (pyparser.inc) }
function PyParseDictCompExprValue: Integer; forward; { Nil Python dict comp in expression position (pyparser.inc) }
function PyCallableValueArity(pi: Integer): Integer; forward; { Nil Python: the arity a CALLABLE VALUE of this proc is invoked with — full ParamCount for a NilPy def, required arity for a Pascal builtin (pyparser.inc) }
function PyBuiltinValueHelperAhead: Boolean; forward; { Nil Python: is the token a name-keyed intrinsic (abs/ord/chr/...) taken as a VALUE? (pyparser.inc) }
function PyBuiltinIntrinsicValue: Integer; forward; { Nil Python: that intrinsic AS a callable value, or -1 consuming nothing (pyparser.inc) }

{$endif}
function PyStdProvidesMember(const dottedRoot, member: AnsiString): Boolean; forward; { star-import fallback in PyStdAliasLookup (pyparser.inc) }

{ The default an omitted argument of a VIRTUAL NilPy method call takes, chosen
  per the receiver's run-time class when an override declares its own; -1 when
  the static callee's default is the answer (always, without NilPy). Asked by
  the shared FillDefaultArgs, so every method-call spelling gets one rule.
  bug-n-an-overrides-own-default-is-ignored-when-dispatched-through-the-base }
{$ifndef PXX_NO_NILPY}
function PyOverrideAwareDefault(recv, mpi, k: Integer): Integer; forward; { (pyparser.inc) }
{$endif}
function FrontendOverrideAwareDefault(recv, mpi, k: Integer): Integer;
begin
{$ifdef PXX_NO_NILPY}
  FrontendOverrideAwareDefault := -1;
{$else}
  FrontendOverrideAwareDefault := PyOverrideAwareDefault(recv, mpi, k);
{$endif}
end;
function PyLambdaSpan(i: Integer; const nm: AnsiString; var takes: Boolean): Integer; forward;   { Nil Python: the end of the lambda at token i, and whether it has nm as a parameter }
function PyLambdaIsSortKey(i: Integer): Boolean; forward;
function PyRangeUsesName(lo, hi: Integer; const nm: AnsiString): Boolean; forward;
function PyPromoteCellSym(si, seq: Integer): Integer; forward;   { Nil Python: make a local a frame cell }
function PyMakeBoolLit(v: Boolean): Integer; forward;
function PySubModuleThere(const nm: AnsiString): Boolean; forward;
function PyDcFlagged(ci: Integer; const names: AnsiString): AnsiString; forward;
function PySubOwnImports(lo: Integer): Boolean; forward;
function PySubSourceOf(const path: AnsiString): AnsiString; forward;
function PyLateHas(const t, nm: AnsiString): Boolean; forward;
function PyClsUnread(ci: Integer): Boolean; forward;
procedure PxxListDir(const dir: AnsiString); forward;  { elfwriter.inc }
function PySubReexport(const t, nm: AnsiString; var org: AnsiString): AnsiString; forward;
function PySubNonlocalOf(f: Integer; const w: AnsiString): Boolean; forward;
function PyNcLineOf(k: Integer): Integer; forward;
function PySubIsFor(i: Integer): Boolean; forward;
function PyAnyIndexDunder: Boolean; forward;
function PyFloatCoerce(n: Integer): Integer; forward;
function PySubDefOf(i, lo: Integer): Integer; forward;   { pysub.inc: the def around a token }
function PyNameBoundNowhere(k: Integer): Boolean; forward;
function PyModuleSaysElsewhere(const qual, nm: AnsiString): Boolean; forward;
function PySubInClassBody(i, lo: Integer): Boolean; forward;
function PyDequeType: Integer; forward;   { collections.deque as a value }
function PySubTopLine(lo: Integer): Integer; forward;
procedure PySubInsertTop(at, lo: Integer; const b: TPyTokBuf); forward;
function PyHaInline(j: Integer): Boolean; forward;
function PyCleanDoc(const s: AnsiString): AnsiString; forward;
function PyDocOf(n: Integer): AnsiString; forward;
function PyProgramReadsHdr: Boolean; forward;   { rtti_emit.inc }
function PySubClose(i: Integer): Integer; forward;
function PySubDefAround(i, lo: Integer): Integer; forward;
function PyOwnModOf(j: Integer): Integer; forward;
function PySubHasParam(f: Integer; const nm: AnsiString): Boolean; forward;
procedure PySubSnippet(const text: AnsiString; line: Integer; var v: TPyTokBuf); forward;
function PySubOpParams(const w: AnsiString): AnsiString; forward;
function PySubOpNone(const cn, w: AnsiString): AnsiString; forward;
function PySubChainDef(c: Integer; const nm: AnsiString; lo, depth: Integer; var foreign: Boolean): Boolean; forward;
function PyNameIsAClass(const nm: AnsiString): Boolean; forward;
function PyInferExprType(startIdx, endIdx: Integer): TTypeKind; forward;
function PySubTop(i, stop: Integer; k: TTokenKind; const w: AnsiString): Integer; forward;
function PySubTopDef(lo, n: Integer): Integer; forward;
function PySubIsCollBase(const nm: AnsiString): Boolean; forward;
function PySubBoundIn(k, m: Integer; const w: AnsiString): Boolean; forward;
function PyLambdaColon(i: Integer): Integer; forward;
function PyDefDeclaresGlobal(const nm: AnsiString): Boolean; forward;
function ElfRtFileExists(const path: AnsiString): Boolean; forward;   { real body in elfreader.inc }
function PyImportRootHasNoBackingUnit(const root: AnsiString): Boolean; forward;
procedure PyNoteHdr(pi, defTok: Integer); forward;
function PyHdrTokText(i: Integer): AnsiString; forward;
function PyMaybeBytes(defTok, bodyAt, at: Integer; const nm, meth: AnsiString): Boolean; forward;
function PyDefAtHasYield(defTok: Integer): Boolean; forward;
function PyAssignsHere(i: Integer): Boolean; forward;
function PyNoSubscriptTk(tk: TTypeKind): Boolean; forward;
function PyUnboundOverloadAhead(ci: Integer; const name: AnsiString): Integer; forward;
function PySuperPlainCall(ci, symIdx: Integer; const name: AnsiString): Integer; forward;
function PySuperOverload(ci, mmi: Integer): Integer; forward;
function PyItemAugAdd(base, idx, rd, rhs: Integer; dyn: Boolean): Integer; forward;
function PyIsIterValue(n: Integer): Boolean; forward;
function PyUnderscoredConst(const nm: AnsiString): Boolean; forward;
function PyClassHidesUnit(const nm: AnsiString): Boolean; forward;
procedure PyAliasStrConst(const cname, alias: AnsiString); forward;
function PyParseTry: Integer; forward;
function PyNonlocalCellTk(bodyStart: Integer; const nm: AnsiString; tk: TTypeKind): TTypeKind; forward;
function PyLexedRangeEnd(startTok: Integer): Integer; forward;
function PyClassKinUsedAsValue(ci: Integer): Boolean; forward;
function PyOwnSame(a, b: Integer): Boolean; forward;
function PySubImportSpot(lo: Integer): Integer; forward;
function PySubLineEnd(i: Integer): Integer; forward;
function PyUMethOwner(ci, mmi: Integer): Integer; forward;
function PySubSplitWord(const m, nm: AnsiString): Boolean; forward;
procedure PySubSpellNames(p, lo: Integer); forward;
function PySubClassAt(const nm: AnsiString; lo: Integer): Integer; forward;
function PyMixBodyUsesSuper(bci: Integer): Boolean; forward;
function PySubTypingHead(const w: AnsiString): Boolean; forward;
function PySubOwnDef(c: Integer; const nm: AnsiString; lo: Integer): Integer; forward;
function PySubDecorated(i, lo: Integer): Integer; forward;
function PySubUnpacks(k: Integer; const nm: AnsiString): Boolean; forward;
function PyIsBaseSomewhere(const nm: AnsiString): Boolean; forward;
procedure PyShareRewrite(node: Integer); forward;
function PyLateSource(const dotted: AnsiString): AnsiString; forward;
procedure PyLateWaitFor(k: Integer); forward;
const PY_ABC_NAMES = ':Sequence:MutableSequence:Mapping:MutableMapping:Set:MutableSet:Hashable:Iterable:Iterator:Container:Sized:' +
             'Collection:Callable:Reversible:Generator:Number:Real:Integral:Complex:Rational:ByteString:Awaitable:Coroutine:' +
             'AsyncIterable:AsyncIterator:AsyncGenerator:';
function PySubFindModule(const path: AnsiString; level: Integer): Boolean; forward;
function PySubModuleNames(var vars: AnsiString): AnsiString; forward;
function PySubOpenBefore(k, a: Integer): Integer; forward;
procedure PyReadIntNames; forward;
function PyInGlobalStmt(const nm: AnsiString): Boolean; forward;
