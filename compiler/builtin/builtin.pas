{ SPDX-License-Identifier: Zlib }
unit builtin;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Conversion helpers backing the Str and Val built-ins. The compiler pulls this
  unit in automatically, but only when a program actually uses Str or Val (a
  token pre-scan in ParseProgram), so programs that never call them pay nothing
  in code size. Pure Pascal — no syscalls, a small speed penalty versus inline
  asm, which is fine for these historic routines.

  - Str(x[:w[:d]], s) is rewritten by the parser to s := StrInt(x, w); the
    decimals field is parsed but ignored (integer Str only for now).
  - Val(s, n, code) is an ordinary call resolved straight to the Val below;
    it has no special ':' syntax, so it needs no parser rewrite.

  Dialect notes: plain functions, so named-result is fine but Result is used;
  strings are built by concatenation; no single-char-literal pitfalls remain. }

interface

{ The five NON-FLOAT Str formatters moved to `strfmt` so the bare ESP profile
  can have them without the rest of this unit -- `Str` was refused for EVERY
  type on all four ESP targets, integers included, because bare links no
  `builtin`. They are re-exported by nobody: the parser's Str lowering resolves
  them by FindProc against the ambient pull, and this unit's own StrFloat calls
  them through the `uses` below. StrFloat stays HERE, because it needs
  PxxSciDigits17 and therefore softfloat, which bare deliberately skips.
  feature-a-non-float-str-on-the-bare-esp-profile }
uses strfmt;
{ ---- StrLen : FPC declares it in the `system` unit ----
  `function StrLen(p: PChar): SizeInt`, nil -> 0. FPC widestr.pas:377 calls
  it with no `uses`. lib/rtl/sysutils.pas keeps its own, which shadows this
  one in a program that uses sysutils, as InterLocked's note below describes.
  feature-b-strlen-in-the-system-surface }
function StrLen(P: PAnsiChar): SizeInt;
{ ---- Align : FPC declares both in the `system` unit ----
  The address rounded UP to a multiple of alignment, with fpc's arithmetic
  (rtl/inc/generic.inc): tmp := addr + (alignment - 1); tmp - tmp mod
  alignment. FPC machoutils.pas:505 calls it with no `uses`.
  feature-b-align-in-the-system-surface }
function Align(Addr: PtrUInt; Alignment: PtrUInt): PtrUInt; overload;
function Align(Addr: Pointer; Alignment: PtrUInt): Pointer; overload;

{ ---- InterLocked* : FPC declares these in the `system` unit --------------

  So FPC source that uses them carries NO `uses` line, and requiring one meant
  such code did not compile as-is. They live here, the system-unit analogue,
  rather than only in lib/rtl/palatomic.pas
  (bug-a-interlocked-family-needs-a-uses-clause-unlike-fpc).

  `uses palatomic` keeps working: a user RTL unit shadows a builtin of the same
  name, which is the documented rule and is what lets a program override any
  builtin. So both spellings resolve and neither is a duplicate definition.

  RETURN-VALUE CONTRACT, straight from palatomic and verified against FPC:
  Increment/Decrement return the value AFTER the operation, Exchange /
  ExchangeAdd / CompareExchange return the value BEFORE it. Every intrinsic
  returns the OLD value, so only the first two adjust.

  Excluded where the BACKEND cannot lower an atomic: riscv32 and xtensa have no
  IR_ATOMIC arm (x86-64 / i386 / arm32 / aarch64 do). The guard is on the CPU,
  not on PXX_ESP: gating on the ESP platform alone left plain `--target=riscv32`
  exposed, and because these bodies live in the builtin unit that EVERY program
  pulls, the failure was not "InterLocked is missing" but `unsupported node in
  IR codegen: atomic` on programs that never mention it — 15 riscv32 jobs that
  had nothing to do with atomics. Lifting the guard is
  bug-a-riscv32-and-xtensa-have-no-atomic-codegen. }
{ NO $ifndef PXX_ESP DIRECTIVE HERE ANY MORE, AND THERE NEVER EFFECTIVELY WAS ONE.
  PXX_ESP is not a compiler symbol -- PXX_ESP_BARE is (lexer.inc), and
  builtinheap.pas:18 turns one into the other FOR ITSELF. Defines do not
  cross unit boundaries, so the $ifndef PXX_ESP that used to wrap this
  block compiled its contents on every target, always. It read as
  protection and was not, which misled two sessions in one afternoon.
  Deleted rather than corrected to PXX_ESP_BARE: the ISA guards below
  already exclude these on both ESP targets, so correcting it would be a
  no-op wearing a second name.
  bug-a-builtin-pas-calls-a-declaration-that-esp-compiles-out }
{$ifndef CPURISCV32}
{$ifndef CPUXTENSA}
function InterLockedIncrement(var Target: LongInt): LongInt;
function InterLockedDecrement(var Target: LongInt): LongInt;
function InterLockedExchange(var Target: LongInt; Source: LongInt): LongInt;
function InterLockedExchangeAdd(var Target: LongInt; Source: LongInt): LongInt;
function InterLockedCompareExchange(var Target: LongInt;
                                    NewValue, Comperand: LongInt): LongInt;
{ 64-bit peers on 64-bit targets only: a 32-bit target has no
  single-instruction 64-bit read-modify-write and the intrinsic refuses at
  compile time, so the DECLARATIONS alone would break every 32-bit build.
  Same guard palatomic carries, and for the same measured reason. }
{$IFDEF CPU64}
function InterLockedIncrement64(var Target: Int64): Int64;
function InterLockedDecrement64(var Target: Int64): Int64;
function InterLockedExchange64(var Target: Int64; Source: Int64): Int64;
function InterLockedExchangeAdd64(var Target: Int64; Source: Int64): Int64;
function InterLockedCompareExchange64(var Target: Int64;
                                      NewValue, Comperand: Int64): Int64;
{$ENDIF}
{$endif}
{$endif}
{ A CACHE HINT and nothing else. FPC declares it
  `procedure Prefetch(const mem);[internproc:fpc_in_prefetch_var]` in
  systemh.inc, and FPC's own compiler sources call it -- `prefetch(AName[1])` at
  cclasses.pas:1561 is the wall that put it here.

  An empty body is a CORRECT implementation, not a stub: a prefetch has no
  observable effect on any program, so a target that does not issue one computes
  the same answers slightly slower. That is the one shape where "does nothing"
  is the specification rather than a gap, which is why it needs no ticket and no
  per-target arm. The untyped `const` parameter is what makes it accept any
  lvalue, exactly as FPC's does, and it takes the ADDRESS rather than reading --
  so `prefetch(s[1])` on an empty string is as well-defined here as it is there.

  feature-pascal-corpus-expansion }
procedure Prefetch(const mem);
{ ===== FPC's System-unit ARRAY SEARCH AND COMPARE family =====

  Same reason Prefetch above is here and the same shape of reason: FPC's own
  compiler calls them, and that is the wall that put them here. `TFPList.IndexOf`
  picks IndexDWord or IndexQWord by pointer width under a `{$if}`
  (cclasses.pas:885) so BOTH halves have to exist for either arm to compile, and
  CompareByte has 16 call sites in that corpus.

  SEMANTICS MEASURED AGAINST fpc 3.2.2 RATHER THAN ASSUMED, and one of them is
  not what a reasonable implementation would guess: **CompareByte returns the
  signed DIFFERENCE of the first differing elements, not a sign.** Measured
  20 vs 25 -> -5 and 25 vs 20 -> +5. A <0/0/>0 implementation passes every
  comparison a caller writes as `< 0` and silently breaks any caller that uses
  the magnitude. `len` counts ELEMENTS, not bytes; a miss and a zero length both
  answer -1 for the Index family and 0 for the Compare family.

  IndexByte/IndexWord and CompareWord/CompareDWord are included though this
  corpus calls neither: a family with holes in it is the arrangement a missing
  copy hides in, and each is four lines. They are the same routine at four
  widths.
  umbrella-pxx-compiles-fpc-itself }
function IndexByte(const buf; len: SizeInt; b: Byte): SizeInt;
function IndexChar(const buf; len: SizeInt; b: Char): SizeInt;
function IndexWord(const buf; len: SizeInt; b: Word): SizeInt;
function IndexDWord(const buf; len: SizeInt; b: DWord): SizeInt;
function IndexQWord(const buf; len: SizeInt; b: QWord): SizeInt;
function CompareByte(const buf1, buf2; len: SizeInt): SizeInt;
function CompareWord(const buf1, buf2; len: SizeInt): SizeInt;
function CompareDWord(const buf1, buf2; len: SizeInt): SizeInt;
function FloatToStr(v: Double): AnsiString;
function FloatToExpStr(v: Double): AnsiString;
function StrFloat(v: Double; width: Integer; decimals: Integer): AnsiString;
function StrFloatSciW(v: Double; width: Integer; isSingle: Integer): AnsiString;
procedure Val(const s: AnsiString; var v: Int64; var code: Integer);
procedure ValQWord(const s: AnsiString; var v: QWord; var code: Integer);
{ v is the Int64 of a Currency }
procedure ValCurr(const s: AnsiString; var v: Currency; var code: Integer);
function PXXCurRead(d: Double): Int64;
function PXXCurBoxed(c: Int64): Double;
procedure ValFloat(const s: AnsiString; var v: Double; var code: Integer);
{ the text of an object that is a str (NilPy's `class T(str)`), or '' }
type TVarObjText = function(o: Pointer): AnsiString;
var VarObjText: TVarObjText = nil;
function VariantToStr(const v: Variant): AnsiString;
{ The PASCAL spelling of an empty variant, selected by name at the lowering
  seam (IRLowerVariantAsScalar / the str() lowering) the way VariantToCharFPC
  is -- so no frontend flag reaches the runtime. VT_EMPTY is the ONLY tag the
  two spellings differ on: Python's word for it is None, Pascal's is nothing
  at all (fpc 3.2.2 prints and casts an Unassigned as the empty string), and
  VariantToStr must keep saying None because pylib routes f-strings, join and
  startswith through it. bug-a-a-null-variant-renders-as-none-in-pascal }
function VariantToStrPas(const v: Variant): AnsiString;
{ A Double as Pascal writes it, at most sigDigits (1..15) of them: 20, 2.5,
  0.00001, 1E15. FloatToStr of SysUtils is this with 15. }
function PXXFloatText(value: Double; sigDigits: Integer): AnsiString;
{ Currency: an Int64 of ten-thousandths; see PXXCurXNorm }
type TPXXCurX = record hi, lo: Double; end;
function PXXCurXNorm(a, b: Double): TPXXCurX;
function PXXCurXProd(a, b: Double): TPXXCurX;
function PXXCurX(c: Int64): TPXXCurX;
function PXXCurXAdd(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXNeg(const a: TPXXCurX): TPXXCurX;
function PXXCurXSub(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXTimes(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXOver(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXInt(i: Int64): TPXXCurX;
function PXXCurXReal(d: Double): TPXXCurX;
function PXXCurXMul(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXDiv(const a, b: TPXXCurX): TPXXCurX;
function PXXCurXTruncTo(const a: TPXXCurX; var rest: TPXXCurX): Int64;
function PXXCurXRound(const a: TPXXCurX): Int64;
function PXXCurXUnits(const a: TPXXCurX): TPXXCurX;
function PXXCurXToReal(const a: TPXXCurX): Double;
function PXXCurXTrunc(const a: TPXXCurX): Int64;
function PXXCurXRoundInt(const a: TPXXCurX): Int64;
function PXXCurXCmp(const a, b: TPXXCurX): Integer;
function PXXCurToReal(c: Int64): Double;
function PXXCurFromReal(d: Double): Int64;
function PXXCurText(c: Int64; decs: Integer): AnsiString;
function PXXCurFixed(c: Int64; width, decs: Integer): AnsiString;
function PXXCurXFrac(const a: TPXXCurX): Double;
function PXXCurXWhole(const a: TPXXCurX): Double;
function PXXCurXSqr(const a: TPXXCurX): Double;
function PXXCurXAbs(const a: TPXXCurX): Double;
function PXXCurSci(c: Int64; width: Integer): AnsiString;
function VariantTagName(t: Int64): AnsiString;
{ Variant -> SCALAR unboxing, the counterpart of IR_VAR_STORE/IR_VAR_BOX.
  Without these a variant reaching a scalar context (assignment, return,
  argument) was read as a raw 8-byte load and yielded the TAG, silently
  (bug-a-nilpy-variant-element-not-usable-as-scalar). Numeric/bool/char tags
  coerce between each other the way Pascal's Variant and Python's numeric
  tower both do; a STRING payload in a numeric context is a genuine type
  error and halts loudly rather than inventing a number. }
function VariantToInt64(const v: Variant): Int64;
function VariantToDouble(const v: Variant): Double;
function VariantToBool(const v: Variant): Boolean;
function VariantToChar(const v: Variant): Char;
{ Pascal Variant ARITHMETIC operand coercion — see the implementation. }
function PXXVarNumCoerce(src, dst: Pointer): Pointer;
function PXXVarIntCoerce(src, dst: Pointer): Pointer;
function PXXVarNeg(const v: Variant): Variant;
procedure PXXVarRecUse;
{ Pascal Variant binop: PXXVarBinOp with the Pascal string rule applied first. }
function PXXVarBinOpPas(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt; isCompare: NativeInt): Int64;
{ --strict-fpc ONLY: FPC's Variant->Char, which routes through the variant's
  STRING form and takes character 1 — Char(65) = '6', Char(122) = '1',
  Char(True) = 'T', Char(2.5) = '2'. The DEFAULT dialect uses VariantToChar
  above (Chr(n)); this exists so the conformance sweep can assert FPC parity.
  Selected by name at the lowering seam (IRLowerVariantAsScalar), which is why
  no strict flag has to be visible to the runtime.
  bug-p-variant-to-int-and-char-conversion-diverges-from-fpc }
function VariantToCharFPC(const v: Variant): Char;
function PCharToString(p: PChar): AnsiString;

{ A static `array[lo..hi] of Char` IS a string in FPC, in both directions, and
  these two are that conversion. `cap` is the array's element count.

  __pxxCharArrayToStr stops at the first #0 within cap and otherwise takes all
  cap characters, which is FPC's rule for a ZERO-BASED array (verified against
  3.2.2): an `array[0..7] of Char` holding 'ABC'#0'EFGH' converts to the
  3-character 'ABC'. A NEGATIVE cap is the other half of the rule. FPC converts
  a non-zero-based array in full, NULs included, and the compiler passes -cap
  for one.

  __pxxStrToCharArray copies Min(Length(s), cap) characters and ZERO-fills the
  rest, which is what makes `a := 'abc'` on an 8-element array leave
  `97 98 99 0 0 0 0 0` rather than five bytes of whatever was there.
  bug-p-a-char-array-is-not-a-string-in-any-direction }
function __pxxCharArrayToStr(p: PChar; cap: Integer): AnsiString;
procedure __pxxStrToCharArray(p: PChar; cap: Integer; const s: AnsiString);

{ WideChar -> UTF-8 conversion, backing the frontend's widechar-in-string-context
  lowering (`s := WideChar(u)`, `WideChar(u1)+WideChar(u2)`, a WideChar(x) passed
  to a string parameter). pxx's one string model is UTF-8 bytes, so a UTF-16 code
  unit converts at the boundary. The PAIR form is surrogate-aware: a high+low
  surrogate pair combines into one 4-byte code point (FPC's UTF-16 -> UTF-8
  conversion does the same); anything else encodes each unit independently.
  A LONE surrogate yields the empty string, matching FPC's conversion. }
function __pxxWideCharToUTF8(u: Integer): AnsiString;
function __pxxWideCharPairToUTF8(u1, u2: Integer): AnsiString;
{ UCS4Char -> UTF-8. Unlike the WideChar form above this takes a whole CODE
  POINT, so it covers the full range including the 4-byte encodings past the
  BMP, and it does NOT mask to $FFFF. A value that is not a code point — a lone
  surrogate, or past U+10FFFF — yields the empty string, matching what FPC's
  conversion does with an unpaired surrogate. }
function __pxxUCS4ToUTF8(u: Integer): AnsiString;

{ Substring intrinsic backing bare `Copy(s, index[, count])` on a string with no
  user `Copy` in scope — so frozen/managed string Copy works with no `uses`
  (the lib `sysutils.Copy` is the same routine for the explicit-uses path). FPC
  semantics: 1-based index clamped to >= 1, count clamped to the string end. }
function __pxxStrCopy(const s: AnsiString; index, count: Integer): AnsiString;

{ Bare `Delete(s, index, count)` / `Insert(src, s, index)` lower to these (see
  ParseStatementAST), so the standard in-place string mutators work with no
  `uses`. FPC semantics: 1-based index; Delete is a no-op when out of range;
  Insert clamps index into [1, Length(s)+1]. Built on __pxxStrCopy so the
  managed refcounting is the ordinary assignment path. }
procedure __pxxStrDelete(var s: AnsiString; index, count: Integer);
procedure __pxxStrInsert(const src: AnsiString; var s: AnsiString; index: Integer);

{ Published-method RTTI, backing FPC's `TObject.MethodAddress(name)` and
  `TObject.MethodName(addr)` with no `uses` (the parser rewrites those calls; see
  ParseLValueAST). FPC declares them on TObject in System, and fcl-fpcunit finds its
  Test* methods with `Self.MethodAddress(FName)`.

  The instance reaches its class RTTI through the backlink the compiler reserves one
  word BEFORE the VMT: [instance+0] is the VMT address, so the blob is at
  [[instance+0] - 8]. Blob layout is fixed by the RTTI_* constants in defs.inc:
  +0 name, +8 parent, +48 methCount, +56 meths; a method entry is 48 bytes
  {name, code, arity, retKind, paramKinds, flags} and only PUBLISHED entries
  (flags bit0) count for MethodAddress/MethodName. Names are INTERNED FROZEN
  STRINGS — the pointer targets an 8-byte
  length prefix with the chars at +8, NOT a bare char*.

  Own and inherited methods both resolve (the parent chain is walked). Matching is
  case-insensitive, as in FPC. nil / '' when there is no match. The richer surface
  (enumerate, bind-and-call) lives in the RTL's `rtti` unit. }
function __pxxMethodAddress(Instance: Pointer; const Name: AnsiString): Pointer;
function __pxxMethodName(Instance: Pointer; Address: Pointer): AnsiString;
function __pxxClassMethodAddress(rtti: Pointer; const Name: AnsiString): Pointer;
function __pxxClassMethodName(rtti: Pointer; Address: Pointer): AnsiString;

{ FPC's TObject.GetInterface(const IID: TGUID; out Obj): Boolean — look an
  implemented interface up BY GUID at runtime and hand back the interface value.

  The class RTTI blob carries an interface table at +80/+88: one 24-byte entry per
  implemented interface that declared a GUID, holding the 16 raw GUID bytes followed
  by a pointer to that (class, interface) IMT. On a hit we write the 16-byte fat
  pointer {IMT, instance} — exactly what a pxx interface variable is — through Obj.

  IID and Obj are passed as untyped pointers so the builtin unit does not need TGuid
  in scope; the parser hands over their addresses. }
function __pxxGetInterface(Instance: Pointer; IID: Pointer; Obj: Pointer): Boolean;
{ ...into a variable of a counted interface type: its old value is released,
  after the lookup, which may be what keeps Instance alive. }
function __pxxGetInterfaceVar(Instance: Pointer; IID: Pointer; Obj: Pointer): Boolean;
{ does the class, or one it descends from, declare the interface? }
function __pxxClassHasInterface(Rtti: Pointer; IID: Pointer): Boolean;

{ Bare `Abs(x)` / `Sqr(x)` lower to these (see ParseFactor) so the System
  intrinsics work with no `uses` and the argument is evaluated once (the naive
  e*e / if e<0 fold would double-evaluate a side-effecting argument). }
function __pxxAbsInt(x: Int64): Int64;
function __pxxAbsDbl(d: Double): Double;
function __pxxSqrInt(x: Int64): Int64;
function __pxxSqrDbl(d: Double): Double;

{ Bare `UpCase(c)` / `Pos(sub, s)` lower to these (see ParseFactor) so the System
  intrinsics work with no `uses`. A `uses sysutils` Pos (or any user routine)
  shadows them at the call site. }
function __pxxUpCase(c: Char): Char;
function __pxxPos(const sub, s: AnsiString): Integer;
{ `UpCase(s)`, `Pos(sub, s, offset)` and `Space(n)`: the rest of that System
  family (FPC 3.2.2 astrings.inc / sstrings.inc). }
function __pxxUpCaseStr(const s: AnsiString): AnsiString;
function __pxxLowCase(c: Char): Char;
function __pxxLowCaseStr(const s: AnsiString): AnsiString;
function __pxxPosFrom(const sub, s: AnsiString; offset: Integer): Integer;
function __pxxSpace(n: Integer): AnsiString;

{ Case-insensitive whole-string equality, on __pxxUpCase. Declared here because
  VariantToBool needs it and is implemented far above the body. }
function __pxxSameNameCI(const a, b: AnsiString): Boolean;

{ FPC System bit rotates (RolDWord/RorDWord/RolQWord/RorQWord), reached through
  a parser soft-alias like UpCase/Pos so no real proc of those names exists to
  shadow a user's own. n is masked to the width like FPC/x86 do. }
function RolByte(const v: Byte; const n: Byte = 1): Byte;
function RorByte(const v: Byte; const n: Byte = 1): Byte;
function RolWord(const v: Word; const n: Byte = 1): Word;
function RorWord(const v: Word; const n: Byte = 1): Word;
function PopCnt(const v: Byte): Byte; overload;
function PopCnt(const v: Word): Word; overload;
function PopCnt(const v: Cardinal): Cardinal; overload;
function PopCnt(const v: QWord): QWord; overload;
function GetMemory(size: PtrUInt): Pointer;
procedure FreeMemory(p: Pointer);
function StrPas(p: PChar): AnsiString;

const
  DirectorySeparator = '/';
  PathSeparator = ':';
  UnusedHandle = -1;
  StdInputHandle = 0;
  StdOutputHandle = 1;
  StdErrorHandle = 2;

{ The exit procedures of the program: run last first, each taken off before it
  runs, ahead of every unit's finalization. The finalization runner calls
  __pxxRunExitProcs, a Halt in one of them goes on with the rest. }
procedure __pxxRunExitProcs;

function __pxxRolDWord(v: Cardinal; n: Integer): Cardinal;
function __pxxRorDWord(v: Cardinal; n: Integer): Cardinal;
function __pxxRolQWord(v: QWord; n: Integer): QWord;
function __pxxRorQWord(v: QWord; n: Integer): QWord;

{ FPC System SwapEndian (and BEtoN/NtoBE, which are SwapEndian on a
  little-endian target), one helper per overload so the result keeps the
  argument's width AND signedness without a retag. Reached through the parser
  soft-alias beside RolDWord. }
function __pxxSwapU16(v: Word): Word;
function __pxxSwapI16(v: SmallInt): SmallInt;
function __pxxSwapU32(v: Cardinal): Cardinal;
function __pxxSwapI32(v: LongInt): LongInt;
function __pxxSwapU64(v: QWord): QWord;
function __pxxSwapI64(v: Int64): Int64;

{ The heap allocator and managed-string helpers (PXXAlloc/Free/Realloc,
  PXXStr*) moved to the `builtinheap` unit so heap-only / string-only programs
  do not pull in the Str/Val/Variant routines below. }

{ System memory primitives (FPC keeps these in System, available with no
  `uses`): pulled via the bare-name token pre-scan like Str/Val, and reached
  through a parser soft-alias (bare `Move(`/`FillChar(` -> these hidden
  names) so NO real proc named Move/FillChar exists to shadow a user's own
  proc or a class method of the same name (that broke adventure's
  TGame.Move). Overlap-safe Move (memmove) and FillChar; plain byte loops —
  feature-move-fillchar-intrinsics tracks the optimized emission. }
{ System.Assert(cond[, msg]) — reached through a parser soft-alias (bare `Assert(` ->
  this hidden name), so NO real proc named Assert exists to shadow a user's own Assert or
  a method of the enclosing class. On failure it reports and halts with 227, FPC's
  assertion runtime error. The message is a defaulted parameter, so both arities work. }
{ FPC's assertion mechanism is a HOOK, not a fixed action: System's
  AssertErrorProc defaults to "print and run-error 227", and SysUtils REPLACES
  it with one that raises EAssertionFailed. That single indirection is the whole
  difference between `Assert` aborting and `Assert` being catchable, and it is
  why a no-sysutils program must keep the 227 behaviour — that is FPC's too.
  compat-pascal-assert-halts-instead-of-raising-eassertionfailed }
type
  TAssertErrorProc = procedure(const msg: AnsiString);
var
  AssertErrorProc: TAssertErrorProc;
procedure __pxxAssert(cond: Boolean; const msg: AnsiString = ''; const pos: AnsiString = '');

procedure __pxxMove(const Source; var Dest; Count: Integer);
procedure __pxxFillChar(var X; Count: Integer; Value: Byte);
procedure __pxxFillDWord(var X; Count: Integer; Value: Cardinal);
procedure __pxxFillWord(var X; Count: Int64; Value: Word);
procedure __pxxFillQWord(var X; Count: Int64; Value: QWord);
function __pxxCompareByte(const Buf1, Buf2; Len: Int64): Int64;

{ FPC System PRNG surface (Random/Randomize/RandSeed), pulled via the bare-name
  token pre-scan like Str/Val. RandSeed IS the generator state (TP-style:
  writing it restarts the sequence, each call advances it); the generator is a
  xorshift32 — conformance tests seed it for reproducibility of their OWN run
  and never depend on FPC's exact sequence. A user declaration of any of these
  names shadows, like the other System names in this unit. }
var
  RandSeed: Cardinal;
  ExitProc: CodePointer;   { see __pxxRunExitProcs }

function Random(range: Int64): Int64;
function Random: Double;     { 0 <= Random < 1, 53 random bits }
procedure Randomize;

{ One reading of the wall/monotonic clock, mixed with the caller's stack
  address, as an Int64. This is Randomize's entropy, EXTRACTED rather than
  copied — pylib seeds NilPy's `random` from it at unit initialization
  (decide-does-nilpy-random-seed-itself-at-import), and a second copy of the
  per-arch syscall table is the thing that would have rotted. It is a SEED
  source, not a CSPRNG: for cryptographic entropy the tiers live in
  builtinentropy.pas and lib/rtl/random.pas. On a bare target with no clock it
  degrades to the stack address alone — weak, but it still answers. }
function PXXEntropy64: Int64;

{ Hardware entropy (tier 1) moved to builtinentropy.pas. It is pulled by name
  from pasparser_prog.inc and, unlike this unit, compiles on a bare ESP boot —
  which is the entire reason it was split out.
  bug-a-the-hw-entropy-intrinsics-are-unreachable-on-every-esp-target }


{ ---- Names FPC keeps in SYSTEM and we kept only in SysUtils ----

  An FPC program uses these with NO `uses` line. Ours could not: they were
  declared in lib/rtl/sysutils.pas only, so `DynArraySize(Pointer(a))` in a
  headerless program answered `undefined variable (DynArraySize)` and one
  `uses sysutils` fixed it. That is the second sign of the unit-boundary class
  whose FIRST sign -- a sysutils declaration SHADOWING dynamic-array
  Delete/Insert -- was fixed at f5ad23c32 / 475528dae. Opposite directions,
  same root, and the same tell: one `uses` line changing the answer.

  MEASURED BOTH HALVES, 2026-09-09. tools/rtl_unit_boundary_census.py (which
  carries its own in/out controls and a nonsense row rejected on both sides)
  named twelve candidates; a per-name probe then compiled a no-uses program
  against fpc 3.2.2 and against pxx for each, and ELEVEN are real -- fpc runs
  them, pxx answers `undefined variable`. That reachability half is what turns
  a population into a defect list, and the ticket refused to treat the census
  alone as one.

  MOVED, NOT COPIED, and that is the point rather than tidiness: leaving the
  sysutils copy would make two sources of truth for one routine, which is the
  defect class this fixes rather than a second instance of it. FPC's own layout
  is the same -- System declares them, SysUtils does not re-declare. Code doing
  `uses SysUtils` is unaffected because ANY `uses` clause already pulls this
  unit (the tkUses arm of the pre-scan).

  Each name also needs a PRE-SCAN TRIGGER in pasparser_prog.inc: this unit is
  dragged in by a token scan, and a builtin that is declared but never dragged
  in is `undefined variable` -- which is the very symptom being fixed.

  ONE TRIGGER, NOT TWO. A matching unit-level trigger was written in
  pasparser_proc.inc and REMOVED the same day as dead code: any `uses` clause
  already pulls this unit, and a unit is only ever compiled because a program
  `uses` it, so nothing that reaches a unit can arrive without `builtin` in
  scope. The math/thread triggers there are a different case -- they pull
  `math` and `palthreadobj`, which no `uses` clause pulls for you. See the note
  in pasparser_proc.inc where the clause used to be.
  task-b-nineteen-sysutils-names-that-fpc-keeps-in-system }

{ FPC System.AllocMem: GetMem plus a zero fill. NOT a GetMem alias -- FPC
  guarantees the block is zeroed and callers rely on it, so an alias compiles
  everywhere and crashes later on a pointer field read out of garbage. }
function AllocMem(Size: PtrUInt): Pointer;

{ FPC System.SetString(S, Buf, Len): set S's length and copy Len chars from Buf.
  A nil Buf sets the length and copies nothing, which is FPC's behaviour and the
  reason the length is set BEFORE the nil test. }
procedure SetString(var S: AnsiString; Buf: PChar; Len: Integer);

{ FPC's sLineBreak: the platform line terminator. `LineEnding` is a
  compiler-known constant in this dialect and sLineBreak is the other spelling
  of the same thing, which FPC code uses interchangeably. }
function sLineBreak: AnsiString;

{ FPC's UTF-8 <-> UnicodeString converters, which FPC keeps in System
  (ustringh.inc / wstringh.inc).

  THE BODIES ARE THE IDENTITY AND THAT IS NOT A STUB. `UnicodeString` is the
  WIDE ELEMENT WIDTH of the one managed-string kind here, so `Result := s`
  across a width boundary lowers to PXXWideFromStr / PXXStrFromWide
  automatically. Writing the transcode out by hand would be a SECOND
  implementation of it, and the second one is the one that stays broken. Under
  {$define PXX_WIDE_PAYLOAD} UnicodeString is genuinely UTF-16 and these do the
  real conversion; without it UnicodeString is still an alias for the byte
  string and they are the identity -- in both cases they are exactly what the
  sysutils copies were, moved. }
function UTF8Decode(const s: AnsiString): UnicodeString;
function UTF8Encode(const s: UnicodeString): AnsiString;

{ FIVE OF THE ELEVEN ARE NOT HERE, AND THE REASON IS THE PIN, NOT THE NAMES.
  LowerCase, StrLen, StrPas, SysBackTraceStr and StringOfChar stay declared in
  lib/rtl/sysutils.pas for now because lib/rtl is built with the PINNED compiler
  against a FROZEN copy of this directory (`make lib-test` says so on its second
  line: "frozen builtin RTL: stable_linux_amd64/default/builtin/ ... isolates
  track A's compiler/builtin/ edits"). Moving a name that lib/rtl ITSELF calls
  therefore removes it from the only place the pinned build can see -- measured
  2026-09-09: with all eleven moved, `make lib-test` failed EVERY unit with
  `undefined variable (LowerCase)` raised from inside sysutils.pas, which calls
  two of the names it used to declare, and StrLen/StrPas have four more callers
  across lib/.

  StringOfChar is the fifth and it cost a SECOND round of exactly the same
  failure, because the consumer grep that produced the first four covered lib/
  and examples/ and not the `test/lib_` rows -- which are lib-test rows and are
  therefore built the same way. `undefined variable (StringOfChar)` at
  lib_strpchar.pas:49. The population for this question is everything the PINNED
  build compiles, not everything under lib/.

  So the split is not by importance and not by anything about the names: it is
  exactly "does something built with $(PXX_STABLE) call it".
  THE TRIGGER TO FINISH IT is a pin whose FROZEN builtin carries these bodies.
  Nothing about a pre-scan: the unit-level clause written alongside the move was
  measured DEAD and removed at 0e2e8dc6b, because any `uses` clause already
  pulls this unit. Verify by compiling a program that calls LowerCase with no
  `uses` under stable_linux_amd64/default/pinned -- that fails today and is the
  whole test.

  AND THERE WAS A THIRD ROUND, ON THE SIX THAT DID MOVE. 2026-09-11: the same
  population error one level further out. The consumer grep for the six covered
  lib/, examples/ and the `test/lib_` rows -- and NOT external/, which is absent
  on plexus and therefore silently skipped by the very `make lib-test` run that
  cleared the change. On seven, where external/ is present, the pinned build of
  external/synapse/synautil.pas answered `undefined variable (SetString)` and
  took out all three lib_synapse rows, and testjsondata.pp answered `undefined
  variable (UTF8Encode)` and took out test-fpjson. Four rows, named first in 62
  consecutive auto-pin refusals.
  The repair does NOT move them back: all six stay here, and all six were also
  RESTORED in lib/rtl/sysutils.pas as a deliberate duplicate with a retirement
  test written on it. Two homes for one routine is the defect class this change
  set out to fix, and for exactly one pin-era it is also the only shape that is
  correct on both sides of the cliff -- HEAD reads this copy, $(PXX_STABLE)
  reads sysutils'. Delete the sysutils copies once a pin's frozen builtin
  carries these names.
  THE LESSON IS ABOUT THE SKIP, NOT ABOUT THE NAMES: a green `make lib-test` on
  a host missing external/ is a green about a SMALLER corpus, and it says so on
  its last line ("SKIPPED: ... green here does NOT cover them"). Read that line
  before clearing an RTL move.
  task-b-nineteen-sysutils-names-that-fpc-keeps-in-system }

{ Element count of the dynamic array whose handle is P, 0 for nil. The count is
  the managed-block header's length word at P-8 -- the same slot Length() reads
  -- so this is Length() reached through an untyped Pointer, which is what a
  generic comparer has: rtl-generics' TCompare._DynArray is handed two
  `constref ... : Pointer` and must size them without knowing the element type.
  See devdocs/dev/managed-block-header.md. }
function DynArraySize(P: Pointer): Int64;

{ FPC System.HexStr(Val, cnt): Val as cnt hex digits, truncating on the left
  (HexStr($1234, 2) = '34'), zero-padding on the right ('0012'). }
{ LongInt first: the first overload that fits is taken, for a SmallInt too }
function HexStr(Val: LongInt; cnt: Integer): AnsiString;
function HexStr(Val: Int64; cnt: Integer): AnsiString;
function HexStr(Val: Pointer): AnsiString;

{ FPC System.OctStr/BinStr: the same shape as HexStr above, in base 8 and
  base 2 — truncating on the left, zero-padding on the right. Measured against
  FPC 3.2.2: OctStr(8,3)='010', OctStr(255,2)='77', BinStr(5,4)='0101'. }
function OctStr(Val: LongInt; cnt: Integer): AnsiString;
function BinStr(Val: LongInt; cnt: Integer): AnsiString;
function OctStr(Val: Int64; cnt: Integer): AnsiString;
function BinStr(Val: Int64; cnt: Integer): AnsiString;

{ FPC System.StringOfChar(c, l): l copies of c, '' when l <= 0. FPC has it in
  System, so a program with no `uses` clause calls it. It is DECLARED HERE AND
  KEPT in lib/rtl/sysutils.pas, the duplicate shape the six names above use: the
  $(PXX_STABLE) build of lib/rtl and the test/lib_ rows reads the pin's FROZEN
  builtin, which does not carry this body yet (test/lib_strpchar.pas:49 is the
  caller that failed the first time). Delete the sysutils copy on the same
  trigger as theirs. task-b-nineteen-sysutils-names-that-fpc-keeps-in-system }
function StringOfChar(ch: Char; count: Integer): AnsiString;

{ FPC System BIT SCAN: Bsf = index of the lowest set bit, Bsr = index of the
  highest, both 0-based from the least significant bit. A ZERO argument answers
  255 in every width — FPC's sentinel, not an index, and the reason these
  cannot just be a log2. Measured against FPC 3.2.2. One name per width, as
  FPC spells them (no overloading): the width decides the answer, so leaving it
  out would silently widen and return a plausible wrong number, exactly as the
  Lo/Hi note below records. FPC's own compiler uses BsfQWord for ispowerof2
  (cutils.pas:960). }
function BsfByte(v: Byte): Byte;
function BsrByte(v: Byte): Byte;
function BsfWord(v: Word): Byte;
function BsrWord(v: Word): Byte;
function BsfDWord(v: Cardinal): Byte;
function BsrDWord(v: Cardinal): Byte;
function BsfQWord(v: QWord): Byte;
function BsrQWord(v: QWord): Byte;

{ FPC System.RunError(n): report a runtime error and terminate with exit code
  n. FPC also prints the faulting address; there is no portable way to get a
  meaningful one here, so just the number. }
procedure RunError(errnum: Integer);

{ FPC System.Lo/Hi: the two halves of the value, SIZED BY THE ARGUMENT'S OWN
  TYPE — nibbles for a byte, bytes for a 16-bit type, words for a 32-bit one,
  longwords for a 64-bit one. One overload per integer type, because leaving a
  width out does not fall back to something sensible: it silently widens into
  the next overload and returns a plausible wrong number (hi(word($1234)) gave
  0 where FPC gives $12, and an Int64 argument was truncated into the Cardinal
  overload). Measured against FPC, including the two rows that read as warts:

    - ShortInt is NOT split into nibbles the way Byte is. FPC sign-extends it
      to 16 bits first, so hi(shortint(-86)) = $FF, not $A.
    - the halves are bit patterns, so a negative argument splits its two's
      complement and the results are unsigned. }
function Lo(v: Byte): Byte;
function Lo(v: ShortInt): Byte;
function Lo(v: Word): Byte;
function Lo(v: SmallInt): Byte;
function Lo(v: LongInt): Word;
function Lo(v: Cardinal): Word;
function Lo(v: Int64): Cardinal;
function Lo(v: QWord): Cardinal;
function Hi(v: Byte): Byte;
function Hi(v: ShortInt): Byte;
function Hi(v: Word): Byte;
function Hi(v: SmallInt): Byte;
function Hi(v: LongInt): Word;
function Hi(v: Cardinal): Word;
function Hi(v: Int64): Cardinal;
function Hi(v: QWord): Cardinal;

{ FPC System.Swap: exchange the two halves. Same per-type dispatch as Lo/Hi and
  the same reason for spelling every width out — but the sizes differ: Swap has
  no nibble form, a 1-byte argument widens to 16 bits and swaps ITS bytes
  (swap(byte($AB)) = $AB00, a Word), and the result keeps the argument's
  signedness (swap(shortint(-86)) = -21761). }
function Swap(v: Byte): Word;
function Swap(v: ShortInt): SmallInt;
function Swap(v: Word): Word;
function Swap(v: SmallInt): SmallInt;
function Swap(v: LongInt): LongInt;
function Swap(v: Cardinal): Cardinal;
function Swap(v: Int64): Int64;
function Swap(v: QWord): QWord;

{ FPC System.UniqueString(s): make the string's payload uniquely referenced so
  in-place writes (e.g. through a PChar into it) cannot alias another string. }
procedure UniqueString(var s: AnsiString);

{ ===== The class/RTTI entry points the code generator emits calls to =====

  Same story as builtinheap's block: the backend lowers `is`, `as`,
  TObject.ClassName/ClassParent/InstanceSize/UnitName and the three default
  TObject root-VMT bodies to calls on these NAMES, so they are this unit's ABI
  with the compiler rather than private helpers. They lived in the
  implementation section only because nothing enforced the boundary
  (bug-p-a-units-implementation-section-is-visible-to-its-importers). The
  `__pxx` prefix is why exporting them from an ambient unit is safe -- it is
  not a spelling user code writes. }
function __pxxInheritsFrom(Rtti, Other: Pointer): Boolean;
function __pxxLaidOutAs(Rtti, Other: Pointer): Boolean;
function __pxxClassParent(Rtti: Pointer): Pointer;
function __pxxClassName(Rtti: Pointer): AnsiString;
function __pxxUnitName(Rtti: Pointer): AnsiString;
function __pxxClassInfo(Rtti: Pointer): Pointer;
function __pxxInstanceSize(Rtti: Pointer): PtrInt;
function __pxxClassNameIs(Rtti: Pointer; const Name: AnsiString): Boolean;
function __pxxTObjectEquals(Inst: Pointer; Obj: Pointer): Boolean;
function __pxxTObjectGetHashCode(Inst: Pointer): PtrInt;
function __pxxTObjectToString(Inst: Pointer): AnsiString;

implementation

{ decfloat: ValFloat takes its value from the shared correctly rounded parser }
uses decfloat;

{ Advance the xorshift32 state living in RandSeed. State 0 is a fixed point of
  xorshift, so it maps to an arbitrary nonzero constant (RandSeed = 0 and
  RandSeed = that constant give the same sequence — harmless). }
function __pxxRandNext32: Cardinal;
var x: Cardinal;
begin
  x := RandSeed;
  if x = 0 then x := 2463534242;
  x := x xor (x shl 13);
  x := x xor (x shr 17);
  x := x xor (x shl 5);
  RandSeed := x;
  Result := x;
end;

function Random(range: Int64): Int64;
var v: Int64;
begin
  if range <= 0 then
  begin
    Result := 0;
    Exit;
  end;
  v := ((Int64(__pxxRandNext32) shl 32) or Int64(__pxxRandNext32)) and
       $7FFFFFFFFFFFFFFF;
  Result := v mod range;
end;

function Random: Double;
begin
  Random := Double(Random(Int64(1) shl 53)) / 9007199254740992.0;
end;

function PXXEntropy64: Int64;
var
  ts: array[0..1] of Int64;
  r: Int64;
begin
  ts[0] := 0; ts[1] := 0; r := 0;
  { clock_gettime(CLOCK_MONOTONIC=1, @ts) via the raw-syscall intrinsic; the
    buffer is large enough for both the 64-bit and legacy 32-bit timespec
    layouts, and the raw bytes are only entropy — layout does not matter. }
{$ifdef CPUX86_64}
  r := __pxxrawsyscall(228, 1, Int64(@ts[0]), 0, 0, 0, 0);
{$endif}
{$ifdef CPUAARCH64}
  r := __pxxrawsyscall(113, 1, Int64(@ts[0]), 0, 0, 0, 0);
{$endif}
{$ifdef CPU_ARM32}
  r := __pxxrawsyscall(263, 1, Int64(@ts[0]), 0, 0, 0, 0);
{$endif}
{$ifdef CPU_I386}
  r := __pxxrawsyscall(265, 1, Int64(@ts[0]), 0, 0, 0, 0);
{$endif}
{$ifdef CPU_RISCV32}
  { The $ifndef PXX_ESP that used to wrap this line never ran (see the
    note at the InterLocked block): PXX_ESP is defined only inside
    builtinheap.pas. Its INTENT was real and is UNFULFILLED -- a bare ESP
    boot has no clock, and this raw clock_gettime64 is COMPILED INTO every
    bare riscv32 build, reached whenever anything asks for entropy. (Compiled
    in, not necessarily executed — but the set of callers GREW when pylib
    started seeding NilPy's `random` at unit initialization, which is not a
    call the program has to make: it now issues on startup for any program
    that pulls pylib. That cannot reach a bare ESP boot today, because pylib
    `uses builtin` and builtin does not compile there; if that ever changes,
    this is the line that fires.) Deleting the dead directive does not change
    either fact; it stops the file claiming a protection it does not provide.
    Filed as bug-a-a-bare-esp-boot-issues-clock-gettime64-into-nothing. }
  r := __pxxrawsyscall(403, 1, Int64(@ts[0]), 0, 0, 0, 0);  { clock_gettime64 }
{$endif}
  { No clock on a bare target (PXX_ESP): ts stays zero and the stack address
    below is the only entropy — the call still answers, just weakly there. }
  Result := ts[0] xor ts[1] xor r xor Int64(@ts[0]);
end;

procedure Randomize;
begin
  RandSeed := Cardinal(PXXEntropy64);
end;

function AllocMem(Size: PtrUInt): Pointer;
begin
  Result := GetMem(Size);
  if (Result <> nil) and (Size > 0) then FillChar(Result^, Size, 0);
end;

procedure SetString(var S: AnsiString; Buf: PChar; Len: Integer);
var i: Integer;
begin
  if Len < 0 then Len := 0;
  SetLength(S, Len);
  if Buf = nil then Exit;
  for i := 1 to Length(S) do   { a frozen S holds at most its capacity }
    S[i] := Buf[i - 1];
end;

function sLineBreak: AnsiString;
begin
  Result := LineEnding;
end;

function UTF8Decode(const s: AnsiString): UnicodeString;
begin
  Result := s;
end;

function UTF8Encode(const s: UnicodeString): AnsiString;
begin
  Result := s;
end;

function DynArraySize(P: Pointer): Int64;
begin
  if P = nil then
    DynArraySize := 0
  else
    DynArraySize := PInt64(PtrUInt(P) - 8)^;
end;

function HexStr(Val: Int64; cnt: Integer): AnsiString;
const
  digits = '0123456789ABCDEF';
var
  i: Integer;
begin
  if cnt < 0 then cnt := 0;
  SetLength(Result, cnt);
  cnt := Length(Result);   { a frozen Result holds at most its capacity }
  for i := cnt downto 1 do
  begin
    Result[i] := digits[Integer(Val and $F) + 1];
    Val := Val shr 4;
  end;
end;

function HexStr(Val: Pointer): AnsiString;
begin
  Result := HexStr(Int64(PtrUInt(Val)), SizeOf(Pointer) * 2);
end;

{ a negative LongInt has 32 bits: HexStr(-1, 10) is 00FFFFFFFF }
function HexStr(Val: LongInt; cnt: Integer): AnsiString;
begin
  Result := HexStr(Int64(Val) and $FFFFFFFF, cnt);
end;

function OctStr(Val: LongInt; cnt: Integer): AnsiString;
begin
  Result := OctStr(Int64(Val) and $FFFFFFFF, cnt);
end;

function BinStr(Val: LongInt; cnt: Integer): AnsiString;
begin
  Result := BinStr(Int64(Val) and $FFFFFFFF, cnt);
end;

{ OctStr/BinStr: HexStr's loop with a different mask and shift. Kept as three
  separate loops rather than one radix parameter because that is how FPC spells
  the surface, and a shared helper would have to take the digit table anyway. }
function OctStr(Val: Int64; cnt: Integer): AnsiString;
const
  digits = '01234567';
var
  i: Integer;
begin
  if cnt < 0 then cnt := 0;
  SetLength(Result, cnt);
  cnt := Length(Result);   { a frozen Result holds at most its capacity }
  for i := cnt downto 1 do
  begin
    Result[i] := digits[Integer(Val and $7) + 1];
    Val := Val shr 3;
  end;
end;

function BinStr(Val: Int64; cnt: Integer): AnsiString;
var
  i: Integer;
begin
  if cnt < 0 then cnt := 0;
  SetLength(Result, cnt);
  cnt := Length(Result);   { a frozen Result holds at most its capacity }
  for i := cnt downto 1 do
  begin
    if (Val and 1) <> 0 then Result[i] := '1' else Result[i] := '0';
    Val := Val shr 1;
  end;
end;

{ The fill runs to Length(Result), not count: SetLength clamps a frozen
  (short) Result at its capacity. }
function StringOfChar(ch: Char; count: Integer): AnsiString;
var i: Integer;
begin
  if count < 0 then count := 0;
  SetLength(Result, count);
  for i := 1 to Length(Result) do Result[i] := ch;
end;

{ Bit scan. The zero case answers 255 BEFORE the loop, so the loop itself can
  assume a set bit exists and needs no exhaustion guard. Each width scans only
  its own bits: a wider loop on a narrower value would be correct but the
  sentinel would not, which is the whole reason FPC names them by width. }
function BsfQWord(v: QWord): Byte;
var i: Integer;
begin
  if v = 0 then begin Result := 255; Exit; end;
  i := 0;
  while (v and 1) = 0 do begin v := v shr 1; Inc(i); end;
  Result := Byte(i);
end;

function BsrQWord(v: QWord): Byte;
var i: Integer;
begin
  if v = 0 then begin Result := 255; Exit; end;
  i := 0;
  while v > 1 do begin v := v shr 1; Inc(i); end;
  Result := Byte(i);
end;

function BsfDWord(v: Cardinal): Byte;
begin
  if v = 0 then Result := 255 else Result := BsfQWord(QWord(v));
end;

function BsrDWord(v: Cardinal): Byte;
begin
  if v = 0 then Result := 255 else Result := BsrQWord(QWord(v));
end;

function BsfWord(v: Word): Byte;
begin
  if v = 0 then Result := 255 else Result := BsfQWord(QWord(v));
end;

function BsrWord(v: Word): Byte;
begin
  if v = 0 then Result := 255 else Result := BsrQWord(QWord(v));
end;

function BsfByte(v: Byte): Byte;
begin
  if v = 0 then Result := 255 else Result := BsfQWord(QWord(v));
end;

function BsrByte(v: Byte): Byte;
begin
  if v = 0 then Result := 255 else Result := BsrQWord(QWord(v));
end;

procedure RunError(errnum: Integer);
begin
  writeln('Runtime error ', errnum);
  Halt(errnum);
end;

{ Lo/Hi: halves sized by the argument's own type (see the interface note). A
  signed argument is split as the bit pattern it sign-extends to, which is what
  makes `and`/`shr` on the widened value the whole implementation. }
function Lo(v: Byte): Byte;
begin
  Result := Byte(v and $0F);
end;

function Lo(v: ShortInt): Byte;
begin
  Result := Byte(v and $FF);
end;

function Lo(v: Word): Byte;
begin
  Result := Byte(v and $FF);
end;

function Lo(v: SmallInt): Byte;
begin
  Result := Byte(v and $FF);
end;

function Lo(v: LongInt): Word;
begin
  Result := Word(v and $FFFF);
end;

function Lo(v: Cardinal): Word;
begin
  Result := Word(v and $FFFF);
end;

function Lo(v: Int64): Cardinal;
begin
  Result := Cardinal(v and $FFFFFFFF);
end;

function Lo(v: QWord): Cardinal;
begin
  Result := Cardinal(v and $FFFFFFFF);
end;

function Hi(v: Byte): Byte;
begin
  Result := Byte((v shr 4) and $0F);
end;

function Hi(v: ShortInt): Byte;
begin
  Result := Byte((v shr 8) and $FF);
end;

function Hi(v: Word): Byte;
begin
  Result := Byte((v shr 8) and $FF);
end;

function Hi(v: SmallInt): Byte;
begin
  Result := Byte((v shr 8) and $FF);
end;

function Hi(v: LongInt): Word;
begin
  Result := Word((v shr 16) and $FFFF);
end;

function Hi(v: Cardinal): Word;
begin
  Result := Word((v shr 16) and $FFFF);
end;

function Hi(v: Int64): Cardinal;
begin
  Result := Cardinal((v shr 32) and $FFFFFFFF);
end;

function Hi(v: QWord): Cardinal;
begin
  Result := Cardinal((v shr 32) and $FFFFFFFF);
end;

{ Swap: no nibble form — a 1-byte argument is swapped as the 16-bit value it
  widens to, and the result keeps the argument's signedness. }
function Swap(v: Byte): Word;
begin
  Result := Word(((v and $FF) shl 8) or ((v shr 8) and $FF));
end;

function Swap(v: ShortInt): SmallInt;
begin
  Result := SmallInt(((v and $FF) shl 8) or ((v shr 8) and $FF));
end;

function Swap(v: Word): Word;
begin
  Result := Word(((v and $FF) shl 8) or ((v shr 8) and $FF));
end;

function Swap(v: SmallInt): SmallInt;
begin
  Result := SmallInt(((v and $FF) shl 8) or ((v shr 8) and $FF));
end;

function Swap(v: LongInt): LongInt;
begin
  Result := LongInt(((v and $FFFF) shl 16) or ((v shr 16) and $FFFF));
end;

function Swap(v: Cardinal): Cardinal;
begin
  Result := ((v and $FFFF) shl 16) or ((v shr 16) and $FFFF);
end;

function Swap(v: Int64): Int64;
begin
  Result := Int64(((v and $FFFFFFFF) shl 32) or ((v shr 32) and $FFFFFFFF));
end;

function Swap(v: QWord): QWord;
begin
  Result := ((v and $FFFFFFFF) shl 32) or ((v shr 32) and $FFFFFFFF);
end;

procedure UniqueString(var s: AnsiString);
begin
  if s <> '' then
    s := __pxxStrCopy(s, 1, Length(s));
end;

procedure __pxxAssert(cond: Boolean; const msg: AnsiString = ''; const pos: AnsiString = '');
{ `pos` is ' (file.pas, line N)', composed by the parser (the position is a
  compile-time constant) and defaulted so any caller that does not supply it
  still compiles.

  THE MESSAGE REPLACES 'Assertion failed', IT DOES NOT FOLLOW IT, and that was
  measured against fpc 3.2.2 rather than taken from the ticket, which had
  sketched it the other way:

    Assert(1=2, 'boom')     fpc ->  boom (af.pas, line 4).            rc 227
    Assert(1=2)             fpc ->  Assertion failed (afn.pas, line 3).  rc 227
    ...with uses sysutils   fpc ->  EAssertionFailed: boom (afs.pas, line 4)

  So the default printer appends a period and the hook path does not — the
  period belongs to the printer, not to the message. pxx said
  `Assertion failed: boom` with no position at all, which is a different line
  shape and not merely a missing suffix.
  feature-p-assertions-directive-and-position }
var text: AnsiString;
begin
  if cond then Exit;
  if msg = '' then text := 'Assertion failed' else text := msg;
  text := text + pos;
  { Installed hook wins (sysutils installs one that RAISES EAssertionFailed, so
    `try Assert(...) except` can run its handler). Unset — a program that does
    not use sysutils — keeps the print + Halt(227) below, which is exactly what
    FPC does in that case.

    THE HOOK GETS THE COMPOSED TEXT, position included. Passing the bare message
    here would leave sysutils' EAssertionFailed carrying LESS than the bare
    printer does, which is backwards — and FPC's exception message is the
    composed one. }
  if Assigned(AssertErrorProc) then
  begin
    AssertErrorProc(text);
    Exit;                          { a raising hook never returns; a print-only one may }
  end;
  writeln(text, '.');
  Halt(227);                       { FPC's assertion runtime error }
end;

function __pxxSwapU16(v: Word): Word;
begin
  Result := Word(((v shr 8) and $FF) or ((v and $FF) shl 8));
end;

function __pxxSwapI16(v: SmallInt): SmallInt;
begin
  Result := SmallInt(__pxxSwapU16(Word(v)));
end;

function __pxxSwapU32(v: Cardinal): Cardinal;
begin
  Result := ((v shr 24) and $FF) or ((v shr 8) and $FF00) or
            ((v and $FF00) shl 8) or ((v and $FF) shl 24);
end;

function __pxxSwapI32(v: LongInt): LongInt;
begin
  Result := LongInt(__pxxSwapU32(Cardinal(v)));
end;

function __pxxSwapU64(v: QWord): QWord;
begin
  Result := (QWord(__pxxSwapU32(Cardinal(v and $FFFFFFFF))) shl 32) or
            QWord(__pxxSwapU32(Cardinal(v shr 32)));
end;

function __pxxSwapI64(v: Int64): Int64;
begin
  Result := Int64(__pxxSwapU64(QWord(v)));
end;

function RolByte(const v: Byte; const n: Byte): Byte;
begin
  Result := Byte((v shl (n and 7)) or (v shr (8 - (n and 7))));
end;

function RorByte(const v: Byte; const n: Byte): Byte;
begin
  Result := Byte((v shr (n and 7)) or (v shl (8 - (n and 7))));
end;

function RolWord(const v: Word; const n: Byte): Word;
begin
  Result := Word((v shl (n and 15)) or (v shr (16 - (n and 15))));
end;

function RorWord(const v: Word; const n: Byte): Word;
begin
  Result := Word((v shr (n and 15)) or (v shl (16 - (n and 15))));
end;

function PopCnt(const v: Cardinal): Cardinal;
var x: Cardinal;
begin
  x := v - ((v shr 1) and $55555555);
  x := (x and $33333333) + ((x shr 2) and $33333333);
  x := (x + (x shr 4)) and $0F0F0F0F;
  x := x + (x shr 8);
  Result := (x + (x shr 16)) and 63;
end;

function PopCnt(const v: Byte): Byte;
begin
  Result := Byte(PopCnt(Cardinal(v)));
end;

function PopCnt(const v: Word): Word;
begin
  Result := Word(PopCnt(Cardinal(v)));
end;

function PopCnt(const v: QWord): QWord;
begin
  Result := PopCnt(Cardinal(v and $FFFFFFFF)) + PopCnt(Cardinal(v shr 32));
end;

function GetMemory(size: PtrUInt): Pointer;
begin
  GetMem(Result, size);
end;

procedure FreeMemory(p: Pointer);
begin
  FreeMem(p);
end;

function StrPas(p: PChar): AnsiString;
begin
  Result := AnsiString(p);
end;

procedure __pxxRunExitProcs;
type TExitHook = procedure;
var h: TExitHook;
begin
  while ExitProc <> nil do
  begin
    h := TExitHook(ExitProc);
    ExitProc := nil;
    h();
  end;
end;

function __pxxRolDWord(v: Cardinal; n: Integer): Cardinal;
begin
  n := n and 31;
  if n = 0 then Result := v
  else Result := (v shl n) or (v shr (32 - n));
end;

function __pxxRorDWord(v: Cardinal; n: Integer): Cardinal;
begin
  n := n and 31;
  if n = 0 then Result := v
  else Result := (v shr n) or (v shl (32 - n));
end;

function __pxxRolQWord(v: QWord; n: Integer): QWord;
begin
  n := n and 63;
  if n = 0 then Result := v
  else Result := (v shl n) or (v shr (64 - n));
end;

function __pxxRorQWord(v: QWord; n: Integer): QWord;
begin
  n := n and 63;
  if n = 0 then Result := v
  else Result := (v shr n) or (v shl (64 - n));
end;

type
  { Machine-word access at an arbitrary address. Declared rather than spelled
    `PNativeInt`, because the built-in pointer names are only registered from
    a TYPE position -- a bare cast in an expression does not reach
    EnsureBuiltinPtrAlias. builtinheap and builtinwide spell the same type
    `PMachineWord` too — deliberately NOT `PWord`, which is the builtin ^UInt16. }
  PMachineWord = ^NativeInt;

{ May the bulk loops below move a whole machine word at a time? x86 loads and
  stores at any address, so there the answer is only "is there a word to move";
  every other target we emit for either faults on a misaligned access or pays
  more for it than the byte loop costs, so there both ends must be aligned.
  Mirrors builtinheap's PXXWordCopyOk -- same rule, different unit (builtin has
  no `uses`). }
function __pxxWordsOk(d: Int64; s: Int64; n: Int64): Boolean;
begin
{$ifdef CPUX86_64}
  __pxxWordsOk := n >= SizeOf(NativeInt);
{$else}
{$ifdef CPU_I386}
  __pxxWordsOk := n >= SizeOf(NativeInt);
{$else}
  __pxxWordsOk := (n >= SizeOf(NativeInt)) and
                  (((d or s) and (SizeOf(NativeInt) - 1)) = 0);
{$endif}
{$endif}
end;

procedure __pxxMove(const Source; var Dest; Count: Integer);
var s, d, i, w, bmR: Int64;
begin
  if Count <= 0 then Exit;
  s := Int64(@Source);
  d := Int64(@Dest);
  w := SizeOf(NativeInt);
  { Overlap-safe: when Dest is above Source and the ranges overlap, copy
    backward so we don't clobber not-yet-copied bytes (memmove, not memcpy). }
  if (d > s) and (d < s + Count) then
  begin
    { Backward. Take the trailing bytes first so the word loop only ever
      touches d+i with i a multiple of w -- i.e. d's own alignment, which is
      what __pxxWordsOk was asked about. }
    i := Count;
    while (i > 0) and ((i and (w - 1)) <> 0) do
    begin
      i := i - 1;
      PByte(d + i)^ := PByte(s + i)^;
    end;
    if __pxxWordsOk(d, s, Count) then
      while i >= w do
      begin
        i := i - w;
        PMachineWord(d + i)^ := PMachineWord(s + i)^;
      end;
    while i > 0 do
    begin
      i := i - 1;
      PByte(d + i)^ := PByte(s + i)^;
    end;
  end
  else
  begin
{$ifdef CPUX86_64}
    { Forward is all `rep movsb` does, and forward is all that is left here. }
    bmR := __pxxblockmove(d, s, Int64(Count));
{$else}
    i := 0;
    if __pxxWordsOk(d, s, Count) then
      while i + w <= Count do
      begin
        PMachineWord(d + i)^ := PMachineWord(s + i)^;
        i := i + w;
      end;
    while i < Count do
    begin
      PByte(d + i)^ := PByte(s + i)^;
      i := i + 1;
    end;
{$endif}
  end;
end;

procedure __pxxFillChar(var X; Count: Integer; Value: Byte);
var d, i, k, w, wv, bmR: Int64;
begin
  if Count <= 0 then Exit;
  d := Int64(@X);
{$ifdef CPUX86_64}
  bmR := __pxxblockfill(d, Int64(Count), Int64(Value));
{$else}
  w := SizeOf(NativeInt);
  i := 0;
  if __pxxWordsOk(d, d, Count) then
  begin
    wv := 0;
    for k := 1 to w do wv := (wv shl 8) or Int64(Value);
    while i + w <= Count do
    begin
      PMachineWord(d + i)^ := wv;
      i := i + w;
    end;
  end;
  while i < Count do
  begin
    PByte(d + i)^ := Value;
    i := i + 1;
  end;
{$endif}
end;

procedure __pxxFillWord(var X; Count: Int64; Value: Word);
var d: PWord; i: Int64;
begin
  d := PWord(@X);
  for i := 0 to Count - 1 do d[i] := Value;
end;

procedure __pxxFillQWord(var X; Count: Int64; Value: QWord);
var d: PInt64; i: Int64;
begin
  d := PInt64(@X);
  for i := 0 to Count - 1 do d[i] := Int64(Value);
end;

procedure __pxxFillDWord(var X; Count: Integer; Value: Cardinal);
var d: PInt32; i: Integer;
begin
  { FPC FillDWord: Count is in 4-byte units }
  d := PInt32(@X);
  for i := 0 to Count - 1 do d[i] := Integer(Value);
end;

function __pxxCompareByte(const Buf1, Buf2; Len: Int64): Int64;
var a, b: PByte; i: Int64;
begin
  { FPC System.CompareByte: 0 if equal, else sign of first difference }
  a := PByte(@Buf1);
  b := PByte(@Buf2);
  __pxxCompareByte := 0;
  for i := 0 to Len - 1 do
    if a[i] <> b[i] then
    begin
      __pxxCompareByte := Int64(a[i]) - Int64(b[i]);
      Exit;
    end;
end;


type
  TVariantRecord = record
    VType: Int64;
    Payload: Int64;
  end;
  PVariantRecord = ^TVariantRecord;
  PDouble = ^Double;
  PAnsiString = ^AnsiString;

function VariantToStr(const v: Variant): AnsiString;
var
  p: PVariantRecord;
begin
  p := @v;
  if p^.VType = 16 then
  begin
    Result := '';     { VT_NULL converts quietly (owner 2026-12-10: keep the meta, convert on request) }
    Exit;
  end;
  if (p^.VType = 1) or (p^.VType = 2) then
    { VT_INT and VT_INT64 both hold an integer payload; VariantToInt64 already
      treats them alike — the str path must too, or a 64-bit-tagged int (e.g. a
      binop result) formats as the empty string. }
    Result := StrInt(p^.Payload, 0)
  else if p^.VType = 15 then
    Result := StrQWord(QWord(p^.Payload), 0)      { VT_QWORD: unsigned }
  else if p^.VType = 3 then
    Result := FloatToStr(PDouble(@p^.Payload)^)
  else if p^.VType = 4 then
    { VT_BOOL. Missing until 2026-08-13, so `s := v` on a boolean variant fell
      off this chain into the trailing '' — silently, while writeln(v) rendered
      True through the OTHER variant->text path. FPC prints True/False here.
      bug-a-variant-to-string-drops-the-boolean-tag }
    begin
      if p^.Payload <> 0 then Result := 'True' else Result := 'False';
    end
  else if p^.VType = 5 then
    Result := Chr(p^.Payload)
  else if p^.VType = 6 then
    Result := PAnsiString(@p^.Payload)^
  else if p^.VType = 8193 then
    { VT_PROMO_INT64: a promotable int too large for the inline tier. Its
      payload IS the exact decimal, held as a managed AnsiString — see
      compiler/builtin/promocore.pas. An inline-tier promo never reaches here;
      it is stored as an ordinary VT_INT64. }
    Result := PAnsiString(@p^.Payload)^
  else if p^.VType = 0 then
    Result := 'None'
  else if (p^.VType = 7) and Assigned(VarObjText) then
    Result := VarObjText(Pointer(NativeInt(p^.Payload)))
  else
    Result := '';
end;


procedure PXXCurOverflow;
begin
  PXXOverflow;
end;

{ A Currency is an Int64 that counts ten-thousandths. An expression with one
  keeps more digits than that until it is stored or written, as in fpc, which
  has 64 bits for them: here the unevaluated sum of two Doubles, in
  ten-thousandths, the same on every target.
  bug-p-a-currency-beyond-9e11-is-not-exact }
function PXXCurXNorm(a, b: Double): TPXXCurX;
var s: Double;
begin
  s := a + b;
  Result.lo := b - (s - a);
  Result.hi := s;
end;

function PXXCurXProd(a, b: Double): TPXXCurX;
{ a * b without an error }
var p, t, ah, al, bh, bl: Double;
begin
  p := a * b;
  t := 134217729.0 * a; ah := t - (t - a); al := a - ah;
  t := 134217729.0 * b; bh := t - (t - b); bl := b - bh;
  Result.hi := p;
  Result.lo := ((ah * bh - p) + ah * bl + al * bh) + al * bl;
end;

function PXXCurX(c: Int64): TPXXCurX;
var q: Int64; a, b: Double;
begin
  q := c div 4294967296;
  a := q; a := a * 4294967296.0;
  b := c - q * 4294967296;
  Result := PXXCurXNorm(a, b);
end;

function PXXCurXAdd(const a, b: TPXXCurX): TPXXCurX;
var s, v, e: Double;
begin
  s := a.hi + b.hi;
  v := s - a.hi;
  e := (a.hi - (s - v)) + (b.hi - v);
  Result := PXXCurXNorm(s, e + a.lo + b.lo);
end;

function PXXCurXNeg(const a: TPXXCurX): TPXXCurX;
begin
  Result.hi := -a.hi; Result.lo := -a.lo;
end;

function PXXCurXSub(const a, b: TPXXCurX): TPXXCurX;
begin
  Result := PXXCurXAdd(a, PXXCurXNeg(b));
end;

function PXXCurXTimes(const a, b: TPXXCurX): TPXXCurX;
var p: TPXXCurX;
begin
  p := PXXCurXProd(a.hi, b.hi);
  Result := PXXCurXNorm(p.hi, p.lo + (a.hi * b.lo + a.lo * b.hi));
end;

function PXXCurXOver(const a, b: TPXXCurX): TPXXCurX;
var q1, q2, q3: Double; r, q: TPXXCurX;
begin
  q.lo := 0;
  q1 := a.hi / b.hi;
  q.hi := q1; r := PXXCurXSub(a, PXXCurXTimes(b, q));
  q2 := r.hi / b.hi;
  q.hi := q2; r := PXXCurXSub(r, PXXCurXTimes(b, q));
  q3 := r.hi / b.hi;
  q := PXXCurXNorm(q1, q2);
  Result := PXXCurXNorm(q.hi, q.lo + q3);
end;

function PXXCurXInt(i: Int64): TPXXCurX;
var t: TPXXCurX;
begin
  t.hi := 10000.0; t.lo := 0;
  Result := PXXCurXTimes(PXXCurX(i), t);
end;

function PXXCurXReal(d: Double): TPXXCurX;
begin
  Result := PXXCurXProd(d, 10000.0);
end;

function PXXCurXMul(const a, b: TPXXCurX): TPXXCurX;
var t: TPXXCurX;
begin
  t.hi := 10000.0; t.lo := 0;
  Result := PXXCurXOver(PXXCurXTimes(a, b), t);
end;

function PXXCurXDiv(const a, b: TPXXCurX): TPXXCurX;
var t: TPXXCurX; z: Int64;
begin
  if b.hi = 0 then begin z := 0; z := 1 div z; end;
  t.hi := 10000.0; t.lo := 0;
  Result := PXXCurXOver(PXXCurXTimes(a, t), b);
end;

function PXXCurXTruncTo(const a: TPXXCurX; var rest: TPXXCurX): Int64;
{ the whole part, towards zero; what is left goes to rest, with a's sign }
var q, r: Int64;
begin
  if not ((a.hi > -9223372036854775809.0) and (a.hi < 9223372036854775808.0)) then
    PXXCurOverflow;
  if a.hi = -9223372036854775808.0 then
  begin
    { only the smallest one fits; a.lo is then 0 or above }
    q := Low(Int64);
  end
  else
    q := Trunc(a.hi);
  r := Trunc(a.lo);
  q := q + r;
  rest := PXXCurXSub(a, PXXCurX(q));
  { both halves were cut towards zero, in their own directions }
  while (a.hi > 0) and (rest.hi < 0) do begin q := q - 1; rest := PXXCurXSub(a, PXXCurX(q)); end;
  while (a.hi < 0) and (rest.hi > 0) do begin q := q + 1; rest := PXXCurXSub(a, PXXCurX(q)); end;
  PXXCurXTruncTo := q;
end;

function PXXCurXRound(const a: TPXXCurX): Int64;
{ to the nearest, a half to the even one }
var r, h: TPXXCurX; q: Int64;
begin
  q := PXXCurXTruncTo(a, r);
  h.lo := 0;
  if r.hi >= 0 then h.hi := -0.5 else h.hi := 0.5;
  h := PXXCurXAdd(r, h);
  if r.hi >= 0 then
  begin
    if (h.hi > 0) or ((h.hi = 0) and Odd(q)) then
    begin
      if q = High(Int64) then PXXCurOverflow;
      q := q + 1;
    end;
  end
  else if (h.hi < 0) or ((h.hi = 0) and Odd(q)) then
  begin
    if q = Low(Int64) then PXXCurOverflow;
    q := q - 1;
  end;
  PXXCurXRound := q;
end;

function PXXCurXUnits(const a: TPXXCurX): TPXXCurX;
var t: TPXXCurX;
begin
  t.hi := 10000.0; t.lo := 0;
  Result := PXXCurXOver(a, t);
end;

function PXXCurXToReal(const a: TPXXCurX): Double;
var u: TPXXCurX;
begin
  u := PXXCurXUnits(a);
  PXXCurXToReal := u.hi;
end;

function PXXCurXTrunc(const a: TPXXCurX): Int64;
var r: TPXXCurX;
begin
  PXXCurXTrunc := PXXCurXTruncTo(PXXCurXUnits(a), r);
end;

function PXXCurXRoundInt(const a: TPXXCurX): Int64;
begin
  PXXCurXRoundInt := PXXCurXRound(PXXCurXUnits(a));
end;

function PXXCurXCmp(const a, b: TPXXCurX): Integer;
begin
  if a.hi < b.hi then PXXCurXCmp := -1
  else if a.hi > b.hi then PXXCurXCmp := 1
  else if a.lo < b.lo then PXXCurXCmp := -1
  else if a.lo > b.lo then PXXCurXCmp := 1
  else PXXCurXCmp := 0;
end;

function PXXCurToReal(c: Int64): Double;
begin
  PXXCurToReal := PXXCurXToReal(PXXCurX(c));
end;

function PXXCurFromReal(d: Double): Int64;
begin
  PXXCurFromReal := PXXCurXRound(PXXCurXReal(d));
end;

function PXXCurText(c: Int64; decs: Integer): AnsiString;
{ with decs decimals, a half away from zero; more than four are zeros }
var u, p: QWord; s: AnsiString; i: Integer; neg: Boolean;
begin
  neg := c < 0;
  if neg then u := QWord(0) - QWord(c) else u := QWord(c);
  if decs < 0 then decs := 0;
  p := 1;
  for i := decs to 3 do p := p * 10;
  if p > 1 then u := (u + p div 2) div p;
  s := '';
  for i := 1 to decs - 4 do s := s + '0';
  i := decs; if i > 4 then i := 4;
  while i > 0 do
  begin
    s := Chr(48 + Integer(u mod 10)) + s; u := u div 10; i := i - 1;
  end;
  if decs > 0 then s := '.' + s;
  if u = 0 then s := '0' + s;
  while u > 0 do begin s := Chr(48 + Integer(u mod 10)) + s; u := u div 10; end;
  if neg then s := '-' + s;
  PXXCurText := s;
end;

function PXXCurFixed(c: Int64; width, decs: Integer): AnsiString;
var s: AnsiString;
begin
  s := PXXCurText(c, decs);
  while Length(s) < width do s := ' ' + s;
  PXXCurFixed := s;
end;

function PXXCurXFrac(const a: TPXXCurX): Double;
var r: TPXXCurX; q: Int64;
begin
  q := PXXCurXTruncTo(PXXCurXUnits(a), r);
  PXXCurXFrac := r.hi;
end;

function PXXCurXWhole(const a: TPXXCurX): Double;
begin
  PXXCurXWhole := PXXCurXTrunc(a);
end;

function PXXCurXSqr(const a: TPXXCurX): Double;
begin
  PXXCurXSqr := PXXCurXToReal(PXXCurXMul(a, a));
end;

function PXXCurXAbs(const a: TPXXCurX): Double;
begin
  if a.hi < 0 then PXXCurXAbs := -PXXCurXToReal(a) else PXXCurXAbs := PXXCurXToReal(a);
end;

function PXXCurSci(c: Int64; width: Integer): AnsiString;
{ as Write gives it without decimals: 19 digits, fewer in a narrower field }
var u, p: QWord; s, d: AnsiString; n, e, i: Integer; neg: Boolean;
begin
  neg := c < 0;
  if neg then u := QWord(0) - QWord(c) else u := QWord(c);
  d := '';
  p := u;
  while p > 0 do begin d := Chr(48 + Integer(p mod 10)) + d; p := p div 10; end;
  e := Length(d) - 5;
  n := width - 7;                    { the digits after the point }
  if (width <= 0) or (n > 18) then n := 18;
  if n < 1 then n := 1;
  if u = 0 then begin d := '0'; e := 0; end;
  if Length(d) > n + 1 then
  begin
    p := 1;
    for i := n + 2 to Length(d) do p := p * 10;
    u := (u + p div 2) div p;
    i := Length(d);
    d := '';
    while u > 0 do begin d := Chr(48 + Integer(u mod 10)) + d; u := u div 10; end;
    if Length(d) > n + 1 then e := e + 1;
  end;
  while Length(d) < n + 1 do d := d + '0';
  if neg then s := '-' else s := ' ';
  s := s + d[1] + '.';
  for i := 2 to n + 1 do s := s + d[i];
  s := s + 'E';
  if e < 0 then begin s := s + '-'; e := -e; end else s := s + '+';
  s := s + Chr(48 + e div 10) + Chr(48 + e mod 10);
  while Length(s) < width do s := ' ' + s;
  PXXCurSci := s;
end;

function PXXFloatText(value: Double; sigDigits: Integer): AnsiString;
var
  neg: Boolean;
  e10, p, i, k, sig: Integer;
  m, scaleLo, scaleHi: Double;
  p10: array[0..8] of Double;
  digits: Int64;
  ds, s: AnsiString;
begin
  sig := sigDigits;
  if sig < 1 then sig := 1;
  if value <> value then begin Result := 'NaN'; Exit; end;
  { Infinity first: the normalise loop below would not terminate on it. }
  if value > 1.7976931348623157e308 then begin Result := 'Inf'; Exit; end;
  if value < -1.7976931348623157e308 then begin Result := '-Inf'; Exit; end;
  if value = 0.0 then begin Result := '0'; Exit; end;
  neg := value < 0.0;
  if neg then value := -value;

  { Normalise into [1,10) and record the decimal exponent. Scaling one decade
    at a time would round up to 300 times on a denormal and lose the last
    digits outright (1e-300 came out as 9.99999999999999E-301); stepping by
    powers of two decades costs at most nine roundings for any finite double. }
  p10[0] := 1.0e1;   p10[1] := 1.0e2;   p10[2] := 1.0e4;   p10[3] := 1.0e8;
  p10[4] := 1.0e16;  p10[5] := 1.0e32;  p10[6] := 1.0e64;  p10[7] := 1.0e128;
  p10[8] := 1.0e256;
  m := value;
  e10 := 0;
  if m >= 10.0 then
  begin
    k := 256;
    for i := 8 downto 0 do
    begin
      if m >= p10[i] then begin m := m / p10[i]; e10 := e10 + k; end;
      k := k div 2;
    end;
  end
  else if m < 1.0 then
  begin
    { multiply up. `m * p10[i] < 10` keeps the mantissa from overshooting the
      window; the residual decade is settled by the loops below. }
    k := 256;
    for i := 8 downto 0 do
    begin
      if m * p10[i] < 10.0 then begin m := m * p10[i]; e10 := e10 - k; end;
      k := k div 2;
    end;
  end;
  { A scaled value can land a hair outside [1,10) — settle it exactly. }
  while m >= 10.0 do begin m := m / 10.0; e10 := e10 + 1; end;
  while m < 1.0 do begin m := m * 10.0; e10 := e10 - 1; end;

  { `sig` significant digits as an integer. Rounding can carry into the next
    power of ten (9.9999999999999999 -> 10), which is a shift, not a digit. }
  scaleLo := 1.0;
  for i := 2 to sig do scaleLo := scaleLo * 10.0;   { 10^(sig-1) }
  scaleHi := scaleLo * 10.0;                        { 10^sig     }
  digits := Round(m * scaleLo);
  if digits >= Round(scaleHi) then
  begin
    digits := digits div 10;
    e10 := e10 + 1;
  end;
  ds := StrInt(digits, 0);
  { trailing zeros carry no information in either form }
  i := Length(ds);
  while (i > 1) and (ds[i] = '0') do i := i - 1;
  ds := Copy(ds, 1, i);

  { `p` is where the decimal point sits: the count of digits before it. }
  p := e10 + 1;

  if (p > sig) or (p < -4) then
  begin
    { exponential. FPC writes `1E20` / `1.23E-7` — a sign only when negative,
      and no zero padding of the exponent. }
    if Length(ds) > 1 then s := Copy(ds, 1, 1) + '.' + Copy(ds, 2, Length(ds) - 1)
    else s := ds;
    if p - 1 >= 0 then s := s + 'E' + StrInt(p - 1, 0)
    else s := s + 'E-' + StrInt(1 - p, 0);
  end
  else if p <= 0 then
  begin
    { 0.000123456 — the leading zeros are part of the fixed form }
    s := '0.';
    for i := 1 to -p do s := s + '0';
    s := s + ds;
  end
  else if p >= Length(ds) then
  begin
    { the significant digits ran out before the decimal point: pad with zeros
      and emit no fraction at all (100.0 -> `100`, not `100.0`) }
    s := ds;
    for i := Length(ds) + 1 to p do s := s + '0';
  end
  else
    s := Copy(ds, 1, p) + '.' + Copy(ds, p + 1, Length(ds) - p);

  if neg then s := '-' + s;
  Result := s;
end;

function VariantToStrPas(const v: Variant): AnsiString;
{ See the interface note. Built ON TOP of VariantToStr so the two cannot drift
  on any tag but the two they are meant to differ on: nothing at all, and a
  Double, which Python writes as 20.0 and 1e+20.
  bug-p-a-double-in-a-variant-has-pythons-text }
var p: PVariantRecord;
begin
  p := @v;
  if p^.VType = 0 then Result := ''
  else if p^.VType = 3 then Result := PXXFloatText(PDouble(@p^.Payload)^, 15)
  else Result := VariantToStr(v);
end;


function VariantTagName(t: Int64): AnsiString;
begin
  if t = 0 then Result := 'None'
  else if (t = 1) or (t = 2) or (t = 15) then Result := 'an integer'
  else if t = 16 then Result := 'Null'
  else if t = 3 then Result := 'a float'
  else if t = 4 then Result := 'a boolean'
  else if t = 5 then Result := 'a character'
  else if t = 6 then Result := 'a string'
  else if t = 7 then Result := 'an object'
  else if (t >= 8192) and (t <= 8199) then Result := 'a promotable integer'
  else Result := 'an unknown tag';
end;

{ Pascal Variant arithmetic converts a STRING or CHAR operand to a NUMBER, and
  raises EVariantError when the text is not numeric -- FPC's rule, and the same
  one VariantToInt64's VT_STRING arm below already implements for `i := v`. The
  binop path never called it, so `v('15') - 3` read the ANSISTRING HANDLE as an
  integer and answered a heap address, while `v('5') - 3` answered 50, the char
  ordinal (bug-p-variant-arithmetic-on-a-string-reads-the-payload-as-a-number).

  Returns src UNTOUCHED for every other tag, so the caller can call it
  unconditionally on both operands; dst is a caller-owned 16-byte scratch
  variant that outlives the operation. An integer-looking string coerces to
  VT_INT64 and a fractional one to VT_DOUBLE, which is what makes `'5' + 2.5`
  come out 7.5 rather than 7: the existing dispatch promotes to double as soon
  as either side carries VT_DOUBLE.

  NilPy does NOT come through here -- the emitter only calls it when
  PyProgramMode is off -- because Python's rules are different in every one of
  these cases ('5' * 3 is '555', '5' + 3 is a TypeError). }
function PXXVarNumCoerce(src, dst: Pointer): Pointer;
var
  p, d: PVariantRecord;
  txt: AnsiString;
  iv: Int64;
  dv: Double;
  vcode: Integer;
begin
  Result := src;
  p := PVariantRecord(src);
  if p^.VType = 4 then
  begin
    { VT_BOOL: True counts as -1, as in every conversion of a Variant. It stays
      a Boolean, for `and`, `or` and `xor` of two of them.
      bug-p-variant-arithmetic-with-booleans-fractions-and-hexadecimal-text }
    d := PVariantRecord(dst);
    d^.VType := 4;
    d^.Payload := 0;
    if p^.Payload <> 0 then
      if PXXVarTrueIsOne then d^.Payload := 1 else d^.Payload := -1;
    Result := dst;
    Exit;
  end;
  if (p^.VType <> 5) and (p^.VType <> 6) then Exit;   { not VT_CHAR / VT_STRING }
  if p^.VType = 5 then
    txt := Chr(Byte(p^.Payload))                      { VT_CHAR: its one character, as text }
  else
    txt := PAnsiString(@p^.Payload)^;                 { VT_STRING }
  d := PVariantRecord(dst);
  { `1 + '$10'`: no number here, as in FPC; an integer operator takes it }
  vcode := 1;
  iv := 1;
  while (iv <= Length(txt)) and (txt[iv] in [' ', #9, '+', '-', '0'..'9']) do Inc(iv);
  if iv > Length(txt) then Val(txt, iv, vcode);
  if vcode = 0 then
  begin
    d^.VType := 2;                                    { VT_INT64 }
    d^.Payload := iv;
    Result := dst;
    Exit;
  end;
  ValFloat(txt, dv, vcode);
  if vcode = 0 then
  begin
    d^.VType := 3;                                    { VT_DOUBLE }
    PDouble(@d^.Payload)^ := dv;
    Result := dst;
    Exit;
  end;
  PXXVariantError('cannot convert string to a number');
end;

function PXXVarNeg(const v: Variant): Variant;
{ `-v`. -Low(Int64) is itself and -True is -1, as in FPC; a product with -1
  gives a Double and 1. Keeps the sign of a zero.
  bug-p-minus-of-a-variant-low-int64-or-true }
var iv: Int64;
begin
  if PVariantRecord(@v)^.VType = 4 then
  begin
    iv := 0;
    if PVariantRecord(@v)^.Payload <> 0 then iv := -1;
    Result := iv;
  end
  else if PVariantRecord(@v)^.VType in [1, 2] then
  begin
    iv := PVariantRecord(@v)^.Payload;
    iv := -iv;
    Result := iv;
  end
  else
    Result := v * (-1);
end;

function PXXVarIntCoerce(src, dst: Pointer): Pointer;
{ The same for an operator on integers (div, mod, and, or, xor, shl, shr): a
  fraction is rounded, and text has to be an integer. }
var
  p, d: PVariantRecord;
  txt: AnsiString;
  iv: Int64;
  vcode: Integer;
begin
  p := PVariantRecord(src);
  d := PVariantRecord(dst);
  if p^.VType = 3 then
    iv := Round(PDouble(@p^.Payload)^)
  else if (p^.VType = 5) or (p^.VType = 6) then
  begin
    if p^.VType = 5 then txt := Chr(Byte(p^.Payload))
    else txt := PAnsiString(@p^.Payload)^;
    Val(txt, iv, vcode);
    if vcode <> 0 then PXXVariantError('cannot convert string to a number');
  end
  else
  begin
    Result := PXXVarNumCoerce(src, dst);
    Exit;
  end;
  d^.VType := 2;
  d^.Payload := iv;
  Result := dst;
end;

procedure PXXVarRecConv(p: Pointer; what: Integer; var s: AnsiString; var i: Int64; var d: Double);
begin
  if what = 0 then s := PVarRecVariant(p)^
  else if what = 1 then i := PVarRecVariant(p)^
  else d := PVarRecVariant(p)^;
end;

procedure PXXVarRecUse;
begin
  PXXVarRecHook := @PXXVarRecConv;
end;

function PXXVarIntOverflows(a, b: Int64; opTk: NativeInt): Boolean;
{ a + b, a - b or a * b (opTk 70, 71, 72) does not fit 64 bits }
var r: Int64;
begin
  Result := False;
  if (a >= -$40000000) and (a <= $40000000) and (b >= -$40000000) and (b <= $40000000) then Exit;
  if opTk = 70 then
  begin
    r := a + b;
    Result := ((a xor r) and (b xor r)) < 0;
  end
  else if opTk = 71 then
  begin
    r := a - b;
    Result := ((a xor b) and (a xor r)) < 0;
  end
  else if (a <> 0) and (b <> 0) then
  begin
    { the quotient of Low(Int64) and -1 is none }
    if a = -1 then Result := b = Low(Int64)
    else if b = -1 then Result := a = Low(Int64)
    else
    begin
      r := a * b;
      Result := r div b <> a;
    end;
  end;
end;

function PXXVarBinOpPas(dest: Pointer; left: Pointer; right: Pointer; opTk: NativeInt; isCompare: NativeInt): Int64;
{ PASCAL's Variant binop. PXXVarBinOp is the raw dispatch that i386, arm32,
  aarch64 and riscv32 call for IR_VAR_BINOP; this wrapper puts FPC's rule in
  front of it, and the backends select it whenever the program is not NilPy.

  The rule has two halves and the raw dispatch gets both wrong:

    * `+` CONCATENATES only when BOTH operands are stringy. PXXVarBinOp takes
      its concat arm when EITHER is, so `'5' + 3` was '5' and `5 + '3'` was
      '3' — it rendered the stringy side and dropped the other.
    * every OTHER arithmetic operator converts a stringy operand to a number.
      PXXVarBinOp has no coercion at all, so `-`, `*` and `/` read the payload
      raw: a VT_CHAR's ordinal (`'5' - 3` = 50) and, far worse, a VT_STRING's
      ANSISTRING HANDLE — `'15' - 3` answered a heap address, a different one
      every run, on every target that routes through here.

  x86-64 hand-emits the same two halves in EmitVarBinOp and was fixed on
  2026-08-20 (bug-p-variant-arithmetic-on-a-string-reads-the-payload-as-a-number);
  this is the cross backends' half (all five call it: i386, aarch64, arm32,
  riscv32 and xtensa -- named rather than counted, because a count is what
  went stale here: bug-a-target-enumerations-in-comments-are-stale-and-one-of-them-hid-a-live-bug).

  NilPy must NOT reach this: Python's rules for these pairs are different in
  every case ('5' * 3 is '555', '5' + 3 is a TypeError). The choice is made at
  EMIT time from PyProgramMode, which is exactly what a shared runtime helper
  cannot see — so it is made by choosing WHICH helper to call, rather than by a
  runtime flag the frontend would have to set.
  bug-a-pxxvarbinop-carries-the-same-string-arithmetic-defect-as-x86-64-did }
var
  la, ra: TVariantRecord;
  lp, rp: Pointer;
  lStr, rStr, bothBool: Boolean;
  dr: PVariantRecord;
  effOp: NativeInt;
  lval: Int64;
begin
  lp := left;
  rp := right;
  { tkShr = 119. Pascal's `shr` is a LOGICAL shift — `Int64(-12) shr 1` is
    9223372036854775802, not -6 — and a Variant must answer what the same
    operator answers on a static operand. The raw dispatch's `shr` is
    ARITHMETIC because that is Python's `>>`, so this wrapper substitutes the
    out-of-band opcode 1119 that VarBitwiseInt reads as "logical". The choice
    is made HERE for the same reason the string rule is: the runtime cannot see
    PyProgramMode, so the language is expressed by WHICH entry point ran.
    x86-64 never reaches this — it hand-emits shr vs sar in EmitVarBinOp off
    the same flag, and the two must move together.
    bug-a-variant-shr-is-arithmetic-where-static-shr-is-logical }
  effOp := opTk;
  if opTk = 119 then effOp := 1119;
  { NULL PROPAGATION, ahead of everything else -- FPC's rule, inherited from OLE
    and shared with SQL: an ARITHMETIC operator with a Null operand yields Null.
    pxx read VT_EMPTY's payload as 0 and carried on, so `Null + 5` was 5 and
    `Null * 5` was 0: a missing value silently became a real one, which is the
    single failure mode Null exists to prevent. A Null column summed into a
    total contributed 0 and the total looked plausible.

    Ahead of the coercion below on purpose -- PXXVarNumCoerce would see a
    non-stringy tag, return it untouched, and the numeric dispatch would then
    read the 0 payload. Comparison is NOT affected and must not be: FPC answers
    False for `Null = 5` and True for `Null <> 5`, which the raw dispatch
    already does.

    VT_EMPTY spells BOTH `Null` and `Unassigned` in this implementation, and
    that is fine here rather than an approximation to apologise for: measured
    against fpc 3.2.2, `Unassigned + 5` is not 5 either -- it is Unassigned. FPC
    propagates both, each as itself, so one tag propagating gives the right
    ANSWER for both. The residual difference is only which of
    VarIsNull/VarIsEmpty says True afterwards, and that approximation is
    pre-existing and already documented in lib/rtl/variants.pas' header.
    bug-a-null-does-not-propagate-through-variant-arithmetic }
  { ...and since VT_NULL exists, both no-value kinds go to one pair of helpers
    that x86-64's inline EmitVarBinOp calls too: ordering for a comparison
    (Unassigned < Null < any value) and FPC's propagation for an operator,
    three-valued `and`/`or` included. feature-a-a-variant-has-no-null-tag }
  if (PVariantRecord(left)^.VType = 0) or (PVariantRecord(right)^.VType = 0) or
     (PVariantRecord(left)^.VType = 16) or (PVariantRecord(right)^.VType = 16) then
  begin
    if isCompare = 1 then
      Result := PXXVarNoValueCmp(left, right, opTk)
    else
      Result := PXXVarNoValueOp(dest, left, right, opTk);
    Exit;
  end;
  lStr := (PVariantRecord(left)^.VType = 5) or (PVariantRecord(left)^.VType = 6);
  rStr := (PVariantRecord(right)^.VType = 5) or (PVariantRecord(right)^.VType = 6);
  if isCompare = 0 then
  begin
    { tkPlus = 70. Both stringy and `+` is the one case that stays a concat;
      hand the raw dispatch the ORIGINAL operands so its string arm fires. }
    if not ((opTk = 70) and lStr and rStr) then
    begin
      if (opTk = 70) or (opTk = 71) or (opTk = 72) or (opTk = 73) then   { + - * / }
      begin
        lp := PXXVarNumCoerce(left, @la);
        rp := PXXVarNumCoerce(right, @ra);
      end
      else
      begin
        lp := PXXVarIntCoerce(left, @la);
        rp := PXXVarIntCoerce(right, @ra);
      end;
    end;
  end
  else
  begin
    { COMPARISON, third half of the same rule -- and the one this wrapper used to
      skip outright, which made `v(1) = v('1')` answer FALSE where FPC answers
      TRUE. Silent wrong boolean: the comparison does not fail, it answers, and
      it answers the safe-looking False, so a filter over variants that arrived
      from text simply matches nothing.

      Coerce when EXACTLY ONE side is stringy. Both stringy is a genuine string
      comparison ('ab' < 'ac') and must keep the raw dispatch's string arm;
      neither stringy is already numeric and PXXVarNumCoerce would be a no-op on
      both. Exactly one is the mixed case FPC converts -- and when the text does
      not parse, PXXVarNumCoerce raises, which is also FPC's answer for
      `v('ab') = v(2)`. Refusing to compare incomparables is a real answer;
      silently saying "not equal" was not.
      bug-a-a-variant-comparison-does-not-coerce-a-stringy-operand }
    if lStr <> rStr then
    begin
      lp := PXXVarNumCoerce(left, @la);
      rp := PXXVarNumCoerce(right, @ra);
    end;
  end;
  { too large for 64 bits: a Double, as in FPC
    bug-p-variant-integer-arithmetic-wraps }
  if (isCompare = 0) and (opTk >= 70) and (opTk <= 72) then
    if (PVariantRecord(lp)^.VType in [1, 2, 4, 15]) and (PVariantRecord(rp)^.VType in [1, 2, 4, 15]) then
      if PXXVarIntOverflows(PVariantRecord(lp)^.Payload, PVariantRecord(rp)^.Payload, opTk) then
      begin
        lval := PVariantRecord(lp)^.Payload;
        la.VType := 3;
        PDouble(@la.Payload)^ := lval;
        lp := @la;
      end;
  { two Booleans under and/or/xor stay a Boolean, as in FPC }
  bothBool := (isCompare = 0) and ((opTk = 30) or (opTk = 31) or (opTk = 117)) and
              (PVariantRecord(left)^.VType = 4) and (PVariantRecord(right)^.VType = 4);
  Result := PXXVarBinOp(dest, lp, rp, effOp, isCompare);
  if bothBool then
  begin
    PVariantRecord(dest)^.VType := 4;
    PVariantRecord(dest)^.Payload := Ord(PVariantRecord(dest)^.Payload <> 0);
  end;
end;

function VariantToInt64(const v: Variant): Int64;
var
  p: PVariantRecord;
  vcode: Integer;
begin
  p := @v;
  if p^.VType = 4 then
    { VT_BOOL -> OLE's VARIANT_TRUE: True is -1, not 1. FPC's rule, adopted
      2026-08-13 (user) — it is self-consistent across the whole variant
      conversion table (Int64 -1, Byte 255, Double -1.0) and is what every OLE
      consumer expects. Scoped to the VARIANT conversion: Ord(True) and
      Integer(someBooleanVar) stay 1, exactly as in FPC.

      NilPy MUST NOT reach this: Python's True IS 1 (sum([True, True]) == 2),
      and pylib's four direct calls here were rerouted to pyvar_to_int in the
      same change. The lowering seam keeps every other NilPy path on pylib's
      helper set. bug-p-variant-to-int-and-char-conversion-diverges-from-fpc }
    begin
      if p^.Payload <> 0 then Result := -1 else Result := 0;
    end
  else if (p^.VType = 1) or (p^.VType = 2) or (p^.VType = 15) then
    Result := p^.Payload       { VT_QWORD: the same 64 bits, which `q := v` wants }
  else if p^.VType = 16 then
    Result := 0       { VT_NULL converts quietly (owner 2026-12-10: keep the meta, convert on request) }
  else if p^.VType = 3 then
    { ROUND, not Trunc: FPC's variant conversion table rounds half-to-even, so
      `i := v` with v = 2.75 is 3 and with v = 3.5 is 4. Truncating answered 2
      and 3 -- a silent integer off by one, through every integer target, since
      Byte/Word/SmallInt/Integer/Int64 all narrow from this one helper.

      Same VARIANT-conversion scope as the VT_BOOL rule above: a plain
      `Trunc(2.75)` on a Double variable is still 2. And NilPy still truncates,
      because Python's int(2.75) is 2 -- it does not reach here, pylib routes to
      pyvar_to_int.
      bug-a-a-double-variant-converts-to-an-integer-by-truncating }
    Result := Round(PDouble(@p^.Payload)^)
  else if p^.VType = 0 then
    Result := 0
  else if p^.VType = 8193 then
  begin
    { VT_PROMO_INT64 holds a value that did NOT fit the inline tier, so by
      construction it does not fit an Int64 either. Truncating it is the defect
      the promotable int exists to remove — assign to a PromoInt instead. }
    PXXVariantError('promotable integer ' + PAnsiString(@p^.Payload)^ +
                    ' does not fit an Int64');
  end
  else if (p^.VType = 6) or (p^.VType = 5) then
  begin
    { VT_STRING. FPC PARSES it -- measured, not assumed: `i := v` with v='42'
      yields 42 and v='abc' raises EVariantError. NilPy does NOT come through
      here (it has pylib's pyvar_to_int, which raises a Python TypeError for
      any string); this helper is the Pascal path and follows Pascal.

      VT_CHAR (5) parses TOO, and used to sit up in the integer branch above
      answering its ORDINAL. That made one value convert two ways depending on
      how it was written:

        v := '7';          i := v;   { 55 -- the character code }
        s := '7'; v := s;  i := v;   {  7 }

      because a one-character string LITERAL is boxed as VT_CHAR and a string
      VARIABLE as VT_STRING. FPC has no char variant at all — `v := c` with
      c: Char gives VarType 256, varString — so it answers 7 for both, and
      raises for v := 'a' exactly as the string branch does here.
      Whatever the dialect decides about a char variant, the two spellings of
      one value must agree; text is the reading that also matches FPC.
      bug-a-a-char-variant-converts-to-its-ordinal-not-its-text }
    if p^.VType = 5 then
      Val(Chr(Byte(p^.Payload)), Result, vcode)
    else
      Val(PAnsiString(@p^.Payload)^, Result, vcode);
    if vcode <> 0 then
      PXXVariantError('cannot convert string to integer');
  end
  else
  begin
    PXXVariantError('variant holds ' + VariantTagName(p^.VType) +
                    ', an integer was required');
  end;
end;

function VariantToDouble(const v: Variant): Double;
var
  p: PVariantRecord;
  vcode: Integer;
begin
  p := @v;
  if p^.VType = 3 then
    Result := PDouble(@p^.Payload)^
  else if p^.VType = 4 then
    { VARIANT_TRUE = -1 here too — the whole point of adopting FPC's rule is
      that it is consistent across the table (Double(True) = -1.0). See
      VariantToInt64. }
    begin
      if p^.Payload <> 0 then Result := -1.0 else Result := 0.0;
    end
  else if (p^.VType = 1) or (p^.VType = 2) then
    Result := p^.Payload
  else if p^.VType = 15 then
    Result := QWord(p^.Payload)                    { VT_QWORD: unsigned }
  else if p^.VType = 16 then
    Result := 0.0     { VT_NULL converts quietly (owner 2026-12-10: keep the meta, convert on request) }
  else if p^.VType = 0 then
    Result := 0.0
  else if (p^.VType = 6) or (p^.VType = 5) then
  begin
    { FPC coerces a numeric string here too (v='2.5' -> 2.50, measured).
      VT_CHAR joins it for the reason spelled out in VariantToInt64: the same
      one-character value must not convert two ways depending on whether it was
      written as a literal or through a variable. }
    if p^.VType = 5 then
      ValFloat(Chr(Byte(p^.Payload)), Result, vcode)
    else
      ValFloat(PAnsiString(@p^.Payload)^, Result, vcode);
    if vcode <> 0 then
    begin
      PXXVariantError('cannot convert string to float');
    end;
  end
  else
  begin
    PXXVariantError('variant holds ' + VariantTagName(p^.VType) +
                    ', a float was required');
  end;
end;

function VariantToBool(const v: Variant): Boolean;
var
  p: PVariantRecord;
  vbTxt: AnsiString;
  vbInt: Int64;
  vbDbl: Double;
  vbCode: Integer;
begin
  { PASCAL rules. This once carried Python's truthiness while NilPy was still
    routed through it; NilPy now has pylib's pyvar_to_bool. FPC RAISES for a
    string here (`b := v` with v='' is EVariantError, measured) rather than
    treating '' as false, and 0.0 is False. }
  p := @v;
  if p^.VType = 3 then
    Result := PDouble(@p^.Payload)^ <> 0.0
  else if p^.VType = 0 then
    Result := False
  else if p^.VType = 16 then
    Result := False   { VT_NULL converts quietly (owner 2026-12-10: keep the meta, convert on request) }
  else if (p^.VType = 5) or (p^.VType = 6) then
  begin
    { STRINGY -> Boolean. This arm used to refuse every string outright, on the
      strength of a measurement that only covered the EMPTY one: '' does raise
      in FPC, and so does 'zz', but 'True' converts. A one-value measurement had
      become a whole-tag rule, and it killed programs on the exact spelling a
      Boolean arrives in from a config file or a query result.

      FPC's rule, measured across 21 spellings: the two keywords
      case-insensitively and WITHOUT trimming (' true' raises), else parse it as
      a number and test against zero ('2.5' is True, '0.0' is False), else
      raise. The number half is PXXVarNumCoerce's own Val -> ValFloat ladder, so
      the two cannot disagree about what numeric text is.

      VT_CHAR joins as its ONE-CHARACTER text: pxx has a char variant and FPC
      does not (`v := c` gives FPC a varString), so there is no oracle, and
      treating it as a 1-character string is both the coherent reading and what
      PXXVarNumCoerce already does with the tag.

      NilPy does not reach here -- pylib's pyvar_to_bool keeps Python's
      truthiness, where '' is False and 'zz' is True.
      bug-a-a-string-variant-never-converts-to-a-boolean }
    if p^.VType = 5 then
      vbTxt := Chr(Byte(p^.Payload))
    else
      vbTxt := PAnsiString(@p^.Payload)^;
    if __pxxSameNameCI(vbTxt, 'true') then
      Result := True
    else if __pxxSameNameCI(vbTxt, 'false') then
      Result := False
    else
    begin
      Val(vbTxt, vbInt, vbCode);
      if vbCode = 0 then
        Result := vbInt <> 0
      else
      begin
        ValFloat(vbTxt, vbDbl, vbCode);
        if vbCode = 0 then
          Result := vbDbl <> 0.0
        else
        begin
          PXXVariantError('cannot convert a string to boolean');
          Result := False;
        end;
      end;
    end;
  end
  else if p^.VType = 7 then
  begin
    PXXVariantError('cannot convert ' + VariantTagName(p^.VType) +
                    ' to boolean');
    Result := False;
  end
  else
    Result := p^.Payload <> 0;
end;

function VariantToChar(const v: Variant): Char;
var
  p: PVariantRecord;
  s: AnsiString;
begin
  p := @v;
  if p^.VType = 6 then
  begin
    s := PAnsiString(@p^.Payload)^;
    if s = '' then Result := #0 else Result := s[1];
  end
  else
    Result := Chr(p^.Payload and $FF);
end;

function VariantToCharFPC(const v: Variant): Char;
{ See the interface note. Deliberately built ON TOP of VariantToStr rather than
  duplicating the tag walk: FPC's rule IS "render, then index", and the two
  staying in step is the whole point — the boolean row (Char(True) = 'T') only
  works because VariantToStr learned VT_BOOL in this same change. }
var
  p: PVariantRecord;
  s: AnsiString;
begin
  p := @v;
  if p^.VType = 0 then
  begin
    { FPC raises here, and its message names String rather than Char — the
      diagnostic leaks the intermediate step. Reproduced verbatim: under a
      parity flag the error text is part of the behaviour being matched. }
    PXXVariantError('Could not convert variant of type (Null) into type (String)');
  end;
  s := VariantToStr(v);
  if s = '' then Result := #0 else Result := s[1];
end;


{ The body sits OUTSIDE the CPURISCV32/CPUXTENSA guard below, and deliberately:
  the declaration is unguarded, and a declaration whose body compiles out is
  bug-a-builtin-pas-calls-a-declaration-that-esp-compiles-out -- named in this
  file's own header thirty lines up. A cache hint has nothing target-specific to
  guard anyway. }
procedure Prefetch(const mem);
begin
  { deliberately empty -- see the declaration }
end;

{ The Index/Compare family. See the declaration block for the measured
  semantics; the only thing worth repeating here is that CompareByte's result
  is a DIFFERENCE and not a sign. }

function IndexByte(const buf; len: SizeInt; b: Byte): SizeInt;
var p: PByte; i: SizeInt;
begin
  IndexByte := -1;
  p := PByte(@buf);
  i := 0;
  while i < len do
  begin
    if p[i] = b then begin IndexByte := i; Exit; end;
    i := i + 1;
  end;
end;

function IndexChar(const buf; len: SizeInt; b: Char): SizeInt;
begin
  IndexChar := IndexByte(buf, len, Byte(Ord(b)));
end;

function IndexWord(const buf; len: SizeInt; b: Word): SizeInt;
var p: PWord; i: SizeInt;
begin
  IndexWord := -1;
  p := PWord(@buf);
  i := 0;
  while i < len do
  begin
    if p[i] = b then begin IndexWord := i; Exit; end;
    i := i + 1;
  end;
end;

function IndexDWord(const buf; len: SizeInt; b: DWord): SizeInt;
var p: PDWord; i: SizeInt;
begin
  IndexDWord := -1;
  p := PDWord(@buf);
  i := 0;
  while i < len do
  begin
    if p[i] = b then begin IndexDWord := i; Exit; end;
    i := i + 1;
  end;
end;

function IndexQWord(const buf; len: SizeInt; b: QWord): SizeInt;
var p: PQWord; i: SizeInt;
begin
  IndexQWord := -1;
  p := PQWord(@buf);
  i := 0;
  while i < len do
  begin
    if p[i] = b then begin IndexQWord := i; Exit; end;
    i := i + 1;
  end;
end;

function CompareByte(const buf1, buf2; len: SizeInt): SizeInt;
var p1, p2: PByte; i: SizeInt;
begin
  CompareByte := 0;
  p1 := PByte(@buf1);
  p2 := PByte(@buf2);
  i := 0;
  while i < len do
  begin
    if p1[i] <> p2[i] then
    begin
      { the DIFFERENCE, widened before subtracting so a Byte pair cannot wrap }
      CompareByte := SizeInt(p1[i]) - SizeInt(p2[i]);
      Exit;
    end;
    i := i + 1;
  end;
end;

function CompareWord(const buf1, buf2; len: SizeInt): SizeInt;
var p1, p2: PWord; i: SizeInt;
begin
  CompareWord := 0;
  p1 := PWord(@buf1);
  p2 := PWord(@buf2);
  i := 0;
  while i < len do
  begin
    if p1[i] <> p2[i] then
    begin
      CompareWord := SizeInt(p1[i]) - SizeInt(p2[i]);
      Exit;
    end;
    i := i + 1;
  end;
end;

function CompareDWord(const buf1, buf2; len: SizeInt): SizeInt;
var p1, p2: PDWord; i: SizeInt;
begin
  CompareDWord := 0;
  p1 := PDWord(@buf1);
  p2 := PDWord(@buf2);
  i := 0;
  while i < len do
  begin
    if p1[i] <> p2[i] then
    begin
      CompareDWord := SizeInt(p1[i]) - SizeInt(p2[i]);
      Exit;
    end;
    i := i + 1;
  end;
end;

{$ifndef CPURISCV32}
{$ifndef CPUXTENSA}
function InterLockedIncrement(var Target: LongInt): LongInt;
begin
  Result := LongInt(__pxxatomic_add(@Target, 1)) + 1;
end;

function InterLockedDecrement(var Target: LongInt): LongInt;
begin
  Result := LongInt(__pxxatomic_add(@Target, -1)) - 1;
end;

function InterLockedExchange(var Target: LongInt; Source: LongInt): LongInt;
begin
  Result := LongInt(__pxxatomic_xchg(@Target, Source));
end;

function InterLockedExchangeAdd(var Target: LongInt; Source: LongInt): LongInt;
begin
  Result := LongInt(__pxxatomic_add(@Target, Source));
end;

function InterLockedCompareExchange(var Target: LongInt;
                                    NewValue, Comperand: LongInt): LongInt;
begin
  { ARGUMENT ORDER: FPC takes (new, expected), the intrinsic takes
    (expected, new). Swapping them is the whole point of the wrapper. }
  Result := LongInt(__pxxatomic_cas(@Target, Comperand, NewValue));
end;

{$IFDEF CPU64}
function InterLockedIncrement64(var Target: Int64): Int64;
begin
  Result := __pxxatomic_add64(@Target, 1) + 1;
end;

function InterLockedDecrement64(var Target: Int64): Int64;
begin
  Result := __pxxatomic_add64(@Target, -1) - 1;
end;

function InterLockedExchange64(var Target: Int64; Source: Int64): Int64;
begin
  Result := __pxxatomic_xchg64(@Target, Source);
end;

function InterLockedExchangeAdd64(var Target: Int64; Source: Int64): Int64;
begin
  Result := __pxxatomic_add64(@Target, Source);
end;

function InterLockedCompareExchange64(var Target: Int64;
                                      NewValue, Comperand: Int64): Int64;
begin
  Result := __pxxatomic_cas64(@Target, Comperand, NewValue);
end;
{$ENDIF}
{$endif}
{$endif}

function FloatToExpStr(v: Double): AnsiString;
{ Decimal exponent form, for magnitudes the Int64 digit split cannot hold. The
  mantissa is normalised into [1,10) and formatted by FloatToStr itself, which
  is then in range by construction — one formatting rule, not two. A mantissa
  of exactly `1.0` loses its `.0` so the result reads `1e+19` the way Python
  writes it rather than `1.0e+19`, and the exponent is padded to two digits for
  the same reason. }
var neg: Boolean; e, i: Integer; m, es: AnsiString;
begin
  { NaN and infinities first. FloatToStr's own header already warns that "the
    normalise loop in FloatToExpStr would not terminate on an infinity" — that
    guard was added THERE and never here, so every caller that reaches this
    routine first (Str with no width, and any magnitude the Int64 digit split
    cannot hold) hung instead: `Inf / 10.0` is still Inf, and a NaN fails both
    `>= 10.0` and `< 1.0` so it falls out with e = 0 and then formats garbage.
    Same spelling as FloatToStr, which is the one this delegates to anyway
    (bug-a-writeln-of-a-non-finite-double-hangs). }
  if v <> v then begin Result := 'NaN'; Exit; end;
  if v > 1.7976931348623157e308 then begin Result := 'Inf'; Exit; end;
  if v < -1.7976931348623157e308 then begin Result := '-Inf'; Exit; end;
  neg := v < 0;
  if neg then v := -v;
  e := 0;
  { DEAD END, do not retry as-is: normalising by binary decomposition of the
    exponent (step 256,128,…,1 through 10^step) was tried to cut the rounding
    these one-decade loops accumulate. It improved some values (1e-16, 1.5e-25
    became exact) and made others WORSE — 1e300 went from 1.000000000000001e+300
    to 9.999999999999995e+299, because dividing by an inexact 10^n lands the
    mantissa just under 1.0 and the settling step then borrows a decade. Any
    real fix has to round the DIGITS from an integer representation rather than
    scale the double first; that is the shortest-round-trip work recorded as
    step 3 on bug-nilpy-float-repr-loses-small-values-and-does-not-round-trip. }
  while v >= 10.0 do begin v := v / 10.0; e := e + 1; end;
  while (v > 0.0) and (v < 1.0) do begin v := v * 10.0; e := e - 1; end;
  m := FloatToStr(v);
  i := Length(m);
  if (i > 2) and (m[i] = '0') and (m[i - 1] = '.') then m := Copy(m, 1, i - 2);
  if e >= 0 then es := StrInt(e, 0) else es := StrInt(-e, 0);
  if Length(es) < 2 then es := '0' + es;
  if e >= 0 then Result := m + 'e+' + es else Result := m + 'e-' + es;
  if neg then Result := '-' + Result;
end;

function FloatToStr(v: Double): AnsiString;
{ Python-style natural decimal: [-]int.frac with trailing zeros trimmed but at
  least one fractional digit (5.0 -> "5.0"). Uses the Trunc/Frac/Round float
  intrinsics so all digit extraction is integer arithmetic. Mirrors the
  EmitWriteFloatNat codegen path used by writeln. }
var
  neg: Boolean;
  intpart, fracpart, divisor, rem, d: Int64;
  digits: string;
  i: Integer;
begin
  { NaN and infinities first — neither survives the Trunc/Frac split below, and
    the normalise loop in FloatToExpStr would not terminate on an infinity. }
  if v <> v then begin Result := 'NaN'; Exit; end;
  if v > 1.7976931348623157e308 then begin Result := 'Inf'; Exit; end;
  if v < -1.7976931348623157e308 then begin Result := '-Inf'; Exit; end;
  { Past Int64, Trunc SATURATES at High(Int64) and every digit below is then
    derived from the saturated value — `d` goes out of 0..9 and
    Chr(Ord('0') + d) emits a byte that is not a digit at all. `1e19` printed
    9223372036854775809.o72036854775808, i.e. invalid UTF-8 on stdout, and it
    is reachable from plain arithmetic rather than only from a literal
    (bug-nilpy-large-float-str-overruns-into-garbage). }
  if (v > 9.2e18) or (v < -9.2e18) then
  begin
    Result := FloatToExpStr(v);
    Exit;
  end;
  { ...and the MIRROR of that guard, which was missing. The split below keeps
    15 DECIMAL places, so a value smaller than one unit in the last of them has
    intpart 0 and rounds fracpart to 0 as well: `1e-20` and `1e-300` both
    printed `0.0`, destroying the value silently. Route those to the same
    exponential form the large end already uses. The threshold is exactly where
    the fixed form stops being able to represent anything, so every value that
    already rendered correctly still takes the old path and its output is
    byte-identical (bug-nilpy-float-repr-loses-small-values-and-does-not-round-trip).
    FloatToExpStr normalises the mantissa into [1,10) before calling back here,
    so it cannot re-enter this branch. }
  if (v <> 0.0) and (v < 1.0e-15) and (v > -1.0e-15) then
  begin
    Result := FloatToExpStr(v);
    Exit;
  end;
  { NOTE: -0.0 still prints as `0.0` here. `v < 0` is False for negative zero,
    so only the sign BIT distinguishes it, and this unit declares no pointer
    type to read it through. Left deliberately — it is a display divergence,
    not value loss, and is recorded on the ticket above. }
  neg := v < 0;
  if neg then v := -v;
  intpart := Trunc(v);
  fracpart := Round(Frac(v) * 1000000000000000.0);   { scale fractional part to 15 digits }
  if fracpart >= 1000000000000000 then
  begin
    fracpart := fracpart - 1000000000000000;
    intpart := intpart + 1;
  end;
  Result := StrInt(intpart, 0);
  if neg then Result := '-' + Result;
  Result := Result + '.';
  digits := '';
  rem := fracpart;
  divisor := 100000000000000;                          { 1e14 }
  for i := 0 to 14 do
  begin
    d := rem div divisor;
    rem := rem mod divisor;
    digits := digits + Chr(Ord('0') + d);
    divisor := divisor div 10;
    if rem = 0 then break;                             { trailing zeros trimmed }
  end;
  Result := Result + digits;
end;

function StrFloatSciW(v: Double; width: Integer; isSingle: Integer): AnsiString;
{ write(x) / write(x:width) for a float with NO decimals, as text: FPC's
  scientific form, the mantissa narrowed to the field, right-justified in it.
  The Text-file path (and Str, and a variable-width console write) rendered
  these through StrFloat's natural form, so `WriteLn(f, 2.25)` wrote `2.25`
  where FPC writes ` 2.2500000000000000E+000`, and a Single lost its own
  ` 1.500000000E+00` form. The console path was always right.

  The digit rule is SciFormatFor's (symtab.inc) and the rounding is
  PXXWriteFloatSci's (builtinheap.pas): PxxSciDigits17's exact 17 digits,
  rounded half-up on the INTEGER mantissa. Same text as the console writer,
  measured against FPC 3.2.2.
  bug-a-a-text-write-prints-a-bare-float-in-natural-form-and-a-pchar-as-its-address }
var fracdigits, expdigits, e, d, keep, drop, k: Integer;
    m, divisor, rem, limit: Int64;
    x: Double;
begin
  if isSingle <> 0 then expdigits := 2 else expdigits := 3;
  if width > 0 then
  begin
    fracdigits := width - 5 - expdigits;
    if fracdigits < 1 then fracdigits := 1;
    if fracdigits > 16 then fracdigits := 16;
  end
  else if isSingle <> 0 then
    fracdigits := 9
  else
    fracdigits := 16;
  x := v;
  if x <> x then Result := ' Nan'
  else if x > 1.7976931348623157e308 then Result := ' Inf'
  else if x < -1.7976931348623157e308 then Result := '-Inf'
  else
  begin
    if PByte(@x)[7] >= 128 then
    begin
      Result := '-';
      x := -x;
    end
    else
      Result := ' ';
    if x = 0 then
    begin
      Result := Result + '0.';
      for k := 1 to fracdigits do Result := Result + '0';
      Result := Result + 'E+';
      for k := 1 to expdigits do Result := Result + '0';
    end
    else
    begin
      PxxSciDigits17(x, m, e);
      keep := fracdigits + 1;
      drop := 17 - keep;
      if drop > 0 then
      begin
        divisor := 1;
        for d := 1 to drop do divisor := divisor * 10;
        rem := m mod divisor;
        m := m div divisor;
        if rem >= (divisor div 2) then m := m + 1;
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
        Result := Result + Chr(48 + ((m div divisor) mod 10));
        if k = keep - 1 then Result := Result + '.';
      end;
      Result := Result + 'E';
      if e < 0 then
      begin
        Result := Result + '-';
        e := -e;
      end
      else
        Result := Result + '+';
      divisor := 1;
      for d := 1 to expdigits - 1 do divisor := divisor * 10;
      while divisor > 0 do
      begin
        Result := Result + Chr(48 + ((e div divisor) mod 10));
        divisor := divisor div 10;
      end;
    end;
  end;
  while Length(Result) < width do Result := ' ' + Result;
end;

function StrLargeInteger(v: Double): AnsiString;
{ Every digit of a positive Double of 2^62 or more, as the console writes it
  (PXXWriteFloatFixed). Such a value is an integer: halve it, which is exact,
  until it fits 62 bits, and double the decimal digits as often. }
var limb: array[0..39] of Int64; n, i, k: Integer; t, c: Int64; s: AnsiString;
begin
  k := 0;
  while v >= 4611686018427387904.0 do begin v := v * 0.5; k := k + 1; end;
  t := Trunc(v);
  n := 0;
  while t > 0 do
  begin
    limb[n] := t mod 1000000000;
    t := t div 1000000000;
    n := n + 1;
  end;
  while k > 0 do
  begin
    c := 0;
    for i := 0 to n - 1 do
    begin
      t := limb[i] * 2 + c;
      c := t div 1000000000;
      limb[i] := t mod 1000000000;
    end;
    if c > 0 then begin limb[n] := c; n := n + 1; end;
    k := k - 1;
  end;
  Result := StrInt(limb[n - 1], 0);
  for i := n - 2 downto 0 do
  begin
    s := StrInt(limb[i], 0);
    while Length(s) < 9 do s := '0' + s;
    Result := Result + s;
  end;
end;

function StrFloat(v: Double; width: Integer; decimals: Integer): AnsiString;
{ Format a Double like write(v:width:decimals). decimals < 0 -> natural form
  (FloatToStr); decimals >= 0 -> fixed, round-to-nearest, exactly `decimals`
  fractional digits (0 -> rounded integer, no point). Then right-justify to
  width with spaces. Matches the writeln float formatter for normal-range values.

  width < 0 (only the `Str(F, S)` statement's no-width default passes it):
  FPC's default Str(Double) form — ` d.ddddddddddddddddE+eee`, 17 significant
  digits, a LEADING SPACE for non-negative (where the '-' would go), 3-digit
  signed exponent. fcl-json's float tests do `Str(F,S); Delete(S,1,1)` and
  compare against the DOM's output, so both sides must produce FPC's text. }
var
  neg: Boolean;
  pw, scaled, ip, fp: Int64;
  i, k: Integer;
  capped: Boolean;
  fv: Double;
  frac: string;
  e: Integer;
  m: Double;
  digs: AnsiString;
begin
  { NaN and infinities before any of the three formatting shapes. The
    width<0 branch below has its OWN normalise loops (a third copy, beside
    FloatToStr's and FloatToExpStr's), and `Inf / 10.0` is still Inf, so
    `Str(F, S)` on a non-finite value spun forever. The fixed-decimals branch
    does not hang but scales through Int64 and printed
    9223372036854775809.000000 for +Inf — a silent wrong number, which is the
    worse half of the same defect.

    Spelled as FPC does for Str: a LEADING SPACE where the sign would go for
    the non-negative forms, matching the rest of this routine's contract
    (bug-a-writeln-of-a-non-finite-double-hangs). }
  if v <> v then begin Result := ' Nan'; Exit; end;
  if v > 1.7976931348623157e308 then begin Result := ' Inf'; Exit; end;
  if v < -1.7976931348623157e308 then begin Result := '-Inf'; Exit; end;
  if (width < 0) and (decimals < 0) then
  begin
    neg := v < 0;
    if neg then v := -v;
    e := 0;
    if v = 0 then
      digs := '00000000000000000'
    else
    begin
      { EXACT digits, shared with the writeln path — this branch used to carry
        its own normalise-by-repeated-division loop (the "third copy" its own
        header names), which was adrift from the 16th digit AND disagreed with
        writeln's copy: 1e100 printed ...006 here and ...007 there. Two
        spellings of one conversion in one file, giving different answers.
        bug-a-writeln-float-exponent-form-not-correctly-rounded }
      PxxSciDigits17(v, scaled, e);
      digs := StrInt(scaled, 0);
      while Length(digs) < 17 do digs := '0' + digs;
    end;
    if neg then Result := '-' else Result := ' ';
    Result := Result + digs[1] + '.';
    for i := 2 to 17 do Result := Result + digs[i];
    if e < 0 then begin Result := Result + 'E-'; e := -e; end
    else Result := Result + 'E+';
    frac := StrInt(e, 0);
    while Length(frac) < 3 do frac := '0' + frac;
    Result := Result + frac;
    Exit;
  end;
  if width < 0 then width := 0;
  if decimals < 0 then
    Result := FloatToStr(v)
  else
  begin
    neg := v < 0;
    if neg then v := -v;
    { 10^decimals, and whether it even fits Int64 (it does not past 18) }
    pw := 1; capped := False;
    for i := 1 to decimals do
      if pw <= 922337203685477580 then pw := pw * 10 else capped := True;
    { from 2^52 on the product and its half are rounded: 13690094999999998:0:2 gave
      13690094999999997.44 }
    if (not capped) and (v * pw < 4503599627370496.0) then
    begin
      { The single-scaled-multiply path, kept EXACTLY as it was for every case
        it can represent — one multiply, one rounding, and every value that
        printed correctly before still prints the identical text. }
      scaled := Trunc(v * pw + 0.5);      { half AWAY FROM ZERO, as FPC rounds }
      ip := scaled div pw;
      fp := scaled mod pw;
      Result := StrInt(ip, 0);
      if decimals > 0 then
      begin
        frac := StrInt(fp, 0);
        while Length(frac) < decimals do frac := '0' + frac;
        Result := Result + '.' + frac;
      end;
    end
    else if v >= 9.2e18 then
    begin
      { all its digits, as a console write gives them: Str and a write to a
        Text file gave 1.5e+22 for 1.5e22:0:2
        bug-p-str-of-a-large-real-with-decimals-gives-an-exponent }
      Result := StrLargeInteger(v);
      if decimals > 0 then
      begin
        Result := Result + '.';
        for i := 1 to decimals do Result := Result + '0';
      end;
    end
    else
    begin
      { SPLIT, because `v * 10^decimals` overflowed Int64 — `WriteLn(1e16:0:5)`
        did, and printed 92233720368547.75808, which is 2^63's digits with a
        point pushed in. Nothing warned.

        The integer part is exact in Int64 here (v < 2^63 was just checked) and
        `v - ip` is exact too, both operands being representable. The fraction
        is below 1, so scaling it by up to 10^18 cannot overflow — one multiply
        and one rounding, the same quality as the fast path above. Digits past
        the 18th are printed as zeros rather than guessed: a double carries no
        information there, and FPC pads the same way (measured: `0.1:0:20` is
        `0.10000000000000000000` on both). }
      ip := Trunc(v);
      fv := v - ip;
      k := decimals;
      if k > 18 then k := 18;
      pw := 1;
      for i := 1 to k do pw := pw * 10;
      fp := Trunc(fv * pw + 0.5);                          { as above }
      if fp >= pw then begin fp := 0; ip := ip + 1; end;   { .999.. rounded up }
      Result := StrInt(ip, 0);
      if decimals > 0 then
      begin
        frac := StrInt(fp, 0);
        while Length(frac) < k do frac := '0' + frac;
        while Length(frac) < decimals do frac := frac + '0';
        Result := Result + '.' + frac;
      end;
    end;
    if neg then Result := '-' + Result;
  end;
  while Length(Result) < width do
    Result := ' ' + Result;
end;

procedure ValScan(const s: AnsiString; unsign: Boolean; var n: QWord; var code: Integer);
{ [blanks] [sign] [radix prefix] digits. n is the value's bits, 0 when code <> 0;
  code is where the scan stopped, for a number that is too large at the digit
  that made it so. The prefixes are fpc's: `$ff` `xFF` `0xFF` hex, `&17` octal,
  `%1011` binary; hex, octal and binary may fill all 64 bits of an Int64.
  bug-p-val-rejects-the-radix-prefixes
  bug-p-val-of-a-qword-refuses-prefixes-and-a-too-large-int64-is-accepted }
var
  i, len, base, dv, last: Integer;
  neg, started: Boolean;
  top: QWord;
  c: Char;
begin
  n := 0;
  code := 0;
  neg := False;
  started := False;
  len := Length(s);
  i := 1;
  while (i <= len) and ((s[i] = ' ') or (s[i] = #9)) do
    Inc(i);
  if (i <= len) and ((s[i] = '-') or (s[i] = '+')) then
  begin
    neg := s[i] = '-';
    Inc(i);
  end;
  base := 10;
  if i <= len then
  begin
    if s[i] = '$' then begin base := 16; Inc(i); end
    else if (s[i] = 'x') or (s[i] = 'X') then begin base := 16; Inc(i); end
    else if s[i] = '&' then begin base := 8; Inc(i); end
    else if s[i] = '%' then begin base := 2; Inc(i); end
    else if (s[i] = '0') and (i < len) and ((s[i + 1] = 'x') or (s[i + 1] = 'X')) then
    begin base := 16; Inc(i, 2); end;
  end;
  { the largest value is top * base + last }
  last := base - 1;
  if base = 16 then top := QWord($0FFFFFFFFFFFFFFF)
  else if base = 8 then top := QWord($1FFFFFFFFFFFFFFF)
  else if base = 2 then top := QWord($7FFFFFFFFFFFFFFF)
  else if unsign then
  begin
    top := QWord(1844674407370955161);
    last := 5;
  end
  else
  begin
    top := QWord(922337203685477580);
    last := 7 + Ord(neg);
  end;
  if unsign and neg then
  begin
    while (i < len) and (s[i] = '0') do Inc(i);
    code := i;
    Exit;
  end;
  while i <= len do
  begin
    c := s[i];
    dv := -1;
    if (c >= '0') and (c <= '9') then dv := Ord(c) - Ord('0')
    else if (c >= 'a') and (c <= 'f') then dv := Ord(c) - Ord('a') + 10
    else if (c >= 'A') and (c <= 'F') then dv := Ord(c) - Ord('A') + 10;
    if (dv < 0) or (dv >= base) then break;
    if (n > top) or ((n = top) and (dv > last)) then break;
    n := n * QWord(base) + QWord(dv);
    started := True;
    Inc(i);
  end;
  if (not started) or (i <= len) then
  begin
    code := i;
    n := 0;
    Exit;
  end;
  if neg then n := QWord(-Int64(n));
end;

procedure Val(const s: AnsiString; var v: Int64; var code: Integer);
var n: QWord;
begin
  ValScan(s, False, n, code);
  v := Int64(n);
end;

procedure ValQWord(const s: AnsiString; var v: QWord; var code: Integer);
{ Val with an unsigned destination, QWord or a narrower one }
var n: QWord;
begin
  ValScan(s, True, n, code);
  v := n;
end;

function PXXCurBoxed(c: Int64): Double;
{ for a Variant, which holds a Double: an error where that is another amount }
var d: Double;
begin
  d := PXXCurToReal(c);
  if (c > 9000000000000000) or (c < -9000000000000000) then
    if (c > 9223372036854770000) or (c < -9223372036854770000) then PXXCurOverflow
    else if PXXCurFromReal(d) <> c then PXXCurOverflow;
  PXXCurBoxed := d;
end;

function PXXCurRead(d: Double): Int64;
begin
  if not ((d > -9.0E11) and (d < 9.0E11)) then RunError(106);
  PXXCurRead := PXXCurFromReal(d);
end;

procedure ValCurr(const s: AnsiString; var v: Currency; var code: Integer);
{ digits and a point in ten-thousandths, anything else as a real }
var i, n, decs, cut: Integer; u, m: QWord; neg, dot, some: Boolean; d: Double;
begin
  code := 0; v := 0;
  i := 1; n := Length(s);
  while (i <= n) and (s[i] in [' ', #9]) do i := i + 1;
  neg := False;
  if i <= n then
  begin
    neg := s[i] = '-';
    if s[i] in ['-', '+'] then i := i + 1;
  end;
  m := 9223372036854775807;
  if neg then m := m + 1;
  u := 0; decs := 0; cut := 0; dot := False; some := False;
  while i <= n do
  begin
    if s[i] in ['0'..'9'] then
    begin
      some := True;
      if decs < 4 then
      begin
        if u > (m - QWord(Ord(s[i]) - 48)) div 10 then begin code := i; Exit; end;
        u := u * 10 + QWord(Ord(s[i]) - 48);
        if dot then decs := decs + 1;
      end
      else if cut = 0 then
      begin
        cut := 1;
        if s[i] = '5' then cut := 2 else if s[i] > '5' then cut := 3;
      end
      else if (cut = 2) and (s[i] > '0') then cut := 3;
    end
    else if (s[i] = '.') and not dot then dot := True
    else
    begin
      some := False; break;
    end;
    i := i + 1;
  end;
  if not some then
  begin
    ValFloat(s, d, code);
    if code = 0 then
    begin
      if (d > -9.2233720368547E14) and (d < 9.2233720368547E14) then v := d else code := Length(s);
    end;
    Exit;
  end;
  while decs < 4 do
  begin
    if u > m div 10 then begin code := n; Exit; end;
    u := u * 10; decs := decs + 1;
  end;
  if (cut = 3) or ((cut = 2) and ((u and 1) = 1)) then
    if u < m then u := u + 1;
  if neg then u := QWord(0) - u;
  PInt64(@v)^ := Int64(u);
end;

procedure ValFloat(const s: AnsiString; var v: Double; var code: Integer);
{ Parse [sign] digits [.digits] [(e|E)[sign]digits] into a Double. code = 0 on
  success, else the 1-based position of the first offending character (FPC
  convention).

  This routine only SCANS: it decides acceptance and the error position. The
  value comes from decfloat's ParseFloatCore -- the same correctly rounded
  parser StrToFloat uses -- because the old value path here (multiply by ten
  per digit, then per decade of exponent) rounded once per step and returned a
  nearby double for 1574 of 6000 repr() strings.
  bug-b-val-of-a-float-is-not-correctly-rounded-while-strtofloat-of-the-same-string-is }
var
  i, len, ndig: Integer;
  started: Boolean;
begin
  v := 0;
  code := 0;
  started := False;
  len := Length(s);
  i := 1;
  while (i <= len) and (s[i] = ' ') do Inc(i);
  if (i <= len) and ((s[i] = '-') or (s[i] = '+')) then Inc(i);
  while (i <= len) and (s[i] >= '0') and (s[i] <= '9') do
  begin
    started := True;
    Inc(i);
  end;
  if (i <= len) and (s[i] = '.') then
  begin
    Inc(i);
    while (i <= len) and (s[i] >= '0') and (s[i] <= '9') do
    begin
      started := True;
      Inc(i);
    end;
  end;
  if (i <= len) and ((s[i] = 'e') or (s[i] = 'E')) then
  begin
    Inc(i);
    if (i <= len) and ((s[i] = '-') or (s[i] = '+')) then Inc(i);
    ndig := 0;
    while (i <= len) and (s[i] >= '0') and (s[i] <= '9') do
    begin
      Inc(ndig);
      Inc(i);
    end;
    if ndig = 0 then started := False;
  end;
  if (not started) or (i <= len) then
  begin
    code := i;
    Exit;
  end;
  { the scan above accepts a subset of what ParseFloatCore accepts, so this
    cannot fail; if it ever did, report it rather than answer a wrong value }
  if not ParseFloatCore(s, v) then
  begin
    v := 0;
    code := 1;
  end;
end;

function PCharToString(p: PChar): AnsiString;
var
  i: Integer;
  c: Char;
begin
  Result := '';
  if p <> nil then
  begin
    i := 0;
    c := p[i];
    while c <> #0 do
    begin
      Result := Result + c;
      i := i + 1;
      c := p[i];
    end;
  end;
end;

function __pxxCharArrayToStr(p: PChar; cap: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  if p = nil then Exit;
  { A negative cap: a char array whose lower bound is not 0, which FPC
    converts in full, NULs included (WrapCharArrayToStringExpr).
    bug-a-a-char-array-in-a-string-context-stops-at-the-first-nul-and-fpc-does-not }
  if cap < 0 then
  begin
    SetLength(Result, -cap);
    for i := 1 to -cap do Result[i] := p[i - 1];
    Exit;
  end;
  i := 0;
  while (i < cap) and (p[i] <> #0) do
  begin
    Result := Result + p[i];
    i := i + 1;
  end;
end;

procedure __pxxStrToCharArray(p: PChar; cap: Integer; const s: AnsiString);
var i, n: Integer;
begin
  if p = nil then Exit;
  n := Length(s);
  if n > cap then n := cap;
  i := 0;
  while i < n do
  begin
    p[i] := s[i + 1];
    i := i + 1;
  end;
  while i < cap do
  begin
    p[i] := #0;
    i := i + 1;
  end;
end;

function __pxxWideCharToUTF8(u: Integer): AnsiString;
var c: Char;
begin
  u := u and $FFFF;
  Result := '';
  if u < $80 then
  begin
    c := Chr(u);
    Result := Result + c;
  end
  else if u < $800 then
  begin
    c := Chr($C0 or (u shr 6));        Result := Result + c;
    c := Chr($80 or (u and $3F));      Result := Result + c;
  end
  else if (u >= $D800) and (u <= $DFFF) then
  begin
    { a lone UTF-16 surrogate is not a code point; FPC's conversion DROPS it
      (fpjson's MaybeAppendUnicode appends a stale high surrogate right after
      the pair path already emitted the combined code point — FPC yields
      nothing there, so must we) }
    Result := '';
  end
  else
  begin
    c := Chr($E0 or (u shr 12));           Result := Result + c;
    c := Chr($80 or ((u shr 6) and $3F));  Result := Result + c;
    c := Chr($80 or (u and $3F));          Result := Result + c;
  end;
end;

function __pxxWideCharPairToUTF8(u1, u2: Integer): AnsiString;
var cp: Integer; c: Char;
begin
  u1 := u1 and $FFFF;
  u2 := u2 and $FFFF;
  if (u1 >= $D800) and (u1 <= $DBFF) and (u2 >= $DC00) and (u2 <= $DFFF) then
  begin
    cp := $10000 + ((u1 - $D800) shl 10) + (u2 - $DC00);
    Result := '';
    c := Chr($F0 or (cp shr 18));           Result := Result + c;
    c := Chr($80 or ((cp shr 12) and $3F)); Result := Result + c;
    c := Chr($80 or ((cp shr 6) and $3F));  Result := Result + c;
    c := Chr($80 or (cp and $3F));          Result := Result + c;
  end
  else
    Result := __pxxWideCharToUTF8(u1) + __pxxWideCharToUTF8(u2);
end;

function __pxxUCS4ToUTF8(u: Integer): AnsiString;
var c: Char;
begin
  Result := '';
  if (u < 0) or (u > $10FFFF) then Exit;          { not a code point }
  if (u >= $D800) and (u <= $DFFF) then Exit;     { lone surrogate — see the decl }
  if u < $80 then
  begin
    c := Chr(u);                            Result := Result + c;
  end
  else if u < $800 then
  begin
    c := Chr($C0 or (u shr 6));             Result := Result + c;
    c := Chr($80 or (u and $3F));           Result := Result + c;
  end
  else if u < $10000 then
  begin
    c := Chr($E0 or (u shr 12));            Result := Result + c;
    c := Chr($80 or ((u shr 6) and $3F));   Result := Result + c;
    c := Chr($80 or (u and $3F));           Result := Result + c;
  end
  else
  begin
    c := Chr($F0 or (u shr 18));            Result := Result + c;
    c := Chr($80 or ((u shr 12) and $3F));  Result := Result + c;
    c := Chr($80 or ((u shr 6) and $3F));   Result := Result + c;
    c := Chr($80 or (u and $3F));           Result := Result + c;
  end;
end;

function __pxxStrCopy(const s: AnsiString; index, count: Integer): AnsiString;
var n: Integer;
begin
  n := Length(s);
  if index < 1 then index := 1;
  if count < 0 then count := 0;
  { Cap count to the chars available from index, so the 2-arg form's sentinel
    count (MaxInt) never forms an `index + count - 1` that overflows. }
  if index > n then count := 0
  else if count > n - index + 1 then count := n - index + 1;
  { One SetLength and one Move. This appended a char at a time, a realloc per
    char: ~4 ms per 470-byte Copy on an ESP32, 30x a SetLength+Move. }
  SetLength(Result, count);
  count := Length(Result);   { a frozen Result holds at most its capacity }
  if count > 0 then __pxxMove(s[index], Result[1], count);
end;

procedure __pxxStrDelete(var s: AnsiString; index, count: Integer);
var n: Integer; r: AnsiString;
begin
  n := Length(s);
  if (count <= 0) or (index < 1) or (index > n) then Exit;
  if count > n - index + 1 then count := n - index + 1;
  SetLength(r, n - count);
  if index > 1 then __pxxMove(s[1], r[1], index - 1);
  if index + count <= n then __pxxMove(s[index + count], r[index], n - index - count + 1);
  s := r;
end;

procedure __pxxStrInsert(const src: AnsiString; var s: AnsiString; index: Integer);
var n, m: Integer; r: AnsiString;
begin
  n := Length(s);
  m := Length(src);
  if m = 0 then Exit;
  if index < 1 then index := 1;
  if index > n + 1 then index := n + 1;
  SetLength(r, n + m);
  if index > 1 then __pxxMove(s[1], r[1], index - 1);
  __pxxMove(src[1], r[index], m);
  if index <= n then __pxxMove(s[index], r[index + m], n - index + 1);
  s := r;
end;

function __pxxAbsInt(x: Int64): Int64;
begin
  if x < 0 then Result := -x else Result := x;
end;

function __pxxAbsDbl(d: Double): Double;
begin
  { NEGATIVE ZERO is not less than zero, so the `d < 0` test left its sign
    alone and Abs(-0.0) answered -0.0 — where FPC answers 0.0 and so does
    CPython's abs(). Negating unconditionally when the sign bit is set is the
    whole rule; `d = 0.0` is true for -0.0 too, which is what makes it
    reachable without a bit test.
    bug-nilpy-abs-keeps-the-sign-of-negative-zero-and-min-max-break-ties-backwards }
  if d < 0 then Result := -d
  else if (d = 0.0) then Result := 0.0
  else Result := d;
end;

function __pxxSqrInt(x: Int64): Int64;
begin
  Result := x * x;
end;

function __pxxSqrDbl(d: Double): Double;
begin
  Result := d * d;
end;

function __pxxLowCase(c: Char): Char;
begin
  if (c >= 'A') and (c <= 'Z') then Result := Chr(Ord(c) + 32) else Result := c;
end;

function __pxxLowCaseStr(const s: AnsiString): AnsiString;
var i: Integer;
begin
  Result := s;
  for i := 1 to Length(Result) do Result[i] := __pxxLowCase(Result[i]);
end;

function __pxxUpCase(c: Char): Char;
begin
  if (c >= 'a') and (c <= 'z') then Result := Chr(Ord(c) - 32) else Result := c;
end;

function __pxxUpCaseStr(const s: AnsiString): AnsiString;
var i: Integer;
begin
  Result := s;
  for i := 1 to Length(Result) do
    if (Result[i] >= 'a') and (Result[i] <= 'z') then
      Result[i] := Chr(Ord(Result[i]) - 32);
end;

{ FPC's parameter is a Byte: Space(-2) is 254 blanks there, so wrap the same. }
function __pxxSpace(n: Integer): AnsiString;
var i: Integer;
begin
  n := n and 255;
  SetLength(Result, n);
  for i := 1 to n do Result[i] := ' ';
end;

function __pxxPos(const sub, s: AnsiString): Integer;
begin
  Result := __pxxPosFrom(sub, s, 1);
end;

{ FPC's Offset: the search starts AT it, and an offset below 1 or past the end
  finds nothing -- Pos('o', s, 0) is 0 there, not a search from 1. }
function __pxxPosFrom(const sub, s: AnsiString; offset: Integer): Integer;
var i, j, n, m: Integer; ok: Boolean;
begin
  Result := 0;
  n := Length(s); m := Length(sub);
  if (m = 0) or (offset < 1) or (offset > n) or (m > n) then Exit;
  for i := offset to n - m + 1 do
  begin
    ok := True;
    for j := 1 to m do
      if s[i + j - 1] <> sub[j] then begin ok := False; Break; end;
    if ok then begin Result := i; Exit; end;
  end;
end;

type
  PPxxPtr_ = ^Pointer;
  PPxxInt_ = ^NativeInt;

const
  PXX_RTTI_PARENT    = 8;
  PXX_RTTI_INSTSIZE  = 16;   { UClsSize_, written by rtti_emit's pass 2 }
  PXX_RTTI_METHCOUNT = 48;
  PXX_RTTI_METHS     = 56;
  PXX_RTTI_METHSIZE  = 48;   { {name,code,arity,retKind,paramKinds,flags} }
  PXX_RTTI_METH_FLAGS = 40;
  PXX_RTTI_METH_PUBLISHED = 1;
  PXX_RTTI_UNITNAME  = 96;   { the DECLARING unit's interned name — TObject.UnitName }
  PXX_RTTI_CLASSINFO = 104;  { the typinfo-facade PTypeInfo header — TObject.ClassInfo }
  PXX_RTTI_FLATCOUNT = 112;  { how many bases were FLATTENED into this class (NilPy MI) }
  PXX_RTTI_FLATBASES = 120;  { -> that many RTTI blob pointers }

function __pxxRttiOf(Instance: Pointer): Pointer;
{ The class RTTI blob of an instance: [[instance+0] - 8]. nil when the class
  publishes nothing (no blob is emitted for it). }
var vmt: Pointer;
begin
  Result := nil;
  if Instance = nil then Exit;
  vmt := PPxxPtr_(Instance)^;
  if vmt = nil then Exit;
  Result := PPxxPtr_(PtrUInt(vmt) - 8)^;
end;

function __pxxRttiName(P: Pointer): AnsiString;
{ Blob names are interned FROZEN strings: 8-byte length prefix, chars at +8. }
var n, i: NativeInt; pc: PChar; s: AnsiString;
begin
  s := '';
  if P <> nil then
  begin
    n := PPxxInt_(P)^;
    if (n > 0) and (n < 1024) then
    begin
      pc := PChar(PtrUInt(P) + 8);
      i := 0;
      while i < n do
      begin
        s := s + pc^;
        pc := PChar(PtrUInt(pc) + 1);
        i := i + 1;
      end;
    end;
  end;
  Result := s;
end;

function __pxxLaidOutAs(Rtti, Other: Pointer): Boolean;
{ The parent walk alone: is an instance of Rtti laid out as an Other? A base
  flattened into a class answers isinstance, but its fields and method slots
  are elsewhere there, so typed code for Other must not touch the instance. }
var cur: Pointer;
begin
  cur := Rtti;
  while (cur <> nil) and (cur <> Other) do
    cur := PPxxPtr_(PtrUInt(cur) + PXX_RTTI_PARENT)^;
  Result := (cur <> nil) and (Other <> nil);
end;

function __pxxInheritsFrom(Rtti, Other: Pointer): Boolean;
{ X.InheritsFrom(C): True when Rtti IS C or descends from it, walking the blob's
  parent chain. FPC's TObject.InheritsFrom is reflexive -- a class inherits from
  itself -- and so is this. nil never inherits from anything.

  A base FLATTENED into a class on the chain counts too, with its own ancestry:
  NilPy's `class D(B, C)` keeps one real parent and replays the other base's
  body, and CPython's isinstance(d, C) -- and so `except C` -- is True. The
  compiler writes those bases at +112/+120; a Pascal class has none, so for it
  this is the parent walk and nothing else. }
var cur, bases: Pointer;
    n, i: NativeInt;
begin
  Result := False;
  if (Rtti = nil) or (Other = nil) then Exit;
  cur := Rtti;
  while cur <> nil do
  begin
    if cur = Other then
    begin
      Result := True;
      Exit;
    end;
    { low 24 bits: the count; bit 24 is RTTI_FLAT_HAS_DTOR (defs.inc) }
    n := PPxxInt_(PtrUInt(cur) + PXX_RTTI_FLATCOUNT)^ and $FFFFFF;
    if n > 0 then
    begin
      bases := PPxxPtr_(PtrUInt(cur) + PXX_RTTI_FLATBASES)^;
      i := 0;
      while i < n do
      begin
        if __pxxInheritsFrom(PPxxPtr_(PtrUInt(bases) + PtrUInt(i * 8))^, Other) then
        begin
          Result := True;
          Exit;
        end;
        i := i + 1;
      end;
    end;
    cur := PPxxPtr_(PtrUInt(cur) + PXX_RTTI_PARENT)^;
  end;
end;

function __pxxClassParent(Rtti: Pointer): Pointer;
{ x.ClassParent: the class reference of the immediate ancestor, or nil at the
  root -- FPC's TObject.ClassParent answers nil, and so does this. One field
  read; __pxxInheritsFrom walks the same +PXX_RTTI_PARENT chain. }
begin
  Result := nil;
  if Rtti = nil then Exit;
  Result := PPxxPtr_(PtrUInt(Rtti) + PXX_RTTI_PARENT)^;
end;

function __pxxClassName(Rtti: Pointer): AnsiString;
{ x.ClassName. Rtti is the class blob; its +0 field is a POINTER to the interned
  name (NOT the name itself -- __pxxRttiName wants that pointer, so deref first).
  Every class carries a blob now, so this answers for any class; nil only when the
  caller had no class at all. }
begin
  Result := '';
  if Rtti = nil then Exit;
  Result := __pxxRttiName(PPxxPtr_(Rtti)^);
end;

function __pxxUnitName(Rtti: Pointer): AnsiString;
{ x.UnitName: the name of the unit that DECLARES the class -- FPC answers 'un'
  for a class in `unit un`, the program's own name for one declared in the main
  program, and 'System' for TObject itself. rtti_emit writes the pointer at
  +96; this is the same one-field read as __pxxClassParent, through the same
  interned-name deref __pxxClassName uses. }
begin
  Result := '';
  if Rtti = nil then Exit;
  Result := __pxxRttiName(PPxxPtr_(PtrUInt(Rtti) + PXX_RTTI_UNITNAME)^);
end;

function __pxxClassInfo(Rtti: Pointer): Pointer;
{ x.ClassInfo: the typinfo facade's PTypeInfo for the class -- the SAME 24-byte
  {Kind; NamePtr; DataPtr} header TypeInfo(TThatClass) mints, so
  `o.ClassInfo = TypeInfo(TFoo)` is a pointer equality that holds. rtti_emit
  writes it at +104 after the headers exist; one field read, like UnitName.

  WHY NOT THE BLOB ITSELF, which was the cheaper option and is what the raw
  pointer already is: a caller doing `PTypeInfo(x.ClassInfo)^.Kind` would read
  the blob's +0 word -- an interned-name POINTER -- and take its low byte as a
  TTypeKind. Non-nil, plausible, different every run, and no diagnostic. That is
  frontend-compat-philosophy.md's "a silent wrong VALUE is a bug in any
  dialect", so it was refused by decide-tobject-classinfo-blob-or-refusal
  rather than shipped as the cheap answer.
  A nil result means the class has no header, which is the same "nil = no
  descriptor" contract the ord headers use for a payload nobody could read. }
begin
  Result := nil;
  if Rtti = nil then Exit;
  Result := PPxxPtr_(PtrUInt(Rtti) + PXX_RTTI_CLASSINFO)^;
end;


function __pxxInstanceSize(Rtti: Pointer): PtrInt;
{ x.InstanceSize: the byte size of an instance of the class, which rtti_emit
  already writes into the blob at +16 (UClsSize_). One field read, exactly like
  __pxxClassParent -- the value was there all along and only the accessor was
  missing. FPC answers for a class reference and for an instance alike; both
  reach here with the same blob. }
begin
  Result := 0;
  if Rtti = nil then Exit;
  Result := PPxxInt_(PtrUInt(Rtti) + PXX_RTTI_INSTSIZE)^;
end;

{ ---- TObject's root virtuals: the DEFAULT bodies -------------------------

  Every class reserves leading VMT slots for Destroy/Equals/GetHashCode/ToString
  (decide-tobject-root-methods-dispatch-model, option C). A class that overrides
  one fills its own slot; a class that does not gets these, so a call through a
  static-TObject receiver dispatches to something real rather than to nil.

  They live HERE, beside __pxxRttiOf/__pxxClassName, for two reasons: ToString IS
  ClassName and the RTTI readers are already here, and a Pascal body costs no
  per-backend work at all — the alternative was the same three routines hand-
  emitted for six targets. The cost of the unit is only paid by a program that
  pulls it in; the compiler's token pre-scan adds these three names to what
  triggers that. FPC's semantics: identity, the pointer, the class name.

  The receiver is spelled `Inst`, not `Self` — these are plain functions, and the
  VMT slot is what makes them methods. }
function __pxxTObjectEquals(Inst: Pointer; Obj: Pointer): Boolean;
begin
  Result := Inst = Obj;
end;

function __pxxTObjectGetHashCode(Inst: Pointer): PtrInt;
begin
  Result := PtrInt(PtrUInt(Inst));
end;

function __pxxTObjectToString(Inst: Pointer): AnsiString;
begin
  Result := __pxxClassName(__pxxRttiOf(Inst));
end;

function __pxxSameNameCI(const a, b: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if Length(a) <> Length(b) then Exit;
  for i := 1 to Length(a) do
    if __pxxUpCase(a[i]) <> __pxxUpCase(b[i]) then Exit;
  Result := True;
end;
function __pxxClassNameIs(Rtti: Pointer; const Name: AnsiString): Boolean;
{ x.ClassNameIs(s): FPC compares the class's own name to s CASE-INSENSITIVELY
  and does NOT walk the parent chain -- it asks "is this exactly that class",
  not "is it one of those". __pxxSameNameCI is the same comparison the name
  lookups already use, so the two cannot disagree about what "same name" means. }
begin
  Result := False;
  if Rtti = nil then Exit;
  Result := __pxxSameNameCI(__pxxClassName(Rtti), Name);
end;

function __pxxMethodAddress(Instance: Pointer; const Name: AnsiString): Pointer;
begin
  Result := __pxxClassMethodAddress(__pxxRttiOf(Instance), Name);
end;

function __pxxMethodName(Instance: Pointer; Address: Pointer): AnsiString;
begin
  Result := __pxxClassMethodName(__pxxRttiOf(Instance), Address);
end;

function __pxxClassMethodAddress(rtti: Pointer; const Name: AnsiString): Pointer;
var meths, e: Pointer; cnt, i: Integer;
begin
  Result := nil;
  while rtti <> nil do
  begin
    cnt := Integer(PPxxInt_(PtrUInt(rtti) + PXX_RTTI_METHCOUNT)^);
    meths := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_METHS)^;
    if (cnt > 0) and (meths <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(PtrUInt(meths) + PtrUInt(i * PXX_RTTI_METHSIZE));
        { the table now holds every method; MethodAddress is published-only (FPC) }
        if (PPxxInt_(PtrUInt(e) + PXX_RTTI_METH_FLAGS)^ and PXX_RTTI_METH_PUBLISHED) = 0 then Continue;
        if __pxxSameNameCI(__pxxRttiName(PPxxPtr_(e)^), Name) then
        begin
          Result := PPxxPtr_(PtrUInt(e) + 8)^;
          Exit;
        end;
      end;
    rtti := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_PARENT)^;
  end;
end;

function __pxxClassMethodName(rtti: Pointer; Address: Pointer): AnsiString;
var meths, e: Pointer; cnt, i: Integer;
begin
  Result := '';
  if Address = nil then Exit;
  while rtti <> nil do
  begin
    cnt := Integer(PPxxInt_(PtrUInt(rtti) + PXX_RTTI_METHCOUNT)^);
    meths := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_METHS)^;
    if (cnt > 0) and (meths <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(PtrUInt(meths) + PtrUInt(i * PXX_RTTI_METHSIZE));
        if (PPxxInt_(PtrUInt(e) + PXX_RTTI_METH_FLAGS)^ and PXX_RTTI_METH_PUBLISHED) = 0 then Continue;
        if PPxxPtr_(PtrUInt(e) + 8)^ = Address then
        begin
          Result := __pxxRttiName(PPxxPtr_(e)^);
          Exit;
        end;
      end;
    rtti := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_PARENT)^;
  end;
end;

const
  PXX_RTTI_IFCOUNT   = 80;
  PXX_RTTI_IFACES    = 88;
  PXX_RTTI_IFSIZE    = 32;   { {GUID:16, IMT ptr:8, interface id:8} }
  PXX_RTTI_IF_IMT    = 16;
  PXX_RTTI_IF_ID     = 24;

function __pxxGuidEq(a, b: Pointer): Boolean;
var pa, pb: PByte; i: Integer;
begin
  pa := PByte(a);
  pb := PByte(b);
  Result := True;
  for i := 0 to 15 do
    if pa[i] <> pb[i] then
    begin
      Result := False;
      Exit;
    end;
end;

type TPxxIntfGetter_ = procedure(inst, slot: Pointer);

function __pxxGetInterface(Instance: Pointer; IID: Pointer; Obj: Pointer): Boolean;
var
  rtti, ifaces, e: Pointer;
  outp: PPxxPtr_;
  cnt, i: Integer;
begin
  Result := False;
  { OUT-parameter semantics: a FAILED query must leave Obj nil, not untouched.
    FPC's Supports/GetInterface both declare `out Obj`, which the compiler clears
    at the call site, so a caller that reuses one variable across two queries sees
    nil after the miss. Clearing here rather than at the call site keeps the one
    behaviour in the one place both spellings already funnel through -- and a
    STALE interface surviving a failed Supports is a use-after-free waiting to
    happen, not a cosmetic difference.
    A plain store: Obj may be an untyped pointer holding anything. The old value
    of an interface VARIABLE is released by __pxxGetInterfaceVar.
    bug-a-a-failed-supports-left-the-out-interface-set }
  if Obj <> nil then PPxxPtr_(Obj)^ := nil;
  if (Instance = nil) or (IID = nil) then Exit;
  rtti := __pxxRttiOf(Instance);
  while rtti <> nil do
  begin
    cnt := Integer(PPxxInt_(PtrUInt(rtti) + PXX_RTTI_IFCOUNT)^);
    ifaces := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_IFACES)^;
    if (cnt > 0) and (ifaces <> nil) then
      for i := 0 to cnt - 1 do
      begin
        e := Pointer(PtrUInt(ifaces) + PtrUInt(i * PXX_RTTI_IFSIZE));
        if __pxxGuidEq(e, IID) then
        begin
          if (Obj <> nil) and ((Integer(PPxxInt_(PtrUInt(e) + PXX_RTTI_IF_ID)^) and $2000000) <> 0) then
            { a property implements it: slot 0 hands it out (RTTI_IF_ID_DELEG) }
            TPxxIntfGetter_(PPxxPtr_(PPxxPtr_(PtrUInt(e) + PXX_RTTI_IF_IMT)^)^)(Instance, Obj)
          else if Obj <> nil then
          begin
            { a pxx interface value is ONE pointer: the instance (FPC's ABI).
              The IMT is recovered per call via __pxxIntfIMT. }
            outp := PPxxPtr_(Obj);
            outp^ := Instance;
            { ...and it is a counted reference, as fpc's GetInterface hands out:
              the variable is released at the end of its scope.
              feature-a-getinterface-refcounting }
{$ifndef PXX_ESP}
            if (Integer(PPxxInt_(PtrUInt(e) + PXX_RTTI_IF_ID)^) and $1000000) <> 0 then
              PXXIntfAddRefRaw(Instance, Integer(PPxxInt_(PtrUInt(e) + PXX_RTTI_IF_ID)^) and $FFFFFF);
{$endif}
          end;
          Result := True;
          Exit;
        end;
      end;
    rtti := PPxxPtr_(PtrUInt(rtti) + PXX_RTTI_PARENT)^;
  end;
end;

function __pxxClassHasInterface(Rtti: Pointer; IID: Pointer): Boolean;
var ifaces: Pointer; cnt, i: Integer;
begin
  Result := False;
  while (Rtti <> nil) and not Result do
  begin
    cnt := Integer(PPxxInt_(PtrUInt(Rtti) + PXX_RTTI_IFCOUNT)^);
    ifaces := PPxxPtr_(PtrUInt(Rtti) + PXX_RTTI_IFACES)^;
    if ifaces <> nil then
      for i := 0 to cnt - 1 do
        if __pxxGuidEq(Pointer(PtrUInt(ifaces) + PtrUInt(i * PXX_RTTI_IFSIZE)), IID) then Result := True;
    Rtti := PPxxPtr_(PtrUInt(Rtti) + PXX_RTTI_PARENT)^;
  end;
end;

function __pxxGetInterfaceVar(Instance: Pointer; IID: Pointer; Obj: Pointer): Boolean;
var old: Pointer;
begin
  old := PPxxPtr_(Obj)^;
  Result := __pxxGetInterface(Instance, IID, Obj);
{$ifndef PXX_ESP}
  PXXIntfReleaseAny(old);
{$endif}
end;

function StrLen(P: PAnsiChar): SizeInt;
var n: SizeInt;
begin
  n := 0;
  if P <> nil then
    while P[n] <> #0 do Inc(n);
  StrLen := n;
end;

function Align(Addr: PtrUInt; Alignment: PtrUInt): PtrUInt;
var tmp: PtrUInt;
begin
  tmp := Addr + PtrUInt(Alignment - 1);
  Align := tmp - (tmp mod Alignment);
end;

function Align(Addr: Pointer; Alignment: PtrUInt): Pointer;
var tmp: PtrUInt;
begin
  tmp := PtrUInt(Addr) + (Alignment - 1);
  Align := Pointer(tmp - (tmp mod Alignment));
end;

end.
