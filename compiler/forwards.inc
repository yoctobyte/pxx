{ SPDX-License-Identifier: MPL-2.0 }
{ FPC-seed / strict-mode forward declarations.

  FPC compiles single-pass: a call resolves only if a routine header sits ABOVE
  it in the linear (post-{$include}) text. PXX prescans every top-level header
  first, so it never needs these. This file supplies the forwards FPC (and PXX in
  --require-forward mode) requires for helpers whose bodies live in a later .inc.

  Included from compiler.pas only when PXX_NEED_FORWARDS is set (FPC defined, or
  PXX_REQUIRE_FORWARD). Signatures MUST stay byte-identical to the bodies.
  See devdocs/progress/backlog/bug-fpc-seed-helper-ordering-after-lua-c-frontend.md }

function ClassRttiName(ci: Integer): AnsiString; forward;
function TypeSlotSize(tk: TTypeKind): Integer; forward;
function TypeStorageSize(tk: TTypeKind; recId: Integer): Integer; forward;
function NodeArrShape(node: Integer): Boolean; forward;
function PasNarrowShift(node: Integer): Boolean; forward;
function NodePlaneShape(node: Integer; var elemDyn: Integer): Boolean; forward;
function ArrayElemByteSize(base: Integer): Integer; forward;
procedure IREmitDynSetLenZero(sym: Integer); forward;
function AppendDynWalkTail(last, depth, elemTk, elemRec: Integer): Integer; forward;
{ ManagedElemKind asks it ~140 lines above its definition, to answer "is this
  element a promotable int" through the one predicate rather than respelling
  the two kind tests. PXX prescans headers; FPC is single-pass and needs this. }
function TypeIsPromoInt(tk: TTypeKind): Boolean; forward;
function TypeIsInt128(tk: TTypeKind): Boolean; forward;
procedure IRWidenOrdinalFloatBinop(node: Integer; wantTk: TTypeKind); forward;
function RegcallScalarType(tk: TTypeKind): Boolean; forward;
function GenMakeSeq(stmt, next: Integer): Integer; forward;
function RecRunsManagementOps(recId: Integer): Boolean; forward;
function HandleArrayElem(node: Integer; var rec: Integer): Boolean; forward;
function BuildManagedPtrOps(addrNode, recId, cntNode: Integer; isFin: Boolean): Integer; forward;
function PointeeManagementOps(ptrNode: Integer; var recId, cntNode: Integer): Boolean; forward;
function GenMakeIdent(symIdx: Integer; tk: TTypeKind): Integer; forward;
function GenMakeAssign(lhs, rhs: Integer): Integer; forward;
function FinishCompoundAssign(valNode: Integer): Integer; forward;
{$ifndef PXX_NO_CFRONT}function CNodeDecaysToPointer(node: Integer): Boolean; forward;{$endif}
function IRLowerAddress(node: Integer): Integer; forward;
{ TryParseInitValForm's set arm (pasparser_expr.inc) folds a set value through
  it, and the body is in pasparser_decl.inc, which is included later. }
function BakeSetConst: Integer; forward;
function IRNodePointerBase(node: Integer): Boolean; forward;
function IRPointerStride(node: Integer): Integer; forward;
function PtrPointeeArrAi(node: Integer): Integer; forward;
function RoutineMethodRow(pi: Integer): Integer; forward;
{$ifndef PXX_NO_CFRONT}function FindCTypedef(const name: AnsiString): Integer; forward;{$endif}
procedure EnableExceptionRuntime; forward;
function IsASTLValue(node: Integer): Boolean; forward;
procedure EmitOvfCheckX64(uns: Boolean); forward;
{ Helpers added after the original forwards.inc landed, again used above their
  definition (PXX prescans; FPC needs the forward). See the ticket's recurrence. }
function NestStrOff(const s: AnsiString): Integer; forward;
function WrapPCharToString(argNode: Integer): Integer; forward;
function WrapWideCharToUTF8(argNode: Integer): Integer; forward;
function OpConvSrcTkOfNode(n: Integer): Integer; forward;
function MangleSuffix(n: Integer): AnsiString; forward;
function IRAppendCall(procIdx, firstArg, classIdx, tk: Integer): Integer; forward;
function IRWrapChkBounds(value: Integer; lo, hi: Int64): Integer; forward;
{ NilPy frontend helpers used above their definition in pyparser.inc. }
function PyIsPylibContainerCi(ci: Integer): Boolean; forward;
{ Materialises a cursor where a real sequence is needed. Used by `in` and the
  str-method argument path, both of which sit above its definition. }
function PyDrainIfCursor(node: Integer): Integer; forward;
{ "a user class declaring __iter__" — PyDrainIfCursor asks it, and sits above
  its definition. }
function PyNodeIsUserIterable(node: Integer): Boolean; forward;
{ Wraps any iterable node in a cursor — enumerate()/zip() in pasparser_*.inc. }
function PyMakeIterOf(node: Integer): Integer; forward;
{ One-argument call to a plain pylib function; PyMakeIterOf sits above it. }
function PyCallProc1(const pname: AnsiString; argNode: Integer): Integer; forward;
{ Two-operand call to a pylib `_v` helper when either side is a variant;
  the `@` arm in pasparser_expr.inc sits above it. }
function PyBitVariantCall(const fname: AnsiString; left, right: Integer): Integer; forward;
function PyRecIsComplex(recId: Integer): Boolean; forward;
function PyNodeIsComplex(n: Integer): Boolean; forward;
function PyUnaryOperandIsNotANumber(n: Integer): Boolean; forward;
function PyComplexCoerce(n: Integer): Integer; forward;
function PyMakeComplexBinop(op: TTokenKind; a, b: Integer): Integer; forward;
function PyMethParamTakes(ci: Integer; const mname: AnsiString; arg: Integer): Boolean; forward;
function PyCallMeth1(ci: Integer; const mname: AnsiString;
                     selfNode, argNode: Integer): Integer; forward;
procedure PyParseDefHeader; forward;
procedure PyApplyDefSignature(procIdx: Integer); forward;
function PyPrependResultZero(procIdx, bodyNode: Integer): Integer; forward;
function ArrTypesDiffer(a, b: Integer): Boolean; forward;
function RegisterLineEndingConst: Integer; forward;
function EnumOfClassTemplate(eid, ci: Integer): Boolean; forward;   { pasparser_generic.inc }

procedure AddUnitInitProc(procIdx: Integer); forward;   { pasparser_proc.inc }
procedure AddUnitFiniProc(procIdx: Integer); forward;   { pasparser_proc.inc }
function IRCallReturnsBorrowedArg(n: Integer): Boolean; forward;
procedure PxxRestartWith(const option: AnsiString); forward;   { elfreader.inc }
