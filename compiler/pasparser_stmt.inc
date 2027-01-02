{ ===== pasparser_stmt.inc — Pascal frontend: statement parsing ===============

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: the statement parser and the constructs that are statements in this
  dialect — both `for ... in` forms (native and structural-enumerator), the
  stackless-generator state-machine transform, keyword file IO, and `parallel for`.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ ===== Statement parser ===== }

procedure ParseStatement; forward;
{ Does unary minus on this operand type yield an Int64, the way FPC's does?
  True for every INTEGER type and nothing else — see the long note at
  ParseFactor's tkMinus case. }
function ASTConstIntValue(node: Integer; var v: Int64; depth: Integer): Boolean;
{ Is this an integer CONSTANT expression, and what is its value?

  Used only to TYPE a negated constant (ParseFactor's tkMinus arm); nothing is
  folded in the AST or the IR on the strength of it, so an arithmetic surprise
  here costs a type, not a value. Wide literals are excluded -- their digits live
  in the token span and ASTIVal holds only the wrapped reading, so they are not a
  value this can read (see IsWideIntLit).

  Depth-capped, and deliberately small: literals, a nested negation, and the
  integer operators a constant expression is built from. Anything else answers
  False and takes the widening path. }
var a, b: Int64;
begin
  Result := False;
  v := 0;
  if (node < 0) or (depth > 16) then Exit;
  case ASTKind[node] of
    AN_INT_LIT:
      begin
        if (ASTSLen[node] > 0) and
           ((ASTTk[node] = Ord(tyInt64)) or (ASTTk[node] = Ord(tyPromoInt64))) then Exit;
        if ASTTk[node] = Ord(tyPromoInt64) then Exit;
        v := ASTIVal[node];
        Result := True;
      end;
    AN_NEG:
      begin
        Result := ASTConstIntValue(ASTLeft[node], a, depth + 1);
        if Result then v := -a;
      end;
    AN_CALL:
      begin
        { `Ord(<constant>)` IS a constant expression, and FPC types the whole
          expression by its folded value: `not Ord('A')` is -66 while
          `not Ord(chVar)` complements at the char's own byte width (190). The
          builtin marker is the NEGATED token kind in IVal. }
        if Integer(ASTIVal[node]) <> -Ord(tkOrd) then Exit;
        if ASTLeft[node] < 0 then Exit;
        if ASTKind[ASTLeft[node]] <> AN_ARG then Exit;
        Result := ASTConstIntValue(ASTLeft[ASTLeft[node]], a, depth + 1);
        if Result then v := a;
      end;
    AN_BINOP:
      begin
        if not ASTConstIntValue(ASTLeft[node], a, depth + 1) then Exit;
        if not ASTConstIntValue(ASTRight[node], b, depth + 1) then Exit;
        Result := True;
        case TTokenKind(ASTIVal[node]) of
          tkPlus:  v := a + b;
          tkMinus: v := a - b;
          tkStar:  v := a * b;
          tkDiv:   if b = 0 then Result := False else v := a div b;
          tkMod:   if b = 0 then Result := False else v := a mod b;
          tkShl:   if (b < 0) or (b > 63) then Result := False else v := a shl b;
          { tkIdent is Pascal's `shr` (the lexer mints no tkShr for it) and C's
            `>>` on an UNSIGNED operand: logical either way. tkShr is C's `>>`
            on a SIGNED operand, which is arithmetic — and its arm below is
            reached only from C, whose own const evaluator folds first.
            Without the tkIdent arm this `case` fell to `else Result := False`
            for every Pascal `shr`, so a constant expression CONTAINING one did
            not fold — and the callers of this function are the two that type a
            folded constant the way FPC does (smallest signed type that holds
            it). Measured: `IntToHex(-(256 shr 4), 8)` printed
            FFFFFFFFFFFFFFF0 where FPC prints FFFFFFF0, because the unfolded
            operand was typed Int64 and picked the Int64 overload. The `shl`
            spelling of the same expression was right, which is the double case
            devdocs/dev/normalise-dont-special-case.md is about.
            bug-a-shr-reaches-the-ir-spelled-as-tkident }
          tkShrLogical: if (b < 0) or (b > 63) then Result := False else v := a shr b;
          tkShr:   if (b < 0) or (b > 63) then Result := False else v := a shr b;
          tkAnd:   v := a and b;
          tkOr:    v := a or b;
          tkXor:   v := a xor b;
          else     Result := False;
        end;
      end;
  end;
end;

function QWordConstBelowZero(op: TTokenKind; l, r: Int64; lU, rU: Boolean): Boolean;
{ l op r with a QWord among them: is the result below zero? lU, rU: that operand
  is a QWord. A constant keeps its sign then, `QWord(1) - 2` is -1 -- but a sum
  is a QWord in fpc too, `QWord(3) + -4` is 18446744073709551615.
  bug-p-a-qword-constant-that-goes-below-zero-wraps }
var lNeg, rNeg: Boolean;
begin
  lNeg := (not lU) and (l < 0);
  rNeg := (not rU) and (r < 0);
  Result := False;
  if op = tkStar then
    Result := (l <> 0) and (r <> 0) and (lNeg <> rNeg)
  else if op = tkMinus then
  begin
    if lNeg and rNeg then Result := UInt64(-l) > UInt64(-r)
    else if lNeg then Result := True
    else if not rNeg then Result := UInt64(l) < UInt64(r);
  end;
end;

function QWordConstValue(node: Integer; var v: Int64; var uns: Boolean; depth: Integer): Boolean;
{ ASTConstIntValue, and the constants with a cast to QWord in them }
var tk: TTypeKind; a, b: Int64; aU, bU: Boolean;
begin
  Result := False;
  if (node < 0) or (depth > 16) then Exit;
  tk := IntToTypeKind(ASTTk[node]);
  uns := tk = tyUInt64;
  if (ASTKind[node] = AN_PTR_CAST) and (ASTIVal[node] = -1) and TypeIsMachineInt(tk) then
  begin
    Result := QWordConstValue(ASTLeft[node], v, aU, depth + 1);
    if Result then v := ConstApplyCast(v, TypeSlotSize(tk), TypeSigned(tk));
  end
  else if (ASTKind[node] = AN_BINOP) and (TTokenKind(ASTIVal[node]) in [tkPlus, tkMinus, tkStar]) then
  begin
    if not QWordConstValue(ASTLeft[node], a, aU, depth + 1) then Exit;
    if not QWordConstValue(ASTRight[node], b, bU, depth + 1) then Exit;
    Result := True;
    case TTokenKind(ASTIVal[node]) of
      tkPlus:  v := a + b;
      tkMinus: v := a - b;
      tkStar:  v := a * b;
    end;
  end
  else
    Result := ASTConstIntValue(node, v, 0);
end;

procedure NoteQWordConstBelowZero(node: Integer);
var a, b: Int64; aU, bU: Boolean;
begin
  if (not PasSourceNow) or PyExprMode or (ASTTk[node] <> Ord(tyUInt64)) or (ASTKind[node] <> AN_BINOP) then Exit;
  if not (TTokenKind(ASTIVal[node]) in [tkPlus, tkMinus, tkStar]) then Exit;
  if not QWordConstValue(ASTLeft[node], a, aU, 0) then Exit;
  if not QWordConstValue(ASTRight[node], b, bU, 0) then Exit;
  if QWordConstBelowZero(TTokenKind(ASTIVal[node]), a, b, aU, bU) then ASTTk[node] := Ord(tyInt64);
end;

function NegWidensToInt64(tk: TTypeKind): Boolean;
begin
  Result := False;
  case Ord(tk) of
    1, 3,            { tyInteger, tyChar }
    7, 8, 9, 10,     { tyInt8, tyUInt8, tyInt16, tyUInt16 }
    11, 12, 13, 14,  { tyInt32, tyUInt32, tyInt64, tyUInt64 }
    15, 16:          { tyNativeInt, tyNativeUInt }
      Result := True;
  end;
end;

procedure ParseBlock; forward;
function WrapMainBodyManagementOps(bodyNode: Integer): Integer; forward;  { class operator Initialize/Finalize on globals }
function WrapEspUnhandledReport(bodyNode: Integer): Integer; forward;  { ESP: print an uncaught exception before the park }
function SLHasYield(node: Integer): Boolean; forward;  { the generator for-in desugar needs it ~1300 lines before SLCheckEligible defines it }
{ GenSeedArg and the for-in's float-element arm build literals and slot
  addresses above where these are defined (the Int64 overload of GenMakeIntLit;
  the Integer one sits with the stackless transform). }
function GenMakeSlotAddr(i: Integer): Integer; forward;
function GenMakeCmp(opTok, l, r: Integer): Integer; forward;   { GenSlCloseAndFree calls it ~1800 lines above its body; FPC is single-pass (seed canary) }
function GenSlGet(selfSym, off: Integer): Integer; forward;   { GenSeedArg likewise, ~2400 lines above }

function ParseIfStatementAST: Integer;
var condNode, thenNode, elseNode, pairNode, node: Integer;
begin
  ParseExpr; condNode := CurASTNode;
  Expect(tkThen, 'then');
  thenNode := ParseStatementAST;
  elseNode := -1;
  if Eat(tkElse) then
    elseNode := ParseStatementAST;

  node := AllocNode(AN_IF);
  ASTLeft[node] := condNode;
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := thenNode;
  ASTRight[pairNode] := elseNode;
  ASTRight[node] := pairNode;
  Result := node;
end;

function ParseWhileStatementAST: Integer;
var condNode, bodyNode, node: Integer;
begin
  ParseExpr; condNode := CurASTNode;
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;
  node := AllocNode(AN_WHILE);
  ASTLeft[node] := condNode;
  ASTRight[node] := bodyNode;
  Result := node;
end;

{ Synthesis helpers for the for-in generator desugar. }
function GenMakeIdent(symIdx: Integer; tk: TTypeKind): Integer;
begin
  Result := AllocNode(AN_IDENT);
  ASTIVal[Result] := symIdx;
  ASTTk[Result] := Ord(tk);
end;

function ExitNeedsAssign(value: Integer): Boolean;
{ `Exit(value)` stores into the result slot as it is. Whatever an assignment
  would convert first -- a list for a dynamic array, a class for an interface,
  an implicit operator, an array of char for a string -- or copy whole, a fixed
  array, has to BE an assignment to Result, with a bare Exit after it. Only a
  plain value of the result's own kind, or a number for a number, goes direct.
  bug-p-exit-with-a-value-skips-the-conversions-of-an-assignment }
var rs: Integer; rk, vk: TTypeKind;
begin
  Result := False;
  if (CurProc < 0) or (value < 0) then Exit;
  rs := Procs[CurProc].RetSymIdx;
  if rs < 0 then Exit;
  Result := True;
  if (ProcRetFixedArrBytes[CurProc] > 0) or ProcRetIsDynArray[CurProc] then Exit;
  rk := Syms[rs].TypeKind;
  vk := IntToTypeKind(ASTTk[value]);
  if rk = tyRecord then
    { always: an interface is a record here, and the raw copy took no reference
      for it or for the strings of a record
      bug-p-exit-with-an-interface-takes-no-reference }
    Result := True
  else if rk = tyClass then
    Result := RecIsComInterface(Syms[rs].RecName)
  else if rk = vk then
    Result := False
  else
    Result := not ((TypeIsOrdinal(rk) or TypeIsFloat(rk)) and
                   (TypeIsOrdinal(vk) or TypeIsFloat(vk)));
end;

{ Build an AN_CALL with up to 6 positional arg value-nodes (-1 = absent). No
  local arrays/open-arrays — the cross-target codegens (i386/arm32/aarch64) only
  support ordinal/pointer/string locals, and compiler.pas must cross-compile. }
function GenAddArg(callNode, prev, valNode: Integer): Integer;
var an: Integer;
begin
  if valNode < 0 then begin Result := prev; Exit; end;
  an := AllocNode(AN_ARG);
  ASTLeft[an] := valNode;
  if prev = -1 then ASTLeft[callNode] := an
  else ASTRight[prev] := an;
  Result := an;
end;

{ Eight-argument twin of GenMakeCall6, for the stackless step call: the
  instance pointer plus one pad per declared parameter (see SL_MAX_PARAMS). }
function GenMakeCall8(procIdx: Integer; retTk: TTypeKind;
                      a0, a1, a2, a3, a4, a5, a6, a7: Integer): Integer;
var prev: Integer;
begin
  Result := AllocNode(AN_CALL);
  ASTIVal[Result] := procIdx;
  ASTTk[Result] := Ord(retTk);
  prev := -1;
  prev := GenAddArg(Result, prev, a0);
  prev := GenAddArg(Result, prev, a1);
  prev := GenAddArg(Result, prev, a2);
  prev := GenAddArg(Result, prev, a3);
  prev := GenAddArg(Result, prev, a4);
  prev := GenAddArg(Result, prev, a5);
  prev := GenAddArg(Result, prev, a6);
  prev := GenAddArg(Result, prev, a7);
end;

function GenMakeCall6(procIdx: Integer; retTk: TTypeKind; a0, a1, a2, a3, a4, a5: Integer): Integer;
var prev: Integer;
begin
  Result := AllocNode(AN_CALL);
  ASTIVal[Result] := procIdx;
  ASTTk[Result] := Ord(retTk);
  prev := -1;
  prev := GenAddArg(Result, prev, a0);
  prev := GenAddArg(Result, prev, a1);
  prev := GenAddArg(Result, prev, a2);
  prev := GenAddArg(Result, prev, a3);
  prev := GenAddArg(Result, prev, a4);
  prev := GenAddArg(Result, prev, a5);
end;

function GenMakeSeq(stmt, next: Integer): Integer;
begin
  Result := AllocNode(AN_SEQ);
  ASTLeft[Result] := stmt;
  ASTRight[Result] := next;
end;

function GenMakeAssign(lhs, rhs: Integer): Integer;
begin
  Result := AllocNode(AN_ASSIGN);
  ASTLeft[Result] := lhs;
  ASTRight[Result] := rhs;
end;

{ Desugar `for x in Gen(args) do BODY` (Gen a `; generator;` routine) into:
    __g := CoAlloc(@Gen, nargs, a0,a1,a2,a3);
    while CoNext(__g) do begin x := CoCurrent(__g); BODY end;
    CoFree(__g);
  Returns the synthesised AN_SEQ. Called from ParseForStatementAST once `in`
  is seen after the loop variable. }
function GenZeroLit: Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := 0;
  ASTTk[Result] := Ord(tyInt64);
end;

{ SlSet(g, off, val) statement for the for-in desugar (the transform-side
  GenSlSetStmt is declared later and takes the generator's self sym). }
function GenSlSetStmt2(gIdx, off, valNode: Integer): Integer;
var offLit: Integer;
begin
  offLit := AllocNode(AN_INT_LIT);
  ASTIVal[offLit] := off;
  ASTTk[offLit] := Ord(tyInt64);
  Result := GenMakeCall6(FindProc('SlSet'), tyInt64,
    GenMakeIdent(gIdx, tyPointer), offLit, valNode, -1, -1, -1);
end;

{ The byte width a FLOAT slot is checkpointed at, 0 for every other kind.

  A float cannot ride SlSet/SlGet: those move an Int64, and the conversion at
  each end is NUMERIC, not a bit copy. So a Double parameter of 2.5 went in as
  its bit pattern and came back as that pattern read as an integer --
  4612811918334230528.0 -- on every target, Pascal and Nil Python alike, and a
  Double LOCAL that lived across a yield was truncated to an integer. A float
  slot is therefore copied bitwise (SlBlob/SlUnblob) at its own width, the way
  a variant or a promotable int already is.
  bug-a-a-float-parameter-of-a-stackless-generator-arrives-as-its-bit-pattern }
function SLFloatSlotBytes(tk: TTypeKind): Integer;
begin
  Result := 0;
  if tk = tySingle then Result := 4
  else if TypeIsFloat(tk) then Result := 8;
end;

{ Seed generator argument `valNode` into the instance slot at `off`, for a
  parameter stored as `ptk`. A float goes through a temp of the parameter's own
  kind (which also converts an integer argument, as the ordinary call path
  would) and is copied bitwise; everything else is the one-word SlSet. The temp
  is a local of the routine containing the call, like the variant and string
  temps above. }
function GenSeedArg(gIdx, off: Integer; ptk: TTypeKind; valNode: Integer): Integer;
var ft, nb: Integer;
begin
  nb := SLFloatSlotBytes(ptk);
  if nb = 0 then
  begin
    { a variant for a class-typed parameter -- `def g(spec=[1])`, whose default
      waits in a hidden global -- gives its object, as in a plain call }
    if PyExprMode and (ptk = tyClass) and (IntToTypeKind(ASTTk[valNode]) = tyVariant) and
       (FindProc('pyvarobj_arg') >= 0) then
      valNode := GenMakeCall6(FindProc('pyvarobj_arg'), tyPointer, valNode, -1, -1, -1, -1, -1);
    Result := GenSlSetStmt2(gIdx, off, valNode);
    { A NilPy CLASS-typed argument (a list, a dict, an instance -- typed from
      the call sites) is a raw object word in the slot, and the instance
      reads it again at every resume, long after the caller's statement and
      often after the caller itself has returned. Without a reference of its
      own the generator read a freed object: `def combinations(it, r): return
      _comb(list(it), r)` freed the fresh list when the statement ended, and
      `list(combinations(...))` answered []. The instance holds a reference
      from here, and SLReleaseLocalsAtDone drops it at done or close.
      bug-n-a-generator-does-not-hold-a-reference-to-its-object-arguments }
    if PyExprMode and (ptk = tyClass) and (FindProc('PXXObjRetain') >= 0) then
      Result := GenMakeSeq(Result, GenMakeSeq(
                  GenMakeCall6(FindProc('PXXObjRetain'), tyPointer,
                    GenSlGet(gIdx, off), -1, -1, -1, -1, -1), -1))
    { ...and a STRING argument, for the same reason: the slot holds the raw
      handle of a caller-side temporary (PasGenArgNeedsStrTemp), which the
      caller's scope drops. `def w(a): return g(a + "!", 2)` yielded
      whatever reused the freed block. }
    else if PyExprMode and (ptk = tyAnsiString) and (FindProc('PXXStrIncRef') >= 0) then
      Result := GenMakeSeq(Result, GenMakeSeq(
                  GenMakeCall6(FindProc('PXXStrIncRef'), tyPointer,
                    GenSlGet(gIdx, off), -1, -1, -1, -1, -1), -1));
    Exit;
  end;
  ft := AllocVar('', ptk);
  Result := GenMakeSeq(GenMakeAssign(GenMakeIdent(ft, ptk), valNode),
              GenMakeSeq(GenMakeCall6(FindProc('SlBlob'), tyInt64,
                GenMakeIdent(gIdx, tyPointer), GenMakeIntLit(off),
                GenMakeSlotAddr(ft), GenMakeIntLit(nb), -1, -1), -1));
end;

{ A generator's declared parameter is stored into its persistent instance slot
  by the for-in desugar, as ONE machine word. A Nil Python variant parameter is
  by-REF, so the word must be an ADDRESS — and it must outlive the loop, which a
  caller-side temporary does not: the callee reads it again at every resume,
  long after the statement that produced the argument has finished.

  So the argument gets a 16-byte heap cell (the same pycell_new a `nonlocal`
  capture uses) and the slot holds the cell. Assigning INTO the cell goes down
  the managed-variant path, so the argument is retained for the generator's
  whole life. One cell per generator instance per variant argument, released
  with neither the instance nor the loop — a bounded leak, recorded on the
  ticket rather than hidden here. }
{ @lvalue as an AST node (AN_ADDR keeps by-ref auto-deref semantics — an IsRef
  sym yields the caller's address, which is what a copy source wants). }
function GenMakeAddrOf(lv: Integer): Integer;
begin
  Result := AllocNode(AN_ADDR);
  ASTLeft[Result] := lv;
  ASTTk[Result] := Ord(tyPointer);
end;

{ AN_SLOTADDR node for sym i — the address of the local's OWN slot. }
function GenMakeSlotAddr(i: Integer): Integer;
begin
  Result := AllocNode(AN_SLOTADDR);
  ASTIVal[Result] := i;
  ASTTk[Result] := Ord(tyPointer);
end;

{ Does declared parameter k (1-based: slot 0 of the proc is the injected
  instance) of generator gpi carry a default? }
function PyGenParamHasDefault(gpi, k: Integer): Boolean;
begin
  Result := (k < Procs[gpi].ParamCount) and (k < MAX_PROC_PARAMS) and
            ProcParamHasDefault[gpi * MAX_PROC_PARAMS + k];
end;

{ Does argument `k` of this generator need a heap cell to carry it?

  ONLY a Nil Python VARIANT parameter. The test that shipped first was
  `Params[k].IsRef`, which is also true of a Pascal `var` parameter and of the
  by-ref `const record` a stackless generator takes — so a plain Pascal
  generator was told it needed pylib's pycell_new, a unit a Pascal program has
  no reason to have in scope, and test_stackless_gen went red. The by-ref
  spellings are not interchangeable: a Pascal `var` argument already has a
  caller-side address that outlives the loop, which is exactly what a Python
  temporary does not. }
function PyGenArgNeedsCell(gpi, k: Integer): Boolean;
begin
  { UNDECIDED: an `array of Variant` generator parameter answers True on its
    ELEMENT's kind. Same in the two siblings below. }
  Result := PyExprMode and (k < Procs[gpi].ParamCount) and
            Procs[gpi].Params[k].IsRef and
            (ParamStoredKind(gpi, k) = tyVariant);
end;

function GenMakeVariantArgCell(argNode: Integer; var preSeq: Integer): Integer;
var ps, newPi, callNode, asgn, derefNode: Integer;
begin
  newPi := FindProc('pycell_new');
  if newPi < 0 then
    Error('for-in generator: a variant argument needs pylib (pycell_new) in scope');
  ps := AllocVar('', tyPointer);
  { a synthesized cell pointer: exactly one level over a Variant, by
    construction. feature-a-typeref-migrate-consumers }
  SetSymPointerTo(ps, tyVariant, REC_NONE);
  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := newPi;
  ASTLeft[callNode] := -1;
  ASTTk[callNode] := Ord(tyPointer);
  preSeq := GenMakeSeq(preSeq, GenMakeSeq(
              GenMakeAssign(GenMakeIdent(ps, tyPointer), callNode), -1));
  derefNode := AllocNode(AN_DEREF);
  ASTLeft[derefNode] := GenMakeIdent(ps, tyPointer);
  ASTTk[derefNode] := Ord(tyVariant);
  preSeq := GenMakeSeq(preSeq, GenMakeSeq(
              GenMakeAssign(derefNode, argNode), -1));
  Result := GenMakeIdent(ps, tyPointer);
end;

{ A PASCAL VARIANT ARGUMENT: give it a home that outlives the loop, and pass its
  ADDRESS.

  This is the same shape as GenMakeVariantArgCell above, with the heap cell
  replaced by an ordinary local — and the reason is the sentence in
  PyGenArgNeedsCell's own comment: `a Pascal var argument already has a
  caller-side address that outlives the loop, which is exactly what a Python
  temporary does not`. A temp allocated HERE is a local of the function
  containing the for-in, so it outlives the whole loop for free, needs no
  pycell_new (a unit a Pascal program has no reason to have in scope), and is
  released by the ordinary scope-exit path rather than leaking like the cell
  does.

  Why an ADDRESS at all: a Variant value parameter is passed BY REFERENCE — its
  frame slot holds a pointer to the 16 bytes, not the bytes. Measured on a plain
  non-generator function, which spills exactly one word and calls through it. So
  the slot must carry what the callee's ABI expects to find there. }
function GenMakeVariantArgTemp(argNode: Integer; var preSeq: Integer): Integer;
var vt: Integer;
begin
  vt := AllocVar('', tyVariant);
  preSeq := GenMakeSeq(preSeq, GenMakeSeq(
              GenMakeAssign(GenMakeIdent(vt, tyVariant), argNode), -1));
  Result := GenMakeSlotAddr(vt);
end;

{ A managed STRING argument: give the generator a handle it can hold.

  A string LITERAL argument was stored into the slot RAW — the literal's own
  address, whose [-8] is the refcount word rather than a length, so `Length` in
  the body read 1073741824 (2^30, the never-free sentinel). The ordinary call
  path materialises a literal into a handle; the slot store did not, because
  it goes through SlSet(g, off, val: Int64) and nothing on that path asks what
  the parameter's type needs.

  Assigning through an AnsiString local does the materialisation the normal path
  does, and the local belongs to the function containing the for-in — so it also
  RETAINS the string for the whole loop, which storing a bare handle into an
  untracked slot never did. Same reasoning as GenMakeVariantArgTemp.
  bug-a-a-string-literal-passed-to-a-stackless-generator-is-stored-without-being-materialised }
function GenMakeStrArgTemp(argNode: Integer; var preSeq: Integer): Integer;
var st: Integer;
begin
  st := AllocVar('', tyAnsiString);
  preSeq := GenMakeSeq(preSeq, GenMakeSeq(
              GenMakeAssign(GenMakeIdent(st, tyAnsiString), argNode), -1));
  Result := GenMakeIdent(st, tyAnsiString);
end;

{ Does argument `k` of this generator need the managed-string treatment?

  Nil Python too, despite the name: a Nil Python parameter is usually a
  variant (and takes the cell), but one every call site passes a str literal
  is inferred AnsiString, and its literal went into the slot raw exactly as
  the Pascal one above used to -- `for x in gen("hi")` and `next(gen("hi"))`
  segfaulted on every target, while `gen(t)` (a variant parameter) worked.
  bug-nilpy-a-generator-called-with-a-str-literal-segfaults }
function PasGenArgNeedsStrTemp(gpi, k: Integer): Boolean;
begin
  Result := (k < Procs[gpi].ParamCount) and
            (not Procs[gpi].Params[k].IsRef) and
            (ParamStoredKind(gpi, k) = tyAnsiString);
end;

{ Does argument `k` of this generator need its ADDRESS taken?

  A BY-REF parameter's instance slot persists the caller's ADDRESS — that is the
  arm AssignStacklessSlots, SLSaveLocals and SLRestoreLocals all take for it. The
  caller stored the argument the same way it stores every other one, which
  evaluates it as a VALUE, so the two ends disagreed about what the word means.

  It went unnoticed because it does not fire for the by-ref shape people write
  most: a RECORD argument's bare ident already evaluates to its address, so
  `const r: TR` and `r: TR` were right by construction. A scalar `var m: Int64`
  evaluates to 40, which the step function then dereferenced.
  bug-a-a-var-parameter-of-a-stackless-generator-stores-the-value-where-the-slot-expects-an-address }
function PasGenArgNeedsAddr(gpi, k: Integer): Boolean;
begin
  Result := (not PyExprMode) and (k < Procs[gpi].ParamCount) and
            Procs[gpi].Params[k].IsRef;
end;

{ Does argument `k` of this generator need the Pascal variant-temp treatment?
  The complement of PyGenArgNeedsCell: a VARIANT parameter that is NOT already
  spelled by-ref and is not NilPy's (which has its own cell). }
function PasGenArgNeedsTemp(gpi, k: Integer): Boolean;
begin
  Result := (not PyExprMode) and (k < Procs[gpi].ParamCount) and
            (not Procs[gpi].Params[k].IsRef) and
            (ParamStoredKind(gpi, k) = tyVariant);
end;

{ The INSTANCE OFFSET of generator argument `k` (1-based).

  Slots are assigned by AssignStacklessSlots in sym order, and a multi-word
  parameter (a record, a promotable int) takes more than one — so the ARGUMENT
  index and the SLOT index diverge as soon as any earlier parameter is wider
  than a machine word. The six stores below used to spell SL_OFF_SLOTS + 8*(k-1)
  literally, which agrees with the generator's own SL_OFF_SLOTS + 8*SymGenSlot[]
  only while every parameter is one word. Ask the slot map instead; it is the
  same map the generator reads. }
function GenArgSlotOff(gpi, k: Integer): Integer;
var ps: Integer;
begin
  Result := SL_OFF_SLOTS + 8 * (k - 1);
  if k >= Procs[gpi].ParamCount then Exit;
  { The offset AssignStacklessSlots RECORDED for this proc, not SymGenSlot of
    the parameter's symbol: the call can come after the generator's scope has
    closed and a LATER routine has reused those symbol indices, which reset
    SymGenSlot to -1 or set it to the later routine's own slot. Any stackless
    generator declared after G then made every `for .. in G(..)` seed the wrong
    slots -- a string parameter crashed, an ordinal one read its neighbour --
    on every target.
    bug-a-a-stackless-generator-called-after-a-later-generator-seeds-the-wrong-slots }
  if (k <= SL_MAX_PARAMS) and (ProcGenArgOff[gpi * (SL_MAX_PARAMS + 1) + k] > 0) then
  begin
    Result := ProcGenArgOff[gpi * (SL_MAX_PARAMS + 1) + k] - 1;
    Exit;
  end;
  ps := Procs[gpi].Params[k].SymIdx;
  if (ps >= 0) and (SymGenSlot[ps] >= 0) then
    Result := SL_OFF_SLOTS + 8 * SymGenSlot[ps];
end;

{ Concatenate two AN_SEQ statement chains, keeping `a` first (-1 = empty).
  chainSeq does the same job but is declared with the stackless transform, far
  below this desugar. }
function chainSeqFwd(a, b: Integer): Integer;
var t: Integer;
begin
  if a < 0 then begin Result := b; Exit; end;
  if b < 0 then begin Result := a; Exit; end;
  t := a;
  while ASTRight[t] >= 0 do t := ASTRight[t];
  ASTRight[t] := b;
  Result := a;
end;

{ The generator for-in's teardown (SlFree / CoFree) as a FINALIZER rather than
  a trailing statement. It was a trailing statement, so an exception raised in
  the generator body or in the loop body propagated to an enclosing handler and
  walked straight past the free -- leaking the instance once per escaping raise
  (measured: 0.986 blocks/raise stackless, and the coroutine's whole 64 KB stack
  stackful). `exit` and a `goto` out of the loop skipped it identically. The
  class-enumerator for-in further down this file has always used this shape for
  its `Free`; the two generator arms were the ones that did not.

  THE ONE CASE THAT KEEPS THE OLD SHAPE, and it is not a preference: inside a
  STACKLESS generator, a `yield` in the loop body would then sit inside a
  try/finally, and SLCheckEligible rejects exactly that ("yield only allowed at
  top level or inside for/while/if/case") because the flattener has no arm to
  split a state machine across a finally frame -- the same v1 restriction that
  rejects a source-level `try` around a yield. Wrapping unconditionally turned
  the nested-generator pattern `for v in Inner(n) do yield v` from working code
  into a compile error, which the probe caught. So a stackless consumer whose
  loop body suspends keeps the trailing free and keeps its leak; every other
  shape gets the finalizer. GenTryDepth is deliberately NOT touched either way
  -- that counter is about SOURCE `try` statements, and bumping it here would
  reject the same nested generator from the other direction.

  Returns the STATEMENT CHAIN that follows the instance setup, so the no-wrap
  arm is byte-identical to the shape this replaced.

  Note the guard is `CurProcIsStackless`, not `CurProcIsGenerator`: a STACKFUL
  consumer yielding inside the loop is fine, because CoSwitch saves and restores
  BSS_EXC_TOP per context, so the finally frame lives on the coroutine's own
  stack and is still there when it is resumed.
  bug-a-a-generator-instance-is-not-freed-when-an-exception-escapes-the-for-in }
function GenForInGenTeardown(whileNode, callFree: Integer): Integer;
var tryNode: Integer;
begin
  if CurProcIsStackless and SLHasYield(whileNode) then
  begin
    GenForInGenTeardown := GenMakeSeq(whileNode, GenMakeSeq(callFree, -1));
    Exit;
  end;
  { A DESUGAR THAT SYNTHESISES A try/finally MUST ASK FOR THE EXCEPTION RUNTIME.
    Nothing downstream infers it: the enabling scan looks for a SOURCE `try`
    (pasparser_prog.inc's hasExceptions), so a program that never writes one got
    ExcRaiseAddr = 0 and the AN_TRY_FINALLY lowering's IR_RAISE compiled to
    `call 0`. IREmitCodeCall's guard turned that into a compiler error rather
    than the infinite entry-point loop it would otherwise be, which is the only
    reason this was a build failure and not a hang.

    The stackful arm never showed it because EnableCoroutineRuntime already
    calls EnableExceptionRuntime (CoSwitch saves BSS_EXC_TOP), so `uses
    coroutine` supplied it by accident. `uses slgen` alone does not, and
    test_stackless_gen.pas is exactly that program. }
  EnableExceptionRuntime;
  tryNode := AllocNode(AN_TRY_FINALLY);
  ASTLeft[tryNode] := whileNode;
  ASTRight[tryNode] := callFree;
  GenForInGenTeardown := GenMakeSeq(tryNode, -1);
end;

{ Tear down a for-in's stackless instance held in local `gIdx`, a generator
  of proc `gpi`: when it did not run to the end, set SL_STATE_CLOSE and step
  it once so it releases what its locals hold (BuildStacklessStep); then free
  the block and nil the local. ONLY when not done -- after the fall-off the
  slots still hold the released values, and a second restore would release
  them again. The nil is what lets an ENCLOSING generator's own teardown find
  the local and know the instance is already gone.

  The step's ABI is (self + the declared params); only self is real, the rest
  are padded exactly as the advance call pads them -- by-ref ones with the
  addressable instance local. Built fresh per call: a node used twice is
  emitted twice. }
function GenSlCloseAndFree(gIdx, gpi: Integer): Integer;
var sa: array[1..6] of Integer; k, closeIf, closePair, lit: Integer;
begin
  for k := 1 to 6 do
  begin
    sa[k] := -1;
    if ProcGenParamCnt[gpi] >= k then
      if Procs[gpi].Params[k].IsRef then sa[k] := GenMakeIdent(gIdx, tyPointer)
      else sa[k] := GenZeroLit;
  end;
  closeIf := AllocNode(AN_IF);
  ASTLeft[closeIf] := GenMakeCmp(Ord(tkEq),
    GenMakeCall6(FindProc('SlGet'), tyInt64, GenMakeIdent(gIdx, tyPointer),
                 GenMakeIntLit(SL_OFF_DONE), -1, -1, -1, -1),
    GenMakeIntLit(0));
  closePair := AllocNode(AN_PAIR);
  ASTLeft[closePair] := GenMakeSeq(
    GenSlSetStmt2(gIdx, SL_OFF_STATE, GenMakeIntLit(SL_STATE_CLOSE)),
    GenMakeSeq(GenMakeCall8(gpi, tyBoolean, GenMakeIdent(gIdx, tyPointer),
                            sa[1], sa[2], sa[3], sa[4], sa[5], sa[6], -1), -1));
  ASTRight[closePair] := -1;
  ASTRight[closeIf] := closePair;
  lit := AllocNode(AN_INT_LIT); ASTIVal[lit] := 0; ASTTk[lit] := Ord(tyPointer);
  Result := GenMakeSeq(closeIf,
            GenMakeSeq(GenMakeCall6(FindProc('SlFree'), tyPointer,
                         GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1),
            GenMakeSeq(GenMakeAssign(GenMakeIdent(gIdx, tyPointer), lit), -1)));
end;

function ParseForInGeneratorAST(varIdx, gpi, recvNode, elemPrologue: Integer): Integer;
var
  dbgK: Integer;   { PXXDBG=a.slslot probe only }
  savedHoist, argHoist, hoistSeq: Integer;
  bodyNode, nargs, gIdx: Integer;
  a0, a1, a2, a3, a4, a5: Integer;
  procAddr, nargsLit, callAlloc, callNext, callCur, callFree: Integer;
  assignG, assignX, whileNode, innerSeq, instLit: Integer;
  sa1, sa2, sa3, sa4, sa5, sa6: Integer;
  paCoAlloc, paCoNext, paCoCurrent, paCoFree: Integer;
  curDeref, elemT: Integer;
begin
  if Syms[varIdx].TypeKind = tyAuto then
    Error('for var .. in <generator>: inline loop variable not yet supported here — declare the variable explicitly (feature-inline-loop-var-rio)');
  { PARK the Nil Python hoist queue across the argument parse. A Python argument
    can need setup statements of its own — a list/dict LITERAL is built by
    hoisted statements, not by one expression node — and this desugar bypasses
    the statement loop that would normally flush them. Dropped, the literal was
    never constructed and the generator received None: `for v in g(["a","b"])`
    raised a TypeError from inside `g`, while `d = ["a","b"]; for v in g(d)`
    worked, which is the tell. They are spliced back in ahead of the instance
    setup below, since the setup CONSUMES what they build. }
  argHoist := -1;
  savedHoist := PyHoistPark;
  { unused args default to 0 (no local array — must cross-compile) }
  a0 := GenZeroLit; a1 := GenZeroLit; a2 := GenZeroLit; a3 := GenZeroLit;
  a4 := GenZeroLit; a5 := GenZeroLit;
  nargs := 0;
  { A generator METHOD is an ordinary generator whose first declared parameter
    is `self`, so the receiver is simply argument 0 and the rest of this desugar
    is unchanged. The caller has already parsed it (it is an arbitrary
    expression, and only the frontend knows how to read one). }
  if recvNode >= 0 then
  begin
    a0 := recvNode;
    nargs := 1;
  end;
  if Eat(tkLParen) then
  begin
    if CurTok.Kind <> tkRParen then
      repeat
        { A record argument (a stackless generator's `const pos: TRec` param is
          by-ref) is carried as its ADDRESS in the instance slot — the record
          value itself doesn't fit the one-word SlAlloc args, and ParseExpr has
          no value node for a bare record lvalue anyway. Parse it as an lvalue
          and take its address; the record must outlive the loop (a caller-side
          variable does). Stackless only: the stackful CoAlloc path keeps its
          existing lowering untouched. }
        if ProcIsStackless[gpi] and (CurTok.Kind = tkIdent) and
           (FindSym(CurTok.SVal) >= 0) and
           (Syms[FindSym(CurTok.SVal)].TypeKind = tyRecord) and
           (not Syms[FindSym(CurTok.SVal)].IsArray) then
        begin
          sa1 := FindSym(CurTok.SVal); sa2 := TokPos - 1; Next;
          instLit := AllocNode(AN_ADDR);
          ASTLeft[instLit] := ParseLValueAST(sa1, sa2);
          ASTTk[instLit] := Ord(tyPointer);
          CurASTNode := instLit;
        end
        else if PyExprMode then
          PyParseBoolExpr        { the Nil Python expression grammar, not Pascal's }
        else
          ParseExpr;
        case nargs of
          0: a0 := CurASTNode;
          1: a1 := CurASTNode;
          2: a2 := CurASTNode;
          3: a3 := CurASTNode;
          { …and two more for a STACKLESS generator only; the stackful CoAlloc
            below packs its arguments into one call and still stops at four. }
          4: if ProcIsStackless[gpi] then a4 := CurASTNode
             else Error('for-in generator: at most 4 arguments (v1)');
          5: if ProcIsStackless[gpi] then a5 := CurASTNode
             else Error('for-in generator: at most 4 arguments (v1)');
          else Error('for-in generator: at most ' + AIntToStr(SL_MAX_PARAMS)
                     + ' arguments (v1)');
        end;
        Inc(nargs);
      until not Eat(tkComma);
    Expect(tkRParen, ')');
  end;
  { A NilPy generator's omitted trailing argument takes its declared default,
    and a wrong count is refused, as the VALUE path (PyBuildGeneratorValue)
    already did. This path checked neither: `for v in g(5)` over
    `def g(n, step=2)` seeded step as 0 and looped forever, and a surplus
    argument -- `*xs` collects nothing here -- landed in a slot the body never
    reads, leaving xs nil (Runtime error 216). Params[0] is the injected
    instance, so declared parameter k is slot k + 1. }
  if PyExprMode then
  begin
    while (nargs < ProcGenParamCnt[gpi]) and (nargs < 6) and
          PyGenParamHasDefault(gpi, nargs + 1) do
    begin
      case nargs of
        0: a0 := DefaultArgValueNode(gpi, 1);
        1: a1 := DefaultArgValueNode(gpi, 2);
        2: a2 := DefaultArgValueNode(gpi, 3);
        3: a3 := DefaultArgValueNode(gpi, 4);
        4: a4 := DefaultArgValueNode(gpi, 5);
        5: a5 := DefaultArgValueNode(gpi, 6);
      end;
      Inc(nargs);
    end;
    if ProcPyStarIdx[gpi] >= 0 then
      Error('Nil Python: a generator with *args is not supported yet (`'
            + Procs[gpi].Name + '`)');
    if nargs > ProcGenParamCnt[gpi] then
      Error('Nil Python: too many arguments to generator `'
            + Procs[gpi].Name + '`');
    if nargs < ProcGenParamCnt[gpi] then
      Error('Nil Python: generator `' + Procs[gpi].Name + '` needs '
            + AIntToStr(ProcGenParamCnt[gpi]) + ' argument(s), got '
            + AIntToStr(nargs));
  end;
  argHoist := PyHoistPark;      { what the arguments queued }
  PyHoistRestore(savedHoist);   { …and the enclosing statement's own queue back }
  { The header's tail is the FRONTEND's, not the generator machinery's: Pascal
    writes `do <statement>`, Nil Python writes `: <suite>`. PyParseSuite, not
    PyParseBlock — the latter expects to be standing inside the block already and
    reports `unexpected token` on the NEWLINE/INDENT the header still owns. }
  if PyExprMode then
  begin
    Expect(tkColon, ':');
    bodyNode := PyParseSuite;
  end
  else
  begin
    Expect(tkDo, 'do');
    bodyNode := ParseStatementAST;
  end;

  { Named, not anonymous: an enclosing STACKLESS generator finds the locals
    that hold an inner generator's instance by this prefix and closes them
    when it is torn down itself (SLReleaseLocalsAtDone). The procedure index
    is in the name because that is what the close call needs. }
  Inc(GenForInInstSeq);
  gIdx := AllocVar('$slgen.' + AIntToStr(gpi) + '.' + AIntToStr(GenForInInstSeq), tyPointer);
  nargsLit := AllocNode(AN_INT_LIT);  ASTIVal[nargsLit] := nargs; ASTTk[nargsLit] := Ord(tyInt64);

  if ProcIsStackless[gpi] then
  begin
    { Stackless: alloc + zero an instance, then store each provided argument
      into its persistent slot with its own SlSet — NOT the packed
      SlAlloc(instSize, nargs, a0..a3): its 6 Int64 params are 12 argument
      words, over the riscv32 backend's 8-word call limit. Advance by calling
      the generator's step function directly (the compiler knows it — PXX
      cannot call through a stored proc pointer with args).
        __g := SlNew(instSize);
        SlSet(__g, SLOTS+8k, ak) for each provided arg;
        while Gen(__g) do begin x := SlCurrent(__g); BODY end;
        SlFree(__g); }
    if (FindProc('SlNew') < 0) or (FindProc('SlSet') < 0) or
       (FindProc('SlCurrent') < 0) or (FindProc('SlFree') < 0) then
      Error('for-in generator: the slgen unit is not in scope (add `uses slgen;`)');
    instLit := AllocNode(AN_INT_LIT); ASTIVal[instLit] := ProcGenInstSize[gpi]; ASTTk[instLit] := Ord(tyInt64);
    callAlloc := GenMakeCall6(FindProc('SlNew'), tyPointer, instLit, -1, -1, -1, -1, -1);
    assignG := GenMakeAssign(GenMakeIdent(gIdx, tyPointer), callAlloc);
    assignG := GenMakeSeq(assignG, -1);
    { The arguments' own setup runs FIRST — the slot stores read what it builds.
      The hoist queue is already an AN_SEQ chain in queue order, so it is
      CONCATENATED at its tail rather than re-queued statement by statement:
      prepending them one at a time reverses the order, and a literal's setup is
      order-dependent (build the list, then append to it). }
    if argHoist >= 0 then
    begin
      hoistSeq := argHoist;
      while ASTRight[hoistSeq] >= 0 do hoistSeq := ASTRight[hoistSeq];
      ASTRight[hoistSeq] := assignG;
      assignG := argHoist;
    end;
    if PxxDbgEnabled('a.slslot') then
    begin
      WriteLn('a.slslot caller: proc=', Procs[gpi].Name, ' nargs=', nargs,
              ' instsize=', ProcGenInstSize[gpi], ' paramcount=', Procs[gpi].ParamCount);
      for dbgK := 1 to nargs do
        if dbgK < Procs[gpi].ParamCount then
          WriteLn('a.slslot   arg', dbgK, ': storeoff=', SL_OFF_SLOTS + 8 * (dbgK - 1),
                  ' paramsym=', Procs[gpi].Params[dbgK].SymIdx,
                  ' symgenslot=', SymGenSlot[Procs[gpi].Params[dbgK].SymIdx],
                  ' realoff=', SL_OFF_SLOTS + 8 * SymGenSlot[Procs[gpi].Params[dbgK].SymIdx],
                  { STORED kind on purpose: a debug print wants the field as
                    it is, not a refusal. }
                  ' tk=', Ord(ParamStoredKind(gpi, dbgK)));
    end;
    if nargs >= 1 then
    begin
      if PyGenArgNeedsCell(gpi, 1) then a0 := GenMakeVariantArgCell(a0, assignG)
      else if PasGenArgNeedsTemp(gpi, 1) then a0 := GenMakeVariantArgTemp(a0, assignG)
      else if PasGenArgNeedsAddr(gpi, 1) then a0 := GenMakeAddrOf(a0)
      else if PasGenArgNeedsStrTemp(gpi, 1) then a0 := GenMakeStrArgTemp(a0, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 1), ParamStoredKind(gpi, 1), a0), -1));
    end;
    if nargs >= 2 then
    begin
      if PyGenArgNeedsCell(gpi, 2) then a1 := GenMakeVariantArgCell(a1, assignG)
      else if PasGenArgNeedsTemp(gpi, 2) then a1 := GenMakeVariantArgTemp(a1, assignG)
      else if PasGenArgNeedsAddr(gpi, 2) then a1 := GenMakeAddrOf(a1)
      else if PasGenArgNeedsStrTemp(gpi, 2) then a1 := GenMakeStrArgTemp(a1, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 2), ParamStoredKind(gpi, 2), a1), -1));
    end;
    if nargs >= 3 then
    begin
      if PyGenArgNeedsCell(gpi, 3) then a2 := GenMakeVariantArgCell(a2, assignG)
      else if PasGenArgNeedsTemp(gpi, 3) then a2 := GenMakeVariantArgTemp(a2, assignG)
      else if PasGenArgNeedsAddr(gpi, 3) then a2 := GenMakeAddrOf(a2)
      else if PasGenArgNeedsStrTemp(gpi, 3) then a2 := GenMakeStrArgTemp(a2, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 3), ParamStoredKind(gpi, 3), a2), -1));
    end;
    if nargs >= 4 then
    begin
      if PyGenArgNeedsCell(gpi, 4) then a3 := GenMakeVariantArgCell(a3, assignG)
      else if PasGenArgNeedsTemp(gpi, 4) then a3 := GenMakeVariantArgTemp(a3, assignG)
      else if PasGenArgNeedsAddr(gpi, 4) then a3 := GenMakeAddrOf(a3)
      else if PasGenArgNeedsStrTemp(gpi, 4) then a3 := GenMakeStrArgTemp(a3, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 4), ParamStoredKind(gpi, 4), a3), -1));
    end;
    if nargs >= 5 then
    begin
      if PyGenArgNeedsCell(gpi, 5) then a4 := GenMakeVariantArgCell(a4, assignG)
      else if PasGenArgNeedsTemp(gpi, 5) then a4 := GenMakeVariantArgTemp(a4, assignG)
      else if PasGenArgNeedsAddr(gpi, 5) then a4 := GenMakeAddrOf(a4)
      else if PasGenArgNeedsStrTemp(gpi, 5) then a4 := GenMakeStrArgTemp(a4, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 5), ParamStoredKind(gpi, 5), a4), -1));
    end;
    if nargs >= 6 then
    begin
      if PyGenArgNeedsCell(gpi, 6) then a5 := GenMakeVariantArgCell(a5, assignG)
      else if PasGenArgNeedsTemp(gpi, 6) then a5 := GenMakeVariantArgTemp(a5, assignG)
      else if PasGenArgNeedsAddr(gpi, 6) then a5 := GenMakeAddrOf(a5)
      else if PasGenArgNeedsStrTemp(gpi, 6) then a5 := GenMakeStrArgTemp(a5, assignG);
      assignG := GenMakeSeq(assignG, GenMakeSeq(GenSeedArg(gIdx, GenArgSlotOff(gpi, 6), ParamStoredKind(gpi, 6), a5), -1));
    end;

    { advance = a direct call to the step function with the instance pointer.
      The step proc's ABI is (self + the declared params); only self is real (the
      declared params are restored from the instance), but the call must provide
      one arg per param — the internal-call codegen pops ParamCount registers, so
      a short arg list would unbalance the stack. Pad with zeros. }
    { A by-ref (var / const-record) declared param can't be padded with a zero
      literal: the call lowering marshals by-ref args via IRLowerAddress, and a
      literal has no address. Pad those with the (addressable) instance var —
      the callee never reads the incoming pad, its restore prologue overwrites
      every param slot from the instance. }
    sa1 := -1; sa2 := -1; sa3 := -1; sa4 := -1; sa5 := -1; sa6 := -1;
    if ProcGenParamCnt[gpi] >= 1 then
      if Procs[gpi].Params[1].IsRef then sa1 := GenMakeIdent(gIdx, tyPointer) else sa1 := GenZeroLit;
    if ProcGenParamCnt[gpi] >= 2 then
      if Procs[gpi].Params[2].IsRef then sa2 := GenMakeIdent(gIdx, tyPointer) else sa2 := GenZeroLit;
    if ProcGenParamCnt[gpi] >= 3 then
      if Procs[gpi].Params[3].IsRef then sa3 := GenMakeIdent(gIdx, tyPointer) else sa3 := GenZeroLit;
    if ProcGenParamCnt[gpi] >= 4 then
      if Procs[gpi].Params[4].IsRef then sa4 := GenMakeIdent(gIdx, tyPointer) else sa4 := GenZeroLit;
    if ProcGenParamCnt[gpi] >= 5 then
      if Procs[gpi].Params[5].IsRef then sa5 := GenMakeIdent(gIdx, tyPointer) else sa5 := GenZeroLit;
    if ProcGenParamCnt[gpi] >= 6 then
      if Procs[gpi].Params[6].IsRef then sa6 := GenMakeIdent(gIdx, tyPointer) else sa6 := GenZeroLit;
    callNext := GenMakeCall8(gpi, tyBoolean, GenMakeIdent(gIdx, tyPointer),
                             sa1, sa2, sa3, sa4, sa5, sa6, -1);
    callCur := GenMakeCall6(FindProc('SlCurrent'), tyInt64, GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1);
    if SymIsRecordTyped(varIdx) then
    begin
      { Record element: the CURRENT word holds the ADDRESS of the record region
        at the instance tail (published at each yield) — deref and copy into the
        loop variable, same shape as the stackful CoCurrent path below.

        SymIsRecordTyped, not `TypeKind = tyRecord`: an ARRAY-typed loop
        variable carries the ELEMENT's kind there, so an `array of TRec` loop
        var entered this branch and put a record id on the AN_DEREF that
        ResolveNodeRec then SIZES THE COPY from -- a garbage copy, silently.
        audit-a-typekind-tyrecord-is-not-a-guard-against-an-array-symbol }
      curDeref := AllocNode(AN_DEREF);
      ASTLeft[curDeref] := callCur;
      ASTTk[curDeref] := Ord(tyRecord);
      ASTIVal[curDeref] := SymOwnRecOf(varIdx);
      assignX := GenMakeAssign(GenMakeIdent(varIdx, tyRecord), curDeref);
    end
    else if ProcGenElemTk[gpi] = tyVariant then
    begin
      { Variant element — every Nil Python generator. Same indirection as the
        record case (CURRENT holds the region's address), but the copy out is an
        ordinary variant assignment, so the loop variable retains it properly. }
      curDeref := AllocNode(AN_DEREF);
      ASTLeft[curDeref] := callCur;
      ASTTk[curDeref] := Ord(tyVariant);
      assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), curDeref);
    end
    else if SLFloatSlotBytes(ProcGenElemTk[gpi]) > 0 then
    begin
      { FLOAT element: the step blobbed its bits into the CURRENT word (see
        SLLowerYield); unblob them into a temp of the element kind and assign
        from that, so a Single element still converts into a Double loop
        variable the ordinary way. }
      elemT := AllocVar('', ProcGenElemTk[gpi]);
      assignX := GenMakeSeq(GenMakeCall6(FindProc('SlUnblob'), tyInt64,
                   GenMakeIdent(gIdx, tyPointer), GenMakeIntLit(SL_OFF_CURRENT),
                   GenMakeSlotAddr(elemT),
                   GenMakeIntLit(SLFloatSlotBytes(ProcGenElemTk[gpi])), -1, -1),
                 GenMakeSeq(GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind),
                   GenMakeIdent(elemT, ProcGenElemTk[gpi])), -1));
    end
    else
      assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), callCur);

    { A TUPLE loop target — `for a, b, c in gen():` — binds the yielded element
      to a hidden name and then unpacks it. The unpack statements are built by
      the frontend (only it knows how to index a Python tuple) and run here,
      between the element assignment and the body. }
    innerSeq := GenMakeSeq(assignX,
                  chainSeqFwd(elemPrologue, GenMakeSeq(bodyNode, -1)));
    whileNode := AllocNode(AN_WHILE);
    ASTLeft[whileNode] := callNext;
    ASTRight[whileNode] := innerSeq;

    callFree := GenMakeCall6(FindProc('SlFree'), tyPointer, GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1);
    { A `break` (or a raise) leaves the loop with the instance not done:
      close it, free it, and nil the local -- see GenSlCloseAndFree. }
    callFree := GenSlCloseAndFree(gIdx, gpi);
    Result := GenMakeSeq(assignG, GenForInGenTeardown(whileNode, callFree));
    Exit;
  end;

  { Stackful: CoAlloc / while CoNext / CoCurrent / CoFree (heap coroutine stack). }
  { THIS IS THE ONLY CALLER OF CoAlloc/CoNext, and a stackful generator's
    exception handling depends on it. The generator body prologue links its
    exception chain to the resumer's ONCE, at first entry, which is correct only
    while creation and every resume share a frame -- true here because both
    happen in this desugar and the resume is at the loop head. A second driver
    would have to refresh the link per resume. See CoAlloc in lib/rtl/coroutine.pas.
    bug-a-an-exception-raised-in-a-stackful-generator-body-does-not-reach-the-for-in-handler }
  paCoAlloc   := FindProc('CoAlloc');
  paCoNext    := FindProc('CoNext');
  paCoCurrent := FindProc('CoCurrent');
  paCoFree    := FindProc('CoFree');
  if (paCoAlloc < 0) or (paCoNext < 0) or (paCoCurrent < 0) or (paCoFree < 0) then
    Error('for-in generator: the coroutine unit is not in scope (add `uses coroutine;`)');

  procAddr := AllocNode(AN_PROCADDR); ASTIVal[procAddr] := gpi; ASTTk[procAddr] := Ord(tyPointer);

  callAlloc := GenMakeCall6(paCoAlloc, tyPointer, procAddr, nargsLit, a0, a1, a2, a3);
  assignG := GenMakeAssign(GenMakeIdent(gIdx, tyPointer), callAlloc);

  callNext := GenMakeCall6(paCoNext, tyBoolean, GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1);

  callCur := GenMakeCall6(paCoCurrent, tyInt64, GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1);
  if SymIsRecordTyped(varIdx) then
  begin
    { Record element: CoCurrent returns the address of the yielded record (in the
      generator's preserved frame); deref it and copy into the loop variable. The
      record id is carried on the deref node so ResolveNodeRec sizes the copy --
      which is why the array hole matters here: see the stackless twin above.
      audit-a-typekind-tyrecord-is-not-a-guard-against-an-array-symbol }
    curDeref := AllocNode(AN_DEREF);
    ASTLeft[curDeref] := callCur;
    ASTTk[curDeref] := Ord(tyRecord);
    ASTIVal[curDeref] := SymOwnRecOf(varIdx);
    assignX := GenMakeAssign(GenMakeIdent(varIdx, tyRecord), curDeref);
  end
  else
    assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), callCur);

  innerSeq := GenMakeSeq(assignX, GenMakeSeq(bodyNode, -1));
  whileNode := AllocNode(AN_WHILE);
  ASTLeft[whileNode] := callNext;
  ASTRight[whileNode] := innerSeq;

  { CoFree releases the coroutine's CO_STACK (64 KB) as well as the instance, so
    the unwind path matters more here than in the stackless twin -- an escaping
    raise cost 64 KB of address space a time. Running CoFree on the unwind is
    safe because the raise has already longjmp'd back onto the CONSUMER's stack:
    the coroutine stack being freed is not the one we are standing on, and
    nothing will return into it. }
  callFree := GenMakeCall6(paCoFree, tyPointer, GenMakeIdent(gIdx, tyPointer), -1, -1, -1, -1, -1);

  Result := GenMakeSeq(assignG, GenForInGenTeardown(whileNode, callFree));
end;

{ ===== Native `for x in <array|string|enum-type>` (Slice A) =====
  Desugars the FPC native-tier for-in sources into a plain indexed while loop in
  the AST, so all targets get it from shared lowering (no per-target codegen).
  Element semantics are by value: `x := C[__i]` per iteration. }

function GenMakeIntLit(v: Int64): Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := v;
  ASTTk[Result] := Ord(tyInt64);
end;

function GenMakeBinop(op: TTokenKind; l, r: Integer; tk: TTypeKind): Integer;
begin
  Result := AllocNode(AN_BINOP);
  ASTIVal[Result] := Ord(op);
  ASTLeft[Result] := l;
  ASTRight[Result] := r;
  ASTTk[Result] := Ord(tk);
end;


{ Length(symIdx) as an AST call node, matching what tkLength parsing builds: the
  argument is the container lvalue (by-ref). Works for ansistring/dynarray/open-
  array; the IR Length lowering reads the right header per the base symbol. }
function GenMakeLengthCall(symIdx: Integer; tk: TTypeKind): Integer;
var argSeq: Integer;
begin
  Result := AllocNode(AN_CALL);
  ASTIVal[Result] := -Ord(tkLength);
  ASTTk[Result] := Ord(tyInteger);
  argSeq := AllocNode(AN_ARG);
  ASTLeft[argSeq] := GenMakeIdent(symIdx, tk);
  ASTLeft[Result] := argSeq;
end;

{ Length(<arbitrary value node>): same intrinsic call as GenMakeLengthCall but
  wraps a caller-supplied node (e.g. an AN_FIELD over Self) instead of a bare
  symbol. Used by the for-in loop builder so the container can be either a plain
  variable or an implicit-Self field. }
function GenMakeLengthCallNode(valNode: Integer): Integer;
var argSeq: Integer;
begin
  Result := AllocNode(AN_CALL);
  ASTIVal[Result] := -Ord(tkLength);
  ASTTk[Result] := Ord(tyInteger);
  argSeq := AllocNode(AN_ARG);
  ASTLeft[argSeq] := valNode;
  ASTLeft[Result] := argSeq;
end;

{ ===== Structural enumerator for-in (Slice B) =====
  A zero-extra-arg method call C.M (self only). Handles virtual dispatch. }
{ WHICH MEMBER PLAYS EACH HALF OF THE for-in PROTOCOL, for this enumerator.

  By default the literal names -- MoveNext and Current -- but FPC lets a type
  NOMINATE any method and any property with the member directives
  `enumerator MoveNext;` / `enumerator Current;`, which is how tforin9's
  IMyIterator spells them StepForward and Value.

  TWO RESOLVERS AND EVERY READER GOES THROUGH ONE OF THEM, for the reason the
  directive exists: a type carrying the directive very often ALSO has no member
  of the literal name, so a caller that asks by name gets -1 and reports the
  enumerator as malformed. Both the check and the lowering must ask the same
  question, or a loop is accepted by one rule and lowered by another. }
function EnumeratorMoveNextMeth(enumIdx: Integer): Integer;
begin
  if enumIdx < 0 then begin EnumeratorMoveNextMeth := -1; Exit; end;
  EnumeratorMoveNextMeth := UClsEnumMoveNextM[enumIdx];
  if EnumeratorMoveNextMeth < 0 then
    EnumeratorMoveNextMeth := FindUMeth(enumIdx, 'MoveNext');
  { A MoveNext THAT TAKES ARGUMENTS IS NOT THE PROTOCOL'S MoveNext, and the
    lowering calls it with none -- GenMakeMethodCallM passes the instance and no
    argument list, so the parameter slot was never written and the loop ran on
    whatever was in it. fpc refuses the enumerator outright (`Cannot find a
    "MoveNext" method in enumerator "T"`), at the operator DECLARATION for the
    operator arm and at the loop for GetEnumerator; we refuse at the loop, which
    is the one place BOTH arms already share -- this routine's own header is the
    reason, and putting the rule at either call site instead is how one arm
    stays wrong.

    MEASURED WRONG ON BOTH ARMS, 2026-09-08, compiler 70dffa8a0e51: an
    `operator enumerator` and a `GetEnumerator` each returning a class whose
    MoveNext takes an Integer both compiled clean where fpc refuses both.
    tforin22.pp had been PASSING as a `%FAIL` row, and not because of this
    check -- its container is the literal `1`, which the for-in dispatch refused
    at an unrelated tkIdent gate. Removing that gate is what exposed this, so
    the row was green for a reason with nothing to do with what it asserts.

    ParamCount COUNTS Self for a class method -- the interface-signature check in
    pasparser_decl.inc prints `ParamCount - 1` as the user-visible arity -- so
    `> 1` is the test. Deliberately NOT `<> 1`: an interface method's row need
    not carry the Self slot and tforin9's IMyIterator is exactly that shape.
    Erring toward accepting is the right direction here, because the failure
    being closed is ACCEPTING a malformed enumerator; a missed interface case
    leaves that case exactly where it already was rather than refusing a loop
    that works today. }
  if (EnumeratorMoveNextMeth >= 0) and
     (Procs[UMthProc_[EnumeratorMoveNextMeth]].ParamCount > 1) then
    EnumeratorMoveNextMeth := -1;
end;

function EnumeratorCurrentProp(enumIdx: Integer): Integer;
begin
  if enumIdx < 0 then begin EnumeratorCurrentProp := -1; Exit; end;
  EnumeratorCurrentProp := UClsEnumCurrentP[enumIdx];
  if EnumeratorCurrentProp < 0 then
    EnumeratorCurrentProp := FindUProp(enumIdx, 'Current');
end;


{ The call builder GenMakeMethodCall0 delegates to, split out so a caller that
  has already RESOLVED the member (the enumerator's MoveNext, which may not be
  called MoveNext) does not have to round-trip through a name it does not have. }
function GenMakeMethodCallM(instNode, classIdx, mmi: Integer): Integer;
begin
  GenMakeMethodCallM := MakeAccessorCall(classIdx, mmi, UMthProc_[mmi], instNode, -1);
end;

function GenMakeMethodCall0(instNode, classIdx: Integer; const methName: AnsiString): Integer;
var mmi: Integer;
begin
  mmi := FindUMeth(classIdx, methName);
  if mmi < 0 then Error('for-in: enumerator missing method ' + methName);
  { ONE DISPATCHER FOR "CALL A ZERO-ARG METHOD ON A RECEIVER", NOT TWO. This
    built the AN_CALL / AN_VIRTUAL_CALL pair itself, which is exactly
    MakeAccessorCall's body minus one case -- THE INTERFACE CASE. An interface
    receiver needs AN_INTF_CALL, with the interface value in ASTRight and NO
    Self at the head of the args.
    WHY THE COPY CRASHED, AND IT IS NOT A SIZE PROBLEM: UMthVirSlot means TWO
    DIFFERENT THINGS. For a class method it is a vtable index; for an interface
    method it is an IMT slot, which MakeAccessorCall parks in ASTSOffset and
    AN_INTF_CALL resolves against the IMT recovered from the instance. Emitting
    an AN_VIRTUAL_CALL for an interface method therefore indexed the INSTANCE'S
    VTABLE with an IMT slot number and called whatever was there. Measured
    2026-09-07: a for-in whose GetEnumerator returns an interface compiled clean
    and SEGFAULTED, while the same loop written out by hand ran correctly --
    which is what localised it to the lowering rather than to interface
    dispatch. Delegating instead of growing a third arm here is the point: the
    second path is the one that stays broken. }
  Result := GenMakeMethodCallM(instNode, classIdx, mmi);
end;

{ What KIND the `__e` temp must have for an enumerator of this UCls entry.
  Three shapes and they are not interchangeable:
    class      -> tyClass,  a bare pointer;
    record     -> tyRecord, an embedded VALUE (advancedrecords, tforin25 -- a
                  stale temp pointer made the loop run zero times);
    interface  -> tyRecord over the interface's own UCls entry, which is
                  precisely what ParseTypeKind hands a plain `var e: IMyIter`.
                  MEASURED, because the comments in this compiler disagree with
                  each other about it: an interface VALUE is ONE POINTER, the
                  instance. `SizeOf` of an interface variable is 8 on x86-64
                  under both pxx and fpc 3.2.2, UClsSize_ is set to
                  TARGET_PTR_SIZE at the interface's own parse site, and
                  AN_INTF_CALL recovers the IMT per call via PXXIntfIMTOf. The
                  "16-byte fat pointer {IMT, instance}" wording described a
                  representation the code does not have. It was in roughly two
                  dozen comments across compiler/** when this note was written --
                  including one line above the AN_INTF_CALL lowering that
                  immediately contradicted it -- and those were swept on
                  2026-09-09, each against the path it described. Do not
                  reintroduce it; this comment carried it too, before the
                  measurement.
  ONE ANSWER FOR EVERY CALLER. The GetEnumerator builder knew two of the three
  and the `operator enumerator` builder knew none -- it hardcoded tyClass at
  five sites -- so the record shape was fixed in one path and still broken in
  its twin, which is the exact failure normalise-dont-special-case.md names.

  BOTH THIS AND THE DISPATCHER FIX ARE LOAD-BEARING, established by A/B and not
  by reading: with the dispatcher corrected but the interface arm removed from
  here, the six-shape fixture still SEGFAULTS at its first interface row;
  restoring this arm returns all twelve rows. Neither change alone is the fix,
  which is worth knowing before anyone simplifies one of them away. }
function EnumeratorTempKind(enumIdx: Integer): TTypeKind;
begin
  if UClsIsRecord[enumIdx] or UClsIsInterface[enumIdx] then
    EnumeratorTempKind := tyRecord
  else
    EnumeratorTempKind := tyClass;
end;

{ Read `__e.Current`: a property (getter method OR backing field) or a plain
  public field. Returns the value node. }
{ The TTypeKind an enumerator class's `Current` yields, or tyUnknown when it
  cannot be determined.

  MIRRORS GenMakeCurrentRead's THREE ARMS IN THE SAME ORDER, deliberately: that
  routine decides what Current READS, this one decides what it IS, and a
  disagreement between them would pick an enumerator on one rule and lower it on
  another. If a fourth arm is ever added there, it belongs here too -- which is
  the whole reason this says so rather than reimplementing the lookup its own
  way.

  tyUnknown is "do not know", and every caller must treat it as "no opinion"
  rather than as a mismatch. An enumerator whose Current this cannot read is
  exactly the case where the old unconditional behaviour is still the best
  available answer. }
function EnumeratorCurrentTk(enumIdx, enumRec: Integer): TTypeKind;
var pri, mi, i: Integer; mname: AnsiString;
begin
  EnumeratorCurrentTk := tyUnknown;
  if enumIdx < 0 then Exit;
  pri := EnumeratorCurrentProp(enumIdx);
  if pri >= 0 then
  begin
    if UPropReadMLen[pri] > 0 then
    begin
      mname := '';
      for i := 0 to UPropReadMLen[pri] - 1 do AppendChar(mname, TokChars[UPropReadMOff[pri] + i]);
      mi := FindPropMeth(enumIdx, pri, mname, False);
      if mi >= 0 then EnumeratorCurrentTk := Procs[UMthProc_[mi]].RetType;
      Exit;
    end
    else if UPropReadFLen[pri] > 0 then
    begin
      { IntToTypeKind, NOT a bare assignment: UPropTk is declared `Integer`
        (defs.inc) while this returns a TTypeKind. PXX accepts the narrowing
        silently and FPC does not -- the seed canary caught exactly this line,
        `Incompatible types: got "LongInt" expected "TTypeKind"`. }
      EnumeratorCurrentTk := IntToTypeKind(UPropTk[pri]);
      Exit;
    end;
  end;
  if FindUField(enumIdx, 'Current') >= 0 then
    EnumeratorCurrentTk := RecFieldType(enumRec, 'Current');
end;

function EnumeratorCurrentSem(enumIdx: Integer): Integer;
{ The identity (an enum's index) of an enumerator's Current; SEM_NONE: none. }
var pri, mi, i: Integer; mname: AnsiString;
begin
  EnumeratorCurrentSem := SEM_NONE;
  if enumIdx < 0 then Exit;
  mname := 'Current';
  pri := EnumeratorCurrentProp(enumIdx);
  if pri >= 0 then
  begin
    mname := '';
    if UPropReadMLen[pri] > 0 then
    begin
      for i := 0 to UPropReadMLen[pri] - 1 do AppendChar(mname, TokChars[UPropReadMOff[pri] + i]);
      mi := FindPropMeth(enumIdx, pri, mname, False);
      if mi >= 0 then EnumeratorCurrentSem := ProcRetSemId[UMthProc_[mi]];
      Exit;
    end;
    for i := 0 to UPropReadFLen[pri] - 1 do AppendChar(mname, TokChars[UPropReadFOff[pri] + i]);
  end;
  i := FindUField(enumIdx, mname);
  if i >= 0 then EnumeratorCurrentSem := UFldSemId[i];
end;

function EnumeratorOpBeatsBuiltin(varIdx, opPi, builtinTk: Integer): Boolean;
{ THE for-in PRECEDENCE RULE, STATED ONCE. Does the user `operator enumerator`
  win over the built-in iteration meaning this container also has?

  Measured 2026-09-08 over five container families against fpc 3.2.2, because
  the obvious rule -- "a built-in meaning beats a user operator on the same
  type" -- is FALSE and was drawn from the one family where it cannot be told
  apart from the real one. fpc runs the OPERATOR for sets, for static and
  dynamic arrays, and even over a class's own GetEnumerator. What decides is not
  the container at all:

    for ch in s   (s: AnsiString, ch: Char)     -> builtin, `a b`
    for i  in s   (the SAME s, i: Integer)      -> OPERATOR, 99
    for e  in st  (st: set of 0..7, e: 0..7)    -> builtin, `1 2`
    for i  in st  (the SAME st, i: Integer)     -> OPERATOR, 88

  Two containers, four answers, and the container is constant down each column.
  So: THE OPERATOR WINS ONLY WHEN ITS Current TYPE IS EXACTLY THE LOOP
  VARIABLE'S; a container that HAS a built-in meaning otherwise keeps it.

  That is stronger than "rank both and give the tie to the operator", which is
  what this said until it was measured against a set whose loop variable is the
  element type itself. Widening the loop variable over one `set of 0..7`, all
  against the same `operator enumerator` returning `Current: Integer`:

    0..7  1 2 | 0..15 1 2 | 1..3     1 2 | Byte    1 2 | ShortInt 1 2
    Word  1 2 | Int64 1 2 | Cardinal 1 2 | LongInt 88

  EIGHT builtins and one operator, and the one is LongInt -- which is Integer,
  which is exactly what this operator's Current is. Nothing about bounds,
  nothing about width, nothing about signedness: an EXACT kind match or the
  operator does not run. `Int64` losing is the row that rules out a ladder --
  it is wider than the element and still keeps the builtin.

  The GetEnumerator row is NOT a counterexample and was misread as the tie that
  named this rule: there BOTH candidates yield Integer and the loop variable IS
  Integer, so the operator wins by matching exactly, not by winning a tie. A
  genuine tie -- neither candidate matching -- now goes to the BUILTIN.

  `builtinTk` is the element type the built-in meaning would yield -- tyChar for
  a string, the element kind for a set, GetEnumerator's Current for a class.
  Ord(tyUnknown) means the caller has no built-in candidate to weigh, and then
  the operator wins by default, which is the answer those callers already gave.

  tyAuto is left alone deliberately: `for var x in` has no type to rank against,
  and inferring one from the loop variable is what tyAuto asks the ENUMERATOR
  for, so preferring on it would be circular. That exception is not new -- it
  is lifted verbatim out of the GetEnumerator arm below, which already carried
  one direction of this rule with its own copy of the reasoning.
  bug-p-for-in-over-a-string-prefers-a-user-operator-enumerator-and-fpc-prefers-the-builtin }
var eobVarTk, eobOpTk: Integer;
    eobOpMatch: Boolean;
begin
  EnumeratorOpBeatsBuiltin := True;          { the TIE goes to the operator }
  if (varIdx < 0) or (varIdx >= SymCount) or (opPi < 0) then Exit;
  eobVarTk := Ord(Syms[varIdx].TypeKind);
  if eobVarTk = Ord(tyAuto) then Exit;
  eobOpTk := Ord(EnumeratorCurrentTk(ProcRetRecId[opPi] - REC_UCLASS_BASE,
                                     ProcRetRecId[opPi]));
  { tyUnknown is "cannot read it", never "mismatch" -- an enumerator this cannot
    inspect must keep the unconditional answer rather than lose a comparison it
    never entered. }
  if eobOpTk = Ord(tyUnknown) then Exit;   { cannot read it -> keep the operator }
  if builtinTk = Ord(tyUnknown) then Exit;  { no built-in candidate to lose to }
  eobOpMatch := SameExactTypeKind(IntToTypeKind(eobOpTk), IntToTypeKind(eobVarTk));
  { an enum or a subrange is a type of its own, though its kind is an integer's }
  if SymIsSub[varIdx] then eobOpMatch := False
  else if SymSemId[varIdx] <> EnumeratorCurrentSem(ProcRetRecId[opPi] - REC_UCLASS_BASE) then
    eobOpMatch := False;
  if not eobOpMatch then EnumeratorOpBeatsBuiltin := False;
end;

function GenMakeCurrentRead(eSym, enumIdx, enumRec: Integer): Integer;
var pri, fIdx, i, fnode: Integer; mname: AnsiString; eTk: TTypeKind;
begin
  { The enumerator var is a record VALUE (advancedrecords enumerator) or a class
    pointer — read its Current field/getter through the matching receiver kind so
    an AN_FIELD over a record takes @eSym+off rather than dereferencing a pointer. }
  eTk := Syms[eSym].TypeKind;
  pri := EnumeratorCurrentProp(enumIdx);
  if pri >= 0 then
  begin
    if UPropReadMLen[pri] > 0 then
    begin
      mname := '';
      for i := 0 to UPropReadMLen[pri] - 1 do AppendChar(mname, TokChars[UPropReadMOff[pri] + i]);
      Result := GenMakeMethodCall0(GenMakeIdent(eSym, eTk), enumIdx, mname);
      Exit;
    end
    else if UPropReadFLen[pri] > 0 then
    begin
      fnode := AllocNode(AN_FIELD);
      ASTLeft[fnode] := GenMakeIdent(eSym, eTk);
      ASTSOffset[fnode] := UPropReadFOff[pri];
      ASTSLen[fnode] := UPropReadFLen[pri];
      ASTTk[fnode] := Ord(UPropTk[pri]);
      Result := fnode;
      Exit;
    end;
  end;
  fIdx := FindUField(enumIdx, 'Current');
  if fIdx < 0 then Error('for-in: enumerator has no readable Current');
  fnode := AllocNode(AN_FIELD);
  ASTLeft[fnode] := GenMakeIdent(eSym, eTk);
  ASTSOffset[fnode] := UFldNOff[fIdx];
  ASTSLen[fnode] := UFldNLen[fIdx];
  ASTTk[fnode] := Ord(RecFieldType(enumRec, 'Current'));
  Result := fnode;
end;

{ for X in C do BODY where C has GetEnumerator (FPC structural enumerator):
    __e := C.GetEnumerator;
    try while __e.MoveNext do begin X := __e.Current; BODY end;
    finally __e.Free end;       { __e.Free only when the enumerator has one }
  Duck-typed on the three names; no base class required. }
function ForInRecTypeAhead: Boolean;
{ `for i in TRange.Create(3, 6)`: the record is a temporary of the call, so the
  source is an expression, not a place }
var ci: Integer;
begin
  Result := False;
  if (Tokens[TokPos].Kind <> tkDot) or (NamedSym(CurTok.SVal) >= 0) then Exit;
  ci := FindUClass(CurTok.SVal);
  Result := (ci >= 0) and UClsIsRecord[ci];
end;

function ForInHolder(rec: Integer): Integer;
{ a hidden variable for a container that is no variable: an object, a record or
  an interface
  bug-p-for-in-over-a-record-value-is-refused }
begin
  if UClsIsRecord[rec - REC_UCLASS_BASE] or UClsIsInterface[rec - REC_UCLASS_BASE] then
  begin
    ForInHolder := AllocRecVar('', rec);
    Exit;
  end;
  Result := AllocVar('', tyClass);
  Syms[Result].RecName := rec;
  SymSyncTypeRef(Result);
end;

function ParseForInEnumeratorAST(varIdx, contSym, contClassIdx: Integer): Integer;
var
  bodyNode, gepi, enumRec, enumIdx, eSym, mnMi: Integer;
  geCall, assignE, mnCall, curNode, assignX, innerSeq, whileNode: Integer;
  freeCall, tryNode: Integer;
  contTk, eTk: TTypeKind;
begin
  if Syms[varIdx].TypeKind = tyAuto then
    Error('for var .. in <GetEnumerator>: inline loop variable not yet supported here — declare the variable explicitly (feature-inline-loop-var-rio)');
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  contTk := Syms[contSym].TypeKind;
  gepi := UMthProc_[FindUMeth(contClassIdx, 'GetEnumerator')];
  enumRec := ProcRetRecId[gepi];
  if enumRec < REC_UCLASS_BASE then Error('for-in: GetEnumerator must return a class, record or interface');
  enumIdx := enumRec - REC_UCLASS_BASE;

  { A record enumerator (FPC advancedrecords: GetEnumerator returns a record by
    value) is held as an embedded record VALUE — `__e := C.GetEnumerator` is a
    record-copy and `__e.MoveNext` / `__e.Current` take @__e as Self. Modelling it
    as tyClass (a pointer) made MoveNext mutate/read through a stale temp pointer,
    so the loop ran zero times (tforin25). A real class enumerator stays tyClass. }
  eTk := EnumeratorTempKind(enumIdx);

  if eTk = tyRecord then LastTypeRecId := enumRec;   { AllocVar sizes tyRecord by RecSize(LastTypeRecId) }
  eSym := AllocVar('', eTk);
  Syms[eSym].RecName := enumRec;
  SymSyncTypeRef(eSym);

  geCall := GenMakeMethodCall0(GenMakeIdent(contSym, contTk), contClassIdx, 'GetEnumerator');
  assignE := GenMakeAssign(GenMakeIdent(eSym, eTk), geCall);

  mnMi := EnumeratorMoveNextMeth(enumIdx);
  if mnMi < 0 then Error('for-in: enumerator has no parameterless MoveNext (nor an `enumerator MoveNext` directive naming one)');
  mnCall := GenMakeMethodCallM(GenMakeIdent(eSym, eTk), enumIdx, mnMi);

  curNode := GenMakeCurrentRead(eSym, enumIdx, enumRec);
  assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), curNode);

  innerSeq := GenMakeSeq(assignX, GenMakeSeq(bodyNode, -1));
  whileNode := AllocNode(AN_WHILE);
  ASTLeft[whileNode] := mnCall;
  ASTRight[whileNode] := innerSeq;

  if FindUMeth(enumIdx, 'Free') >= 0 then
  begin
    { eTk, not a hardcoded tyClass: identical on the only shape that reaches
      here today (a class enumerator declaring Free), and correct if a record or
      interface enumerator ever declares one. A receiver kind disagreeing with
      its symbol's kind is the bug this file just fixed twice. }
    freeCall := GenMakeMethodCall0(GenMakeIdent(eSym, eTk), enumIdx, 'Free');
    tryNode := AllocNode(AN_TRY_FINALLY);
    ASTLeft[tryNode] := whileNode;
    ASTRight[tryNode] := freeCall;
    Result := GenMakeSeq(assignE, GenMakeSeq(tryNode, -1));
  end
  else
    Result := GenMakeSeq(assignE, GenMakeSeq(whileNode, -1));
end;

{ for X in C do BODY where the container's TYPE has an `operator enumerator`
  overload (tforin5): same protocol as GetEnumerator, but the enumerator
  comes from the operator call:
    __e := EnumOp(C);
    while __e.MoveNext do begin X := __e.Current; BODY end;  [finally Free] }
{ Shared builder for `for X in C` where C's type has an `operator enumerator`.
  The container arrives as an abstract value NODE, exactly as BuildForInSetLoop
  takes its setOperand -- so the bare-variable spelling (ParseForInOpEnumeratorAST,
  which passes an ident) and the expression spelling (the general container
  dispatch, which passes whatever it parsed) share ONE lowering. That is the
  "test HERE, handle THERE" rule the dyn-array and set-call arms of that dispatch
  both state, and the reason it is stated: two arms deciding independently what
  an enumerable container means is how one spelling of a construct stays broken
  while its twin works.

  Consumes the `do` and the body, because every sibling builder here does.
  Fixture: test/test_for_in_operator_enumerator_on_an_alias_and_an_expression.pas }
function BuildForInOpEnumeratorLoop(varIdx, opPi, contNode: Integer): Integer;
var
  bodyNode, enumRec, enumIdx, eSym, mnMi: Integer;
  argSeq, geCall, assignE, mnCall, curNode, assignX, innerSeq, whileNode: Integer;
  freeCall, tryNode: Integer;
  eTk: TTypeKind;
begin
  if Syms[varIdx].TypeKind = tyAuto then
    Error('for var .. in <operator enumerator>: declare the loop variable explicitly');
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  enumRec := ProcRetRecId[opPi];
  if enumRec < REC_UCLASS_BASE then Error('for-in: operator enumerator must return a class, record or interface');
  enumIdx := enumRec - REC_UCLASS_BASE;

  { THE SAME THREE ENUMERATOR SHAPES AS THE GetEnumerator BUILDER. This path
    hardcoded tyClass, so an `operator enumerator` returning a record hit
    tforin25's stale-pointer bug (fixed in the twin, never here) and one
    returning an interface read the IMT word as an instance. }
  eTk := EnumeratorTempKind(enumIdx);
  if eTk = tyRecord then LastTypeRecId := enumRec;   { AllocVar sizes tyRecord by RecSize }
  eSym := AllocVar('', eTk);
  Syms[eSym].RecName := enumRec;
  SymSyncTypeRef(eSym);

  argSeq := AllocNode(AN_ARG);
  ASTLeft[argSeq] := contNode;
  geCall := AllocNode(AN_CALL);
  ASTIVal[geCall] := opPi;
  ASTTk[geCall] := Ord(Procs[opPi].RetType);
  ASTLeft[geCall] := argSeq;
  assignE := GenMakeAssign(GenMakeIdent(eSym, eTk), geCall);

  mnMi := EnumeratorMoveNextMeth(enumIdx);
  if mnMi < 0 then Error('for-in: enumerator has no parameterless MoveNext (nor an `enumerator MoveNext` directive naming one)');
  mnCall := GenMakeMethodCallM(GenMakeIdent(eSym, eTk), enumIdx, mnMi);
  curNode := GenMakeCurrentRead(eSym, enumIdx, enumRec);
  assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), curNode);

  innerSeq := GenMakeSeq(assignX, GenMakeSeq(bodyNode, -1));
  whileNode := AllocNode(AN_WHILE);
  ASTLeft[whileNode] := mnCall;
  ASTRight[whileNode] := innerSeq;

  if FindUMeth(enumIdx, 'Free') >= 0 then
  begin
    { eTk, not a hardcoded tyClass: identical on the only shape that reaches
      here today (a class enumerator declaring Free), and correct if a record or
      interface enumerator ever declares one. A receiver kind disagreeing with
      its symbol's kind is the bug this file just fixed twice. }
    freeCall := GenMakeMethodCall0(GenMakeIdent(eSym, eTk), enumIdx, 'Free');
    tryNode := AllocNode(AN_TRY_FINALLY);
    ASTLeft[tryNode] := whileNode;
    ASTRight[tryNode] := freeCall;
    Result := GenMakeSeq(assignE, GenMakeSeq(tryNode, -1));
  end
  else
    Result := GenMakeSeq(assignE, GenMakeSeq(whileNode, -1));
end;

{ The bare-variable spelling: wrap the container symbol as an ident node and
  hand it to the shared builder above. }
function ParseForInOpEnumeratorAST(varIdx, contSym, opPi: Integer): Integer;
begin
  Result := BuildForInOpEnumeratorLoop(varIdx, opPi,
                                       GenMakeIdent(contSym, Syms[contSym].TypeKind));
end;

{ for X in <set var> do BODY iterates present members in ordinal order. Reuses
  the `in` membership operator over the element base-type range, so no knowledge
  of the 32-byte bitset layout is needed:
    X := lo;
    X := lo - 1;
    while X < hi do begin X := X + 1; if X in S then BODY; end;
  X (the loop var) doubles as the scan ordinal. Range from the set element type:
  `set of <enum>` → the enum's ordinal range; `set of Char` → 0..255. }
{ Shared membership-scan builder for `for x in <set>`. The set source is an
  abstract value node (setOperand) — a plain `set var` ident (ParseForInSetAST)
  or a qualified member-access lvalue (ParseForInNodeAST). The element range is
  given by setEnumId (`set of <enum>` → its ordinal range) or setElemTk = tyChar
  (`set of Char` → 0..255). bodyNode is the already-parsed loop body. }
function ForInBodyMayChange(body, sym, depth: Integer): Boolean;
{ Can the body of a for-in loop change the container it runs over? sym: its
  variable, -1 for a field and the like. A call, or the container named. Too
  deep to see answers True: the loop then runs over a copy. }
begin
  Result := False;
  if body < 0 then Exit;
  Result := True;
  if (depth > 60) or ASTNodeIsCall(body) then Exit;
  if sym < 0 then
  begin
    if ASTKind[body] in [AN_ASSIGN, AN_INCDEC, AN_COMPOUND_ASSIGN] then Exit;
  end
  else if (ASTKind[body] = AN_IDENT) and (ASTIVal[body] = sym) then Exit;
  Result := ForInBodyMayChange(ASTChildLeft(body), sym, depth + 1) or
            ForInBodyMayChange(ASTChildRight(body), sym, depth + 1);
end;

function BuildForInSetLoop(varIdx, setEnumId, setElemTk, setOperand, bodyNode: Integer): Integer;
var
  heldSym, heldAsg: Integer;
  loV, hiV, vtk, oSym, isChar: Integer;
  initN, scanCond, condIn, pairN, ifN, incN, innerSeq, whileN: Integer;
  valNode, assignE, chrArg: Integer;
begin
  { the elements are those at the start of the loop
    bug-p-for-in-sees-what-the-loop-does-to-its-string-or-set }
  heldAsg := -1;
  if PasSourceNow and (ASTKind[setOperand] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then
  begin
    heldSym := -1;
    if ASTKind[setOperand] = AN_IDENT then heldSym := ASTIVal[setOperand];
    if ForInBodyMayChange(bodyNode, heldSym, 0) then
    begin
      heldSym := AllocVar('', tySet);
      SymSetEnumId[heldSym] := setEnumId;
      SymSetElemTk[heldSym] := setElemTk;
      SymSyncTypeRef(heldSym);
      heldAsg := GenMakeAssign(GenMakeIdent(heldSym, tySet), setOperand);
      setOperand := GenMakeIdent(heldSym, tySet);
    end;
  end;
  isChar := 0;
  if setEnumId >= 0 then
    EnumTypeOrdRange(setEnumId, loV, hiV)
  else if setElemTk = Ord(tyChar) then
  begin loV := 0; hiV := 255; isChar := 1; end
  else if TypeIsOrdinal(IntToTypeKind(setElemTk)) then
    { An ORDINAL-element set — what a bare `[5, 1, 3, 2]` constructor is. The
      set domain here is 0..255 (the `in` codegen refuses anything above), so
      that is the scan range, and iteration comes out in ORDINAL order, which is
      what FPC does with the same construct: `for i in [5,1,3,2]` prints 1 2 3 5,
      not 5 1 3 2.
      bug-a-for-in-refuses-a-set-constructor-and-a-string-literal }
  begin loV := 0; hiV := 255; end
  else
    Error('for-in: set iteration supports `set of <enum>`, `set of Char` or an '
          + 'ordinal set constructor');

  { Scan with a separate Integer ordinal so the `<= hi` test cannot wrap on a
    narrow loop var (a Char counter overflows 255 -> 0 and loops forever). }
  oSym := AllocVar('', tyInteger);
  vtk := Ord(Syms[varIdx].TypeKind);
  { …and it starts ONE BELOW the range, advancing at the TOP of the body, for
    the same reason BuildForInArrayLoop does: AN_WHILE's continue target is the
    condition test, so an increment at the bottom is unreachable from a
    `Continue` and the loop spins forever. `for e in st do if e = gn then
    Continue` HUNG, as did the set-constructor form.
    bug-a-continue-in-a-for-in-loop-never-advances }
  initN := GenMakeAssign(GenMakeIdent(oSym, tyInteger), GenMakeIntLit(loV - 1));
  scanCond := GenMakeBinop(tkLt, GenMakeIdent(oSym, tyInteger), GenMakeIntLit(hiV), tyBoolean);

  { loop var := ordinal (Chr() for char elements, plain ordinal for enums) }
  if isChar = 1 then
  begin
    valNode := AllocNode(AN_CALL);
    ASTIVal[valNode] := -Ord(tkChr);
    ASTTk[valNode] := Ord(tyChar);
    chrArg := AllocNode(AN_ARG);
    ASTLeft[chrArg] := GenMakeIdent(oSym, tyInteger);
    ASTLeft[valNode] := chrArg;
  end
  else
    valNode := GenMakeIdent(oSym, tyInteger);
  assignE := GenMakeAssign(GenMakeIdent(varIdx, IntToTypeKind(vtk)), valNode);

  condIn := GenMakeBinop(tkIn, GenMakeIdent(oSym, tyInteger), setOperand, tyBoolean);
  ifN := AllocNode(AN_IF);
  ASTLeft[ifN] := condIn;
  pairN := AllocNode(AN_PAIR);
  { the variable gets members only: a subrange one refuses the rest under R+ }
  if bodyNode >= 0 then
    ASTLeft[pairN] := GenMakeSeq(assignE, GenMakeSeq(bodyNode, -1))
  else
    ASTLeft[pairN] := assignE;
  ASTRight[pairN] := -1;
  ASTRight[ifN] := pairN;

  incN := GenMakeAssign(GenMakeIdent(oSym, tyInteger),
    GenMakeBinop(tkPlus, GenMakeIdent(oSym, tyInteger), GenMakeIntLit(1), tyInteger));
  { advance FIRST — see initN above }
  innerSeq := GenMakeSeq(incN, GenMakeSeq(ifN, -1));
  whileN := AllocNode(AN_WHILE);
  ASTLeft[whileN] := scanCond;
  ASTRight[whileN] := innerSeq;
  Result := GenMakeSeq(initN, GenMakeSeq(whileN, -1));
  if heldAsg >= 0 then Result := GenMakeSeq(heldAsg, GenMakeSeq(Result, -1));
end;

function ParseForInSetAST(varIdx, setSym: Integer): Integer;
var bodyNode: Integer;
begin
  { Inline `for var x in setVar`: backfill x's type from the set's element
    base type before the body is parsed (feature-inline-loop-var-rio). }
  if Syms[varIdx].TypeKind = tyAuto then
  begin
    if SymSetElemTk[setSym] = Ord(tyChar) then Syms[varIdx].TypeKind := tyChar
    else Syms[varIdx].TypeKind := tyInteger;
    SymSyncTypeRef(varIdx);
  end;
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;
  Result := BuildForInSetLoop(varIdx, SymSetEnumId[setSym], SymSetElemTk[setSym],
                              GenMakeIdent(setSym, tySet), bodyNode);
end;

function BuildForInStringValueLoop(varIdx, srcNode: Integer): Integer; forward;
function ParseForInSetCallAST(varIdx, contNode: Integer): Integer;
{ `for x in F` where F is a CALL returning a set -- a plain function, a method,
  an interface method or a procedural variable. -1 when `contNode` is not one,
  so both callers can use it as the test as well as the handler.

  A set reached through a SYMBOL had ParseForInSetAST and one reached through a
  FIELD had ParseForInNodeAST's tySet arm. A call RESULT is the third source of
  a set and had an arm in neither, so the two spellings failed with two
  different messages: the bare `for m in F` fell off the end of the container
  dispatch as "not a generator, enum type, or iterable variable", and the
  qualified `for m in obj.Members` got as far as ParseForInNodeAST and said
  "unsupported iterable expression". One gap, two messages, which is exactly
  the shape the fixed-array arm above documents.

  MATERIALISED INTO A HIDDEN LOCAL, AND THAT IS THE LOAD-BEARING HALF rather
  than a tidiness choice. BuildForInSetLoop lowers to a membership SCAN and
  reads the container once per candidate ordinal -- up to 256 times for a
  `set of Char`. Cloning the call node into it, which is what routing this
  through ParseForInNodeAST's existing tySet arm would have done, emits the
  CALL inside the loop and fires every side effect 256 times. fpc evaluates the
  container exactly once; so does this. test_for_in_over_a_set_valued_call's
  row E counts the calls and is the row a fix that merely stops the refusal
  still fails.

  The element identity comes from ProcRetSetEnumId / ProcRetSetElemTk -- the
  RETURN carrier, which did not exist before this fix. See defs.inc.
  bug-p-for-in-over-a-set-returning-function-call-is-refused }
var scSym, scProc, scAssign, scLoop, scSeq: Integer;
begin
  Result := -1;
  if contNode < 0 then Exit;
  if IntToTypeKind(ASTTk[contNode]) <> tySet then Exit;
  scProc := NodeCallProcIdx(contNode);
  if (scProc < 0) and (Syms[varIdx].TypeKind = tyAuto) then Exit;
  if Syms[varIdx].TypeKind <> tyAuto then
  begin
    { an `operator enumerator` that yields exactly the loop variable's type
      goes first, as in ParseForInVarAST }
    scLoop := FindOpOverload(OPK_ENUMERATOR, Ord(tySet), REC_NONE);
    if (scLoop >= 0) and EnumeratorOpBeatsBuiltin(varIdx, scLoop, Ord(tyUInt8)) then
    begin
      Result := BuildForInOpEnumeratorLoop(varIdx, scLoop, contNode);
      Exit;
    end;
  end;
  scSym := AllocVar('', tySet);
  if scProc >= 0 then
  begin
    SymSetEnumId[scSym] := ProcRetSetEnumId[scProc];
    SymSetElemTk[scSym] := ProcRetSetElemTk[scProc];
  end
  else
  begin
    { any other set value -- `for c in s1 + s2`, `for c in TColors([red])`:
      the loop variable says what the elements are
      bug-p-for-in-over-a-set-expression-is-refused }
    SymSetElemTk[scSym] := Ord(Syms[varIdx].TypeKind);
  end;
  SymSyncTypeRef(scSym);
  scAssign := GenMakeAssign(GenMakeIdent(scSym, tySet), contNode);
  scLoop := ParseForInSetAST(varIdx, scSym);

  Result := AllocNode(AN_SEQ);
  ASTLeft[Result] := scAssign;
  scSeq := AllocNode(AN_SEQ);
  ASTLeft[scSeq] := scLoop;
  ASTRight[scSeq] := -1;
  ASTRight[Result] := scSeq;
end;

{ for x in <string|static array|dynarray|open-array var> do BODY:
    __i := lo;
    while __i <= hi do begin x := C[__i]; BODY; __i := __i + 1; end;
  lo/hi pick the right base: strings 1..Length, arrays 0..count-1.
  A class/record container with GetEnumerator routes to the enumerator desugar;
  a set var routes to the membership-scan desugar. }

{ Build a fresh container value-node for the for-in array/string loop.
  ckind=0 → a plain symbol (GenMakeIdent); ckind=1 → an implicit-Self field
  (AN_FIELD over Self). A fresh node is built per call so the container is not
  aliased between the Length() bound and the element access (codegen walks the
  AST as a tree, not a DAG). }
function GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate: Integer; ctk: TTypeKind): Integer;
var fn: Integer;
begin
  if ckind = 0 then
    Result := GenMakeIdent(csym, ctk)
  else if ckind = 2 then
    { arbitrary lvalue expression (e.g. obj.field, Self.field) — a fresh deep
      copy per use so the Length bound and element access don't alias. }
    Result := CloneAST(ctemplate)
  else
  begin
    fn := AllocNode(AN_FIELD);
    ASTLeft[fn] := GenMakeIdent(cselfSym, tyClass);
    ASTSOffset[fn] := cfOff;
    ASTSLen[fn] := cfLen;
    ASTTk[fn] := Ord(ctk);
    Result := fn;
  end;
end;

{ Shared while-loop desugar for `for x in <array|string>`. The container is
  described abstractly (see GenMakeContainerNode) so the source can be either a
  plain variable (ParseForInVarAST) or an implicit-Self field
  (ParseForInFieldAST). Flags + elemTk are computed by the caller from whichever
  metadata table applies (Syms[...] vs UFld...). }
{ True when `node` is a CALL whose result is a FIXED array — the one question
  the for-in container dispatch and ParseForInNodeAST's arm both have to ask,
  asked in one place so they cannot drift into disagreeing about which
  containers are iterable (that disagreement is exactly what produced two
  different error messages for one gap).
  bug-p-for-in-over-a-static-array-returning-call-is-refused }
function NodeIsFixedArrayCallResult(node: Integer): Boolean;
var ai: Integer;
begin
  Result := False;
  if node < 0 then Exit;
  if not ((ASTKind[node] = AN_CALL) or (ASTKind[node] = AN_VIRTUAL_CALL) or
          (ASTKind[node] = AN_CLASS_VIRTUAL_CALL) or (ASTKind[node] = AN_INTF_CALL)) then Exit;
  if (Integer(ASTIVal[node]) < 0) or (Integer(ASTIVal[node]) >= ProcCount) then Exit;
  ai := ProcRetArrAi[Integer(ASTIVal[node])];
  Result := (ai >= 0) and (not ArrTypeIsDyn[ai]);
end;

function BuildForInArrayLoop(varIdx, ckind, csym, cselfSym, cfOff, cfLen, ctemplate: Integer;
  contTk: TTypeKind; isString, isStaticArr, isArr: Boolean;
  staticLen, elemTk, bodyNode: Integer; idxScale, staticLo: Integer): Integer;
var
  idxSym, loNode, hiNode, condNode, elemAccess, idxNode: Integer;
  assignX, incNode, whileNode, innerSeq, initI, rowRec: Integer;
  rowTk: TTypeKind;
  heldSym, heldAsg: Integer;
begin
  { A string is read as it was at the start of the loop, as in fpc: the loop ran
    on over what its body appended. Of a dynamic array the number of elements is
    that of the start, or fewer when it has become shorter.
    bug-p-for-in-sees-what-the-loop-does-to-its-string-or-set }
  heldAsg := -1; heldSym := -1;
  if PasSourceNow and not isStaticArr then
  begin
    if ckind = 0 then heldSym := csym;
    if ForInBodyMayChange(bodyNode, heldSym, 0) then
      if isString and PasDefineExists('PXX_MANAGED_STRING') then
      begin
        heldSym := AllocVar('', tyAnsiString);
        heldAsg := GenMakeAssign(GenMakeIdent(heldSym, tyAnsiString),
          GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate, contTk));
        ckind := 0;
        csym := heldSym;
        contTk := tyAnsiString;
      end
      else if isArr then
      begin
        heldSym := AllocVar('', tyInteger);
        heldAsg := GenMakeAssign(GenMakeIdent(heldSym, tyInteger),
          GenMakeBinop(tkMinus,
            GenMakeLengthCallNode(GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate, contTk)),
            GenMakeIntLit(1), tyInteger));
      end;
  end;
  idxSym := AllocVar('', tyInteger);
  if isString then loNode := GenMakeIntLit(1)
  else if isStaticArr then
    { iterate the array's OWN index range: `for i in r` over array[1..3] /
      array[5..7] used a hardwired 0..count-1 and read SHIFTED garbage,
      silently (bug-pascal-forin-variants-wrong-output / tforin14). AN_INDEX
      subtracts the low bound itself, so __i in [lo..hi] is the correct
      domain. Dynamic/open arrays stay 0-based (staticLo = 0 there). }
    loNode := GenMakeIntLit(staticLo)
  else if isArr then loNode := GenMakeIntLit(0)
  else begin Error('for-in: variable is not a string or array'); loNode := GenMakeIntLit(0); end;
  { __i starts ONE BEFORE the low bound and is advanced at the TOP of the body,
    not the bottom. The bottom form is the obvious desugar and it makes
    `Continue` an infinite loop: AN_WHILE's continue target is the condition
    test, so a Continue jumps over the increment and re-runs the same element
    forever. `for n in dy do if Odd(n) then Continue` HUNG.
    The C frontend hit the identical problem with `for(init; cond; post)` and
    solved it with a first-iteration flag; this needs no flag, because the
    counter is ours and starting it one low costs nothing. The condition moves
    from `__i <= hi` to `__i < hi` to match.
    bug-a-continue-in-a-for-in-loop-never-advances }
  initI := GenMakeAssign(GenMakeIdent(idxSym, tyInteger),
             GenMakeBinop(tkMinus, loNode, GenMakeIntLit(1), tyInteger));

  if isStaticArr then
    hiNode := GenMakeIntLit(staticLo + staticLen - 1)
  else if isString then
    hiNode := GenMakeLengthCallNode(GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate, contTk))
  else
    hiNode := GenMakeBinop(tkMinus,
      GenMakeLengthCallNode(GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate, contTk)),
      GenMakeIntLit(1), tyInteger);

  condNode := GenMakeBinop(tkLt, GenMakeIdent(idxSym, tyInteger), hiNode, tyBoolean);
  if (heldAsg >= 0) and not isString then
    condNode := GenMakeBinop(tkAnd,
      GenMakeBinop(tkLt, GenMakeIdent(idxSym, tyInteger), GenMakeIdent(heldSym, tyInteger), tyBoolean),
      condNode, tyBoolean);

  elemAccess := AllocNode(AN_INDEX);
  ASTLeft[elemAccess] := GenMakeContainerNode(ckind, csym, cselfSym, cfOff, cfLen, ctemplate, contTk);
  { idxScale > 1: an N-D container iterated by ROW — the flat index of row
    __i's first element is __i * rowElemCount (the container stays flattened,
    the assign's dest size copies the whole row). }
  { …and a POINTER-DEREF container carries its own low bound in the SUBSCRIPT,
    because the low bound is answered by TWO mechanisms in this compiler and a
    deref uses the other one.

    Measured (`PXXDBG=a.ast`): `x := a1[1]` over `array[1..4]` builds
    AN_INDEX(AN_IDENT, 1) and IR lowering subtracts the bound from
    Syms[].ConstVal; `x := p1^[1]` builds AN_INDEX(AN_DEREF, 1 - 1) — the
    PARSER folded the bound into the subscript, and ir.inc's `lo` ladder has an
    AN_IDENT arm and an AN_FIELD arm and NO deref arm because it never needed
    one. This builder synthesises its AN_INDEX without the parser, so a deref
    container got neither subtraction: `p^` over array[1..4] holding
    11 22 33 44 iterated as `22 33 44 4310536`, and over array[5..7] as
    `0 0 4` — shifted garbage, silently.

    Emitting it here matches what the parser already does for this exact shape,
    so there is one answer per shape rather than a third. The real repair is to
    make the bound node-keyed the way FrozenStrElemCapOf (ir.inc, eight lines
    above that ladder) already made the frozen-string CAPACITY node-keyed
    across the identical three shapes — that is Track A ground and it is filed
    as bug-a-an-array-low-bound-is-answered-by-two-mechanisms-and-a-deref-uses-the-other.
    bug-p-for-in-over-a-deref-ignores-a-non-zero-low-bound }
  if idxScale > 1 then
    idxNode := GenMakeBinop(tkStar,
                 GenMakeBinop(tkMinus, GenMakeIdent(idxSym, tyInteger),
                              GenMakeIntLit(staticLo), tyInteger),
                 GenMakeIntLit(idxScale), tyInteger)
  { THE DEREF COMPENSATION IS GONE, and its absence is the positive control for
    bug-a-an-array-low-bound-is-answered-by-two-mechanisms-and-a-deref-uses-the-
    other. It used to read:

      else if (staticLo <> 0) and (ckind = 2) and (DerefPtrArraySym(ctemplate) >= 0)
        idxNode := __i - staticLo

    a THIRD site knowing the spelling-keyed convention, added because a deref
    container inherited neither mechanism. ArrayLoOf (ir.inc) now answers the
    low bound for every spelling, so an AN_INDEX subscript is RAW everywhere and
    this builder owes nothing. Leaving the subtraction in would double it.
    The lo1deref / lo5deref / negderef rows of test_forin_deref_ptr_array.pas
    are green BECAUSE this is deleted -- they compare a deref spelling against
    the DIRECT spelling of the same array, so a change shifting both cannot
    pass. }
  else
    idxNode := GenMakeIdent(idxSym, tyInteger);
  ASTRight[elemAccess] := idxNode;
  ASTTk[elemAccess] := elemTk;
  { STAMP THE ROW-NESS, because `idxScale > 1` says it and nothing downstream
    could read it. ASTNDRowSubs is the column that means "a single leading
    subscript on an N-D array names a ROW rather than an element", and
    BuildPartialNDIndex sets it beside the arithmetic in one routine precisely
    so the two cannot separate. This builder synthesises its own AN_INDEX and
    was therefore the one place where the arithmetic existed without the stamp.

    What that cost, and it is silent: a row of CHAR. `for s in c` over
    `array[1..3, 1..3] of Char` advanced correctly by 3 and then assigned ONE
    character, printing `a d g` where fpc prints `abc def ghi`. The stride was
    never wrong. The ASSIGNMENT was -- AN_ASSIGN's char-array arm sees a
    destination that is an `array of Char` and a right-hand side whose kind is
    tyChar (an array node carries its ELEMENT's kind), reads that as "a Char
    into a Char array", and takes the string desugar, which stores one
    character and zero-fills. An INT row was unaffected because there is no
    such arm for LongInt, which is why this looked like a Char-specific bug
    and is really a missing stamp.
    bug-p-for-in-over-an-array-of-char-rows-yields-one-character }
  if idxScale > 1 then ASTNDRowSubs[elemAccess] := 1;
  rowTk := tyUnknown; rowRec := REC_NONE;
  elemAccess := RowElemNode(elemAccess, rowTk, rowRec);
  assignX := GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), elemAccess);

  incNode := GenMakeAssign(GenMakeIdent(idxSym, tyInteger),
    GenMakeBinop(tkPlus, GenMakeIdent(idxSym, tyInteger), GenMakeIntLit(1), tyInteger));

  { advance FIRST, then read the element — see initI above }
  innerSeq := GenMakeSeq(incNode, GenMakeSeq(assignX, GenMakeSeq(bodyNode, -1)));
  whileNode := AllocNode(AN_WHILE);
  ASTLeft[whileNode] := condNode;
  ASTRight[whileNode] := innerSeq;

  Result := GenMakeSeq(initI, GenMakeSeq(whileNode, -1));
  if heldAsg >= 0 then Result := GenMakeSeq(heldAsg, GenMakeSeq(Result, -1));
end;

function ParseForInVarAST(varIdx, contSym: Integer): Integer;
var
  bodyNode, elemTk: Integer;
  isString, isStaticArr: Boolean;
  contTk: TTypeKind;
  recId: Integer;
  fiGeMi, fiGeRec, fiOpPi: Integer;   { the two enumerator candidates, when a container has both }
  fiGeTk: TTypeKind;                  { ...and what GetEnumerator's Current yields }
  opBuiltinTk: Integer;               { the BUILT-IN candidate's element kind, Ord(tyUnknown) = none here }
  fiDiv: Boolean;                     { divert from GetEnumerator to the operator? }
begin
  { set var → membership-scan over the element base-type range…

    …UNLESS AN `operator enumerator` FITS THE LOOP VARIABLE BETTER. This arm
    RETURNS, so it is the last point a set container can be ranked at all: the
    operator lookup further down is never reached for one, which is why
    `for i in st` answered the built-in scan while its expression twin
    `for i in st + [4]` -- keyed on ASTTk in the expression dispatch, which has
    no such early exit -- ran the operator. One program, two spellings, two
    answers, and this file warns twice that two arms deciding independently what
    a container means is how one spelling stays broken while its twin works.

    The second key is REC_NONE, not the set var's RecName: OperandTypeKindRec
    gives a non-REC_NONE id to exactly two kinds, a RECORD and a CLASS, and
    registers everything else -- sets included -- under its own type kind with
    REC_NONE.

    The built-in candidate to weigh against is the set's ELEMENT kind, which is
    what BuildForInSetLoop yields. `for e in st` with e of the element type
    keeps the scan; `for i in st` with an Integer takes the operator. Both match
    fpc.
    bug-p-for-in-over-a-string-prefers-a-user-operator-enumerator-and-fpc-prefers-the-builtin }
  if (Syms[contSym].TypeKind = tySet) and not Syms[contSym].IsArray then
  begin
    fiOpPi := FindOpOverload(OPK_ENUMERATOR, Ord(tySet), REC_NONE);
    if (fiOpPi >= 0) and
       EnumeratorOpBeatsBuiltin(varIdx, fiOpPi, SymSetElemTk[contSym]) then
      Result := ParseForInOpEnumeratorAST(varIdx, contSym, fiOpPi)
    else
      Result := ParseForInSetAST(varIdx, contSym);
    Exit;
  end;

  { class/record container with GetEnumerator → structural enumerator (Slice B) }
  recId := Syms[contSym].RecName;
  if (not (TypeIsFrozenString(Syms[contSym].TypeKind) or (Syms[contSym].TypeKind = tyAnsiString)))
     and (not Syms[contSym].IsArray) and (recId >= REC_UCLASS_BASE)
     and (FindUMeth(recId - REC_UCLASS_BASE, 'GetEnumerator') >= 0) then
  begin
    { …UNLESS AN `operator enumerator` FITS THE LOOP VARIABLE AND THIS DOES NOT.
      A container can carry both, and fpc 3.2.2 chooses between them BY THE LOOP
      VARIABLE'S TYPE -- tforin24 iterates one TStrings twice, once into a
      `String` (its GetEnumerator) and once into a `TDayObject` (the operator).
      Taking GetEnumerator unconditionally reads the other enumerator's Current
      through the wrong type: measured 2026-09-07, a two-enumerator container
      yielding strings and integers printed `str1 str2` then `-1411383224
      -1411383120` where fpc prints `1 2`. Exit 0, plausible numbers -- a silent
      wrong answer, which is why this is a diversion and not a diagnostic.

      NARROW ON PURPOSE, and it can only change cases that are wrong today: it
      fires when the loop variable's type is KNOWN, GetEnumerator's Current does
      NOT match it, and an operator enumerator's Current DOES. tyUnknown from
      EnumeratorCurrentTk means "cannot read it", never "mismatch", so an
      enumerator this cannot inspect keeps the old unconditional answer. A
      `for var x in` loop (tyAuto) has no type to match and is left alone --
      inferring from the loop variable is what tyAuto asks the enumerator FOR,
      so preferring on it would be circular. }
    fiDiv   := False;
    fiOpPi  := FindOpOverload(OPK_ENUMERATOR, Ord(Syms[contSym].TypeKind), recId);
    if fiOpPi >= 0 then
    begin
      fiGeMi  := FindUMeth(recId - REC_UCLASS_BASE, 'GetEnumerator');
      fiGeRec := ProcRetRecId[UMthProc_[fiGeMi]];
      fiGeTk  := EnumeratorCurrentTk(fiGeRec - REC_UCLASS_BASE, fiGeRec);
      { The hand-rolled comparison this replaces was one DIRECTION of the rule:
        it diverted on a mismatch and kept GetEnumerator on a TIE. fpc gives the
        tie to the operator -- measured, a class whose GetEnumerator and whose
        operator both yield Integer runs the OPERATOR. EnumeratorOpBeatsBuiltin
        carries both directions and the tyAuto exception this arm invented. }
      fiDiv := EnumeratorOpBeatsBuiltin(varIdx, fiOpPi, Ord(fiGeTk));
    end;
    if fiDiv then
    begin
      Result := ParseForInOpEnumeratorAST(varIdx, contSym, fiOpPi);
      Exit;
    end;
    Result := ParseForInEnumeratorAST(varIdx, contSym, recId - REC_UCLASS_BASE);
    Exit;
  end;

  { `operator enumerator (c: TCont): TEnum` overload for the container type —
    same duck-typed MoveNext/Current protocol over the operator's result. }
  if not Syms[contSym].IsArray then
  begin
    { ASK WITH THE KEY THE OPERAND WAS REGISTERED UNDER. OperandTypeKindRec gives
      a non-REC_NONE id to exactly two kinds -- a RECORD (IsRecordType) and a
      CLASS (FindUClass) -- and registers everything else, sets included, under
      its own type kind with REC_NONE. So `Syms[contSym].RecName` is the right
      second key only for those two, and the string branch that used to sit here
      was a hand-written instance of that rule rather than a fact about strings.

      The absent copy was the SET: `for i in st` asked with the set var's
      RecName, missed a row registered under REC_NONE, and fell through to the
      built-in scan -- while its expression twin `for i in st + [4]` keyed on
      ResolveNodeRec, answered REC_NONE, and ran the operator. One program, two
      spellings, two answers, and this dispatch's own comments warn twice that
      two arms deciding independently what a container means is how one spelling
      stays broken while its twin works.
      bug-p-for-in-over-a-string-prefers-a-user-operator-enumerator-and-fpc-prefers-the-builtin }
    if (Syms[contSym].TypeKind = tyRecord) or (Syms[contSym].TypeKind = tyClass) then
      elemTk := FindOpOverload(OPK_ENUMERATOR, Ord(Syms[contSym].TypeKind),
                               Syms[contSym].RecName)
    else
      elemTk := FindOpOverload(OPK_ENUMERATOR, Ord(Syms[contSym].TypeKind), REC_NONE);
    { A STRING HAS A BUILT-IN ITERATION MEANING AND THIS ARM RAN AHEAD OF IT
      UNCONDITIONALLY, which is the silent half of this defect: declaring one
      `operator enumerator(a: AnsiString)` anywhere a unit can see it turned
      every `for ch in <string>` in range into a call to it, printing a
      plausible string. The built-in yields Char, so the rule weighs the
      operator's Current against the loop variable and Char against it, and the
      answer follows the loop variable rather than the declaration.

      Ord(tyUnknown) for every other container: there is no built-in candidate
      RESOLVED at this point to weigh against, so the operator keeps the
      unconditional answer it already had. Not a claim that those containers
      have no built-in meaning -- a set does -- only that this arm does not know
      it yet, and a rule that guesses is worse than one that abstains. The set
      arm is a separate landing and a separate defect: its lookup misses here
      entirely.
      bug-p-for-in-over-a-string-prefers-a-user-operator-enumerator-and-fpc-prefers-the-builtin }
    { A STRING HAS A BUILT-IN ITERATION MEANING AND THIS ARM RAN AHEAD OF IT
      UNCONDITIONALLY, which is the silent half of this defect: declaring one
      `operator enumerator(a: AnsiString)` anywhere a unit could see it turned
      every `for ch in <string>` in range into a call to it, printing a
      plausible string. The built-in yields Char, so the rule weighs the
      operator's Current against the loop variable and Char against it, and the
      answer follows the loop variable rather than the declaration.

      Ord(tyUnknown) for everything else reaching here: no built-in candidate is
      RESOLVED at this point, so the operator keeps the unconditional answer it
      already had. A SET is not among them -- it returns at the top of this
      routine and is ranked there. }
    if elemTk >= 0 then
    begin
      if TypeIsFrozenString(Syms[contSym].TypeKind) or
         (Syms[contSym].TypeKind = tyAnsiString) then
        opBuiltinTk := Ord(tyChar)
      else
        opBuiltinTk := Ord(tyUnknown);
      if not EnumeratorOpBeatsBuiltin(varIdx, elemTk, opBuiltinTk) then
        elemTk := -1;
    end;
    if elemTk >= 0 then
    begin
      Result := ParseForInOpEnumeratorAST(varIdx, contSym, elemTk);
      Exit;
    end;
  end;

  contTk := Syms[contSym].TypeKind;
  { A real string container is a non-array string var. For `array of String` /
    `array of AnsiString` the var's TypeKind is the element base type
    (tyAnsiString), so the array check MUST win — otherwise it is mis-iterated
    char-by-char. }
  { TypeIsAnyString, NOT `tyString or tyAnsiString`. The narrow spelling missed
    tyShortString and tyFixedString, so `for ch in sh` over a `sh: ShortString`
    was refused with "variable is not a string or array" while the identical
    loop over a plain `string` compiled -- and two arms EARLIER IN THIS SAME
    FUNCTION already asked TypeIsFrozenString, so the predicate was spelled two
    ways in one routine and the narrow one is the one that decided. That
    function's own header states the rule: a guard meaning "is this a string"
    must not enumerate kinds, because the frozen-prefix work is what keeps
    changing the set. Three copies here, all three now asking it.
    bug-p-for-in-over-a-shortstring-variable-is-refused }
  isString := (not Syms[contSym].IsArray) and TypeIsAnyString(contTk);
  { An open-array param keeps AllocParam's ArrLen=1000 placeholder — its real
    length lives at [data-8] like a dyn array's, so it must take the runtime
    Length bound, not a fake static one (`for r in a` over a 2-element open
    array ran 1000 iterations; tforin14). A NAMED fixed-array param has its
    true ArrLen stamped and stays static. }
  isStaticArr := Syms[contSym].IsArray and (Syms[contSym].ArrLen >= 0) and
                 not ((Syms[contSym].Kind = skParam) and (Syms[contSym].ArrLen = 1000));

  if isString then elemTk := Ord(tyChar)
  else if Syms[contSym].IsArray then elemTk := Ord(Syms[contSym].ElemType)
  else begin Error('for-in: variable is not a string or array'); elemTk := Ord(tyInteger); end;

  { FPC-parity: iterating a STRING yields Char — a non-char ordinal loop var
    (`for b: byte in s`) is a type error, not an implicit Ord() conversion
    (bug-pascal-missing-diagnostics-fail-tests / tforin11). }
  if isString and (Syms[varIdx].TypeKind <> tyAuto) and
     (Syms[varIdx].TypeKind <> tyChar) then
    Error('for-in over a string: the loop variable must be of type Char');

  { Inline `for var x in coll`: backfill x's inferred type from the
    container's element type before the body is parsed, so a use of x
    inside the body resolves (feature-inline-loop-var-rio). }
  if Syms[varIdx].TypeKind = tyAuto then
  begin
    Syms[varIdx].TypeKind := IntToTypeKind(elemTk);
    if (IntToTypeKind(elemTk) = tyRecord) and Syms[contSym].IsArray then
      Syms[varIdx].RecName := Syms[contSym].ElemRecName;
    SymSyncTypeRef(varIdx);
  end;

  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  { An N-D static array iterates its OUTER dimension only — ArrLen is the
    FLATTENED element count, so `for r in a` over array[0..1] of array[1..3]
    ran SIX iterations of garbage rows instead of two
    (bug-pascal-forin-variants-wrong-output / tforin14). Each element is a
    row; `r := a[__i]` already row-copies. }
  if isStaticArr and (SymArrNDims[contSym] >= 2) then
    Result := BuildForInArrayLoop(varIdx, 0, contSym, -1, 0, 0, -1, contTk,
      isString, isStaticArr, Syms[contSym].IsArray,
      SymArrDimSpan[contSym * MAX_ARR_DIMS + 0], elemTk, bodyNode,
      Syms[contSym].ArrLen div SymArrDimSpan[contSym * MAX_ARR_DIMS + 0],
      SymArrDimLo[contSym * MAX_ARR_DIMS + 0])
  else
    Result := BuildForInArrayLoop(varIdx, 0, contSym, -1, 0, 0, -1, contTk,
      isString, isStaticArr, Syms[contSym].IsArray,
      Syms[contSym].ArrLen, elemTk, bodyNode, 1,
      Integer(Syms[contSym].ConstVal));
end;

{ for x in <qualified member-access lvalue> — e.g. `for it in Player.Inventory`,
  where the source is an already-parsed lvalue node (AN_FIELD / AN_IDENT) rather
  than a bare name. Classifies the node's array/string metadata from the symbol
  table and drives the node-based loop builder, which deep-copies the node for
  each use (Length bound + element access) so the two occurrences don't alias.
  v1 covers array and string fields/vars; set / GetEnumerator / nested-index
  (jagged) sources through a member-access still fall through to an error. }
function ParseForInRowAST(varIdx, contNode: Integer): Integer;
{ `for x in m[i] do`, a row of an array with more dimensions; -1 when
  contNode is none. The row's place is worked out once.
  bug-p-for-in-over-a-row-of-an-array-is-refused }
var pre, k, d, rowCount, lo, span, scale, elemRec, posSym, iSym, elem, cond, body, w: Integer;
    elemTk: TTypeKind;
begin
  Result := -1;
  pre := -1;
  if (ASTKind[contNode] = AN_COMMA) and (ASTRight[contNode] >= 0) then
    if NDRowSourceInfo(ASTRight[contNode], rowCount, elemTk, elemRec) then
    begin
      pre := ASTLeft[contNode];
      contNode := ASTRight[contNode];
    end;
  if not NDRowSourceInfo(contNode, rowCount, elemTk, elemRec) then Exit;
  if not NDRowDimBounds(contNode, lo, span) then Exit;
  scale := rowCount div span;
  k := ASTNDRowSubs[contNode];
  if (Syms[varIdx].TypeKind = tyAuto) and (scale = 1) then
  begin
    Syms[varIdx].TypeKind := elemTk;
    if elemTk = tyRecord then Syms[varIdx].RecName := elemRec;
    SymSyncTypeRef(varIdx);
  end;
  posSym := AllocVar('', tyInteger);
  iSym := AllocVar('', tyInteger);
  Expect(tkDo, 'do');
  body := ParseStatementAST;
  elem := AllocNode(AN_INDEX);
  ASTLeft[elem] := ASTLeft[contNode];
  ASTRight[elem] := GenMakeBinop(tkPlus, GenMakeIdent(posSym, tyInteger),
    GenMakeBinop(tkStar, GenMakeIdent(iSym, tyInteger), GenMakeIntLit(scale), tyInteger), tyInteger);
  ASTTk[elem] := Ord(elemTk);
  if scale > 1 then ASTNDRowSubs[elem] := k + 1;
  cond := GenMakeBinop(tkLt, GenMakeIdent(iSym, tyInteger), GenMakeIntLit(span - 1), tyBoolean);
  d := GenMakeAssign(GenMakeIdent(iSym, tyInteger),
    GenMakeBinop(tkPlus, GenMakeIdent(iSym, tyInteger), GenMakeIntLit(1), tyInteger));
  w := AllocNode(AN_WHILE);
  ASTLeft[w] := cond;
  ASTRight[w] := GenMakeSeq(d, GenMakeSeq(
    GenMakeAssign(GenMakeIdent(varIdx, Syms[varIdx].TypeKind), elem), GenMakeSeq(body, -1)));
  Result := GenMakeSeq(GenMakeAssign(GenMakeIdent(posSym, tyInteger), ASTRight[contNode]),
    GenMakeSeq(GenMakeAssign(GenMakeIdent(iSym, tyInteger), GenMakeIntLit(-1)), GenMakeSeq(w, -1)));
  if pre >= 0 then Result := GenMakeSeq(pre, GenMakeSeq(Result, -1));
end;

function ParseForInNodeAST(varIdx, contNode: Integer): Integer;
var
  fnRec, fnSym, fnAssign, fnLoop, fnSeq: Integer;   { class container w/ GetEnumerator }
  fnDyn: Integer;   { dyn-array VALUE container (a call result) — levels }
  bodyNode, elemTk, staticLen, recId, fldIdx: Integer;
  setEnumId, setElemTk: Integer;
  fnElemCount, fnLowBound, fnFlatCount: Integer;   { `p^` extent, from DerefPtrArrayInfo }
  fnElemTk, fnElemRec, fnElemCap: Integer;         { ...and its element, from DerefPtrArrayElem }
  fnStaticLo: Integer;                             { the container's own low bound }
  fnArrAi: Integer;                                { a FIXED-array call result's ArrType row }
  fnSetCall: Integer;                              { a SET-valued call result, handled by ParseForInSetCallAST }
  contTk: TTypeKind;
  isString, isStaticArr, isArr: Boolean;
  fname: AnsiString;
begin
  { A CLASS container with GetEnumerator, reached through a QUALIFIED source:
    `for x in o.Bag do` (Bag a property), `for x in rec.List do`.

    This function is the qualified-source path, and it only ever knew arrays, strings and sets
    -- so a class node fell through to "for-in: variable is not a string or array". The
    enumerator protocol was already implemented (ParseForInEnumeratorAST); it just needed a
    container SYMBOL, which a qualified source has not got.

    Materialise the node into a hidden local and drive the existing loop with that. The
    container is evaluated exactly ONCE, which a property getter with side effects requires. }
  Result := ParseForInRowAST(varIdx, contNode);
  if Result >= 0 then Exit;
  fnRec := ResolveNodeRec(contNode);
  if (fnRec >= REC_UCLASS_BASE) and not IsNodeArray(contNode) and
     (FindUMeth(fnRec - REC_UCLASS_BASE, 'GetEnumerator') >= 0) then
  begin
    fnSym := ForInHolder(fnRec);
    fnAssign := GenMakeAssign(GenMakeIdent(fnSym, Syms[fnSym].TypeKind), contNode);
    fnLoop := ParseForInEnumeratorAST(varIdx, fnSym, fnRec - REC_UCLASS_BASE);
    Result := AllocNode(AN_SEQ);
    ASTLeft[Result] := fnAssign;
    fnSeq := AllocNode(AN_SEQ);
    ASTLeft[fnSeq] := fnLoop;
    ASTRight[fnSeq] := -1;
    ASTRight[Result] := fnSeq;
    Exit;
  end;

  { A dynamic-array VALUE that is not a bare variable: a function result
    (`for x in MakeArr do`), a method result, a property getter. Every array
    path below keys on a SYMBOL -- Syms[].ElemType, .ArrLen, .ElemRecName --
    which such a node has not got, so it reached 'unsupported iterable
    expression' here, or 'not a generator, enum type, or iterable variable' from
    the bare-name dispatch. The container was never the problem; having no
    symbol was.

    Same move as the enumerator arm above, and the same one the INDEX spelling
    already makes in ApplyCallResultPtrSuffix: materialise the value into a
    hidden dyn-array local and drive the existing, well-tested bare-VARIABLE
    loop with THAT. Evaluated exactly once, which a function with side effects
    requires -- and once is also what FPC does.
    compat-pascal-index-a-function-call-result }
  fnDyn := NodeDynDepth(contNode);
  if (ASTKind[contNode] <> AN_IDENT) and (fnDyn > 0) then
  begin
    LastTypeRecId := NodeDynBaseRec(contNode);
    fnSym := AllocDynArray('', NodeDynBaseTk(contNode), fnDyn);
    SymStrCap[fnSym] := NodeDynBaseStrCap(contNode);
    Syms[fnSym].ElemRecName := NodeDynBaseRec(contNode);
    SymSyncTypeRef(fnSym);
    fnAssign := GenMakeAssign(GenMakeIdent(fnSym, NodeDynBaseTk(contNode)), contNode);
    fnLoop := ParseForInVarAST(varIdx, fnSym);
    Result := AllocNode(AN_SEQ);
    ASTLeft[Result] := fnAssign;
    fnSeq := AllocNode(AN_SEQ);
    ASTLeft[fnSeq] := fnLoop;
    ASTRight[fnSeq] := -1;
    ASTRight[Result] := fnSeq;
    Exit;
  end;

  { A FIXED-array VALUE that is not a bare variable: `for x in MkArr do`,
    `for x in o.GetArr do`. The exact sibling of the dyn-array arm above, and it
    was the arm that made the difference between the two spellings' error
    messages -- the bare one died at the container-expression dispatch with
    "not a generator, enum type, or iterable variable" and the qualified one got
    this far and said "unsupported iterable expression". One gap, two messages.

    MATERIALISED, and here that is the CORRECT choice, where for `p^` it was
    not. A call result is a temporary nobody else holds a reference to, so
    copying it into a hidden local aliases nothing and evaluates the container
    exactly ONCE -- which is what FPC does and what a function with side effects
    requires. `p^` is the opposite case: the pointee is live storage the body
    can write through, so that arm indexes in place instead. Same question, two
    answers, and the shape decides which.

    The extent comes from ProcRetArrAi, the ArrType row the result's own
    declaration recorded -- not from the pointer-symbol columns DerefPtrArrayInfo
    reads, which is why this is a separate arm rather than a widening of that
    one.
    bug-p-for-in-over-a-static-array-returning-call-is-refused }
  fnArrAi := -1;
  if NodeIsFixedArrayCallResult(contNode) then fnArrAi := ProcRetArrAi[Integer(ASTIVal[contNode])];
  if fnArrAi >= 0 then
  begin
    LastTypeRecId := ArrTypeElemRec[fnArrAi];
    fnSym := AllocArray('', IntToTypeKind(ArrTypeElemTk[fnArrAi]),
                        ArrTypeLo[fnArrAi], ArrTypeHi[fnArrAi]);
    Syms[fnSym].ElemRecName := ArrTypeElemRec[fnArrAi];
    SymSyncTypeRef(fnSym);
    fnAssign := GenMakeAssign(GenMakeIdent(fnSym, IntToTypeKind(ArrTypeElemTk[fnArrAi])),
                              contNode);
    fnLoop := ParseForInVarAST(varIdx, fnSym);
    Result := AllocNode(AN_SEQ);
    ASTLeft[Result] := fnAssign;
    fnSeq := AllocNode(AN_SEQ);
    ASTLeft[fnSeq] := fnLoop;
    ASTRight[fnSeq] := -1;
    ASTRight[Result] := fnSeq;
    Exit;
  end;

  isArr := IsNodeArray(contNode);
  staticLen := -1;
  fnStaticLo := 0;
  setEnumId := -1; setElemTk := 0;
  if ASTKind[contNode] = AN_IDENT then
  begin
    contTk := Syms[ASTIVal[contNode]].TypeKind;
    if isArr then elemTk := Ord(Syms[ASTIVal[contNode]].ElemType)
    else elemTk := Ord(contTk);
    staticLen := Syms[ASTIVal[contNode]].ArrLen;
    if isArr and (staticLen >= 0) and (SymArrNDims[ASTIVal[contNode]] <= 1) then
      fnStaticLo := Syms[ASTIVal[contNode]].ConstVal;
    setEnumId := SymSetEnumId[ASTIVal[contNode]];
    setElemTk := SymSetElemTk[ASTIVal[contNode]];
  end
  else if ASTKind[contNode] = AN_FIELD then
  begin
    recId := ResolveNodeRec(ASTLeft[contNode]);
    fname := GetASTIdentName(contNode);
    contTk := RecFieldType(recId, fname);   { element base type for arrays }
    elemTk := Ord(contTk);
    fldIdx := -1;
    if recId >= REC_UCLASS_BASE then fldIdx := FindUField(recId - REC_UCLASS_BASE, fname);
    if fldIdx >= 0 then
    begin
      staticLen := UFldArrLen[fldIdx];
      { the loop counts over the field's own bounds: from 0 it left out the
        last element and read one before the first.
        bug-p-for-in-over-an-array-field-ignores-its-low-bound }
      if isArr and (staticLen >= 0) and (UFldArrNDims[fldIdx] <= 1) then
        fnStaticLo := RecFieldArrLo(recId, fname);
      setEnumId := UFldSetEnumId[fldIdx];
      setElemTk := UFldSetElemTk[fldIdx];
    end;
  end
  else if DerefPtrArrayInfo(contNode, fnElemCount, fnLowBound, fnFlatCount) and
          DerefPtrArrayElem(contNode, fnElemTk, fnElemRec, fnElemCap) then
  begin
    { `for x in p^` where `p: ^array[lo..hi] of T`. Every branch above keys on a
      SYMBOL or a FIELD, and a deref is neither, so this fell to the error below
      -- and from the bare-name dispatch it came out as "not a generator, enum
      type, or iterable variable" instead, which is the message the ticket
      quotes.

      NOT materialised into a hidden local, which is the move the enumerator and
      dyn-array arms above make: for a dynamic array that copies a HANDLE and
      still aliases the same elements, but a static pointee would be copied
      WHOLE, and iterating a private copy is observably different from what FPC
      does the moment the body writes through the pointer. BuildForInArrayLoop
      indexes the container node it is handed, and `p^[i]` already lowers
      correctly, so handing it the deref node directly is both smaller and the
      only version that keeps aliasing.

      DerefPtrArrayInfo and DerefPtrArrayElem are the accessors the INDEX
      spelling already asks; this asks the same two the same way rather than
      reading SymPtrElem* here. The ticket's own lead -- that IsNodeArray was
      taught this shape and something else still refused -- was right about the
      predicate and wrong about the arm: nothing in this function consulted
      IsNodeArray for a non-IDENT, non-FIELD node at all, because there was no
      branch to reach.
      THE LOW BOUND is carried into the subscript by BuildForInArrayLoop —
      see the note there. It is not free: a deref and an identifier answer the
      low-bound question through two different mechanisms, and this builder
      uses neither by default.

      bug-p-for-in-over-a-dereferenced-pointer-to-array-is-refused }
    contTk := IntToTypeKind(fnElemTk);
    elemTk := fnElemTk;
    staticLen := fnFlatCount;
    fnStaticLo := fnLowBound;
    isArr := True;
  end
  else if (ASTKind[contNode] = AN_INDEX) and (NodeDynDepth(contNode) = 0) and
          (NodeDynElemRowLen(ASTLeft[contNode]) > 0) and
          (SymDynElemRowAi[ASTIVal[ASTLeft[contNode]]] = 0) then
  begin
    { `for x in d[i]`, d a dynamic array of fixed rows }
    contTk := NodeDynBaseTk(ASTLeft[contNode]);
    elemTk := Ord(contTk);
    staticLen := NodeDynElemRowLen(ASTLeft[contNode]);
    fnStaticLo := NodeDynElemRowLo(ASTLeft[contNode]);
    isArr := True;
  end
  else
  begin
    { A set-valued CALL reached through a qualified name (`for m in obj.Members`)
      arrives here as a call node with no symbol and no field, which is neither
      of the two shapes above. Handled by the SAME routine the bare spelling
      uses, so the two cannot drift apart again. }
    if IntToTypeKind(ASTTk[contNode]) in
         [tyString, tyAnsiString, tyShortString, tyFixedString] then
    begin
      { a string element of an array, a string field of one ...
        bug-p-for-in-over-a-string-element-of-an-array-field-is-refused }
      Result := BuildForInStringValueLoop(varIdx, contNode);
      Exit;
    end;
    fnSetCall := ParseForInSetCallAST(varIdx, contNode);
    if fnSetCall >= 0 then
    begin
      Result := fnSetCall;
      Exit;
    end;
    Error('for-in: unsupported iterable expression');
    contTk := tyInteger; elemTk := Ord(tyInteger);
  end;

  { set-valued qualified source (obj.field / Self.field of `set of <enum|Char>`)
    → membership scan, equivalent to the symbol-based ParseForInSetAST. The set
    node is cloned so the loop builder owns a private copy. }
  if (contTk = tySet) and not isArr then
  begin
    { Inline `for var x in obj.field` over a set: backfill before the body is
      parsed, mirroring ParseForInSetAST (feature-inline-loop-var-rio). }
    if Syms[varIdx].TypeKind = tyAuto then
    begin
      if setElemTk = Ord(tyChar) then Syms[varIdx].TypeKind := tyChar
      else Syms[varIdx].TypeKind := tyInteger;
      SymSyncTypeRef(varIdx);
    end;
    Expect(tkDo, 'do');
    bodyNode := ParseStatementAST;
    Result := BuildForInSetLoop(varIdx, setEnumId, setElemTk, CloneAST(contNode), bodyNode);
    Exit;
  end;

  isStaticArr := isArr and (staticLen >= 0);
  isString := (not isArr) and TypeIsAnyString(contTk);   { see ParseForInVarAST's note }
  if isString then elemTk := Ord(tyChar);

  { Inline `for var x in obj.arr` / a qualified array/string source: backfill
    x's type before the body is parsed (feature-inline-loop-var-rio). The
    AN_FIELD source has no element-record lookup wired here (same limitation
    as ParseForInFieldAST) -- reject explicitly for a record element rather
    than silently leave RecName unset; the AN_IDENT source has one via
    Syms[].ElemRecName, mirroring ParseForInVarAST. }
  if Syms[varIdx].TypeKind = tyAuto then
  begin
    if (IntToTypeKind(elemTk) = tyRecord) and (ASTKind[contNode] <> AN_IDENT) then
      Error('for var .. in <record-array field access>: inline loop variable not yet supported here — declare the variable explicitly (feature-inline-loop-var-rio)');
    Syms[varIdx].TypeKind := IntToTypeKind(elemTk);
    if (IntToTypeKind(elemTk) = tyRecord) and (ASTKind[contNode] = AN_IDENT) and isArr then
      Syms[varIdx].RecName := Syms[ASTIVal[contNode]].ElemRecName;
    SymSyncTypeRef(varIdx);
  end;

  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  Result := BuildForInArrayLoop(varIdx, 2, -1, -1, 0, 0, contNode, contTk,
    isString, isStaticArr, isArr, staticLen, elemTk, bodyNode, 1, fnStaticLo);
end;

{ for x in <EnumType> do BODY iterates ALL enum ordinals low..high, as
    __i := -1; while __i < count-1 do begin __i := __i + 1; x := __i; BODY; end
  The advance is at the TOP and driven by a hidden counter — see the comment on
  the body below, and BuildForInArrayLoop, which has the identical shape for the
  identical reason (Continue). }
{ `for x in <ordinal type name>` -- the ONE loop builder behind both spellings
  the language has for "iterate a type's whole range": a named ENUM type, whose
  range is 0..Count-1, and a named SUBRANGE type (`IntRange = 0..9`,
  `TRange1 = first..second`), whose range is its own declared bounds.

  It takes lo/hi rather than an enum id because the two are the SAME question,
  and Low/High already answered it that way: pasparser_lval.inc's bound folder
  consults AliasIsSub first and the enum identity second, out of one arm. Before
  that fix `for i := Low(T) to High(T)` over a named subrange ran four billion
  times; `for i in T` is the identical question through a different door, and a
  second builder here is how the two doors would drift
  (devdocs/dev/normalise-dont-special-case.md). }
function ParseForInOrdRangeAST(varIdx: Integer; lo, hi: Int64;
                               baseTk: TTypeKind): Integer;
var
  bodyNode, initN, condN, incN, whileN, innerSeq, idxSym, assignE: Integer;
  vtk: Integer;
begin
  { Inline `for var x in TEnum`: enums are ordinal/integer-sized (no distinct
    tyEnum), so backfilling x's type is just tyInteger, mirroring the
    resolution ParseTypeKind already uses for a named enum type
    (feature-inline-loop-var-rio). A subrange passes its BASE kind instead, so
    `for var c in TLetter` where `TLetter = 'a'..'e'` backfills tyChar and not
    tyInteger -- the enum caller passes tyInteger and is unchanged. }
  if Syms[varIdx].TypeKind = tyAuto then
  begin
    Syms[varIdx].TypeKind := baseTk;
    SymSyncTypeRef(varIdx);
  end;
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  vtk := Ord(Syms[varIdx].TypeKind);
  { Same shape as BuildForInArrayLoop, and for the same reason: advance at the
    TOP so `Continue` — whose target is AN_WHILE's condition test — cannot skip
    it and spin forever. `for e in TC do if e = gn then Continue` HUNG.
    A HIDDEN Integer counter drives it rather than the loop variable itself, so
    the user's enum variable never momentarily holds -1 (out of range for its
    type, and a trap waiting for {$R+}); it is assigned from the counter at the
    top of each iteration, exactly as the array loop assigns its element. That
    also leaves the variable at the LAST enum value after a normal exit instead
    of one past the end, which is the more defensible of the two.
    bug-a-continue-in-a-for-in-loop-never-advances }
  idxSym := AllocVar('', tyInteger);
  initN := GenMakeAssign(GenMakeIdent(idxSym, tyInteger), GenMakeIntLit(lo - 1));
  condN := GenMakeBinop(tkLt, GenMakeIdent(idxSym, tyInteger),
                        GenMakeIntLit(hi), tyBoolean);
  incN := GenMakeAssign(GenMakeIdent(idxSym, tyInteger),
    GenMakeBinop(tkPlus, GenMakeIdent(idxSym, tyInteger),
                 GenMakeIntLit(1), tyInteger));
  assignE := GenMakeAssign(GenMakeIdent(varIdx, IntToTypeKind(vtk)),
                           GenMakeIdent(idxSym, tyInteger));
  innerSeq := GenMakeSeq(incN, GenMakeSeq(assignE, GenMakeSeq(bodyNode, -1)));
  whileN := AllocNode(AN_WHILE);
  ASTLeft[whileN] := condN;
  ASTRight[whileN] := innerSeq;
  Result := GenMakeSeq(initN, GenMakeSeq(whileN, -1));
end;

{ ===== Stackless-generator state-machine transform =====
  Turns a `; generator; stackless;` body into a flat goto/label state machine
  compiled into the generator's own proc, whose ABI is `function(self): Boolean`
  (has-next). Persistent locals/params live in the heap instance (offsets
  SL_OFF_SLOTS + 8*SymGenSlot); the step fn restores them on entry, dispatches to
  the resume point, runs to the next `yield` (which saves state + returns True),
  and on fall-off marks done + returns False. Library-/user-only — never used in
  compiler.pas (FPC has no generators). Targets ALL backends with zero asm: the
  whole thing lowers through the existing cross-target IR (goto/if/for/while +
  ordinary calls to the slgen RTL helpers). }

function GenMakeIntLit(v: Integer): Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := v;
  ASTTk[Result] := Ord(tyInt64);
end;

function GenMakeBoolLit(v: Integer): Integer;
begin
  Result := AllocNode(AN_BOOL_LIT);
  ASTIVal[Result] := v;
  ASTTk[Result] := Ord(tyBoolean);
end;

{ Concatenate two statements/sequences (-1 = empty) into one. AN_SEQ nests fine. }
function chainSeq(a, b: Integer): Integer;
begin
  if a < 0 then Result := b
  else if b < 0 then Result := a
  else Result := GenMakeSeq(a, b);
end;

function GenMakeCmp(opTok, l, r: Integer): Integer;
begin
  Result := AllocNode(AN_BINOP);
  ASTIVal[Result] := opTok;
  ASTLeft[Result] := l;
  ASTRight[Result] := r;
  ASTTk[Result] := Ord(tyBoolean);
end;

function GenMakeArith(opTok, l, r: Integer): Integer;
begin
  Result := AllocNode(AN_BINOP);
  ASTIVal[Result] := opTok;
  ASTLeft[Result] := l;
  ASTRight[Result] := r;
  ASTTk[Result] := Ord(tyInt64);
end;

{ Built-in TObject.Free for `obj.Free` on a class instance with no user-declared
  `Free` method. Desugars to the nil-guarded, double-free-safe FPC idiom:
    if obj <> nil then begin [obj.Destroy;] FreeMem(obj); obj := nil end
  `Destroy` is dispatched (virtually when declared `virtual`/`override`) only when
  the class or an ancestor declares one; otherwise just the instance heap block
  (the GetMem from `TFoo.Create`) is released. Niling the var makes a second
  `Free` a no-op. symIdx must be a non-record class-instance variable. }
function GenMakeDestroyCall(instNode, ci: Integer): Integer;
{ The Destroy call a Free desugaring runs before FreeMem, or -1 for none. The
  three Free builders (variable, Self field, expression) shared the decision
  "call Destroy if the class HAS a Destroy row" and each spelled it inline.

  NO Destroy ROW YET IS NOT "NO DESTRUCTOR". Inside a UNIT, TObject has no
  Destroy member while the unit's bodies parse: the program mints that row at
  the end of pass 1, and the unit pre-scan deliberately does not (an early row
  corrupted the heap -- see EnsureTObjectRootMethodsEx). So `TObject(p).Free`
  and `o.Free` on a TObject-typed receiver in a unit ran FreeMem alone, and an
  override's destructor never ran: contnrs' TFPObjectList with OwnsObjects
  leaked every item, where fpc destroys them. The reserved slot is always
  filled by then -- the override, or FillRootVMTSlotDefaults' empty default --
  so this dispatches through it exactly as the row would, with the default
  body's signature (Self only), and mints nothing.
  bug-a-free-on-a-tobject-in-a-unit-skips-the-overridden-destructor }
var dsSelf, dsPi: Integer;
begin
  Result := -1;
  if ci < 0 then Exit;
  if FindUMeth(ci, 'Destroy') >= 0 then
  begin
    Result := GenMakeMethodCall0(instNode, ci, 'Destroy');
    Exit;
  end;
  if UClsIsRecord[ci] or UClsIsInterface[ci] then Exit;
  if ROOT_VMT_DESTROY >= RootVMTSlotCount then Exit;   { --compact-classes: no slot }
  if UClsVirtCount[ci] < RootVMTSlotCount then Exit;
  dsPi := FindProc('__pxxTObjectDestroy');
  if dsPi < 0 then Exit;
  Result := AllocNode(AN_VIRTUAL_CALL);
  ASTRight[Result] := ROOT_VMT_DESTROY;
  ASTIVal[Result] := dsPi;
  ASTTk[Result] := Ord(Procs[dsPi].RetType);
  dsSelf := AllocNode(AN_ARG);
  ASTLeft[dsSelf] := instNode;
  ASTRight[dsSelf] := -1;
  ASTLeft[Result] := dsSelf;
end;

function GenMakeFreeObject(symIdx: Integer): Integer;
var ci, freeArg, freeCall, nilLit, nilAssign, cond, thenSeq, pairNode, ifNode: Integer;
    dsCall: Integer;
begin
  ci := Syms[symIdx].RecName - REC_UCLASS_BASE;

  { FreeMem(obj) }
  freeArg := AllocNode(AN_ARG);
  ASTLeft[freeArg] := GenMakeIdent(symIdx, tyClass);
  freeCall := AllocNode(AN_CALL);
  ASTIVal[freeCall] := -Ord(tkFreeMem);
  ASTLeft[freeCall] := freeArg;
  ASTTk[freeCall] := Ord(tyInteger);

  { obj := nil }
  nilLit := AllocNode(AN_INT_LIT);
  ASTIVal[nilLit] := 0;
  ASTTk[nilLit] := Ord(tyPointer);
  nilAssign := GenMakeAssign(GenMakeIdent(symIdx, tyClass), nilLit);

  thenSeq := chainSeq(freeCall, nilAssign);
  dsCall := GenMakeDestroyCall(GenMakeIdent(symIdx, tyClass), ci);
  if dsCall >= 0 then thenSeq := chainSeq(dsCall, thenSeq);

  { if obj <> nil then thenSeq }
  nilLit := AllocNode(AN_INT_LIT);
  ASTIVal[nilLit] := 0;
  ASTTk[nilLit] := Ord(tyPointer);
  cond := GenMakeCmp(Ord(tkNeq), GenMakeIdent(symIdx, tyClass), nilLit);
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := thenSeq;
  ASTRight[pairNode] := -1;
  ifNode := AllocNode(AN_IF);
  ASTLeft[ifNode] := cond;
  ASTRight[ifNode] := pairNode;
  Result := ifNode;
end;

function GenMakeSelfClassFieldNode(selfIdx, fOff, fLen: Integer): Integer;
{ Fresh `Self.field` AN_FIELD node (class-typed field named by its source
  span). Each call mints new nodes — the free-desugar below references the
  lvalue several times and the AST is a tree, not a DAG. }
var fn: Integer;
begin
  fn := AllocNode(AN_FIELD);
  ASTLeft[fn] := GenMakeIdent(selfIdx, tyClass);
  ASTSOffset[fn] := fOff;
  ASTSLen[fn] := fLen;
  ASTTk[fn] := Ord(tyClass);
  Result := fn;
end;

function GenMakeFreeObjectField(selfIdx, fOff, fLen, ci: Integer): Integer;
{ `FField.Free;` on an implicit-Self class-typed field with no user Free
  method: the field twin of GenMakeFreeObject above — nil-guarded
  [Destroy;] FreeMem; field := nil. }
var freeArg, freeCall, nilLit, nilAssign, cond, thenSeq, pairNode, ifNode: Integer;
    dsCall: Integer;
begin
  { FreeMem(Self.field) }
  freeArg := AllocNode(AN_ARG);
  ASTLeft[freeArg] := GenMakeSelfClassFieldNode(selfIdx, fOff, fLen);
  freeCall := AllocNode(AN_CALL);
  ASTIVal[freeCall] := -Ord(tkFreeMem);
  ASTLeft[freeCall] := freeArg;
  ASTTk[freeCall] := Ord(tyInteger);

  { Self.field := nil }
  nilLit := AllocNode(AN_INT_LIT);
  ASTIVal[nilLit] := 0;
  ASTTk[nilLit] := Ord(tyPointer);
  nilAssign := GenMakeAssign(GenMakeSelfClassFieldNode(selfIdx, fOff, fLen), nilLit);

  thenSeq := chainSeq(freeCall, nilAssign);
  dsCall := GenMakeDestroyCall(GenMakeSelfClassFieldNode(selfIdx, fOff, fLen), ci);
  if dsCall >= 0 then thenSeq := chainSeq(dsCall, thenSeq);

  { if Self.field <> nil then thenSeq }
  nilLit := AllocNode(AN_INT_LIT);
  ASTIVal[nilLit] := 0;
  ASTTk[nilLit] := Ord(tyPointer);
  cond := GenMakeCmp(Ord(tkNeq), GenMakeSelfClassFieldNode(selfIdx, fOff, fLen), nilLit);
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := thenSeq;
  ASTRight[pairNode] := -1;
  ifNode := AllocNode(AN_IF);
  ASTLeft[ifNode] := cond;
  ASTRight[ifNode] := pairNode;
  Result := ifNode;
end;

function GenMakeFreeObjectExpr(objNode, ci: Integer): Integer;
{ `TClass(expr).Free;` — nil-guarded [Destroy;] FreeMem over an expression
  value (ftpsend's `TFTPListRec(FList[n]).Free`). The operand appears in THREE
  positions (nil test, Destroy receiver, FreeMem argument) and the AST is a
  tree, not a DAG, so each is a CloneAST.

  A COMPUTED RECEIVER IS THEREFORE MATERIALISED INTO A HIDDEN LOCAL FIRST, and
  that is the whole of this routine's contract with its callers. Cloning a
  getter or a function call three times is not a waste, it is an observable
  behaviour change: `L.Objects[i].Free` would call the getter three times, and
  `b.Pick(i).Free` would run Pick three times and free only the last object.
  BuiltinFreeHere used to refuse both to protect this, which is why everyday
  Pascal — `FStreams.Objects[i].Free` in fcl-passrc's pscanner.pp, at :2729 and
  :2899 — answered `"Free": no such member on this record/class`, a message
  about member lookup for a defect about evaluation.

  The temp carries tyClass AND the resolved rec, because both downstream
  readers need it: GenMakeMethodCall0 dispatches Destroy from `ci`, and the
  tkFreeMem lowering injects PXXClassFinalize only when the argument node is
  tyClass (ir.inc:13578). Same three lines as the `with`-temp at :4356.
  bug-p-free-on-a-computed-receiver-is-refused-because-the-desugaring-clones-it }
var freeArg, freeCall, nilLit, cond, thenSeq, pairNode, ifNode: Integer;
    tmpSym, tmpIdent, preAssign, dsCall: Integer;
begin
  preAssign := -1;
  if not PureDesignator(objNode) then
  begin
    tmpSym := AllocVar('', tyClass);
    Syms[tmpSym].RecName := ResolveNodeRec(objNode);
    SymSyncTypeRef(tmpSym);
    tmpIdent := GenMakeIdent(tmpSym, tyClass);
    preAssign := GenMakeAssign(tmpIdent, objNode);
    objNode := GenMakeIdent(tmpSym, tyClass);
  end;
  freeArg := AllocNode(AN_ARG);
  ASTLeft[freeArg] := CloneAST(objNode);
  freeCall := AllocNode(AN_CALL);
  ASTIVal[freeCall] := -Ord(tkFreeMem);
  ASTLeft[freeCall] := freeArg;
  ASTTk[freeCall] := Ord(tyInteger);

  { Managed-field finalization (PXXClassFinalize) is injected at the IR lowering
    of the FreeMem intrinsic when its argument is class-typed — parse-time
    FindProc cannot see builtin procs yet
    (bug-a-class-managed-fields-not-finalized-on-destroy). }
  thenSeq := freeCall;
  dsCall := GenMakeDestroyCall(CloneAST(objNode), ci);
  if dsCall >= 0 then thenSeq := chainSeq(dsCall, chainSeq(freeCall, -1));

  { if expr <> nil then thenSeq }
  nilLit := AllocNode(AN_INT_LIT);
  ASTIVal[nilLit] := 0;
  ASTTk[nilLit] := Ord(tyPointer);
  cond := GenMakeCmp(Ord(tkNeq), objNode, nilLit);
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := thenSeq;
  ASTRight[pairNode] := -1;
  ifNode := AllocNode(AN_IF);
  ASTLeft[ifNode] := cond;
  ASTRight[ifNode] := pairNode;
  Result := chainSeq(preAssign, chainSeq(ifNode, -1));
end;

{ Synthetic label: a GotoLabel slot with no name; AN_LABEL/AN_GOTO reference it
  directly via ASTIVal (ASTSOffset = -1 sentinel, see ir.inc). }
function NewSyntheticLabel: Integer;
begin
  if GotoLabelCount >= MAX_GOTO_LABELS then Error('too many labels (stackless generator)');
  Result := GotoLabelCount;
  GotoLabelNOff[Result] := -1;
  GotoLabelNLen[Result] := 0;
  GotoLabelCodePos[Result] := -1;
  GotoLabelIRId[Result] := -1;
  Inc(GotoLabelCount);
end;

function GenMakeGoto(lblIdx: Integer): Integer;
begin
  Result := AllocNode(AN_GOTO);
  ASTSOffset[Result] := -1;
  ASTSLen[Result] := 0;
  ASTIVal[Result] := lblIdx;
end;

function GenMakeLabel(lblIdx: Integer): Integer;
begin
  Result := AllocNode(AN_LABEL);
  ASTSOffset[Result] := -1;
  ASTSLen[Result] := 0;
  ASTIVal[Result] := lblIdx;
end;

{ if condNode then goto lblIdx; }
function GenMakeIfGoto(condNode, lblIdx: Integer): Integer;
var pairNode: Integer;
begin
  Result := AllocNode(AN_IF);
  ASTLeft[Result] := condNode;
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := GenMakeGoto(lblIdx);
  ASTRight[pairNode] := -1;
  ASTRight[Result] := pairNode;
end;

{ SlGet(self, off): Int64 — read a machine word from the instance. }
function GenSlGet(selfSym, off: Integer): Integer;
begin
  Result := GenMakeCall6(FindProc('SlGet'), tyInt64,
    GenMakeIdent(selfSym, tyPointer), GenMakeIntLit(off), -1, -1, -1, -1);
end;

{ SlSet(self, off, val) — write a machine word into the instance (statement). }
function GenSlSetStmt(selfSym, off, valNode: Integer): Integer;
begin
  Result := GenMakeCall6(FindProc('SlSet'), tyInt64,
    GenMakeIdent(selfSym, tyPointer), GenMakeIntLit(off), valNode, -1, -1, -1);
end;

{ The instance's CURRENT region as a VARIANT lvalue: `PVariant(self + off)^`.
  Used for a variant element type, where the one-word CURRENT slot cannot carry
  the value. Assigning through this deref goes down the ordinary managed-variant
  assignment path, so the previous element is released and the new one retained
  — a blob copy (what the RECORD element does) would be ARC-blind and hand the
  consumer a pointer whose payload the step function's own cleanup had freed. }
function GenMakeVariantAt(selfSym, off: Integer): Integer;
begin
  Result := AllocNode(AN_DEREF);
  ASTLeft[Result] := GenMakeArith(Ord(tkPlus),
                       GenMakeIdent(selfSym, tyPointer), GenMakeIntLit(off));
  ASTTk[Result] := Ord(tyVariant);
end;

{ Does the subtree contain a suspension point — `yield` (generator) or `await`
  (async)? Both split the state machine the same way. }
function SLHasYield(node: Integer): Boolean;
begin
  if node < 0 then begin Result := False; Exit; end;
  if (ASTKind[node] = AN_YIELD) or (ASTKind[node] = AN_AWAIT) then begin Result := True; Exit; end;
  Result := SLHasYield(ASTChildLeft(node)) or SLHasYield(ASTChildRight(node));
end;

{ Eligibility: every yield must sit only in flattenable statement positions —
  top-level / sequence / for-body / while-body / if-branch. A yield anywhere else
  (case/repeat/with/try, a loop condition or for-bound expression, a call arg) is
  a hard error under forced `stackless`. }
procedure SLCheckEligible(node: Integer);
var pairNode: Integer;
begin
  if node < 0 then Exit;
  case ASTKind[node] of
    AN_SEQ:
      begin SLCheckEligible(ASTLeft[node]); SLCheckEligible(ASTRight[node]); end;
    AN_YIELD: ; { reached only via a good position }
    AN_AWAIT: ; { reached only via a good position }
    AN_IF:
      begin
        if SLHasYield(ASTLeft[node]) then
          Error('stackless generator: yield not allowed in an if-condition');
        pairNode := ASTRight[node];
        SLCheckEligible(ASTLeft[pairNode]);
        SLCheckEligible(ASTRight[pairNode]);
      end;
    AN_WHILE:
      begin
        if SLHasYield(ASTLeft[node]) then
          Error('stackless generator: yield not allowed in a while-condition');
        SLCheckEligible(ASTRight[node]);
      end;
    AN_FOR:
      begin
        pairNode := ASTRight[node];        { pair3: Left=pair1(init,limit), Right=pair2(isDown,body) }
        if SLHasYield(ASTLeft[pairNode]) then
          Error('stackless generator: yield not allowed in a for-bound expression');
        SLCheckEligible(ASTRight[ASTRight[pairNode]]);
      end;
    AN_CASE:
      begin
        if SLHasYield(ASTLeft[node]) then
          Error('stackless generator: yield not allowed in a case selector');
        pairNode := ASTRight[node];                  { branch chain }
        while pairNode <> -1 do
        begin
          SLCheckEligible(ASTRight[ASTLeft[pairNode]]);  { branch stmt }
          pairNode := ASTRight[pairNode];
        end;
      end;
    AN_TRY_EXCEPT, AN_TRY_FINALLY:
      if PyExprMode then
      begin
        { flattened: SLLowerTryExcept, SLLowerTryFinally }
        SLCheckEligible(ASTLeft[node]);
        if ASTKind[node] = AN_TRY_FINALLY then SLCheckEligible(ASTRight[node])
        else
        begin
          pairNode := ASTRight[node];
          while pairNode >= 0 do
          begin
            SLCheckEligible(ASTLeft[pairNode]);
            pairNode := ASTRight[pairNode];
          end;
        end;
      end
      else if SLHasYield(node) then
        Error('stackless generator: yield only allowed at top level or inside for/while/if/case (not in this construct)');
    else
      if SLHasYield(node) then
        Error('stackless generator: yield only allowed at top level or inside for/while/if/case (not in this construct)');
  end;
end;

{ Deref of the slot address as one machine word (raw slot READ, no by-ref
  auto-deref): used to checkpoint a by-ref param's pointer word. Pointer-typed,
  NOT Int64: the frame slot is native-pointer-width — an 8-byte store through
  this deref would clobber the neighbouring slot on the 32-bit targets. }
function GenMakeSlotWord(i: Integer): Integer;
begin
  Result := AllocNode(AN_DEREF);
  ASTLeft[Result] := GenMakeSlotAddr(i);
  ASTTk[Result] := Ord(tyPointer);
end;

{ Is sym `i` a VARIANT VALUE PARAMETER — one whose frame slot holds a POINTER to
  the 16 bytes rather than the bytes themselves?

  A Variant value parameter is passed BY REFERENCE and NEITHER `Syms[].IsRef`
  NOR `Params[].IsRef` records it: those fields carry the var/const SPELLING,
  and this is a plain value parameter that the ABI nevertheless passes as an
  address. Measured on a plain non-generator function: it spills exactly one
  word and calls through it, and the 16 bytes live at the address that word
  holds.

  Without this, such a param fell to the tyVariant arm below, which blob-copies
  SIXTEEN bytes into a slot that is EIGHT — running over the neighbouring frame
  slot. When the Variant was the FIRST declared parameter that neighbour was the
  hidden `self`, so the step function zeroed its own instance pointer and then
  dereferenced it (SIGSEGV); when it was not first, the neighbour was another
  parameter, silently clobbered to 0.
  bug-a-a-stackless-generator-with-a-variant-parameter-yields-nothing-on-native-and-a-wrong-value-on-wasm32

  NilPy's variant params are already `IsRef` (pyparser sets it explicitly) and
  carry a heap cell, so they take the by-ref arm and never reach this test. }
function SLVariantByRefParam(i: Integer): Boolean;
begin
  Result := (Syms[i].Kind = skParam) and (Syms[i].TypeKind = tyVariant) and
            (not Syms[i].IsRef);
end;

{ Build a sequence of SlSet(self, slotOff, localValue) for every persistent slot
  allocated so far — called at each yield to checkpoint live locals. A by-ref
  param saves its POINTER WORD via the raw slot read; a record local blob-copies
  its bytes (SlBlob). }
function SLSaveLocals(selfSym: Integer): Integer;
var i, head, tail, stmt: Integer;
begin
  head := -1; tail := -1;
  for i := CurGenScopeBase to SymCount - 1 do
    if SymGenSlot[i] >= 0 then
    begin
      if Syms[i].IsRef or SLVariantByRefParam(i) or
         (Syms[i].TypeKind = tyString) or
         (Syms[i].TypeKind = tyAnsiString) then
        { by-ref param: the caller ADDRESS. Managed string: the handle. A
          Variant VALUE param: also an address, though nothing marks it IsRef.
          Either way ONE raw word, moved without touching a reference count. }
        stmt := GenSlSetStmt(selfSym, SL_OFF_SLOTS + 8 * SymGenSlot[i],
                             GenMakeSlotWord(i))
      else if Syms[i].TypeKind = tyVariant then
        stmt := GenMakeCall6(FindProc('SlBlob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(16), -1, -1)
      else if TypeIsPromoInt(Syms[i].TypeKind) then
        { {tag, payload}: blob-copy the whole pair. Persisting only the payload
          dropped the tier and a heap-tier value came back as its inline bits. }
        stmt := GenMakeCall6(FindProc('SlBlob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(TypeSlotSize(Syms[i].TypeKind)), -1, -1)
      else if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray then
        stmt := GenMakeCall6(FindProc('SlBlob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(RecSize(Syms[i].RecName)), -1, -1)
      else if SLFloatSlotBytes(Syms[i].TypeKind) > 0 then
        { bitwise, at the float's own width -- see SLFloatSlotBytes }
        stmt := GenMakeCall6(FindProc('SlBlob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(SLFloatSlotBytes(Syms[i].TypeKind)), -1, -1)
      else
        stmt := GenSlSetStmt(selfSym, SL_OFF_SLOTS + 8 * SymGenSlot[i],
                             GenMakeIdent(i, Syms[i].TypeKind));
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
    end;
  Result := head;
end;

{ Build assignments restoring every persistent slot into its local at step entry.
  By-ref params get the pointer word written RAW into their slot (a plain assign
  to an IsRef sym would store through the — at this point garbage — pointer);
  record locals blob-copy back (SlUnblob). }
function SLRestoreLocals(selfSym: Integer): Integer;
var i, head, tail, stmt: Integer;
begin
  head := -1; tail := -1;
  for i := CurGenScopeBase to SymCount - 1 do
    if SymGenSlot[i] >= 0 then
    begin
      if Syms[i].IsRef or SLVariantByRefParam(i) or
         (Syms[i].TypeKind = tyString) or
         (Syms[i].TypeKind = tyAnsiString) then
        stmt := GenMakeAssign(GenMakeSlotWord(i),
                              GenSlGet(selfSym, SL_OFF_SLOTS + 8 * SymGenSlot[i]))
      else if Syms[i].TypeKind = tyVariant then
        stmt := GenMakeCall6(FindProc('SlUnblob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(16), -1, -1)
      else if TypeIsPromoInt(Syms[i].TypeKind) then
        stmt := GenMakeCall6(FindProc('SlUnblob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(TypeSlotSize(Syms[i].TypeKind)), -1, -1)
      else if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray then
        stmt := GenMakeCall6(FindProc('SlUnblob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(RecSize(Syms[i].RecName)), -1, -1)
      else if SLFloatSlotBytes(Syms[i].TypeKind) > 0 then
        stmt := GenMakeCall6(FindProc('SlUnblob'), tyInt64,
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(SL_OFF_SLOTS + 8 * SymGenSlot[i]),
                  GenMakeSlotAddr(i),
                  GenMakeIntLit(SLFloatSlotBytes(Syms[i].TypeKind)), -1, -1)
      else
        stmt := GenMakeAssign(GenMakeIdent(i, Syms[i].TypeKind),
                              GenSlGet(selfSym, SL_OFF_SLOTS + 8 * SymGenSlot[i]));
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
    end;
  Result := head;
end;

{ Release the managed LOCALS a generator still holds when it runs to
  EXHAUSTION. The step epilogue skips every persistent slot on purpose -- it is
  shared by every yield-return, where the locals are the live state -- so on the
  one return that really ends the generator nothing released them, and each
  instance leaked what its locals held (one block per generator with a class
  local, measured). Emitted on the fall-off path only, before the done flag, as
  a PXXObjRelease call (the epilogue's own SXR_OBJ action) and a nil store, as
  AST, so every target gets it with no new backend code. The slot copy is
  left stale on purpose -- after done nothing reads it and SlFree releases no
  slot. An EARLY teardown (a `break` out of the for-in, a dropped cursor) never
  reaches this path; that half needs the per-proc slot map
  bug-nilpy-a-generator-instance-leaks-its-locals-and-argument-cells describes. }
{ The generator proc index out of a `$slgen.<gpi>.<seq>` local's name, -1 when
  it does not parse. }
function SLForInInstProc(const nm: AnsiString): Integer;
var k: Integer;
begin
  Result := 0;
  k := 8;
  if (k > Length(nm)) or not (nm[k] in ['0'..'9']) then begin Result := -1; Exit; end;
  while (k <= Length(nm)) and (nm[k] in ['0'..'9']) do
  begin
    Result := Result * 10 + (Ord(nm[k]) - Ord('0'));
    Inc(k);
  end;
end;

function SLCloseInner(i: Integer): Integer;
{ `if inst <> nil then close and free it`, for the instance local of an inner
  for-in; -1 when i is not one. }
var gpiN, ifN, pairN, lit: Integer;
begin
  Result := -1;
  gpiN := SLForInInstProc(Syms[i].Name);
  if (gpiN < 0) or (gpiN >= ProcCount) then Exit;
  ifN := AllocNode(AN_IF);
  lit := AllocNode(AN_INT_LIT); ASTIVal[lit] := 0; ASTTk[lit] := Ord(tyPointer);
  ASTLeft[ifN] := GenMakeCmp(Ord(tkNeq), GenMakeIdent(i, tyPointer), lit);
  pairN := AllocNode(AN_PAIR);
  ASTLeft[pairN] := GenSlCloseAndFree(i, gpiN);
  ASTRight[pairN] := -1;
  ASTRight[ifN] := pairN;
  Result := GenMakeSeq(ifN, -1);
end;

function SLReleaseLocalsAtDone: Integer;
var i, head, tail, stmt, lit, a1, a2, a3, relProc, varClr, strDec, act: Integer;
    cellFree, k: Integer;
begin
  head := -1; tail := -1;
  relProc := FindProc('PXXObjRelease');
  if relProc < 0 then begin Result := -1; Exit; end;
  varClr := FindProc('PXXVarClear');
  strDec := FindProc('PXXStrDecRef');
  { A NilPy variant PARAMETER's slot holds the heap cell the caller made for
    the argument (GenMakeVariantArgCell / PyGenValueArgCell), and nothing else
    ever frees it: one 16-byte cell per generator call, plus whatever it still
    held. The generator owns it, so its done/close path releases it. }
  cellFree := FindProc('pycell_free_at');
  if (cellFree >= 0) and (CurProc >= 0) and ProcIsGenerator[CurProc] then
    for k := 1 to Procs[CurProc].ParamCount - 1 do
    begin
      if not PyGenArgNeedsCell(CurProc, k) then Continue;
      i := Procs[CurProc].Params[k].SymIdx;
      if (i < 0) or (i >= SymCount) or (SymGenSlot[i] < 0) then Continue;
      stmt := GenMakeCall6(cellFree, tyPointer, GenMakeSlotAddr(i), -1, -1, -1, -1, -1);
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
    end;
  { ...and a CLASS- or STRING-typed parameter's value, retained when it was seeded
    (GenSeedArg). The frame copy was just restored from the slot. }
  if PyExprMode and (CurProc >= 0) and ProcIsGenerator[CurProc] then
    for k := 1 to Procs[CurProc].ParamCount - 1 do
    begin
      if Procs[CurProc].Params[k].IsRef then Continue;
      i := Procs[CurProc].Params[k].SymIdx;
      if (i < 0) or (i >= SymCount) or (SymGenSlot[i] < 0) then Continue;
      if ParamStoredKind(CurProc, k) = tyClass then
        stmt := GenMakeCall6(relProc, tyPointer, GenMakeIdent(i, tyPointer), -1, -1, -1, -1, -1)
      else if (ParamStoredKind(CurProc, k) = tyAnsiString) and (strDec >= 0) then
        stmt := GenMakeCall6(strDec, tyPointer, GenMakeSlotWord(i), -1, -1, -1, -1, -1)
      else Continue;
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
    end;
  for i := CurGenScopeBase to SymCount - 1 do
  begin
    if SymGenSlot[i] < 0 then Continue;
    if Syms[i].Kind <> skLocal then Continue;
    if Syms[i].IsRef or Syms[i].IsArray then Continue;
    { An INNER for-in's instance, still live because this generator is being
      closed in the middle of that loop (its own teardown was never reached).
      Close and free it too, guarded by nil: after the inner loop ended
      normally, its teardown already freed it and nil'ed the local. Found by
      its name -- see the AllocVar in ParseForInGeneratorAST. }
    if (Syms[i].TypeKind = tyPointer) and (Copy(Syms[i].Name, 1, 7) = '$slgen.') then
    begin
      stmt := SLCloseInner(i);
      if stmt >= 0 then
      begin
        if head < 0 then begin head := stmt; tail := head; end
        else begin ASTRight[tail] := stmt; tail := ASTRight[tail]; end;
      end;
      Continue;
    end;
    act := ScopeExitReleaseAction(i, a1, a2, a3);
    { A VARIANT local too -- the epilogue's SXR_VAR, PXXVarClear through the
      local's own slot, which also leaves it empty. A NilPy `for p in items`
      inside a generator types `p` as a variant, so the last element it held
      outlived every instance that ran to the end: one object per generator,
      measured 2026-10-02 (`for p in items: yield p` over a list of
      instances, census live +1 per pass; `yield p.v` the same). The slot copy
      is a raw blob of the same 16 bytes (SLRestoreLocals' SlUnblob) and
      SlFree releases no slot, so this is the one release. }
    if (act = SXR_VAR) and (varClr >= 0) then
    begin
      stmt := GenMakeCall6(varClr, tyPointer, GenMakeSlotAddr(i), -1, -1, -1, -1, -1);
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
      Continue;
    end;
    { ...and a STRING local, the epilogue's SXR_STR: PXXStrDecRef on the slot
      VALUE, then nil. The restore copies the handle word raw
      (SLRestoreLocals), so this is again the one release. `acc = acc + s`
      in a generator leaked its last string per instance, run to the end or
      not. }
    if (act = SXR_STR) and (strDec >= 0) then
    begin
      stmt := GenMakeCall6(strDec, tyPointer, GenMakeSlotWord(i), -1, -1, -1, -1, -1);
      if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
      else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
      lit := AllocNode(AN_INT_LIT); ASTIVal[lit] := 0; ASTTk[lit] := Ord(tyPointer);
      stmt := GenMakeAssign(GenMakeSlotWord(i), lit);
      ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail];
      Continue;
    end;
    if act <> SXR_OBJ then Continue;
    { the epilogue's own SXR_OBJ release, then nil so nothing else can
      reach the freed object -- a class-typed assignment does not release
      here, the NilPy store emits its own retain/release }
    stmt := GenMakeCall6(relProc, tyPointer, GenMakeIdent(i, tyPointer), -1, -1, -1, -1, -1);
    if head < 0 then begin head := GenMakeSeq(stmt, -1); tail := head; end
    else begin ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail]; end;
    lit := AllocNode(AN_INT_LIT); ASTIVal[lit] := 0; ASTTk[lit] := Ord(tyPointer);
    stmt := GenMakeAssign(GenMakeIdent(i, Syms[i].TypeKind), lit);
    ASTRight[tail] := GenMakeSeq(stmt, -1); tail := ASTRight[tail];
  end;
  Result := head;
end;

function SLNewSlotVar(tk: TTypeKind): Integer;
begin
  Result := AllocVar('', tk);
  SymGenSlot[Result] := CurGenSlotNext;
  Inc(CurGenSlotNext);
end;

function SLLower(node, selfSym, retSym: Integer): Integer; forward;

{ ---- a Nil Python `try` with a yield in it ----

  The step function re-enters a generator by a jump, and nothing may jump into a
  protected region. So such a try is not kept: every piece of its body that has
  no yield runs in a small try of its own, which stores what it caught in the
  region's PEND and goes to the region's label H. There the handlers run, in one
  native try around a re-raise of PEND, or the finally suite does.

  A return, break or continue that leaves the region goes through the finally
  suites on its way: it is a number in JC, and H's tail jumps on.

  The outermost region is a ROOT, where an exception nothing caught leaves the
  step function: the generator is finished then.

  Closing a suspended generator raises GeneratorExit at the yield it stands at
  (SLRkSym says which one), when that yield is in a region. }
const
  SL_CTX_EXCEPT  = 0;
  SL_CTX_FINALLY = 1;
  SL_CTX_ROOT    = 2;
  SL_CTX_MAX     = 64;
  SL_JUMP_MAX    = 16;
var
  SLCtxN: Integer = 0;
  SLYieldLbl: Integer = -1;   { where every yield of a Python generator saves the locals and leaves the step }
  SLRootLbl: Integer = -1;    { where an exception goes that no try takes; one for all of them, }
  SLRootPend: Integer = -1;   { and the variable it is in }
  SLHandSym: Integer = -1;    { the pend of the except suite being lowered: pylib is told at its start,
                                around each yield, and at the labels where one is left }
  SLHBase: Integer = -1;      { what the caller of this step handles, }
  SLHOver: Integer = -1;      { the __pxxExceptObject of then, }
  SLHCls: Integer = -1;       { and its class }
  SLCtxKind, SLCtxLbl, SLCtxPend, SLCtxJc, SLCtxJumpN: array[0..SL_CTX_MAX - 1] of Integer;
  SLCtxJump: array[0..SL_CTX_MAX * SL_JUMP_MAX - 1] of Integer;
  SLLblDepth: array of Integer;          { by label: SLCtxN where its loop stands }
  SLCloseLbl: array of Integer;          { by state: where a close resumes, or -1 }
  SLRkSym: Integer = -1;                 { the state to close at, 0 for none }
  SLClosSym: Integer = -1;               { this step is a close }
  SLDoneLbl: Integer = -1;
  SLSaveN: Integer = 0;                  { the saves to fill in, see SLSaveLater }
  SLSaveAt: array of Integer;

function SLSaveLater: Integer;
{ SLSaveLocals, filled in when every slot is known: a loop comes back to a yield
  with values in the slots of a try that stands further down. }
begin
  Result := GenMakeSeq(-1, -1);
  if SLSaveN > High(SLSaveAt) then SetLength(SLSaveAt, SLSaveN + 64);
  SLSaveAt[SLSaveN] := Result;
  Inc(SLSaveN);
end;

function SLHoldsManaged: Boolean;
var i: Integer;
begin
  Result := True;
  for i := CurGenScopeBase to SymCount - 1 do
    if (SymGenSlot[i] >= 0) and not Syms[i].IsRef and not SLVariantByRefParam(i) and
       ((Syms[i].TypeKind in [tyVariant, tyAnsiString, tyClass, tyRecord]) or
        TypeIsPromoInt(Syms[i].TypeKind)) then Exit;
  Result := False;
end;

procedure SLNoteLabel(lbl: Integer);
begin
  if lbl > High(SLLblDepth) then SetLength(SLLblDepth, lbl + 64);
  SLLblDepth[lbl] := SLCtxN;
end;

function SLHasJump(node: Integer): Boolean;
{ A jump that leaves node, or may: the loops that keep their own break hold
  none of these. }
begin
  Result := False;
  if node < 0 then Exit;
  if (ASTKind[node] = AN_GOTO) and (ASTSOffset[node] < 0) then begin Result := True; Exit; end;
  Result := SLHasJump(ASTChildLeft(node)) or SLHasJump(ASTChildRight(node));
end;

function SLHasTry(node: Integer; withYield: Boolean): Boolean;
{ Is there a try in node with a yield, or with a jump, in it? }
begin
  Result := False;
  if node < 0 then Exit;
  if (ASTKind[node] = AN_TRY_EXCEPT) or (ASTKind[node] = AN_TRY_FINALLY) then
  begin
    if withYield then Result := SLHasYield(node) else Result := SLHasJump(node);
    if Result then Exit;
  end;
  Result := SLHasTry(ASTChildLeft(node), withYield) or SLHasTry(ASTChildRight(node), withYield);
end;

function SLMustFlat(node: Integer): Boolean;
begin
  Result := SLHasYield(node);
  if (not Result) and PyExprMode and SLHasJump(node) then
    Result := (SLCtxN > 0) or SLHasTry(node, False);
end;

function SLNilLit: Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := 0;
  ASTTk[Result] := Ord(tyPointer);
end;

function SLSetNone(sym: Integer): Integer;
{ sym = None: releases what it held }
var z: Integer;
begin
  z := AllocNode(AN_INT_LIT);
  ASTIVal[z] := 0;
  ASTTk[z] := Ord(tyInteger);
  Result := GenMakeAssign(GenMakeIdent(sym, tyClass), z);
end;

function SLSetInt(sym, v: Integer): Integer;
begin
  Result := GenMakeAssign(GenMakeIdent(sym, tyInt64), GenMakeIntLit(v));
end;

function SLProt(stmt: Integer): Integer;
{ stmt, with what it raises sent to the region it stands in. }
var t, h, c: Integer;
begin
  Result := stmt;
  if (SLCtxN = 0) or (stmt < 0) then Exit;
  c := SLCtxN - 1;
  h := AllocNode(AN_EXC_HANDLER);
  ASTIVal[h] := -1;
  ASTSOffset[h] := SLCtxPend[c];
  ASTLeft[h] := GenMakeSeq(-1, -1);
  ASTRight[h] := -1;
  t := AllocNode(AN_TRY_EXCEPT);
  ASTIVal[t] := AST_TRY_OF_SL;
  ASTLeft[t] := GenMakeSeq(stmt, -1);    { a bare call here would be a value nobody reads, and dropped }
  ASTRight[t] := h;
  Result := GenMakeSeq(t, GenMakeSeq(
              GenMakeIfGoto(GenMakeCmp(Ord(tkNeq), GenMakeIdent(SLCtxPend[c], tyPointer), SLNilLit),
                            SLCtxLbl[c]), -1));
end;

function SLRaise(sym: Integer): Integer;
begin
  Result := AllocNode(AN_RAISE);
  ASTLeft[Result] := GenMakeIdent(sym, tyClass);
end;

function SLCallVoid(const nm: AnsiString): Integer;
begin
  if FindProc(nm) < 0 then Error('Nil Python: pylib (' + nm + ') not loaded');
  Result := GenMakeCall6(FindProc(nm), tyPointer, -1, -1, -1, -1, -1, -1);
end;

function SLHandles(sym: Integer): Integer;
{ the run time learns which exception is being handled, sym < 0: none here }
var a: Integer;
begin
  if SLHBase < 0 then begin Result := GenMakeSeq(-1, -1); Exit; end;
  if sym < 0 then a := SLNilLit else a := GenMakeIdent(sym, tyPointer);
  Result := GenMakeCall6(FindProc('pygen_handles'), tyPointer, a, GenMakeIdent(SLHBase, tyPointer),
              GenMakeIdent(SLHOver, tyPointer), GenMakeIdent(SLHCls, tyInt64), -1, -1);
end;

procedure SLPush(kind: Integer);
var c, r: Integer;
begin
  if SLCtxN >= SL_CTX_MAX then Error('Nil Python: try statements nested too deep in a generator');
  c := SLCtxN;
  SLCtxKind[c] := kind;
  SLCtxLbl[c] := NewSyntheticLabel;
  SLCtxPend[c] := SLNewSlotVar(tyClass);
  r := FindUClass('BaseException');
  if r < 0 then Error('Nil Python: pylib (BaseException) not loaded');
  Syms[SLCtxPend[c]].RecName := REC_UCLASS_BASE + r;
  SymSyncTypeRef(SLCtxPend[c]);
  SLCtxJumpN[c] := 0;
  SLCtxJc[c] := -1;
  if kind = SL_CTX_FINALLY then SLCtxJc[c] := SLNewSlotVar(tyInt64);
  Inc(SLCtxN);
end;

function SLJump(lbl: Integer): Integer;
{ goto lbl, through the finally suites between here and there. }
var c, j: Integer;
begin
  c := SLCtxN - 1;
  while (c >= SLLblDepth[lbl]) and (SLCtxKind[c] <> SL_CTX_FINALLY) do Dec(c);
  if c < SLLblDepth[lbl] then
  begin
    Result := GenMakeGoto(lbl);
    Exit;
  end;
  j := 0;
  while (j < SLCtxJumpN[c]) and (SLCtxJump[c * SL_JUMP_MAX + j] <> lbl) do Inc(j);
  if j = SLCtxJumpN[c] then
  begin
    if j >= SL_JUMP_MAX then Error('Nil Python: too many ways out of a try in a generator');
    SLCtxJump[c * SL_JUMP_MAX + j] := lbl;
    Inc(SLCtxJumpN[c]);
  end;
  Result := GenMakeSeq(SLSetInt(SLCtxJc[c], j + 1), GenMakeSeq(GenMakeGoto(SLCtxLbl[c]), -1));
end;

procedure SLNameReraise(node, pend: Integer);
{ A bare `raise` in a handler suite, which no longer runs in the handler. }
var h: Integer;
begin
  if node < 0 then Exit;
  if (ASTKind[node] = AN_RAISE) and (ASTLeft[node] < 0) then
  begin
    ASTLeft[node] := GenMakeIdent(pend, tyClass);
    Exit;
  end;
  if ASTKind[node] = AN_TRY_EXCEPT then
  begin
    SLNameReraise(ASTLeft[node], pend);      { its handlers have their own }
    Exit;
  end;
  h := ASTChildLeft(node);
  SLNameReraise(h, pend);
  SLNameReraise(ASTChildRight(node), pend);
end;

procedure SLFindInner(node: Integer; var insts: array of Integer; var n: Integer);
var i, sym: Integer;
begin
  if node < 0 then Exit;
  if (ASTKind[node] = AN_IDENT) and (ASTTk[node] = Ord(tyPointer)) then
  begin
    sym := ASTIVal[node];
    if (sym >= CurGenScopeBase) and (sym < SymCount) and
       (Copy(Syms[sym].Name, 1, 7) = '$slgen.') then
    begin
      for i := 0 to n - 1 do
        if insts[i] = sym then Exit;
      if n > High(insts) then Error('Nil Python: too many generator loops in a try');
      insts[n] := sym;
      Inc(n);
    end;
    Exit;
  end;
  SLFindInner(ASTChildLeft(node), insts, n);
  SLFindInner(ASTChildRight(node), insts, n);
end;

function SLCloseLoops(body: Integer): Integer;
{ An exception or a jump that left `for x in gen():` in body closes that
  generator before the handlers and the finally suite run. }
var insts: array[0..31] of Integer; n, i: Integer;
begin
  Result := -1;
  n := 0;
  SLFindInner(body, insts, n);
  for i := n - 1 downto 0 do
    Result := chainSeq(Result, GenMakeSeq(SLProt(SLCloseInner(insts[i])), -1));
end;

function SLLowerTryExcept(node, selfSym, retSym: Integer): Integer;
var c, pend, hLbl, endLbl, nextLbl, hf, h, n, act, last, t, body, i, loops, outer: Integer;
    acts: array[0..63] of Integer;
begin
  SLPush(SL_CTX_EXCEPT);
  c := SLCtxN - 1;
  pend := SLCtxPend[c]; hLbl := SLCtxLbl[c];
  endLbl := NewSyntheticLabel;
  body := SLLower(ASTLeft[node], selfSym, retSym);
  Dec(SLCtxN);
  loops := SLCloseLoops(ASTLeft[node]);
  hf := AllocVar('', tyInt64);
  { which handler takes it; the classes of one `except (A, B)` share a suite }
  n := 0; last := -2;
  h := ASTRight[node];
  while h >= 0 do
  begin
    act := ASTLeft[h];
    if (act <> last) or (n = 0) then
    begin
      if n > 63 then Error('Nil Python: too many handlers on a try in a generator');
      acts[n] := act; last := act;
      Inc(n);
    end;
    ASTLeft[h] := GenMakeSeq(SLSetInt(hf, n), -1);
    h := ASTRight[h];
  end;
  t := AllocNode(AN_TRY_EXCEPT);
  ASTIVal[t] := AST_TRY_OF_SL;
  ASTLeft[t] := SLRaise(pend);
  ASTRight[t] := ASTRight[node];
  Result := GenMakeSeq(SLSetNone(pend),
            chainSeq(GenMakeSeq(body, -1),
            GenMakeSeq(GenMakeGoto(endLbl),
            GenMakeSeq(GenMakeLabel(hLbl),
            chainSeq(loops,
            GenMakeSeq(SLSetInt(hf, 0),
            GenMakeSeq(SLProt(t), -1)))))));
  for i := 0 to n - 1 do
  begin
    nextLbl := NewSyntheticLabel;
    SLNameReraise(acts[i], pend);
    outer := SLHandSym;
    SLHandSym := pend;
    act := SLLower(acts[i], selfSym, retSym);
    SLHandSym := outer;
    Result := chainSeq(Result,
              GenMakeSeq(GenMakeIfGoto(GenMakeCmp(Ord(tkNeq), GenMakeIdent(hf, tyInt64),
                                                  GenMakeIntLit(i + 1)), nextLbl),
              GenMakeSeq(SLHandles(pend),
              GenMakeSeq(act,
              GenMakeSeq(SLHandles(outer),
              GenMakeSeq(GenMakeGoto(endLbl),
              GenMakeSeq(GenMakeLabel(nextLbl), -1)))))));
  end;
  Result := chainSeq(Result, GenMakeSeq(GenMakeLabel(endLbl), -1));
end;

function SLLowerTryFinally(node, selfSym, retSym: Integer): Integer;
var c, pend, jc, hLbl, nextLbl, body, i, jn, loops: Integer;
    jumps: array[0..SL_JUMP_MAX - 1] of Integer;
begin
  SLPush(SL_CTX_FINALLY);
  c := SLCtxN - 1;
  pend := SLCtxPend[c]; hLbl := SLCtxLbl[c]; jc := SLCtxJc[c];
  body := SLLower(ASTLeft[node], selfSym, retSym);
  jn := SLCtxJumpN[c];
  for i := 0 to jn - 1 do jumps[i] := SLCtxJump[c * SL_JUMP_MAX + i];
  Dec(SLCtxN);
  loops := SLCloseLoops(ASTLeft[node]);
  Result := GenMakeSeq(SLSetNone(pend),
            GenMakeSeq(SLSetInt(jc, 0),
            chainSeq(GenMakeSeq(body, -1),
            GenMakeSeq(GenMakeLabel(hLbl),
            GenMakeSeq(SLHandles(SLHandSym),
            chainSeq(loops,
            GenMakeSeq(SLLower(ASTRight[node], selfSym, retSym), -1)))))));
  nextLbl := NewSyntheticLabel;
  Result := chainSeq(Result,
            GenMakeSeq(GenMakeIfGoto(GenMakeCmp(Ord(tkEq), GenMakeIdent(pend, tyPointer), SLNilLit), nextLbl),
            GenMakeSeq(SLProt(SLRaise(pend)),
            GenMakeSeq(GenMakeLabel(nextLbl), -1))));
  for i := 0 to jn - 1 do
  begin
    nextLbl := NewSyntheticLabel;
    Result := chainSeq(Result,
              GenMakeSeq(GenMakeIfGoto(GenMakeCmp(Ord(tkNeq), GenMakeIdent(jc, tyInt64),
                                                  GenMakeIntLit(i + 1)), nextLbl),
              GenMakeSeq(SLJump(jumps[i]),
              GenMakeSeq(GenMakeLabel(nextLbl), -1))));
  end;
end;

function SLLowerTry(node, selfSym, retSym: Integer): Integer;
var root: Boolean; pend: Integer;
begin
  root := SLCtxN = 0;
  if root then
  begin
    SLPush(SL_CTX_ROOT);
    { no root stands in another }
    if SLRootLbl < 0 then begin SLRootLbl := SLCtxLbl[0]; SLRootPend := SLCtxPend[0]; end;
    SLCtxLbl[0] := SLRootLbl;
    SLCtxPend[0] := SLRootPend;
  end;
  pend := SLCtxPend[SLCtxN - 1];
  if ASTKind[node] = AN_TRY_EXCEPT then Result := SLLowerTryExcept(node, selfSym, retSym)
  else Result := SLLowerTryFinally(node, selfSym, retSym);
  if not root then Exit;
  Dec(SLCtxN);
  Result := GenMakeSeq(SLSetNone(pend), Result);
end;

function SLTail(selfSym, retSym: Integer): Integer;
{ What stands once behind the body of a Python generator: the ways out of it. }
var pexit, overLbl, h: Integer;
begin
  overLbl := NewSyntheticLabel;
  Result := GenMakeSeq(GenMakeGoto(overLbl), -1);
  if SLRootLbl >= 0 then
  begin
    h := GenMakeSeq(GenMakeLabel(SLRootLbl),
         GenMakeSeq(SLHandles(-1), -1));
    if SLRkSym >= 0 then
    begin
      { a close ends here, unless a finally suite raised something of its own }
      pexit := GenMakeCall6(FindProc('pygen_is_exit'), tyInt64,
                 GenMakeIdent(SLRootPend, tyClass), GenMakeIdent(SLClosSym, tyInt64), -1, -1, -1, -1);
      h := chainSeq(h,
           GenMakeSeq(GenMakeIfGoto(GenMakeCmp(Ord(tkNeq), pexit, GenMakeIntLit(0)), SLDoneLbl),
           GenMakeSeq(SLSetInt(SLRkSym, 0), -1)));
    end;
    { nothing in the generator caught it: it is finished, and what it holds is
      released when it is closed }
    Result := chainSeq(Result, chainSeq(h,
              chainSeq(SLSaveLocals(selfSym),
              GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_STATE, GenMakeIntLit(SL_STATE_CLOSE)),
              GenMakeSeq(SLRaise(SLRootPend), -1)))));
  end;
  Result := chainSeq(Result,
            GenMakeSeq(GenMakeLabel(SLYieldLbl),
            chainSeq(SLSaveLocals(selfSym),
            GenMakeSeq(GenMakeAssign(GenMakeIdent(retSym, tyBoolean), GenMakeBoolLit(1)),
            GenMakeSeq(GenMakeLabel(overLbl), -1)))));
end;

function SLCond(var cond: Integer): Integer;
{ In a region a condition is worked out first, protected. }
var t: Integer;
begin
  Result := -1;
  if SLCtxN = 0 then Exit;
  t := AllocVar('', tyBoolean);
  Result := GenMakeSeq(SLProt(GenMakeAssign(GenMakeIdent(t, tyBoolean), cond)), -1);
  cond := GenMakeIdent(t, tyBoolean);
end;

{ yield E -> current:=E; state:=k; save locals; Result:=True; Exit; Lk:
  Record element: E is always an lvalue here (a record call result was already
  materialised into a hidden temp at the yield parse site, pasparser_*.inc ~8690) —
  blob-copy its bytes into the instance CURRENT region and publish the region's
  address in the CURRENT word. }
function SLLowerYield(node, selfSym, retSym: Integer): Integer;
var k, resumeLbl, setCur, setState, saveSeq, setRes, exitNode, elemT, closeLbl, overLbl: Integer;
begin
  k := CurGenStateCtr; Inc(CurGenStateCtr);
  if k >= MAX_GEN_STATES then Error('stackless generator: too many yields');
  resumeLbl := NewSyntheticLabel;
  GenStateLabelIdx[k] := resumeLbl;

  if CurGenElemIsVariant then
  begin
    { variant element: assign into the instance region (ARC-correct), then
      publish the region's address in the CURRENT word. }
    setCur := GenMakeAssign(GenMakeVariantAt(selfSym, CurGenElemOff), ASTLeft[node]);
    setCur := GenMakeSeq(setCur,
              GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_CURRENT,
                GenMakeArith(Ord(tkPlus),
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(CurGenElemOff))), -1));
  end
  else if CurGenElemOff >= 0 then
  begin
    setCur := GenMakeCall6(FindProc('SlBlob'), tyInt64,
                GenMakeIdent(selfSym, tyPointer),
                GenMakeIntLit(CurGenElemOff),
                GenMakeAddrOf(ASTLeft[node]),
                GenMakeIntLit(RecSize(CurGenElemRecId)), -1, -1);
    setCur := GenMakeSeq(setCur,
              GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_CURRENT,
                GenMakeArith(Ord(tkPlus),
                  GenMakeIdent(selfSym, tyPointer),
                  GenMakeIntLit(CurGenElemOff))), -1));
  end
  else if CurGenElemFloatBytes > 0 then
  begin
    { A FLOAT element rides the CURRENT word bitwise, for the reason
      SLFloatSlotBytes gives: SlSet's Int64 conversion is numeric, so `yield d`
      of 2.5 reached the loop variable as 4612811918334230528.0. The temp both
      converts the yielded expression to the element kind and gives the blob an
      address. The for-in consumer unblobs it (ParseForInGeneratorAST). }
    elemT := AllocVar('', CurGenElemFloatTk);
    setCur := GenMakeSeq(GenMakeAssign(GenMakeIdent(elemT, CurGenElemFloatTk), ASTLeft[node]),
              GenMakeSeq(GenMakeCall6(FindProc('SlBlob'), tyInt64,
                GenMakeIdent(selfSym, tyPointer), GenMakeIntLit(SL_OFF_CURRENT),
                GenMakeSlotAddr(elemT),
                GenMakeIntLit(CurGenElemFloatBytes), -1, -1), -1));
  end
  else
    setCur := GenSlSetStmt(selfSym, SL_OFF_CURRENT, ASTLeft[node]);
  if SLRkSym >= 0 then
  begin
    { which yield a close is to raise at; offset 32 tells pylib's throw() that
      this generator takes a thrown exception }
    if SLCtxN > 0 then closeLbl := k else closeLbl := 0;
    setCur := GenMakeSeq(SLProt(setCur),
              GenMakeSeq(SLSetInt(SLRkSym, closeLbl),
              GenMakeSeq(GenSlSetStmt(selfSym, 32, GenMakeIntLit(1)), -1)));
  end;
  setState := GenSlSetStmt(selfSym, SL_OFF_STATE, GenMakeIntLit(k));
  if PyExprMode then saveSeq := GenMakeSeq(GenMakeGoto(SLYieldLbl), -1)
  else saveSeq := SLSaveLocals(selfSym);
  if SLHandSym >= 0 then saveSeq := chainSeq(GenMakeSeq(SLHandles(-1), -1), saveSeq);
  setRes   := GenMakeAssign(GenMakeIdent(retSym, tyBoolean), GenMakeBoolLit(1));
  exitNode := AllocNode(AN_EXIT); ASTLeft[exitNode] := -1;

  if PyExprMode then
    Result := GenMakeSeq(setCur,
              GenMakeSeq(setState,
              chainSeq(saveSeq,
              GenMakeSeq(GenMakeLabel(resumeLbl), -1))))
  else
    Result := GenMakeSeq(setCur,
              GenMakeSeq(setState,
              chainSeq(saveSeq,
              GenMakeSeq(setRes,
              GenMakeSeq(exitNode,
              GenMakeSeq(GenMakeLabel(resumeLbl), -1))))));
  if SLRkSym < 0 then Exit;
  if SLCtxN = 0 then
    Result := chainSeq(Result, GenMakeSeq(
                GenSlSetStmt(selfSym, SL_OFF_STATE, GenMakeIntLit(SL_STATE_CLOSE)), -1));
  if SLHandSym >= 0 then Result := chainSeq(Result, GenMakeSeq(SLHandles(SLHandSym), -1));
  Result := chainSeq(Result, GenMakeSeq(SLProt(SLCallVoid('pygen_take_thrown')), -1));
  if k > High(SLCloseLbl) then SetLength(SLCloseLbl, k + 64);
  SLCloseLbl[k] := -1;
  if SLCtxN = 0 then Exit;
  closeLbl := NewSyntheticLabel;
  overLbl := NewSyntheticLabel;
  SLCloseLbl[k] := closeLbl;
  Result := chainSeq(Result,
            GenMakeSeq(GenMakeGoto(overLbl),
            GenMakeSeq(GenMakeLabel(closeLbl),
            GenMakeSeq(SLProt(SLCallVoid('pygen_raise_exit')),
            GenMakeSeq(GenMakeLabel(overLbl), -1)))));
end;

{ await Stmt -> Stmt; state:=k; save locals; Result:=True; Exit; Lk:
  The awaited statement runs for its side effects, then the coroutine suspends
  (returns True = "resume me"); the scheduler re-enters and dispatch jumps to Lk.
  Unlike yield there is no produced value, so no CURRENT store. }
function SLLowerAwait(node, selfSym, retSym: Integer): Integer;
var k, resumeLbl, setState, saveSeq, setRes, exitNode: Integer;
begin
  k := CurGenStateCtr; Inc(CurGenStateCtr);
  if k >= MAX_GEN_STATES then Error('stackless async: too many await points');
  resumeLbl := NewSyntheticLabel;
  GenStateLabelIdx[k] := resumeLbl;

  setState := GenSlSetStmt(selfSym, SL_OFF_STATE, GenMakeIntLit(k));
  saveSeq  := SLSaveLocals(selfSym);
  setRes   := GenMakeAssign(GenMakeIdent(retSym, tyBoolean), GenMakeBoolLit(1));
  exitNode := AllocNode(AN_EXIT); ASTLeft[exitNode] := -1;

  { ASTLeft[node] is the awaited statement (a possibly-void call). }
  Result := chainSeq(ASTLeft[node],
            GenMakeSeq(setState,
            chainSeq(saveSeq,
            GenMakeSeq(setRes,
            GenMakeSeq(exitNode,
            GenMakeSeq(GenMakeLabel(resumeLbl), -1))))));
end;

function SLLowerIf(node, selfSym, retSym: Integer): Integer;
var pairNode, cond, thenN, elseN, elseLbl, endLbl: Integer;
    test, thenLo, elseLo, pre: Integer;
begin
  pairNode := ASTRight[node];
  cond  := ASTLeft[node];
  pre := SLCond(cond);
  thenN := ASTLeft[pairNode];
  elseN := ASTRight[pairNode];
  elseLbl := NewSyntheticLabel;
  endLbl  := NewSyntheticLabel;
  { if (cond = false) goto elseLbl }
  test := GenMakeIfGoto(GenMakeCmp(Ord(tkEq), cond, GenMakeBoolLit(0)), elseLbl);
  thenLo := SLLower(thenN, selfSym, retSym);
  elseLo := SLLower(elseN, selfSym, retSym);
  Result := chainSeq(pre, GenMakeSeq(test,
            chainSeq(thenLo,
            GenMakeSeq(GenMakeGoto(endLbl),
            GenMakeSeq(GenMakeLabel(elseLbl),
            chainSeq(elseLo,
            GenMakeSeq(GenMakeLabel(endLbl), -1)))))));
end;

{ Rewrite break/continue belonging to a FLATTENED loop into gotos: the loop's
  own AN_WHILE/AN_FOR node is gone after flattening, so a verbatim (yield-free)
  subtree's break/continue would reach the normal IR path with no enclosing
  loop ("continue outside loop"). Descends the body but NOT into nested loop
  constructs — those own their break/continue (flattened nested loops rewrite
  for themselves when SLLowerFor/While recurses). }
procedure SLRewriteLoopJumps(node, contLbl, brkLbl: Integer);
begin
  if node < 0 then Exit;
  case ASTKind[node] of
    AN_FOR, AN_WHILE, AN_REPEAT: Exit;   { inner loop owns its break/continue }
    AN_BREAK:
      begin
        ASTKind[node] := AN_GOTO;
        ASTSOffset[node] := -1; ASTSLen[node] := 0;
        ASTIVal[node] := brkLbl;
      end;
    AN_CONTINUE:
      begin
        ASTKind[node] := AN_GOTO;
        ASTSOffset[node] := -1; ASTSLen[node] := 0;
        ASTIVal[node] := contLbl;
      end;
    else
      begin
        SLRewriteLoopJumps(ASTChildLeft(node), contLbl, brkLbl);
        SLRewriteLoopJumps(ASTChildRight(node), contLbl, brkLbl);
      end;
  end;
end;

{ Route a plain `return`/`exit` of the generator body to the fall-off tail, so
  it ends the generator by the one path that releases what the generator
  holds (SLReleaseLocalsAtDone) and marks it done. As an AN_EXIT it left the
  step function directly and leaked the locals and the last yielded value.
  NOT descended into a try block: a goto out of a protected region is not
  something this lowering promises, so a return there keeps its exit and gets
  SLRewriteReturnsInTry instead. }
procedure SLRewriteReturnsInTry(node, selfSym: Integer);
var ex: Integer;
begin
  if node < 0 then Exit;
  case ASTKind[node] of
    AN_EXIT:
      if ASTLeft[node] < 0 then
      begin
        { A return inside a try leaves the step function directly. The frame
          holds the live locals and the slots hold the values from the last
          yield, so a later close would release stale copies and miss the live
          ones. Save the locals and mark the state CLOSE: whichever runs next,
          a teardown's close or another step, takes the close path and
          releases what is in the slots. The node is rewritten in place
          because its parent is any statement position. }
        ex := AllocNode(AN_EXIT); ASTLeft[ex] := -1;
        ASTKind[node] := AN_SEQ;
        ASTSOffset[node] := -1; ASTSLen[node] := 0;
        ASTLeft[node] := chainSeq(SLSaveLocals(selfSym),
                         GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_STATE,
                                                 GenMakeIntLit(SL_STATE_CLOSE)), -1));
        ASTRight[node] := GenMakeSeq(ex, -1);
      end;
    else
      begin
        SLRewriteReturnsInTry(ASTChildLeft(node), selfSym);
        SLRewriteReturnsInTry(ASTChildRight(node), selfSym);
      end;
  end;
end;

procedure SLRewriteReturns(node, doneLbl, selfSym: Integer);
begin
  if node < 0 then Exit;
  case ASTKind[node] of
    AN_TRY_EXCEPT, AN_TRY_FINALLY:
      if PyExprMode then     { SLMustFlat takes such a try apart }
      begin
        SLRewriteReturns(ASTChildLeft(node), doneLbl, selfSym);
        SLRewriteReturns(ASTChildRight(node), doneLbl, selfSym);
      end
      else SLRewriteReturnsInTry(node, selfSym);
    AN_EXIT:
      if ASTLeft[node] < 0 then
      begin
        ASTKind[node] := AN_GOTO;
        ASTSOffset[node] := -1; ASTSLen[node] := 0;
        ASTIVal[node] := doneLbl;
      end;
    else
      begin
        SLRewriteReturns(ASTChildLeft(node), doneLbl, selfSym);
        SLRewriteReturns(ASTChildRight(node), doneLbl, selfSym);
      end;
  end;
end;

function SLLowerWhile(node, selfSym, retSym: Integer): Integer;
var hasTry: Boolean; cond, body, topLbl, endLbl, test, bodyLo, pre: Integer;
begin
  cond := ASTLeft[node];
  body := ASTRight[node];
  topLbl := NewSyntheticLabel;
  endLbl := NewSyntheticLabel;
  SLNoteLabel(topLbl); SLNoteLabel(endLbl);
  pre := SLCond(cond);
  test := GenMakeIfGoto(GenMakeCmp(Ord(tkEq), cond, GenMakeBoolLit(0)), endLbl);
  hasTry := SLHasTry(body, True) or SLHasTry(body, False);
  SLRewriteLoopJumps(body, topLbl, endLbl);
  bodyLo := SLLower(body, selfSym, retSym);
  Result := GenMakeSeq(GenMakeLabel(topLbl),
            chainSeq(pre,
            GenMakeSeq(test,
            chainSeq(bodyLo,
            GenMakeSeq(GenMakeGoto(topLbl),
            GenMakeSeq(GenMakeLabel(endLbl), -1))))));
  if hasTry then
  begin
    ASTRight[Result] := GenMakeSeq(SLHandles(SLHandSym), ASTRight[Result]);
    Result := chainSeq(Result, GenMakeSeq(SLHandles(SLHandSym), -1));
  end;
end;

function SLLowerFor(node, selfSym, retSym: Integer): Integer;
var hasTry: Boolean; pair1, pair2, forVarNode, varSym: Integer;
    initN, limitN, isDown, body: Integer;
    limSym, initSym, topLbl, endLbl, incLbl: Integer;
    setVar, setInit, setLim, test, bodyLo, incN, cmpOp: Integer;
    vTk: TTypeKind;
begin
  forVarNode := ASTLeft[node];
  varSym := ASTIVal[forVarNode];
  vTk := Syms[varSym].TypeKind;
  pair1 := ASTLeft[ASTRight[node]];      { (init, limit) }
  pair2 := ASTRight[ASTRight[node]];     { (isDown, body) }
  initN  := ASTLeft[pair1];
  limitN := ASTRight[pair1];
  isDown := ASTIVal[ASTLeft[pair2]];
  body   := ASTRight[pair2];

  limSym := SLNewSlotVar(tyInt64);       { evaluate limit once (persistent) }
  topLbl := NewSyntheticLabel;
  endLbl := NewSyntheticLabel;
  incLbl := NewSyntheticLabel;           { continue target: run the increment }
  SLNoteLabel(endLbl); SLNoteLabel(incLbl);

  { BOTH BOUNDS BEFORE THE CONTROL VARIABLE -- the same rule, and the same bug,
    as the AN_FOR arm in ir.inc. This sequenced setVar before setLim, so a limit
    mentioning the control variable read the value just assigned and a flattened
    `for n := 1 to n do yield n` ran ONE iteration where the plain form runs
    five. One language rule, two lowerings: fixing only the one the ticket named
    would have left the generator arm wrong, which is the double-case trap
    normalise-dont-special-case.md is about.

    The initial value goes through its own slot for the reason the IR arm needs
    a temp: assigning the control variable last must NOT move the initial
    expression's side effects after the limit's. Pascal's order is
    initial-then-final, and both are full statements here, so swapping the two
    assignments alone would swap their evaluation.
    bug-a-for-loop-limit-is-evaluated-after-the-control-variable-is-assigned }
  initSym := SLNewSlotVar(vTk);
  setInit := GenMakeAssign(GenMakeIdent(initSym, vTk), initN);
  setLim := GenMakeAssign(GenMakeIdent(limSym, tyInt64), limitN);
  setVar := GenMakeAssign(GenMakeIdent(varSym, vTk), GenMakeIdent(initSym, vTk));

  if isDown <> 0 then cmpOp := Ord(tkLt) else cmpOp := Ord(tkGt);
  { ascending: exit when var > limit; descending: exit when var < limit }
  test := GenMakeIfGoto(
            GenMakeCmp(cmpOp, GenMakeIdent(varSym, vTk), GenMakeIdent(limSym, tyInt64)),
            endLbl);

  hasTry := SLHasTry(body, True) or SLHasTry(body, False);
  SLRewriteLoopJumps(body, incLbl, endLbl);
  bodyLo := SLLower(body, selfSym, retSym);

  if isDown <> 0 then
    incN := GenMakeAssign(GenMakeIdent(varSym, vTk),
              GenMakeArith(Ord(tkMinus), GenMakeIdent(varSym, vTk), GenMakeIntLit(1)))
  else
    incN := GenMakeAssign(GenMakeIdent(varSym, vTk),
              GenMakeArith(Ord(tkPlus), GenMakeIdent(varSym, vTk), GenMakeIntLit(1)));

  setInit := SLProt(setInit);
  setLim := SLProt(setLim);
  Result := GenMakeSeq(setInit,
            GenMakeSeq(setLim,
            GenMakeSeq(setVar,
            GenMakeSeq(GenMakeLabel(topLbl),
            GenMakeSeq(test,
            chainSeq(bodyLo,
            GenMakeSeq(GenMakeLabel(incLbl),
            GenMakeSeq(SLHandles(SLHandSym),
            GenMakeSeq(incN,
            GenMakeSeq(GenMakeGoto(topLbl),
            GenMakeSeq(GenMakeLabel(endLbl), -1)))))))))));
  if hasTry then Result := chainSeq(Result, GenMakeSeq(SLHandles(SLHandSym), -1));
end;

{ case with a yield in a branch: flatten to the same test/goto shape the IR
  lowering (ir.inc AN_CASE) emits, but at the AST level so branch bodies can
  recurse through SLLower and split at their yields. The selector is evaluated
  ONCE into a plain (non-persistent) temp — it is only consulted by the label
  tests, which all run before the first suspension; a resume jumps straight to
  the label inside the chosen branch and never re-tests.
  See feature-stackless-generator-yield-in-case. }
function SLLowerCase(node, selfSym, retSym: Integer): Integer;
var selTmp, setSel, endLbl, branchSeq, branchPair, labelsHead, stmtNode: Integer;
    bodyLbl, nextLbl, skipLbl, labelNode, valNode, cv, hi: Integer;
    tests, piece: Integer;
begin
  selTmp := AllocVar('', tyInt64);
  setSel := GenMakeAssign(GenMakeIdent(selTmp, tyInt64), ASTLeft[node]);
  endLbl := NewSyntheticLabel;
  Result := GenMakeSeq(setSel, -1);

  branchSeq := ASTRight[node];
  while branchSeq <> -1 do
  begin
    branchPair := ASTLeft[branchSeq];
    labelsHead := ASTLeft[branchPair];
    stmtNode   := ASTRight[branchPair];
    if labelsHead = -1 then
    begin
      { else clause (parser builds it last): body runs when every prior test
        fell through; falls off into endLbl. }
      Result := chainSeq(Result, SLLower(stmtNode, selfSym, retSym));
    end
    else
    begin
      bodyLbl := NewSyntheticLabel;
      nextLbl := NewSyntheticLabel;
      tests := -1;
      labelNode := labelsHead;
      while labelNode <> -1 do
      begin
        valNode := ASTLeft[labelNode];
        if (ASTKind[valNode] = AN_STR_LIT) or
           ((ASTRight[valNode] <> -1) and (ASTKind[ASTRight[valNode]] = AN_STR_LIT)) then
          Error('stackless generator: case-of-string around a yield is not supported');
        cv := ASTIVal[valNode];
        if ASTRight[valNode] <> -1 then
        begin
          { range lo..hi: below lo -> skip both tests; else <= hi -> body }
          hi := ASTIVal[ASTRight[valNode]];
          skipLbl := NewSyntheticLabel;
          piece := GenMakeSeq(
            GenMakeIfGoto(GenMakeCmp(Ord(tkLt),
              GenMakeIdent(selTmp, tyInt64), GenMakeIntLit(cv)), skipLbl),
            GenMakeSeq(
              GenMakeIfGoto(GenMakeCmp(Ord(tkLe),
                GenMakeIdent(selTmp, tyInt64), GenMakeIntLit(hi)), bodyLbl),
              GenMakeSeq(GenMakeLabel(skipLbl), -1)));
        end
        else
          piece := GenMakeIfGoto(GenMakeCmp(Ord(tkEq),
            GenMakeIdent(selTmp, tyInt64), GenMakeIntLit(cv)), bodyLbl);
        tests := chainSeq(tests, piece);
        labelNode := ASTRight[labelNode];
      end;
      Result := chainSeq(Result,
                GenMakeSeq(tests,
                GenMakeSeq(GenMakeGoto(nextLbl),
                GenMakeSeq(GenMakeLabel(bodyLbl),
                chainSeq(SLLower(stmtNode, selfSym, retSym),
                GenMakeSeq(GenMakeGoto(endLbl),
                GenMakeSeq(GenMakeLabel(nextLbl), -1)))))));
    end;
    branchSeq := ASTRight[branchSeq];
  end;
  Result := chainSeq(Result, GenMakeSeq(GenMakeLabel(endLbl), -1));
end;

{ Lower one statement (recursively). Constructs WITHOUT a yield are emitted
  verbatim — they reference the restored stack locals like any code. Constructs
  that (transitively) contain a yield are flattened to goto/label form. }
function SLLower(node, selfSym, retSym: Integer): Integer;
begin
  if node < 0 then begin Result := -1; Exit; end;
  if (SLCtxN > 0) and not SLMustFlat(node) then begin Result := SLProt(node); Exit; end;
  if ASTKind[node] = AN_SEQ then
  begin
    Result := GenMakeSeq(SLLower(ASTLeft[node], selfSym, retSym),
                         SLLower(ASTRight[node], selfSym, retSym));
    Exit;
  end;
  if not SLMustFlat(node) then begin Result := node; Exit; end;
  case ASTKind[node] of
    AN_YIELD: Result := SLLowerYield(node, selfSym, retSym);
    AN_AWAIT: Result := SLLowerAwait(node, selfSym, retSym);
    AN_IF:    Result := SLLowerIf(node, selfSym, retSym);
    AN_WHILE: Result := SLLowerWhile(node, selfSym, retSym);
    AN_FOR:   Result := SLLowerFor(node, selfSym, retSym);
    AN_CASE:  Result := SLLowerCase(node, selfSym, retSym);
    AN_TRY_EXCEPT, AN_TRY_FINALLY: Result := SLLowerTry(node, selfSym, retSym);
    AN_GOTO:  Result := SLJump(ASTIVal[node]);
    else      Error('stackless generator: unsupported construct around yield');
  end;
end;

{ Any persistent record slot in the current generator scope? }
{ Any persistent slot in the current generator scope that is checkpointed by
  BLOB copy — a record local, or a variant one (every Nil Python generator has
  those). Both need slgen's SlBlob/SlUnblob. }
function SLHasRecordSlot: Boolean;
var i: Integer;
begin
  Result := False;
  for i := CurGenScopeBase to SymCount - 1 do
    if (SymGenSlot[i] >= 0) and (not Syms[i].IsArray) and (not Syms[i].IsRef) and
       ((Syms[i].TypeKind = tyRecord) or (Syms[i].TypeKind = tyVariant)) then
      begin Result := True; Exit; end;
end;

{ Build the full step-function body AST for a stackless generator proc `procIdx`.
  Persistent slots for the declared params + body locals must already be assigned
  (SymGenSlot). Returns the AST to CompileAST; sets CurGenSlotNext to its final
  value (caller derives ProcGenInstSize). }
function BuildStacklessStep(bodyAST, procIdx: Integer): Integer;
var selfSym, retSym, bodyLo, dispatch, dtail, restore: Integer;
    setDone, setRes, k, stmt, doneLbl, clearCur, lit, normLbl: Integer;
begin
  SLCtxN := 0; SLHandSym := -1; SLHBase := -1; SLRkSym := -1; SLClosSym := -1; SLSaveN := 0;
  if (FindProc('SlGet') < 0) or (FindProc('SlSet') < 0) then
    Error('stackless generator: the slgen unit is not in scope (add `uses slgen;`)');
  selfSym := Procs[procIdx].Params[0].SymIdx;
  retSym  := Procs[procIdx].RetSymIdx;

  { Record element type: reserve a record-sized CURRENT region at the current
    instance tail (synthetic slot vars appended by the transform land after it —
    offsets just need stability, not order). SL_OFF_CURRENT then holds a POINTER
    to this region; for-in derefs it into the loop variable. }
  CurGenElemOff := -1;
  CurGenElemRecId := REC_NONE;
  CurGenElemIsVariant := False;
  CurGenElemFloatTk := ProcGenElemTk[procIdx];
  CurGenElemFloatBytes := SLFloatSlotBytes(CurGenElemFloatTk);
  if ProcGenElemTk[procIdx] = tyRecord then
  begin
    CurGenElemRecId := ProcGenElemRec[procIdx];
    CurGenElemOff := SL_OFF_SLOTS + 8 * CurGenSlotNext;
    Inc(CurGenSlotNext, (RecSize(CurGenElemRecId) + 7) div 8);
  end
  else if ProcGenElemTk[procIdx] = tyVariant then
  begin
    { A variant is a 16-byte {tag, payload} pair and does not fit the CURRENT
      word, so it gets a two-slot region at the instance tail like a record —
      but written by assignment, not by blob copy (see GenMakeVariantAt). Every
      Nil Python generator lands here, because Nil Python's values are variants. }
    CurGenElemIsVariant := True;
    CurGenElemOff := SL_OFF_SLOTS + 8 * CurGenSlotNext;
    Inc(CurGenSlotNext, 2);
  end;
  { Record locals / record element need the blob helpers (older slgen lacks them). }
  if ((CurGenElemOff >= 0) and not CurGenElemIsVariant) or SLHasRecordSlot or
     (CurGenElemFloatBytes > 0) then
    if (FindProc('SlBlob') < 0) or (FindProc('SlUnblob') < 0) then
      Error('stackless generator: record support needs slgen SlBlob/SlUnblob (update lib/rtl/slgen.pas in scope)');

  CurGenStateCtr := 1;                   { state 0 = first entry (falls through) }
  doneLbl := NewSyntheticLabel;
  SLNoteLabel(doneLbl);
  SLDoneLbl := doneLbl;
  SLRootLbl := -1; SLRootPend := -1;
  if PyExprMode then SLYieldLbl := NewSyntheticLabel;
  if PyExprMode and SLHasTry(bodyAST, True) then
  begin
    SLRkSym := SLNewSlotVar(tyInt64);
    SLClosSym := AllocVar('', tyInt64);
    if FindProc('pygen_handles') < 0 then Error('Nil Python: pylib (pygen_handles) not loaded');
    SLHBase := AllocVar('', tyPointer);
    SLHOver := AllocVar('', tyPointer);
    SLHCls := AllocVar('', tyInt64);
  end;
  SLRewriteReturns(bodyAST, doneLbl, selfSym);
  bodyLo := SLLower(bodyAST, selfSym, retSym);
  for k := 0 to SLSaveN - 1 do ASTLeft[SLSaveAt[k]] := SLSaveLocals(selfSym);

  { Dispatch: for each yield-state k, if state=k goto its resume label. }
  dispatch := -1; dtail := -1;
  for k := 1 to CurGenStateCtr - 1 do
  begin
    stmt := GenMakeIfGoto(
              GenMakeCmp(Ord(tkEq), GenSlGet(selfSym, SL_OFF_STATE), GenMakeIntLit(k)),
              GenStateLabelIdx[k]);
    if dispatch < 0 then begin dispatch := GenMakeSeq(stmt, -1); dtail := dispatch; end
    else begin ASTRight[dtail] := GenMakeSeq(stmt, -1); dtail := ASTRight[dtail]; end;
  end;

  restore := SLRestoreLocals(selfSym);
  { CLOSE: a teardown that drops an instance before it ran to the end sets the
    state to SL_STATE_CLOSE and calls the step once more. The locals have just
    been restored from the slots, so jumping straight to the fall-off path
    releases exactly what the instance still holds -- the same release the
    exhaustion path does, with the body skipped. It is Python's
    generator.close() minus GeneratorExit: no `finally` in the body runs.
    Before this, a `break` out of a for-in over a generator, or a cursor
    dropped after next(), leaked every managed local the generator held (a
    list of three instances: 5 objects per pass, measured 2026-10-02).
    bug-nilpy-a-generator-instance-leaks-its-locals-and-argument-cells }
  if SLRkSym >= 0 then
  begin
    { ...and the yields inside a try do run theirs: go on where that one
      raises GeneratorExit. The slot is emptied first, a step that ends in an
      exception must not find it at the next close. }
    normLbl := NewSyntheticLabel;
    restore := chainSeq(restore,
               GenMakeSeq(SLSetInt(SLClosSym, 0),
               GenMakeSeq(GenMakeAssign(GenMakeIdent(SLHBase, tyPointer), SLCallVoid('pygen_hbase')),
               GenMakeSeq(GenMakeAssign(GenMakeIdent(SLHOver, tyPointer), SLCallVoid('pygen_hover')),
               GenMakeSeq(GenMakeAssign(GenMakeIdent(SLHCls, tyInt64), GenMakeCall6(FindProc('pygen_hcls'), tyInt64, -1, -1, -1, -1, -1, -1)),
               GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_SLOTS + 8 * SymGenSlot[SLRkSym], GenMakeIntLit(0)),
               GenMakeSeq(GenMakeIfGoto(
                 GenMakeCmp(Ord(tkNeq), GenSlGet(selfSym, SL_OFF_STATE),
                            GenMakeIntLit(SL_STATE_CLOSE)), normLbl),
               GenMakeSeq(SLSetInt(SLClosSym, 1), -1))))))));
    for k := 1 to CurGenStateCtr - 1 do
      if SLCloseLbl[k] >= 0 then
        restore := chainSeq(restore, GenMakeSeq(GenMakeIfGoto(
                     GenMakeCmp(Ord(tkEq), GenMakeIdent(SLRkSym, tyInt64), GenMakeIntLit(k)),
                     SLCloseLbl[k]), -1));
    restore := chainSeq(restore, GenMakeSeq(GenMakeGoto(doneLbl),
                                 GenMakeSeq(GenMakeLabel(normLbl), -1)));
  end
  else
  restore := chainSeq(restore, GenMakeSeq(GenMakeIfGoto(
               GenMakeCmp(Ord(tkEq), GenSlGet(selfSym, SL_OFF_STATE),
                          GenMakeIntLit(SL_STATE_CLOSE)), doneLbl), -1));

  { Fall-off: release what the generator holds, mark exhausted, return False.
    The last yielded VARIANT still sits in the CURRENT region with the
    instance's reference; the consumer took its own when it read it, so an int
    stored through the managed variant path drops ours. }
  clearCur := -1;
  if CurGenElemIsVariant then
  begin
    lit := GenMakeIntLit(0);
    clearCur := GenMakeSeq(GenMakeAssign(GenMakeVariantAt(selfSym, CurGenElemOff), lit), -1);
  end;
  setDone := GenSlSetStmt(selfSym, SL_OFF_DONE, GenMakeIntLit(1));
  setRes  := GenMakeAssign(GenMakeIdent(retSym, tyBoolean), GenMakeBoolLit(0));

  Result := chainSeq(restore,
            chainSeq(dispatch,
            chainSeq(bodyLo,
            GenMakeSeq(GenMakeLabel(doneLbl),
            chainSeq(GenMakeSeq(SLHandles(-1), -1),
            chainSeq(SLReleaseLocalsAtDone,
            chainSeq(clearCur,
            GenMakeSeq(setDone,
            GenMakeSeq(setRes, -1)))))))));
  if PyExprMode then Result := chainSeq(Result, SLTail(selfSym, retSym));
  if PyExprMode and SLHoldsManaged then
  begin
    { AN EXCEPTION LEAVES THE STEP: the slots still name what the locals held at
      the last yield, and a local assigned since has released that. Save them
      again, so that the teardown releases what the generator does hold. }
    lit := SLSaveLocals(selfSym);
    lit := GenMakeSeq(GenSlSetStmt(selfSym, SL_OFF_STATE, GenMakeIntLit(SL_STATE_CLOSE)), lit);
    if SLRkSym >= 0 then lit := GenMakeSeq(SLSetInt(SLRkSym, 0), lit);
    k := AllocNode(AN_RAISE);
    ASTLeft[k] := -1;
    lit := chainSeq(lit, GenMakeSeq(k, -1));
    stmt := AllocNode(AN_EXC_HANDLER);
    ASTIVal[stmt] := -1;
    ASTSOffset[stmt] := -1;
    ASTLeft[stmt] := lit;
    ASTRight[stmt] := -1;
    k := AllocNode(AN_TRY_EXCEPT);
    ASTIVal[k] := AST_TRY_OF_SL;
    ASTLeft[k] := Result;
    ASTRight[k] := stmt;
    Result := GenMakeSeq(k, -1);
  end;
end;

{ Assign a persistent instance slot to each declared param + body local of a
  stackless generator proc (skipping the hidden self param and the Boolean
  Result). Order = sym-allocation order, so declared params land in slots
  0..paramCnt-1 — matching how SlAlloc stores the for-in arguments. Sets
  CurGenSlotNext; the transform appends synthetic temps after these. v1: only
  ordinal/pointer-sized locals (managed/aggregate locals would need per-element
  ARC across yields — a documented later restriction). }
procedure AssignStacklessSlots(procIdx: Integer);
var i, selfS, retS: Integer; tk: TTypeKind;
begin
  selfS := Procs[procIdx].Params[0].SymIdx;
  retS  := Procs[procIdx].RetSymIdx;
  CurGenSlotNext := 0;
  CurGenScopeBase := Procs[procIdx].ScopeBase;
  for i := Procs[procIdx].ScopeBase to SymCount - 1 do
  begin
    if (i = selfS) or (i = retS) then Continue;
    if (Syms[i].Kind <> skParam) and (Syms[i].Kind <> skLocal) then Continue;
    { A CELL-PROMOTED name (SymCellPtr) keeps its symbol but its storage is the
      heap cell, and every read and write already spells itself `cell^` — the
      frame slot is dead, so persisting it would checkpoint garbage. The cell
      POINTER is an ordinary pointer local and gets its own slot below, which is
      how a Nil Python generator persists a variant across a yield without this
      pass having to understand variant ARC. }
    if SymCellPtr[i] >= 0 then Continue;
    tk := Syms[i].TypeKind;
    if Syms[i].IsRef then
    begin
      { by-ref (var/const-record) param: the slot persists the caller ADDRESS
        (one pointer word); save/restore go through AN_SLOTADDR so the word
        itself is copied, never the pointee. }
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext);
      Continue;
    end;
    if PxxDbgEnabled('a.slslot') then
      WriteLn('a.slslot assign: sym=', Syms[i].Name, ' kind=', Ord(Syms[i].Kind),
              ' tk=', Ord(tk), ' slot=', CurGenSlotNext,
              ' off=', SL_OFF_SLOTS + 8 * CurGenSlotNext);
    if SLVariantByRefParam(i) then
    begin
      { A VARIANT VALUE PARAMETER is an address, not a value — see
        SLVariantByRefParam. ONE pointer word, exactly like the by-ref arm
        above, which is where this would have gone had anything marked it
        IsRef. The 16 bytes it points at are the caller-side temp the for-in
        desugar materialises (GenMakeVariantArgTemp), which outlives the loop. }
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext);
      Continue;
    end;
    if tk = tyVariant then
    begin
      { A VARIANT is a 16-byte {tag, payload} pair, so it gets a two-word slot
        region and is checkpointed by BLOB COPY — bitwise, deliberately not by
        assignment. Bitwise is what makes it refcount-neutral: the value has
        exactly one live owner at a time (the frame while the step runs, the
        instance while it is suspended), and neither copy is ever released
        behind the other's back, because a generator step's epilogue does not
        release its locals at all (EmitManagedLocalCleanup). An ASSIGNMENT here
        would release whatever the destination happened to hold and retain the
        source, on a slot region that is raw bytes rather than a live variant.

        This is what a Nil Python generator body is made of: its named locals
        are variants and so are the hidden temps the desugars mint mid-body —
        which is why this cannot be solved on the frontend side by promoting
        the ones it can see. }
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext, 2);
      Continue;
    end;
    if TypeIsPromoInt(tk) then
    begin
      { A PROMOTABLE INT is a {tag, payload} pair -- 8 bytes on a 32-bit target
        (tyPromoInt32), 16 on a 64-bit one (tyPromoInt64) -- so it gets a
        multi-word slot region and is checkpointed by BLOB COPY, for exactly
        the reasons the variant arm above states: bitwise is refcount-neutral,
        and the value has one live owner at a time.

        It used to fall through to the ONE-WORD arm at the bottom of this
        chain, which persisted the payload and dropped the TAG -- so a value
        that had left the inline tier came back reading its inline bits. The
        symptom looked target-specific and was not: on i386/arm32 the inline
        tier is 32 bits, so `n = n + i * 1000000007` broke at 6000000042 (back
        as 1705032746, exactly -2^32); on x86-64 the inline tier is 64 bits, so
        the same loop was green and only a value past 2^63 showed it. The
        defect is on every target and only its THRESHOLD moves.

        This is also the promotable-int family's own contract failing open:
        `a promotable int is a {tag, payload} struct, not a machine word, so
        anything that must handle it asks for it by name -- an unhandled site
        errors instead of miscompiling` (symtab.inc, TypeSlotSize). This site
        did not ask, and did not error.
        bug-a-a-promotable-int-local-in-a-generator-truncates-to-32-bits-on-i386-and-arm32 }
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext, (TypeSlotSize(tk) + 7) div 8);
      Continue;
    end;
    if (tk = tyString) or (tk = tyAnsiString) then
    begin
      { A managed STRING local is one pointer-sized handle. Persisted as a RAW
        WORD for the same reason a variant is blob-copied: bitwise moves keep
        the reference count untouched, where an assignment would release the
        destination's stale bytes. }
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext);
      Continue;
    end;
    if (tk = tyRecord) and not Syms[i].IsArray then
    begin
      { record local: reserve RecSize bytes of slot region (rounded up to
        words); save/restore blob-copy it (SlBlob/SlUnblob). Plain-data
        records only — a record with managed (string/dynarray) fields would
        need per-field ARC across suspensions and is rejected.
        See feature-stackless-generator-record-locals. }
      if RecordHasManagedFields(Syms[i].RecName) then
        Error('stackless generator: a record local with managed (string/dynarray) fields is not supported');
      SymGenSlot[i] := CurGenSlotNext;
      Inc(CurGenSlotNext, (RecSize(Syms[i].RecName) + 7) div 8);
      Continue;
    end;
    if Syms[i].IsArray or (tk = tySet) then
      { NAME the local and its type kind. Without them this said only that some
        local somewhere in the body was of an unsupported kind, and the ones that
        actually trip it are HIDDEN desugar temps a reader cannot see in the
        source at all — so the message pointed at a generator whose every visible
        local was fine. The type kind is the ordinal because there is no
        kind-to-text helper in the compiler; it is still the fastest way to tell
        a string temp from a set temp. }
      Error('stackless generator: local `' + Syms[i].Name + '` (type kind ' +
            AIntToStr(Ord(tk)) + ') is not supported — only ordinal, pointer '
            + 'and record locals persist across a yield '
            + '(arrays/strings/sets/variants pending)');
    { EVERYTHING ELSE takes ONE WORD, and that is a CLAIM about its width, not
      a default -- the promo-int bug above lived here for as long as it did
      because this arm accepts any kind at all and then persists 8 bytes of it.
      Assert the claim. A kind wider than a word reaching here is the same
      defect wearing a different type, and the promotable-int family's rule is
      that an unhandled site ERRORS rather than miscompiling. }
    if TypeSlotSize(tk) > 8 then
      Error('stackless generator: local `' + Syms[i].Name + '` (type kind ' +
            AIntToStr(Ord(tk)) + ', ' + AIntToStr(TypeSlotSize(tk)) +
            ' bytes) is wider than the one-word persistent slot this arm '
            + 'gives it -- it needs a blob-copied slot region like a variant '
            + 'or a record');
    SymGenSlot[i] := CurGenSlotNext;
    Inc(CurGenSlotNext);
  end;
  { Record where each declared parameter landed, for callers compiled after
    this scope's symbols are gone (GenArgSlotOff). }
  for i := 1 to Procs[procIdx].ParamCount - 1 do
    if (i <= SL_MAX_PARAMS) and (Procs[procIdx].Params[i].SymIdx >= 0) and
       (SymGenSlot[Procs[procIdx].Params[i].SymIdx] >= 0) then
      ProcGenArgOff[procIdx * (SL_MAX_PARAMS + 1) + i] :=
        SL_OFF_SLOTS + 8 * SymGenSlot[Procs[procIdx].Params[i].SymIdx] + 1;
end;

function CallThenSelectorHere: Boolean;
{ CurTok names a routine: does a `.`, `^` or `[` follow its call, or a second
  argument list for the routine it returns? }
var i, depth: Integer;
begin
  i := TokPos;
  if Tokens[i].Kind = tkLParen then
  begin
    depth := 0;
    repeat
      if Tokens[i].Kind = tkLParen then Inc(depth)
      else if Tokens[i].Kind = tkRParen then Dec(depth);
      Inc(i);
    until (depth = 0) or (Tokens[i].Kind = tkEOF);
  end;
  Result := (Tokens[i].Kind in [tkDot, tkCaret, tkLBrack]) or
            ((Tokens[i].Kind = tkLParen) and (i > TokPos));
end;

function ParseCallChainStatement: Integer;
{ A statement that starts with a call and goes on with its result. The
  expression parser reads the chain; a call of a procedure at its end is no
  error in a statement (StmtCallDepth), and `:=` stores through it. }
var target: Integer;
begin
  Inc(StmtCallDepth);
  ParseExpr;
  Dec(StmtCallDepth);
  Result := CurASTNode;
  if CurTok.Kind <> tkAssign then Exit;
  target := Result;
  Next;
  ParseExpr;
  Result := AllocNode(AN_ASSIGN);
  ASTLeft[Result] := target;
  ASTRight[Result] := CurASTNode;
end;

{ `for c in <a string VALUE>` — materialise the string into a hidden local and
  run the ordinary iterable-VARIABLE loop over it, which is the one place a
  string's length and element load are lowered.

  ONE implementation for what were two spellings and is now three. The literal
  form (`for c in 'hello'`) got its own arm keyed on tkString and the variable
  form was the original; a named string CONSTANT is a tkIdent and matched
  NEITHER, so it fell through every bare-name arm to the general container
  expression at the bottom, which knows about classes with GetEnumerator and
  about arrays and nothing about strings. `const S = 'abc'; for ch in S` was
  refused with "not a generator, enum type, or iterable variable" while
  `v := 'abc'; for ch in v` in the same program compiled. The third spelling is
  the tell the first two were special cases, per
  devdocs/dev/normalise-dont-special-case.md.

  The container is evaluated ONCE, into the temp — the same rule the
  GetEnumerator path states, and it is what a function-call source needs.
  Consumes the `do` and the body, because ParseForInVarAST does. }
function BuildForInStringValueLoop(varIdx, srcNode: Integer): Integer;
var strSym, strAssign, strLoop, seqTail: Integer;
begin
  if Syms[varIdx].TypeKind = tyAuto then
  begin
    Syms[varIdx].TypeKind := tyChar;
    SymSyncTypeRef(varIdx);
  end;
  strSym := AllocVar('', tyAnsiString);
  strAssign := GenMakeAssign(GenMakeIdent(strSym, tyAnsiString), srcNode);
  strLoop := ParseForInVarAST(varIdx, strSym);
  Result := AllocNode(AN_SEQ);
  ASTLeft[Result] := strAssign;
  seqTail := AllocNode(AN_SEQ);
  ASTLeft[seqTail] := strLoop;
  ASTRight[seqTail] := -1;
  ASTRight[Result] := seqTail;
end;

{ `Insert(src, s, i)` / `Delete(s, i, n)` where `s` is a FROZEN string — a
  ShortString or a `string[N]` — read-modify-written through a managed temp:

      __t := s;  __pxxStrInsert(src, __t, i);  s := __t;

  Both helpers take `var s: AnsiString`, so the intrinsic lowering was handing
  them the ADDRESS of an inline-length-prefixed buffer and the callee read the
  first eight bytes as a heap handle. `var T: ShortString; T := 'abcdef';
  Insert('XY', T, 1)` SEGFAULTED — six lines, no out-of-range index anywhere,
  and the same statement over a plain `string` in the same program is correct.
  `Copy` and `SetLength` on the identical variable are fine, which is the tell:
  they take the string BY VALUE (IRLowerCallArg converts) or have their own
  lowering, and only the two `var`-parameter intrinsics reach the raw address.

  The guard above this arm listed tyFixedString EXPLICITLY, so the frozen
  destination was not an oversight in the type test — it was admitted and then
  passed on unconverted. A guard that lets the value through to a crash is
  worse than one that never mentioned it.

  Both conversions already exist and are the ordinary ones: frozen -> managed on
  the read, managed -> frozen (truncating to the declared capacity) on the store,
  the same pair `s := 'literal'` and `a := s` use. The destination is CloneAST'd
  for the read so a field or an element is evaluated on both sides rather than
  being tied to one node — the write-back discipline the dynamic-array arms next
  door already follow.

  Harmless when the destination is already managed, and it is deliberately not
  guarded on more than the kind: the round trip is a copy, so a node tagged
  tyString that is really managed costs one copy and stays correct.
  bug-p-insert-and-delete-on-a-shortstring-variable-segfault }
function BuildFrozenStrVarArgRMW(destNode, tmpSym, callNode: Integer): Integer;
var seqCall, seqStore: Integer;
begin
  Result := AllocNode(AN_SEQ);
  { the temp's OWN kind -- the helper's parameter kind, which is frozen
    tyString under -uPXX_MANAGED_STRING (see the call sites) }
  ASTLeft[Result] := GenMakeAssign(GenMakeIdent(tmpSym, Syms[tmpSym].TypeKind), CloneAST(destNode));
  seqCall := AllocNode(AN_SEQ);
  ASTLeft[seqCall] := callNode;
  seqStore := AllocNode(AN_SEQ);
  ASTLeft[seqStore] := GenMakeAssign(destNode, GenMakeIdent(tmpSym, Syms[tmpSym].TypeKind));
  ASTRight[seqStore] := -1;
  ASTRight[seqCall] := seqStore;
  ASTRight[Result] := seqCall;
end;

function ParseForStatementAST: Integer;
var forcNode, forcRec, forcSym, forcAssign, forcLoop: Integer;   { for-in over a container EXPRESSION }
    forcElemCount, forcLowBound, forcFlatCount: Integer;   { ...and a `p^` pointee's extent }
    forcCtorTk: TTypeKind;   { non-ordinal loop var => `[...]` is an ARRAY constructor, not a set }
var
  varIdx, initNode, limitNode, bodyNode, node: Integer;
  pair1, pair2, pair3, isDownNode: Integer;
  gpi, fsym: Integer;
  faIdx: Integer;   { `for x in <named subrange type>`: that alias row, else -1 }
  fcIdx: Integer;   { `for x in <named set constant>`: that SetConst row, else -1 }
  selfClassCi, fldIdx, fldTokIdx, selfSym: Integer;
  srcIdx, srcTokIdx: Integer;
  down, inlineVar: Boolean;
begin
  { Delphi 10.3 Rio inline loop variable: `for var i := 0 to N` / `for var x in c`
    declares a fresh routine-local counter instead of binding an existing one.
    Forward-compatible — classic `for i := ...` (i pre-declared) is unchanged.
    Counted form -> Integer; for-in form -> tyAuto (element type inferred by the
    for-in path). Gated on EnableAutoVar (the inline-`var` inference switch).
    See feature-inline-loop-var-rio. }
  inlineVar := False;
  if EnableAutoVar and (CurTok.Kind = tkVar) then begin Next; inlineVar := True; end;
  if CurTok.Kind <> tkIdent then Error('for: expected variable');
  if inlineVar then
  begin
    { Counted `for var i := a to b`: fresh Integer counter. For-in
      `for var x in c`: fresh tyAuto local; each ParseForIn*AST variant that
      supports it backfills Syms[varIdx].TypeKind (and RecName, for a record
      element) from the iterable's element type before parsing the loop body,
      so a use of x inside the body resolves -- see feature-inline-loop-var-rio.
      Variants that don't support it yet (generator / GetEnumerator) reject a
      tyAuto loop var with their own clear error. }
    if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIn) then
      varIdx := AllocVar(CurTok.SVal, tyAuto)
    else
      varIdx := AllocVar(CurTok.SVal, tyInteger);
  end
  else
  begin
    varIdx := UnitQualifierAhead(TokPos - 1);
    if varIdx >= 0 then
    begin
      { `for U.Counter := ...` }
      Next; Next;
      varIdx := FindSymInUnit(CurTok.SVal, varIdx);
    end
    else
      varIdx := OwnFieldBeatsSym(FindSym(CurTok.SVal), CurTok.SVal);
    { --auto-locals / {$IMPLICITVARS ON}: an undeclared for-counter is created
      as an implicit local (like the `for var i` inline form, but no keyword) —
      counted form -> Integer, for-in -> tyAuto (element type backfilled by the
      for-in variant). Loops are the primary sloppy-mode use. See
      feature-implicit-locals-sloppy-switch. }
    if (varIdx < 0) and ImplicitVars then
    begin
      if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIn) then
        varIdx := AllocVar(CurTok.SVal, tyAuto)
      else
        varIdx := AllocVar(CurTok.SVal, tyInteger);
      WarnImplicitVar(CurTok.Line, CurTok.SVal);
    end;
    if varIdx < 0 then
    begin
      ErrorIdent := CurTok.SVal;
      if HiddenByDeclOrder(CurTok.SVal) then
        Error('for counter is a global declared later — declare it before use, or add a local')
      else
      if (CurSelfClass >= REC_UCLASS_BASE) and (FindUField(SelfMemberCi(CurTok.SVal), CurTok.SVal) >= 0) then
        Error('a for counter must be a local or global variable, not a field')
      else
        Error('for: undefined');
    end;
  end;
  Next;
  if CurTok.Kind = tkIn then
  begin
    Next;
    { `for x in U.Items`: the bare name, where that is the same thing }
    DropUnitQualifier;
    { `for x in [ ... ]` — a SET CONSTRUCTOR, not a list: FPC iterates the
      MEMBERS in ordinal order (`[5,1,3,2]` gives 1 2 3 5), and so do we. Written
      as list iteration this would silently produce a different ORDER, which is
      the expensive kind of wrong.
      bug-a-for-in-refuses-a-set-constructor-and-a-string-literal }
    { `for b in [1..3] + s`: the list is an operand; the expression arm at the
      end takes it. }
    if (CurTok.Kind = tkLBrack) and BracketListIsFollowedBy(tkDo) then
    begin
      { …but only when the LOOP VARIABLE is ORDINAL. FPC decides the bracket
        list's kind from the variable it is iterating into, not from the
        elements: with an ordinal variable `[...]` is a set (ordinal order),
        with anything else it is an ARRAY CONSTRUCTOR (source order). Measured
        against FPC 3.2.2, which is unambiguous about it — `for c: Char in
        ['b','a']` prints `a b` and `for s: AnsiString in ['b','a']` prints
        `b a`, the SAME literal read two ways.

        pxx keyed on the ELEMENT type instead and had no non-ordinal arm at
        all, so `for d in [1.5, 2.5, 3.5]` built a SET out of float bits: the
        loop ran ONCE and bound 0.0, losing the count and every value, while
        the integer, char and dynamic-array-of-Double forms beside it were
        right. `for s in ['abc','de']` did not compile.
        bug-p-for-in-over-a-float-array-constructor-iterates-once-with-zero }
      forcCtorTk := tyUnknown;
      if Syms[varIdx].TypeKind = tyAuto then
      begin
        { tyAuto is pxx's own extension, so there is no FPC answer to copy:
          infer from the first element, and keep the set reading for everything
          that is not plainly a float or a multi-character string — that is
          exactly today's behaviour for those. }
        if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkFloat) then
          forcCtorTk := tyDouble
        else if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkString) and
                (Tokens[TokPos].SLen <> 1) then
          forcCtorTk := tyAnsiString;
      end
      else if not TypeIsOrdinal(Syms[varIdx].TypeKind) then
        forcCtorTk := Syms[varIdx].TypeKind;
      if forcCtorTk <> tyUnknown then
      begin
        if Syms[varIdx].TypeKind = tyAuto then
        begin
          Syms[varIdx].TypeKind := forcCtorTk;
          SymSyncTypeRef(varIdx);
        end;
        forcNode := ParseArrayCtorAST(forcCtorTk, 0, 0);
        { a dyn-array temp holds the constructor, and the ordinary iterable-
          variable loop walks it — same shape the string-LITERAL arm below uses,
          so length and element load come from the one lowering. }
        LastTypeDynElemRowLen := 0;   { consumed + reset by AllocDynArray }
        LastTypeDynElemRowLo := 0; LastTypeDynElemRowAi := 0;
        forcSym := AllocDynArray('', forcCtorTk, 1);
        forcAssign := GenMakeAssign(GenMakeIdent(forcSym, forcCtorTk), forcNode);
        { ParseForInVarAST consumes the `do` and the body itself, exactly as the
          string-LITERAL arm below relies on }
        forcLoop := ParseForInVarAST(varIdx, forcSym);
        Result := AllocNode(AN_SEQ);
        ASTLeft[Result] := forcAssign;
        forcNode := AllocNode(AN_SEQ);
        ASTLeft[forcNode] := forcLoop;
        ASTRight[forcNode] := -1;
        ASTRight[Result] := forcNode;
        Exit;
      end;
      forcNode := ParseSetLiteralAST;
      if Syms[varIdx].TypeKind <> tyAuto then
      begin
        forcLoop := FindOpOverload(OPK_ENUMERATOR, Ord(tySet), REC_NONE);
        if (forcLoop >= 0) and EnumeratorOpBeatsBuiltin(varIdx, forcLoop, Ord(tyUInt8)) then
        begin
          Result := BuildForInOpEnumeratorLoop(varIdx, forcLoop, forcNode);
          Exit;
        end;
      end;
      forcRec := Ord(tyInteger);            { element kind of the loop variable }
      if (ASTLeft[forcNode] >= 0) and
         (IntToTypeKind(ASTTk[ASTLeft[ASTLeft[forcNode]]]) = tyChar) then
        forcRec := Ord(tyChar);
      if Syms[varIdx].TypeKind = tyAuto then
      begin
        Syms[varIdx].TypeKind := IntToTypeKind(forcRec);
        SymSyncTypeRef(varIdx);
      end;
      Expect(tkDo, 'do');
      Result := BuildForInSetLoop(varIdx, -1, forcRec, forcNode, ParseStatementAST);
      Exit;
    end;
    { `for c in 'hello'` — a string LITERAL, in SOURCE order, exactly like the
      string-VARIABLE form that already worked. The two-spellings tell: only the
      variable form was ever implemented. }
    if CurTok.Kind = tkString then
    begin
      ParseExpr;
      { `'a b'.Split([' '])` starts with a literal and is an array }
      if NodeDynDepth(CurASTNode) > 0 then
        Result := ParseForInNodeAST(varIdx, CurASTNode)
      else
        Result := BuildForInStringValueLoop(varIdx, CurASTNode);
      Exit;
    end;
    { NOT a refusal any more, and it never described the container.
      `for i in (v)`, `for i in 4` and `for i in Integer(4)` died here while
      `for i in Int64(4)` compiled -- the discriminator was that Int64 lexes as
      tkIdent and Integer does not, so two spellings of one cast got opposite
      answers for a reason invisible in the source. What the gate was actually
      protecting is the block below it: every arm in it keys on CurTok.SVal or
      on the token after the name, and none of them means anything for a
      non-identifier. So the block gets the precondition and the general
      container-EXPRESSION path below takes what falls through -- which is where
      those spellings were always going to be decided.
      bug-p-a-for-in-container-must-start-with-an-identifier-token }
    if CurTok.Kind = tkIdent then
    begin
      { qualified member-access / indexed source (`obj.field`, `Self.field`,
        `a.b[i]`...): the ident is followed by a `.`/`[` selector, so it is not a
        bare name — parse it as a general lvalue node and drive the node-based
        loop. Must come before the bare-name lookups: a local object var would
        otherwise match FindSym and then choke on the trailing `.`. }
      if (TokPos < TokCount) and (Tokens[TokPos].Kind in [tkDot, tkLBrack]) and
         not ForInRecTypeAhead then
      begin
        srcIdx := NamedSym(CurTok.SVal);
        { …unless the name is a PROC rather than a variable: `for i in MakeMat[1]`.
          ParseLValueAST is handed idx = -1 and answers 'undefined variable', which
          is a lookup failure and not a statement about the container. ParseExpr
          resolves the call and applies the `[` through the same suffix path the
          expression form uses. Mirrors the High/Low arms in pasparser_expr.inc.
          compat-pascal-index-a-function-call-result }
        { ...or a dynamic array type: `for s in TArray<string>.Create('a', 'b')`
          bug-p-for-in-over-an-array-types-create-is-undefined }
        if (srcIdx < 0) and ((FindProc(CurTok.SVal) >= 0) or (FindArrayType(CurTok.SVal) >= 0)) then
        begin
          ParseExpr;
          Result := ParseForInNodeAST(varIdx, CurASTNode);
          Exit;
        end;
        srcTokIdx := TokPos - 1; Next;
        Result := ParseForInNodeAST(varIdx, ParseLValueAST(srcIdx, srcTokIdx));
        Exit;
      end;
      { generator call → existing coroutine/stackless desugar }
      gpi := FindProc(CurTok.SVal);
      if (gpi >= 0) and ProcIsGenerator[gpi] then
      begin
        Next;
        Result := ParseForInGeneratorAST(varIdx, gpi, -1, -1);
        Exit;
      end;
      { enum type name → iterate all ordinals }
      fsym := FindEnumType(CurTok.SVal);
      if fsym >= 0 then
      begin
        if EnumTypeHasHoles[fsym] then
          Error('for-in: the enum has non-contiguous values (explicit ordinals) — iteration order is undefined');
        Next;
        Result := ParseForInOrdRangeAST(varIdx, 0, EnumTypeValCount[fsym] - 1, tyInteger);
        Exit;
      end;
      { …and a named SUBRANGE type name → iterate ITS bounds. `IntRange = 0..9`,
        `TLetter = 'a'..'e'`, `TRange1 = first..second` -- FPC's native for-in
        tier takes any ordinal TYPE, and a subrange is one. Reached only when the
        name is not also a variable: `for x in v` where `v` happens to share a
        type's name must stay the container path, which is the same guard the
        enum arm above relies on by FindEnumType answering about types only.
        The bounds are read from the columns Low/High already reads, so the two
        cannot disagree about the same type (bug-a-low-high-of-a-named-subrange-
        answer-the-base-type). tforin1 }
      faIdx := FindTypeAlias(CurTok.SVal);
      if (faIdx >= 0) and AliasIsSub[faIdx] and (FindSym(CurTok.SVal) < 0) then
      begin
        Next;
        Result := ParseForInOrdRangeAST(varIdx, AliasSubLo[faIdx], AliasSubHi[faIdx],
                                        IntToTypeKind(AliasTk[faIdx]));
        Exit;
      end;
      { …and a named SET CONSTANT as the source. Set iteration itself was already
        here and already correct -- a set VARIABLE and a bare `[a, b]` constructor
        both iterate in ordinal order and match fpc 3.2.2 -- so this is not the
        feature, it is the THIRD SPELLING of it. A named set constant lives in the
        SetConst table and not in Syms, so the `FindSym` arm below could never see
        one and it fell through to "not a generator, enum type, or iterable
        variable", a message that is true and names none of the three things it
        actually is.

        The trigger is the HEAD of the source being a set constant; ParseExpr then
        takes the whole expression, so `for c in cs + [clGreen]` comes along for
        free and reads the mask exactly as `x in cs + [clGreen]` does. The set
        operand is only ever the right-hand side of a generated `in`, which is why
        any expression the `in` codegen accepts works here without a second path.

        Element kind: the enum id comes from the table; otherwise the LOOP
        VARIABLE's own type decides Char from ordinal, which is the same
        resolution the `[...]` constructor arm above performs on the literal's
        first element. tforin1 }
      fcIdx := FindSetConst(CurTok.SVal);
      if (fcIdx >= 0) and (FindSym(CurTok.SVal) < 0) then
      begin
        ParseExpr;
        forcNode := CurASTNode;
        if Syms[varIdx].TypeKind = tyAuto then
        begin
          Syms[varIdx].TypeKind := tyInteger;
          SymSyncTypeRef(varIdx);
        end;
        if Syms[varIdx].TypeKind = tyChar then forcRec := Ord(tyChar)
        else forcRec := Ord(tyInteger);
        Expect(tkDo, 'do');
        Result := BuildForInSetLoop(varIdx, SetConstEnumId[fcIdx], forcRec,
                                    forcNode, ParseStatementAST);
        Exit;
      end;
      { iterable variable (string / array / dynarray / open-array param).

        Only a BARE one: `for x in o.Bag do` starts with an identifier too, and used to be
        grabbed here as the variable `o` -- which then failed with "variable is not a string or
        array" instead of reaching the container-expression path below. `do` immediately after
        the name is what says the container really is just this variable. }
      fsym := NamedSym(CurTok.SVal);
      if (fsym >= 0) and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDo) then
      begin
        Next;
        Result := ParseForInVarAST(varIdx, fsym);
        Exit;
      end;
      { implicit-Self array/string field as the iterable (unqualified `Items`
        inside a method, the same resolution `Self.Items` gets). FindSym only
        sees locals/globals, so a field lands here. Only a *bare* field (next
        token `do`) is taken — `for x in Self.Field` and `for x in obj.field`
        qualified member-access sources are a separate, broader feature. }
      if (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0) and (Procs[CurProc].ParamCount > 0)
         and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDo) then
      begin
        selfClassCi := SelfMemberCi(CurTok.SVal);
        fldIdx := FindUField(selfClassCi, CurTok.SVal);
        if fldIdx >= 0 then
        begin
          { the same node `Self.Items` gives
            bug-p-for-in-over-a-bare-array-field-in-a-record-method-reads-a-wrong-address }
          Next;
          Result := ParseForInNodeAST(varIdx, ParseLValueAST(-1, TokPos - 2));
          Exit;
        end;
      end;
    end;
    { GENERAL container EXPRESSION with a GetEnumerator: `for F in Data do` where Data is a
      PROPERTY (fcl-json's own suite), a field of another object, a function result -- anything
      that is not a bare variable and so has no symbol for the paths above to key on.

      Parse it as an expression, materialise it into a hidden local, and hand THAT to the
      existing enumerator loop. The container is evaluated exactly ONCE, which is both what FPC
      does and what a property getter with side effects requires. }
    ParseExpr;
    forcNode := CurASTNode;
    forcRec := ResolveNodeRec(forcNode);
    if (forcRec >= REC_UCLASS_BASE) and
       (FindUMeth(forcRec - REC_UCLASS_BASE, 'GetEnumerator') >= 0) then
    begin
      forcSym := ForInHolder(forcRec);
      forcAssign := GenMakeAssign(GenMakeIdent(forcSym, Syms[forcSym].TypeKind), forcNode);
      forcLoop := ParseForInEnumeratorAST(varIdx, forcSym, forcRec - REC_UCLASS_BASE);
      Result := AllocNode(AN_SEQ);
      ASTLeft[Result] := forcAssign;
      forcNode := AllocNode(AN_SEQ);
      ASTLeft[forcNode] := forcLoop;
      ASTRight[forcNode] := -1;
      ASTRight[Result] := forcNode;
      Exit;
    end;

    { ...or a dyn-array VALUE (`for x in MakeArr do`). ONE implementation, in
      ParseForInNodeAST, so the bare spelling and the qualified one
      (`for x in o.GetArr do`, which lands there directly) cannot drift apart. }
    { ...a dyn-array VALUE, or a POINTER-TO-ARRAY deref (`for x in p^`). Both
      hand the node to ParseForInNodeAST, which is where every "the container is
      an expression, not a symbol" shape is decided -- adding the test HERE and
      the handling THERE is what keeps this dispatch from growing a third
      opinion about what is iterable.

      `p^` reached this line and not ParseForInNodeAST's own error, which is why
      the ticket quotes THIS message: the bare-name arms above all require the
      next token to be `do`, and `p` is followed by `^`, so the deref falls to
      the general expression path and then off the end of it. The lead in the
      ticket -- that IsNodeArray had been taught this shape and some other test
      still refused -- was right that the predicate was fixed and wrong about
      where: there was no arm here to reach at all.
      bug-p-for-in-over-a-dereferenced-pointer-to-array-is-refused }
    if (NodeDynDepth(forcNode) > 0) or
       DerefPtrArrayInfo(forcNode, forcElemCount, forcLowBound, forcFlatCount) or
       NodeIsFixedArrayCallResult(forcNode) or
       { an array field a `with` found, a class's array constant
         bug-p-for-in-over-an-array-constant-of-a-class-is-refused }
       (((ASTKind[forcNode] = AN_FIELD) or (ASTKind[forcNode] = AN_IDENT)) and
        IsNodeArray(forcNode)) then
    begin
      Result := ParseForInNodeAST(varIdx, forcNode);
      Exit;
    end;

    { ...or a string VALUE that is not a bare variable and not a literal: a
      named CONSTANT (`const S = 'abc'; for ch in S`), a concatenation, a
      string-returning call. The two spellings that worked each had their own
      arm; this is the one that catches every other way of writing the same
      thing, and it shares their lowering rather than adding a fourth.
      NodeDynDepth is asked first above, so an `array of AnsiString` — whose
      element kind is also tyAnsiString — has already been taken by the
      dyn-array arm and never reaches here.
      bug-p-for-in-over-a-named-string-constant-is-refused }
    forcLoop := ParseForInRowAST(varIdx, forcNode);
    if forcLoop >= 0 then
    begin
      Result := forcLoop;
      Exit;
    end;
    if IntToTypeKind(ASTTk[forcNode]) in
         [tyString, tyAnsiString, tyShortString, tyFixedString] then
    begin
      Result := BuildForInStringValueLoop(varIdx, forcNode);
      Exit;
    end;

    { ...or a SET VALUE that is neither a bare variable nor a field: a
      set-returning CALL. ONE implementation, in ParseForInSetCallAST, shared
      with the qualified spelling (`for m in obj.Members`) which lands in
      ParseForInNodeAST instead -- the same "test HERE, handle THERE" rule the
      dyn-array arm above states, and for the same reason: two arms that decide
      independently what a set-valued call means is how the two spellings came
      to have two different error messages in the first place. }
    forcLoop := ParseForInSetCallAST(varIdx, forcNode);
    if forcLoop >= 0 then
    begin
      Result := forcLoop;
      Exit;
    end;

    { ...or ANY value whose type has an `operator enumerator`. The bare-variable
      spelling has had this since tforin5 and every other spelling of the same
      container was refused: measured 2026-09-07 at compiler 972a7147d1a1 with
      `operator enumerator(a: Integer): T` in scope, fpc 3.2.2 prints 7 for all
      of `for i in v`, `for i in 7`, `for i in (7)` and `for i in Integer(7)`,
      and pxx compiled only the first. Not an alias question and not a cast
      question -- the container simply had to be a SYMBOL, because that is what
      the arm above it takes.

      Last of the expression arms, so it can only catch what every earlier one
      declined -- a dyn-array, a string value and a set-valued call all have an
      ASTTk an operator could equally be keyed on, and the built-in meaning is
      the one that should win where both exist.

      THE ORDERING IS A PRECAUTION, NOT A MEASURED SAVE, and this comment said
      it was until the control was run. It claimed this arm running first would
      let `operator enumerator(a: AnsiString)` displace built-in string
      iteration. Measured 2026-09-07: with that operator in scope, `for ch in
      s1 + s2` prints `c` (Chr(99), the operator's own F) against fpc's `a b c`
      -- AND THE PINNED COMPILER PRINTS `c` TOO, so an earlier path already
      prefers the operator and this arm is never reached by that program. The
      hazard is real in shape and was attributed to the wrong arm; the actual
      divergence is older and is filed as
      bug-p-for-in-over-a-string-prefers-a-user-operator-enumerator-and-fpc-prefers-the-builtin.

      STILL REFUSED ABOVE THIS ARM, and not by it: a container whose first token
      is not tkIdent never reaches the dispatch at all -- `for i in (v)`,
      `for i in 4` and `for i in Integer(4)` die at the gate ~250 lines up while
      `for i in Int64(4)` compiles, because Int64 lexes as tkIdent and Integer
      does not. bug-p-a-for-in-container-must-start-with-an-identifier-token
      Fixture: test/test_for_in_operator_enumerator_on_an_alias_and_an_expression.pas }
    forcLoop := FindOpOverload(OPK_ENUMERATOR, ASTTk[forcNode],
                               ResolveNodeRec(forcNode));
    if forcLoop >= 0 then
    begin
      Result := BuildForInOpEnumeratorLoop(varIdx, forcLoop, forcNode);
      Exit;
    end;

    Error('for-in: not a generator, enum type, or iterable variable');
  end;
  { A COUNTED for needs an ORDINAL counter -- FPC's "Illegal counter variable".
    `for s := 1 to 3 do ...` over an AnsiString compiled clean and SEGFAULTED:
    the loop machinery increments the counter's slot, which for a managed string
    is the handle, so the body ran against a walked pointer and everything after
    the loop was lost with it. Silently, exit 0 in the small case and a fault in
    the larger one -- the expensive shape, not a crash with a location.

    The for-IN form above is exempt and must stay so: its counter is bound to an
    element and is legitimately a string, a record or a class. tyAuto is the
    inline `for var i` before its backfill.
    bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong }
  if (varIdx >= 0) and (varIdx < SymCount) and
     (Syms[varIdx].TypeKind <> tyAuto) and
     (not TypeIsOrdinal(Syms[varIdx].TypeKind)) then
  begin
    ErrorIdent := Syms[varIdx].Name;
    ErrorRecover('illegal counter variable: a counted for needs an ordinal '
                 + '(integer, char, boolean, enum or subrange)');
  end;
  Expect(tkAssign, ':=');
  ParseExpr; initNode := VariantToTk(CurASTNode, tyInt64);
  down := CurTok.Kind = tkDownto;
  if down then Next else Expect(tkTo, 'to');
  ParseExpr; limitNode := VariantToTk(CurASTNode, tyInt64);
  WarnIfForBoundReadsCounter(varIdx, initNode, 'start');
  WarnIfForBoundReadsCounter(varIdx, limitNode, 'end');
  Expect(tkDo, 'do');
  bodyNode := ParseStatementAST;

  node := AllocNode(AN_FOR);
  ASTLeft[node] := AllocNode(AN_IDENT);
  ASTIVal[ASTLeft[node]] := varIdx;

  pair1 := AllocNode(AN_PAIR);
  ASTLeft[pair1] := initNode;
  ASTRight[pair1] := limitNode;

  isDownNode := AllocNode(AN_INT_LIT);
  if down then ASTIVal[isDownNode] := 1 else ASTIVal[isDownNode] := 0;

  pair2 := AllocNode(AN_PAIR);
  ASTLeft[pair2] := isDownNode;
  ASTRight[pair2] := bodyNode;

  pair3 := AllocNode(AN_PAIR);
  ASTLeft[pair3] := pair1;
  ASTRight[pair3] := pair2;

  ASTRight[node] := pair3;
  Result := node;
end;

function ParseRepeatStatementAST: Integer;
var
  seqNode, lastSeq, condNode, stmtNode, node: Integer;
begin
  seqNode := AllocNode(AN_SEQ);
  lastSeq := seqNode;
  while not (CurTok.Kind in [tkUntil, tkEOF]) do
  begin
    stmtNode := ParseStatementAST;
    Eat(tkSemicolon);
    if ASTLeft[lastSeq] = -1 then
      ASTLeft[lastSeq] := stmtNode
    else
    begin
      ASTRight[lastSeq] := AllocNode(AN_SEQ);
      lastSeq := ASTRight[lastSeq];
      ASTLeft[lastSeq] := stmtNode;
    end;
  end;
  Expect(tkUntil, 'until');
  ParseExpr; condNode := CurASTNode;
  node := AllocNode(AN_REPEAT);
  ASTLeft[node] := seqNode;
  ASTRight[node] := condNode;
  Result := node;
end;

{ One case-label constant. Selector type is unknown until IR lowering, so a
  string literal keeps its full text: length-1 -> char-ordinal AN_INT_LIT with
  the source span preserved (ASTSOffset/ASTSLen, so a string-typed selector can
  still rebuild the literal), any other length (incl. empty) -> AN_STR_LIT.
  The IR lowering (ir.inc AN_CASE) picks the char/ordinal or string path from
  the selector's type and validates label kinds against it. }
function ParseCaseLabelValue(const what: AnsiString): Integer;
var node, si, prevTok: Integer; neg, isChrFold: Boolean;
    clBytes: Integer; clSigned: Boolean;
begin
  { `True`, `-K`, `K + 1`, `(A or B)`: any constant expression
    bug-p-a-case-label-takes-no-boolean-and-no-expression }
  prevTok := TokPos;
  if CurTok.Kind = tkMinus then Inc(prevTok);
  { `Trunc(X):`, `Ord('a') + 1:` }
  isChrFold := False;
  if (CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkLParen) then
  begin
    isChrFold := CaseEqual(CurTok.SVal, 'trunc') or CaseEqual(CurTok.SVal, 'round') or
                 CaseEqual(CurTok.SVal, 'abs') or CaseEqual(CurTok.SVal, 'sqr') or
                 CaseEqual(CurTok.SVal, 'odd');
    si := ConstSpanEnd(TokPos + 1) + 1;
    if si < TokCount then
      isChrFold := isChrFold or (Tokens[si].Kind in [tkPlus, tkMinus, tkStar, tkDiv, tkMod, tkShl, tkAnd, tkOr, tkXor]);
  end;
  if isChrFold or (CurTok.Kind in [tkTrue, tkFalse, tkLParen, tkNot, tkPlus]) or
     ((CurTok.Kind = tkMinus) and (Tokens[TokPos].Kind <> tkInteger)) or
     ((CurTok.Kind in [tkInteger, tkIdent, tkMinus]) and
      (Tokens[prevTok].Kind in [tkPlus, tkMinus, tkStar, tkDiv, tkMod, tkShl, tkAnd, tkOr, tkXor])) then
  begin
    CEOrdTk := tyUnknown;
    node := AllocNode(AN_INT_LIT);
    ASTIVal[node] := ConstEval();
    if (CEOrdTk = tyChar) or (CEOrdTk = tyBoolean) then ASTTk[node] := Ord(CEOrdTk);
    Result := node;
    Exit;
  end;
  neg := False;
  if CurTok.Kind = tkMinus then
  begin
    neg := True;
    Next;
    if CurTok.Kind <> tkInteger then Error(what + ' must be constant');
  end;
  if CurTok.Kind = tkInteger then
  begin
    node := AllocNode(AN_INT_LIT);
    if neg then ASTIVal[node] := -CurTok.IVal
    else ASTIVal[node] := CurTok.IVal;
  end
  else if CurTok.Kind = tkString then
  begin
    prevTok := TokPos - 1;
    if Length(CurTok.SVal) = 1 then
    begin
      node := AllocNode(AN_INT_LIT);
      ASTIVal[node] := Ord(CurTok.SVal[1]);
      ASTTk[node] := Ord(tyChar);
    end
    else if WideCharTokCode(CurTok) > 0 then
    begin
      node := AllocNode(AN_INT_LIT);
      ASTIVal[node] := WideCharTokCode(CurTok);
      ASTTk[node] := Ord(tyWideChar);
    end
    else
    begin
      node := AllocNode(AN_STR_LIT);
      ASTTk[node] := Ord(tyString);
    end;
    ASTSOffset[node] := Tokens[prevTok].SOffset;
    ASTSLen[node] := Tokens[prevTok].SLen;
  end
  else if (CurTok.Kind = tkIdent) and
          (CaseEqual(CurTok.SVal, 'ord') or CaseEqual(CurTok.SVal, 'chr') or
           CaseEqual(CurTok.SVal, 'succ') or CaseEqual(CurTok.SVal, 'pred') or
           CaseEqual(CurTok.SVal, 'length') or CaseEqual(CurTok.SVal, 'high') or
           CaseEqual(CurTok.SVal, 'low') or CaseEqual(CurTok.SVal, 'sizeof')) and
          (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
  begin
    { Ord('q')/Chr(n)/Length('s')/Succ(n)/Pred(n)/High(T)/Low(T) as a case
      label (compat-pascal-const-expr-ord-chr-succ) — `case KeyCode of
      Ord('q'): ...` is the ordinary way to write a key handler, and this
      function (unlike ConstEvalFactor, the const-DECLARATION evaluator
      those five already fold in) parses case labels with its own narrow
      grammar that never called into it. Delegate to ConstEval — same
      Int64-valued fold, no AST built for the inner expression — rather than
      duplicating the fold logic here. Only Chr's result is tagged tyChar,
      matching the single-char-string-literal case label a few lines up;
      everything else defaults like the plain-integer branch above. }
    isChrFold := CaseEqual(CurTok.SVal, 'chr');
    node := AllocNode(AN_INT_LIT);
    ASTIVal[node] := ConstEval();
    if isChrFold then ASTTk[node] := Ord(tyChar);
    Result := node;
    Exit;
  end
  else if (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
          (Tokens[TokPos].Kind = tkLParen) and
          ConstCastWidth(CurTok.SVal, clBytes, clSigned) then
  begin
    { A TYPECAST case label -- `case e of TE(1): ...` and `case n of Byte(300):`.
      THE SIBLING OF THE ARM ABOVE, and its comment is what named this one: the
      five intrinsics were delegated to ConstEval precisely because this
      function "parses case labels with its own narrow grammar that never called
      into it", and the cast spelling was left behind in the same grammar. Found
      by varying the SPELLING rather than the feature, after
      bug-p-an-enum-typecast-is-not-a-constant-expression fixed the const-
      DECLARATION arm -- `const K = TE(1)` folded and `case e of TE(1)` did not,
      the same construct refused in one of the two places it is written.
      Delegated, not duplicated: ConstCastWidth owns the alias-before-builtin
      order and re-deciding it here is exactly what that door exists to prevent.
      normalise-dont-special-case.md }
    node := AllocNode(AN_INT_LIT);
    ASTIVal[node] := ConstEval();
    Result := node;
    Exit;
  end
  else if CurTok.Kind = tkIdent then
  begin
    si := FindSym(CurTok.SVal);
    if (si >= 0) and (Syms[si].Kind = skConst) then
    begin
      node := AllocNode(AN_INT_LIT);
      ASTIVal[node] := Syms[si].ConstVal;
      if Syms[si].TypeKind = tyChar then ASTTk[node] := Ord(tyChar);
    end
    else if (si < 0) and (TokPos + 1 < TokCount) and
            (Tokens[TokPos].Kind = tkDot) and (Tokens[TokPos+1].Kind in [tkIdent, tkTrue, tkFalse]) and
            (FindEnumType(CurTok.SVal) >= 0) and
            FindEnumMemberOrd(FindEnumType(CurTok.SVal), GetTokenStr(TokPos+1), prevTok) then
    begin
      { `TEnum.member` case label (scoped enums) — prevTok reused for the
        member ordinal. The trailing Next below consumes the member name. }
      node := AllocNode(AN_INT_LIT);
      ASTIVal[node] := prevTok;
      Next; Next;   { TEnum, '.' }
    end
    else if PasSourceNow and (Tokens[TokPos].Kind = tkDot) then
    begin
      { `SysUtils.fmOpenRead:`, `TFoo.K:`
        bug-p-sizeof-and-qualified-constants-as-case-labels }
      CEOrdTk := tyUnknown;
      node := AllocNode(AN_INT_LIT);
      ASTIVal[node] := ConstEval();
      if (CEOrdTk = tyChar) or (CEOrdTk = tyBoolean) then ASTTk[node] := Ord(CEOrdTk);
      Result := node;
      Exit;
    end
    else Error(what + ' must be constant');
  end
  else Error('expected ' + what);
  Next;
  Result := node;
end;

procedure ValidateParsedCaseLabels(condNode, branchSeq: Integer);
{ Run the case-label rules (ast_arena.inc) at PARSE time, recovering.

  They used to run only at AN_CASE lowering, which never happens once anything
  earlier in the file was recovered — so in a file with two mistakes the case
  one silently vanished (bug-a-error-recovery-silences-every-lowering-only-
  diagnostic). They are pure AST checks; the only thing lowering knew that the
  parser does not is whether the SELECTOR is a string.

  So classify the selector from its AST tag, and only when the tag settles the
  question the same way the lowering's `IRTk in [tyString, tyAnsiString]` test
  would. Anything else — an unresolved tag, a frozen string kind, a variant, an
  auto — is left alone here and still checked by the lowering's backstop call.
  Deliberately conservative: a wrong isStr answer would report labels that are
  in fact fine, and this runs on every case statement that compiles. }
var selTk: TTypeKind;
begin
  selTk := IntToTypeKind(ASTTk[condNode]);
  if (selTk = tyString) or (selTk = tyAnsiString) then
    ValidateCaseLabels(branchSeq, True, True)
  else if (selTk = tyInteger) or (selTk = tyBoolean) or (selTk = tyChar) or
          (selTk = tyInt8) or (selTk = tyUInt8) or (selTk = tyInt16) or
          (selTk = tyUInt16) or (selTk = tyInt32) or (selTk = tyUInt32) or
          (selTk = tyInt64) or (selTk = tyUInt64) or
          (selTk = tyNativeInt) or (selTk = tyNativeUInt) then
    ValidateCaseLabels(branchSeq, False, True);
end;

function ParseCaseStatementAST: Integer;
var
  condNode, branchSeq, lastBranch, branchPair, labelsHead, lastLabel, labelValNode: Integer;
  stmtNode, node: Integer;
  hasElse: Boolean;
  elseLast, elseStmt, wdPos: Integer;
begin
  ParseExpr; condNode := VariantToTk(CurASTNode, tyInt64);
  Expect(tkOf, 'of');

  branchSeq := AllocNode(AN_SEQ);
  lastBranch := branchSeq;
  hasElse := False;

  while (not (CurTok.Kind in [tkEnd, tkEOF])) and not hasElse do
  begin
    { `otherwise` (ISO 10206; FPC default mode) = soft-keyword synonym of
      `else` here. Only special at branch-start inside case, so a variable
      named `otherwise` stays usable everywhere else. }
    if (CurTok.Kind = tkElse) or
       ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'otherwise')) then
    begin
      hasElse := True;
      Next;
      { `case...else` takes an implicit statement LIST up to `end` (like
        try/except's exception-handler list, or a bare begin...end block) --
        not a single statement. A single ParseStatementAST call left any
        statement after the first one unconsumed, desyncing the parser and
        producing a confusing error far from the real cause (bug-case-else-
        multi-statement-parse-error). Mirrors ParseBlockAST's AN_SEQ chain +
        progress watchdog. }
      stmtNode := AllocNode(AN_SEQ);
      elseLast := stmtNode;
      while not (CurTok.Kind in [tkEnd, tkEOF]) do
      begin
        wdPos := TokPos;
        elseStmt := ParseStatementAST;
        Eat(tkSemicolon);
        if TokPos <= wdPos then
          Error('internal parser bug: statement made no progress in case-else (would hang)');
        if ASTLeft[elseLast] = -1 then
          ASTLeft[elseLast] := elseStmt
        else
        begin
          ASTRight[elseLast] := AllocNode(AN_SEQ);
          elseLast := ASTRight[elseLast];
          ASTLeft[elseLast] := elseStmt;
        end;
      end;

      branchPair := AllocNode(AN_PAIR);
      ASTLeft[branchPair] := -1;
      ASTRight[branchPair] := stmtNode;

      if ASTLeft[lastBranch] = -1 then
        ASTLeft[lastBranch] := branchPair
      else
      begin
        ASTRight[lastBranch] := AllocNode(AN_SEQ);
        lastBranch := ASTRight[lastBranch];
        ASTLeft[lastBranch] := branchPair;
      end;
    end
    else
    begin
      labelsHead := AllocNode(AN_ARG);
      lastLabel := labelsHead;
      repeat
        labelValNode := ParseCaseLabelValue('case label');

        { Range label `lo..hi`: stash hi in a second value node hung off
          ASTRight of the lo node; the IR lowering reads it as a [lo,hi]
          inclusive range test instead of a single equality. }
        if Eat(tkDotDot) then
          ASTRight[labelValNode] := ParseCaseLabelValue('case range upper bound');

        if ASTLeft[lastLabel] = -1 then
          ASTLeft[lastLabel] := labelValNode
        else
        begin
          ASTRight[lastLabel] := AllocNode(AN_ARG);
          lastLabel := ASTRight[lastLabel];
          ASTLeft[lastLabel] := labelValNode;
        end;
      until not Eat(tkComma);
      Expect(tkColon, ':');

      stmtNode := ParseStatementAST;
      Eat(tkSemicolon);

      branchPair := AllocNode(AN_PAIR);
      ASTLeft[branchPair] := labelsHead;
      ASTRight[branchPair] := stmtNode;

      if ASTLeft[lastBranch] = -1 then
        ASTLeft[lastBranch] := branchPair
      else
      begin
        ASTRight[lastBranch] := AllocNode(AN_SEQ);
        lastBranch := ASTRight[lastBranch];
        ASTLeft[lastBranch] := branchPair;
      end;
    end;
  end;
  Expect(tkEnd, 'end');

  node := AllocNode(AN_CASE);
  ASTLeft[node] := condNode;
  ASTRight[node] := branchSeq;
  ValidateParsedCaseLabels(condNode, branchSeq);
  Result := node;
end;

{ ===== File-handle (Text) keyword IO dispatch =====
  When `Text` is in scope (the implicit-textfile unit was loaded by a `var f:
  Text` declaration), Write/WriteLn/Read/ReadLn with a Text-typed first argument
  are rewritten to calls into the textfile RTL (TextWrite/TextWriteLn/
  TextReadLn) instead of the console builtins. The console path is untouched when
  no `Text` record exists (IORecType('text') = REC_NONE), so the compiler
  self-host output is byte-identical. }

function EnumNameTableLit(eid: Integer): Integer;
{ An enum's `ord:name;` table as a string literal: StrEnum's and ValEnum's. }
var k, tblNode: Integer; tbl: AnsiString;
begin
  tbl := '';
  for k := 0 to EnumTypeValCount[eid] - 1 do
    tbl := tbl + AIntToStr(EnumValOrd[EnumTypeValBase[eid] + k]) + ':' +
           GetTokenStrFromRaw(EnumValNOff[EnumTypeValBase[eid] + k],
                              EnumValNLen[EnumTypeValBase[eid] + k]) + ';';
  tblNode := AllocNode(AN_STR_LIT);
  ASTSOffset[tblNode] := TokCharLen;
  ASTSLen[tblNode] := Length(tbl);
  ASTTk[tblNode] := Ord(tyAnsiString);
  if not TokCharFits(TokCharLen + Length(tbl)) then Error('token char pool overflow');
  for k := 1 to Length(tbl) do
  begin
    TokChars[TokCharLen] := tbl[k];
    Inc(TokCharLen);
  end;
  Result := tblNode;
end;

function EnumDestId(node: Integer): Integer;
{ The enum type a value read into `node` is a member of, or -1. }
begin
  Result := -1;
  if CProgramMode or PyExprMode or (IntToTypeKind(ASTTk[node]) = tyBoolean) then Exit;
  if not TypeIsOrdinal(IntToTypeKind(ASTTk[node])) then Exit;
  Result := NodeSemIdOf(node);
  if (Result >= EnumTypeCount) or ((Result >= 0) and (EnumTypeValCount[Result] <= 0)) then
    Result := -1;
end;

{ Convert one write value into a string-valued node for TextWrite. Strings pass
  through; integers go via StrInt(x, width), floats via StrFloat(x, width, dec) —
  the same builtin formatters the console Str(...) lowering uses. widthNode /
  decNode are AST expression nodes (-1 = default width 0 / decimals -1).

  `ctx` names the construct for diagnostics, because this is no longer only
  write(Text): ParseVarRecLiteralAST formats `[ x:8:2 ]` elements through here
  too, and a caller of THAT meeting `write(Text): unsupported argument type`
  would be told about a construct it did not write. The formatters themselves
  are in compiler/builtin/builtin.pas and are always loaded, so the old "add
  `uses textfile;` deps" hint was misleading from either call site and is gone.

  Every arm returns a STRING node, which is the whole reason phase 2 of
  feature-writeln-as-library needs no vtFormatted tag: an `array of const`
  element formatted here boxes as an ordinary managed string and every existing
  TVarRec consumer — sysutils.Format's FmtArg*, lib/rtl/libwriteln.pas, and any
  vendored FPC code doing `case VType of` — reads it with no change. }
function TextStrArg(exprNode, widthNode, decNode: Integer; const ctx: AnsiString): Integer;
var tk: TTypeKind; pi, eid, tblNode: Integer;
begin
  tk := IntToTypeKind(ASTTk[exprNode]);
  if (tk = tyCurrency) and not IsNodeArray(exprNode) then
  begin
    Result := PasCurText(exprNode, widthNode, decNode);
    Exit;
  end;
  if widthNode < 0 then widthNode := GenMakeIntLit(0);
  eid := -1;
  if (not CProgramMode) and (not PyExprMode) and (tk <> tyBoolean) then
    eid := NodeSemIdOf(exprNode);
  { A PChar is its TEXT, as on the console path (IR_WRITE's -3 sentinel). It
    fell into the ordinal arm below as an unsigned pointer, so `WriteLn(f, p)`
    and, with the Text unit pulled, `WriteLn(StdErr, p)` printed its ADDRESS.
    bug-a-a-text-write-prints-a-bare-float-in-natural-form-and-a-pchar-as-its-address }
  if IsNodePChar(exprNode) then
  begin
    pi := FindProc('PCharToString');
    if pi < 0 then Error(ctx + ': PCharToString not loaded');
    exprNode := GenMakeCall6(pi, Procs[pi].RetType, exprNode, -1, -1, -1, -1, -1);
    tk := tyAnsiString;
  end;
  if TypeIsFrozenString(tk) or (tk = tyAnsiString) then
  begin
    { A field width on a STRING used to be dropped here — silently, and for a
      LITERAL width too, so `write(f, s:5)` to a Text file wrote `ab` where FPC
      writes `   ab`. The value was handed straight through because a string
      needs no conversion; it still needs PADDING.
      bug-a-a-variable-field-width-is-refused-for-strings-and-needs-an-rtl-unit }
    pi := FindProc('StrStrW');
    if pi < 0 then Error(ctx + ': StrStrW not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, -1, -1, -1, -1);
  end
  else if tk = tyBoolean then
  begin
    { ...and a Boolean must print FPC's TRUE/FALSE, not the ordinal StrInt
      would give it. The stdout literal-width path has always branched to text
      (IRLowerBoolWrite); this one fell into the ordinal arm below. }
    pi := FindProc('StrBool');
    if pi < 0 then Error(ctx + ': StrBool not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, -1, -1, -1, -1);
  end
  else if TypeIsFloat(tk) and (decNode < 0) then
  begin
    { No decimals: FPC's SCIENTIFIC form, narrowed to the width, in the
      value's own precision (a Single has 9 fractional digits and a 2-digit
      exponent). This passed decimals -1 to StrFloat, whose natural form
      (`2.25`) no FPC write produces; the console path has always been right.
      bug-a-a-text-write-prints-a-bare-float-in-natural-form-and-a-pchar-as-its-address }
    pi := FindProc('StrFloatSciW');
    if pi < 0 then Error(ctx + ': StrFloatSciW not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode, widthNode,
                GenMakeIntLit(Ord(tk = tySingle)), -1, -1, -1);
  end
  else if TypeIsFloat(tk) then
  begin
    pi := FindProc('StrFloat');
    if pi < 0 then Error(ctx + ': StrFloat not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, decNode, -1, -1, -1);
  end
  else if (eid >= 0) and (eid < EnumTypeCount) and (EnumTypeValCount[eid] > 0) then
  begin
    { An ENUM is its member NAME, as on the console path (IRLowerEnumWrite,
      keyed on the same NodeSemIdOf). It fell into the ordinal arm below, so
      `Str(e, s)` and `WriteLn(f, e)` gave `1` where fpc gives `green`. The
      names go to StrEnum as one `ord:name;` literal appended to the token
      pool, as IRSyntheticConstStr does in ir.inc, tagged AnsiString so a
      large enum is not cut at a frozen string's 255.
      feature-b-writestr-and-readstr-are-missing-from-system }
    tblNode := EnumNameTableLit(eid);
    pi := FindProc('StrEnum');
    if pi < 0 then Error(ctx + ': StrEnum not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, tblNode, -1, -1, -1);
  end
  else if TypeIsOrdinal(tk) and (tk <> tyChar) then
  begin
    { An UNSIGNED value goes through the unsigned formatter — StrInt printed
      values >= 2^63 with a minus sign (tint642's testioqword). This read
      `tk = tyUInt64`, which is one of the four spellings of an 8-byte unsigned:
      `write(f, pu)` with `pu: PtrUInt` (tyNativeUInt) still printed -1. The
      stdout path has always keyed on `not TypeSigned`, and that is the whole
      rule — a narrower unsigned is zero-extended and formats the same either
      way, so there is nothing left for a width test to add. }
    if not TypeSigned(tk) then pi := FindProc('StrQWord')
    else pi := FindProc('StrInt');
    if pi < 0 then Error(ctx + ': StrInt not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, -1, -1, -1, -1);
  end
  else if tk = tyChar then
  begin
    { A Char is written as its CHARACTER, not its ordinal — which is exactly why
      the ordinal arm above excludes tyChar. Without this arm the exclusion fell
      straight through to the error below, so `write(f, 'a')` — a one-character
      literal IS a Char in Pascal — did not compile while `write(f, 'ab')` did.
      stdout has always accepted both. bug-p-writeln-text-rejects-char }
    pi := FindProc('StrChar');
    if pi < 0 then Error(ctx + ': StrChar not loaded');
    Result := GenMakeCall6(pi, Procs[pi].RetType, exprNode,
                widthNode, -1, -1, -1, -1);
  end
  else
  begin
    Error(ctx + ': unsupported argument type (string/Char/integer/float only)');
    Result := exprNode;
  end;
end;

function TextRestMore: Boolean;
{ another argument of a Read or Write follows }
begin
  if StdBareRest = 1 then Result := CurTok.Kind <> tkRParen
  else Result := (StdBareRest = 0) and Eat(tkComma);
  if StdBareRest = 1 then StdBareRest := 0;
end;

procedure TextRestEnd;
begin
  if StdBareRest = 2 then StdBareRest := 0 else Expect(tkRParen, ')');
end;

function StdRedirSym(const lo: AnsiString): Integer;
{ Input or Output of textfile, when the source opens it as something else and a
  Read or Write names no file; -1 to go by the console. A Read goes by textfile
  wherever there is an operating system: the console reader knows no reals, does
  not look for a number on the next line and takes garbage for 0.
  bug-p-console-reads-stop-at-the-end-of-the-line }
var i: Integer;
begin
  Result := -1;
  if not PasSourceNow then Exit;
  if (not StdRedirect) and ((TargetPlatform = PLATFORM_ESP) or (lo <> 'input')) then Exit;
  if FindProc('TextWriteLn') < 0 then Exit;
  for i := 0 to SymCount - 1 do
    if (Syms[i].Kind = skGlobal) and (SymUnitIdx[i] >= 0) and CaseEqual(Syms[i].Name, lo) then
      if CaseEqual(Strs[SymUnitIdx[i]].Text, 'textfile') then begin Result := i; Exit; end;
end;

{ Rewrite `write[ln](f, v0, v1, ...)` over a Text handle into a sequence of
  TextWrite calls; for writeln the final value goes through TextWriteLn so the
  newline lands once after the last value.

  `fileNode` is the handle DESIGNATOR, already parsed and already consumed by
  the caller, and it is cloned per call because the AST is a tree. It used to be
  a Syms[] index, which is why a Text FIELD was not recognised as a handle at
  all: the console path took the call, `WriteLn(F, x)` printed the Text record
  to stdout and left the file empty, exit 0. See IOHandleDesigAt.
  bug-p-a-text-file-reached-through-a-field-is-not-recognised-as-a-file-handle }
function ParseTextWriteRest(isLn: Boolean; fileNode: Integer): Integer;
{ StdBareRest = 1: no file and so no comma before the first argument }
var
  procWrite, procWriteLn, callNode, sNode, exprNode: Integer;
  width, decw, headSeq, tailSeq, lastCall, emptyStr, newSeq: Integer;
begin
  procWrite := FindProc('TextWrite');
  procWriteLn := FindProc('TextWriteLn');
  if (procWrite < 0) or (procWriteLn < 0) then
    Error('write(Text): textfile RTL not loaded');
  headSeq := -1; tailSeq := -1; lastCall := -1;
  while TextRestMore do
  begin
    ParseExpr; exprNode := SemBoolAsBoolean(CurASTNode);   { a sized boolean renders as TRUE/FALSE }
    exprNode := VariantToTk(exprNode, tyAnsiString);
    { :width[:decimals] — ordinary integer expressions (FPC-legal), -1 = absent }
    width := -1; decw := -1;
    if CurTok.Kind = tkColon then
    begin
      Next;
      ParseExpr; width := CurASTNode;
      if CurTok.Kind = tkColon then
      begin
        Next;
        ParseExpr; decw := CurASTNode;
      end;
    end;
    sNode := TextStrArg(exprNode, width, decw, 'write(Text)');
    callNode := GenMakeCall6(procWrite, tyUnknown, CloneAST(fileNode),
                             sNode, -1, -1, -1, -1);
    newSeq := GenMakeSeq(callNode, -1);
    if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
    tailSeq := newSeq;
    lastCall := callNode;
  end;
  TextRestEnd;
  if isLn then
  begin
    if lastCall >= 0 then
      ASTIVal[lastCall] := procWriteLn   { last value carries the newline }
    else
    begin
      { writeln(f) with no values — newline only. An empty string literal
        (SLen=0) feeds TextWriteLn so just the '\n' is emitted. }
      emptyStr := AllocNode(AN_STR_LIT);
      ASTSOffset[emptyStr] := 0; ASTSLen[emptyStr] := 0; ASTTk[emptyStr] := Ord(tyString);
      callNode := GenMakeCall6(procWriteLn, tyUnknown, CloneAST(fileNode),
                               emptyStr, -1, -1, -1, -1);
      headSeq := GenMakeSeq(callNode, -1);
    end;
  end;
  if headSeq = -1 then headSeq := GenMakeSeq(-1, -1);  { write(f) no values: no-op }
  Result := headSeq;
end;

{ Rewrite `read[ln](f, dest0, dest1, ...)` over a Text handle into textfile RTL
  calls (one per destination). Every arm is CURSOR-PRESERVING — it stops where
  FPC stops and leaves the delimiter parked: a NUMERIC destination takes one
  whitespace-delimited token (TextReadNumTok), a STRING destination reads up to
  but not over the line terminator (TextReadStrTo), a CHAR destination takes
  exactly one character (TextReadChar). `readln` is then simply "and then step
  over the rest of the line", one unconditional TextReadLn after the
  destinations, whatever they were — the per-arm special case that used to
  decide whether to emit it is deleted, not adjusted, which is the tell that
  this was one defect and not three (normalise-dont-special-case.md).
  Measured against FPC 3.2.2, VALUE and CURSOR alike:
  test/test_read_text_value_cursor.pas.

  `fileNode` is the handle DESIGNATOR, already consumed by the caller, cloned
  per use -- see ParseTextWriteRest's note on why it is not a Syms[] index. }
function ParseTextReadRest(isLn: Boolean; fileNode: Integer): Integer;
var procRead, procVal, procReadChar, procNumTok, procStrTo: Integer;
    callNode, destNode, headSeq, tailSeq, newSeq: Integer;
    trTmpSym, trCodeSym, trValTmp, trIdent, trAsn: Integer;
    trTk: TTypeKind;
begin
  procRead := FindProc('TextReadLn');
  if procRead < 0 then Error('read(Text): textfile RTL not loaded');
  procNumTok := FindProc('TextReadNumTok');
  if procNumTok < 0 then Error('read(Text): TextReadNumTok not in the textfile RTL');
  procStrTo := FindProc('TextReadStrTo');
  if procStrTo < 0 then Error('read(Text): TextReadStrTo not in the textfile RTL');
  headSeq := -1; tailSeq := -1;
  while TextRestMore do
  begin
    ParseExpr; destNode := CurASTNode;
    trTk := IntToTypeKind(ASTTk[destNode]);
    if EnumDestId(destNode) >= 0 then
    begin
      { an enum is read by its member name }
      procVal := FindProc('ReadEnumName');
      if procVal < 0 then Error('read(Text): ReadEnumName not loaded');
      trTmpSym := AllocVar('', tyAnsiString);
      callNode := GenMakeCall6(procNumTok, tyUnknown, CloneAST(fileNode),
                               GenMakeIdent(trTmpSym, tyAnsiString), -1, -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
      trAsn := AllocNode(AN_ASSIGN);
      ASTLeft[trAsn] := destNode;
      ASTRight[trAsn] := GenMakeCall6(procVal, tyInt64, GenMakeIdent(trTmpSym, tyAnsiString),
                                      EnumNameTableLit(EnumDestId(destNode)), -1, -1, -1, -1);
      newSeq := GenMakeSeq(trAsn, -1);
      ASTRight[tailSeq] := newSeq; tailSeq := newSeq;
    end
    else if TypeIsFloat(trTk) or (trTk = tyCurrency) or (TypeIsOrdinal(trTk) and (trTk <> tyChar)) then
    begin
      { read(f, number): the RTL reads STRINGS — the dest slot used to be
        handed over AS an AnsiString handle, silently corrupting it (tint642's
        testioqword). So take one whitespace-delimited TOKEN into a hidden
        string (TextReadNumTok skips leading whitespace including line breaks
        and pushes the delimiter back, exactly as FPC scans a number), then
        Val it into the destination with the same dispatch as a Val statement
        (ValQWord for a QWord dest; Int64 temp for a narrow ordinal so the
        8-byte var write cannot overrun). A whole-LINE read here was the bug:
        Val wants the string to be the number and nothing else, so '42 3' and
        '42  ' both failed and left the destination at 0. }
      if trTk = tyCurrency then procVal := FindProc('ValCurr')
      else if TypeIsFloat(trTk) then procVal := FindProc('ValFloat')
      else if trTk = tyUInt64 then procVal := FindProc('ValQWord')
      else procVal := FindSystemProc('Val');
      if procVal < 0 then Error('read(Text): Val builtin not loaded');
      trTmpSym := AllocVar('', tyAnsiString);
      trCodeSym := AllocVar('', tyInteger);
      callNode := GenMakeCall6(procNumTok, tyUnknown, CloneAST(fileNode),
                               GenMakeIdent(trTmpSym, tyAnsiString), -1, -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
      trValTmp := -1;
      if TypeIsOrdinal(trTk) and (trTk <> tyUInt64) and (TypeSlotSize(trTk) < 8) then
        trValTmp := AllocVar('', tyInt64)
      else if trTk = tySingle then
        trValTmp := AllocVar('', tyDouble);
      if trValTmp >= 0 then
        callNode := GenMakeCall6(procVal, Procs[procVal].RetType,
                                 GenMakeIdent(trTmpSym, tyAnsiString),
                                 GenMakeIdent(trValTmp, Syms[trValTmp].TypeKind),
                                 GenMakeIdent(trCodeSym, tyInteger), -1, -1, -1)
      else
        callNode := GenMakeCall6(procVal, Procs[procVal].RetType,
                                 GenMakeIdent(trTmpSym, tyAnsiString),
                                 destNode,
                                 GenMakeIdent(trCodeSym, tyInteger), -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      ASTRight[tailSeq] := newSeq; tailSeq := newSeq;
      procVal := FindProc('TextReadNumDone');
      if procVal >= 0 then
      begin
        newSeq := GenMakeSeq(GenMakeCall6(procVal, tyUnknown, GenMakeIdent(trTmpSym, tyAnsiString),
                                          GenMakeIdent(trCodeSym, tyInteger), -1, -1, -1, -1), -1);
        ASTRight[tailSeq] := newSeq; tailSeq := newSeq;
      end;
      if trValTmp >= 0 then
      begin
        trIdent := AllocNode(AN_IDENT);
        ASTIVal[trIdent] := trValTmp; ASTTk[trIdent] := Ord(Syms[trValTmp].TypeKind);
        trAsn := AllocNode(AN_ASSIGN);
        ASTLeft[trAsn] := destNode; ASTRight[trAsn] := trIdent;
        newSeq := GenMakeSeq(trAsn, -1);
        ASTRight[tailSeq] := newSeq; tailSeq := newSeq;
      end;
    end
    else if trTk = tyChar then
    begin
      { ONE character, through the RTL's TextReadChar — not a line-read plus
        [1], which is right for the first read and wrong for every one after
        it. It shares the cursor with every other reader (all drain f.Peek
        first), so `read(f, c)` then `readln(f, s)` gives the REST of the line
        in s, and a line terminator is an ordinary character the way FPC hands
        it over. Until the RTL half landed this arm raised an error rather than
        fall into the string branch below, whose `var AnsiString` slot would
        have written a string handle into ONE BYTE. }
      procReadChar := FindProc('TextReadChar');
      if procReadChar < 0 then
        Error('read(Text): TextReadChar not in the textfile RTL');
      callNode := GenMakeCall6(procReadChar, tyUnknown, CloneAST(fileNode),
                               destNode, -1, -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
    end
    else if TypeIsFrozenString(trTk) then
    begin
      { A FROZEN-string destination goes through a managed TEMP and is then
        ASSIGNED, because TextReadStrTo's parameter is `var s: AnsiString` and
        handing it a ShortString slot writes a managed string into inline
        [len][chars] storage. `readln(f, s)` on `s: ShortString` SEGFAULTED --
        at HEAD and on pin v405 alike, so it long predates the identity work
        this session did; fpc 3.2.2 prints the line. `string[32]` and `read`
        as well as `readln` are the same crash, and `s: string` escaped it only
        because this build spells that tyAnsiString (SizeOf 8) -- in a
        non-managed build it is tyString and lands here too, which is why the
        guard is TypeIsFrozenString and not a list of the two kinds that were
        observed to crash.

        THE CHAR ARM ABOVE PREDICTED THIS ONE, IN WRITING, and stopped one type
        short: "whose `var AnsiString` slot would have written a string handle
        into ONE BYTE". Same sentence, same slot, a wider destination -- so it
        did not write into one byte, it wrote a managed string through a frozen
        one. Fixed one arm of a double case; this is the sibling
        (normalise-dont-special-case.md).

        A TEMP AND AN ASSIGNMENT rather than a second RTL entry point, for the
        reason the NUMERIC arm above already works this way: the managed ->
        frozen conversion is one the assignment path already performs
        correctly, and adding a frozen-aware reader to the textfile RTL would
        be a second copy of a conversion that exists.
        bug-p-readln-from-a-text-file-into-a-frozen-string-segfaults }
      trTmpSym := AllocVar('', tyAnsiString);
      callNode := GenMakeCall6(procStrTo, tyUnknown, CloneAST(fileNode),
                               GenMakeIdent(trTmpSym, tyAnsiString), -1, -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
      trIdent := AllocNode(AN_IDENT);
      ASTIVal[trIdent] := trTmpSym; ASTTk[trIdent] := Ord(tyAnsiString);
      trAsn := AllocNode(AN_ASSIGN);
      ASTLeft[trAsn] := destNode; ASTRight[trAsn] := trIdent;
      newSeq := GenMakeSeq(trAsn, -1);
      ASTRight[tailSeq] := newSeq; tailSeq := newSeq;
    end
    else
    begin
      { A string destination reads up to but NOT over the terminator, so a
        second `read(f, s)` yields '' until a `readln` steps over it — TextReadLn
        here made `read` and `readln` lower identically, and the classic
        `read(f, s); readln(f)` idiom then skipped every other line. }
      callNode := GenMakeCall6(procStrTo, tyUnknown, CloneAST(fileNode),
                               destNode, -1, -1, -1, -1);
      newSeq := GenMakeSeq(callNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
    end;
  end;
  TextRestEnd;
  { `readln` means "and then through the end of the line", and now that EVERY
    arm leaves the cursor where FPC leaves it, that is one unconditional skip —
    no per-arm special case, `readln(f)` with no destinations is just the skip
    on its own. Measured against FPC 3.2.2 on 'ab'#10'cd'#10: two
    `readln(f, c)` give 'a' then 'c', not 'a' then 'b'; a bare `readln(f)` then
    `readln(f, s)` gives 'cd'; and on CRLF input TextReadStrTo stops at the CR
    while this skip steps over CR+LF. }
  if isLn then
  begin
    trTmpSym := AllocVar('', tyAnsiString);
    callNode := GenMakeCall6(procRead, tyUnknown, CloneAST(fileNode),
                             GenMakeIdent(trTmpSym, tyAnsiString), -1, -1, -1, -1);
    newSeq := GenMakeSeq(callNode, -1);
    if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
    tailSeq := newSeq;
  end;
  if headSeq = -1 then headSeq := GenMakeSeq(-1, -1);
  Result := headSeq;
end;

{ A Text-typed first argument? Only ever true once the implicit-textfile unit is
  loaded, so the console path is unaffected otherwise. Returns the file var sym
  or -1. }
{ CurTok is Tokens[TokPos - 1] (Next copies then increments), so the current
  token's index is TokPos - 1. }
function TextIOFileSym: Integer;
begin
  { `WriteLn(System.Output, x)` }
  if PasSourceNow and (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'System') and
     (Tokens[TokPos].Kind = tkDot) and (FindSym('System') < 0) and
     (TokenCaseEqual(TokPos + 1, 'output') or TokenCaseEqual(TokPos + 1, 'input') or
      TokenCaseEqual(TokPos + 1, 'erroutput') or TokenCaseEqual(TokPos + 1, 'stderr') or
      TokenCaseEqual(TokPos + 1, 'stdout') or TokenCaseEqual(TokPos + 1, 'stdin')) then
  begin
    Next; Next;
  end;
  Result := IOHandleSymAt(TokPos - 1, IORecType('text'));
end;

{ The FileRec twin of TextIOFileSym, and deliberately its exact shape — bare
  handle only (next token `,` or `)`), SymOwnRecOf rather than the type kind, so
  `var fs: array[0..1] of file of Integer` cannot be read as a handle. Both
  records are ambient once the textfile unit is loaded, so both questions have
  to be asked at every read/write site and neither may answer for the other. }
function FileIOFileSym: Integer;
begin
  Result := IOHandleSymAt(TokPos - 1, IORecType('filerec'));
end;

{ Bytes ONE `Read(f, v)` / `Write(f, v)` moves. This is the destination's own
  width, not the file's — they must be equal, and asking the destination is what
  lets the mismatch be REPORTED rather than silently reading four bytes into a
  one-byte variable. 0 = could not be sized here. }
function FileIOArgSize(node: Integer): Integer;
var tk: TTypeKind;
begin
  Result := 0;
  if node < 0 then Exit;
  tk := IntToTypeKind(ASTTk[node]);
  if TypeIsFrozenString(tk) then
  begin
    if ASTKind[node] = AN_IDENT then
    begin
      { THE KIND AND THE CAPACITY MUST COME OUT OF THE SAME RECORD, and until now
        they did not: the capacity was read off the SYMBOL and the kind off the
        NODE. An ident node for a frozen string carries the legacy overloaded
        `tyString` -- measured, not assumed: `nodeTk=4 symTk=25 symCap=10` for
        `t: string[10]`. SizeOfSlot then sized a shortstring with an EIGHT-byte
        length prefix and answered 24 where SizeOf, the file's own element and
        fpc all say 11, so `Write(f, t)` was refused with a width nothing in the
        program agrees with.

        THE BUG IS INVISIBLE ABOVE 255 AND THAT IS THE WHOLE TELL. `string[N]`
        is tyShortString for N <= 255 (one-byte prefix) and tyFixedString above
        it (eight-byte prefix, ParseTypeKind's own bound). tyString's prefix is
        eight, so for N > 255 the wrong kind and the right kind agree by
        coincidence: `file of string[256]` and `file of string[300]` compile and
        always did, while `file of string[10]` is refused. A reader who reaches
        for the big case first finds the feature working.

        This is the LAYOUT half of the frozen-string question, not the size
        half, and a size assertion cannot see it -- every path that COPIES a
        shortstring normalises, so sizes agree exactly where the layouts do not.
        Reading the kind from the symbol is what makes the two arguments
        describe one variable; it is not a widening, and the guard keeps the
        arm's population identical by refusing to move a symbol that is not
        itself a frozen string.
        bug-p-file-of-string-n-refuses-with-a-width-sizeof-contradicts }
      if (ASTIVal[node] >= 0) and (ASTIVal[node] < SymCount) and
         TypeIsFrozenString(Syms[ASTIVal[node]].TypeKind) then
        tk := Syms[ASTIVal[node]].TypeKind;
      Result := SizeOfSlot(tk, SymStrCap[ASTIVal[node]]);
    end;
  end
  else
    Result := TypeStorageSize(tk, ResolveNodeRec(node));
end;

{ Rewrite `read(f, a, b)` / `write(f, a, b)` over a `file of T` handle into one
  RTL call per argument. ONE CALL PER ARGUMENT IS THE SEMANTICS, not an
  implementation choice: each moves exactly one record and advances the cursor,
  which is what makes `Read(f, a, b)` read the next TWO records.

  There is no `readln`/`writeln` here and there must not be: a line terminator
  is a text concept and a record file has no lines. FPC refuses `writeln` on a
  typed file for the same reason, and so does the caller below.
  feature-pascal-typed-and-untyped-files }
function ParseFileIORest(isWrite: Boolean; fileSym: Integer): Integer;
var procIO, callNode, destNode, headSeq, tailSeq, newSeq: Integer;
    szNode, sz, declSz: Integer;
    tmpSym, tmpIdent, asnNode: Integer;
    elemTk, argTk: TTypeKind;
begin
  Next;  { consume the file identifier }
  if isWrite then procIO := FindProc('FileWriteRec')
  else procIO := FindProc('FileReadRec');
  if procIO < 0 then Error('read/write(file): the textfile RTL is not loaded');
  declSz := SymFileRecSize[fileSym];
  headSeq := -1; tailSeq := -1;
  while Eat(tkComma) do
  begin
    ParseExpr; destNode := CurASTNode;
    sz := FileIOArgSize(destNode);
    elemTk := IntToTypeKind(SymFileElemTk[fileSym]);
    argTk := IntToTypeKind(ASTTk[destNode]);
    { A WRITE takes an EXPRESSION and the callee takes it by REFERENCE, so it goes
      through a temp of the ELEMENT type — which both converts it and gives it an
      address. That is why the element KIND is carried beside the width:
      narrowing needs to know signed from unsigned, and a width cannot say.
      A READ has no such arm on purpose — its argument is the destination,
      converting one would write the record into a temp nobody reads, and FPC
      rejects a mismatched destination too.

      UNCONDITIONAL FOR AN ORDINAL/FLOAT ELEMENT, and it did not start that way.
      It was gated on `(sz <> declSz) or (kind <> elemkind)`, on the reasoning —
      written into the comment that used to be here — that "`Write(f, 42)` and
      `Write(f, i * 10)` are both Int64 here". The second is; THE FIRST IS NOT.
      A bare literal is tyInteger at 4 bytes, so for a `file of Integer` it
      matched on both counts, took no temp, and reached IRLowerAddress as an
      AN_INT_LIT — `IR_UNSUPPORTED: frontend could not lower AST node (kind 1)`.
      The comment asserted a fact about the world that the code was not checking,
      which is the disagreement CLAUDE.md says to settle before touching either.
      Settled by DELETING the condition rather than adding a not-addressable
      disjunct: an addressability test would have to enumerate the storage node
      kinds and would drift from IRLowerAddress's own list, whereas always
      taking the temp needs no such list and costs one slot and one move.
      An expression whose type is not ordinal/float still takes no temp and is
      still refused below by the width check, which is what rejects
      `Write(f, someAnsiString)` to a `file of Integer`. }
    if isWrite and (declSz > 0) and (SymFileElemTk[fileSym] > 0) and
       (TypeIsOrdinal(elemTk) or TypeIsFloat(elemTk) or (elemTk = tyCurrency)) and
       (TypeIsOrdinal(argTk) or TypeIsFloat(argTk) or (argTk = tyCurrency)) then
    begin
      tmpSym := AllocVar('', elemTk);
      tmpIdent := AllocNode(AN_IDENT);
      ASTIVal[tmpIdent] := tmpSym; ASTTk[tmpIdent] := Ord(elemTk);
      asnNode := AllocNode(AN_ASSIGN);
      ASTLeft[asnNode] := tmpIdent; ASTRight[asnNode] := destNode;
      newSeq := GenMakeSeq(asnNode, -1);
      if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
      tailSeq := newSeq;
      destNode := GenMakeIdent(tmpSym, elemTk);
      sz := declSz;
    end;
    if sz <= 0 then
      Error('read/write(file): this argument''s type has no known size');
    { The type check FPC does at the same place. An untyped `file` lands here
      too and is refused by the same test, which is correct: FPC allows only
      BlockRead/BlockWrite on one, and its 128-byte block will not match any
      ordinary variable. }
    if (declSz > 0) and (sz <> declSz) then
      Error('read/write(file): the variable is ' + AIntToStr(sz) +
            ' bytes and the file''s element type is ' + AIntToStr(declSz));
    szNode := AllocNode(AN_INT_LIT);
    ASTIVal[szNode] := sz; ASTTk[szNode] := Ord(tyInteger);
    callNode := GenMakeCall6(procIO, tyUnknown, GenMakeIdent(fileSym, tyRecord),
                             destNode, szNode, -1, -1, -1);
    newSeq := GenMakeSeq(callNode, -1);
    if headSeq = -1 then headSeq := newSeq else ASTRight[tailSeq] := newSeq;
    tailSeq := newSeq;
  end;
  Expect(tkRParen, ')');
  if headSeq = -1 then headSeq := GenMakeSeq(-1, -1);   { read(f) / write(f): no-op }
  Result := headSeq;
end;

function ParseReadArgsAST(isLn: Boolean): Integer;
{ readln/read(target, ...): each target is an lvalue (ident/field/index). The
  args are kept as an AN_ARG chain; IR lowering takes each one's address and
  parses a value from the line buffer by the target's type. }
var node, argNode, lastArg, fileSym: Integer;
    raDest, raEid, raTmpSym, raTmpIdent, raAsn, raSeq, raHead, raTail: Integer;
begin
  node := AllocNode(AN_READLN);
  if not isLn then ASTKind[node] := AN_READ;
  ASTLeft[node] := -1;
  raHead := -1; raTail := -1;
  if CurTok.Kind <> tkLParen then
  begin
    fileSym := StdRedirSym('input');
    if fileSym >= 0 then
    begin
      StdBareRest := 2;
      Result := ParseTextReadRest(isLn, GenMakeIdent(fileSym, tyRecord));
      Exit;
    end;
  end;
  if CurTok.Kind = tkLParen then
  begin
    Next;
    { read[ln](f, ...) over a Text handle → textfile RTL }
    fileSym := TextIOFileSym;
    if fileSym >= 0 then
    begin
      Next;                    { consume the Text file identifier }
      Result := ParseTextReadRest(isLn, GenMakeIdent(fileSym, tyRecord));
      Exit;
    end;
    { ...and the same over a handle reached through a FIELD (`r.F`, `Self.F`, a
      bare implicit-Self field), which has no Syms[] row for TextIOFileSym to
      find. Parsed with the expression parser rather than more token surgery:
      IOHandleDesigAt has already established that what follows is a designator
      of Text type ending at the separator. }
    if IOHandleDesigAt(TokPos - 1, IORecType('text')) then
    begin
      ParseExpr;
      Result := ParseTextReadRest(isLn, CurASTNode);
      Exit;
    end;
    { read(f, ...) over a `file of T` handle → the record RTL. `readln` has no
      meaning on a record file and FPC refuses it. }
    fileSym := FileIOFileSym;
    if fileSym >= 0 then
    begin
      if isLn then Error('readln is not defined for a typed or untyped file (use read)');
      Result := ParseFileIORest(False, fileSym);
      Exit;
    end;
    fileSym := StdRedirSym('input');
    if fileSym >= 0 then
    begin
      StdBareRest := 1;
      Result := ParseTextReadRest(isLn, GenMakeIdent(fileSym, tyRecord));
      Exit;
    end;
    lastArg := -1;
    repeat
      ParseExpr;
      raDest := CurASTNode;
      { A FROZEN-string target reads into a managed TEMP and is ASSIGNED after,
        exactly as the Text-file reader's frozen arm does — one rule, two
        statements, rather than two spellings of a conversion.

        EmitReadVarParse has no frozen arm at all. Its `tyString` case writes a
        QWORD length at [dest] and the characters at dest+8, which is the
        WORD-prefix layout; a ShortString is [len:byte][chars] and read that
        way, so `ReadLn(s)` on input 'abc' left Length(s) = 3 (the low byte of
        the qword, right by accident) with the characters at s[8], s[9] and
        s[10]. Measured 2026-09-06 against fpc 3.2.2, which puts them at s[1].
        A silent wrong VALUE with no diagnostic, and no capacity clamp either —
        a line longer than the declared `string[N]` writes past the slot.

        FIXED HERE AND NOT IN THE BACKENDS because there are SIX of them and
        the conversion already exists: routing the destination through
        tyAnsiString means every backend's read parser only ever sees the
        managed case, which each of them already gets right, and the
        managed->frozen narrowing is the assignment path's job. Six inline-asm
        arms carrying a prefix-width rule is the shape that had already gone
        wrong once here.

        NOTE FOR WHOEVER PRUNES: this makes EmitReadVarParse's `tyString` arm
        unreachable FROM SOURCE in every backend, since `string` is tyAnsiString
        in a managed build and goes through this temp in a frozen one. It is NOT
        deleted here — that would be deleting code believed rather than measured
        to be dead, and this session did not measure the five non-x86 copies.
        bug-p-read-into-a-frozen-string-uses-the-wrong-prefix-width }
      raEid := EnumDestId(raDest);
      if (raEid >= 0) and (FindProc('ReadEnumName') < 0) then
      begin
        if not TargetIsEspClass then      { there the read is a no-op }
          Error('reading an enum from the console here needs ReadLn(Input, ...)');
        raEid := -1;
      end;
      if (raEid >= 0) and not (isLn and (CurTok.Kind = tkRParen)) then
        Error('an enum is read from the console only as the last item of a ReadLn '
              + '(or through ReadLn(Input, ...))');
      if (raEid >= 0) or TypeIsFrozenString(IntToTypeKind(ASTTk[raDest])) then
      begin
        raTmpSym := AllocVar('', tyAnsiString);
        raTmpIdent := AllocNode(AN_IDENT);
        ASTIVal[raTmpIdent] := raTmpSym; ASTTk[raTmpIdent] := Ord(tyAnsiString);
        raAsn := AllocNode(AN_ASSIGN);
        ASTLeft[raAsn] := raDest;
        ASTRight[raAsn] := raTmpIdent;
        if raEid >= 0 then      { by its member name }
          ASTRight[raAsn] := GenMakeCall6(FindProc('ReadEnumName'), tyInt64, raTmpIdent,
                                          EnumNameTableLit(raEid), -1, -1, -1, -1);
        raSeq := GenMakeSeq(raAsn, -1);
        if raHead = -1 then raHead := raSeq else ASTRight[raTail] := raSeq;
        raTail := raSeq;
        raTmpIdent := AllocNode(AN_IDENT);
        ASTIVal[raTmpIdent] := raTmpSym; ASTTk[raTmpIdent] := Ord(tyAnsiString);
        raDest := raTmpIdent;
      end;
      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := raDest;
      if lastArg = -1 then
        ASTLeft[node] := argNode
      else
        ASTRight[lastArg] := argNode;
      lastArg := argNode;
    until not Eat(tkComma);
    Expect(tkRParen, ')');
  end;
  { the read itself first, then the temp -> destination stores, in the order
    the destinations were written }
  if raHead >= 0 then Result := GenMakeSeq(node, raHead)
  else Result := node;
end;

function ParsewriteArgsAST(isLn: Boolean): Integer;
var
  node, argNode, lastArg, exprNode, vidx, widthVal, decimalsVal: Integer;
begin
  node := AllocNode(AN_WRITE);
  if isLn then ASTKind[node] := AN_WRITELN;

  { SAY ONCE that this statement will emit nothing, on the profiles where the
    backend drops it. The no-op itself is intended and documented
    (docs/targets/esp32.md:70, "writeln/readln are intentionally no-ops --
    there is no console"); the SILENCE is the defect. Measured 2026-09-18:
    an empty program and a writeln hello-world compile BYTE-IDENTICALLY for
    --esp-profile=bare on both esp32c3 and esp32s3, with `ok:` and exact byte
    counts either way -- the same signature CLAUDE.md names for the ENOSPC
    case, where `ok:` plus byte counts is not evidence anything was emitted.

    CurrentUnitIdx = -1 restricts this to the MAIN PROGRAM. Without it the
    linked RTL's own writeln calls fire it and every ESP compile warns,
    including a program with no console output at all -- measured, that was
    the first cut of this warning and it was useless.

    ONE CONDITION, MATCHING BOTH BACKEND ARMS. It was spelled out per-arch
    when this landed, because the two arms asked DIFFERENT questions and
    simplifying would have hidden that. They now both ask TargetPlatform,
    per the ruling at ir_codegen.inc:1374 ("TargetPlatform is the axis;
    EspBareBoot is one input to it"), so one predicate is honest here.

    BUT THE PREDICATE THAT DECIDES WHETHER TO WARN AND THE PREDICATE THAT
    DECIDES WHAT TO SAY ARE DIFFERENT AXES, and collapsing them is how this
    warning came to be TRUE ABOUT THE BEHAVIOUR AND FALSE ABOUT THE REASON on
    one of the two profiles it covers. TargetPlatform is right for the first:
    nothing is emitted on either profile. It is wrong for the second, because
    "there is no console" is a fact about BARE. On the IDF profile there IS a
    console -- `esp_rom_printf`, which the IDF link resolves, which
    docs/targets/esp32.md's Mode 2 section documents, and which
    examples/esp32/hello-c3 ships as a buildable project that prints on a real
    C3 under qemu. Until 2026-09-19 an IDF user was told their chip had no
    console and pointed at a bullet that says "Notes for the BARE profile"
    three lines above it.

    That is the stale-hazard shape from CLAUDE.md, not an ordinary wrong fact:
    a warning is written to STOP a reader, it succeeds, and a reader who stops
    generates nothing that could reveal it was wrong. So the message splits on
    EspBareBoot even though the behaviour does not.

    THE REMEDY IS NAMED BY SECTION AND NOT BY LINE NUMBER, deliberately: four
    places in this tree cite "esp32.md:70" and a doc line number is exactly the
    citation that goes stale without erroring -- it points somewhere. A section
    heading survives an edit above it.
    bug-a-writeln-diverges-between-the-two-esp-backends-on-the-idf-profile

    SUPERSEDED FOR THE IDF PROFILE, 2026-09-20, AND THE WHOLE POINT OF THE
    PARAGRAPH ABOVE IS WHY THIS EDIT EXISTS AT ALL. The behaviour changed: on
    ESP-IDF, Write now goes to PXXSysWrite -> the libc stdout stream (putchar
    per byte; fd 1 is not a POSIX fd under IDF), so `WriteLn` PRINTS. It is
    asserted by booting both chips and diffing UART against an x86-64 oracle
    (test/test_esp_idf_writeln_end.pas, the test-esp-idf target).
    So the IDF arm of this warning became FALSE -- and it is exactly the
    failure it was written about, one turn later: a warning is written to STOP
    a reader, it succeeds, and a reader who stops generates nothing that could
    reveal it was wrong. It is removed rather than reworded, because there is
    nothing left to warn about on that profile.
    BARE IS UNCHANGED and still warns: no console, no libc, UART is MMIO in
    user code. What would retire THAT arm is a bare console, not a measurement. }
  if (CurrentUnitIdx = -1) and (not EspWriteNoopWarned) and
     (TargetPlatform = PLATFORM_ESP) and EspBareBoot then
  begin
    EspWriteNoopWarned := True;
    Warn('write/writeln emits nothing on the bare ESP profile: there is no '
      + 'console. Write to the UART from your own code (docs/targets/'
      + 'esp32.md, "Mode 1: Bare metal"), or build a hosted image with '
      + '--platform=posix.');
  end;

  if CurTok.Kind <> tkLParen then
  begin
    vidx := StdRedirSym('output');
    if vidx >= 0 then
    begin
      StdBareRest := 2;
      Result := ParseTextWriteRest(isLn, GenMakeIdent(vidx, tyRecord));
      Exit;
    end;
  end;
  if CurTok.Kind = tkLParen then
  begin
    Next;
    { write[ln](f, ...) over a Text handle → textfile RTL (must precede the
      StdErr/console handling; a Text var is never the StdErr const). }
    vidx := TextIOFileSym;
    if vidx >= 0 then
    begin
      Next;                    { consume the Text file identifier }
      Result := ParseTextWriteRest(isLn, GenMakeIdent(vidx, tyRecord));
      Exit;
    end;
    { ...and a handle reached through a FIELD — see the read twin. }
    if IOHandleDesigAt(TokPos - 1, IORecType('text')) then
    begin
      ParseExpr;
      Result := ParseTextWriteRest(isLn, CurASTNode);
      Exit;
    end;
    { write(f, ...) over a `file of T` handle → the record RTL, same placement
      rule as the Text arm above: before StdErr and before the console path. }
    vidx := FileIOFileSym;
    if vidx >= 0 then
    begin
      if isLn then Error('writeln is not defined for a typed or untyped file (use write)');
      Result := ParseFileIORest(True, vidx);
      Exit;
    end;
    lastArg := -1;
    if CurTok.Kind = tkIdent then
    begin
      vidx := FindSym(CurTok.SVal);
      if (vidx >= 0) and (Syms[vidx].Kind = skConst) and (Syms[vidx].TypeKind = tyInteger) and (Syms[vidx].Name = 'StdErr') then
      begin
        Next;
        { Route this write to fd 2. ASTIVal on the WRITE node carries the target
          fd (0/absent = stdout); codegen threads it to the write syscalls. }
        ASTIVal[node] := Syms[vidx].ConstVal;
        { `WriteLn(StdErr)` alone is the newline to stderr, as in FPC. It was
          refused with "expected expression", because the argument loop below
          always parses at least one. }
        if not Eat(tkComma) then
        begin
          Expect(tkRParen, ')');
          Result := node;
          Exit;
        end;
      end;
    end;
    if ASTIVal[node] = 0 then
    begin
      vidx := StdRedirSym('output');
      if vidx >= 0 then
      begin
        StdBareRest := 1;
        Result := ParseTextWriteRest(isLn, GenMakeIdent(vidx, tyRecord));
        Exit;
      end;
    end;
    repeat
      ParseExpr; exprNode := ProcValueCalled(CurASTNode);
      { a sized boolean prints TRUE/FALSE, not its ordinal -- normalised here
        rather than taught to the renderer, see SemBoolAsBoolean }
      exprNode := SemBoolAsBoolean(exprNode);
      exprNode := VariantToTk(exprNode, tyAnsiString);   { a Variant is written as its text }
      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := exprNode;
      { Parse optional :width[:decimals] format specifiers. Literal (or
        const-folded) widths keep the classic path: codegen reads them off
        the WRITE arg node (ASTIVal/ASTSOffset). A VARIABLE width/decimals
        (FPC-legal, e.g. writeln(x:w:d)) can't ride those literal slots, so
        the value is pre-formatted through the same StrInt/StrFloat builtins
        the Str(...) lowering uses and written as a plain string. }
      widthVal := -1; decimalsVal := -1;
      if CurTok.Kind = tkColon then
      begin
        Next;
        ParseExpr; widthVal := CurASTNode;
        if CurTok.Kind = tkColon then
        begin
          Next;
          ParseExpr; decimalsVal := CurASTNode;
        end;
      end;
      if ((widthVal < 0) or (ASTKind[widthVal] = AN_INT_LIT)) and
         ((decimalsVal < 0) or (ASTKind[decimalsVal] = AN_INT_LIT)) then
      begin
        { literal path: stash the raw values on the arg node as before }
        if widthVal < 0 then ASTIVal[argNode] := 0
        else ASTIVal[argNode] := ASTIVal[widthVal];
        if decimalsVal < 0 then ASTSOffset[argNode] := -1
        else ASTSOffset[argNode] := ASTIVal[decimalsVal];
      end
      else
      begin
        { variable width/decimals: pre-format to a string node }
        { Strings, Chars and Booleans have formatters too (StrStrW / StrChar /
          StrBool) — they were simply not routed, so a VARIABLE width was
          refused for exactly the types the LITERAL-width path handles inline.
          Two paths disagreeing about what is writable, the recurring shape.
          bug-a-a-variable-field-width-is-refused-for-strings-and-needs-an-rtl-unit }
        if not (TypeIsFloat(IntToTypeKind(ASTTk[exprNode])) or
                TypeIsOrdinal(IntToTypeKind(ASTTk[exprNode])) or
                TypeIsFrozenString(IntToTypeKind(ASTTk[exprNode])) or
                (IntToTypeKind(ASTTk[exprNode]) = tyAnsiString)) then
          Error('write: a variable field width needs a string, Char, Boolean, '
                + 'integer or float value');
        ASTLeft[argNode] := TextStrArg(exprNode, widthVal, decimalsVal,
                                       'write');
        ASTIVal[argNode] := 0;
        ASTSOffset[argNode] := -1;
      end;
      if lastArg = -1 then
        ASTLeft[node] := argNode
      else
        ASTRight[lastArg] := argNode;
      lastArg := argNode;
    until not Eat(tkComma);
    Expect(tkRParen, ')');
  end;
  Result := node;
end;

function ParseBlockAST: Integer;
var
  seqNode, lastSeq, stmtNode, savedBlockId, wdPos: Integer;
begin
  savedBlockId := CurBlockId;
  if EnableLazyVar then
  begin
    if BlockCount >= MAX_BLOCK_IDS then Error('too many blocks');
    Inc(BlockCount);
    BlockParent[BlockCount] := CurBlockId;
    CurBlockId := BlockCount;
  end;

  seqNode := AllocNode(AN_SEQ);
  lastSeq := seqNode;
  while not (CurTok.Kind in [tkEnd, tkEOF, tkUntil]) do
  begin
    wdPos := TokPos;
    stmtNode := ParseStatementAST;
    Eat(tkSemicolon);
    { Watchdog: a statement that consumes no tokens would spin this loop forever
      (no progress, never reaching tkEnd). Bound it — turn an internal parser
      defect into a diagnostic instead of a hang (Error reports CurTok.Line).
      See bug-compiler-hang-on-nested-if-in-begin. }
    if TokPos <= wdPos then
      Error('internal parser bug: statement made no progress in block (would hang)');
    if ASTLeft[lastSeq] = -1 then
      ASTLeft[lastSeq] := stmtNode
    else
    begin
      ASTRight[lastSeq] := AllocNode(AN_SEQ);
      lastSeq := ASTRight[lastSeq];
      ASTLeft[lastSeq] := stmtNode;
    end;
  end;

  if EnableLazyVar then
  begin
    CurBlockId := savedBlockId;
  end;
  Result := seqNode;
end;

function OnClauseHere: Boolean;
{ `on E: TFoo do`, `on TFoo do`, `on U.TFoo do` at the start of a handler }
begin
  Result := (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'on') and
            (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
            (Tokens[TokPos + 1].Kind in [tkColon, tkDo, tkDot]);
end;

function ParseTryStatementAST: Integer;
var
  trySeq, tryLast, actionSeq, stmtNode, node: Integer;
  handlerHead, lastHandler, handlerNode, handlerVar, ci, recId: Integer;
  savedHandlerScope: Integer;
  handlerSymMark, hk, savedBare: Integer;
  handlerName, className: AnsiString;
begin
  savedBare := BareRaiseDepth;
  BareRaiseDepth := 0;
  { yield inside try/except/finally is rejected in v1 — track nesting so a yield
    anywhere within (body, handler, or finally) is caught. }
  Inc(GenTryDepth);
  trySeq := AllocNode(AN_SEQ);
  tryLast := trySeq;
  while not (CurTok.Kind in [tkExcept, tkFinally, tkEnd, tkEOF]) do
  begin
    stmtNode := ParseStatementAST;
    Eat(tkSemicolon);
    if ASTLeft[tryLast] = -1 then
      ASTLeft[tryLast] := stmtNode
    else
    begin
      ASTRight[tryLast] := AllocNode(AN_SEQ);
      tryLast := ASTRight[tryLast];
      ASTLeft[tryLast] := stmtNode;
    end;
  end;

  if CurTok.Kind = tkFinally then
  begin
    Next;
    actionSeq := ParseBlockAST;
    Expect(tkEnd, 'end');
    if (savedBare <> 0) and ((BareRaiseDepth = 0) or (savedBare < BareRaiseDepth)) then BareRaiseDepth := savedBare;
    node := AllocNode(AN_TRY_FINALLY);
  end
  else
  begin
    { the exception a handler is at work on, raised again under an inner
      try..except: both handlers would free it
      bug-p-a-bare-raise-in-a-try-part-within-a-handler-crashes }
    if (ExceptionHandlerParseDepth > 0) and (BareRaiseDepth = ExceptionHandlerParseDepth + 1) then
      Error('a raise without an expression is not possible in the try part of another try..except');
    BareRaiseDepth := savedBare;
    Expect(tkExcept, 'except');
    handlerHead := -1;
    lastHandler := -1;
    if OnClauseHere then
    begin
      while OnClauseHere do
      begin
        Next;
        ci := UnitQualifierAhead(TokPos - 1);   { `on U.EFoo do` }
        if ci >= 0 then begin Next; Next; end;
        if CurTok.Kind <> tkIdent then Error('on: expected handler variable');
        handlerName := CurTok.SVal;
        Next;
        if CurTok.Kind = tkColon then
        begin
          { `on E: TClass do` — named binder form. }
          Next;
          ci := UnitQualifierAhead(TokPos - 1);
          if ci >= 0 then begin Next; Next; end;
          if CurTok.Kind <> tkIdent then Error('on: expected class type');
          className := CurTok.SVal;
          Next;
        end
        else
        begin
          { `on TClass do` — binderless FPC/Delphi form (Synapse synautil's
            `except on Exception do ;`): the first ident IS the class; bind a
            hidden variable so the handler machinery stays uniform. }
          className := handlerName;
          handlerName := '__on_anon';
        end;
        if ci >= 0 then ci := FindUClassInUnit(className, ci);
        if ci < 0 then ci := FindUClass(className);
        if ci < 0 then Error('on: unknown exception class');
        recId := REC_UCLASS_BASE + ci;
        Expect(tkDo, 'do');
        { The binder is scoped to THIS handler, so mark before allocating it and
          unhash everything the handler declared once its body is parsed.

          It used to stay visible for the rest of the enclosing scope, and that
          was a use-after-free reachable through a name: `var e: TObject` beside
          `on E: TObject do` meant a later plain `e` resolved to the binder,
          which holds the exception object the handler has already destroyed.
          fpc prints the outer variable; we segfaulted. The leak is old and was
          MASKED until 99c416b54 made a nearer declaration outrank an exact-case
          one -- before that, `e` found the exact-case `e` and the binder was
          merely invisible rather than harmful. So a bisect lands on that commit
          and it is not the bug: it removed the mask.

          SymCount is deliberately NOT lowered, for SymRollbackTo's typed-const
          reason: ASTSOffset[handlerNode] below keeps handlerVar's INDEX, and
          the -O2 inliner reads it long after this parse. Only visibility ends
          here. Walking down is what makes each slot its bucket's head, the same
          invariant SymRollbackTo relies on, and SymHashBkt is read rather than
          recomputed from the name for the same reason it gives. }
        handlerSymMark := SymCount;
        { A HANDLER IS A SCOPE, and until this line nothing recorded that. Set
          BEFORE AllocVar because the binder is itself in the handler's scope --
          see CurHandlerScopeBaseP1 in defs.inc for the eight sites that made
          the omission visible. Saved and restored so nested handlers nest. }
        savedHandlerScope := CurHandlerScopeBaseP1;
        CurHandlerScopeBaseP1 := handlerSymMark + 1;
        handlerVar := AllocVar(handlerName, tyClass);
        Syms[handlerVar].RecName := recId;
        SymSyncTypeRef(handlerVar);
        Inc(ExceptionHandlerParseDepth);
        actionSeq := ParseStatementAST;
        Dec(ExceptionHandlerParseDepth);
        CurHandlerScopeBaseP1 := savedHandlerScope;
        for hk := SymCount - 1 downto handlerSymMark do
          if SymHashBkt[hk] >= 0 then
            SymHashHead[SymHashBkt[hk]] := SymHashPrev[hk];
        Eat(tkSemicolon);
        handlerNode := AllocNode(AN_EXC_HANDLER);
        ASTIVal[handlerNode] := recId;
        ASTSOffset[handlerNode] := handlerVar;
        ASTLeft[handlerNode] := actionSeq;
        if handlerHead = -1 then handlerHead := handlerNode
        else ASTRight[lastHandler] := handlerNode;
        lastHandler := handlerNode;
      end;
      if Eat(tkElse) then
      begin
        Inc(ExceptionHandlerParseDepth);
        actionSeq := ParseBlockAST;
        Dec(ExceptionHandlerParseDepth);
        handlerNode := AllocNode(AN_EXC_HANDLER);
        ASTIVal[handlerNode] := -1;
        ASTSOffset[handlerNode] := -1;
        ASTLeft[handlerNode] := actionSeq;
        ASTRight[lastHandler] := handlerNode;
        lastHandler := handlerNode;
      end;
    end
    else
    begin
      Eat(tkElse); { Untyped catch-all handler form. }
      Inc(ExceptionHandlerParseDepth);
      actionSeq := ParseBlockAST;
      Dec(ExceptionHandlerParseDepth);
      handlerNode := AllocNode(AN_EXC_HANDLER);
      ASTIVal[handlerNode] := -1;
      ASTSOffset[handlerNode] := -1;
      ASTLeft[handlerNode] := actionSeq;
      handlerHead := handlerNode;
    end;
    Expect(tkEnd, 'end');
    node := AllocNode(AN_TRY_EXCEPT);
    actionSeq := handlerHead;
  end;
  ASTLeft[node] := trySeq;
  ASTRight[node] := actionSeq;
  Dec(GenTryDepth);
  Result := node;
end;

function ParseAsmStatementAST: Integer;
var
  node, startOff, len: Integer;
begin
  AsmParseBody(startOff, len);
  node := AllocNode(AN_ASM);
  ASTLeft[node] := startOff;
  ASTRight[node] := len;
  Result := node;
end;

{ The operand of a `with` counts once, on entry: `with p^ do begin p := Next; ..`
  and `with a[i] do begin Inc(i); ..` stay on the record they began with, and
  `with F do` calls F once. Every member access shares the operand node, so an
  operand that can move or run goes into a hidden temporary: its address when it
  is a place, its value when it is a call's result.
  bug-p-a-with-operand-is-evaluated-at-every-member-access }
function WithOperandOnce(n: Integer; var assign: Integer): Integer;
var r, rec, savedRec, tmp, adr, der, rn, rem, btk, brec: Integer;
    tk: TTypeKind; isValue: Boolean;
begin
  Result := n;
  if (n < 0) or ASTIsPoisoned(n) or (ASTKind[n] = AN_IDENT) or IsNodeArray(n) then Exit;
  rec := ResolveNodeRec(n);
  if rec = REC_NONE then Exit;
  if IntToTypeKind(ASTTk[n]) = tyClass then
  begin
    tmp := AllocVar('', tyClass);
    Syms[tmp].RecName := rec;
    SymSyncTypeRef(tmp);
    assign := GenMakeAssign(GenMakeIdent(tmp, tyClass), n);
    Result := GenMakeIdent(tmp, tyClass);
    Exit;
  end;
  if IntToTypeKind(ASTTk[n]) <> tyRecord then Exit;
  r := n;
  while (ASTKind[r] = AN_FIELD) and (ASTLeft[r] >= 0) and
        (IntToTypeKind(ASTTk[ASTLeft[r]]) = tyRecord) and not IsNodeArray(ASTLeft[r]) do
    r := ASTLeft[r];
  if ASTKind[r] = AN_IDENT then Exit;
  isValue := ASTKind[r] in [AN_CALL, AN_VIRTUAL_CALL, AN_CALL_IND];
  if not isValue and (ASTKind[r] = AN_INDEX) then
  begin
    { an element of an array a call returned is a value too }
    adr := r;
    while (ASTKind[adr] = AN_INDEX) or (ASTKind[adr] = AN_FIELD) do adr := ASTLeft[adr];
    isValue := (ASTKind[adr] in [AN_CALL, AN_VIRTUAL_CALL, AN_CALL_IND]) and
               NodeIsFixedArrayCallResult(adr);
  end;
  if isValue then
  begin
    savedRec := LastTypeRecId;
    LastTypeRecId := rec;
    tmp := AllocVar('', tyRecord);
    LastTypeRecId := savedRec;
    Syms[tmp].RecName := rec;
    SymSyncTypeRef(tmp);
    assign := GenMakeAssign(GenMakeIdent(tmp, tyRecord), n);
    Result := GenMakeIdent(tmp, tyRecord);
    Exit;
  end;
  if not (ASTKind[r] in [AN_FIELD, AN_INDEX, AN_DEREF]) then Exit;
  adr := AllocNode(AN_ADDR);
  ASTLeft[adr] := n;
  ASTTk[adr] := Ord(tyPointer);
  tmp := AllocVar('', tyPointer);
  Syms[tmp].PtrElemTk := tyRecord;
  Syms[tmp].PtrElemRec := rec;
  SymSyncTypeRef(tmp);
  assign := GenMakeAssign(GenMakeIdent(tmp, tyPointer), adr);
  der := AllocNode(AN_DEREF);
  ASTLeft[der] := GenMakeIdent(tmp, tyPointer);
  tk := tyInteger; rn := REC_NONE;
  ResolveDerefShape(ASTLeft[der], tk, rn, rem, btk, brec);
  ASTSOffset[der] := rem;
  ASTSLen[der] := btk;
  ASTIVal[der] := rec;
  ASTTk[der] := Ord(tyRecord);
  Result := der;
end;

procedure DropNestSelfInWith;
{ In a nested routine the lifter wrote `__nestself.Fld` for a bare member of the
  method's class. Where the operand just pushed has a member of the name, that
  one is nearer: take the prefix off again, as far as the `with` reaches.
  bug-p-a-with-in-a-nested-routine-takes-the-classs-member }
var i, depth, ifs: Integer; inHead: Boolean; k: TTokenKind;
begin
  if (not PasSourceNow) or (TokPos < 1) then Exit;
  if FindSym('__nestself') < 0 then Exit;
  i := TokPos - 1;
  depth := 0; ifs := 0;
  inHead := Tokens[i - 1].Kind = tkComma;      { more operands before the `do` }
  while i + 2 < TokCount do
  begin
    k := Tokens[i].Kind;
    if inHead then
    begin
      if k = tkDo then inHead := False;
    end
    else if k in [tkBegin, tkCase, tkTry, tkRepeat, tkAsm] then Inc(depth)
    else if k in [tkEnd, tkUntil] then
    begin
      if depth = 0 then Exit;
      Dec(depth);
    end
    else if depth = 0 then
    begin
      if k in [tkSemicolon, tkExcept, tkFinally] then Exit;
      if k = tkIf then Inc(ifs)
      else if k = tkElse then
      begin
        if ifs = 0 then Exit;
        Dec(ifs);
      end;
    end;
    if (k = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 1].IVal = NEST_SELF_DOT) then
      if WithScopeTakesName(GetTokenStr(i + 2)) then
      begin
        RemoveTokens(i, 2);
        if i = TokPos - 1 then begin TokPos := i; Next; end;
      end;
    Inc(i);
  end;
end;

function ParseWithStatementAST: Integer;
var
  varNode, bodyNode, wAssign, wSeq: Integer;
begin
  ParseExpr;
  varNode := CurASTNode;

  { `with` needs something that HAS members. `with i do ;` over an Integer was
    accepted and did nothing -- the operand goes on WithStack and every bare
    name in the body simply fails to find a field on it, so the construct is
    inert rather than wrong. FPC says "Illegal expression".

    Inert is still worth a diagnostic: a `with` that silently scopes nothing is
    a whole block of code reading the wrong variables, and nothing points at
    it. Refused only for an ordinal or float operand, the shapes that can never
    have members -- a record, class, interface, object, pointer-to-record or
    variant all stay.
    bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong }
  if (not CProgramMode) and
     (TypeIsOrdinal(IntToTypeKind(ASTTk[varNode])) or
      TypeIsFloat(IntToTypeKind(ASTTk[varNode]))) and
     (ResolveNodeRec(varNode) < REC_UCLASS_BASE) then
    ErrorRecover('with needs a record, class or interface — '
                 + TypeKindSpelling(IntToTypeKind(ASTTk[varNode])) + ' has no members');

  { A side-effecting with-operand (`with TFTPSend.Create do` — ftpsend's
    helpers) must evaluate ONCE: every member access shares the operand node,
    and a shared CALL node re-compiles (re-creating the object) per access.
    Materialise class-typed call results into a hidden temp and let the body
    reference the temp; the assignment is prepended to the result. }
  wAssign := -1;
  varNode := WithOperandOnce(varNode, wAssign);

  if Eat(tkComma) then
  begin
    { Push with variable }
    WithStack[WithStackDepth] := varNode;
    Inc(WithStackDepth);
    DropNestSelfInWith;

    bodyNode := ParseWithStatementAST();

    { Pop }
    Dec(WithStackDepth);
  end
  else
  begin
    Expect(tkDo, 'do');

    { Push with variable }
    WithStack[WithStackDepth] := varNode;
    Inc(WithStackDepth);
    DropNestSelfInWith;

    bodyNode := ParseStatementAST;

    { Pop }
    Dec(WithStackDepth);
  end;

  if wAssign >= 0 then
  begin
    wSeq := AllocNode(AN_SEQ);
    ASTLeft[wSeq] := wAssign;
    ASTRight[wSeq] := AllocNode(AN_SEQ);
    ASTLeft[ASTRight[wSeq]] := bodyNode;
    Result := wSeq;
  end
  else
    Result := bodyNode;
end;

function ParseLazyVarDeclAST: Integer;
var
  names: array[0..MAX_DECL_NAMES-1] of AnsiString;
  nameTokIdx: array[0..MAX_DECL_NAMES-1] of Integer;
  n, i, idx, assignNode, seqNode, lastSeq, node, valueNode, declNode: Integer;
  tk: TTypeKind;
  isArr: Boolean;
  arrLo, arrHi: Integer;
begin
  n := 0;
  repeat
    if CurTok.Kind <> tkIdent then Error('expected identifier in var declaration');
    if n >= MAX_DECL_NAMES then Error('too many comma-separated names in one var declaration');
    names[n] := CurTok.SVal;
    nameTokIdx[n] := TokPos - 1;
    Inc(n); Next;
  until not Eat(tkComma);

  tk := tyAuto;
  isArr := False; arrLo := 0; arrHi := 0;
  
  if Eat(tkColon) then
  begin
    if CurTok.Kind = tkArray then
    begin
      isArr := True; Next;
      if CurTok.Kind = tkLBrack then
      begin
        Next;
        ParseArrayDimBounds(arrLo, arrHi);
        Expect(tkRBrack, ']');
        Expect(tkOf, 'of');
      end
      else
        isArr := False;
    end;
    tk := ParseTypeKind;
  end;

  assignNode := -1;
  if Eat(tkAssign) then
  begin
    if n > 1 then Error('initialization is only supported for single variable declarations');
    
    ParseExpr;
    valueNode := CurASTNode;
    
    idx := AllocVar(names[0], tk);
    { An ARRAY symbol's TypeKind IS its element kind, so `array[..] of TEnum`
      lands here with tk=tyInteger and used to claim SymSemId — the slot that
      means "this VALUE is an enum". Element identity has its own slot. }
    if SemKindMatches(tk, LastTypeSemId) then
    begin
      { SemEnumOf on the ELEMENT arm and not on the value arm: SymElemEnumId
        has NOT been widened past enums, and handing a channel an identity
        from a family its readers do not know is how a set inherits its
        element's member names. It reads as SEM_NONE there, which is the
        truth — an array of ByteBool has no element identity anyone can use
        yet. Drop the conversion when that channel is widened, not before. }
      if isArr then SymElemEnumId[idx] := SemEnumOf(LastTypeSemId)
      else SymSemId[idx] := LastTypeSemId;
    end;
    if isArr then
    begin
      Syms[idx].IsArray := True;
      Syms[idx].ArrLen := arrHi - arrLo + 1;
      SymSyncTypeRef(idx);
    end;

    if Syms[idx].TypeKind = tyAuto then
    begin
      if ASTKind[valueNode] = AN_DEFAULT then
        Error('cannot infer type from default; specify type explicitly');
      if (LastExprTk = tyUnknown) or (LastExprTk = tyAuto) then
        Error('cannot infer type for auto variable');
      InferSymTypeFromNode(idx, valueNode);   { syncs SymTR internally }
      AllocateSymOffset(idx);
    end;

    node := AllocNode(AN_IDENT);
    ASTIVal[node] := idx;
    ASTSOffset[node] := Tokens[nameTokIdx[0]].SOffset;
    ASTSLen[node] := Tokens[nameTokIdx[0]].SLen;
    ASTTk[node] := Ord(Syms[idx].TypeKind);

    assignNode := AllocNode(AN_ASSIGN);
    ASTLeft[assignNode] := node;
    ASTRight[assignNode] := valueNode;
    ASTTk[assignNode] := Ord(Syms[idx].TypeKind);

    declNode := AllocNode(AN_VAR_DECL);
    ASTIVal[declNode] := idx;
    ASTLeft[declNode] := assignNode;
    Result := declNode;
  end
  else
  begin
    if tk = tyAuto then Error('auto variable must have an initialization');
    
    seqNode := AllocNode(AN_SEQ);
    lastSeq := seqNode;
    for i := 0 to n - 1 do
    begin
      idx := AllocVar(names[i], tk);
      { An ARRAY symbol's TypeKind IS its element kind, so `array[..] of TEnum`
        lands here with tk=tyInteger and used to claim SymSemId — the slot that
        means "this VALUE is an enum". Element identity has its own slot. }
      if SemKindMatches(tk, LastTypeSemId) then
      begin
        { SemEnumOf on the ELEMENT arm and not on the value arm: SymElemEnumId
          has NOT been widened past enums, and handing a channel an identity
          from a family its readers do not know is how a set inherits its
          element's member names. It reads as SEM_NONE there, which is the
          truth — an array of ByteBool has no element identity anyone can use
          yet. Drop the conversion when that channel is widened, not before. }
        if isArr then SymElemEnumId[idx] := SemEnumOf(LastTypeSemId)
        else SymSemId[idx] := LastTypeSemId;
      end;
      if isArr then
      begin
        Syms[idx].IsArray := True;
        Syms[idx].ArrLen := arrHi - arrLo + 1;
        SymSyncTypeRef(idx);
      end;

      declNode := AllocNode(AN_VAR_DECL);
      ASTIVal[declNode] := idx;
      ASTLeft[declNode] := -1;
      
      if ASTLeft[lastSeq] = -1 then
        ASTLeft[lastSeq] := declNode
      else
      begin
        ASTRight[lastSeq] := AllocNode(AN_SEQ);
        lastSeq := ASTRight[lastSeq];
        ASTLeft[lastSeq] := declNode;
      end;
    end;
    Result := seqNode;
  end;
end;

function MkForAsc(varIdx, initN, limitN, bodyN: Integer): Integer;
{ Synthesise `for <varIdx> := <initN> to <limitN> do <bodyN>` (ascending),
  matching ParseForStatementAST's AN_FOR layout. }
var node, p1, p2, p3, dn: Integer;
begin
  node := AllocNode(AN_FOR);
  ASTLeft[node] := AllocNode(AN_IDENT);
  ASTIVal[ASTLeft[node]] := varIdx;
  p1 := AllocNode(AN_PAIR); ASTLeft[p1] := initN; ASTRight[p1] := limitN;
  dn := AllocNode(AN_INT_LIT); ASTIVal[dn] := 0;       { 0 = ascending (to) }
  p2 := AllocNode(AN_PAIR); ASTLeft[p2] := dn; ASTRight[p2] := bodyN;
  p3 := AllocNode(AN_PAIR); ASTLeft[p3] := p1; ASTRight[p3] := p2;
  ASTRight[node] := p3;
  Result := node;
end;

function BuildSetLenNest(target, k: Integer): Integer; forward;

function BuildSetLenNest(target, k: Integer): Integer;
{ Inner levels of a multidim SetLength (k >= 1, so `target` is always a sub-array
  index node -> dynamic-array SetLength, -102). Returns
  `SetLength(target, dim[k])` for the last dim, else that plus
  `for i := 0 to dim[k]-1 do BuildSetLenNest(target[i], k+1)`. Dim exprs are
  re-cloned per use, so they must be side-effect-free (the FPC norm). }
var argSeq, call, loopVar, idxN, inner, limitN, lo, one, forN, seqN: Integer;
begin
  argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := target;
  ASTRight[argSeq] := AllocNode(AN_ARG);
  ASTLeft[ASTRight[argSeq]] := CloneAST(SetLenDimNode[k]);
  call := AllocNode(AN_CALL); ASTIVal[call] := -102; ASTLeft[call] := argSeq;
  if k = SetLenDimN - 1 then begin Result := call; Exit; end;
  loopVar := AllocVar('', tyInteger);
  idxN := AllocNode(AN_INDEX);
  ASTLeft[idxN] := CloneAST(target);
  ASTRight[idxN] := AllocNode(AN_IDENT); ASTIVal[ASTRight[idxN]] := loopVar;
  inner := BuildSetLenNest(idxN, k + 1);
  { TYPE the synthesised limit. Every other synthesiser in this parser stamps
    ASTTk on the AN_BINOP it mints (BuildFlatNDIndex is the model) because the
    IR lowering copies ASTTk[node] into the IR node VERBATIM — it never infers
    the type from the operands. Leaving it 0 handed the for-limit temp
    (`AllocVar('', IntToTypeKind(IRTk[limitValNode]))` in the AN_FOR lowering)
    the type tyUnknown, which x86-64 absorbed into its 8-byte slot and i386
    rightly refused: "a compiler-minted temporary reached codegen with an
    UNRESOLVED type". So `SetLength(m, 3, 5)` did not build for i386 at all.
    bug-a-i386-multidim-setlength-mints-an-untyped-temporary }
  limitN := AllocNode(AN_BINOP); ASTIVal[limitN] := Ord(tkMinus);
  ASTTk[limitN] := Ord(tyInteger);
  ASTLeft[limitN] := CloneAST(SetLenDimNode[k]);
  one := AllocNode(AN_INT_LIT); ASTIVal[one] := 1; ASTTk[one] := Ord(tyInteger);
  ASTRight[limitN] := one;
  lo := AllocNode(AN_INT_LIT); ASTTk[lo] := Ord(tyInteger);
  forN := MkForAsc(loopVar, lo, limitN, inner);
  seqN := AllocNode(AN_SEQ); ASTLeft[seqN] := call; ASTRight[seqN] := forN;
  Result := seqN;
end;

function FrozenSetLenCap(target: Integer): Integer;
{ The declared capacity of a frozen-string SetLength target: N for string[N],
  255 for a ShortString or a frozen `string` with no N. Asked by shape, as the
  truncating assignment asks it (IRLowerAST's lhsStrCap): a symbol, a record
  field, an array element, a `p^`. }
begin
  Result := 0;
  if target >= 0 then
  begin
    if (ASTKind[target] = AN_IDENT) and (ASTIVal[target] >= 0) then
      Result := SymStrCap[ASTIVal[target]]
    else if ASTKind[target] = AN_FIELD then
      Result := RecFieldStrCap(ResolveNodeRec(ASTLeft[target]), GetASTIdentName(target))
    else if ASTKind[target] = AN_INDEX then
      Result := FrozenStrElemCapOf(ASTLeft[target])
    else if ASTKind[target] = AN_DEREF then
      Result := FrozenStrCapOfDeref(target);
  end;
  if Result <= 0 then Result := DEFAULT_STR_CAP;
end;

function ClampFrozenSetLenCount(target, count: Integer; var pre: Integer): Integer;
{ SetLength on a frozen string stored the count into the length prefix as
  given: a ShortString kept its low byte (SetLength(s, 1000) read back 232) and
  a string[10] took 50, so a fill loop over Length(s) wrote past the buffer.
  fpc clamps a ShortString at 255; it does not clamp string[N] at N and
  overruns there, and pxx clamps both, as memory safety over matching fpc's
  overrun. A literal is folded here. Anything else is evaluated ONCE into a
  hidden temp and clamped inline, returned in `pre` to run before the
  SetLength: `tmp := count; if tmp > N then tmp := N; if tmp < 0 then tmp := 0`.

  INLINE, NOT A HELPER CALL. The first version called builtin's
  PXXShortLenClamp and skipped the clamp when FindProc could not see it, and
  builtin is loaded into a program without a uses clause only when a trigger
  name appears. So `n := 50; SetLength(t, n)` stayed unclamped and segfaulted
  unless the program also happened to call HexStr, and the fixtures did.
  bug-a-setlength-on-a-shortstring-does-not-clamp-at-its-capacity }
var cap, tmp, hiIf, loIf, pair: Integer;
begin
  Result := count;
  pre := -1;
  cap := FrozenSetLenCap(target);
  if ASTKind[count] = AN_INT_LIT then
  begin
    if ASTIVal[count] < 0 then ASTIVal[count] := 0
    else if ASTIVal[count] > cap then ASTIVal[count] := cap;
    Exit;
  end;
  tmp := AllocVar('', tyInteger);
  pair := AllocNode(AN_PAIR);
  ASTLeft[pair] := GenMakeAssign(GenMakeIdent(tmp, tyInteger), GenMakeIntLit(cap));
  ASTRight[pair] := -1;
  hiIf := AllocNode(AN_IF);
  ASTLeft[hiIf] := GenMakeCmp(Ord(tkGt), GenMakeIdent(tmp, tyInteger), GenMakeIntLit(cap));
  ASTRight[hiIf] := pair;
  pair := AllocNode(AN_PAIR);
  ASTLeft[pair] := GenMakeAssign(GenMakeIdent(tmp, tyInteger), GenMakeIntLit(0));
  ASTRight[pair] := -1;
  loIf := AllocNode(AN_IF);
  ASTLeft[loIf] := GenMakeCmp(Ord(tkLt), GenMakeIdent(tmp, tyInteger), GenMakeIntLit(0));
  ASTRight[loIf] := pair;
  pre := GenMakeSeq(GenMakeAssign(GenMakeIdent(tmp, tyInteger), count),
         GenMakeSeq(hiIf, GenMakeSeq(loIf, -1)));
  Result := GenMakeIdent(tmp, tyInteger);
end;

function BuildMultiSetLen(target: Integer; outerIsArr: Boolean): Integer;
{ Build the whole `SetLength(target, d0 [, d1, ...])` from the dim nodes in
  SetLenDimNode[0..SetLenDimN-1]. Single-dim returns just the call (same as the
  classic path); multidim adds nested loops sizing the sub-arrays. }
var argSeq, outerCall, loopVar, idxN, inner, limitN, lo, one, forN: Integer;
begin
  argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := target;
  ASTRight[argSeq] := AllocNode(AN_ARG);
  ASTLeft[ASTRight[argSeq]] := CloneAST(SetLenDimNode[0]);
  outerCall := AllocNode(AN_CALL);
  if outerIsArr then ASTIVal[outerCall] := -102 else ASTIVal[outerCall] := -101;
  ASTLeft[outerCall] := argSeq;
  if SetLenDimN = 1 then begin Result := outerCall; Exit; end;
  loopVar := AllocVar('', tyInteger);
  idxN := AllocNode(AN_INDEX);
  ASTLeft[idxN] := CloneAST(target);
  ASTRight[idxN] := AllocNode(AN_IDENT); ASTIVal[ASTRight[idxN]] := loopVar;
  inner := BuildSetLenNest(idxN, 1);
  { the sibling arm of the same omission — see the note in BuildSetLenNest }
  limitN := AllocNode(AN_BINOP); ASTIVal[limitN] := Ord(tkMinus);
  ASTTk[limitN] := Ord(tyInteger);
  ASTLeft[limitN] := CloneAST(SetLenDimNode[0]);
  one := AllocNode(AN_INT_LIT); ASTIVal[one] := 1; ASTTk[one] := Ord(tyInteger);
  ASTRight[limitN] := one;
  lo := AllocNode(AN_INT_LIT); ASTTk[lo] := Ord(tyInteger);
  forN := MkForAsc(loopVar, lo, limitN, inner);
  Result := AllocNode(AN_SEQ); ASTLeft[Result] := outerCall; ASTRight[Result] := forN;
end;

{ ===== `parallel for` (feature-parallel-processing, Track A/P) =====
  Desugars at parse time — the only place this compiler can mint a proc — into a
  synthesized worker + a PXXParallelFor call that fans the range across the
  libc-free worker pool (lib/rtl/palparallel.pas).

      parallel for V := lo to hi do BODY
   ->
      procedure __pf_<n>(__pfctx: Pointer; __pflo, __pfhi: NativeInt);
      var V: NativeInt; begin for V := __pflo to __pfhi do BODY end;
      ... PXXParallelFor(lo, hi, @__pf_<n>, nil);

  v1: the body may reference the loop var + globals only; capturing an enclosing
  local is a clear error (full implicit capture follows). Must sit inside a
  routine (the main program body has no nested-proc flush point). Requires
  --threadsafe and `uses palparallel`. }

function PFScalarKw(tk: TTypeKind): AnsiString;
{ Type keyword for a scalar capture's `^T` accessor in the worker. '' = not a
  Phase-A scalar (record/class/array/string capture — rejected until Phase B). }
begin
  case tk of
    tyInteger, tyInt32: PFScalarKw := 'Integer';
    tyInt64:      PFScalarKw := 'Int64';
    tyBoolean:    PFScalarKw := 'Boolean';
    tyChar:       PFScalarKw := 'Char';
    tyInt8:       PFScalarKw := 'ShortInt';
    tyUInt8:      PFScalarKw := 'Byte';
    tyInt16:      PFScalarKw := 'SmallInt';
    tyUInt16:     PFScalarKw := 'Word';
    tyUInt32:     PFScalarKw := 'Cardinal';
    tyUInt64:     PFScalarKw := 'UInt64';
    tyNativeInt:  PFScalarKw := 'NativeInt';
    tyNativeUInt: PFScalarKw := 'NativeUInt';
    tyPointer:    PFScalarKw := 'Pointer';
    tySingle:     PFScalarKw := 'Single';
    tyDouble:     PFScalarKw := 'Double';
  else PFScalarKw := '';
  end;
end;

procedure PFSet(k: TTokenKind; so, sl, ln: Integer);
{ Emit one token into the PFScratch worker-header build buffer. }
begin
  if PFScratchN > High(PFScratch) then Error('parallel for: header token overflow');
  PFScratch[PFScratchN].Kind := k;
  PFScratch[PFScratchN].IVal := 0;
  PFScratch[PFScratchN].Line := ln;
  PFScratch[PFScratchN].SOffset := so;
  PFScratch[PFScratchN].SLen := sl;
  Inc(PFScratchN);
end;

procedure PFStash(k: TTokenKind; so, sl, ln: Integer);
{ Append a token to PendNestTok (the stashed worker body, flushed in pass 2). }
begin
  if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
  PendNestTok[PendNestCount].Kind := k;
  PendNestTok[PendNestCount].IVal := 0;
  PendNestTok[PendNestCount].Line := ln;
  PendNestTok[PendNestCount].SOffset := so;
  PendNestTok[PendNestCount].SLen := sl;
  Inc(PendNestCount);
end;

{ TParDist / TParWorkers value name -> ordinal (must match the enum order in
  lib/rtl/palparallel.pas). -1 = not that enum. Used to constant-fold the
  `parallel(...)` named-arg clause. }
function PFDistOrd(const s: AnsiString): Integer;
begin
  if CaseEqual(s, 'pdChunked') then PFDistOrd := 0
  else if CaseEqual(s, 'pdGuided') then PFDistOrd := 1
  else if CaseEqual(s, 'pdOnDemand') then PFDistOrd := 2
  else PFDistOrd := -1;
end;

function PFWorkersOrd(const s: AnsiString): Integer;
begin
  if CaseEqual(s, 'pwAllCores') then PFWorkersOrd := 0
  else if CaseEqual(s, 'pwFixed') then PFWorkersOrd := 1
  else if CaseEqual(s, 'pwLoadOnce') then PFWorkersOrd := 2
  else if CaseEqual(s, 'pwLoadCont') then PFWorkersOrd := 3
  else PFWorkersOrd := -1;
end;

{ True when a `parallel(` clause opens a NAMED-arg list (a key or a bare enum
  value) rather than a single TParPolicy expression (preset/var). }
function PFIsNamedPolicyStart(const s: AnsiString): Boolean;
begin
  PFIsNamedPolicyStart :=
    CaseEqual(s, 'cap') or CaseEqual(s, 'chunk') or CaseEqual(s, 'n') or
    CaseEqual(s, 'dist') or CaseEqual(s, 'workers') or
    (PFDistOrd(s) >= 0) or (PFWorkersOrd(s) >= 0);
end;

function ParseParallelFor: Integer;
const MAX_PFCAP = 32; MAX_REDVARS = 8;
var
  Vname, wname, capNm, kw: AnsiString;
  loNode, hiNode, bodyAst, node, callNode: Integer;
  a1, a2, a3, a4, procAddr, ctxNode: Integer;
  bodyStart, bodyEnd, i, j, si, scopeBase, ppi, workerIdx: Integer;
  savedTokPos, savedTokCount, ln: Integer;
  savedCurProc, savedSC, savedFS, savedSelf: Integer;
  wnameOff, wnameLen, ctxOff, loPOff, hiPOff, ptrOff, niOff, vOff, vLen: Integer;
  { captured enclosing scalars (Phase A: by-ref via the enclosing frame pointer) }
  capSi   : array[0..MAX_PFCAP-1] of Integer;   { Syms index }
  capNmOff: array[0..MAX_PFCAP-1] of Integer;   { name string-pool offset }
  capNmLen: array[0..MAX_PFCAP-1] of Integer;
  capKwOff: array[0..MAX_PFCAP-1] of Integer;   { type-keyword string-pool offset }
  capKwLen: array[0..MAX_PFCAP-1] of Integer;
  capOfs  : array[0..MAX_PFCAP-1] of Integer;   { rbp-relative frame offset }
  capHandle: array[0..MAX_PFCAP-1] of Boolean;  { dyn array / ansistring: value at frame slot is a HANDLE (needs an extra deref) }
  capCount, ci, absOff, ptrCastOff, niCastOff, pniOff: Integer;
  found: Boolean;
  { PRIVATE variables: the control variable of a `for` loop INSIDE the body.
    Each worker gets its own local, never a capture and never a shared global --
    see the note beside the pre-scan below. }
  privN, pk: Integer;
  privSi   : array[0..MAX_PFCAP-1] of Integer;
  privNmOff: array[0..MAX_PFCAP-1] of Integer;
  privNmLen: array[0..MAX_PFCAP-1] of Integer;
  privKwOff: array[0..MAX_PFCAP-1] of Integer;
  privKwLen: array[0..MAX_PFCAP-1] of Integer;
  privTypeTok: array[0..MAX_PFCAP-1] of TTokenKind;
  privNm: AnsiString;
  policyNode, ppiP, a5, polAddr: Integer; hasPolicy: Boolean;
  { named-arg policy clause `parallel(dist pdX, cap N, ...)` -> constant-folded to
    five ints passed to PXXParallelForN. }
  hasNamedPolicy: Boolean; ppiN, o, an, ai, prevArg: Integer;
  polDistOrd, polWorkersOrd, polFixedN, polCapPct, polMinChunk: Integer;
  polVals: array[0..4] of Integer;
  polKey: AnsiString;
  { reduction(op: v, ...) — each captured scalar v gets a private __pfred<K>
    partial folded into v^ under PXXReduceLock after the loop. One entry per var;
    a clause with a comma-list = several entries sharing the op; repeated clauses
    = entries with different ops. }
  redN, rk, rj: Integer;
  redOpA: array[0..MAX_REDVARS-1] of TTokenKind;
  redIsMinMaxA, redIsMaxA, redIsAndA: array[0..MAX_REDVARS-1] of Boolean;
  redCapIdxA, red0OffA, redKwOffA, redKwLenA, redIdentValA: array[0..MAX_REDVARS-1] of Integer;
  redTypeTokA: array[0..MAX_REDVARS-1] of TTokenKind;
  redVarNameA: array[0..MAX_REDVARS-1] of AnsiString;
  redOpTok: TTokenKind; redThisMinMax, redThisMax, redThisAnd: Boolean; redThisIdent: Integer;
  { private(v, ...) -- names only at clause-parse time; they are resolved and
    turned into worker-private locals in the same pre-scan that handles an inner
    `for`'s control variable, because that is where the body's token span is
    known and where the capture list is built. }
  pvtN, pj, emptyStrOff: Integer;
  pvtNameA: array[0..MAX_PFCAP-1] of AnsiString;
  privSeed: array[0..MAX_PFCAP-1] of Boolean;
begin
  ln := CurTok.Line;
  Next;  { consume 'parallel' }

  { optional policy clause: parallel(P) for ... — P is a TParPolicy-typed lvalue
    (a preset like ParPolite, or a const/var); passed by address to
    PXXParallelForPP (feature-parallel-for-scheduling-policy). }
  hasPolicy := False; policyNode := -1; ppiP := -1;
  hasNamedPolicy := False; ppiN := -1;
  polDistOrd := 0; polWorkersOrd := 0; polFixedN := 0; polCapPct := 0; polMinChunk := 0;
  if CurTok.Kind = tkLParen then
  begin
    Next;  { consume '(' }
    if (CurTok.Kind = tkIdent) and PFIsNamedPolicyStart(CurTok.SVal) then
    begin
      { NAMED-ARG list: comma-separated `key value` pairs and/or bare enum values.
        keys: cap/chunk/n -> ints; dist/workers -> enum; bare pd*/pw* -> dist/workers. }
      hasNamedPolicy := True;
      while True do
      begin
        if CurTok.Kind <> tkIdent then Error('parallel(...): expected a policy key or value');
        polKey := CurTok.SVal;
        o := PFDistOrd(polKey);
        if o >= 0 then begin polDistOrd := o; Next; end
        else if PFWorkersOrd(polKey) >= 0 then begin polWorkersOrd := PFWorkersOrd(polKey); Next; end
        else if CaseEqual(polKey, 'dist') then
        begin
          Next; if CurTok.Kind <> tkIdent then Error('parallel(dist ...): expected pdChunked/pdGuided/pdOnDemand');
          o := PFDistOrd(CurTok.SVal); if o < 0 then Error('parallel(dist ...): unknown distribution');
          polDistOrd := o; Next;
        end
        else if CaseEqual(polKey, 'workers') then
        begin
          Next; if CurTok.Kind <> tkIdent then Error('parallel(workers ...): expected pwAllCores/pwFixed/pwLoadOnce/pwLoadCont');
          o := PFWorkersOrd(CurTok.SVal); if o < 0 then Error('parallel(workers ...): unknown worker mode');
          polWorkersOrd := o; Next;
        end
        else if CaseEqual(polKey, 'cap') then
        begin Next; if CurTok.Kind <> tkInteger then Error('parallel(cap ...): expected an integer'); polCapPct := CurTok.IVal; Next; end
        else if CaseEqual(polKey, 'chunk') then
        begin Next; if CurTok.Kind <> tkInteger then Error('parallel(chunk ...): expected an integer'); polMinChunk := CurTok.IVal; Next; end
        else if CaseEqual(polKey, 'n') then
        begin
          Next; if CurTok.Kind <> tkInteger then Error('parallel(n ...): expected an integer'); polFixedN := CurTok.IVal; Next;
          if polWorkersOrd = 0 then polWorkersOrd := 1;   { `n` implies pwFixed unless overridden }
        end
        else Error('parallel(...): unknown policy key ''' + polKey + '''');
        if CurTok.Kind = tkComma then Next else Break;
      end;
    end
    else
    begin
      ParseExpr; policyNode := CurASTNode;
      hasPolicy := True;
    end;
    Expect(tkRParen, ')');
  end;

  if CurTok.Kind <> tkFor then Error('parallel: expected `for`');
  Next;  { consume 'for' }

  if CurProc < 0 then
    Error('parallel for must be inside a procedure or function (not the main program body)');
  if not ThreadSafeMode then
    Error('parallel for requires --threadsafe or {$threadsafe on}: the default heap/ARC/console-I/O runtime is not thread-safe');
  ppi := FindProc('PXXParallelFor');
  if ppi < 0 then
    Error('parallel for: the palparallel unit is not in scope (add `uses palparallel;`)');
  if hasPolicy then
  begin
    ppiP := FindProc('PXXParallelForPP');
    if ppiP < 0 then
      Error('parallel(policy) for: palparallel too old (PXXParallelForPP not found)');
  end;
  if hasNamedPolicy then
  begin
    ppiN := FindProc('PXXParallelForN');
    if ppiN < 0 then
      Error('parallel(named args) for: palparallel too old (PXXParallelForN not found)');
  end;

  if CurTok.Kind <> tkIdent then Error('parallel for: expected loop variable');
  Vname := CurTok.SVal;
  Next;
  Expect(tkAssign, ':=');
  ParseExpr; loNode := CurASTNode;
  if CurTok.Kind = tkDownto then
    Error('parallel for: `downto` not supported (iteration order is unspecified) — use `to`');
  Expect(tkTo, 'to');
  ParseExpr; hiNode := CurASTNode;
  WarnIfForBoundReadsCounter(FindSym(Vname), loNode, 'start');
  WarnIfForBoundReadsCounter(FindSym(Vname), hiNode, 'end');

  { optional `reduction(op: v, ...)` clause(s) between the range and `do`. Ops:
      + or xor  — private starts at identity 0, combined `v^ := v^ op partial`
      min max   — private starts at v^ (current), combined `if partial </> v^ ...`
    combined under PXXReduceLock. One entry per var; a comma-list shares the op;
    repeated `reduction(...)` clauses stack entries with different ops. NOTE `*` is
    NOT offered: `(*` is Pascal's comment opener, so `reduction(*:...)` lexes as a
    comment (`*`/`and` need a different spelling — follow-up). }
  redN := 0; pvtN := 0;
  while (CurTok.Kind = tkIdent) and
        (CaseEqual(CurTok.SVal, 'reduction') or CaseEqual(CurTok.SVal, 'private')) do
  begin
    { `private(v, ...)` -- each worker gets its own copy, seeded to zero/empty
      and never combined. That is exactly `reduction` minus the fold, and it is
      the clause a body needs for SCRATCH storage: without it a captured local
      the body assigns is shared by reference, which concurrency.md documents
      as a race but which has no race-free spelling for a per-iteration
      temporary. Measured before this existed: a body incrementing a captured
      `j` through a `while` lost iterations silently -- 5 runs of a loop that
      must total 300000 gave 299674, 299015, 295718, 298575, 296181.

      SEEDED, where OpenMP's `private` is explicitly UNINITIALISED. Two reasons
      and the second is the load-bearing one: this dialect has managed types,
      for which "uninitialised" is not a state we want; and an uninitialised
      local reads its stack slot, which in a freshly-entered worker frame is
      usually zero -- so the wrong behaviour would be RIGHT most of the time and
      wrong under load, which is the shape that costs days to find. `firstprivate`
      (copy the enclosing value in) is a separate ask and is not this.
      feature-a-a-private-clause-for-parallel-for }
    if CaseEqual(CurTok.SVal, 'private') then
    begin
      Next; Expect(tkLParen, '(');
      while True do
      begin
        if CurTok.Kind <> tkIdent then Error('private: expected a variable name');
        if pvtN >= MAX_PFCAP then Error('private: too many private variables');
        for pj := 0 to pvtN - 1 do
          if CaseEqual(pvtNameA[pj], CurTok.SVal) then
            Error('private: variable ''' + CurTok.SVal + ''' is listed twice');
        pvtNameA[pvtN] := CurTok.SVal;
        Inc(pvtN);
        Next;
        if CurTok.Kind = tkComma then Next else Break;
      end;
      Expect(tkRParen, ')');
      Continue;
    end;
    Next; Expect(tkLParen, '(');
    redThisMinMax := False; redThisMax := False; redThisAnd := False;
    redOpTok := tkPlus; redThisIdent := 0;
    if (CurTok.Kind = tkIdent) and (CaseEqual(CurTok.SVal, 'min') or CaseEqual(CurTok.SVal, 'max')) then
    begin
      redThisMinMax := True; redThisMax := CaseEqual(CurTok.SVal, 'max');
    end
    else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'mul') then
    begin
      { `*` cannot be written here — `(*` is Pascal's comment opener — so multiply
        uses the word `mul`; it combines with a real tkStar mid-expression. }
      redOpTok := tkStar; redThisIdent := 1;
    end
    else
    begin
      redOpTok := CurTok.Kind;
      if (redOpTok = tkPlus) or (redOpTok = tkOr) or (redOpTok = tkXor) then redThisIdent := 0
      else if redOpTok = tkAnd then redThisAnd := True   { identity = all-ones / True, set per type at init }
      else Error('reduction: ops are + or xor and min max mul (not * / div mod; `(*` is a comment, and /,div,mod are not associative)');
    end;
    Next;
    Expect(tkColon, ':');
    { comma-list of vars sharing this op }
    while True do
    begin
      if CurTok.Kind <> tkIdent then Error('reduction: expected a variable name');
      if redN >= MAX_REDVARS then Error('reduction: too many reduction variables (max 8)');
      for rj := 0 to redN - 1 do
        if CaseEqual(redVarNameA[rj], CurTok.SVal) then
          Error('reduction: variable ''' + CurTok.SVal + ''' appears in more than one reduction');
      redVarNameA[redN] := CurTok.SVal;
      redOpA[redN] := redOpTok;
      redIsMinMaxA[redN] := redThisMinMax; redIsMaxA[redN] := redThisMax;
      redIsAndA[redN] := redThisAnd;
      redIdentValA[redN] := redThisIdent;
      redCapIdxA[redN] := -1;
      red0OffA[redN] := NestStrOff('__pfred' + Chr(Ord('0') + redN));   { 8 chars }
      Inc(redN);
      Next;
      if CurTok.Kind = tkComma then Next else Break;
    end;
    Expect(tkRParen, ')');
  end;

  { A variable cannot be both. `reduction` already gives it a private partial
    AND a combine; `private` would silently drop the combine, so the two clauses
    name incompatible intents rather than composable ones. }
  for pj := 0 to pvtN - 1 do
    for rj := 0 to redN - 1 do
      if CaseEqual(pvtNameA[pj], redVarNameA[rj]) then
        Error('private: ''' + pvtNameA[pj] + ''' is also a reduction variable '
            + '(reduction already gives it a per-worker private, plus a combine)');

  Expect(tkDo, 'do');

  { Reject a NESTED `parallel for` (Phase A): peek the body statement's token span
    (begin/end-depth aware) for a `parallel`+`for` before consuming it — otherwise
    the inner one would recursively desugar during the outer's body-span parse and
    double-process. Peek only; ParseStatementAST below re-reads from here. }
  i := TokPos - 1;
  if Tokens[i].Kind = tkBegin then
  begin
    j := i + 1; scopeBase := 1;   { scopeBase reused as begin/end depth here }
    while (j < TokCount) and (scopeBase > 0) do
    begin
      if (Tokens[j].Kind = tkBegin) or (Tokens[j].Kind = tkCase) then Inc(scopeBase)
      else if Tokens[j].Kind = tkEnd then Dec(scopeBase)
      else if (Tokens[j].Kind = tkIdent) and (j + 1 < TokCount) and (Tokens[j+1].Kind = tkFor) and
              CaseEqual(GetTokenStrFromRaw(Tokens[j].SOffset, Tokens[j].SLen), 'parallel') then
        Error('parallel for: nested `parallel for` is not supported');
      Inc(j);
    end;
  end
  else if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and (Tokens[i+1].Kind = tkFor) and
          CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), 'parallel') then
    Error('parallel for: nested `parallel for` is not supported');

  { Capture the body TOKEN span by parsing it once (span + validation); the AST is
    discarded — the body is re-parsed inside the worker. }
  bodyStart := TokPos - 1;
  bodyAst := ParseStatementAST;
  bodyEnd := TokPos - 1;
  if bodyEnd <= bodyStart then Error('parallel for: empty loop body');

  { Collect the enclosing locals/params the body captures (any body ident, other
    than the loop var, resolving to a routine-scope symbol). Phase A: SCALARS only
    — passed BY REFERENCE through the enclosing frame pointer (ctx), read in the
    worker at `ctx + Syms[si].Offset`. A non-scalar capture (record/class/array/
    string) is a clear error until Phase B. }
  scopeBase := Procs[CurProc].ScopeBase;

  { --- PRIVATE PRE-SCAN: `for <ident> :=` anywhere in the body ---
    A loop's control variable is written by the loop, so N workers sharing one
    is a race by construction. Both spellings that reached users were broken and
    only one of them said so:

      for j := 1 to 3 do ...     j an enclosing local -> captured -> the body
                                 became `for j^ := 1 to 3`, which the grammar
                                 refuses. That refusal is the reported bug, and
                                 it was the only thing protecting the program.
      j := 0; while j < 3 do     the same capture, spelled so the grammar allows
                                 it. Compiles, and 100000x3 increments came back
                                 299674 / 299015 / 295718 across runs.
      for g := 1 to 3 do ...     g a GLOBAL, so not captured at all. Compiles,
                                 and HANGS: a worker resetting g to 1 keeps the
                                 others' loops alive.

    So the control variable of an inner `for` becomes a worker-private local,
    whatever its storage was outside. That is what OpenMP does with the loop
    variables of loops inside a parallel region, and it is the only reading
    under which the three rows above agree. A variable a worker merely WRITES
    (the `while` shape) is still shared and still racy -- that needs an explicit
    clause, feature-a-a-private-clause-for-parallel-for.
    bug-a-a-nested-for-loop-in-a-parallel-for-body-is-a-compile-error }
  privN := 0;
  emptyStrOff := NestStrOff('');
  { the `private(...)` clause first, so an inner `for` over the same variable
    finds it already private and does not add a second entry. }
  for pj := 0 to pvtN - 1 do
  begin
    privNm := pvtNameA[pj];
    if CaseEqual(privNm, Vname) then
      Error('private: ''' + privNm + ''' is the loop variable, which is already '
          + 'per-worker');
    si := FindSym(privNm);
    if (si < 0) or (si < scopeBase) then
    begin
      ErrorIdent := privNm;
      Error('private: ''' + privNm + ''' is not an enclosing local');
    end;
    kw := '';
    if (not Syms[si].IsArray) and (SymDynDepth[si] = 0) then
    begin
      kw := PFScalarKw(Syms[si].TypeKind);
      if (kw = '') and (Syms[si].TypeKind = tyAnsiString) then kw := 'AnsiString';
    end;
    if kw = '' then
    begin
      ErrorIdent := privNm;
      Error('private: ''' + privNm + ''' has a type this cannot declare '
          + 'per-worker yet (scalars and AnsiString only; index a shared array '
          + 'by the loop variable instead)');
    end;
    privSi[privN] := si;
    privNmOff[privN] := NestStrOff(privNm);
    privNmLen[privN] := Length(privNm);
    privKwOff[privN] := NestStrOff(kw);
    privKwLen[privN] := Length(kw);
    privSeed[privN] := True;
    case Syms[si].TypeKind of
      tyInteger, tyInt32: privTypeTok[privN] := tkInteger_T;
      tyBoolean:          privTypeTok[privN] := tkBoolean_T;
      tyChar:             privTypeTok[privN] := tkChar_T;
      tyUInt32:           privTypeTok[privN] := tkLongWord_T;
      tySingle:           privTypeTok[privN] := tkSingle_T;
      tyDouble:           privTypeTok[privN] := tkDouble_T;
    else                  privTypeTok[privN] := tkIdent;
    end;
    Inc(privN);
  end;
  for i := bodyStart to bodyEnd - 3 do
    if (Tokens[i].Kind = tkFor) and (Tokens[i+1].Kind = tkIdent) and
       (Tokens[i+2].Kind = tkAssign) then
    begin
      privNm := GetTokenStrFromRaw(Tokens[i+1].SOffset, Tokens[i+1].SLen);
      if CaseEqual(privNm, Vname) then
        Error('parallel for: the body reuses the loop variable ''' + privNm
            + ''' as an inner `for` control variable');
      si := FindSym(privNm);
      if si < 0 then Continue;               { undeclared: let the worker report it }
      found := False;
      for j := 0 to privN - 1 do
        if privSi[j] = si then begin found := True; Break; end;
      if found then Continue;
      if privN >= MAX_PFCAP then Error('parallel for: too many private loop variables');
      kw := '';
      if (not Syms[si].IsArray) and (SymDynDepth[si] = 0) then
        kw := PFScalarKw(Syms[si].TypeKind);
      if kw = '' then
      begin
        ErrorIdent := privNm;
        Error('parallel for: ''' + privNm + ''' is an inner `for` control '
            + 'variable, so each worker needs a private copy, and its type is '
            + 'not a scalar this can declare');
      end;
      privSi[privN] := si;
      privNmOff[privN] := NestStrOff(privNm);
      privNmLen[privN] := Length(privNm);
      privKwOff[privN] := NestStrOff(kw);
      privKwLen[privN] := Length(kw);
      privSeed[privN] := False;   { a `for` control is written before it is read }
      { the private local needs the type's KEYWORD token where one exists -- the
        same rule the reduction accumulators below follow, and for the same
        reason: a bare tkIdent('Integer') does not resolve as a named type. }
      case Syms[si].TypeKind of
        tyInteger, tyInt32: privTypeTok[privN] := tkInteger_T;
        tyBoolean:          privTypeTok[privN] := tkBoolean_T;
        tyChar:             privTypeTok[privN] := tkChar_T;
        tyUInt32:           privTypeTok[privN] := tkLongWord_T;
        tySingle:           privTypeTok[privN] := tkSingle_T;
        tyDouble:           privTypeTok[privN] := tkDouble_T;
      else                  privTypeTok[privN] := tkIdent;
      end;
      Inc(privN);
    end;

  capCount := 0;
  for i := bodyStart to bodyEnd - 1 do
    if Tokens[i].Kind = tkIdent then
    begin
      capNm := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
      if CaseEqual(capNm, Vname) then Continue;
      found := False;
      for pk := 0 to privN - 1 do
        if CaseEqual(capNm, GetTokenStrFromRaw(privNmOff[pk], privNmLen[pk])) then
          begin found := True; Break; end;
      if found then Continue;                { private: the worker declares its own }
      if (i > bodyStart) and (Tokens[i-1].Kind = tkDot) then Continue;   { qualified field }
      si := FindSym(capNm);
      if (si < 0) or (si < scopeBase) then Continue;                     { global / not a capture }
      found := False;
      for j := 0 to capCount - 1 do
        if capSi[j] = si then begin found := True; Break; end;
      if found then Continue;
      if capCount >= MAX_PFCAP then Error('parallel for: too many captured variables');
      { Accessor type for the worker's `capj: ^<T>`: a scalar maps to a keyword;
        a non-scalar (array/record/class/string) uses its DECLARED type NAME when it
        has one (`x: TGrid` -> `^TGrid`) — must be a unit/global-level named type,
        visible at the worker's top-level scope. An unnamed non-scalar type
        (`array[..] of T` inline) is a clear error (Phase B-2 will synthesize a name). }
      { An array var's TypeKind is its ELEMENT type, so guard the scalar path on
        not-an-array — else a fixed array would masquerade as its scalar element
        (and a dyn array would skip the handle deref and crash). }
      if (not Syms[si].IsArray) and (SymDynDepth[si] = 0) then
        kw := PFScalarKw(Syms[si].TypeKind)
      else
        kw := '';
      if kw <> '' then
      begin
        capKwOff[capCount] := NestStrOff(kw); capKwLen[capCount] := Length(kw);
      end
      else if SymDeclTypeNOff[si] <> 0 then
      begin
        capKwOff[capCount] := SymDeclTypeNOff[si]; capKwLen[capCount] := SymDeclTypeNLen[si];
      end
      else if Syms[si].TypeKind = tyAnsiString then
      begin
        { `s: AnsiString` via the built-in keyword (no user alias) — use it directly.
          Managed but INLINE-style: the frame slot holds the string handle and
          `^AnsiString` derefs it (capHandle stays false; @s = frame slot). Char
          indexing now works through the deref (bug-pascal-ptr-deref-string-index). }
        kw := 'AnsiString'; capKwOff[capCount] := NestStrOff(kw); capKwLen[capCount] := Length(kw);
      end
      else
      begin
        ErrorIdent := capNm;
        Error('parallel for: capturing ''' + capNm + ''' — its type is unnamed; declare it with a named type (e.g. `type TFoo = ...`) to capture it (Phase B-2)');
      end;
      capSi[capCount]    := si;
      capNmOff[capCount] := NestStrOff(capNm);
      capNmLen[capCount] := Length(capNm);
      capOfs[capCount]   := Syms[si].Offset;
      { handle type: a dynamic array's frame slot holds a data POINTER, not inline
        data — the worker derefs it once more (fixed arrays/records are inline). }
      capHandle[capCount] := SymDynDepth[si] > 0;
      Inc(capCount);
    end;

  { resolve each reduction variable to its capture (must be a captured SCALAR) and
    grab the type keyword/token for its private __pfred<K> accumulator. }
  if redN > 0 then
  begin
    if FindProc('PXXReduceLock') < 0 then
      Error('reduction: palparallel too old (PXXReduceLock not found)');
    for rk := 0 to redN - 1 do
    begin
      for ci := 0 to capCount - 1 do
        if CaseEqual(GetTokenStrFromRaw(capNmOff[ci], capNmLen[ci]), redVarNameA[rk]) then
        begin redCapIdxA[rk] := ci; Break; end;
      if redCapIdxA[rk] < 0 then
        Error('reduction: ''' + redVarNameA[rk] + ''' must be an enclosing local written in the body');
      if capHandle[redCapIdxA[rk]] then
        Error('reduction: only scalar variables are supported (not dyn-array/string)');
      redKwOffA[rk] := capKwOff[redCapIdxA[rk]]; redKwLenA[rk] := capKwLen[redCapIdxA[rk]];
      { the private local needs the type's KEYWORD token where one exists — a bare
        `tkIdent('Integer')` does not resolve as a named type (only `^Integer`
        does); Int64/NativeInt/Byte/… have no keyword token and resolve as idents. }
      case Syms[capSi[redCapIdxA[rk]]].TypeKind of
        tyInteger, tyInt32: redTypeTokA[rk] := tkInteger_T;
        tyBoolean:          redTypeTokA[rk] := tkBoolean_T;
        tyChar:             redTypeTokA[rk] := tkChar_T;
        tyUInt32:           redTypeTokA[rk] := tkLongWord_T;
        tySingle:           redTypeTokA[rk] := tkSingle_T;
        tyDouble:           redTypeTokA[rk] := tkDouble_T;
      else                  redTypeTokA[rk] := tkIdent;
      end;
    end;
  end;

  { --- synthesize worker name + intern the string-pool offsets --- }
  wname := '__pf_' + MangleSuffix(ParForSeq);
  Inc(ParForSeq);
  wnameOff := NestStrOff(wname); wnameLen := Length(wname);
  ctxOff := NestStrOff('__pfctx');
  loPOff := NestStrOff('__pflo');
  hiPOff := NestStrOff('__pfhi');
  ptrOff := NestStrOff('Pointer');
  niOff  := NestStrOff('NativeInt');
  vOff   := NestStrOff(Vname); vLen := Length(Vname);

  { header: procedure <wname> ( __pfctx : Pointer ; __pflo , __pfhi : NativeInt ) ; }
  PFScratchN := 0;
  PFSet(tkProcedure, 0, 0, ln);
  PFSet(tkIdent, wnameOff, wnameLen, ln);
  PFSet(tkLParen, 0, 0, ln);
  PFSet(tkIdent, ctxOff, 7, ln);
  PFSet(tkColon, 0, 0, ln);
  PFSet(tkIdent, ptrOff, 7, ln);       { Pointer }
  PFSet(tkSemicolon, 0, 0, ln);
  PFSet(tkIdent, loPOff, 6, ln);
  PFSet(tkComma, 0, 0, ln);
  PFSet(tkIdent, hiPOff, 6, ln);
  PFSet(tkColon, 0, 0, ln);
  PFSet(tkIdent, niOff, 9, ln);        { NativeInt }
  PFSet(tkRParen, 0, 0, ln);
  PFSet(tkSemicolon, 0, 0, ln);

  { (1) register the worker FORWARD signature synchronously (lambda-lift's proven
    re-entrant path) so @<wname> resolves now; code address patched at finalize. }
  savedTokPos := TokPos;
  savedTokCount := TokCount;
  for i := 0 to PFScratchN - 1 do
  begin
    EnsureTokCapacity(TokCount + 1);
    Tokens[TokCount] := PFScratch[i]; Inc(TokCount); EnsureTokCapacity(TokCount+1);
  end;
  EnsureTokCapacity(TokCount + 3);
  Tokens[TokCount].Kind := tkForward; Tokens[TokCount].IVal := 0; Tokens[TokCount].Line := ln;
  Tokens[TokCount].SOffset := 0; Tokens[TokCount].SLen := 0; Inc(TokCount); EnsureTokCapacity(TokCount+1);
  Tokens[TokCount].Kind := tkSemicolon; Tokens[TokCount].IVal := 0; Tokens[TokCount].Line := ln;
  Tokens[TokCount].SOffset := 0; Tokens[TokCount].SLen := 0; Inc(TokCount); EnsureTokCapacity(TokCount+1);

  TokPos := savedTokCount;   { point at the appended 'procedure' }
  Next;
  savedCurProc := CurProc; savedSC := SymCount; savedFS := FrameSize; savedSelf := CurSelfClass;
  ParseSubroutine;           { registers the forward signature; Exits before a body }
  CurProc := savedCurProc; SymCount := savedSC; FrameSize := savedFS; CurSelfClass := savedSelf;
  workerIdx := FindProc(wname);
  if workerIdx < 0 then Error('parallel for: internal — worker registration failed');

  TokCount := savedTokCount;      { drop the appended forward tokens }
  TokPos := savedTokPos - 1;      { restore the caller's stream position }
  Next;

  { (2) stash the FULL worker body for the pass-2 nested-proc flush:
      <header> var <V> : NativeInt ; begin for <V> := __pflo to __pfhi do <BODY> ; end ; }
  if PendNestRtnCount >= MAX_LIFTS then Error('parallel for: too many synthesized routines in one body');
  PendNestRtnStart[PendNestRtnCount] := PendNestCount;
  PendNestRtnParent[PendNestRtnCount] := CurProc;   { restored above to the enclosing routine }
  PendNestRtnCi[PendNestRtnCount] := MethImplOwnerCi;
  PendNestRtnSrcId[PendNestRtnCount] := PasSrcIdOfTok(TokPos - 1);
  PendNestRtnDbgFile[PendNestRtnCount] := DbgFileOfTok(TokPos - 1);
  Inc(PendNestRtnCount);
  ptrCastOff := ptrOff;   { reuse interned 'Pointer' / 'NativeInt' for the casts }
  niCastOff  := niOff;
  pniOff := NestStrOff('PNativeInt');
  for i := 0 to PFScratchN - 1 do
    PFStash(PFScratch[i].Kind, PFScratch[i].SOffset, PFScratch[i].SLen, ln);
  { var i: NativeInt; <cap0>: ^<kw0>; <cap1>: ^<kw1>; ... }
  PFStash(tkVar, 0, 0, ln);
  PFStash(tkIdent, vOff, vLen, ln);
  PFStash(tkColon, 0, 0, ln);
  PFStash(tkIdent, niOff, 9, ln);      { NativeInt }
  PFStash(tkSemicolon, 0, 0, ln);
  for ci := 0 to capCount - 1 do
  begin
    PFStash(tkIdent, capNmOff[ci], capNmLen[ci], ln);
    PFStash(tkColon, 0, 0, ln);
    PFStash(tkCaret, 0, 0, ln);
    PFStash(tkIdent, capKwOff[ci], capKwLen[ci], ln);
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  { reduction: private accumulators `__pfred<K> : <type> ;` }
  for pk := 0 to privN - 1 do
  begin
    PFStash(tkIdent, privNmOff[pk], privNmLen[pk], ln);
    PFStash(tkColon, 0, 0, ln);
    if privTypeTok[pk] = tkIdent then
      PFStash(tkIdent, privKwOff[pk], privKwLen[pk], ln)
    else
      PFStash(privTypeTok[pk], 0, 0, ln);
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  for rk := 0 to redN - 1 do
  begin
    PFStash(tkIdent, red0OffA[rk], 8, ln);   { __pfred<K> }
    PFStash(tkColon, 0, 0, ln);
    if redTypeTokA[rk] = tkIdent then
      PFStash(tkIdent, redKwOffA[rk], redKwLenA[rk], ln)
    else
      PFStash(redTypeTokA[rk], 0, 0, ln);    { Integer/Boolean/Char/… keyword token }
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  PFStash(tkBegin, 0, 0, ln);
  { preamble per capture, ONE shape for every kind:
      capj := Pointer(NativeInt(__pfctx) +/- off);

    i.e. the accessor is the address of the capture's FRAME SLOT, and `capj^`
    reads whatever that slot holds — inline data for a scalar, fixed array or
    record, and the HANDLE for a dynamic array.

    A dyn array used to get a second deref here
    (`Pointer(PNativeInt(...)^)`), so capj held the array's DATA pointer. That
    matched the old dialect convention, in which a pointer-to-dyn-array held the
    handle and `p^[i]` landed on elements by treating p as the data pointer.
    That convention changed when `@dy` began yielding the variable's slot
    (bug-p-address-of-a-dynamic-array-captures-the-handle-not-the-variable), and
    `p^[i]` with it — it now uniques through p's value as a handle SLOT address.
    The worker kept synthesizing the old shape, so `capj^[i]` read the array's
    first ELEMENT as a handle and the worker segfaulted on all four targets that
    run `parallel for`. One convention, one accessor: dropping the extra deref
    is what puts the worker back on it.
    bug-a-the-parallel-for-worker-still-builds-the-old-dynarray-accessor }
  for ci := 0 to capCount - 1 do
  begin
    PFStash(tkIdent, capNmOff[ci], capNmLen[ci], ln);
    PFStash(tkAssign, 0, 0, ln);
    PFStash(tkIdent, ptrCastOff, 7, ln);      { Pointer( }
    PFStash(tkLParen, 0, 0, ln);
    PFStash(tkIdent, niCastOff, 9, ln);       { NativeInt( }
    PFStash(tkLParen, 0, 0, ln);
    PFStash(tkIdent, ctxOff, 7, ln);          { __pfctx }
    PFStash(tkRParen, 0, 0, ln);
    if capOfs[ci] >= 0 then
    begin
      PFStash(tkPlus, 0, 0, ln); absOff := capOfs[ci];
    end
    else
    begin
      PFStash(tkMinus, 0, 0, ln); absOff := -capOfs[ci];
    end;
    if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
    PendNestTok[PendNestCount].Kind := tkInteger; PendNestTok[PendNestCount].IVal := absOff;
    PendNestTok[PendNestCount].Line := ln; PendNestTok[PendNestCount].SOffset := 0; PendNestTok[PendNestCount].SLen := 0;
    Inc(PendNestCount);
    PFStash(tkRParen, 0, 0, ln);              { ) closing Pointer( }
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  { private(...): <v> := 0 / False / nil / Chr(0). An inner `for`'s control
    variable is NOT seeded -- `for v := lo to hi` writes it before any read --
    so only the clause's own entries carry privSeed. }
  for pk := 0 to privN - 1 do
    if privSeed[pk] then
    begin
      PFStash(tkIdent, privNmOff[pk], privNmLen[pk], ln);
      PFStash(tkAssign, 0, 0, ln);
      case Syms[privSi[pk]].TypeKind of
        tyBoolean:     PFStash(tkFalse, 0, 0, ln);
        tyPointer:     PFStash(tkNil, 0, 0, ln);
        tyAnsiString:  PFStash(tkString, emptyStrOff, 0, ln);   { s := '' }
        tyChar:
          begin
            { `Char(0)` and NOT `Chr(0)`. tkChr greps as thoroughly live -- six
              backends test `-Ord(tkChr)` -- but every one of those is an
              INTRINSIC ID stored in ASTIVal, and the lexer never emits tkChr as
              a TOKEN. So a stashed tkChr reaches the parser as something no
              expression arm accepts, and the worker fails to parse inside
              palthread.pas, which is where the synthesized body lands: an error
              in a file this statement never mentions. A type cast is a real
              expression on every path. }
            PFStash(tkChar_T, 0, 0, ln);
            PFStash(tkLParen, 0, 0, ln);
            if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
            PendNestTok[PendNestCount].Kind := tkInteger; PendNestTok[PendNestCount].IVal := 0;
            PendNestTok[PendNestCount].Line := ln; PendNestTok[PendNestCount].SOffset := 0; PendNestTok[PendNestCount].SLen := 0;
            Inc(PendNestCount);
            PFStash(tkRParen, 0, 0, ln);
          end;
      else
        begin
          if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
          PendNestTok[PendNestCount].Kind := tkInteger; PendNestTok[PendNestCount].IVal := 0;
          PendNestTok[PendNestCount].Line := ln; PendNestTok[PendNestCount].SOffset := 0; PendNestTok[PendNestCount].SLen := 0;
          Inc(PendNestCount);
        end;
      end;
      PFStash(tkSemicolon, 0, 0, ln);
    end;
  { reduction: __pfred<K> := <identity> (+/or/xor)  or  := v^ (min/max) ; }
  for rk := 0 to redN - 1 do
  begin
    PFStash(tkIdent, red0OffA[rk], 8, ln);
    PFStash(tkAssign, 0, 0, ln);
    if redIsMinMaxA[rk] then
    begin
      { seed with the shared var's current value: handles an empty worker range
        (combine becomes a no-op) with no need for a typed +/-infinity. }
      PFStash(tkIdent, capNmOff[redCapIdxA[rk]], capNmLen[redCapIdxA[rk]], ln);
      PFStash(tkCaret, 0, 0, ln);
    end
    else if redIsAndA[rk] then
    begin
      { `and` identity = all-ones. Boolean -> True; ordinal -> `not 0` (= -1, which
        truncates to all-ones for the target width on assignment). }
      if redTypeTokA[rk] = tkBoolean_T then
        PFStash(tkTrue, 0, 0, ln)
      else
      begin
        PFStash(tkNot, 0, 0, ln);
        if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
        PendNestTok[PendNestCount].Kind := tkInteger; PendNestTok[PendNestCount].IVal := 0;
        PendNestTok[PendNestCount].Line := ln; PendNestTok[PendNestCount].SOffset := 0; PendNestTok[PendNestCount].SLen := 0;
        Inc(PendNestCount);
      end;
    end
    else
    begin
      { integer literal identity: 0 (+/or/xor) or 1 (mul) }
      if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
      PendNestTok[PendNestCount].Kind := tkInteger; PendNestTok[PendNestCount].IVal := redIdentValA[rk];
      PendNestTok[PendNestCount].Line := ln; PendNestTok[PendNestCount].SOffset := 0; PendNestTok[PendNestCount].SLen := 0;
      Inc(PendNestCount);
    end;
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  PFStash(tkFor, 0, 0, ln);
  PFStash(tkIdent, vOff, vLen, ln);
  PFStash(tkAssign, 0, 0, ln);
  PFStash(tkIdent, loPOff, 6, ln);
  PFStash(tkTo, 0, 0, ln);
  PFStash(tkIdent, hiPOff, 6, ln);
  PFStash(tkDo, 0, 0, ln);
  { Copy the body tokens VERBATIM (full record — literals carry their value in
    IVal). Each captured-scalar reference gets a trailing `^`: the worker's `capj`
    is a pointer into the enclosing frame, so `a` -> `a^`, `a := x` -> `a^ := x`. }
  for i := bodyStart to bodyEnd - 1 do
  begin
    if PendNestCount >= MAX_NESTED_TOKENS then Error('parallel for: nested token buffer overflow');
    PendNestTok[PendNestCount] := Tokens[i];
    Inc(PendNestCount);
    if Tokens[i].Kind = tkIdent then
    begin
      capNm := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
      { reduction var: redirect the reference to its private __pfred<K> (a plain
        local, NOT a captured pointer), so it accumulates race-free. Rewrite the
        just-stashed token and skip the `^` deref. }
      redThisIdent := -1;
      if not ((i > bodyStart) and (Tokens[i-1].Kind = tkDot)) then
        for rj := 0 to redN - 1 do
          if CaseEqual(capNm, redVarNameA[rj]) then begin redThisIdent := rj; Break; end;
      if redThisIdent >= 0 then
      begin
        PendNestTok[PendNestCount-1].SOffset := red0OffA[redThisIdent];
        PendNestTok[PendNestCount-1].SLen := 8;
        Continue;
      end;
      if (not CaseEqual(capNm, Vname)) and
         (not ((i > bodyStart) and (Tokens[i-1].Kind = tkDot))) then
      begin
        si := FindSym(capNm);
        found := False;
        for j := 0 to capCount - 1 do
          if capSi[j] = si then begin found := True; Break; end;
        if found then PFStash(tkCaret, 0, 0, ln);
      end;
    end;
  end;
  PFStash(tkSemicolon, 0, 0, ln);
  { reduction combine: ONE lock around ALL entries' folds (each fold independent,
    once per worker). Per entry:
      +/or/xor : v^ := v^ op __pfred<K>
      min/max  : if __pfred<K> </> v^ then v^ := __pfred<K> }
  if redN > 0 then
  begin
    PFStash(tkIdent, NestStrOff('PXXReduceLock'), 13, ln);
    PFStash(tkSemicolon, 0, 0, ln);
    for rk := 0 to redN - 1 do
    begin
      if redIsMinMaxA[rk] then
      begin
        PFStash(tkIf, 0, 0, ln);
        PFStash(tkIdent, red0OffA[rk], 8, ln);
        if redIsMaxA[rk] then PFStash(tkGt, 0, 0, ln) else PFStash(tkLt, 0, 0, ln);
        PFStash(tkIdent, capNmOff[redCapIdxA[rk]], capNmLen[redCapIdxA[rk]], ln);
        PFStash(tkCaret, 0, 0, ln);
        PFStash(tkThen, 0, 0, ln);
        PFStash(tkIdent, capNmOff[redCapIdxA[rk]], capNmLen[redCapIdxA[rk]], ln);
        PFStash(tkCaret, 0, 0, ln);
        PFStash(tkAssign, 0, 0, ln);
        PFStash(tkIdent, red0OffA[rk], 8, ln);
        PFStash(tkSemicolon, 0, 0, ln);
      end
      else
      begin
        PFStash(tkIdent, capNmOff[redCapIdxA[rk]], capNmLen[redCapIdxA[rk]], ln);
        PFStash(tkCaret, 0, 0, ln);
        PFStash(tkAssign, 0, 0, ln);
        PFStash(tkIdent, capNmOff[redCapIdxA[rk]], capNmLen[redCapIdxA[rk]], ln);
        PFStash(tkCaret, 0, 0, ln);
        PFStash(redOpA[rk], 0, 0, ln);
        PFStash(tkIdent, red0OffA[rk], 8, ln);
        PFStash(tkSemicolon, 0, 0, ln);
      end;
    end;
    PFStash(tkIdent, NestStrOff('PXXReduceUnlock'), 15, ln);
    PFStash(tkSemicolon, 0, 0, ln);
  end;
  PFStash(tkEnd, 0, 0, ln);
  PFStash(tkSemicolon, 0, 0, ln);

  { (3) PXXParallelFor(lo, hi, @<wname>, ctx) — or, with a policy clause,
    PXXParallelForPP(lo, hi, @<wname>, ctx, @policy) — wrapped in AN_PARFOR.
    ctx = the enclosing frame pointer when the body captures locals (workers read
    each capture at ctx + its frame offset), else nil. }
  a1 := AllocNode(AN_ARG); ASTLeft[a1] := loNode; ASTTk[a1] := Ord(tyInt64);
  a2 := AllocNode(AN_ARG); ASTLeft[a2] := hiNode; ASTTk[a2] := Ord(tyInt64);
  procAddr := AllocNode(AN_PROCADDR); ASTIVal[procAddr] := workerIdx; ASTTk[procAddr] := Ord(tyPointer);
  a3 := AllocNode(AN_ARG); ASTLeft[a3] := procAddr; ASTTk[a3] := Ord(tyPointer);
  if capCount > 0 then
    ctxNode := AllocNode(AN_FRAME)
  else
  begin
    ctxNode := AllocNode(AN_INT_LIT); ASTIVal[ctxNode] := 0;
  end;
  ASTTk[ctxNode] := Ord(tyPointer);
  a4 := AllocNode(AN_ARG); ASTLeft[a4] := ctxNode; ASTTk[a4] := Ord(tyPointer);
  ASTRight[a1] := a2; ASTRight[a2] := a3; ASTRight[a3] := a4;
  if hasPolicy then
  begin
    polAddr := AllocNode(AN_ADDR); ASTLeft[polAddr] := policyNode; ASTTk[polAddr] := Ord(tyPointer);
    a5 := AllocNode(AN_ARG); ASTLeft[a5] := polAddr; ASTTk[a5] := Ord(tyPointer);
    ASTRight[a4] := a5; ASTRight[a5] := -1;
    callNode := AllocNode(AN_CALL); ASTIVal[callNode] := ppiP;
  end
  else if hasNamedPolicy then
  begin
    { 5 folded int args: distOrd, workersOrd, fixedN, capPct, minChunk }
    polVals[0] := polDistOrd; polVals[1] := polWorkersOrd; polVals[2] := polFixedN;
    polVals[3] := polCapPct;  polVals[4] := polMinChunk;
    prevArg := a4;
    for ai := 0 to 4 do
    begin
      an := AllocNode(AN_INT_LIT); ASTIVal[an] := polVals[ai]; ASTTk[an] := Ord(tyInteger);
      a5 := AllocNode(AN_ARG); ASTLeft[a5] := an; ASTTk[a5] := Ord(tyInteger);
      ASTRight[prevArg] := a5; prevArg := a5;
    end;
    ASTRight[prevArg] := -1;
    callNode := AllocNode(AN_CALL); ASTIVal[callNode] := ppiN;
  end
  else
  begin
    ASTRight[a4] := -1;
    callNode := AllocNode(AN_CALL); ASTIVal[callNode] := ppi;
  end;
  ASTLeft[callNode] := a1; ASTRight[callNode] := -1;

  node := AllocNode(AN_PARFOR);
  ASTLeft[node] := callNode;
  Result := node;
end;

function StatementIsAssignment: Boolean;
{ Looking from CurTok, is the statement an ASSIGNMENT (a `:=` at bracket depth
  zero before the statement ends) or a CALL?

  ParseStatementAST decides which hand-rolled lvalue path to take from the
  first token alone, and two of those paths -- the record-name cast and the
  pointer-alias cast -- then walk the `^`/`.field` chain with RecFieldType and
  finish on a hard `Expect(:=)`. A METHOD at the end of that chain is not a
  field, so `PRec(q)^.o.M(1);` and `PPVmt(Self)^.__ClassRef.GetHashList(...);`
  were a syntax error ("Expected: :=") while the very same expression READ
  fine on the right of an assignment. The class-cast path already had the
  answer -- delegate the chain, then take the node if it came back a call --
  and this predicate is what lets the other two ask the question first.
  bug-pascal-cast-deref-method-call-statement }
var i, depth: Integer;
begin
  Result := False;
  depth := 0;
  i := TokPos - 1;                 { index of CurTok }
  while i < TokCount do
  begin
    if (Tokens[i].Kind = tkLParen) or (Tokens[i].Kind = tkLBrack) then
      Inc(depth)
    else if (Tokens[i].Kind = tkRParen) or (Tokens[i].Kind = tkRBrack) then
      Dec(depth)
    else if (Tokens[i].Kind = tkAssign) and (depth <= 0) then
    begin
      Result := True;
      Exit;
    end
    else if (depth <= 0) and
            (Tokens[i].Kind in [tkSemicolon, tkEnd, tkElse, tkUntil,
                                tkFinally, tkExcept, tkEOF]) then
      Exit;
    Inc(i);
  end;
end;


function IsUntypedVarParamSym(symIdx: Integer): Boolean;
{ Is this symbol the current routine's UNTYPED by-ref parameter (`var x` with
  no type)? There is no per-symbol flag -- untypedness lives in the parallel
  ProcParamUntyped array, keyed by proc and slot, because Params[].SymIdx is
  -1 after RegisterProc and a param symbol does not outlive the callee's
  scope. Inside the body being parsed the name is unambiguous, so match on it.
  Used by the cast-as-lvalue arm: an untyped param is declared tyPointer and
  therefore has no declared width for the cast to disagree with, which is
  exactly what makes `Integer(x) := 99` legal there and a size error anywhere
  else. }
var i: Integer;
begin
  Result := False;
  if (CurProc < 0) or (symIdx < 0) or (symIdx >= SymCount) then Exit;
  if Syms[symIdx].Kind <> skParam then Exit;
  for i := 0 to Procs[CurProc].ParamCount - 1 do
    if ProcParamUntyped[CurProc * MAX_PROC_PARAMS + i] and
       CaseEqual(Procs[CurProc].Params[i].Name, Syms[symIdx].Name) then
    begin
      Result := True;
      Exit;
    end;
end;

{ Defined just below; ParseCastAsLValueStore is its `(` -consuming wrapper and
  the FPC seed build is single-pass, so the forward is mandatory rather than a
  style choice. }
function FinishCastAsLValueStore(valNode: Integer; castTk: TTypeKind): Integer; forward;

function BareDynArrayArgAhead(argNo: Integer): Boolean;
{ True when argument `argNo` (0-based) of the call whose `(` sits at TokPos is a
  BARE NAME denoting a dynamic array -- a plain symbol, a class var, or an
  implicit-Self field. Token-level, and deliberately conservative: every shape it
  cannot resolve answers False, so this predicate can only ADD acceptance and
  never redirect a call that binds something today.

  WHY IT EXISTS: THE GUARD ANSWERED WHETHER, NOT WHICH. SoftIntrinsicOpen asks
  whether ANY routine of the name is in scope, with no reference to the call's
  arguments -- and lib/rtl/sysutils.pas declares `Delete(var s: AnsiString;
  index, count)` and `Insert(const src: AnsiString; var dst: AnsiString; index)`,
  which FPC keeps in `system` and not in sysutils. So one `uses sysutils` closed
  the DYNAMIC-ARRAY Delete and Insert intrinsics for essentially every program in
  the tree, and the diagnostic named the string overload as the only candidate.
  A `var AnsiString` parameter cannot bind a dynamic array under any rule, so
  there is nothing ambiguous to arbitrate here; the shadow was simply never
  asked about the argument.

  Only the bare-name spelling is resolved. `Delete(obj.Items, i, 1)` with a
  string Delete in scope still takes the shadow -- that wants the general
  signature-aware answer, filed as
  bug-p-a-shadowed-soft-intrinsic-is-closed-without-consulting-the-arguments. }
var i, depth, argi, si: Integer; nm: AnsiString;
begin
  Result := False;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkLParen) then Exit;
  i := TokPos + 1; depth := 0; argi := 0;
  while (i < TokCount) and (argi < argNo) do
  begin
    if (Tokens[i].Kind = tkLParen) or (Tokens[i].Kind = tkLBrack) then Inc(depth)
    else if (Tokens[i].Kind = tkRBrack) then Dec(depth)
    else if Tokens[i].Kind = tkRParen then
    begin
      if depth = 0 then Exit;      { the call ended before argument argNo }
      Dec(depth);
    end
    else if (Tokens[i].Kind = tkComma) and (depth = 0) then Inc(argi);
    Inc(i);
  end;
  if (argi <> argNo) or (i + 1 >= TokCount) then Exit;
  { A bare name and nothing else: the next token must be the argument separator,
    which rules out `a.b`, `a[i]`, `a^` and a call -- each of which needs the
    expression parser to answer, not this. }
  if (Tokens[i].Kind <> tkIdent) or (Tokens[i + 1].Kind <> tkComma) then Exit;
  nm := GetTokenStr(i);
  si := FindVarSym(nm);
  if si >= 0 then
  begin
    Result := Syms[si].IsArray and (Syms[si].ArrLen = -1) and (SymDynDepth[si] >= 1);
    Exit;
  end;
  Result := (CurMethClass >= REC_UCLASS_BASE) and
            (RecFieldDynDepth(CurMethClass, nm) >= 1);
end;

function DynArrayReopensIntrinsic(const nm: AnsiString; argNo, qUnit: Integer): Boolean;
{ The dynamic-array Delete/Insert intrinsic, reopened past a shadow that could
  never have bound the call. THREE conditions, and dropping any one of them was
  measured wrong:

  * the shadow is a free routine taking a STRING at that position
    (IntrinsicShadowIsStringOnly) -- a user `Delete(var a: TA; ...)` still wins,
    which is what fpc does;
  * no METHOD of the enclosing class shadows the name -- that shadow is
    deliberate and stays;
  * the argument really is a dynamic array, resolved from the TOKENS
    (BareDynArrayArgAhead), because the shadow decision is made before anything
    is parsed.

  The wall this clears: lib/rtl/sysutils.pas declares `Delete(var s: AnsiString;
  index, count)` and `Insert(const src: AnsiString; var dst: AnsiString; index)`,
  which fpc keeps in `system` and not in sysutils -- so one `uses sysutils`
  closed the dynamic-array Delete and Insert for essentially every program in
  this tree. fcl-passrc's pscanner.pp:5025 and :5033 are the live case. }
begin
  Result := (qUnit = -1) and (not IntrinsicShadowedByMember(nm)) and
            IntrinsicShadowIsStringOnly(nm, argNo) and BareDynArrayArgAhead(argNo);
end;

function ParseCastAsLValueStore(castTk: TTypeKind): Integer;
{ `<TypeName>(target) := value` as a STATEMENT. Call with the type name already
  consumed and CurTok on the `(`; castTk is what the name resolved to.

  ONE body for both spellings of the same concept. It used to live inline in the
  `tkInteger_T, tkLongWord_T, tkChar_T, tkBoolean_T` case, which is why only
  those four worked: a builtin type spelled as an IDENTIFIER (`Pointer`,
  `PtrUInt`, `Int64`, `AnsiString`) never reached it and was looked up as a
  VARIABLE, giving `undefined variable (Pointer)` for a line whose rvalue twin
  `a := Pointer(b)` compiles. The same name, two lookup paths, one of them
  blind -- and the C4 pointer-alias arm below carries a comment saying exactly
  that about ITS own version of this bug, which is the third time this shape has
  been fixed one name at a time.
  devdocs/dev/normalise-dont-special-case.md

  The retag is the point of the whole thing: the target deref is stamped with the
  CAST's kind, so the store writes at the cast's width rather than the pointer's.
  bug-p-a-cast-as-lvalue-does-not-accept-a-builtin-type-name }
var valNode: Integer;
begin
  Expect(tkLParen, '(');
  ParseExpr;
  valNode := CurASTNode;
  Expect(tkRParen, ')');
  ParseCastAsLValueStore := FinishCastAsLValueStore(valNode, castTk);
end;

{ The half of the above that runs AFTER the operand exists: normalise a plain
  lvalue into a deref, retag it with the CAST's kind, then take `:= value`.

  SPLIT OUT RATHER THAN COPIED, because the second caller is the C4 string-alias
  arm, which cannot call the whole thing: it has already consumed `( expr )` by
  the time it knows the operand's kind, and the operand's kind is the only thing
  that tells a REINTERPRET (`type t = AnsiString; var p: Pointer; t(p) := 'abc'`)
  apart from a no-op over a string variable (`TS(s) := 'z'`, which must stay
  `s := v` and keep its refcounting). A copy here would have been the fourth
  copy of a store this file's own comments record being fixed one spelling at a
  time.
  bug-p-a-string-alias-cast-over-a-pointer-slot-is-a-no-op-and-reads-the-pointer }
function FinishCastAsLValueStore(valNode: Integer; castTk: TTypeKind): Integer;
var node, castPrevTok: Integer;
begin
  { AN INDEXED STRING CAST IS A DIFFERENT TARGET: `AnsiString(r)[3] := 'Z'`,
    which did not parse at all (`expected ')' before '['`) while its alias twin
    `t(r)[2] := 'X'` stored nowhere in silence.

    The normalisation below is for a WHOLE-VALUE target: it turns the operand
    into a deref and retags it, which is what `AnsiString(r) := 'abc'` needs and
    the exact opposite of what an element store needs. Here the cast NODE is the
    string, the subscript indexes its data, and the shared selector walk already
    answers tyChar for `[i]` over a string base -- so this adds a caller to that
    walk rather than a hand-rolled subscript arm, which is the choice this file
    makes everywhere a cast grows a suffix.

    ALIAS-SPELLED TARGETS NO LONGER ARRIVE HERE: refactor-p-one-lvalue-path-for-
    statements-and-expressions deleted the C4 statement arm that used to call
    in, and a cast-headed target now goes through ParseExpr, where the same
    subscript is built by the C4 arm's own rvalue twin. This head therefore
    serves the BUILT-IN name path only -- and stays, because that path still
    parses its own `( expr )` before it knows what follows.
    bug-p-indexing-a-string-cast-of-a-pointer-slot-reads-blank-and-stores-nowhere }
  if TypeIsAnyString(castTk) and (CurTok.Kind = tkLBrack) then
  begin
    if (castTk = tyAnsiString) and IsUntypedPlace(valNode) then
      node := UntypedPlaceAs(valNode, castTk, 0)
    else
    begin
      node := AllocNode(AN_PTR_CAST);
      ASTLeft[node] := valNode;
      ASTIVal[node] := -1;              { built-in cast, as the ident path does }
      ASTTk[node]   := Ord(castTk);
    end;
    valNode := ParseClassRecordSelectors(node, REC_NONE, castTk);
    Expect(tkAssign, ':=');
    ParseExpr;
    node := AllocNode(AN_ASSIGN);
    ASTLeft[node]  := valNode;
    ASTRight[node] := CurASTNode;
    FinishCastAsLValueStore := node;
    Exit;
  end;
  if ASTKind[valNode] <> AN_DEREF then
  begin
    { `Integer(v) := x` over a plain LVALUE, not a pointer deref: ordinary
      FPC, and the ONLY way to write through an untyped `var x` parameter
      (`procedure SetI(var x); begin Integer(x) := 99; end`) -- the
      Move/FillChar-shaped routine this dialect otherwise supports on the
      READ side, since `Integer(x)` as an r-value already worked.

      Normalised into the shape that already works rather than given a
      second store path: `Integer(v) := x` becomes `PInteger(@v)^ := x`,
      an AN_DEREF over AN_ADDR tagged with the cast's type. The deref arm
      below then retags and stores at the CAST's width, which is the whole
      point -- an untyped param is declared tyPointer, so storing through
      it directly would write 8 bytes into a 4-byte Integer.
      devdocs/dev/normalise-dont-special-case.md }
    if not IsASTLValue(valNode) then
      Error('cast-as-lvalue statement requires a variable or a pointer deref inside the cast');
    { FPC's rule is same-SIZE reinterpretation: `Integer(b) := 5` on a Byte
      is "Typecast has different size" there, and silently writing 4 bytes
      into 1 here would corrupt the neighbour. An UNTYPED var parameter is
      exempt -- it has no declared width to disagree with, which is what
      makes it the interesting case. }
    castPrevTok := -1;
    if ASTKind[valNode] = AN_IDENT then castPrevTok := ASTIVal[valNode];
    if not ((castPrevTok >= 0) and (castPrevTok < SymCount) and
            IsUntypedVarParamSym(castPrevTok)) then
      if TypeSlotSize(castTk) <> CastTargetBytes(valNode) then
        Error('cast-as-lvalue: the cast type must be the same size as the variable');
    node := AllocNode(AN_ADDR);
    ASTLeft[node] := valNode;
    ASTTk[node] := Ord(tyPointer);
    valNode := AllocNode(AN_DEREF);
    ASTLeft[valNode] := node;
  end;
  ASTTk[valNode] := Ord(castTk);
  if CurTok.Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq] then
  begin
    FinishCastAsLValueStore := FinishCompoundAssign(valNode);
    Exit;
  end;
  Expect(tkAssign, ':=');
  ParseExpr;
  node := AllocNode(AN_ASSIGN);
  ASTLeft[node] := valNode;
  ASTRight[node] := CurASTNode;
  FinishCastAsLValueStore := node;
end;

{ Hand a `var` argument of Val (position k of procIdx) over at the width the
  parameter DECLARES. Returns the node to pass; when the actual's width
  differs, that is a hidden temp of the parameter's type and `writeBack` is
  set to the `actual := temp` statement to run after the call (-1 otherwise).
  Only scalar actuals are marshalled -- anything else is passed as written and
  meets CheckVarArgWidth or the ordinary argument rules. }
function ValMarshalVarArg(procIdx, k, actual: Integer; var writeBack: Integer): Integer;
var pt, at: TTypeKind; tmp, ident: Integer;
begin
  Result := actual;
  writeBack := -1;
  if (procIdx < 0) or (k >= Procs[procIdx].ParamCount) or (actual < 0) then Exit;
  pt := Procs[procIdx].Params[k].TypeKind;
  at := IntToTypeKind(ASTTk[actual]);
  if not (TypeIsOrdinal(at) or TypeIsFloat(at)) then Exit;
  if TypeStorageSize(pt, -1) = TypeStorageSize(at, -1) then Exit;
  tmp := AllocVar('', pt);
  Result := GenMakeIdent(tmp, pt);
  ident := GenMakeIdent(tmp, pt);
  writeBack := AllocNode(AN_ASSIGN);
  ASTLeft[writeBack] := actual;
  ASTRight[writeBack] := ident;
end;

{ Dispose(p): FINALIZE p^, then FreeMem(p).

  It was FreeMem alone, so every managed thing the block held -- a record's
  AnsiString field, a ^string's string, a ^dynarray's array, a ^interface's
  reference, a ^Variant's payload -- was never released. `New(p); p^.s :=
  s2; Dispose(p)` leaked the string on every target (33 B/iter for a 16-char
  string, x86-64, i386, aarch64, arm32, riscv32, xtensa both ABIs), where fpc
  frees it. Measured, not reasoned: fpc reads 0 on the same rows.

  The finalize is built from the SAME nodes the hand-written spelling parses
  to -- `Finalize(p^)` for a record or Variant, `p^ := ''` for a string, `p^
  := nil` for a dyn array or interface, `Finalize(p^)` for a fixed array of
  any managed element -- so it lowers through the paths every
  assignment and every explicit Finalize already exercise, not a new one.

  Guarded by `p <> nil`: the string/nil stores and PXXVarClear would write
  through nil, and Dispose(nil) was harmless here before (fpc raises 216 on
  it for a managed pointee -- we keep the harmless answer rather than add a
  crash). The record helper is nil-safe on its own; the guard costs one
  compare and keeps every arm the same shape.

  The pointer is read up to three times (compare, finalize, free), so it must
  be re-readable with no effect. When it is not -- `Dispose(NextNode())`, a
  call, an index with a call in it -- it is evaluated ONCE into a hidden temp
  declared from the expression's own pointer alias (NodePtrAlias), exactly as
  `var t: PRec` would be, and everything below reads the temp. Pascal spells a
  function result's pointer type by name, so the alias is there for every
  call; only an expression with no alias at all keeps FreeMem alone. That arm
  leaked the managed pointee (Dispose(F()) was the one open leak of the
  pre-release sweep). }
{ ResetLastTypeChannel / LoadPointerAliasChannel: forwards in frontend_forwards.inc }

function SpillRunningIndices(n: Integer; var pre: Integer): Boolean;
{ Walk a designator's spine (element, field, dereference, cast) and move every
  ordinal INDEX that runs something into a hidden temp evaluated once, in
  source order, appending `t := <index>` to `pre`. `Slots[Pick()]` becomes
  `t := Pick(); ... Slots[t]`, which is re-readable and keeps every type the
  element already had -- the shape BuildDisposeStmt cannot type a whole-pointer
  temp for, because an element has no pointer alias of its own. False when
  anything that runs is left that is NOT an ordinal index (a call as the base,
  say); the tree is then partly rewritten, which is still one evaluation each. }
var idx, t: Integer; itk: TTypeKind;
begin
  Result := True;
  while n >= 0 do
  begin
    { the pointer or object a call gives, as the base: `F(x)^.Count` }
    if PasSourceNow and (ASTKind[n] in [AN_FIELD, AN_DEREF, AN_INDEX]) then
    begin
      idx := ASTLeft[n];
      if (idx >= 0) and (ASTKind[idx] in [AN_CALL, AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL, AN_INTF_CALL]) and
         (not IsNodeArray(idx)) then
      begin
        itk := IntToTypeKind(ASTTk[idx]);
        t := -1;
        if (itk = tyPointer) and (NodePtrAlias(idx) >= 0) then
        begin
          ResetLastTypeChannel;
          LoadPointerAliasChannel(NodePtrAlias(idx));
          t := AllocVar('', tyPointer);
          ResetLastTypeChannel;
        end
        else if (itk = tyClass) and (ResolveNodeRec(idx) >= REC_UCLASS_BASE) then
        begin
          t := AllocVar('', tyClass);
          Syms[t].RecName := ResolveNodeRec(idx);
        end;
        if t >= 0 then
        begin
          pre := GenMakeSeq(pre, GenMakeSeq(GenMakeAssign(GenMakeIdent(t, itk), idx), -1));
          ASTLeft[n] := GenMakeIdent(t, itk);
        end;
      end;
    end;
    case ASTKind[n] of
      AN_IDENT: Exit;
      AN_FIELD, AN_DEREF, AN_CLASS_CAST, AN_PTR_CAST, AN_AS_CAST:
        n := ASTLeft[n];
      AN_INDEX:
      begin
        if not SpillRunningIndices(ASTLeft[n], pre) then begin Result := False; Exit; end;
        idx := ASTRight[n];
        if ASTSubtreeRuns(idx, 0) then
        begin
          itk := IntToTypeKind(ASTTk[idx]);
          if not TypeIsOrdinal(itk) then begin Result := False; Exit; end;
          t := AllocVar('', itk);
          pre := GenMakeSeq(pre, GenMakeSeq(GenMakeAssign(GenMakeIdent(t, itk), idx), -1));
          ASTRight[n] := GenMakeIdent(t, itk);
        end;
        Exit;
      end;
    else
      begin Result := False; Exit; end;
    end;
  end;
end;

function PointeeByteSize(valNode: Integer): Integer;
{ Bytes of what the pointer designator valNode points at: New's block. }
var der, ai, recName, derefRem, derefBaseTk, derefBaseRec: Integer; tk: TTypeKind;
begin
  der := AllocNode(AN_DEREF);
  ASTLeft[der] := valNode;
  tk := tyInteger; recName := REC_NONE;
  ResolveDerefShape(valNode, tk, recName, derefRem, derefBaseTk, derefBaseRec);
  ASTSOffset[der] := derefRem;
  ASTSLen[der] := derefBaseTk;
  if derefBaseRec > 0 then ASTIVal[der] := derefBaseRec;
  ASTTk[der] := StrValTk(tk);
  ai := DerefPtrElemArrAi(der);
  if ai >= 0 then PointeeByteSize := ArrTypeByteSize(ai)
  else if (derefRem > 0) or (NodeDynDepth(der) > 0) then PointeeByteSize := TARGET_PTR_SIZE
  else if DerefFrozenStrSlotSize(der) > 0 then PointeeByteSize := DerefFrozenStrSlotSize(der)
  { a string[N] behind a field or an element: N is not recorded there, 255 holds any }
  else if TypeIsFrozenString(tk) then PointeeByteSize := SizeOfSlot(tk, DEFAULT_STR_CAP)
  else PointeeByteSize := TypeStorageSize(tk, recName);
end;

procedure DynElemShape(node: Integer; var tk, rec, row: Integer);
{ A dynamic array's element, a row in the form every spelling shares: behind a
  pointer or in a field a row is a hidden record of the same bytes. }
var fi: Integer;
begin
  tk := Ord(NodeDynBaseTk(node)); rec := NodeDynBaseRec(node); row := NodeDynElemRowLen(node);
  if tk <> Ord(tyRecord) then begin rec := REC_NONE; Exit; end;
  if not RowWrapIsPlain(rec) then Exit;
  fi := UClsFBase[rec - REC_UCLASS_BASE];
  tk := UFldTk[fi]; row := UFldArrLen[fi]; rec := UFldRec_[fi];
  if tk <> Ord(tyRecord) then rec := REC_NONE;
end;

function SameDynElem(a, b: Integer): Boolean;
var t1, r1, n1, t2, r2, n2: Integer;
begin
  DynElemShape(a, t1, r1, n1);
  DynElemShape(b, t2, r2, n2);
  Result := (t1 = t2) and (r1 = r2) and (n1 = n2);
end;

function DynEditOnlyIf(cond, pre, edit: Integer): Integer;
{ Delete of nothing and Insert of nothing leave the array alone, shared as it
  was: a fresh copy no longer followed the other name of it.
  bug-p-a-delete-that-removes-nothing-unshares-the-array }
var pair: Integer;
begin
  pair := AllocNode(AN_PAIR); ASTLeft[pair] := edit; ASTRight[pair] := -1;
  Result := AllocNode(AN_IF);
  ASTLeft[Result] := cond; ASTRight[Result] := pair;
  if pre >= 0 then Result := GenMakeSeq(pre, GenMakeSeq(Result, -1));
end;

function SpillOrdinal(n: Integer; var pre: Integer): Integer;
{ n, evaluated once before the statement; the node that reads it }
var t: Integer;
begin
  Result := n;
  if ASTKind[n] = AN_INT_LIT then Exit;
  t := AllocVar('', tyInteger);
  pre := GenMakeSeq(pre, GenMakeSeq(GenMakeAssign(GenMakeIdent(t, tyInteger), n), -1));
  Result := GenMakeIdent(t, tyInteger);
end;

function BuildDisposeStmt(valNode: Integer): Integer;
var freeCall, argSeq, der, fin, cond, nilLit, pair, emptyLit, rec: Integer;
    tk: TTypeKind; recName, derefRem, derefBaseTk, derefBaseRec: Integer;
    saCnt, saRec, saSz: Integer; saTk: TTypeKind;
    spill, spillAlias, spillSym: Integer;
begin
  spill := -1;
  if (IntToTypeKind(ASTTk[valNode]) = tyPointer) and (not ASTIsPoisoned(valNode)) and
     (not PureDesignator(valNode)) then
  begin
    spillAlias := NodePtrAlias(valNode);
    if spillAlias < 0 then
      { no pointer type to declare a temp with: make the designator itself
        re-readable by evaluating its running indices once. Whether that
        sufficed is PureDesignator's question below, not this one's. }
      SpillRunningIndices(valNode, spill)
    else
    begin
      ResetLastTypeChannel;
      LoadPointerAliasChannel(spillAlias);
      spillSym := AllocVar('', tyPointer);
      ResetLastTypeChannel;
      spill := GenMakeAssign(GenMakeIdent(spillSym, tyPointer), valNode);
      valNode := GenMakeIdent(spillSym, tyPointer);
    end;
  end;
  argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := valNode;
  freeCall := AllocNode(AN_CALL);
  ASTIVal[freeCall] := -Ord(tkFreeMem);
  ASTLeft[freeCall] := argSeq; ASTTk[freeCall] := Ord(tyInteger);
  Result := freeCall;
  if spill >= 0 then Result := GenMakeSeq(spill, GenMakeSeq(freeCall, -1));
  if (IntToTypeKind(ASTTk[valNode]) <> tyPointer) or ASTIsPoisoned(valNode) or
     (not PureDesignator(valNode)) then Exit;

  der := AllocNode(AN_DEREF);
  ASTLeft[der] := CloneAST(valNode);
  tk := tyInteger; recName := REC_NONE;
  ResolveDerefShape(ASTLeft[der], tk, recName, derefRem, derefBaseTk, derefBaseRec);
  ASTSOffset[der] := derefRem;
  ASTSLen[der] := derefBaseTk;
  if derefBaseRec > 0 then ASTIVal[der] := derefBaseRec;
  ASTTk[der] := StrValTk(tk);

  fin := -1;
  if PointeeManagementOps(valNode, saRec, saCnt) then
    fin := BuildManagedPtrOps(CloneAST(valNode), saRec, saCnt, True)
  else if FinalizeArrayInfo(der, saCnt, saTk, saRec, saSz) then
  begin
    { p: ^array[..] of T -- asked FIRST, because the deref carries the
      ELEMENT's type and the arms below would read one element }
    if ManagedElemKind(Ord(saTk), saRec) > 0 then
    begin
      fin := AllocNode(AN_MANAGED_INIT);
      ASTLeft[fin] := der; ASTRight[fin] := -1; ASTIVal[fin] := 1;
    end;
  end
  else if derefRem > 0 then
    { p: ^^T -- p^ is itself a pointer, which owns nothing }
    fin := -1
  else if NodeDynDepth(der) > 0 then
  begin
    nilLit := AllocNode(AN_INT_LIT); ASTTk[nilLit] := Ord(tyPointer);
    fin := GenMakeAssign(der, nilLit);
  end
  else if (tk = tyAnsiString) or (tk = tyString) then
  begin
    emptyLit := AllocNode(AN_STR_LIT);
    ASTSOffset[emptyLit] := 0; ASTSLen[emptyLit] := 0;
    ASTTk[emptyLit] := Ord(tyString);
    fin := GenMakeAssign(der, emptyLit);
  end
  else if tk = tyVariant then
  begin
    fin := AllocNode(AN_MANAGED_INIT);
    ASTLeft[fin] := der; ASTRight[fin] := -1; ASTIVal[fin] := 1;
  end
  else if tk = tyRecord then
  begin
    rec := ResolveNodeRec(der);
    if rec >= REC_UCLASS_BASE then
    begin
      if UClsIsInterface[rec - REC_UCLASS_BASE] then
      begin
        nilLit := AllocNode(AN_INT_LIT); ASTTk[nilLit] := Ord(tyPointer);
        fin := GenMakeAssign(der, nilLit);
      end
      else if RecordHasManagedFields(rec) then
      begin
        fin := AllocNode(AN_MANAGED_INIT);
        ASTLeft[fin] := der; ASTRight[fin] := -1; ASTIVal[fin] := 1;
      end;
    end;
  end;
  if fin < 0 then Exit;

  nilLit := AllocNode(AN_INT_LIT); ASTTk[nilLit] := Ord(tyPointer);
  cond := GenMakeBinop(tkNeq, CloneAST(valNode), nilLit, tyBoolean);
  pair := AllocNode(AN_PAIR); ASTLeft[pair] := fin; ASTRight[pair] := -1;
  Result := AllocNode(AN_IF);
  ASTLeft[Result] := cond; ASTRight[Result] := pair;
  Result := GenMakeSeq(Result, GenMakeSeq(freeCall, -1));
  if spill >= 0 then Result := GenMakeSeq(spill, Result);
end;

function BuildObjectCtorFailTail(ptrNode, ctorCall: Integer): Integer;
{ `if not <ctorCall> then begin Dispose(p); p := nil end` -- what follows the
  allocation in both spellings of the extended New. fpc's contract: a
  constructor that ran `Fail` leaves no block and a nil pointer.
  feature-p-legacy-value-object-types }
var notN, nilLit, pair: Integer;
begin
  notN := AllocNode(AN_NOT);
  ASTLeft[notN] := ctorCall;
  ASTTk[notN] := Ord(tyBoolean);
  nilLit := AllocNode(AN_INT_LIT); ASTTk[nilLit] := Ord(tyPointer);
  pair := AllocNode(AN_PAIR);
  ASTLeft[pair] := GenMakeSeq(BuildDisposeStmt(CloneAST(ptrNode)),
                     GenMakeSeq(GenMakeAssign(CloneAST(ptrNode), nilLit), -1));
  ASTRight[pair] := -1;
  Result := AllocNode(AN_IF);
  ASTLeft[Result] := notN; ASTRight[Result] := pair;
end;

function ParseObjectMethodArgAST(ptrNode: Integer; isCtor: Boolean;
                                 const which: string): Integer;
{ The second argument of the EXTENDED `New(p, Init(..))` / `Dispose(p, Done)`:
  a constructor (New) or destructor (Dispose) of p's old-style OBJECT, named
  bare and run on p^. Parsed as the body of `with p^ do` would be -- the with
  frame is what makes the bare `Init` resolve to p^'s method, with its
  arguments, overloads and all -- so no second method-call parser exists.

  Valid only because pxx's objects have no VMT (an ancestor and every virtual
  directive are refused at the declaration): the forms fpc documents as
  "allocate, set the VMT pointer, call the constructor" are then exactly
  "allocate, call the constructor", and nothing is silently skipped.
  Returns the call; on a constructor it is the Boolean value (False after
  `Fail`). feature-p-legacy-value-object-types }
var recv, rec, ci, saveDepth, m: Integer; tk: TTypeKind;
    rn, rem, btk, brec: Integer;
begin
  Result := -1;
  if not PureDesignator(ptrNode) then
    Error(which + ' with a constructor/destructor argument needs a plain pointer variable');
  recv := AllocNode(AN_DEREF);
  ASTLeft[recv] := CloneAST(ptrNode);
  tk := tyInteger; rn := REC_NONE;
  ResolveDerefShape(ASTLeft[recv], tk, rn, rem, btk, brec);
  ASTSOffset[recv] := rem;
  ASTSLen[recv] := btk;
  if brec > 0 then ASTIVal[recv] := brec;
  ASTTk[recv] := StrValTk(tk);
  rec := ResolveNodeRec(recv);
  ci := -1;
  if (tk = tyRecord) and (rem = 0) and (rec >= REC_UCLASS_BASE) then ci := rec - REC_UCLASS_BASE;
  if (ci < 0) or (not UClsIsRecord[ci]) then
    Error(which + ' with a constructor/destructor argument needs a pointer to an object type');
  if CurTok.Kind <> tkIdent then
    Error(which + ': expected a constructor or destructor name');

  saveDepth := WithStackDepth;
  WithStack[WithStackDepth] := recv;
  Inc(WithStackDepth);
  if isCtor then
  begin
    ParseExpr;
    Result := CurASTNode;
  end
  else
    Result := ParseStatementAST;
  WithStackDepth := saveDepth;

  { It must be a method of THIS object, and the right kind: a constructor
    (Boolean, see CurProcIsObjectCtor) for New, a procedure for Dispose. fpc
    also insists the Dispose one is a `destructor`; pxx does not record that
    for an object, so a plain procedure method is accepted there. }
  m := -1;
  if (Result >= 0) and (ASTKind[Result] = AN_CALL) and (ASTIVal[Result] >= 0) and
     (ASTIVal[Result] < ProcCount) then
    m := FindUMethByProc(ci, ASTIVal[Result]);
  if (m < 0) or (isCtor <> UMthIsCtor[m]) then
  begin
    if isCtor then
      Error('New: the second argument must be a constructor of the object')
    else
      Error('Dispose: the second argument must be a destructor of the object');
  end;
end;

function FinishCompoundAssign(valNode: Integer): Integer;
{ `a OP= e`, CurTok on OP=. Numbers and pointers get AN_COMPOUND_ASSIGN. For
  everything else -- strings, sets, records with operators, variants, dynamic
  arrays -- the statement is `a := a OP e`, so each operator has one meaning:
  e is read first, then `<a> OP <e>` is parsed with ParseFactor handing out the
  two operands, and every rule of the ordinary operator applies.
  A call in an index of a runs once (fpc runs it twice).
  bug-p-compound-assignment-to-a-string-crashes }
var ltk, rtk: TTypeKind; opTok, op: TTokenKind; rhs, pre: Integer; chk: Boolean;
begin
  opTok := CurTok.Kind;
  if opTok = tkPlusEq then op := tkPlus
  else if opTok = tkMinusEq then op := tkMinus
  else if opTok = tkStarEq then op := tkStar
  else op := tkSlash;
  Next;
  ParseExpr;
  rhs := CurASTNode;
  ltk := IntToTypeKind(ASTTk[valNode]);
  rtk := IntToTypeKind(ASTTk[rhs]);
  if ((TypeIsOrdinal(ltk) and not TypeIsFloat(rtk) and (opTok <> tkSlashEq)) or
      TypeIsFloat(ltk) or (ltk = tyPointer) or (ltk = tyCurrency)) and (NodeDynDepth(valNode) = 0) and
     (not NodeIsArrValue(valNode)) and
     (TypeIsOrdinal(rtk) or TypeIsFloat(rtk) or (rtk = tyPointer) or (rtk = tyCurrency)) then
  begin
    { under R+ or Q+ the long way, where that can be: only `a := a OP e` has
      the checks. bug-p-compound-assignments-are-not-range-checked }
    pre := -1;
    chk := PasSourceNow and TypeIsOrdinal(ltk) and (StmtRChecks or TokQChecks[TokPos - 1]);
    { ...and a Currency, whose sum is rounded }
    if PasSourceNow and (ltk = tyCurrency) then chk := True;
    if chk then chk := SpillRunningIndices(valNode, pre);
    if not chk then
    begin
    Result := AllocNode(AN_COMPOUND_ASSIGN);
    ASTLeft[Result] := valNode;
    ASTRight[Result] := rhs;
    ASTIVal[Result] := Ord(op);
    ASTTk[Result] := ASTTk[valNode];
    if pre >= 0 then Result := GenMakeSeq(pre, GenMakeSeq(Result, -1));
    Exit;
    end;
  end
  else
  begin
    pre := -1;
    if not SpillRunningIndices(valNode, pre) then
      Error('the target of a compound assignment has a call in it that would run twice; use a variable');
  end;
  { what follows e is CurTok; the operator's Next reads it again }
  CompSeedTok := TokPos - 1;
  CompSeedOp := op;
  CompSeed[0] := CloneAST(valNode);
  CompSeed[1] := rhs;
  ParseExpr;
  Result := GenMakeAssign(valNode, CurASTNode);
  if pre >= 0 then Result := GenMakeSeq(pre, GenMakeSeq(Result, -1));
end;

function ParseStatementAST: Integer;
var
  smmiS, pvSig, pvTarget, smSelfNode, fanSym, mrefNode, incPre: Integer;
  pvLastArg: Integer;   { FillDefaultArgs' running tail for a PARENLESS proc-var call }
  pvIsMeth: Boolean;
  newCtor: Integer;   { extended New(p, Init)/Dispose(p, Done) }
  name: AnsiString;
  stSpell: AnsiString;   { the token a statement cannot start with, as typed }
   idx, procIdx, i, si, node, valNode, stepsNode, opNode, argSeq, argIdx, exprNode, lastArg, identTokIdx: Integer;
  nArgs, argsHead, currArg: Integer; argTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  kwIdx, slotIdx: Integer;   { NilPy keyword argument: binding+1, and the param it fills }
  sBrkArg: Integer;   { the shared bracket door's result -- see the delegation below }
  isLn, slIsArrTarget, slIsDynArr, frDot: Boolean;
  slPlace: Boolean;      { SetLength(string(x), n), x untyped: the cast makes the place }
  slCastDrop: Boolean;   { SetLength(TS(s), n): a STRING-typed cast around the target, dropped rather than reinterpreted }
  slCastTk: TTypeKind;   { ...and the kind that decided it }
  slClampPre: Integer;   { a frozen-string SetLength's clamp statements, run before it (ClampFrozenSetLenCount) }
  smci, smmii, smpii, smcallNode, smselfArg, smLastArg, smArgSeq, smMai, smSelfIdx: Integer;
  smArityBad: Boolean;   { the bare implicit-Self site already reported arity by NAME -- see its call tail }
  castPrevTok, qUnit, failLit: Integer;
  castFieldName: AnsiString; castTk: TTypeKind;
  { aliasIdx / fieldNode / indexNode / castRec / castElemTk / castElemRec /
    pcharCast, and before them castDerefRem / castDerefBaseTk /
    castDerefBaseRec / stDelegated, all LEFT THIS BLOCK with the two
    hand-rolled cast-target walks. Nothing in this routine holds a cast's shape
    any more: the expression parser does.
    refactor-p-one-lvalue-path-for-statements-and-expressions }
  lfTmp, lfCall, lfAsn: Integer;   { LoadFile into a non-identifier destination — see its parse arm }
  lfPathTmp, lfPathAsn: Integer;   { ...and FROM a non-identifier path, normalised the same way }
  decVal, decNode: Integer; strIsFloat: Boolean;
  valTmpSym, valTmpAssign, valTmpIdent, ckEnum: Integer;
  frozenDest: Integer;   { Insert/Delete over a FROZEN string destination: the original lvalue, read-modify-written through a managed temp. -1 = the destination is already managed. See BuildFrozenStrVarArgRMW. }
  miArg, miEmpty, miCnt: Integer; miIsFin: Boolean; miArgTk: TTypeKind;   { Initialize/Finalize }
  miSaCnt, miSaRec, miSaSz: Integer; miSaTk: TTypeKind;   { ...its whole-fixed-array probe }
  pfIsPF: Boolean; pfK, pfDepth: Integer;
  insSrcSym: Integer;   { Insert(srcArr, arr, i): the source array's symbol, else -1 }
  insSplice: Boolean;   { …and whether this call IS the splice — true for a named source array AND for a retagged element list, which has no symbol }
  savedErrCount: Integer;   { recovered-diagnostic watermark, for statement resync }
  assertPosNode: Integer;   { synthesised ' (file.pas, line N)' literal for __pxxAssert, or -1 }
  assertMsgLit, assertArg: Integer;   { the empty-message literal a 1-arg Assert needs, and the AN_ARG carrying either }
  assertPosText: AnsiString;
  ownNameLV: Boolean;   { this ident is the enclosing function's RESULT VAR, not a call -- see below }
begin
  { -1 for every statement but an `Assert` the alias site below rewrites. Set
    here rather than at that site because the arm that CONSUMES it sits in the
    generic call path, which every call reaches. }
  assertPosNode := -1;
  if UnitPropCount > 0 then ExpandUnitProperty(True);
  { `System.WriteLn(x)`: these four are keywords to the lexer, which the
    qualifier strip of ordinary names (EatSystemQualifier) does not take }
  if (CurTok.Kind = tkIdent) and (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
     (Tokens[TokPos + 1].Kind in [tkRead, tkwrite, tkReadln, tkwriteln]) and
     CaseEqual(CurTok.SVal, 'System') and (FindUnitOrAlias('system') < 0) and (FindSym('System') < 0) then
  begin
    Next; Next;
  end;
  { `parallel for` soft keyword: `parallel` lexes as a plain ident, so it is a
    parallel-for only when followed by `for`, or by a policy clause `(...)` whose
    matching `)` is itself followed by `for` (`parallel(P) for`). Everywhere else
    (incl. an ordinary `parallel(x)` call) it stays a normal identifier. }
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'parallel')
     and (TokPos < TokCount) then
  begin
    pfIsPF := False;
    if Tokens[TokPos].Kind = tkFor then pfIsPF := True
    else if Tokens[TokPos].Kind = tkLParen then
    begin
      { scan to the matching ) then peek for `for` }
      pfDepth := 0; pfK := TokPos;
      while pfK < TokCount do
      begin
        if Tokens[pfK].Kind = tkLParen then Inc(pfDepth)
        else if Tokens[pfK].Kind = tkRParen then
        begin Dec(pfDepth); if pfDepth = 0 then Break; end;
        Inc(pfK);
      end;
      if (pfDepth = 0) and (pfK + 1 < TokCount) and (Tokens[pfK + 1].Kind = tkFor) then
        pfIsPF := True;
    end;
    if pfIsPF then begin Result := ParseParallelFor; Exit; end;
  end;

  { {$R} is governed by the mode at the STATEMENT's first token — a directive
    between the RHS and the statement end must not retro-apply (trange4.pp:
    `x:=y {$R+} end`). AllocNode(AN_ASSIGN) reads this anchor. }
  if (TokPos > 0) and (TokPos <= TokCount) then
    StmtRChecks := TokRChecks[TokPos - 1];
  if (TokPos > 0) and (TokPos <= TokCount) then
    StmtIChecks := TokIChecks[TokPos - 1];
  if (TokPos > 0) and (TokPos <= TokCount) then
    StmtNChecks := Integer(TokNChecks[TokPos - 1] and TOKN_NILCHK_MASK);
  { A GLOBAL user routine named Read/Write/Readln/Writeln, called unqualified as
    a STATEMENT. Rewritten to tkIdent here, before the dispatch, so it lands in
    the ordinary tkIdent call arm -- exactly what ParseFactorCore does for the
    method case, and for that arm's stated reason: the tkIdent path already asks
    the overload and arity questions correctly, and a fresh copy of it beside
    the intrinsic arm is the copy that drifts.
    devdocs/dev/normalise-dont-special-case.md

    ASKED AFTER THE METHOD PREDICATE, which the tkwrite/tkRead arm below still
    owns: inside a method, an unqualified name means the member. And gated on a
    following `(` inside the predicate, so the own-name result assignment
    (`Write := x`, handled in that arm) and every bare console `Writeln` are
    untouched -- `:=` `.` `[` `^` are disjoint from `(`.
    bug-p-read-write-exit-and-halt-cannot-be-declared-as-user-routines }
  if ((CurTok.Kind = tkDefault) and IntrinsicNamesSelfMethodHere) or
     { `with Stream do Write(x, 4)` printed x
       bug-p-write-inside-with-does-not-call-the-operands-method }
     WithNamesIOHere or
     (IntrinsicNamesGlobalRoutineHere and not IntrinsicNamesSelfMethodHere) then
  begin
    CurTok.Kind := tkIdent;
    if (TokPos - 1) >= 0 then Tokens[TokPos - 1].Kind := tkIdent;
  end;
  if AnyIntrinsicNamedMeth then
    if MemberBeatsIntrinsic(node, castTk) then
    begin
      Result := node;
      Exit;
    end;

  node := -1;
  case CurTok.Kind of
    tkInteger:
    begin
      { A NUMERIC label at statement position -- `1: Writeln(...)`. The
        IDENTIFIER form is handled inside the tkIdent case far below, which a
        number never reaches, so `1:` was a syntax error even with the label
        declared. Only a following ':' makes it a label; anything else keeps
        the diagnostic a statement starting with a number deserves. }
      if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkColon) then
      begin
        node := AllocNode(AN_LABEL);
        LabelSpanOfTok(TokPos-1, ASTSOffset[node], ASTSLen[node]);
        Next; Next;   { the number and the ':' }
        Result := node;
        Exit;
      end;
      Error('a statement cannot start with a number');
    end;
    tkInteger_T, tkLongWord_T, tkChar_T, tkBoolean_T:
    begin
      { Cast-as-lvalue store: `Integer(expr^) := v` (fgl's
        `T(inherited Insert(Index)^) := Item` after substitution). The body is
        ParseCastAsLValueStore, shared with the IDENTIFIER-spelled builtin type
        names below -- `Pointer(p^) := q` is the same statement and used to be
        `undefined variable (Pointer)` because only these four keyword tokens
        reached the code. }
      castTk := tyInteger;
      if CurTok.Kind = tkLongWord_T then castTk := tyUInt32
      else if CurTok.Kind = tkChar_T then castTk := tyChar
      else if CurTok.Kind = tkBoolean_T then castTk := tyBoolean
      else if CaseEqual(CurTok.SVal, 'byte') then castTk := tyUInt8
      else if CaseEqual(CurTok.SVal, 'longint') or CaseEqual(CurTok.SVal, 'integer') then castTk := tyInteger
      else if CaseEqual(CurTok.SVal, 'int64') then castTk := tyInt64;
      Next;
      node := ParseCastAsLValueStore(castTk);
    end;
    tkReal_T, tkSingle_T, tkDouble_T, tkExtended_T:
    begin
      { `Double(b) := 1.0`: a real type over the bytes of a variable }
      if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        if CurTok.Kind = tkSingle_T then castTk := tySingle else castTk := tyDouble;
        Next;
        node := ParseCastAsLValueStore(castTk);
      end
      { a class routine of a helper, called for its effect }
      else if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) then
      begin
        Inc(StmtCallDepth);
        ParseExpr;
        Dec(StmtCallDepth);
        node := CurASTNode;
      end
      else
        Error('a statement cannot start with a type name');
    end;
    tkString_T:
    begin
      { `string(p^) := v`. This did NOT fall through to an error the way the
        identifier-spelled names did -- it parsed as something else and SILENTLY
        WROTE NOTHING, which is how fgl's string list read back empty and its
        string map raised EListError on a key it thought it had stored. Silent is
        worse than the sibling's diagnostic, and it is the same statement.
        Managed/frozen chosen exactly as the expression-side cast chooses it.
        bug-p-a-cast-as-lvalue-does-not-accept-a-builtin-type-name }
      if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        if PasDefineExists('PXX_MANAGED_STRING') then castTk := tyAnsiString
        else castTk := tyString;
        Next;
        node := ParseCastAsLValueStore(castTk);
      end
      else if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) then
      begin
        Inc(StmtCallDepth);
        ParseExpr;
        Dec(StmtCallDepth);
        node := CurASTNode;
      end
      else
        Error('a statement cannot start with a type name');
    end;
    tkVar:
    begin
      { The switch is OFF-only: `--no-lazy-var` is the option, and the old text
        told the user to pass `--lazy-var`, which pxx rejects as unknown. }
      if not EnableLazyVar then Error('inline `var` declarations are disabled by --no-lazy-var; drop that option to allow them');
      Next;
      node := ParseLazyVarDeclAST;
    end;

    tkwriteln, tkwrite, tkReadln, tkRead:
    begin
      { A function named Read/Write/Readln/Writeln assigning its own result:
        `Read := x` / `Write.field := x`. The name lexes as an intrinsic token, so
        catch the own-name result assignment before the intrinsic statement —
        otherwise it silently misparses as a Read/Write intrinsic. }
      if OwnNameLValueHere(CurTok.SVal) then
      begin
        { Assigning the function result by its own name, where that name is an
          intrinsic keyword (Read/Write/Readln/Writeln). Build the same
          AN_ASSIGN(Result, expr) as the non-keyword own-name path in the tkIdent
          case. See bug-virtual-keyword-name-result. }
        Next;   { consume the keyword-name token }
        { One path for both shapes -- see the note on the tkIdent twin below. }
        valNode := ParseLValueAST(Procs[CurProc].RetSymIdx, TokPos - 2);
        Expect(tkAssign, ':=');
        ParseExpr;
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := CurASTNode;
      end
      else if IntrinsicNamesSelfMethodHere then
      begin
        { An unqualified `Read`/`Write`/`Readln`/`Writeln` naming a METHOD of the
          enclosing class binds to that member (Self.method), like FPC — not the
          console intrinsic. The names lex as intrinsic keyword tokens, so this is
          caught here before the intrinsic statement. Guarded on a following `(`,
          so a bare console `Write`/`Writeln` (or a class with no such member)
          keeps the intrinsic path; the own-name result assignment is rejected
          above. Mirrors the implicit-Self method statement dispatch in the tkIdent
          case. See bug-bare-read-write-in-method-hits-intrinsic. }
        smci := SelfMemberCi(CurTok.SVal);
        { ARITY-GATED above and TYPE-selected here, both of which this branch
          used to skip -- it asked FindUMeth, which answers on the NAME alone.
          Two consequences, and only the second one was visible:

            * a call no overload could accept still bound to the member, so
              `Write(f, 'payload')` inside a method named `write` became a
              3-argument call to a 2-parameter method. i386/arm32/aarch64 refuse
              that; x86-64 does not, and it wrote an EMPTY FILE and returned
              True. lib/rtl/configparser.pas is written in that shape, and FPC
              rejects the same source outright ("Wrong number of parameters
              specified for call to write"), so it built nowhere and ran wrong
              on the one target that took it.
            * with two same-arity overloads the FIRST body won whatever was
              passed -- the defect FindUMethOverloadAhead exists to fix.

          The tkIdent twin this branch says it mirrors already asked both
          questions. This is the copy that did not, which is the arm that stays
          broken. Now they ask the same thing.
          bug-p-a-write-call-inside-a-method-named-write-binds-to-the-member-whatever-its-arity }
        smmii := FindUMethOverloadAhead(smci, CurTok.SVal, CountCallArgsAhead);
        if smmii < 0 then smmii := FindUMethArityStrict(smci, CurTok.SVal, CountCallArgsAhead);
        smpii := UMthProc_[smmii];
        Next; { consume the method name token }
        smSelfIdx := Procs[CurProc].Params[0].SymIdx;
        smselfArg := AllocNode(AN_ARG);
        valNode := AllocNode(AN_IDENT);
        ASTIVal[valNode] := smSelfIdx;
        ASTTk[valNode] := Ord(tyClass);
        ASTLeft[smselfArg] := valNode;
        if UMthVirSlot[smmii] >= 0 then
        begin
          smcallNode := AllocNode(AN_VIRTUAL_CALL);
          ASTRight[smcallNode] := UMthVirSlot[smmii];
        end
        else
          smcallNode := AllocNode(AN_CALL);
        ASTIVal[smcallNode] := smpii;
        if smpii >= 0 then
          ASTTk[smcallNode] := Ord(Procs[smpii].RetType)
        else
          ASTTk[smcallNode] := Ord(tyInteger);
        ASTLeft[smcallNode] := smselfArg;
        smLastArg := smselfArg;
        Next; { consume '(' }
        smMai := 1;
        while CurTok.Kind <> tkRParen do
        begin
          ParseExpr;
          smArgSeq := AllocNode(AN_ARG);
          ASTLeft[smArgSeq] := CurASTNode;
          ASTRight[smLastArg] := smArgSeq;
          smLastArg := smArgSeq;
          Inc(smMai);
          if CurTok.Kind = tkComma then Next;
        end;
        Expect(tkRParen, ')');
        node := smcallNode;
      end
      else if (CurTok.Kind = tkwriteln) or (CurTok.Kind = tkwrite) then
      begin
        isLn := CurTok.Kind = tkwriteln; Next;
        node := ParsewriteArgsAST(isLn);
      end
      else
      begin
        isLn := CurTok.Kind = tkReadln; Next;
        node := ParseReadArgsAST(isLn);
      end;
    end;

    tkRaise:
    begin
      Next;
      valNode := -1;
      if CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkExcept, tkUntil, tkEOF] then
      begin
        if ExceptionHandlerParseDepth = 0 then
          Error('raise without expression requires an exception handler');
        if (BareRaiseDepth = 0) or (ExceptionHandlerParseDepth + 1 < BareRaiseDepth) then
          BareRaiseDepth := ExceptionHandlerParseDepth + 1;
      end
      else
      begin
        ParseExpr;
        valNode := CurASTNode;
        { FPC `raise E at addr[, frame]`: the at-clause only overrides the
          REPORTED address/frame. pxx's unwinder derives both itself — skip
          the clause tokens (they may use FPC-only get_caller_addr/get_frame
          intrinsics, so don't semantically parse them). }
        if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'at') then
          while not (CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkExcept, tkUntil, tkEOF]) do
            Next;
      end;
      node := AllocNode(AN_RAISE);
      ASTLeft[node] := valNode;
    end;





    tkIf:     begin Next; node := ParseIfStatementAST;    end;
    tkWhile:  begin Next; node := ParseWhileStatementAST; end;
    tkFor:    begin Next; node := ParseForStatementAST;   end;
    tkRepeat: begin Next; node := ParseRepeatStatementAST; end;
    tkCase:   begin Next; node := ParseCaseStatementAST;  end;
    tkTry:    begin Next; node := ParseTryStatementAST; end;
    tkWith:   begin Next; node := ParseWithStatementAST;  end;
    tkAsm:    begin Next; node := ParseAsmStatementAST;   end;

    tkBegin:
    begin
      Next;
      node := ParseBlockAST;
      Expect(tkEnd, 'end');
    end;

    tkIdent:
    begin
      name := CurTok.SVal;
      qUnit := ConsumeUnitQualifier(name);
      { ASSIGNING THE FUNCTION RESULT BY ITS OWN NAME, where that name is also a
        SOFT-KEYWORD intrinsic statement. `function exit(x: LongInt): Boolean`
        with `exit := x > 0` in its body was `a statement cannot start with ':='`
        -- the Halt/Exit arm below took the name, consumed it, produced AN_EXIT,
        and left the `:=` for the caller to trip over. `Result := x > 0` in the
        same function compiles and runs, which is what made this look like a
        declaration problem: the routine declares fine and always did.

        The keyword-TOKEN twin of this is in the tkwrite/tkRead arm above and
        was written first; this is the soft-keyword half, which is the arm that
        stayed broken. devdocs/dev/normalise-dont-special-case.md

        OwnNameLValueHere (pasparser_lval.inc) is the rule, extracted here from
        the tkIdent arm that already had it. NOT OwnNameResultSym, which answers
        about a READ and carries a {$mode delphi} delta that is correct for one:
        in Delphi a bare own-name READ is a reference to the routine. A WRITE is
        the Result synonym in Delphi too -- measured against fpc 3.2.2 -Mdelphi,
        which compiles and runs it, as does pxx today -- so reusing the read
        predicate would have imported a read-only rule and refused working
        sources. Two questions, one name away from each other.

        Asked ONCE, before the chain, and consumed by the two arms that have a
        BARE statement form. Every other arm already requires a following `(`. }
      ownNameLV := OwnNameLValueHere(name);
      { Initialize(x) / Finalize(x) — System.

        Both used to be no-ops (Finalize parsed-and-discarded its argument,
        Initialize did not exist), which made `Finalize(s)` leave `len=5
        [hello]` where FPC prints `len=0 []`: FPC-shaped code that compiles,
        runs, and silently does not do what it says. They now lower onto the
        ARC machinery that already exists — see AN_MANAGED_INIT.

        The count form `Finalize(x, n)` — x as the FIRST of n consecutive
        elements — is the one FPC's own RTL uses wherever the count is not a
        compile-time constant, and it is IMPLEMENTED here rather than refused.
        It was refused until 2026-09-11, on the argument that accepting it
        would put the silent no-op straight back in the one shape that leaks an
        array's worth of references instead of one. That argument was about
        ACCEPTING-AND-IGNORING and stays true; it is not an argument against
        doing the work, which is a loop over the one-element helper. }
      if (qUnit < 0) and (CaseEqual(name, 'Finalize') or CaseEqual(name, 'Initialize')) and
         (Tokens[TokPos].Kind = tkLParen) and
         (FindProc(name) < 0) and (FindSym(name) < 0) and
         ((CurSelfClass < REC_UCLASS_BASE) or
          (FindUMeth(CurSelfClass - REC_UCLASS_BASE, name) < 0)) then
      begin
        miIsFin := CaseEqual(name, 'Finalize');
        Next; Expect(tkLParen, '(');
        ParseExpr;
        miArg := CurASTNode;
        miArgTk := LastExprTk;   { CAPTURED BEFORE the count expression
          overwrites it -- LastExprTk is the LAST expression parsed, and the
          string desugar below asks about the FIRST. Without this, `Finalize(s,
          n)` read the count's kind and took the scalar arm. }
        miCnt := -1;
        if CurTok.Kind = tkComma then
        begin
          Next;
          ParseExpr;
          miCnt := CurASTNode;
          { the elements are rows: n of them are n * the row's length values
            bug-p-finalize-of-n-rows-counts-strings }
          if StaticArraySourceInfo(miArg, miSaCnt, miSaTk, miSaRec, miSaSz) and (miSaCnt > 1) then
          begin
            miEmpty := AllocNode(AN_INT_LIT);
            ASTIVal[miEmpty] := miSaCnt; ASTTk[miEmpty] := Ord(tyInt64);
            miCnt := AllocNode(AN_BINOP);
            ASTLeft[miCnt] := CurASTNode; ASTRight[miCnt] := miEmpty;
            ASTIVal[miCnt] := Ord(tkStar); ASTTk[miCnt] := Ord(tyInt64);
          end;
        end;
        Expect(tkRParen, ')');
        { a record with class operators, or a fixed array of them }
        if (IntToTypeKind(ASTTk[miArg]) = tyRecord) and (NodeDynDepth(miArg) = 0) and not HandleArrayElem(miArg, miSaRec) then
        begin
          if StaticArraySourceInfo(miArg, miSaCnt, miSaTk, miSaRec, miSaSz) then
          begin
            if (miCnt < 0) and (miSaTk = tyRecord) then miCnt := GenMakeIntLit(miSaCnt);
          end
          else miSaRec := ResolveNodeRec(miArg);
          if RecRunsManagementOps(miSaRec) then
          begin
            Result := BuildManagedPtrOps(GenMakeAddrOf(miArg), miSaRec, miCnt, miIsFin);
            Exit;
          end;
        end;
        { Finalize of a STRING is `x := ''` — literally. Assignment already
          releases the old reference and stores the new one, which is Finalize's
          definition down to both load-bearing properties: idempotent (the
          second one releases '' ) and it drops a REFERENCE, not the object.
          Desugaring here rather than hand-building the release in IR is the
          normalise-dont-special-case call, and it is not academic: the
          hand-built version passed the string's CONTENT to PXXStrDecRef instead
          of its handle and segfaulted, while this path is the one every
          assignment in the language already exercises. A zero-length literal
          needs no source text, so SOffset is irrelevant at SLen = 0. }
        { ...and the desugar is for the ONE-ELEMENT form only. `x := ''` says
          nothing about elements 1..n-1, so a count has to reach the lowering,
          which walks the descriptor per element. }
        { ...and NOT for a whole fixed array, whose node carries the ELEMENT's
          type: `Finalize(arrOfStr)` became `arr := ''`, which finalized
          nothing, where fpc empties every element. The lowering walks it. }
        { a dynamic array: `a := nil` releases it and empties the variable }
        if miIsFin and (miCnt < 0) and (NodeDynDepth(miArg) > 0) then
        begin
          miEmpty := AllocNode(AN_INT_LIT);
          ASTIVal[miEmpty] := 0;
          ASTTk[miEmpty] := Ord(tyPointer);
          Result := GenMakeAssign(miArg, miEmpty);
          Exit;
        end;
        { an interface: `x := nil`, which releases it
          bug-p-finalize-of-interfaces-and-of-arrays-of-two-dimensions }
        if miIsFin and (miCnt < 0) and (miArgTk = tyRecord) and
           RecIsComInterface(ResolveNodeRec(miArg)) and
           (not FinalizeArrayInfo(miArg, miSaCnt, miSaTk, miSaRec, miSaSz)) then
        begin
          miEmpty := AllocNode(AN_INT_LIT);
          ASTIVal[miEmpty] := 0;
          ASTTk[miEmpty] := Ord(tyPointer);
          Result := GenMakeAssign(miArg, miEmpty);
          Exit;
        end;
        if miIsFin and (miCnt < 0) and
           ((miArgTk = tyAnsiString) or (miArgTk = tyString)) and
           (not FinalizeArrayInfo(miArg, miSaCnt, miSaTk, miSaRec, miSaSz)) then
        begin
          miEmpty := AllocNode(AN_STR_LIT);
          ASTSOffset[miEmpty] := 0; ASTSLen[miEmpty] := 0;
          ASTTk[miEmpty] := Ord(tyString);
          Result := GenMakeAssign(miArg, miEmpty);
          Exit;
        end;
        Result := AllocNode(AN_MANAGED_INIT);
        ASTLeft[Result] := miArg;
        ASTRight[Result] := miCnt;   { -1 for the one-element form }
        if miIsFin then ASTIVal[Result] := 1 else ASTIVal[Result] := 0;
        Exit;
      end;

      { InitializeArray(p, TypeInfo(T), n) / FinalizeArray: n values of type T
        from p on, as Initialize(x, n) and Finalize(x, n) do. T has to be
        written there: a type information pointer carries no operators.
        feature-a-record-rtti-descriptors-for-initializearray-and-finalizearray }
      if (qUnit < 0) and (CaseEqual(name, 'FinalizeArray') or CaseEqual(name, 'InitializeArray')) and
         (Tokens[TokPos].Kind = tkLParen) and
         (FindProc(name) < 0) and (FindSym(name) < 0) and
         ((CurSelfClass < REC_UCLASS_BASE) or
          (FindUMeth(CurSelfClass - REC_UCLASS_BASE, name) < 0)) then
      begin
        miIsFin := CaseEqual(name, 'FinalizeArray');
        Next; Expect(tkLParen, '(');
        ParseExpr;
        miArg := CurASTNode;
        Expect(tkComma, ',');
        if not ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'TypeInfo')) then
          Error(name + ': the second argument must be TypeInfo(T), written out');
        Next; Expect(tkLParen, '(');
        if (CurTok.Kind = tkIdent) and (FindArrayType(CurTok.SVal) >= 0) then
          Error(name + ': an array type is not supported here; give its element type and the number of elements');
        ResetLastTypeChannel;
        miArgTk := ParseTypeKind;
        miSaRec := LastTypeRecId;
        ResetLastTypeChannel;
        Expect(tkRParen, ')');
        Expect(tkComma, ',');
        ParseExpr;
        miCnt := CurASTNode;
        Expect(tkRParen, ')');
        if (miArgTk = tyRecord) and (miSaRec >= REC_UCLASS_BASE) and not RecIsComInterface(miSaRec) then
        begin
          Result := BuildManagedPtrOps(miArg, miSaRec, miCnt, miIsFin);
          Exit;
        end;
        idx := AllocVar('', tyPointer);
        Syms[idx].PtrElemTk := miArgTk;
        Syms[idx].PtrElemRec := miSaRec;
        Result := AllocNode(AN_MANAGED_INIT);
        ASTLeft[Result] := AllocNode(AN_INDEX);
        ASTLeft[ASTLeft[Result]] := GenMakeIdent(idx, tyPointer);
        ASTRight[ASTLeft[Result]] := GenMakeIntLit(0);
        ASTTk[ASTLeft[Result]] := Ord(StrValTk(miArgTk));
        ASTRight[Result] := miCnt;
        ASTIVal[Result] := Ord(miIsFin);
        Result := GenMakeSeq(GenMakeAssign(GenMakeIdent(idx, tyPointer), miArg), GenMakeSeq(Result, -1));
        Exit;
      end;

      { Bare Move(...) / FillChar(...): soft-alias to the hidden builtin
        helpers (__pxxMove/__pxxFillChar) so the System primitives resolve
        with no `uses` (FPC parity) WITHOUT a real proc named Move/FillChar
        that would shadow a user proc, an in-scope symbol, or a method of the
        enclosing class (implicit-Self `Move(d)` inside a class with its own
        Move must stay a method call — the adventure-demo regression). }
      if (qUnit < 0) and (CaseEqual(name, 'Move') or CaseEqual(name, 'FillChar') or
          CaseEqual(name, 'FillByte') or CaseEqual(name, 'FillDWord') or
          CaseEqual(name, 'FillWord') or CaseEqual(name, 'FillQWord')) and
         (Tokens[TokPos].Kind = tkLParen) and
         SoftIntrinsicOpenSym(name, qUnit) and
         ((qUnit = -2) or (CurSelfClass < REC_UCLASS_BASE) or
          (FindUMeth(CurSelfClass - REC_UCLASS_BASE, name) < 0)) and
         { ...nor a member of the operand of a `with`, a helper's included }
         ((WithStackDepth = 0) or not PasSourceNow or not WithScopeTakesName(name)) and
         (FindProc('__pxxMove') >= 0) then
      begin
        { FillByte(x, n, b) = FillChar with an ordinal value; FillDWord fills
          n 4-byte words. Both route to the byte filler (FillDWord's count is
          scaled by the wrapper in builtin). }
        if CaseEqual(name, 'Move') then name := '__pxxMove'
        else if CaseEqual(name, 'FillDWord') then name := '__pxxFillDWord'
        else if CaseEqual(name, 'FillWord') then name := '__pxxFillWord'
        else if CaseEqual(name, 'FillQWord') then name := '__pxxFillQWord'
        else name := '__pxxFillChar';
      end;

      { Bare Assert(cond) / Assert(cond, msg) — System.Assert, with no `uses`. Same
        soft-alias discipline as Move/FillChar above: no real proc named Assert exists,
        so a user's own Assert (or a method of the enclosing class) still wins. The
        message is a defaulted parameter on the helper. }
      if (qUnit < 0) and CaseEqual(name, 'Assert') and
         (Tokens[TokPos].Kind = tkLParen) and
         (FindProc(name) < 0) and (FindSym(name) < 0) and
         ((qUnit = -2) or (CurSelfClass < REC_UCLASS_BASE) or
          (FindUMeth(CurSelfClass - REC_UCLASS_BASE, name) < 0)) and
         (FindProc('__pxxAssert') >= 0) then
      begin
        { {$ASSERTIONS OFF} / --no-assertions: the call is compiled OUT, and the
          CONDITION WITH IT. A runtime no-op would not do -- FPC does not
          evaluate the condition either, so an assertion whose condition has a
          side effect made the two dialects take different paths with no
          diagnostic (measured on v363: `Assert(Bump, ...)` under
          {$ASSERTIONS OFF} gave n=1 here against FPC's n=0).

          Suppressed HERE and not further down because this is the last point
          before the argument list is parsed: everything downstream has already
          built the condition into the AST, and dropping a node then is how a
          side effect survives a switch that promised to remove it. The token's
          own TokAssertions is read, not the global, so the switch is lexically
          scoped like {$Q} and {$R} -- a region of a file can differ from the
          rest of it.

          An empty AN_SEQ is the statement that remains, which is exactly what
          `begin end` yields, so no lowering path needs a new case.
          feature-p-assertions-directive-and-position }
        if not TokAssertions[TokPos - 1] then
        begin
          Next;                { past `Assert`, onto the '(' SkipParenGroup wants }
          SkipParenGroup;
          Result := AllocNode(AN_SEQ);
          Exit;
        end;
        name := '__pxxAssert';
        { The position FPC appends to the failure message, composed HERE because
          it is a compile-time constant and passed as __pxxAssert's third
          (defaulted) parameter. Measured against fpc 3.2.2 rather than assumed:
          the file is the BASENAME, and when the Assert sits in an include it is
          the INCLUDE's name and line, not the including file's --
          `from-inc (inc1.inc, line 1).` PasSrcOfTok answers exactly that
          question, and falls back to the main source when no range covers the
          token (the main file before its first marker).
          feature-p-assertions-directive-and-position }
        assertPosText := PasSrcOfTok(TokPos - 1);
        if assertPosText = '' then assertPosText := DbgSrcName;
        i := Length(assertPosText);
        while (i > 0) and (assertPosText[i] <> '/') and (assertPosText[i] <> '\') do Dec(i);
        if i > 0 then
          assertPosText := Copy(assertPosText, i + 1, Length(assertPosText) - i);
        assertPosText := ' (' + assertPosText + ', line ' +
                         AIntToStr(Tokens[TokPos - 1].Line) + ')';
        assertPosNode := AllocNode(AN_STR_LIT);
        ASTSOffset[assertPosNode] := StoredName(assertPosText);
        ASTSLen[assertPosNode] := Length(assertPosText);
        ASTTk[assertPosNode] := Ord(tyString);
      end;
      { Label definition: 'labelname:' as a statement }
      if Tokens[TokPos].Kind = tkColon then
      begin
        node := AllocNode(AN_LABEL);
        LabelSpanOfTok(TokPos-1, ASTSOffset[node], ASTSLen[node]);
        Next; Next; { consume ident and colon }
        Result := node;
        Exit;
      end;
      { Indirect call through a procedural-type variable: v(args) as a statement. }
      si := FindSym(name);
      if (si >= 0) and (SymProcSig[si] >= 0) and (Tokens[TokPos].Kind = tkLParen) then
        node := ParseProcVarCallAST(si, SymProcSig[si])
      else if CaseEqual(name, 'inherited') then
      begin
        node := ParseInheritedCallAST;
        if CurTok.Kind = tkAssign then
        begin
          Next;
          valNode := node;
          ParseExpr;
          node := AllocNode(AN_ASSIGN);
          ASTLeft[node]  := valNode;
          ASTRight[node] := CurASTNode;
        end;
      end
      else if CaseEqual(name, 'yield') then
      begin
        { `yield E` — only inside a generator body; forbidden inside try/except/
          finally in v1 (sidesteps the cross-stack exception-frame swap). }
        if not CurProcIsGenerator then
          Error('yield must appear directly in a generator body, not in a ' +
                'nested routine (inline the helper for now)');
        if GenTryDepth > 0 then
          Error('yield inside try/except/finally is not allowed (v1)');
        Next;
        ParseExpr;
        exprNode := CurASTNode;
        { A record-returning call (or any non-addressable aggregate) yielded
          directly has no address for the stackful current-slot, so IRLowerAddress
          fell through to IR_UNSUPPORTED. Materialise it into a generator-frame
          local first, then yield that local — the same lvalue path that
          `tmp := MkRec(...)` uses. The stackful frame keeps the temp alive until
          the next resume. }
        if (IntToTypeKind(ASTTk[exprNode]) = tyRecord) and
           not (ASTKind[exprNode] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then
        begin
          idx := AllocVar('', tyRecord);
          InferSymTypeFromNode(idx, exprNode);
          AllocateSymOffset(idx);
          opNode := GenMakeAssign(GenMakeIdent(idx, tyRecord), exprNode);
          exprNode := GenMakeIdent(idx, tyRecord);
        end
        else
          opNode := -1;
        node := AllocNode(AN_YIELD);
        ASTLeft[node] := exprNode;
        ASTIVal[node] := CurGenSelfSym;
        CurGenSeenYield := True;
        if opNode >= 0 then
          node := GenMakeSeq(opNode, GenMakeSeq(node, -1));
      end
      else if CaseEqual(name, 'await') and CurProcIsAsync then
      begin
        { `await Call(...)` as a statement (the awaited call may be void, so parse
          it as a full statement, not an expression factor). STACKFUL: documentary
          — AN_AWAIT lowers to its operand. STACKLESS: the state-machine split
          point (SLLowerAwait). }
        Next;
        node := AllocNode(AN_AWAIT);
        if CurTok.Kind = tkSemicolon then
          ASTLeft[node] := -1          { bare `await;` — a pure suspension point }
        else
          ASTLeft[node] := ParseStatementAST();
        ASTTk[node]   := Ord(tyUnknown);
      end
      else if CaseEqual(name, 'AsyncGo') then
      begin
        { Spawn a `; async; stackless;` coroutine onto the stackless scheduler.
          AsyncGo(@Body) desugars to SLSpawn(@Body, SlNew(instSize)):
          the compiler supplies the step fn (the rewritten Body) and a zero-inited
          heap instance; the scheduler resumes it via an indirect (proc-typed)
          call (SLRunUntilDone). v1: the routine takes no params. }
        Next;
        Expect(tkLParen, '(');
        Expect(tkAt, '@');
        if CurTok.Kind <> tkIdent then Error('AsyncGo: expected @<an async stackless routine>');
        procIdx := FindProc(CurTok.SVal);
        if (procIdx < 0) or not ProcIsAsync[procIdx] or not ProcIsStackless[procIdx] then
          Error('AsyncGo: argument must be @<an `; async; stackless;` routine>');
        Next;
        Expect(tkRParen, ')');
        if (FindProc('SLSpawn') < 0) or (FindProc('SlNew') < 0) then
          Error('AsyncGo: slsched/slgen not in scope (add `uses slgen, slsched;`)');
        idx := AllocNode(AN_PROCADDR); ASTIVal[idx] := procIdx; ASTTk[idx] := Ord(tyPointer);
        valNode := AllocNode(AN_INT_LIT); ASTIVal[valNode] := ProcGenInstSize[procIdx]; ASTTk[valNode] := Ord(tyInt64);
        node := GenMakeCall6(FindProc('SLSpawn'), tyPointer, idx,
                  GenMakeCall6(FindProc('SlNew'), tyPointer, valNode,
                    -1, -1, -1, -1, -1),
                  -1, -1, -1, -1);
      end
      else if CaseEqual(name, '__pxxcoswitch') then
      begin
        { Statement form of the low-level coroutine switch:
          __pxxcoswitch(pfrom, pto). }
        Next; Expect(tkLParen, '(');
        node := AllocNode(AN_COSWITCH);
        ASTTk[node] := Ord(tyPointer);
        ParseExpr;
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := CurASTNode;
        ASTLeft[node] := argSeq;
        Expect(tkComma, ',');
        ParseExpr;
        exprNode := AllocNode(AN_ARG); ASTLeft[exprNode] := CurASTNode;
        ASTRight[argSeq] := exprNode;
        Expect(tkRParen, ')');
      end
      else if CaseEqual(name, 'LoadFile') and (FindProc(name) < 0) then
      begin
        { The intrinsic, unless the program declares its own LoadFile: then
          that routine is called like any other. Before, the intrinsic took
          every call and parsed its path as a VARIABLE, so a user routine
          called with a const path reported `undefined variable` for the
          const (test/test_elfdynsym.pas, `LoadFile(SDL64, body)`).
          bug-p-a-standalone-test-harness-with-string-consts-does-not-compile-under-pxx }
        Next; Expect(tkLParen, '(');
        if CurTok.Kind <> tkIdent then Error('LoadFile: expected path');
        valNode := ParseIntrinsicDestLValue(idx);
        Expect(tkComma, ',');

        if CurTok.Kind <> tkIdent then Error('LoadFile: expected destination');
        stepsNode := ParseIntrinsicDestLValue(si);
        Expect(tkRParen, ')');

        { A DESTINATION THAT IS NOT A PLAIN IDENTIFIER IS NORMALISED HERE, not
          taught to six backends. `LoadFile(p, Arr[i])` and `LoadFile(p, r.f)`
          become

              tmp := <loaded>;  Arr[i] := tmp;

          which is an ordinary managed-string assignment every backend already
          implements. Same desugar, same guard and the same AN_SEQ return as
          `for x in <non-identifier>` a few hundred lines up, deliberately.

          WITHOUT IT, THE COMPILER DOES NOT CROSS-COMPILE. cpreproc.inc's
          `LoadFile(CPrepPath, CPrepInclude[depth])` is an array element, and
          i386, aarch64, arm32, riscv32 and xtensa all accept only the
          IR_LOAD_SYM shape -- so `pascal26 --target=<t> compiler/compiler.pas`
          died at that one line on every cross target. Measured: with the
          destination normalised, i386, aarch64 and arm32 build the whole
          compiler, so this was their ONLY blocker
          (bug-a-no-cross-target-can-build-the-compiler-itself).

          Five hand-encoded slot-address arms would have been the alternative,
          in five instruction sets, to reach a shape the assignment path already
          reaches on all of them -- the fifth copy of a dispatch that is a defect
          for exactly as long as the copies agree
          (normalise-dont-special-case.md). x86-64's EmitLoadFileManagedAt is
          left in place and is now unreachable from this frontend; it is correct
          code and deleting what you merely BELIEVE is dead is its own ticket. }
        { THE PATH IS NORMALISED THE SAME WAY, for the same reason, and it was
          the half nobody did. `LoadFile(Paths[i], s)` parses its path through
          the same lvalue door as the destination, so an array element or a
          field arrives as an AN_INDEX/AN_FIELD -- and x86-64's managed arm
          reads the path operand as a SYMBOL INDEX (EmitLoadManagedHandleRdi of
          IRA[path]), which for an IR_LOAD_MEM is a node number. The program
          loads a garbage handle: measured, a segfault in a plain program, and an
          EMPTY READ inside the compiler, where the Route 2 linker's second pass
          (LoadFile(ElfLnkObjPath[o], ...)) re-read every object as nothing.
          i386 evaluates the path as an expression and was right, so the
          backends disagreed about the same source. Normalising here makes the
          path an identifier for all of them, which is the shape they already
          agree on. }
        lfPathAsn := -1;
        if ASTKind[valNode] <> AN_IDENT then
        begin
          lfPathTmp := AllocVar('', tyAnsiString);
          lfPathAsn := GenMakeAssign(GenMakeIdent(lfPathTmp, tyAnsiString), valNode);
          valNode := GenMakeIdent(lfPathTmp, tyAnsiString);
        end;
        if ASTKind[stepsNode] <> AN_IDENT then
        begin
          lfTmp := AllocVar('', tyAnsiString);
          argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := valNode;
          ASTRight[argSeq] := AllocNode(AN_ARG);
          ASTLeft[ASTRight[argSeq]] := GenMakeIdent(lfTmp, tyAnsiString);
          lfCall := AllocNode(AN_CALL);
          ASTIVal[lfCall] := -100;
          ASTLeft[lfCall] := argSeq;
          lfAsn := GenMakeAssign(stepsNode, GenMakeIdent(lfTmp, tyAnsiString));
          node := GenMakeSeq(lfCall, GenMakeSeq(lfAsn, -1));
        end
        else
        begin
          argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := valNode;
          ASTRight[argSeq] := AllocNode(AN_ARG);
          ASTLeft[ASTRight[argSeq]] := stepsNode;

          node := AllocNode(AN_CALL);
          ASTIVal[node] := -100;
          ASTLeft[node] := argSeq;
        end;
        if lfPathAsn >= 0 then
          node := GenMakeSeq(lfPathAsn, GenMakeSeq(node, -1));
      end
      else if (CaseEqual(name, 'Include') or CaseEqual(name, 'Exclude')) and
              ((qUnit = -2) or (FindProc(name) < 0)) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Include(s, v) / Exclude(s, v): set/clear bit v in set s at runtime.
          Left = set lvalue, Right = value expr (lowered via IRLowerSetBitMutate).
          Guarded like New/Insert/Delete/Str above: a user proc of the same
          name shadows this, and a plain variable named `include`/`exclude`
          not followed by `(` is not the intrinsic. }
        Next; Expect(tkLParen, '(');
        if CurTok.Kind <> tkIdent then Error('Include/Exclude: expected set variable');
        valNode := ParseIntrinsicDestLValue(idx);
        Expect(tkComma, ',');
        ParseExpr; Expect(tkRParen, ')');
        if CaseEqual(name, 'Include') then
          node := AllocNode(AN_SET_INCL)
        else
          node := AllocNode(AN_SET_EXCL);
        ASTLeft[node] := valNode;
        ASTRight[node] := CurASTNode;
      end
      { …and a proc of that name shadows only if a BARE statement could actually
        call it. crtl declares `void exit(int)`, so pulling any C unit made
        every later Pascal unit's `exit;` bind to a routine that needs an
        argument and report "undefined variable (exit)" — order-dependent, and
        it broke lib/pcl/tkinter.pas whenever a C-backed shim was imported
        first. A user's own parameterless `procedure Exit` still shadows.
        bug-c-exit-shadows-pascal-exit. }
      else if (CaseEqual(name, 'Halt') or CaseEqual(name, 'Exit')) and
              (not ownNameLV) and
              ((qUnit = -2) or
               ((((FindProc(name) < 0) or
                  ((Tokens[TokPos].Kind <> tkLParen) and
                   (Procs[FindProc(name)].ParamCount > 0))) and
                 (FindSym(name) < 0)))) then
      begin
        { Halt / Exit: soft-keyword statements (bare, or with an optional
          (expr)). A user proc or in-scope symbol of the same name shadows —
          bug-hard-keyword-intrinsics-block-identifier-use. }
        if CaseEqual(name, 'Halt') then node := AllocNode(AN_HALT)
        else node := AllocNode(AN_EXIT);
        Next;
        if CurTok.Kind = tkLParen then
        begin
          Next; ParseExpr; Expect(tkRParen, ')');
          if (ASTKind[node] = AN_EXIT) and ExitNeedsAssign(CurASTNode) then
            node := GenMakeSeq(GenMakeAssign(GenMakeIdent(Procs[CurProc].RetSymIdx,
                                 Syms[Procs[CurProc].RetSymIdx].TypeKind), CurASTNode),
                               GenMakeSeq(node, -1))
          else if ASTKind[node] = AN_HALT then
            ASTLeft[node] := VariantToTk(CurASTNode, tyInt64)
          else
            ASTLeft[node] := CurASTNode;
        end;
      end
      { `Fail` -- the standard procedure valid only inside an old-style object
        constructor: leave it with the result False (FPC cmsgs.pas:124). With no
        VMT and no allocation of its own here, that is the whole of it; the
        caller's `New(p, Init(...))` is what frees and nils on False. A user
        symbol or routine named Fail still shadows, as for Exit.
        feature-p-legacy-value-object-types }
      else if CaseEqual(name, 'Fail') and (not ownNameLV) and
              (FindSym(name) < 0) and (FindProc(name) < 0) and
              CurProcIsObjectCtor then
      begin
        node := AllocNode(AN_EXIT);
        Next;
        failLit := AllocNode(AN_BOOL_LIT);
        ASTIVal[failLit] := 0;
        ASTTk[failLit] := Ord(tyBoolean);
        ASTLeft[node] := failLit;
      end
      else if (CaseEqual(name, 'Break') or CaseEqual(name, 'Continue')) and
              (not ownNameLV) and
              ((qUnit = -2) or ((FindProc(name) < 0) and (FindSym(name) < 0))) and
              { a field of that name: `continue := True`
                bug-p-a-field-named-continue-cannot-be-used-bare }
              not (PasSourceNow and SelfMemberTakesName(name, qUnit)) then
      begin
        { Break / Continue: bare soft-keyword statements.

          The SYSTEM-QUALIFIER EXEMPTION, same as the expression-side intrinsics
          (see the note at `High` in ParseFactor): `System.Break` names the
          builtin even where a local is spelled `Break`, and FPC 3.2.2 accepts
          exactly that. The statement path had its own copy of these guards and
          had never been compared against the expression path's list.
          meta-a-second-paths-reimplement-the-first-paths-decisions }
        if CaseEqual(name, 'Break') then node := AllocNode(AN_BREAK)
        else node := AllocNode(AN_CONTINUE);
        Next;
      end
      else if CaseEqual(name, 'FreeAndNil') and (FindSym(name) < 0) and
              (Tokens[TokPos].Kind = tkLParen) and
              (Tokens[TokPos + 1].Kind = tkIdent) and
              (Tokens[TokPos + 2].Kind = tkRParen) and
              (FindSym(GetTokenStr(TokPos + 1)) >= 0) and
              (Syms[FindSym(GetTokenStr(TokPos + 1))].RecName >= REC_UCLASS_BASE) and
              (not UClsIsRecord[Syms[FindSym(GetTokenStr(TokPos + 1))].RecName - REC_UCLASS_BASE]) then
      begin
        { `FreeAndNil(x)` where x is a class-typed VARIABLE.

          It cannot be a library routine and be correct. FPC's takes an untyped `var Obj`, so
          inside it the reference is TObject -- and `Free` through an untyped/TObject reference
          does NOT dispatch Destroy in this compiler (the VMT slot is not known from a
          reference with no class id). So every destructor of every object freed that way was
          SILENTLY SKIPPED: no `inherited`, no child cleanup. It looked fine, because the
          memory really was released.

          At the CALL SITE the variable's static type IS known, and that is exactly what
          `obj.Free` already uses to dispatch Destroy through the VMT -- and GenMakeFreeObject
          already nils the variable afterwards, which is the whole of FreeAndNil. So this is
          the same node `x.Free` builds, and it is correct for free.

          A local named FreeAndNil still wins; anything that is not a plain class variable
          falls through to the library routine. }
        fanSym := FindSym(GetTokenStr(TokPos + 1));
        Next; Next;   { consume 'FreeAndNil' and '(' }
        Next;         { consume the variable }
        Expect(tkRParen, ')');
        node := GenMakeFreeObject(fanSym);
      end
      else if CaseEqual(name, 'get_caller_stackinfo') and
              (FindProc(name) < 0) and (FindSym(name) < 0) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { get_caller_stackinfo(var bp, var addr): FPC's System intrinsic that steps
          one frame up the saved-fp chain, setting addr to the return address into
          bp's caller and bp to that caller's frame. Both args are lvalues, written
          through -- so it is a statement-level soft keyword like Inc/Dec, not an
          expression. IRLowerAST does the two loads and two stores. }
        if CurProc < 0 then
          Error('get_caller_stackinfo needs a stack frame, and the program body has none (it is the outermost frame): call it from a routine');
        FrameIntrinsicUsed := True;
        if CurProc >= 0 then ProcFrameSensitive[CurProc] := True;
        node := AllocNode(AN_CALLERINFO);
        Next; Expect(tkLParen, '(');
        ParseExpr;
        ASTLeft[node] := CurASTNode;    { bp }
        Expect(tkComma, ',');
        ParseExpr;
        ASTRight[node] := CurASTNode;   { addr }
        Expect(tkRParen, ')');
      end
      else if (CaseEqual(name, 'Inc') or CaseEqual(name, 'Dec')) and
              SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Inc(x[,step]) / Dec(x[,step]): soft-keyword statements lowered to
          x := x +/- step. }
        if CaseEqual(name, 'Inc') then i := Ord(tkInc) else i := Ord(tkDec);
        Next; Expect(tkLParen, '(');
        { A cast-deref/typecast target `Dec(Byte(p^), 32)` / `Dec(Integer(x))`
          (Pascal Script) — a type keyword (Byte/Integer/...) or a
          not-yet-a-symbol ident followed by '(' starts a cast expression
          whose value is an lvalue; ParseExpr yields the addressable node. }
        if (CurTok.Kind in [tkInteger_T, tkLongWord_T, tkBoolean_T, tkChar_T]) or
           ByRefArgStartsExpression(False) then
        begin
          ParseExpr; valNode := CurASTNode;
          if PasSourceNow then valNode := CastAsPlace(valNode);
        end
        else if CurTok.Kind <> tkIdent then Error('expected variable')
        else
        begin
          { The own-name arm this site was the FIRST to need -- `Inc(FuncName[0])`
            is how FPC's cutils.pas:1429 grows a shortstring, and it reported
            `undefined variable` -- and for a while the ONLY one to have. It now
            lives in ParseIntrinsicDestLValue with the other twelve destination
            sites, which were all missing the same fact and all agreed.

            That helper also parses the FULL target lvalue (any .field / [i] / ^
            selectors) before the optional step and ')': Inc/Dec accept any
            assignable lvalue, exactly like a `var` parameter, and a bare-symbol
            parse choked on `Inc(rec.f)` / `Inc(Self.field)`. argIdx may come
            back -1 (implicit-Self field); ParseLValueAST resolves it. }
          valNode := ParseIntrinsicDestLValue(argIdx);
        end;

        if Eat(tkComma) then
        begin
          ParseExpr; stepsNode := CurASTNode;
        end
        else
        begin
          { The IMPLICIT step of 1. It must be typed, like any other literal: an
            untyped node reads as tyUnknown, and pointer arithmetic then declined
            to scale it -- so `Inc(p)` on a typed pointer stepped ONE BYTE while
            `Inc(p, 1)`, `Inc(p, 2)` and `p + 1` all stepped SizeOf(element)
            correctly. Silently: the walk just read from the wrong offset. The
            same one node serves Dec, which stepped one byte backwards for the
            same reason. bug-p-inc-of-a-typed-pointer-steps-one-byte }
          stepsNode := AllocNode(AN_INT_LIT);
          ASTIVal[stepsNode] := 1;
          ASTTk[stepsNode] := Ord(tyInteger);
        end;
        Expect(tkRParen, ')');

        { `operator Inc/Dec(a: TFoo): TFoo` overload on a record/class operand
          (toperator11): Inc(x) desugars to x := IncOp(x). Step form excluded
          (FPC's operator Inc takes one operand). }
        smpii := -1;
        if i = Ord(tkInc) then
          smpii := FindOpOverload(OPK_INC, ASTTk[valNode], ResolveNodeRec(valNode))
        else
          smpii := FindOpOverload(OPK_DEC, ASTTk[valNode], ResolveNodeRec(valNode));
        if smpii >= 0 then
        begin
          argSeq := AllocNode(AN_ARG);
          ASTLeft[argSeq] := valNode;
          opNode := AllocNode(AN_CALL);
          ASTIVal[opNode] := smpii;
          ASTTk[opNode] := Ord(Procs[smpii].RetType);
          ASTLeft[opNode] := argSeq;
          node := AllocNode(AN_ASSIGN);
          ASTLeft[node] := CloneAST(valNode);
          ASTRight[node] := opNode;
        end
        else
        begin
        { Inc/Dec want an ORDINAL or a POINTER. `Inc(s)` on an AnsiString
          desugared to `s := s + 1` and the string CONCAT path took it: the
          measured effect is that `'x'` becomes `''` -- the variable is
          destroyed, silently, exit 0. A record, class, set or variant target is
          the same shape. FPC says "Incompatible type".

          Floats are deliberately left alone: `Inc(d)` is laxness of the ordinary
          kind (it computes d + 1 and nothing is damaged), and this dialect keeps
          that sort of thing. What is refused here is the set that CORRUPTS.
          bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong }
        incPre := -1;
        castTk := IntToTypeKind(ASTTk[valNode]);
        if PasSourceNow and TypeIsOrdinal(castTk) and (StmtRChecks or TokQChecks[TokPos - 1]) and
           (ASTKind[valNode] in [AN_FIELD, AN_INDEX, AN_DEREF]) and ASTSubtreeRuns(valNode, 0) then
          if SpillRunningIndices(valNode, incPre) then ;
        if TypeIsFrozenString(castTk) or (castTk = tyAnsiString) or
           (castTk = tyString) or (castTk = tyRecord) or (castTk = tyClass) or
           (castTk = tySet) or (castTk = tyVariant) then
          ErrorRecover('Inc/Dec needs an ordinal or a pointer, not '
                       + TypeKindSpelling(castTk));
        { `Inc(a[Next])`: the place is worked out once
          bug-p-inc-runs-a-call-in-its-target-twice }
        if PasSourceNow and (TypeIsOrdinal(castTk) or (castTk = tyPointer)) and
           (ASTKind[valNode] in [AN_FIELD, AN_INDEX, AN_DEREF]) and
           ASTSubtreeRuns(valNode, 0) then
        begin
          node := AllocNode(AN_COMPOUND_ASSIGN);
          ASTLeft[node] := valNode;
          ASTRight[node] := stepsNode;
          if i = Ord(tkInc) then ASTIVal[node] := Ord(tkPlus) else ASTIVal[node] := Ord(tkMinus);
          ASTTk[node] := ASTTk[valNode];
        end
        else
        begin
        opNode := AllocNode(AN_BINOP);
        if i = Ord(tkInc) then ASTIVal[opNode] := Ord(tkPlus) else ASTIVal[opNode] := Ord(tkMinus);
        ASTLeft[opNode] := valNode;
        ASTRight[opNode] := stepsNode;
        { TYPE THE BINOP, as the expression parser types `x + 1`. Left untyped,
          the IR lowered it at the NATIVE width, which is right by accident on
          a 64-bit host and wrong on every 32-bit target: `r := -2; Dec(r)` on
          an Int64 gave 4294967293 on i386, arm32, riscv32 and xtensa -- the
          add/sub ran in 32 bits and the high word was stored as ZERO on every
          Inc/Dec, carry or not, while `r := r - 1` was right. NilPy's
          math.floor (Trunc then Dec) inherited it on the ESP32-S3. Scoped to
          the machine integers and pointers, mirroring the expression arms;
          Char/enum/Boolean targets keep the untyped node they had.
          test/test_int64_counter_crosses_2pow32_on_32bit.pas }
        if TypeIsMachineInt(castTk) then
          ASTTk[opNode] := Ord(TypeArithmeticResultOp(castTk,
                               IntToTypeKind(ASTTk[stepsNode]), TTokenKind(ASTIVal[opNode])))
        else if castTk = tyPointer then
          ASTTk[opNode] := Ord(tyPointer);
        if PasSourceNow and TypeIsMachineInt(castTk) and TokQChecks[TokPos - 1] then ASTQChk[opNode] := True;
        { an enumeration stays one: its bounds are checked as Succ's are }
        if PasSourceNow and (SemEnumOf(NodeSemIdOf(valNode)) >= 0) then ASTSemId[opNode] := NodeSemIdOf(valNode);

        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := opNode;
        end;
        if incPre >= 0 then node := GenMakeSeq(incPre, GenMakeSeq(node, -1));
        end;
      end
      { `unaligned(<lvalue>) := <expr>` — the WRITE half of FPC's in_unaligned_x.
        The read half is in pasparser_expr.inc's name dispatch and explains what
        the intrinsic is; this is the half that cannot be a function, because a
        function result is not assignable. FPC's own compiler needs both:
        cclasses.pas reads through it (150 of 207 units stop there) while
        entfile.pas:2003, ogomf.pas and owomflib.pas assign through it, on the
        identical spelling. Landing only the read half would clear the 150 and
        leave those three failing on what looks like the same construct.

        ParseExpr yields an ADDRESSABLE node for a cast-deref -- the Inc/Dec
        target site above depends on exactly that -- so the wrapper needs no
        machinery of its own: parse the operand, drop the parens, store into the
        node the operand already produced.

        SoftIntrinsicOpenSym, like every other soft intrinsic in this chain, so
        a user routine or an in-scope symbol named `unaligned` shadows it.
        feature-p-unaligned-is-a-transparent-lvalue-not-a-function }
      else if CaseEqual(name, 'unaligned') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        Next; Expect(tkLParen, '(');
        ParseExpr; valNode := CurASTNode;
        { the store side of the mark the rvalue arm sets (pasparser_expr.inc) }
        if (valNode >= 0) and (ASTKind[valNode] = AN_DEREF) then
          ASTUnaligned[valNode] := True;
        Expect(tkRParen, ')');
        Expect(tkAssign, ':=');
        ParseExpr;
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := CurASTNode;
      end
      else if CaseEqual(name, 'SysWrite') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Soft-keyword intrinsic: the spelling lexes as a plain ident and is
          dispatched here on the NAME, so `function SysRead...` and a variable
          called SysClose are legal. A user routine or an in-scope symbol
          shadows it; `System.X` reaches the intrinsic anyway.
          bug-p-sysopen-intrinsic-shadows-a-user-function-name }
        Next; Expect(tkLParen, '(');
        ParseExpr; argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := CurASTNode; Expect(tkComma, ',');
        valNode := ParseIntrinsicDestLValue(argIdx);
        if (argIdx < 0) or not Syms[argIdx].IsArray then Error('Syswrite: not an array var');
        Expect(tkComma, ',');

        ASTRight[argSeq] := AllocNode(AN_ARG);
        ASTLeft[ASTRight[argSeq]] := valNode;

        ParseExpr;
        ASTRight[ASTRight[argSeq]] := AllocNode(AN_ARG);
        ASTLeft[ASTRight[ASTRight[argSeq]]] := CurASTNode;
        Expect(tkRParen, ')');

        node := AllocNode(AN_CALL);
        ASTIVal[node] := -Ord(tkSyswrite);
        ASTLeft[node] := argSeq;
      end
      else if CaseEqual(name, 'SysClose') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Soft-keyword intrinsic: the spelling lexes as a plain ident and is
          dispatched here on the NAME, so `function SysRead...` and a variable
          called SysClose are legal. A user routine or an in-scope symbol
          shadows it; `System.X` reaches the intrinsic anyway.
          bug-p-sysopen-intrinsic-shadows-a-user-function-name }
        Next; Expect(tkLParen, '(');
        ParseExpr; Expect(tkRParen, ')');
        node := AllocNode(AN_CALL);
        ASTIVal[node] := -Ord(tkSysClose);
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := CurASTNode;
        ASTLeft[node] := argSeq;
      end
      else if CaseEqual(name, 'SysFchmod') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Soft-keyword intrinsic: the spelling lexes as a plain ident and is
          dispatched here on the NAME, so `function SysRead...` and a variable
          called SysClose are legal. A user routine or an in-scope symbol
          shadows it; `System.X` reaches the intrinsic anyway.
          bug-p-sysopen-intrinsic-shadows-a-user-function-name }
        Next; Expect(tkLParen, '(');
        ParseExpr; argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := CurASTNode; Expect(tkComma, ',');
        ParseExpr;
        ASTRight[argSeq] := AllocNode(AN_ARG);
        ASTLeft[ASTRight[argSeq]] := CurASTNode;
        Expect(tkRParen, ')');

        node := AllocNode(AN_CALL);
        ASTIVal[node] := -Ord(tkSysFchmod);
        ASTLeft[node] := argSeq;
      end
      else if (CaseEqual(name, 'ParamStr') or CaseEqual(name, 'ArgStr')) and
              SoftIntrinsicOpen(name, qUnit) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        { The 2-arg STATEMENT form ArgStr(i, dest) -- the expression form
          ParamStr(i) is in ParseFactorCore. Soft keyword since
          bug-p-nine-intrinsic-spellings-are-hard-keywords-so-they-cannot-be-user-names:
          it lexed as tkArgStr, so the spelling could not be a name at all. }
        Next; Expect(tkLParen, '(');
        ParseExpr; argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := CurASTNode; Expect(tkComma, ',');
        if CurTok.Kind <> tkIdent then Error('ArgStr: expected string var');
        valNode := ParseIntrinsicDestLValue(argIdx);
        if (argIdx < 0) or
           (not (TypeIsFrozenString(Syms[argIdx].TypeKind) or
                 (Syms[argIdx].TypeKind = tyAnsiString))) then Error('ArgStr: not a string var');
        Expect(tkRParen, ')');

        ASTRight[argSeq] := AllocNode(AN_ARG);
        ASTLeft[ASTRight[argSeq]] := valNode;

        node := AllocNode(AN_CALL);
        ASTIVal[node] := -Ord(tkArgStr);
        ASTLeft[node] := argSeq;
      end
      else if CaseEqual(name, 'FreeMem') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { FreeMem(p) or FreeMem(p, size): return the block to the free list. The
          size argument (FPC's two-arg form) is accepted and ignored — the block's
          own size header drives reuse. }
        Next; Expect(tkLParen, '(');
        ParseExpr;                       { pointer to free }
        valNode := CurASTNode;
        if CurTok.Kind = tkComma then begin Next; ParseExpr; end;  { size: accepted, ignored }
        Expect(tkRParen, ')');

        argSeq := AllocNode(AN_ARG);
        ASTLeft[argSeq] := valNode;

        node := AllocNode(AN_CALL);
        ASTIVal[node] := -Ord(tkFreeMem);
        ASTLeft[node] := argSeq;
        ASTTk[node] := Ord(tyInteger);
      end
      else if CaseEqual(name, 'GetMem') and SoftIntrinsicOpenSym(name, qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Two-argument procedure form GetMem(dest, size): allocate `size` bytes and
          store the pointer into the lvalue `dest`. (The function form
          `p := GetMem(size)` is handled in ParseFactor.) }
        Next; Expect(tkLParen, '(');
        ParseExpr;                       { destination lvalue (ident/field/index/deref) }
        valNode := CurASTNode;
        Expect(tkComma, ',');
        ParseExpr;                       { size in bytes }
        argSeq := AllocNode(AN_ARG);
        ASTLeft[argSeq] := CurASTNode;
        Expect(tkRParen, ')');

        opNode := AllocNode(AN_CALL);
        ASTIVal[opNode] := -Ord(tkGetMem);
        ASTLeft[opNode] := argSeq;
        ASTTk[opNode] := Ord(tyPointer);

        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := opNode;
      end
      else if CaseEqual(name, 'SetSignalHandler') and SoftIntrinsicOpen('SetSignalHandler', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { SetSignalHandler(sig, @proc): register a parameterless proc as the
          handler for signal sig (1..64) and install the signal runtime's
          dispatch for it; nil/0 reverts to the default disposition on the next
          delivery. Guarded like the other soft intrinsics: a user proc of the
          same name shadows this. WORKS ON ALL FIVE HOSTED TARGETS -- this
          comment claimed x86-64 only until 2026-09-04 and was measured wrong on
          i386, arm32, aarch64 and riscv32, all of which install the handler and
          deliver the right signal number. IR_SET_SIGNAL Errors only where
          TargetHasSignalRuntime is false (windowed xtensa, ESP platforms);
          --no-signals programs must not call it. }
        Next; Expect(tkLParen, '(');
        ParseExpr; opNode := CurASTNode;                              { sig }
        Expect(tkComma, ',');
        ParseExpr; valNode := CurASTNode;                             { handler }
        Expect(tkRParen, ')');
        node := AllocNode(AN_SET_SIGNAL);
        ASTLeft[node] := opNode; ASTRight[node] := valNode;
      end
      else if CaseEqual(name, 'Delete') and
              (SoftIntrinsicOpen('Delete', qUnit) or
               DynArrayReopensIntrinsic('Delete', 0, qUnit)) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Delete(s, index, count): in-place string delete, lowered to the
          __pxxStrDelete builtin (eval-once; the var param + assign inside the
          helper handle managed refcounting). A user `Delete` (e.g. a list
          method as a plain proc) shadows this. A dynamic-array first argument
          takes the AN_DYN_DELETE path below instead. }
        Next; Expect(tkLParen, '(');
        ParseExpr; valNode := CurASTNode;
        if NodeDynDepth(valNode) >= 1 then
        begin
          { Delete(arr, index, count) on a dynamic array: build a fresh array
            with the range removed (AN_DYN_DELETE, AN_DYN_COPY's template) and
            assign it back onto arr — the dyn-array store path retains the new
            handle and releases the old one, and the temp's scope-exit release
            balances the retain. The target is any dyn-array LVALUE, not just a
            bare name: `obj.Items` and `p^.list` are what real code writes.
            Non-managed, depth-1 element types only (a raw byte copy shares
            element handles with the OLD buffer, whose element-aware release
            would dangle them). }
          { Only meaningful for a bare name; the guards below that use it are
            gated on ASTKind = AN_IDENT for exactly that reason. }
          if ASTKind[valNode] = AN_IDENT then i := ASTIVal[valNode] else i := -1;
          if not DynTargetIsRereadable(valNode) then
            Error('Delete: dynamic-array target must be a name, field or dereference (it is read and written back)');
          { AnsiString and managed-field record elements are supported: the
            lowering retains the kept elements in the fresh buffer (records:
            field-walk via the layout descriptor) to balance the old buffer's
            element-aware release (feature-dynarray-insert-delete-managed-
            elements). Frozen strings / nested arrays are still deferred. }
          { NESTED targets (`array of array of T`) are allowed: the lowering
            strides by a handle, gives the temp the source's depth, and retains
            at that depth -- the three things AN_DYN_COPY has to change
            together. Frozen strings are still deferred. }
          if (NodeDynBaseTk(valNode) = tyString) or
             ((ASTKind[valNode] = AN_IDENT) and (SymElemDynDepth[i] > 0)) then
            Error('Delete: frozen-string element type not yet supported for dynamic-array Delete');
          Expect(tkComma, ','); ParseExpr; opNode := CurASTNode;       { index }
          Expect(tkComma, ','); ParseExpr; stepsNode := CurASTNode;    { count }
          Expect(tkRParen, ')');
          if FindProc('PXXDynDelNewLen') < 0 then
            Error('Delete: dynamic-array helper unavailable (needs the builtin unit; not on ESP)');
          frozenDest := -1;
          if PasSourceNow then
          begin
            opNode := SpillOrdinal(opNode, frozenDest);
            stepsNode := SpillOrdinal(stepsNode, frozenDest);
          end;
          exprNode := AllocNode(AN_DYN_DELETE);
          ASTLeft[exprNode] := valNode;
          argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := opNode;
          lastArg := AllocNode(AN_ARG); ASTLeft[lastArg] := stepsNode;
          ASTRight[argSeq] := lastArg;
          ASTRight[exprNode] := argSeq;
          ASTTk[exprNode] := Ord(tyPointer);
          { Write-back target: the SAME lvalue expression, cloned so the two
            occurrences do not alias one node. A bare name is retagged
            tyPointer, which is the handle-store shape the ident path has
            always used; a field/deref keeps the type the field resolves to. }
          argIdx := CloneAST(valNode);
          if ASTKind[argIdx] = AN_IDENT then ASTTk[argIdx] := Ord(tyPointer);
          node := AllocNode(AN_ASSIGN);
          ASTLeft[node] := argIdx; ASTRight[node] := exprNode;
          if PasSourceNow then
            node := DynEditOnlyIf(
              GenMakeBinop(tkAnd,
                GenMakeBinop(tkAnd,
                  GenMakeBinop(tkGt, CloneAST(stepsNode), GenMakeIntLit(0), tyBoolean),
                  GenMakeBinop(tkGe, CloneAST(opNode), GenMakeIntLit(0), tyBoolean), tyBoolean),
                GenMakeBinop(tkLt, CloneAST(opNode), GenMakeLengthCallNode(CloneAST(valNode)), tyBoolean), tyBoolean),
              frozenDest, node);
        end
        else
        begin
        if not (IntToTypeKind(ASTTk[valNode]) in [tyString, tyAnsiString, tyShortString, tyFixedString]) then
          Error('Delete: string or plain dynamic-array variable expected (dyn-array fields/elements not yet supported)');
        Expect(tkComma, ','); ParseExpr; opNode := CurASTNode;       { index }
        Expect(tkComma, ','); ParseExpr; stepsNode := CurASTNode;    { count }
        Expect(tkRParen, ')');
        i := FindProc('__pxxStrDelete');
        if i < 0 then Error('Delete: string helper unavailable (needs the builtin unit; not on ESP)');
        { see BuildFrozenStrVarArgRMW: the helper takes `var s: AnsiString` }
        frozenDest := -1;
        { The temp takes the helper's OWN parameter kind: under
          -uPXX_MANAGED_STRING the builtin is compiled frozen, its `var s:
          AnsiString` is a frozen tyString, and a managed temp handed to it was
          never written -- `Delete(u, 1, 2)` left u unchanged. }
        if TypeIsFrozenString(IntToTypeKind(ASTTk[valNode])) then
        begin
          frozenDest := valNode;
          valNode := GenMakeIdent(AllocVar('', Procs[i].Params[0].TypeKind), Procs[i].Params[0].TypeKind);
        end;
        node := AllocNode(AN_CALL); ASTIVal[node] := i; ASTTk[node] := Ord(tyUnknown);
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := valNode;
        lastArg := AllocNode(AN_ARG); ASTLeft[lastArg] := opNode; ASTRight[argSeq] := lastArg;
        argIdx := AllocNode(AN_ARG); ASTLeft[argIdx] := stepsNode; ASTRight[lastArg] := argIdx;
        ASTLeft[node] := argSeq;
        if frozenDest >= 0 then
          node := BuildFrozenStrVarArgRMW(frozenDest, ASTIVal[valNode], node);
        end;
      end
      else if CaseEqual(name, 'Insert') and
              (SoftIntrinsicOpen('Insert', qUnit) or
               DynArrayReopensIntrinsic('Insert', 1, qUnit)) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Insert(src, s, index): in-place string insert, lowered to __pxxStrInsert.
          src by value, s by ref (var param). A dynamic-array destination takes
          the AN_DYN_INSERT path below instead. }
        Next; Expect(tkLParen, '(');
        ParseExpr; exprNode := CurASTNode;                            { src }
        Expect(tkComma, ','); ParseExpr; valNode := CurASTNode;       { s (dest) }
        if NodeDynDepth(valNode) >= 1 then
        begin
          { Insert(value, arr, index) on a dynamic array: fresh (len+1)-element
            array filled around a gap at the clamped index, value stored into
            the gap, assigned back onto arr (same shape and element-type
            restrictions as dynamic-array Delete above; records/sets need a
            memory store, deferred with them). }
          { Only meaningful for a bare name; the guards below that use it are
            gated on ASTKind = AN_IDENT for exactly that reason. }
          if ASTKind[valNode] = AN_IDENT then i := ASTIVal[valNode] else i := -1;
          { AnsiString and managed-field record elements supported (see Delete
            above; the managed-record gap store is an ARC-correct
            IR_COPY_REC_MANAGED). Non-managed record and set elements too
            (memory-copied into the gap; the value must be addressable).
            Frozen strings / nested arrays still deferred. }
          if not DynTargetIsRereadable(valNode) then
            Error('Insert: dynamic-array destination must be a name, field or dereference (it is read and written back)');
          if (NodeDynBaseTk(valNode) = tyString) or
             ((ASTKind[valNode] = AN_IDENT) and (SymElemDynDepth[i] > 0)) then
            Error('Insert: frozen-string element type not yet supported for dynamic-array Insert');
          { FPC's array-SPLICE form Insert(srcArr, arr, index): the first
            argument is itself a dynamic array and ALL of its elements go in.
            Before this existed the splice compiled as the one-element form and
            stored the source's HANDLE as if it were an element -- `Insert(t, s,
            1)` on two `array of Integer` printed `10 -1428160432 11 12` where
            FPC prints `10 90 91 11 12`. Silent wrong output, so a source array
            whose element type does NOT match is refused rather than left to
            mean something plausible. }
          { …and the SAME SPLICE reached by the other spelling of a source array:
            an ELEMENT LIST. `Insert([1, 3, 5], t, 0)` gave Length 1 holding an
            ADDRESS where fpc gives 1 3 5 -- the identical garbage-address
            signature the note above records for the named-array form, because
            `[...]` is an AN_SET_LIT of depth 0 until something names its element
            type, so it fell through to the one-element insert and stored the set
            handle. The sibling of a fixed double case (tarray12).

            THE DESTINATION IS ARGUMENT TWO AND IT NAMES THE ELEMENT TYPE, which
            is why this is a FIX and not the refusal its cousin got: nothing in
            `Concat([1,2,3],[6,8,10])` names an element type, that one has no
            destination to ask, and it is refused by name pending a
            destination-type channel into expression parsing. Here the context is
            LOCAL and already parsed, so no channel is needed and this must NOT
            be read as precedent for guessing an element type where nothing names
            one. Fourth caller of RetagSetLitAsArrayCtor, after the assignment,
            `TDynArr.Create(...)` and the concatenation gate -- still no second
            answer to "what is a dynamic-array literal".

            A retagged list needs no temp: an AN_ARRAY_CTOR lowers to a real
            dyn-array temp and yields its HANDLE, which is exactly what the
            splice path passes, so the node goes straight through. A destination
            whose element is a fixed ROW is excluded -- a row is bytes inside the
            outer block, not a handle, and the ctor has nothing to build (the
            same limit tarray15 records). }
          if (ASTKind[exprNode] = AN_SET_LIT) and (NodeDynDepth(exprNode) = 0) and
             SetLitElemsArePlain(exprNode) and (NodeDynElemRowLen(valNode) = 0) and
             not RecIsRowWrap(NodeDynBaseRec(valNode)) then
            RetagSetLitAsArrayCtor(exprNode, NodeDynBaseTk(valNode),
                                   NodeDynDepth(valNode), NodeDynCtorShape(valNode));
          { A FIXED-length source array is materialised into the same element
            list, so it reaches the splice through the AN_ARRAY_CTOR arm below
            rather than being mistaken for a single ELEMENT. Untreated it was:
            `Insert(t3, t, 2)` with `t3: array[0..1] of LongInt` spliced ONE
            slot holding the static array's address -- measured `4: 1 2 4415304
            3` against fpc's `5: 1 2 8 9 3`. This is tarray12's eleventh check
            and it is the SAME missing materialisation as the assignment arm's,
            which is why it is the same call and not a second answer.

            The exclusions match that arm's exactly (multidim source, dyn-array
            element, fixed-ROW destination, and a PARAMETER, whose ArrLen is the
            open-array placeholder 1000 rather than a length) -- and here they
            fall THROUGH rather than erroring, because the shapes they name are
            already the existing element/nesting diagnostics' business below and
            a second message for the same call would be worse than one. }
          if (ASTKind[exprNode] = AN_IDENT) and (ASTIVal[exprNode] >= 0) and
             (ASTIVal[exprNode] < SymCount) and
             Syms[ASTIVal[exprNode]].IsArray and
             (Syms[ASTIVal[exprNode]].ArrLen > 0) and
             (SymDynDepth[ASTIVal[exprNode]] = 0) and
             (Syms[ASTIVal[exprNode]].Kind <> skParam) and
             (SymArrNDims[ASTIVal[exprNode]] <= 1) and
             (SymElemDynDepth[ASTIVal[exprNode]] = 0) and
             (NodeDynElemRowLen(valNode) = 0) and
             not RecIsRowWrap(NodeDynBaseRec(valNode)) and
             (NodeDynDepth(valNode) = 1) then
            exprNode := FixedArrayAsArrayCtor(exprNode, 0, 0);
          insSrcSym := -1;
          insSplice := False;
          if (ASTKind[exprNode] = AN_IDENT) and (ASTIVal[exprNode] >= 0) and
             Syms[ASTIVal[exprNode]].IsArray and (Syms[ASTIVal[exprNode]].ArrLen = -1) then
          begin
            insSrcSym := ASTIVal[exprNode];
            if ((Syms[insSrcSym].ElemType <> NodeDynBaseTk(valNode)) or
                ((NodeDynBaseTk(valNode) = tyRecord) and
                 (Syms[insSrcSym].ElemRecName <> NodeDynBaseRec(valNode)))) and
               not (PasSourceNow and SameDynElem(exprNode, valNode)) then
              Error('Insert: the source array''s element type differs from the destination''s');
            { Same depth = the SPLICE. One level shallower = an ordinary
              one-element insert of a sub-array into a nested destination
              (`Insert(row, matrix, i)`), which is not a splice at all. Any
              other relation is a type error. }
            if SymDynDepth[insSrcSym] = NodeDynDepth(valNode) - 1 then
              insSrcSym := -1
            else if SymDynDepth[insSrcSym] <> NodeDynDepth(valNode) then
              Error('Insert: the source array''s nesting differs from the destination''s');
            insSplice := insSrcSym >= 0;
          end
          else if PasSourceNow and (NodeDynDepth(exprNode) > 0) and (ASTKind[exprNode] <> AN_ARRAY_CTOR) then
          begin
            { the same two meanings for an array that is no plain variable: a
              field, an element, what a pointer points at, a result. Its address
              or handle used to go in as one element.
              bug-p-insert-of-an-array-that-is-no-variable-stores-its-address }
            if not SameDynElem(exprNode, valNode) then
              Error('Insert: the source array''s element type differs from the destination''s');
            insSplice := NodeDynDepth(exprNode) = NodeDynDepth(valNode);
            if not insSplice and (NodeDynDepth(exprNode) <> NodeDynDepth(valNode) - 1) then
              Error('Insert: the source array''s nesting differs from the destination''s');
          end
          { A retagged element list has no SYMBOL, so "is this a splice" cannot
            stay spelled as `insSrcSym >= 0` -- one predicate, both spellings,
            because the three readers below must agree about the same call. }
          else if (ASTKind[exprNode] = AN_ARRAY_CTOR) and
                  (NodeDynDepth(exprNode) = NodeDynDepth(valNode)) then
            insSplice := True;
          { A nested destination's elements are sub-array handles, so a plain
            scalar/record value cannot be one of them. }
          if (NodeDynDepth(valNode) > 1) and (not insSplice) and
             not (PasSourceNow and (NodeDynDepth(exprNode) = NodeDynDepth(valNode) - 1)) and
             not ((ASTKind[exprNode] = AN_IDENT) and (ASTIVal[exprNode] >= 0) and
                  Syms[ASTIVal[exprNode]].IsArray) then
            Error('Insert: a nested dynamic array takes a sub-ARRAY as the inserted value');
          { A record/set VALUE no longer has to be an lvalue: those types are
            address-valued in the IR, so a function result or a set expression
            lowers to an address the gap copy can read, live for the statement.
            The old restriction was a limitation of the lowering, not of the
            language -- FPC accepts Insert(MakeP(8, 9), pts, 1). }
          Expect(tkComma, ','); ParseExpr; opNode := CurASTNode;      { index }
          Expect(tkRParen, ')');
          if FindProc('PXXDynInsFill') < 0 then
            Error('Insert: dynamic-array helper unavailable (needs the builtin unit; not on ESP)');
          if insSplice and (FindProc('PXXDynInsArrFill') < 0) then
            Error('Insert: array-splice helper unavailable (needs the builtin unit; not on ESP)');
          stepsNode := AllocNode(AN_DYN_INSERT);
          if insSplice then ASTIVal[stepsNode] := 1 else ASTIVal[stepsNode] := 0;
          ASTLeft[stepsNode] := valNode;
          argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;   { value }
          lastArg := AllocNode(AN_ARG); ASTLeft[lastArg] := opNode;   { index }
          ASTRight[argSeq] := lastArg;
          ASTRight[stepsNode] := argSeq;
          ASTTk[stepsNode] := Ord(tyPointer);
          argIdx := CloneAST(valNode);   { see Delete's write-back note }
          if ASTKind[argIdx] = AN_IDENT then ASTTk[argIdx] := Ord(tyPointer);
          node := AllocNode(AN_ASSIGN);
          ASTLeft[node] := argIdx; ASTRight[node] := stepsNode;
          if insSplice and PasSourceNow and (ASTKind[exprNode] in [AN_IDENT, AN_FIELD, AN_DEREF, AN_INDEX]) then
            if DynTargetIsRereadable(exprNode) then
            begin
              frozenDest := -1;
              ASTLeft[lastArg] := SpillOrdinal(opNode, frozenDest);
              node := DynEditOnlyIf(
                GenMakeBinop(tkGt, GenMakeLengthCallNode(CloneAST(exprNode)), GenMakeIntLit(0), tyBoolean),
                frozenDest, node);
            end;
        end
        else
        begin
        if not (IntToTypeKind(ASTTk[valNode]) in [tyString, tyAnsiString, tyShortString, tyFixedString]) then
          Error('Insert: string or plain dynamic-array variable destination expected (dyn-array fields/elements not yet supported)');
        Expect(tkComma, ','); ParseExpr; opNode := CurASTNode;        { index }
        Expect(tkRParen, ')');
        i := FindProc('__pxxStrInsert');
        if i < 0 then Error('Insert: string helper unavailable (needs the builtin unit; not on ESP)');
        { see BuildFrozenStrVarArgRMW: the helper takes `var s: AnsiString` }
        frozenDest := -1;
        if TypeIsFrozenString(IntToTypeKind(ASTTk[valNode])) then
        begin
          frozenDest := valNode;   { the helper's own kind; see Delete }
          valNode := GenMakeIdent(AllocVar('', Procs[i].Params[1].TypeKind), Procs[i].Params[1].TypeKind);
        end;
        node := AllocNode(AN_CALL); ASTIVal[node] := i; ASTTk[node] := Ord(tyUnknown);
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;
        lastArg := AllocNode(AN_ARG); ASTLeft[lastArg] := valNode; ASTRight[argSeq] := lastArg;
        argIdx := AllocNode(AN_ARG); ASTLeft[argIdx] := opNode; ASTRight[lastArg] := argIdx;
        ASTLeft[node] := argSeq;
        if frozenDest >= 0 then
          node := BuildFrozenStrVarArgRMW(frozenDest, ASTIVal[valNode], node);
        end;
      end
      else if CaseEqual(name, 'SetLength') and SoftIntrinsicOpen('SetLength', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Guarded like New/Insert/Delete/Str above: a user proc named
          `SetLength` shadows this, and a plain variable named
          `setlength`/`SetLength` not followed by `(` is not the intrinsic. }
        Next; Expect(tkLParen, '(');
        { `SetLength(TS(s), n)` where TS names a STRING type is `SetLength(s, n)`
          -- the cast conveys nothing a resize can use, and the target underneath
          it is an ordinary lvalue this arm already handles. Without this the
          name went to FindVarSym, missed, and the three spellings failed three
          different ways: the BUILTIN one (`SetLength(AnsiString(s), 7)`) died at
          parse time with `undefined variable (AnsiString)`, while both alias
          spellings reached IR codegen and died there with `SetLength expects a
          string variable`, because the lowering wants an IR_LEA and a cast node
          is not one. fpc 3.2.2 accepts all three.

          This is the FOURTH spelling of one concept -- a cast to a string type
          is a value-level no-op and must be transparent to whatever follows --
          after the rvalue index, the assignment target and the indexed
          assignment target. It is dropped rather than reinterpreted for the same
          reason those are, and the same reason `SetLength(p^.s, n)` has always
          worked: there is nothing to reinterpret.

          Scoped to STRING types, which is what was measured. An array-typed
          alias cast is a different question with no evidence behind it yet, and
          it still reaches the error below rather than being quietly accepted.
          uPSCompiler.pas:2753, the last of feature-embed-pascal-script's three
          walls. }
        slCastDrop := False;
        if (CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkLParen) and
           (FindVarSym(CurTok.SVal) < 0) then
        begin
          i := FindTypeAlias(CurTok.SVal);
          if i >= 0 then slCastTk := IntToTypeKind(AliasTk[i])
          else slCastTk := BuiltinTypeNameTk(CurTok.SVal);
          slCastDrop := (slCastTk = tyAnsiString) or (slCastTk = tyString) or
                        TypeIsFrozenString(slCastTk);
        end;
        slPlace := CastDestAhead and (CurTok.Kind = tkString_T);
        if slPlace then begin slCastDrop := True; slCastTk := tyAnsiString; end;
        if slCastDrop then
        begin
          { of an untyped place the cast says what is there }
          i := TokPos + 1;
          slPlace := False;
          if Tokens[i].Kind = tkIdent then
            slPlace := (Tokens[i + 1].Kind = tkRParen) and IsUntypedVarParamSym(FindSym(GetTokenStr(i)));
          while not slPlace and (Tokens[i].Kind in [tkIdent, tkDot, tkCaret]) do Inc(i);
          if not slPlace then slPlace := (Tokens[i].Kind = tkRParen) and (Tokens[i - 1].Kind = tkCaret);
          if slPlace then
          begin
            { asked of the node, once it is there }
            i := TokPos - 1;
            ParseExpr;
            valNode := CastAsPlace(CurASTNode);
            if ASTKind[valNode] = AN_DEREF then slCastDrop := False
            else begin slPlace := False; TokPos := i; Next; end;
          end;
        end;
        if slCastDrop then begin Next; Expect(tkLParen, '('); end;
        if not slPlace then DropUnitQualifier;
        if (CurTok.Kind <> tkIdent) and not slPlace then Error('SetLength: expected string or array variable');
        { Bare function name as the SetLength target = the result var (FPC: `F`
          synonym for `Result`), so `SetLength(F, n)` works like
          `SetLength(Result, n)` for a string/dynarray-returning F. FindSym does
          not know the own name (it is not a plain symbol).
          Was bug-bare-name-setlength-dynarray-result.

          The RULE is OwnNameResultSym's and this site no longer restates it --
          it was the fourteenth spelling of the same four conditions, written
          before that routine was extracted. It does NOT go through
          ParseIntrinsicDestLValue with the other thirteen, and the reason is
          the line below: SetLength must resolve with FindVarSym rather than
          FindSym, or a bare `class var` target comes back -1 and falls through
          to the STRING arm of the classification below, writing a string header
          over a dynamic-array handle. A shared helper that took the wrong base
          lookup for one caller would be worse than one that this caller skips.

          The `(` exclusion is new here and is the one behaviour change: a
          following paren is a recursive CALL, which is not an lvalue, and every
          other own-name site already excluded it. OwnNameResultSym's header
          says that test belongs to the caller because only the caller sees the
          token. }
        idx := -1;
        if slPlace then
        else if Tokens[TokPos].Kind <> tkLParen then idx := OwnNameResultSym(CurTok.SVal);
        if (idx < 0) and not slPlace then idx := OwnFieldBeatsSym(FindVarSym(CurTok.SVal), CurTok.SVal);
        if slPlace then
        else if (idx < 0) and PlaceStartsWithCall then
        begin
          ParseExpr;
          valNode := CurASTNode;
        end
        else
        begin
        identTokIdx := TokPos - 1; Next;
        valNode := ParseLValueAST(idx, identTokIdx);
        end;
        if slCastDrop then Expect(tkRParen, ')');   { the string cast's own ')' }
        { ...UNLESS THE TARGET IS A POINTER SLOT, WHERE THE CAST IS THE ONLY
          EVIDENCE THERE IS AND DROPPING IT THROWS THE ANSWER AWAY.
          `var p: Pointer; AnsiString(p) := 'abc'; SetLength(AnsiString(p), 2)`
          is ordinary Delphi-lineage code -- uPSCompiler.pas stores every string
          this way -- and fpc 3.2.2 prints `ab`. Dropped, the target is a bare
          Pointer symbol: not an array, not a string, so the classifier below
          called it a frozen string and codegen answered `SetLength expects a
          string variable in IR codegen`.

          KEPT AS A NODE RATHER THAN A RETAG, and that is measured rather than
          preferred. Retagging `ASTTk[valNode]` in place changes nothing: the
          target still lowered to `load_sym, tk=17` -- the same lesson the
          rvalue twin of this cast taught an hour earlier, that ASTTk is not
          what the lowering reads and the cast NODE is. It was visible only
          because the refusal was made to name the shape it refused; before
          that, three different fixes produced one identical message.

          SCOPED TO A MANAGED-STRING CAST. A frozen `TS(p)` or an ordinal
          `TI(p)` keeps today's behaviour exactly, because the address-based
          resize this unlocks is IR_SETLEN_STR, which is the managed path.
          bug-p-setlength-over-a-string-cast-of-a-pointer-slot-has-no-lowering }
        if slCastDrop and (slCastTk = tyAnsiString) and
           (ASTTk[valNode] = Ord(tyPointer)) then
        begin
          i := AllocNode(AN_PTR_CAST);
          ASTLeft[i] := valNode;
          ASTIVal[i] := -1;              { built-in cast, as the ident path does }
          ASTTk[i] := Ord(slCastTk);
          valNode := i;
        end;
        { The symbol the lvalue actually DENOTES, which is not always the one the
          name lookup above found. A QUALIFIED class var (`TC.V`) arrives with
          idx = -1 -- the lookup saw the CLASS name, not the member -- and the
          classification below then fell through every arm to the STRING one, so
          SetLength wrote a string header over a dynamic-array handle and the next
          read segfaulted. The unqualified spelling was fixed by FindVarSym; this
          is the same defect through the other door. ParseLValueAST has already
          resolved the member, so read its answer off the node rather than
          re-deriving it (devdocs/dev/normalise-dont-special-case.md). }
        if (ASTKind[valNode] = AN_IDENT) and (ASTIVal[valNode] >= 0) then
          idx := ASTIVal[valNode];
        Expect(tkComma, ',');

        { Collect the size dimension(s): `SetLength(a, d0)` or the multidim sugar
          `SetLength(a, d0, d1, ...)` (FPC: allocate a rectangular jagged array,
          each extra size dimensioning the sub-arrays). }
        ParseExpr;
        SetLenDimNode[0] := VariantToTk(CurASTNode, tyInt64); SetLenDimN := 1;
        while CurTok.Kind = tkComma do
        begin
          Next; ParseExpr;
          if SetLenDimN >= 32 then Error('SetLength: too many dimensions');
          SetLenDimNode[SetLenDimN] := VariantToTk(CurASTNode, tyInt64); Inc(SetLenDimN);
        end;
        Expect(tkRParen, ')');

        { Classify the target: -101 = string SetLength; -102 = dynamic-array (and
          managed AnsiString). From the resolved lvalue, not the base symbol
          (`SetLength(obj.field, n)` resolves `idx` to the object). }
        slIsArrTarget := False;
        if ASTKind[valNode] = AN_FIELD then
          slIsArrTarget := (RecFieldDynDepth(ResolveNodeRec(ASTLeft[valNode]),
                              GetASTIdentName(valNode)) > 0) or
                           (RecFieldType(ResolveNodeRec(ASTLeft[valNode]),
                              GetASTIdentName(valNode)) = tyAnsiString)
        else if ASTKind[valNode] = AN_INDEX then
          { `x[0]` IS AMBIGUOUS and this arm used to assume. For `array of array
            of Integer` the target is the nested sub-array; for an array of
            FROZEN strings it is the string, and answering "array" sent it to
            the -102 arm, which refused it as `SetLength expects an ARRAY
            variable` -- a diagnostic about a different concept, which is why
            the ticket recorded all three non-symbol shapes as dying in the
            string arm when this one never reached it.
            Ask the resolved lvalue what it IS, the way the AN_FIELD and
            AN_DEREF neighbours already do (RecFieldType, SymPtrElemStrTk); the
            index arm was the only one that guessed. A MANAGED element stays on
            the array path deliberately -- -102 handles tyAnsiString, which is
            why `msa[0]` has always worked.
            bug-a-setlength-is-refused-for-any-frozen-string-that-is-not-a-plain-symbol }
          { ...AND IT IS STILL AN ARRAY TARGET IF IT IS AN ARRAY. One index into
            a depth-2 dynamic array yields a depth-1 ARRAY, and ASTTk reports
            the ELEMENT's kind for it -- so asking only "is the element frozen"
            sent `SetLength(v[0], 1)` on `array of array of string[10]` to the
            string arm, which wrote a length prefix over the sub-array's handle
            and segfaulted. Two live tests caught it within the hour
            (test_field_rooted_nested_dyn_frozen_index, test_string_n_container_strides).
            The depth question comes FIRST because it is the one that decides
            what the target IS; the element kind only distinguishes the two
            leaf cases. }
          slIsArrTarget := (NodeDynDepth(valNode) > 0) or
                           not TypeIsFrozenString(IntToTypeKind(ASTTk[valNode]))
        else if (ASTKind[valNode] = AN_DEREF) and
                ((IntToTypeKind(ASTTk[valNode]) = tyAnsiString) or    { `h.s^`: no symbol holds the pointer }
                 ((idx >= 0) and (SymPtrElemStrTk[idx] <> 0))) then
          { `p^` where the pointee is a MANAGED STRING. Routed to the
            address-based IR_SETLEN_STR, which defs.inc has always documented as
            reaching a target through ANY lvalue "(symbol, record/class field,
            var-param field, index, deref)" -- the lowering was there; only this
            classifier never sent a deref to it.

            Without this arm the deref fell through to the `idx >= 0` test below,
            where idx is the POINTER symbol: not an array, and TypeKind
            tyPointer rather than tyAnsiString, so slIsArrTarget stayed False and
            the target was classed as a FROZEN string. The failure then surfaced
            two phases later as `SetLength expects a string variable in IR
            codegen`, pointing at a line in lib/rtl/strings.pas.

            This is the sibling of the dyn-array arm immediately below, and it was
            missed when that one was written: the same comment there describes
            this exact fall-through for arrays. A pointer-to-string and a
            pointer-to-dyn-array are one shape, and only one of them was handled.

            It is not a niche form. A nested routine that captures a managed
            string is lifted with the string passed BY POINTER, so every
            `parallel for` body doing SetLength on a captured AnsiString hit it:
            `parallel(pdChunked) for i := ... do begin s := ''; SetLength(s, 64); end`
            was refused outright, while `s := s + 'x'` in the same body compiled.
            bug-a-setlength-on-a-captured-managed-string-is-refused }
          slIsArrTarget := True
        else if (ASTKind[valNode] = AN_DEREF) and (NodeDynDepth(valNode) > 0) then
          { `SetLength(p^, n)`, p: ^TDyn: resized through the slot's address }
          slIsArrTarget := True
        else if idx >= 0 then
        begin
          { An open `array of T` param (ArrLen=1000) or a fixed array (ArrLen>=0)
            is not resizable — SetLength on it is a hard error, as in FPC. Declare
            the param/var as a named dynamic-array type to resize it. }
          if Syms[idx].IsArray and (Syms[idx].ArrLen <> -1) then
            Error('SetLength: not a dynamic array (declare the parameter as a named dynamic-array type to resize it)');
          slIsArrTarget := (Syms[idx].IsArray and (Syms[idx].ArrLen = -1)) or
                           (Syms[idx].TypeKind = tyAnsiString);
          { ...and the managed-string cast over a POINTER slot, whose symbol is
            neither an array nor a string and which must still take the -102
            arm, because that is where IR_SETLEN_STR lives. The node built above
            is what makes the arm reachable; this is what routes it there.
            Both are needed and neither is sufficient: with only the node the
            target went to the frozen -101 arm, and with only this it went to
            -102's symbol path and answered `SetLength expects an ARRAY
            variable` -- two different refusals for one missing pair.
            bug-p-setlength-over-a-string-cast-of-a-pointer-slot-has-no-lowering }
          if slCastDrop and (slCastTk = tyAnsiString) and
             (Syms[idx].TypeKind = tyPointer) then slIsArrTarget := True;
        end;
        { Multidim sugar requires a genuine dynamic array (not a managed string,
          which slIsArrTarget also covers): each extra dim sizes the sub-arrays. }
        if SetLenDimN > 1 then
        begin
          slIsDynArr := False;
          if ASTKind[valNode] = AN_FIELD then
            slIsDynArr := RecFieldDynDepth(ResolveNodeRec(ASTLeft[valNode]),
                            GetASTIdentName(valNode)) > 0
          else if ASTKind[valNode] = AN_INDEX then
            slIsDynArr := True
          else if idx >= 0 then
            slIsDynArr := Syms[idx].IsArray and (Syms[idx].ArrLen = -1);
          if (ASTKind[valNode] = AN_DEREF) and (NodeDynDepth(valNode) > 0) then slIsDynArr := True;
          if not slIsDynArr then
            Error('SetLength: multiple dimensions require a dynamic array');
        end;
        slClampPre := -1;
        if not slIsArrTarget then
          SetLenDimNode[0] := ClampFrozenSetLenCount(valNode, SetLenDimNode[0], slClampPre);
        node := BuildMultiSetLen(valNode, slIsArrTarget);
        if slClampPre >= 0 then node := chainSeq(slClampPre, node);
      end
      else if CaseEqual(name, 'New') and SoftIntrinsicOpen('New', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { New(p): allocate SizeOf(p^) and store the block into the pointer p.
          Equivalent to p := GetMem(SizeOf(p^)); size comes from p's element
          type. Guarded like Insert/Delete/Str: a user proc named `New`
          shadows this, and a plain variable named `new`/`New` not followed
          by `(` (assignment, etc.) is not the intrinsic. }
        Next; Expect(tkLParen, '(');
        if CurTok.Kind <> tkIdent then Error('New: expected pointer variable');
        valNode := ParseIntrinsicDestLValue(idx);
        newCtor := -1;
        if Eat(tkComma) then
          newCtor := ParseObjectMethodArgAST(valNode, True, 'New');
        Expect(tkRParen, ')');
        { Same normalisation as SetLength above: a qualified class var (`TC.P`)
          resolves the CLASS name here, so idx is -1 and the element size below
          would have nothing to read. The lvalue already knows. }
        if (ASTKind[valNode] = AN_IDENT) and (ASTIVal[valNode] >= 0) then
          idx := ASTIVal[valNode];
        if (idx < 0) and not (ASTKind[valNode] in [AN_FIELD, AN_INDEX, AN_DEREF]) then Error('New: undefined variable');
        { New wants a POINTER. `New(i)` on an Integer took TypeSlotSize(PtrElemTk)
          -- tyUnknown, so a nonsense size -- allocated it, and stored the block
          address INTO the Integer: `i` came back 264241264, silently, exit 0.
          FPC says "Illegal qualifier". Same guard shape as the SetLength and
          Inc sites: refuse the target that gets CORRUPTED.
          bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong }
        { …but not for a name that did not resolve: the Integer this would
          name is PoisonSym's stand-in, so the message describes the recovery
          and not the program. fpc says `<erroneous type>` for the same shape,
          which is the same admission; staying silent is cheaper and the
          undefined-name diagnostic one line up already said it.
          feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
        if (IntToTypeKind(ASTTk[valNode]) <> tyPointer) and
           (not ASTIsPoisoned(valNode)) then
        begin
          if idx >= 0 then ErrorIdent := Syms[idx].Name;
          ErrorRecover('New needs a pointer variable, not '
                       + TypeKindSpelling(IntToTypeKind(ASTTk[valNode])));
        end;
        { A POINTEE THAT IS A NAMED ARRAY TYPE IS SIZED BY THE WHOLE ARRAY, not
          by its element. `PtrElemTk` for `P1D = ^array[0..17] of Char` is
          tyChar, so this took ONE byte, the allocator rounded it to 16, and
          every write past `p^[15]` overran into the next block -- silent,
          exit 0. The row the pointee came from is on the symbol already.
          bug-p-new-of-a-pointer-to-an-array-type-allocates-the-element-size }
        if ASTKind[valNode] <> AN_IDENT then
          { a field, an element, `p^.q`: `idx` is the variable it starts with }
          castPrevTok := PointeeByteSize(valNode)
        else if SymPtrElemArrAi[idx] >= 0 then
          castPrevTok := ArrTypeByteSize(SymPtrElemArrAi[idx])
        else if Syms[idx].PtrElemTk = tyRecord then
          castPrevTok := RecSize(Syms[idx].PtrElemRec)
        else
          castPrevTok := TypeSlotSize(Syms[idx].PtrElemTk);
        exprNode := AllocNode(AN_INT_LIT);
        ASTIVal[exprNode] := castPrevTok; ASTTk[exprNode] := Ord(tyInteger);
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;
        opNode := AllocNode(AN_CALL);
        ASTIVal[opNode] := -Ord(tkGetMem);
        ASTLeft[opNode] := argSeq; ASTTk[opNode] := Ord(tyPointer);
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode; ASTRight[node] := opNode;
        if PointeeManagementOps(valNode, miSaRec, miCnt) then
          node := GenMakeSeq(node, BuildManagedPtrOps(CloneAST(valNode), miSaRec, miCnt, False));
        { `New(p, Init(..))`: then run the constructor on p^, and when it
          answers False (`Fail`) give the block back and nil p -- fpc's
          contract, so `if p = nil` after a failed construction is the test. }
        if newCtor >= 0 then
          node := GenMakeSeq(node, GenMakeSeq(BuildObjectCtorFailTail(valNode, newCtor), -1));
      end
      else if CaseEqual(name, 'Dispose') and SoftIntrinsicOpen('Dispose', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Dispose(p): finalize p^, then return the block (BuildDisposeStmt).
          Guarded like New above. }
        Next; Expect(tkLParen, '(');
        ParseExpr; valNode := CurASTNode;
        newCtor := -1;
        if Eat(tkComma) then
          newCtor := ParseObjectMethodArgAST(valNode, False, 'Dispose');
        Expect(tkRParen, ')');
        node := BuildDisposeStmt(valNode);
        { `Dispose(p, Done)`: the destructor runs on p^ BEFORE the fields are
          finalised and the block is freed. }
        if newCtor >= 0 then node := GenMakeSeq(newCtor, GenMakeSeq(node, -1));
      end
      else if CaseEqual(name, 'ReallocMem') and SoftIntrinsicOpen('ReallocMem', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { ReallocMem(p, newsize): resize the block p points at, preserving
          min(oldsize, newsize) bytes, and store the new pointer back into p.
          Old size comes from the block's header; old block is freed. Modelled
          as p := <realloc>(p, newsize) (special id -103). p must be a simple
          pointer variable. Guarded like New above. }
        Next; Expect(tkLParen, '(');
        node := ParseReallocMem(valNode);
      end
      else if CaseEqual(name, 'ReadStr') and SoftIntrinsicOpen('ReadStr', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { ReadStr(s, a, b, ...): Read from a string. A hidden Text is opened ON
          the string (TextOpenString) and the destinations go through
          ParseTextReadRest, Read's own lowering, so numbers, Chars, strings
          and frozen strings follow Read's rules with no second copy of them.
          The source is evaluated once, into the Text, before any destination
          is written. feature-b-writestr-and-readstr-are-missing-from-system }
        Next; Expect(tkLParen, '(');
        ParseExpr; exprNode := CurASTNode;
        procIdx := FindProc('TextOpenString');
        if (procIdx < 0) or (IORecType('text') < REC_UCLASS_BASE) then
          Error('ReadStr: the textfile RTL is not loaded');
        if CurTok.Kind <> tkComma then
          Error('ReadStr: wrong number of parameters (a destination is required)');
        idx := AllocRecVar('', IORecType('text'));
        opNode := GenMakeCall6(procIdx, tyUnknown, GenMakeIdent(idx, tyRecord),
                               exprNode, -1, -1, -1, -1);
        node := GenMakeSeq(opNode, ParseTextReadRest(False, GenMakeIdent(idx, tyRecord)));
      end
      else if CaseEqual(name, 'WriteStr') and SoftIntrinsicOpen('WriteStr', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { WriteStr(s, a[:w[:d]], b, ...): Write into a string. Each argument
          is formatted by TextStrArg -- the table Write to a Text file uses,
          so every kind, width and the float default are Write's -- and the
          pieces are concatenated into ONE value assigned to s at the end, so
          an argument that reads s sees its old value. fpc 3.2.2 refuses a
          WriteStr with no value (`Wrong number of parameters`), and so does
          this. feature-b-writestr-and-readstr-are-missing-from-system }
        Next; Expect(tkLParen, '(');
        if not ((CurTok.Kind = tkIdent) or CastDestAhead) then Error('WriteStr: expected destination string variable');
        valNode := ParseIntrinsicDestLValue(idx);
        if CurTok.Kind <> tkComma then
          Error('WriteStr: wrong number of parameters (a value to write is required)');
        opNode := -1;
        while Eat(tkComma) do
        begin
          ParseExpr; exprNode := SemBoolAsBoolean(CurASTNode);
          stepsNode := -1;
          decNode := -1;
          if CurTok.Kind = tkColon then
          begin
            Next;
            ParseExpr; stepsNode := CurASTNode;
            if CurTok.Kind = tkColon then
            begin
              Next;
              ParseExpr; decNode := CurASTNode;
            end;
          end;
          argSeq := TextStrArg(exprNode, stepsNode, decNode, 'WriteStr');
          if opNode < 0 then opNode := argSeq
          else opNode := GenMakeBinop(tkPlus, opNode, argSeq, tyAnsiString);
        end;
        Expect(tkRParen, ')');
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode; ASTRight[node] := opNode;
      end
      else if CaseEqual(name, 'Str') and SoftIntrinsicOpen('Str', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Str(x[:w[:d]], s): format integer x into string s, right-justified to
          width w. Width/decimals are ordinary integer EXPRESSIONS (FPC-legal,
          e.g. Str(z.im:len:dec, s) in rtl-extra ucomplex; decimals ignored
          for integer Str). Rewritten to s := StrInt(x, w),
          which lives in the auto-included builtin unit.
          Guarded like Insert/Delete above: a user proc named `Str` shadows
          this, and a plain statement head not immediately followed by `(`
          (assignment `str := ...`, a proc-var call `str.field`, etc.) is not
          the intrinsic -- a variable named `str`/`Str` (a very natural name
          for a string) otherwise broke even on plain assignment, since this
          branch previously always committed to the Str(..) parse shape
          unconditionally. }
        Next; Expect(tkLParen, '(');
        ParseExpr; exprNode := SemBoolAsBoolean(CurASTNode);   { value; a sized boolean renders as TRUE/FALSE }
        stepsNode := -1;                           { width expr node; -1 = default (0) }
        decNode := -1;                             { decimals expr node; -1 = none (natural for float) }
        if CurTok.Kind = tkColon then
        begin
          Next;
          ParseExpr; stepsNode := CurASTNode;      { width: any integer expression }
          if CurTok.Kind = tkColon then
          begin
            Next;
            ParseExpr; decNode := CurASTNode;      { decimals: any integer expression }
          end;
        end;
        Expect(tkComma, ',');
        if not ((CurTok.Kind = tkIdent) or CastDestAhead) then Error('Str: expected destination string variable');
        valNode := ParseIntrinsicDestLValue(idx);
        Expect(tkRParen, ')');

        { THE DISPATCH IS write's, NOT A COPY OF IT. Str used to carry its own
          hand-written table and it was short a case every time anyone looked:
          `Str(q, s)` on a QWord >= 2^63 gave `-1`
          (bug-p-str-of-a-qword-formats-it-signed), `Str(b, s)` on a Boolean gave
          `1`/`0` while `writeln(b)` a line away said TRUE
          (bug-p-str-of-a-boolean-formats-it-as-a-digit), and each fix added one
          more arm to the copy. Measured 2026-09-05, the third instance and the
          one that says stop: `Str(s:5, t)` on a STRING compiled and produced
          `4357408` -- the string's heap ADDRESS rendered as digits -- and
          `Str(c:3, t)` on a Char produced `122`, its ordinal. fpc 3.2.2 refuses
          the first (`Illegal expression`) and ICEs on the second, so nothing was
          relying on either, and a pointer printed as a number is the maximally
          invisible wrong answer.

          TextStrArg IS write's table: strings padded via StrStrW, Char as its
          character, Boolean TRUE/FALSE, unsigned via StrQWord, float via
          StrFloat. Calling it deletes the second copy instead of growing it --
          normalise-dont-special-case.md -- so the next type added to write
          reaches Str for free, which is the failure mode all three of these
          shared.

          The one thing that does NOT come from write is the float default:
          Str with no width passes -1 to select FPC's scientific form
          (` d.ddd...E+eee`), where write's default is 0 (fixed/natural). That is
          computed here, before the call, and is the reason this is not simply
          TextStrArg(exprNode, -1, -1). }
        strIsFloat := TypeIsFloat(IntToTypeKind(ASTTk[exprNode]));
        if stepsNode < 0 then
        begin
          if strIsFloat and (decNode < 0) then stepsNode := GenMakeIntLit(-1)
          else stepsNode := GenMakeIntLit(0);
        end;
        opNode := TextStrArg(exprNode, stepsNode, decNode, 'Str');
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode; ASTRight[node] := opNode;
      end
      else if CaseEqual(name, 'Str') and SoftIntrinsicOpen('Str', qUnit) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Str(x[:w[:d]], s): format integer x into string s, right-justified to
          width w. Width/decimals are ordinary integer EXPRESSIONS (FPC-legal,
          e.g. Str(z.im:len:dec, s) in rtl-extra ucomplex; decimals ignored
          for integer Str). Rewritten to s := StrInt(x, w),
          which lives in the auto-included builtin unit.
          Guarded like Insert/Delete above: a user proc named `Str` shadows
          this, and a plain statement head not immediately followed by `(`
          (assignment `str := ...`, a proc-var call `str.field`, etc.) is not
          the intrinsic -- a variable named `str`/`Str` (a very natural name
          for a string) otherwise broke even on plain assignment, since this
          branch previously always committed to the Str(..) parse shape
          unconditionally. }
        Next; Expect(tkLParen, '(');
        ParseExpr; exprNode := SemBoolAsBoolean(CurASTNode);   { value; a sized boolean renders as TRUE/FALSE }
        stepsNode := -1;                           { width expr node; -1 = default (0) }
        decNode := -1;                             { decimals expr node; -1 = none (natural for float) }
        if CurTok.Kind = tkColon then
        begin
          Next;
          ParseExpr; stepsNode := CurASTNode;      { width: any integer expression }
          if CurTok.Kind = tkColon then
          begin
            Next;
            ParseExpr; decNode := CurASTNode;      { decimals: any integer expression }
          end;
        end;
        Expect(tkComma, ',');
        if not ((CurTok.Kind = tkIdent) or CastDestAhead) then Error('Str: expected destination string variable');
        valNode := ParseIntrinsicDestLValue(idx);
        Expect(tkRParen, ')');

        { Float value -> StrFloat(x, width, decimals); integer -> StrInt(x, width).
          (decimals is ignored by StrInt, used by StrFloat.) }
        strIsFloat := TypeIsFloat(IntToTypeKind(ASTTk[exprNode]));
        { ...and an UNSIGNED value takes StrQWord, the same dispatch write(Text)
          and stdout make. Str had none at all, so `Str(q, s)` on a QWord >= 2^63
          produced `-1` -- a silent wrong VALUE, while `writeln(q)` two lines
          away was right. bug-p-str-of-a-qword-formats-it-signed }
        { ...and a BOOLEAN takes StrBool, which is the same dispatch write(Text)
          and stdout already make. Str had no Boolean arm, so `Str(b, s)` fell
          through to StrInt and produced `1`/`0` while `writeln(b)` on the line
          above printed `TRUE`/`FALSE` -- one compiler rendering one value two
          ways, and FPC says TRUE/FALSE for both. StrBool already existed and
          was already correct; nothing routed to it.
          This is the SAME DEFECT as the StrQWord row directly below, one type
          over: Str's dispatch table is a hand-written copy of write's and has
          been missing a case each time. Fixing the sibling is why this one was
          findable. bug-p-str-of-a-boolean-formats-it-as-a-digit
          The QWord arm no longer needs its `<> tyBoolean` exclusion -- that
          clause existed ONLY to stop an unsigned Boolean landing on StrQWord,
          and this arm now claims tyBoolean first. Leaving it would be a
          condition that can never fire, which reads as a live guard. }
        if strIsFloat then procIdx := FindProc('StrFloat')
        else if IntToTypeKind(ASTTk[exprNode]) = tyBoolean then
          procIdx := FindProc('StrBool')
        else if TypeIsOrdinal(IntToTypeKind(ASTTk[exprNode])) and
                (not TypeSigned(IntToTypeKind(ASTTk[exprNode]))) and
                (IntToTypeKind(ASTTk[exprNode]) <> tyChar) then
          procIdx := FindProc('StrQWord')
        else procIdx := FindProc('StrInt');
        if procIdx < 0 then Error('Str: builtin unit not loaded');
        { float with NO width: -1 selects FPC's default scientific Str form
          (` d.ddd...E+eee`) in StrFloat; an explicit width keeps the fixed/
          natural formatter. Integers keep 0 (plain digits, FPC-identical). }
        if stepsNode < 0 then
        begin
          if strIsFloat and (decNode < 0) then stepsNode := GenMakeIntLit(-1)
          else stepsNode := GenMakeIntLit(0);
        end;
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;
        ASTRight[argSeq] := AllocNode(AN_ARG);
        ASTLeft[ASTRight[argSeq]] := stepsNode;
        if strIsFloat then
        begin
          { third arg: decimals }
          if decNode < 0 then decNode := GenMakeIntLit(-1);
          ASTRight[ASTRight[argSeq]] := AllocNode(AN_ARG);
          ASTLeft[ASTRight[ASTRight[argSeq]]] := decNode;
        end;
        opNode := AllocNode(AN_CALL);
        { Tag the call result with the builtin's ACTUAL return kind: StrInt/StrFloat
          return AnsiString in managed mode (the default) and frozen tyString under
          -uPXX_MANAGED_STRING. Hardcoding tyString miscompiled the frozen->managed
          store when the dest `s` is managed and the proc now returns AnsiString
          (slice 4p2). }
        ASTIVal[opNode] := procIdx; ASTLeft[opNode] := argSeq;
        ASTTk[opNode] := Ord(Procs[procIdx].RetType);
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode; ASTRight[node] := opNode;
      end
      else if (CaseEqual(name, 'Val')) and (not OwnRoutineHidesIntrinsic(name, qUnit)) and
              (Tokens[TokPos].Kind = tkLParen) then
      begin
        { Val(s, dest, code): dispatch on the destination variable's type — a
          float dest -> ValFloat (string->Double), otherwise the integer Val.
          dest and code are by-ref; their marshalling follows the chosen proc's
          param flags at lowering time. }
        Next; Expect(tkLParen, '(');
        ParseExpr; exprNode := CurASTNode;                 { source string }
        Expect(tkComma, ',');
        if not ((CurTok.Kind = tkIdent) or CastDestAhead) then Error('Val: expected destination variable');
        valNode := ParseIntrinsicDestLValue(idx);        { dest value }
        { `code` is OPTIONAL in FPC — `Val(s, i)` is ordinary code, and it was
          refused here with "Expected: ,". Measured against FPC 3.2.2: the
          two-argument form behaves exactly like the three-argument one with
          the code thrown away (a failed conversion leaves the destination 0
          and raises nothing), so a hidden temp is the whole of it.
          bug-p-val-rejects-the-radix-prefixes }
        if CurTok.Kind = tkComma then
        begin
          Next;
          if CurTok.Kind <> tkIdent then Error('Val: expected code variable');
          stepsNode := ParseIntrinsicDestLValue(si);          { code }
        end
        else
        begin
          stepsNode := AllocNode(AN_IDENT);
          ASTIVal[stepsNode] := AllocVar('', tyInteger);
          ASTTk[stepsNode] := Ord(tyInteger);
        end;
        Expect(tkRParen, ')');

        { the destination's own type, not its root variable's: `r.D`, `p^`, a field
          of Self  bug-p-val-into-a-real-field-stores-an-integer }
        if ASTTk[valNode] = Ord(tyCurrency) then procIdx := FindProc('ValCurr')
        else if TypeIsFloat(IntToTypeKind(ASTTk[valNode])) then procIdx := FindProc('ValFloat')
        else if IntToTypeKind(ASTTk[valNode]) in [tyUInt64, tyUInt32, tyUInt16, tyUInt8] then
          { QWord destination: the unsigned, RANGE-CHECKED variant — the Int64
            Val cannot know its caller's signedness (tint642 testqwordstr). }
          procIdx := FindProc('ValQWord')
        else procIdx := FindSystemProc('Val');
        ckEnum := EnumDestId(valNode);
        if (ckEnum >= 0) and (FindProc('ValEnum') >= 0) then procIdx := FindProc('ValEnum')
        else ckEnum := -1;
        if procIdx < 0 then Error('Val: builtin unit not loaded');
        { A 1-char source literal (e.g. `Val('5', ...)`) parses as a Char; the
          builtin's first param is a string, so promote it to a string literal —
          the same coercion a normal call applies. Without it the Char is passed
          where a string pointer is expected and Length(s)/s[i] segfault. }
        RetagCharLitAsStr(exprNode);
        { Val's `v` and `code` are `var` parameters of FIXED widths (Int64 /
          QWord / Double, and Integer), and FPC's Val takes a destination and a
          code of ANY width. A narrower actual would be overrun: `var v:
          Integer` clobbered its neighbour, and so did `code: Word` --
          lib/rtl/charset.pas's own `Val(hs, charpos, code)` wrote four bytes
          into a Word until CheckVarArgWidth refused it. So each of the two goes
          through a hidden temp OF THE PARAMETER'S TYPE whenever the widths
          differ, and is assigned back after the call (which truncates or
          narrows exactly as an assignment does). The width is read off the
          NODE, not the root symbol: `Val(s, r.w, c)` names a record. }
        argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;
        lastArg := AllocNode(AN_ARG);
        ASTLeft[lastArg] := ValMarshalVarArg(procIdx, 1 + Ord(ckEnum >= 0), valNode, valTmpAssign);
        ASTRight[argSeq] := lastArg;
        if ckEnum >= 0 then
        begin                    { ValEnum(s, names, v, code) }
          ASTRight[argSeq] := AllocNode(AN_ARG);
          ASTLeft[ASTRight[argSeq]] := EnumNameTableLit(ckEnum);
          ASTRight[ASTRight[argSeq]] := lastArg;
        end;
        opNode := AllocNode(AN_ARG);
        ASTLeft[opNode] := ValMarshalVarArg(procIdx, 2 + Ord(ckEnum >= 0), stepsNode, valTmpIdent);
        ASTRight[lastArg] := opNode;
        node := AllocNode(AN_CALL);
        ASTIVal[node] := procIdx; ASTLeft[node] := argSeq; ASTTk[node] := Ord(Procs[procIdx].RetType);
        if valTmpIdent >= 0 then valTmpIdent := GenMakeSeq(valTmpIdent, -1);
        if valTmpAssign >= 0 then valTmpIdent := GenMakeSeq(valTmpAssign, valTmpIdent);
        if valTmpIdent >= 0 then node := GenMakeSeq(node, valTmpIdent);
      end
      else if OwnNameLValueHere(name) then
      begin
        Next;
        { `FuncName := `, `FuncName.field := `, `FuncName[i] := `, `FuncName^ := `
          — FPC allows the function name as a synonym for Result, and all four
          shapes go through ParseLValueAST, which is what the `Result` spelling
          reaches through the ordinary identifier path.

          The bare `FuncName := ` case used to take a shortcut and hand-build
          `AN_IDENT(RetSymIdx)` with NO ASTTk stamped. Everything that reads the
          assignment target's TYPE then had nothing to read, so the conversion
          the right-hand side needed was never applied: `F := v` with v a Variant
          stored the variant SLOT ADDRESS and `F` returned 4350216 where
          `Result := v` — the same line, the other spelling — returned
          5000000000. Wrong for an Int64, a Double and an AnsiString result
          alike, on every target, and silently: the caller gets a plausible
          number. The Boolean row agreed by luck, a non-zero address being
          truthy, which is what kept it hidden.

          Not a Variant special case in this arm: the shortcut was the defect,
          so it is gone. normalise-dont-special-case.md.
          bug-p-a-variant-assigned-to-the-result-by-function-name-is-not-converted }
        valNode := ParseLValueAST(Procs[CurProc].RetSymIdx, TokPos - 2);
        Expect(tkAssign, ':=');

        ParseExpr;
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := CurASTNode;
      end
      else if CaseEqual(name, 'goto') then
      begin
        Next;
        if (CurTok.Kind <> tkIdent) and (CurTok.Kind <> tkInteger) then
          Error('expected a label name or number after goto');
        node := AllocNode(AN_GOTO);
        LabelSpanOfTok(TokPos-1, ASTSOffset[node], ASTSLen[node]);
        Next;
      end
      else
      begin
        if qUnit >= 0 then
          procIdx := FindProcInUnit(name, qUnit)
        else if qUnit = -2 then
          procIdx := SystemQualifiedProc(name)
        else
          procIdx := FindProc(name);
        { FPC scoping: the enclosing class's own method shadows a same-name
          plain proc (innermost scope wins) — clear procIdx so the implicit-Self
          dispatch below takes the call instead of plain-proc matching. Guarded
          like that dispatch: si >= 0 (a local shadows the method) and unit-
          qualified names keep the plain path. Companion to the same clear on
          the expression side (bug-implicit-self-method-loses-to-unit-proc). }
        { qUnit = -1 ONLY: a `System.`-qualified name (qUnit = -2) explicitly
          names the builtin/RTL routine, so the enclosing class's same-named
          method must NOT shadow it — fpjson's TJSONArray.DoFindPath calls
          System.Delete(E,1,P) precisely because the class has its own
          Delete(Index); the shadow-clear sent it to the METHOD with mangled
          args (silent wrong dispatch, then a crash on FList). }
        { …not in NilPy: Python reaches a method only through `self.`, so a bare
          call names the module-level function even when the class declares one
          of the same name. songformatter has `def select_image(self):
          select_image()` — a method delegating to the module function it
          shadows — and the shadow-clear turned it into a call of ITSELF. }
        { the statement-side twin — see the expression site for why this is
          NilPyUserCode and not isNilPy; the two MUST move together, and the
          four-kind member list is the half that had NOT moved. It asked about
          METHODS only, so a FIELD, PROPERTY or CLASS VAR sharing a name with a
          used unit's routine lost the name here too — and this is the ASSIGNMENT
          side, so the message was `cannot assign to the result of a function
          call`. The expression side answered `by-reference argument must be a
          variable` for the same field. Two diagnostics, neither naming
          resolution, for one cause; fixing only the expression side left the
          READ of a shadowed field working and its WRITE refused, which is worse
          than either.
          bug-p-a-class-field-loses-its-name-to-a-same-named-unit-routine }
        if (procIdx >= 0) and (qUnit = -1) and (WithStackDepth > 0) then
          if WithScopeTakesName(name) then procIdx := -1;
        if (procIdx >= 0) and (qUnit = -1) and (si < 0) then
          if ClassBodyTakesName(name) then procIdx := -1;
        if (procIdx >= 0) and (qUnit = -1) and (si < 0) and (not NilPyUserCode) and
           (CurSelfClass >= REC_UCLASS_BASE) and
           ((FindUMeth(SelfMemberCi(name), name) >= 0) or
            (FindUField(SelfMemberCi(name), name) >= 0) or
            (FindUProp(SelfMemberCi(name), name) >= 0) or
            (FindClassVar(SelfMemberCi(name), name) >= 0)) then
          procIdx := -1;

      { Bare call to a sibling CLASS (static) method, from inside a class method.

        CurSelfClass is deliberately unset in a `class procedure` -- it is static and
        has no Self -- so every implicit-Self dispatch above is skipped, and the name
        used to fall through to "undefined variable". But a static method needs no
        Self: it is callable exactly like a plain proc, so all that was missing was
        finding it. Bind procIdx and let the ordinary call machinery (args, defaults,
        overloads) do the rest.

        Keyed on CurMethClass, which IS set for both method kinds -- the same reason
        the bare `class var` lookup uses it. Only STATIC methods qualify: an instance
        method reached from a class method has no instance to run on, and must keep
        failing. A local/param (idx >= 0), a real proc (procIdx >= 0) or a unit
        qualifier all still win. This is fpcunit's TAssert.FailEquals calling Fail. }
      if (procIdx < 0) and (si < 0) and (qUnit < 0) and
         { nor when a `with` operand has the name
           bug-p-a-with-operands-method-loses-to-one-of-the-enclosing-class }
         ((WithStackDepth = 0) or (qUnit <> -1) or not PasSourceNow or not WithScopeTakesName(name)) and
         (CurProc >= 0) and (CurMethClass >= REC_UCLASS_BASE) then
      begin
        smmiS := FindUMethOverloadAhead(BareClassMethCi(name), name, CountCallArgsAhead);
        if (smmiS >= 0) and UMthIsStatic[smmiS] and (UMthProc_[smmiS] >= 0) then
        begin
          if Procs[UMthProc_[smmiS]].IsFunc and CallThenSelectorHere then
          begin
            Result := ParseCallChainStatement;
            Exit;
          end;
          EnforceMethVis(smmiS, name);
          smSelfNode := GenMakeImplicitMetaclass;
          if (smSelfNode >= 0) or ProcNoSelf[UMthProc_[smmiS]] then   { a `static` one needs none }
          begin
            Next;                 { consume the method name }
            GenVirtSlot := UMthVirSlot[smmiS];
            node := GenMakeStaticMethodCall(UMthProc_[smmiS], smSelfNode);
            LastExprTk := Procs[UMthProc_[smmiS]].RetType;
            CurASTNode := node;
            Result := node;
            Exit;
          end;
        end;
        if (smmiS < 0) and IsMsgOpName(name) and (CurSelfClass >= REC_UCLASS_BASE) and
           (not UClsIsRecord[CurSelfClass - REC_UCLASS_BASE]) and
           (FindUMeth(SelfMemberCi(name), name) < 0) and (Tokens[TokPos].Kind = tkLParen) then
        begin
          Next;
          Result := GenMakeClassRefOp(GenMakeImplicitMetaclass, name, LastExprTk);
          CurASTNode := Result;
          Exit;
        end;
      end;

        { A SELECTOR after a function call used as a statement:
          `GetRegistry.AddTest(X);` / `GetBox.Val := 5;` / `GetBoxAt(I).M(...)`.
          The plain call branches below consume only the call itself; the trailing
          `.member` then fell into the default skip-to-';' branch and the WHOLE
          statement was silently dropped (fpjson's RegisterTest registered
          nothing). The expression parser already resolves the full chain — incl.
          method calls on the result — so delegate the statement to it, same
          shape as the tkLParen `(o as T).M;` case. A trailing `:=` makes it a
          store through the result's member. (bug-pascal-statement-call-result-selector) }
        if (procIdx >= 0) and (si < 0) and Procs[procIdx].IsFunc then
        begin
          { Every selector token counts, not just `.`: `f(i)^ := v`,
            `f(i)^.fld := v` and `f(i)^[j] := v` are the same statement shape
            reached through `^`/`[`, and while only `.` was recognised those
            stores were silently DROPPED — the call was emitted and the rest of
            the statement skipped to the `;` with no diagnostic
            (bug-a-assignment-through-a-pointer-returned-by-a-function-call-is-dropped). }
          if CallThenSelectorHere then
          begin
            Result := ParseCallChainStatement;
            Exit;
          end;
        end;

        if (procIdx >= 0) and (Tokens[TokPos].Kind = tkLParen) then
        begin
          Next;
          Expect(tkLParen, '(');
          argsHead := -1;
          lastArg := -1;
          nArgs := 0;
          while CurTok.Kind <> tkRParen do
          begin
            kwIdx := PyKwArgIndex(procIdx, 0);
            if kwIdx > 0 then slotIdx := kwIdx - 1 else slotIdx := nArgs;
            { THE BRACKET DOOR, DELEGATED. `[...]` at an argument position is a SET to
              the grammar and an open-array / array-of-const LITERAL to the callee, and
              only the PARAMETER can say which. This arm used to ask that question by
              hand; TryParseBracketArgForSlot (pasparser_lval.inc) is the same two arms
              and is now the only place they are written.
              bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
            sBrkArg := TryParseBracketArgForSlot(procIdx, slotIdx);
            if sBrkArg >= 0 then
              CurASTNode := sBrkArg
            else
            begin
              node := TryDelphiBareProcArg;
              if node >= 0 then CurASTNode := node else ParseArgExpr;
            end;
            SetLitCheckArg(CurASTNode, procIdx, slotIdx);
            argSeq := AllocNode(AN_ARG);
            ASTLeft[argSeq] := CurASTNode;
            ASTIVal[argSeq] := kwIdx;
            if argsHead = -1 then
              argsHead := argSeq
            else
              ASTRight[lastArg] := argSeq;
            lastArg := argSeq;
            Inc(nArgs);
            if ProcFlexColumn[procIdx] then ParseFlexColumnTail(lastArg, nArgs);
            if CurTok.Kind = tkComma then
              Next
            else if CurTok.Kind <> tkRParen then
              Error('expected comma or close parenthesis');
          end;
          Expect(tkRParen, ')');
          { __pxxAssert's position argument, synthesised at the `Assert` alias
            site above. Appended HERE because this is where the argument chain
            exists and before the type/overload pass walks it, so the extra
            argument is checked like any other rather than smuggled past.

            `Assert(cond)` MUST GET AN EMPTY MESSAGE FIRST. The parameters are
            (cond, msg, pos) and appending one node to a one-argument call would
            land the position in the MESSAGE slot -- a failure that prints
            ` (f.pas, line 9)` with the message gone, which looks like a
            formatting bug and is an off-by-one in the argument list. }
          if assertPosNode >= 0 then
          begin
            if nArgs = 1 then
            begin
              assertMsgLit := AllocNode(AN_STR_LIT);
              ASTSOffset[assertMsgLit] := 0; ASTSLen[assertMsgLit] := 0;
              ASTTk[assertMsgLit] := Ord(tyString);
              assertArg := AllocNode(AN_ARG);
              ASTLeft[assertArg] := assertMsgLit;
              if argsHead = -1 then argsHead := assertArg
              else ASTRight[lastArg] := assertArg;
              lastArg := assertArg; Inc(nArgs);
            end;
            assertArg := AllocNode(AN_ARG);
            ASTLeft[assertArg] := assertPosNode;
            if argsHead = -1 then argsHead := assertArg
            else ASTRight[lastArg] := assertArg;
            lastArg := assertArg; Inc(nArgs);
          end;
          PyPackStarArgs(procIdx, argsHead, lastArg, nArgs, 0);
          PyBindKwArgs(procIdx, argsHead, lastArg, nArgs);

          currArg := argsHead;
          for i := 0 to nArgs - 1 do
          begin
            exprNode := ASTLeft[currArg];
            argTypes[i] := ArgKindOf(exprNode);
            { `@obj.Method` fills a method-pointer (`of object`, tyRecord) param —
              see the twin site above (bug-pascal-methodref-arg-to-named-of-object-
              param-no-match). }
            { A dyn-array-returning CALL is a dyn-array VALUE, and a dyn-array
              VARIABLE reports its ELEMENT kind here -- an array node carries the
              element type, the array-ness lives on the symbol. The call node
              carries tyPointer (the handle), so `SumI(dy)` and `SumI(MkI)` arrived
              at overload resolution as DIFFERENT types for the same value, and
              only parameters whose element type happens to accept a Pointer (the
              ordinals) matched at all: `array of string`, `array of Boolean` and
              `array of TRec` were "no overload matches: (Pointer)".
              bug-p-a-call-result-is-refused-as-a-const-open-array-argument }
            if (ASTNodeIsCall(exprNode) or (ASTKind[exprNode] = AN_DYN_COPY) or
                (ASTKind[exprNode] = AN_DYN_INSERT)) and
               (NodeDynDepth(exprNode) >= 1) and (NodeDynBaseTk(exprNode) <> tyUnknown) then
              argTypes[i] := NodeDynBaseTk(exprNode);
            if ASTKind[exprNode] = AN_METHODREF then argTypes[i] := tyRecord;
            currArg := ASTRight[currArg];
          end;

          procIdx := MatchCallDelphiProcAddr(name, qUnit, nArgs, argsHead, argTypes);
          { NOTHING NILPY BELONGS BELOW THIS LINE. ParseStatementAST is reached
            only with PyExprMode = False: pyparser.inc has its own statement
            parser (PyParseStatement) and never calls this one -- measured, 20603
            entries on the quick canary and not one of them with PyExprMode True.
            The four arms that used to sit here were guarded by `isNilPy` ("this
            compilation started from a .npy file"), which stays True while a
            NilPy program's PASCAL library units are parsed, so they ran ~1000
            times per compile against Pascal source and acted zero times.
            Deleted 2026-08-31, twin of the expression-loop deletion in
            pasparser_expr.inc; see
            bug-a-the-nilpy-arms-in-the-shared-call-loop-are-dead-and-guarded-by-the-wrong-flag. }
          if procIdx < 0 then
            procIdx := TryFillTrailingDefaults(name, qUnit, nArgs, argsHead, lastArg);
          { Variadic bracket-elision: `f(a, b, c)` where f's last parameter is
            `array of const`. LAST of the fallbacks -- an ordinary overload and
            a defaulted one both win over it, which is how the ticket's "the
            variadic form is a fallback" rule is enforced by placement rather
            than by a rule. TWIN SITE in pasparser_expr.inc; keep them in step.
            feature-writeln-as-library }
          if procIdx < 0 then
            procIdx := TryElideVariadicBrackets(name, qUnit, nArgs, argsHead, lastArg, argTypes);
          if procIdx < 0 then
          begin
            { RECOVERABLE. A call whose arguments do not match any overload is a
              semantic failure over a WELL-FORMED token stream -- the arguments
              and the closing paren are already consumed, so the parser is
              sitting exactly where it would be after a good call and there is
              nothing to resync. Yielding an empty statement discards this one
              call and nothing else, so the next mistake in the file gets
              reported too. FPC reports every bad call in a file; pxx stopped at
              the first, which is item 2 of
              feature-a-error-does-not-halt-so-a-parse-can-be-speculative. }
            ErrorRecover('no overload of ' + name + ' matches these arguments' + OverloadReport);
            Result := AllocNode(AN_BLOCK);
            ASTLeft[Result] := -1;
            Exit;
          end;

          { see the twin in pasparser_expr.inc — one shared resolver now
            (pasparser_name.inc), and it knows about PChar parameters.
            bug-single-char-literal-as-pchar-argument-segfaults }
          CoerceCharLitArgs(procIdx, argsHead);

          currArg := argsHead;
          for i := 0 to nArgs - 1 do
          begin
            exprNode := ASTLeft[currArg];
            if (Procs[procIdx].Params[i].IsRef or Procs[procIdx].Params[i].IsArray) and
               (ASTKind[exprNode] <> AN_VARREC_ARRAY) and (ASTKind[exprNode] <> AN_ARRAY_CTOR) then
            begin
              if PasSourceNow and ByRefArgNeedsLvalue(procIdx, i) then begin exprNode := CastAsPlace(exprNode); ASTLeft[currArg] := exprNode; end;
              if not ((ASTKind[exprNode] = AN_IDENT) or (ASTKind[exprNode] = AN_INDEX) or (ASTKind[exprNode] = AN_FIELD) or
                      (ASTKind[exprNode] = AN_DEREF) or IsVarArgLvalueCast(exprNode) or
                      (ASTKind[exprNode] = AN_METHODREF) or (ASTKind[exprNode] = AN_SLICE)) then
              begin
                { The OVERLOADED-call twin of the check in pasparser_expr.inc,
                  and the reason both now call one predicate: the two copies had
                  already diverged — this one never learned the promo-int arm,
                  so `f(g())` for a promotable-int parameter was accepted at one
                  call site and refused at the other.
                  bug-a-a-non-lvalue-is-refused-as-an-interface-argument }
                if ByRefArgNeedsLvalue(procIdx, i) then
                  Error('by-reference argument must be a variable');
              end;
            end;
            currArg := ASTRight[currArg];
          end;

          node := AllocNode(AN_CALL);
          ASTIVal[node] := procIdx;
          ASTLeft[node] := argsHead;
        end
        else if (si < 0) and (FindProcParenless(name, procIdx, False) >= 0) then
        begin
          { THE SIBLING ARM, and it wore a DIFFERENT DIAGNOSTIC -- this one
            fell through to the arity report below ("wrong number of
            parameters in call to X -- called with none") while the
            expression arm said "undefined variable". Same cause, and a
            grep for either message finds only one of them. See the
            expression arm in pasparser_expr.inc for the mechanism. }
          procIdx := FindProcParenless(name, procIdx, False);
          { Bare paramless call statement. Guarded on `si < 0` (FindSym above): a
            variable in scope with the same name shadows the function, so
            `counter := ...` where a local `counter` collides with a function
            `ClauseCount`/`Counter` must reach the assignment path below, not be
            eaten as a paramless call. Companion to the same guard in ParseFactor
            (bug-impl-prescan-codegen-regression — name resolution, not slots). }
          Next;
          node := AllocNode(AN_CALL);
          ASTIVal[node] := procIdx;
          { ...or every parameter is DEFAULTED, which is paramless at the call
            site: `procedure P(k: Integer = 3)` then `P;`. FPC accepts it, `P()`
            already worked, and so did `b.G` for a METHOD with defaults — the
            member-access route reaches the fill, this one tested ParamCount = 0
            and so never did, dropping the name through to the assignment path
            where it died as "undefined variable (P)". The diagnostic was the
            misleading part: the NAME had resolved, the ARITY had not.

            Testing parameter 0 alone is sufficient because Pascal requires
            defaults to be TRAILING — if the first one has a default, all do.
            bug-p-parenless-call-to-an-all-defaulted-routine-is-an-undefined-variable. }
          if Procs[procIdx].ParamCount > 0 then
          begin
            lastArg := -1;
            FillDefaultArgs(procIdx, 0, node, lastArg);
          end;
          { the twin of the expression site's marker — see ASTCallParenless }
          ASTCallParenless[node] := True;
        end;

        if node = -1 then
        begin
          { Implicit Self.method dispatch for methods called bare inside a class body.
            Guarded on si < 0: a local var (or param) of the same name shadows the
            method, so `child := ...` where `child` is a local must reach the
            assignment path below — not be eaten as a bare implicit-Self method
            call (which consumes only the name, leaving `:=` dangling and, via a
            following `else`, hanging ParseBlockAST). Companion to the same
            local-shadows guard on the paramless-call path above
            (bug-compiler-hang-on-nested-if-in-begin). }
          if (CurSelfClass >= REC_UCLASS_BASE) and (si < 0) and
             { the statement twin of bug-p-a-with-operands-method-loses-to-one-of-the-enclosing-class }
             ((WithStackDepth = 0) or (qUnit <> -1) or not PasSourceNow or not WithScopeTakesName(name)) then
          begin
            smci := SelfMemberCi(name);
            smmii := FindUMethOverloadAhead(smci, name, CountCallArgsAhead);
            { ARITY, WHICH THIS DOOR DID NOT ASK -- the fourth spelling of the
              same call, and the only one that accepted any argument count.

              FindUMethOverloadAhead is a SELECTOR: asked which overload, having
              already been told this IS a method call. With no candidate of the
              right arity it falls through to FindUMethArity, which falls
              through to FindUMeth -- the first name match at ANY arity -- and
              this hand-rolled argument loop then appends whatever it parses
              without consulting the signature. Measured 2026-09-09 against
              fpc 3.2.2, which refuses all four:

                Plain(1.5, 2, 3)   1 param   ->  x=0.0        every arg lost
                Plain(1.5, 2)      1 param   ->  x=0.0
                Two(7, 8, 9)       2 params  ->  a=8 b=9      Self ate the 7
                Two(7)             2 params  ->  a=369098760  UNINITIALISED

              `Self.Plain(1.5, 2, 3)`, `c.Plain(1.5, 2, 3)` and the free
              `Free1(1.5, 2, 3)` are all refused today. This is the arm that
              stays broken, and it is the ordinary bare call inside a class
              body -- the most common method call there is.

              THE VARREC CARVE-OUT IS NOT CAUTION, IT IS A MEASURED
              DEPENDENCY. Variadic bracket-elision (`Desc('a', 1)` against
              `Desc(const a: array of const)`, feature-writeln-as-library)
              passes MORE explicit arguments than the signature has, and it
              reaches this site through exactly the loose fallback being closed
              here. It is a pxx extension: fpc refuses that source too, so an
              arity gate written from fpc's answer alone would have deleted it
              silently. Its own state at this door is separately broken -- the
              elided spelling SEGFAULTS here while the bracketed one works --
              and that is a different defect, left exactly as it is rather than
              converted into a diagnostic by a fix aimed at something else.
              bug-p-a-bare-method-call-inside-its-own-class-ignores-arity }
            smArityBad := (smmii >= 0) and
               (FindUMethArityStrict(smci, name, CountCallArgsAhead) < 0) and
               (not UMethNameCanAbsorbVarRecTail(smci, name));
            if smArityBad then
              ErrorRecover('wrong number of parameters in call to ' + name);
            { `Add.Assign(x);` and `Item(i).n := 5;`: the statement goes on
              with the result, as after a free function above }
            if (smmii >= 0) and (not smArityBad) and Procs[UMthProc_[smmii]].IsFunc and CallThenSelectorHere then
            begin
              Result := ParseCallChainStatement;
              Exit;
            end;
            if smmii >= 0 then
            begin
              EnforceMethVis(smmii, name);
              smpii := UMthProc_[smmii];
              Next; { consume method name }
              smSelfIdx := Procs[CurProc].Params[0].SymIdx;
              smselfArg := AllocNode(AN_ARG);
              valNode := AllocNode(AN_IDENT);
              ASTIVal[valNode] := smSelfIdx;
              ASTTk[valNode] := Ord(tyClass);
              ASTLeft[smselfArg] := valNode;
              if UMthVirSlot[smmii] >= 0 then
              begin
                smcallNode := AllocNode(AN_VIRTUAL_CALL);
                ASTRight[smcallNode] := UMthVirSlot[smmii];
              end
              else
                smcallNode := AllocNode(AN_CALL);
              ASTIVal[smcallNode] := smpii;
              if (smpii >= 0) then
                ASTTk[smcallNode] := Ord(Procs[smpii].RetType)
              else
                ASTTk[smcallNode] := Ord(tyInteger);
              ASTLeft[smcallNode] := smselfArg;
              smLastArg := smselfArg;
              if (CurTok.Kind <> tkLParen) and (not PyExprMode) and
                 (ASTKind[smcallNode] = AN_VIRTUAL_CALL) and ParamsDefaultedFrom(smpii, 1) then
                FillDefaultArgs(smpii, 1, smcallNode, smLastArg);
              if CurTok.Kind = tkLParen then
              begin
                Next;
                smMai := 1;
                { THE FIVE DOORS -- the bracket door, the bare-method-name door,
                  the arity bound, the elided `array of const` tail and empty
                  parens -- all live in ParseSharedCallArgs now, together with
                  the reasoning for each. They were added here one at a time by
                  five sessions while the EXPRESSION copy of this same loop got
                  none of them, which is what the shared routine is for.
                  bug-p-the-bare-self-call-in-expression-position-has-none-of-the-doors }
                ParseSharedCallArgs(smpii, name, smcallNode, smLastArg,
                                    smMai, smArityBad, 1);
              end;
              node := smcallNode;
            end;
          end;
          if node = -1 then
          begin
            { Class typecast as an lvalue statement — TClass(expr).field := val
              (and [i]). Mirrors the read path (AN_CLASS_CAST); the field offset
              resolves against TClass via ResolveNodeRec. Precedes the
              pointer-alias cast below, which would mis-handle a class name. }
            if CaseEqual(name, 'TObject') and (FindUClass(name) < 0) and
               (Tokens[TokPos].Kind = tkLParen) then
            begin
              { `TObject(expr).Free;` — cast to the implicit root as a
                statement (Pascal Script's TPSList.Clear). Retag + the
                builtin Free desugar (no Destroy — the root has none). }
              Next; Expect(tkLParen, '(');
              ParseExpr;
              Expect(tkRParen, ')');
              ASTTk[CurASTNode] := Ord(tyClass);
              if (CurTok.Kind = tkDot) and (TokPos < TokCount) and
                 (Tokens[TokPos].Kind = tkIdent) and
                 TokenCaseEqual(TokPos, 'Free') and
                 (Tokens[TokPos+1].Kind in [tkSemicolon, tkEnd, tkElse]) then
              begin
                Next; Next;   { '.', 'Free' }
                node := GenMakeFreeObjectExpr(CurASTNode, -1);
                Result := node; Exit;
              end
              else
                Error('TObject(...) as a statement supports only .Free');
            end;
            if IsClassType(name) and (Tokens[TokPos].Kind = tkLParen) then
            begin
              smci := FindUClass(name);
              Next; { consume class name }
              Expect(tkLParen, '(');
              ParseExpr;
              Expect(tkRParen, ')');
              valNode := AllocNode(AN_CLASS_CAST);
              ASTLeft[valNode] := CurASTNode;
              ASTIVal[valNode] := smci;
              ASTTk[valNode]   := Ord(tyClass);
              castTk := tyClass;
              { `TClass(expr).Free;` — plain form only, like obj.Free above }
              if (CurTok.Kind = tkDot) and (TokPos < TokCount) and
                 (Tokens[TokPos].Kind = tkIdent) and
                 TokenCaseEqual(TokPos, 'Free') and
                 (Tokens[TokPos+1].Kind in [tkSemicolon, tkEnd, tkElse]) and
                 (FindUMeth(smci, 'Free') < 0) then
              begin
                Next; Next;   { consume '.', 'Free' }
                node := GenMakeFreeObjectExpr(valNode, smci);
                Result := node; Exit;
              end;
              if CurTok.Kind in [tkDot, tkLBrack] then
                valNode := ParseClassRecordSelectors(valNode, REC_UCLASS_BASE + smci, castTk);
              if ASTNodeIsCall(valNode) then
                { TClass(x).Method(args); — a method-call statement, not an assign.
                  AN_INTF_CALL covers the interface form IFoo(List[i]).M(args). }
                node := valNode
              else if CurTok.Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq] then
                node := FinishCompoundAssign(valNode)
              else
              begin
                Expect(tkAssign, ':=');
                ParseExpr;
                node := AllocNode(AN_ASSIGN);
                ASTLeft[node]  := valNode;
                ASTRight[node] := CurASTNode;
              end;
            end;
          end;

          if (node = -1) and (Tokens[TokPos].Kind = tkLParen) and
             ((IsRecordType(name) <> REC_NONE) or (FindTypeAlias(name) >= 0) or
              (BuiltinPtrNameElemTk(name) <> tyUnknown) or
              CaseEqual(name, 'pchar') or CaseEqual(name, 'pansichar') or
              { ...and the wide pair, `PWideChar(p)[i] := c`, which the
                expression parser reads through the same adapter.
                bug-p-pwidechar-of-a-non-string-is-refused-without-the-wide-payload-define }
              IsPWideCharTypeName(name) or
              { ...and a named ARRAY type, `TBytes4(x)[i] := v`: the
                expression parser already reads through that cast, and the
                statement form fell to "undefined variable" (FPC
                entfile.pas:376, `entryreal_bytes(result)[i] := ..`).
                bug-p-a-statement-headed-by-an-array-type-cast-is-undefined }
              ((FindArrayType(name) >= 0) and (FindSym(name) < 0))) then
          begin
            { A cast-headed statement handed WHOLE to the expression parser,
              which already builds this chain correctly -- it is what the right
              side of an assignment uses. The hand-rolled lvalue paths below
              cannot: they resolve every `.name` as a FIELD and end on a hard
              Expect(:=). Same shape as the class-cast path above, which
              delegates its selectors and keeps the node when it comes back a
              call.

              THE ASSIGNMENT CASE IS DELEGATED TOO, which is the merge
              refactor-p-one-lvalue-path-for-statements-and-expressions asks
              for, and the `not StatementIsAssignment` gate is gone.

              StmtCallDepth is raised for BOTH cases, and the target parse is
              exactly what it was invented to wrap. Its declaration in defs.inc
              says so: "Only the statement's own expression is wrapped, never
              the RHS after a trailing `:=`, which is a real value context."
              It has ONE reader in the whole tree -- ParseFactor's no-result
              call check -- so it does not decide anything about how a
              designator parses; it decides whether a VOID call is allowed to
              be the thing that came back. An assignment target needs that
              exemption MORE than a bare call statement does, because a
              property store IS a void setter call: measured, delegating with
              the flag down refused `PTC(raw)^.P := 21` with "TC.SetV is a
              procedure and has no result to use in an expression", on the very
              rows this merge exists to keep working.

              The RHS is parsed after the flag is lowered, so a void call on
              the right of `:=` is still refused.

              Three ways this returns, and the third is why the convention had
              to land first (see the AN_ASSIGN-over-a-call guard at this
              function's single exit):
                - a call, `:=` consumed -> the delegated walk did the store
                - a call, no `:=`       -> a procedure-call statement
                - an lvalue, `:=` here  -> build the AN_ASSIGN over it

              AND THE RECORD-NAME CAST-TARGET ARM IS GONE -- 110 lines that
              rebuilt the in-place value cast, the pointee-tagged deref and the
              suffix walk a second time. It is dead BY GUARD SUBSUMPTION, not by
              reading: its test was `IsRecordType(name) >= REC_UCLASS_BASE`, and
              this one is `IsRecordType(name) <> REC_NONE`, over the same
              `node = -1` and the same tkLParen, so every input that reached it
              is now taken here first. A canary planted inside it never fired --
              through the self-host, the 44-row target differential and the four
              cast tests -- which corroborates the subsumption rather than
              standing in for it.

              THE POINTER-ALIAS ARM BELOW STAYS, AND ITS OWN CANARY IS WHY. It
              fired during self-host, because it is entered on more than
              FindTypeAlias: a BUILT-IN pointer name (EnsureBuiltinPtrAlias) and
              the PChar adapter both have no alias row at the moment this guard
              is tested, so they fall past the delegation and the arm is live.
              The merge is therefore PARTIAL, and the measurement is what says
              so. refactor-p-one-lvalue-path-for-statements-and-expressions }
            Inc(StmtCallDepth);
            ParseExpr;
            Dec(StmtCallDepth);
            node := CurASTNode;
            if CurTok.Kind = tkAssign then
            begin
              Next;
              valNode := node;
              ParseExpr;
              node := AllocNode(AN_ASSIGN);
              ASTLeft[node]  := valNode;
              ASTRight[node] := CurASTNode;
            end
            else if CurTok.Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq] then
              node := FinishCompoundAssign(node)
            else if (not ASTNodeIsCall(node)) and
                    (ASTKind[node] <> AN_IF) and (ASTKind[node] <> AN_BLOCK) and
                    (ASTKind[node] <> AN_SEQ) then   { `PObj(p)^.Free` is an if }
              Error('statement is neither a call nor an assignment');
          end;

          if node = -1 then
          begin
            { A builtin SCALAR type name spelled as an IDENTIFIER -- `Pointer`,
              `PtrUInt`, `Int64`, `AnsiString`, `Double`, `Variant`. Only the
              four names that lex as KEYWORD tokens (Integer, LongWord, Char,
              Boolean) reached the cast-as-lvalue arm, so these were looked up as
              VARIABLES and answered `undefined variable (Pointer)` -- for a line
              whose rvalue twin `a := Pointer(b)` compiles two lines up.

              This is the THIRD time this exact shape has been fixed here one
              name at a time: the C4 fallback immediately below carries the same
              story for builtin POINTER names, and the expression site had it
              before that. Hence one lookup (BuiltinTypeNameTk, the same function
              the expression side uses) rather than a fourth list of names.

              Guarded by `FindSym(name) < 0` so a VARIABLE that happens to be
              named `pointer` still parses as a variable, which is what the
              lookup order everywhere else in this file already promises.
              bug-p-a-cast-as-lvalue-does-not-accept-a-builtin-type-name }
            if (Tokens[TokPos].Kind = tkLParen) and (FindSym(name) < 0) and
               (FindTypeAlias(name) < 0) and (IsRecordType(name) = REC_NONE) and
               (not IsClassType(name)) then
            begin
              castTk := BuiltinTypeNameTk(name);
              if castTk <> tyUnknown then
              begin
                Next;   { the type name }
                node := ParseCastAsLValueStore(castTk);
              end;
            end;
          end;

          { The pointer-alias cast-target arm that stood here is GONE, and with
            it ParseCastTargetSuffix, its last caller. Same subsumption as the
            record-name arm: this one was entered on FindTypeAlias >= 0, on
            EnsureBuiltinPtrAlias minting a row for a BUILT-IN pointer name, or
            on the PChar adapter -- and the delegation above now asks those
            three questions itself (BuiltinPtrNameElemTk is the pure predicate
            EnsureBuiltinPtrAlias is built on, so the guard mints nothing).

            THE FIRST HALF OF THIS MERGE LEFT THIS ARM ALIVE AND A CANARY IS
            WHY: with the guard still asking FindTypeAlias alone, a canary here
            fired during the self-host itself. With the guard widened it is
            silent -- through the self-host, the 44-row target differential and
            a 57-row before/after over the repo's own cast-target fixtures.
            refactor-p-one-lvalue-path-for-statements-and-expressions }
          if node = -1 then
            begin
              if qUnit >= 0 then
                idx := FindSymInUnit(name, qUnit)
              else if (qUnit = -2) and (SystemUnitSym(name) >= 0) then
                idx := SystemUnitSym(name)   { not a local of the name }
              else
                idx := OwnFieldBeatsSym(FindSym(name), name);
              { --auto-locals / {$IMPLICITVARS ON}: a simple assignment to a
                previously-undeclared bare name (`i := 0`) declares a routine-
                local tyAuto var here; the tyAuto-on-assignment block below
                infers its type from the RHS. Gated tight: opt-in only, name
                not a symbol/routine/unit-qualified, and the very next token is
                `:=` (a scalar target) — so `obj.f :=`, `a[i] :=`, a bare read,
                or a call all keep the normal (erroring) path. A read of an
                undeclared name still errors (only assignment creates one). See
                feature-implicit-locals-sloppy-switch. }
              if ImplicitVars and (idx < 0) and (qUnit < 0) and
                 (Tokens[TokPos].Kind = tkAssign) and (FindProc(name) < 0) then
              begin
                idx := AllocVar(name, tyAuto);
                WarnImplicitVar(CurTok.Line, name);
              end;
              { `Free;` WITH NO RECEIVER AT ALL, inside a method — Self.Free,
                and the FIFTH spelling of one concept. The four arms around it
                each recognise a RECEIVER (a bare symbol, an implicit-Self
                field, a TObject cast, a general designator); this one has none
                to recognise, so it fell past every door and out the far side
                as `undefined variable (Free)` — a message about a VARIABLE for
                a call, which is why it reads as unrelated to the other four.
                fcl-passrc pastree.pp:2979 is the live case, inside
                TPasElement.Release.

                Routed through GenMakeFreeObjectExpr and NOT GenMakeFreeObject,
                which is the one substantive difference from the bare-symbol
                arm: GenMakeFreeObject also emits `obj := nil`, and the operand
                here is the hidden Self PARAMETER. That store is not observable
                in valid code — anything reading Self after Free is a
                use-after-free already — but it is a write to a by-value copy
                that the source never asked for and that the Expr form does not
                need. `Self` is a pure designator, so the Expr form materialises
                no temp and the two desugarings are otherwise identical.

                The plain-form restriction and the user-`Free`-wins rule are the
                same as every sibling arm.
                bug-p-a-receiverless-free-inside-a-method-is-an-undefined-variable }
              if (idx < 0) and (qUnit < 0) and (CurProc >= 0) and
                 (CurSelfClass >= REC_UCLASS_BASE) and
                 CaseEqual(name, 'Free') and
                 { `with TFoo.Create do ... Free` frees the operand; it freed Self
                   bug-p-a-free-in-a-with-frees-self }
                 (not (PasSourceNow and WithHasClassOperand)) and
                 (not UClsIsRecord[CurSelfClass - REC_UCLASS_BASE]) and
                 (Tokens[TokPos].Kind in [tkSemicolon, tkEnd, tkElse]) and
                 (FindUMeth(CurSelfClass - REC_UCLASS_BASE, 'Free') < 0) then
              begin
                smci := CurSelfClass - REC_UCLASS_BASE;
                smSelfIdx := Procs[CurProc].Params[0].SymIdx;
                Next;   { consume 'Free' }
                node := GenMakeFreeObjectExpr(GenMakeIdent(smSelfIdx, tyClass), smci);
                Result := node; Exit;
              end;
              { Built-in `obj.Free;` on a class instance with no user `Free` method
                (built-in TObject has none): desugar to nil-guarded Destroy/FreeMem.
                Restricted to the plain `obj.Free;`/`obj.Free end` form so a user
                method named Free, or any suffix/args, falls through to the lvalue
                path below. }
              if (idx >= 0) and (Syms[idx].RecName >= REC_UCLASS_BASE) and
                 (not UClsIsRecord[Syms[idx].RecName - REC_UCLASS_BASE]) and
                 (Tokens[TokPos].Kind = tkDot) and (Tokens[TokPos+1].Kind = tkIdent) and
                 TokenCaseEqual(TokPos+1, 'Free') and
                 (Tokens[TokPos+2].Kind in [tkSemicolon, tkEnd, tkElse]) and
                 (FindUMeth(Syms[idx].RecName - REC_UCLASS_BASE, 'Free') < 0) then
              begin
                Next; Next; Next;   { consume obj, '.', 'Free' }
                node := GenMakeFreeObject(idx);
                Result := node; Exit;
              end;

              { The bare parenless call of a proc-var AS A STATEMENT used to be
                decided HERE, before the lvalue was parsed, and only for a name
                that is a single identifier (`AMethod;` -- fpcunit's
                AssertException invokes the TRunMethod it was handed exactly so).
                It is now decided ONCE for every designator spelling, after the
                lvalue walk, through PasNodeProcSig -- search for
                bug-p-a-parameterless-procedural-value-is-only-callable-bare-as-an-identifier
                below. The identifier-only version is DELETED rather than kept
                alongside: it was the arm the other three spellings were missing,
                not a fast path, and two sites deciding one thing is how `h.nul;`
                stayed broken while `m;` worked.

                The rule it carried is unchanged and still stated at the new
                site: POSITION is the only disambiguator, a procedural value is a
                VALUE nearly everywhere, and the test belongs in the statement
                path rather than in the lvalue walk. }
              { The implicit-Self FIELD twin: `FField.Free;` inside a method,
                FField a class-typed field of the enclosing class (blcksock's
                `FDelayedOptions.Free`). Same plain-form restriction. }
              if (idx < 0) and (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0) and
                 (Tokens[TokPos].Kind = tkDot) and (Tokens[TokPos+1].Kind = tkIdent) and
                 TokenCaseEqual(TokPos+1, 'Free') and
                 (Tokens[TokPos+2].Kind in [tkSemicolon, tkEnd, tkElse]) then
              begin
                smci := CurSelfClass - REC_UCLASS_BASE;
                smmii := FindUField(smci, name);
                if smmii < 0 then
                begin
                  { a read-FIELD property counts too — `FullResult.Free;` with
                    `property FullResult: TStringList read FFullResult`
                    (pop3send.Destroy): resolve the backing field. }
                  smpii := FindUProp(smci, name);
                  if (smpii >= 0) and (UPropReadFLen[smpii] > 0) then
                  begin
                    castFieldName := '';
                    for i := 0 to UPropReadFLen[smpii] - 1 do
                      AppendChar(castFieldName, TokChars[UPropReadFOff[smpii] + i]);
                    smmii := FindUField(smci, castFieldName);
                    if smmii <> FindUField(PropAccessorClass(smci, smpii), castFieldName) then smmii := -1;
                  end;
                end
                else
                  smpii := -1;
                if (smmii >= 0) and (UFldTk[smmii] = Ord(tyClass)) and
                   (UFldRec_[smmii] >= REC_UCLASS_BASE) and
                   (FindUMeth(UFldRec_[smmii] - REC_UCLASS_BASE, 'Free') < 0) then
                begin
                  smSelfIdx := Procs[CurProc].Params[0].SymIdx;
                  castPrevTok := TokPos - 1;   { the field-name token }
                  Next; Next; Next;   { consume field, '.', 'Free' }
                  if (smpii >= 0) and (UPropReadFLen[smpii] > 0) then
                    { property form: the FIELD's own span names the lvalue }
                    node := GenMakeFreeObjectField(smSelfIdx,
                      UPropReadFOff[smpii], UPropReadFLen[smpii],
                      UFldRec_[smmii] - REC_UCLASS_BASE)
                  else
                    node := GenMakeFreeObjectField(smSelfIdx,
                      Tokens[castPrevTok].SOffset, Tokens[castPrevTok].SLen,
                      UFldRec_[smmii] - REC_UCLASS_BASE);
                  Result := node; Exit;
                end;
              end;
              { The NAME resolved to a routine and the ARITY did not — `P1;`
                for `procedure P1(x: Integer)`. Every dispatch above has
                declined (the parenless branch takes only ParamCount = 0 or an
                all-defaulted list), so the statement falls into the assignment
                path and reports `undefined variable (P1)` over a name that is
                right there in scope.

                That misdirection was fixed once already, for the all-defaulted
                case, and that ticket's own note says it exactly: *"the NAME had
                resolved, the ARITY had not"*
                (bug-p-parenless-call-to-an-all-defaulted-routine-is-an-undefined-variable).
                This is the same sentence for the case where there is no default
                to fill — one concept, and only one of its two arms had been
                taught to say what actually went wrong.

                RECOVERABLE, and trivially so: the statement is a single bare
                name followed by its terminator, so discarding it resyncs
                nothing and the next mistake in the file still gets reported.
                feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
              if (idx < 0) and (si < 0) and (procIdx >= 0) and
                 (Tokens[TokPos].Kind in [tkSemicolon, tkEnd, tkElse, tkUntil,
                                          tkExcept, tkFinally, tkEOF]) then
              begin
                ErrorRecover('wrong number of parameters in call to ' + name +
                             ' — called with none');
                Next;
                Result := AllocNode(AN_BLOCK);
                ASTLeft[Result] := -1;
                Exit;
              end;
              Next;
              savedErrCount := ErrCount;
              valNode := ParseLValueAST(idx, TokPos - 2);
              if (ErrCount > savedErrCount) and
                 (not (CurTok.Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq])) then
              begin
                { RECOVERED: a name in this statement did not resolve, so what
                  the stand-in left behind is not a statement — `NoSuchProc;`
                  reached Expect(':=') and died on `unexpected token`, which
                  buries the real diagnostic AND stops the file at the first
                  mistake, the exact thing recovery exists to prevent. Resync to
                  the statement terminator and carry on with the next one; the
                  compile still fails on ErrCount, so nothing is emitted.
                  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
                while not (CurTok.Kind in [tkSemicolon, tkEnd, tkEOF, tkElse, tkUntil]) do Next;
                Result := AllocNode(AN_BLOCK);
                ASTLeft[Result] := -1;
                Exit;
              end;
              valNode := InvokeSuffix(valNode, True);
              if ASTNodeIsCall(valNode) or
                 { with-scoped `Free;` desugars to a nil-guarded IF — a
                   statement, never an lvalue }
                 (ASTKind[valNode] = AN_IF) or
                 { ...and `<computed>.Free;` to `tmp := <computed>;` followed by
                   that IF, so the same desugaring arrives as an AN_SEQ. THIS IS
                   A RECOGNITION DOOR: it enumerates the node kinds a desugaring
                   may hand back in lvalue position, and it has no diagnostic
                   when a new one is missing — the statement parser simply falls
                   through to `Expect(':=')` and reports `expected ':=' before
                   ';'`, a message about assignment for a construct with no
                   assignment in it. That is exactly what materialising the Free
                   receiver produced before this line existed. Neither kind can
                   be a real lvalue, so widening is safe; the cost is that the
                   next desugaring pays the same debugging. }
                 (ASTKind[valNode] = AN_SEQ) or
                 { ...and an INSTANCE-reached constructor used as a value
                   (`R.Create(false)`) desugars to `(call, receiver)`, so the
                   statement spelling `R.Create(false);` -- which is the COMMON
                   one and was correct for as long as the expression was typed
                   Integer -- arrives here as an AN_COMMA. This is the door the
                   paragraph above predicted, hit by the very next desugaring:
                   the ctor arm went in, every value spelling started working,
                   and the STATEMENT spelling regressed to
                   `expected ':=' before ';'`. Guarded now by the fixture's
                   row 1, which is FIRST because the statement form was the one
                   spelling already working and is therefore the row a change
                   here is most likely to break and least likely to be aimed at.

                   Narrow on purpose: a bare `AN_COMMA` is NOT safe to widen to,
                   because the dyn-array materialisations build one too
                   (`(tmp := value, tmp[i])`) and theirs CAN be an assignment
                   target. Those all have an AN_ASSIGN on the left; only the ctor
                   desugaring puts a CALL there. }
                 ((ASTKind[valNode] = AN_COMMA) and (ASTLeft[valNode] >= 0) and
                  ASTNodeIsCall(ASTLeft[valNode])) or
                 { ...and a CONSTRUCTION discarded as a statement.
                   `TMyObject.Create(nil);` with no destination is legal FPC --
                   it constructs and drops the reference, which leaks, and the
                   leak is the programmer's business and not a parse error.
                   BuildMetaclassNew hands back AN_METACLASS_NEW, which is not
                   one of ASTNodeIsCall's five kinds (it is a construction, not
                   a routine call), so this too fell to `Expect(':=')` and was
                   reported as `expected ':=' before ';'`. Second kind added
                   through this door in one change, which is the rate the
                   paragraph above is warning about. Safe by the same test that
                   paragraph states: a construction can never be an assignment
                   TARGET.
                   fpc-testsuite texception10.pp }
                 (ASTKind[valNode] = AN_METACLASS_NEW) then
                node := valNode
              else if CurTok.Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq] then
                { FPC's {$COPERATORS}, always on here }
                node := FinishCompoundAssign(valNode)
              { A PARAMETERLESS procedural value called with no argument list,
                for ANY designator spelling: `h.nul;`, `h.p;`, `a[0];`, and the
                chains that reach one. `m;` on a bare identifier has its own
                arm further up, decided BEFORE the lvalue is parsed; every other
                spelling arrived here with a perfectly good lvalue node in hand
                and no one asking the question, so the statement was read as the
                start of an assignment and reported `expected ':=' before ';'`.
                Asked ONCE, node-keyed, through PasNodeProcSig -- adding a
                second parenless-call site per spelling is what
                normalise-dont-special-case.md says to stop and count instead.

                POSITION is the whole disambiguator and the rule is the one the
                identifier arm states: a procedural value is a VALUE nearly
                everywhere (`q := h.nul`, `Foo(h.nul)`, `Assigned(a[0])`), and a
                CALL only when the entire statement is the designator. So the
                test is on the token that FOLLOWS it, here in the statement path,
                and never inside the lvalue walk -- which runs for expression
                atoms too, where a `;` is just as common.
                bug-p-a-parameterless-procedural-value-is-only-callable-bare-as-an-identifier }
              { ...or every parameter carries a DEFAULT, which is the same
                question one step further out: `c;` on
                `TCb = procedure(n: Integer = 5)` is a complete call under fpc
                and was `expected ':=' before ';'` here. ParamCount = 0 is the
                degenerate case of "nothing left to supply", not a separate
                rule, so the two arms are one condition.
                ParamsDefaultedFrom(sig, 0) is the SAME guard the interface and
                method parenless arms ask -- deliberately, because the bug that
                function was extracted for is exactly this shape: accept the
                short call because a default exists and then supply nothing,
                which compiles clean and segfaults. The fill below is not
                optional and is why the two live in one arm.
                bug-p-a-procedural-types-parameter-cannot-carry-a-default-value }
              else if (PasNodeProcSig(valNode) >= 0) and
                      ((Procs[PasNodeProcSig(valNode)].ParamCount = 0) or
                       ParamsDefaultedFrom(PasNodeProcSig(valNode), 0)) and
                      (CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkUntil,
                                       tkFinally, tkExcept]) then
              begin
                pvSig := PasNodeProcSig(valNode);
                node := AllocNode(AN_CALL_IND);
                ASTLeft[node]  := -1;      { no args yet -- the fill below writes
                                            this slot when there are defaults }
                ASTRight[node] := valNode;
                ASTIVal[node]  := pvSig;
                ASTTk[node]    := Ord(Procs[pvSig].RetType);
                { the method-pointer flag the indirect-call lowering reads: a
                  {Code,Data} pair is tyRecord, a plain procedural value is a
                  bare code pointer.
                  MEASURED, because this line was lost for one build while the
                  arm above was being split: without it `cm;` on a
                  `procedure(n: Integer = 11) of object` printed M-1480588942
                  -- the Data half read as the Code half. A parenless method
                  pointer is the ONLY row of the fixture that can see it, and
                  the ten around it stayed green. }
                if ASTTk[valNode] = Ord(tyRecord) then ASTSLen[node] := 1
                else ASTSLen[node] := 0;
                if Procs[pvSig].ParamCount > 0 then
                begin
                  pvLastArg := -1;
                  FillDefaultArgs(pvSig, 0, node, pvLastArg);
                end;
              end
              { ...and the NEAR MISS, which until now fell through to
                `Expect(':=')` and was reported as `expected ':=' before ';'` --
                a message that tells the programmer they meant an ASSIGNMENT
                when what they wrote was a call missing its arguments. Same
                class as the overload-candidate report that printed a
                parameter's element kind: the diagnostic does not merely fail to
                help, it argues for a different mistake. }
              else if (PasNodeProcSig(valNode) >= 0) and
                      (Procs[PasNodeProcSig(valNode)].ParamCount > 0) and
                      (CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkUntil,
                                       tkFinally, tkExcept]) then
              begin
                ErrorRecover('a bare procedural value is only a CALL when every'
                  + ' parameter can default, and this one takes '
                  + AIntToStr(Procs[PasNodeProcSig(valNode)].ParamCount)
                  + ' -- write the argument list');
                Result := AllocNode(AN_BLOCK);
                ASTLeft[Result] := -1;
                Exit;
              end
              else
              begin
                { CALLING a value that is not callable — `i(3);` where i is an
                  Integer. The lvalue parsed fine and the `(` is still sitting
                  there, so Expect(':=') reported `unexpected token` pointing at
                  a paren, which names neither the mistake nor the culprit, and
                  halted. Say what is wrong and resync past the argument list —
                  the token stream is well-formed, so discarding this one
                  statement lands somewhere real.
                  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
                if CurTok.Kind = tkLParen then
                begin
                  ErrorRecover(name + ' is not a procedure or function, so it '
                               + 'cannot be called');
                  while not (CurTok.Kind in [tkSemicolon, tkEnd, tkEOF, tkElse, tkUntil]) do Next;
                  Result := AllocNode(AN_BLOCK);
                  ASTLeft[Result] := -1;
                  Exit;
                end;
                Expect(tkAssign, ':=');
                { Delphi-mode @-optional procedural value: `p := F` (no `@`) where
                  p is a proc-typed lvalue and F is a bare routine name not being
                  called takes F's address — the one {$mode delphi} behavioural
                  delta. Default/objfpc keep requiring `@F` (F here would be a
                  call). Guarded on a routine name that is NOT a variable and is
                  not followed by `(`; an explicit `@F` (tkAt) takes the normal
                  ParseExpr path. }
                argIdx := -1;
                if (CurTok.Kind = tkIdent) then argIdx := NamedSym(CurTok.SVal);
                { Delphi @-optional METHOD pointer: `p := obj.M` (no `@`) == `@obj.M`,
                  where p is a method-pointer lvalue (`procedure(...) of object`, a
                  16-byte {Code,Data} record, so TypeKind = tyRecord). The LHS is
                  the whole context: it is what makes the RHS a REFERENCE and not
                  a call, exactly as a cast to a method-pointer type is on the
                  other side.

                  ASKED THROUGH THE ONE HELPER, not re-derived here. This site
                  carried its own hand-written copies of the instance-variable and
                  class-name receivers -- two of the four AN_METHODREF
                  construction sites TryParseParenlessMethodRef's own comment says
                  to stop and count rather than add to. They have been folded in,
                  which is what gives this site the two receiver spellings it
                  never had (a BARE name inside the class's own method, and
                  whatever arm is added next) and the call-vs-reference rule it
                  was missing: `t := Self.Handler` on a parameterless
                  `function Handler: TSel` took Handler's ADDRESS, compiled clean
                  and SIGSEGV'd, where FPC calls it. See
                  MethodResultSatisfiesTarget.
                  bug-p-a-parenless-method-reference-handles-two-of-four-receiver-spellings }
                { KEYED ON THE DESTINATION NODE, NOT ON A SYMBOL. Both arms
                  below asked `SymProcSig[idx] >= 0` where idx is the symbol the
                  statement OPENED with, so `r.f := G` asked about `r` and
                  `a[0] := G` asked about `a` -- neither is itself proc-typed,
                  the arm declined, and the bare `G` fell to ParseExpr and was
                  read as a CALL. fpc 3.2.2 -Mdelphi prints 7 for all three
                  spellings; on pin v404 the two non-variable ones compiled and
                  SIGSEGV'd, and since a80cbef31 they are REFUSED, which is
                  louder and still not what fpc does.

                  PasNodeProcSig is the fact, and it already existed in the right
                  file -- its own note says it exists because "is this designator
                  a procedural value?" was answered SPELLING BY SPELLING and only
                  the first spelling was ever taught. This site was one of the
                  ones that had not been. On an AN_IDENT it answers exactly
                  SymProcSig[idx], so the variable spelling is unchanged.
                  bug-p-delphi-mode-binds-a-bare-routine-name-only-for-a-variable-target }
                mrefNode := -1;
                if DelphiMode and (PasNodeProcSig(valNode) >= 0) and
                   (IntToTypeKind(ASTTk[valNode]) = tyRecord) then
                  mrefNode := TryParseParenlessMethodRef;
                if mrefNode >= 0 then
                begin
                  CurASTNode := mrefNode;
                  LastExprTk := tyRecord;
                end
                { …and a free ROUTINE name, read as its ADDRESS -- UNLESS the
                  routine is a parameterless function whose result fits this
                  target, in which case Delphi CALLS it and so do we. That last
                  clause is ProcResultSatisfiesTarget, the free-routine sibling
                  of the MethodResultSatisfiesTarget test the arm above already
                  makes; without it `m := MakeSel` SEGFAULTED and `p := MakePl`
                  silently called the wrong routine. Falling through to ParseExpr
                  gets the call reading for free -- a paramless function used as
                  a value is called there, which is the precedence
                  TryDelphiBareProcArg names for argument position. }
                else if DelphiMode and (PasNodeProcSig(valNode) >= 0) and
                   (CurTok.Kind = tkIdent) and (argIdx < 0) and
                   (FindProc(CurTok.SVal) >= 0) and (Tokens[TokPos].Kind <> tkLParen) and
                   (not ProcResultSatisfiesKind(FindProc(CurTok.SVal),
                                                IntToTypeKind(ASTTk[valNode]),
                                                PasNodeProcSig(valNode))) then
                begin
                  CurASTNode := AllocNode(AN_PROCADDR);
                  ASTIVal[CurASTNode] := FindProc(CurTok.SVal);
                  ASTTk[CurASTNode] := Ord(tyPointer);
                  LastExprTk := tyPointer;
                  Next;   { consume the routine name }
                end
                else
                  ParseExpr;
                if idx >= 0 then
                begin
                  if Syms[idx].TypeKind = tyAuto then
                  begin
                    if ASTKind[CurASTNode] = AN_DEFAULT then
                      Error('cannot infer type from default; specify type explicitly');
                    if (LastExprTk = tyUnknown) or (LastExprTk = tyAuto) then
                      Error('cannot infer type for auto variable');
                    InferSymTypeFromNode(idx, CurASTNode);
                    AllocateSymOffset(idx);
                    ASTTk[valNode] := Ord(Syms[idx].TypeKind);
                  end;
                end;
                if (idx >= 0) and (ASTKind[valNode] = AN_IDENT) then
                  CheckMetaclassAssign(idx, CurASTNode);
                node := AllocNode(AN_ASSIGN);
                ASTLeft[node] := valNode;
                ASTRight[node] := CurASTNode;
              end;
            end;
        end;
      end;
    end;

    tkLParen:
    begin
      { Statement starting with a parenthesised expression: a method/proc call on
        a grouped value, e.g. `(o as T).M;` (the as-inline-call bug), or a write
        through one, e.g. `(p)^ := v`. ParseExpr resolves the member access (incl.
        (as)-cast method dispatch via ParseFactor's grouped postfix); a trailing
        `:=` makes it an assignment, otherwise it is a call whose result is
        discarded. Previously the default branch below skipped to `;`, silently
        dropping the statement. }
      { A STATEMENT, parsed with the expression parser — so ParseFactor's
        no-result-call check has to stand down here, or `(o as T).M;` on a
        `procedure M` becomes an error. The probe case as-inline-call is
        exactly that and caught this. }
      Inc(StmtCallDepth);
      ParseExpr;
      Dec(StmtCallDepth);
      valNode := CurASTNode;
      if CurTok.Kind = tkAssign then
      begin
        Next;
        ParseExpr;
        node := AllocNode(AN_ASSIGN);
        ASTLeft[node] := valNode;
        ASTRight[node] := CurASTNode;
      end
      else if CurTok.Kind in [tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq] then
        node := FinishCompoundAssign(valNode)
      else
        node := valNode;
    end;

    tkSemicolon, tkEnd, tkElse, tkUntil, tkEOF: ;
    else
    begin
      { Check for 'goto label' }
      if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'goto') then
      begin
        Next;
        if CurTok.Kind <> tkIdent then Error('expected label name after goto');
        node := AllocNode(AN_GOTO);
        ASTSOffset[node] := Tokens[TokPos-1].SOffset;
        ASTSLen[node]    := Tokens[TokPos-1].SLen;
        Next;
      end
      else if (CurTok.Kind = tkDefault) and (TokPos < TokCount) and
              (Tokens[TokPos].Kind = tkLParen) then
        { `Default(T);` standing alone as a statement. FPC says "Illegal
          expression"; the catch-all below would SKIP it instead, silently — and
          with it every diagnostic the Default() expression arm raises, which is
          where "a helper type has no value" and the file-type refusals live
          (tdefault13). A value-producing expression as a whole statement does
          nothing by construction, so there is nothing to recover. }
        Error('Default(T) is an expression, not a statement')
      else
      begin
        { NO STATEMENT CAN START WITH THIS TOKEN, and skipping to the `;` in
          silence is how a whole statement disappears with exit 0. `[1];`,
          `^;`, `.Foo;`, `);` and `,;` each compiled clean before this said
          anything -- and the cost is not the garbage program nobody writes,
          it is that this arm is the LANDING SITE for every construct some
          other arm returns from with tokens still pending. `ParamStr(0)[1]`
          is the measured one: the tkArgStr arm builds its node and returns
          with `[` unconsumed, the assignment finishes without it, and this
          loop ate the subscript -- so `cc := ParamStr(0)[1]` stored the low
          byte of the string POINTER, a different wrong char on every run,
          while `WriteLn(ParamStr(0)[1])` refused loudly because an argument
          list has no such catch-all.

          The guard directly below already learned this lesson on one shape:
          its comment says `F1(1) := 3` "built the call, returned, and left
          `:= 3` for the NEXT statement -- where the catch-all `else` just
          above skips to the `;`". That fixed the one construct and left the
          mechanism, which is the second-path-stays-broken shape
          normalise-dont-special-case.md warns about; this is the mechanism.

          Error, not ErrorRecover: this is a SYNTAX failure over a token
          stream that is no longer meaningful, which is the line ErrorRecover's
          own contract draws. The skip below is kept so the halt reports from
          a settled position.
          bug-p-a-statement-that-cannot-start-with-this-token-is-silently-skipped }
        stSpell := CurTok.SVal;
        if (TokPos >= 1) and (TokPos <= TokCount) and (TokSrcLen[TokPos - 1] > 0) then
          stSpell := GetTokenStrFromRaw(TokSrcOff[TokPos - 1], TokSrcLen[TokPos - 1]);
        while not (CurTok.Kind in [tkSemicolon,tkEnd,tkElse,tkUntil,tkEOF]) do Next;
        if stSpell <> '' then
          Error('a statement cannot start with ''' + stSpell + '''')
        else
          Error('a statement cannot start with this token');
      end;
    end;
  end;
  { A CALL is not an assignment TARGET. `F1(1) := 3;` built the call, returned,
    and left `:= 3` for the NEXT statement — where the catch-all `else` just
    above skips to the `;`. So the call RAN and the store VANISHED, silently,
    exit 0. FPC says "Illegal expression". A silently discarded store is the
    worst of the inert cases, because the code reads as if it assigns.

    Placed here, at the single exit, rather than in the branch that happened to
    build this one: `F1(1) := 3` comes out of the plain-call branch, `o.M := 3`
    out of the lvalue branch, and a third spelling would come out of a third
    place. One check on the node actually being returned covers all of them.
    A property or default-property setter never reaches this with an assignment
    still pending — ParseLValueAST consumes its own `:=` and value and returns
    the setter call already complete.
    bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong

    …AND THE ASSIGN MAY ALREADY BE BUILT. The check above sees a call returned
    with `:=` still pending, which is what the plain-call and lvalue branches
    produce. The cast-headed branches instead CONSUME the `:=` themselves and
    hand back an AN_ASSIGN whose left side is the call — so they slipped past
    this and reached IR lowering, where `PTC(raw)^.GetV := 5` answered
    `IR_UNSUPPORTED: frontend could not lower AST node (kind 8) — would
    miscompile`. An internal error for an ordinary user mistake, on the pin too,
    while the same mistake spelled `o.GetV := 5` or `pc^.GetV := 5` got the real
    diagnostic. One construct, three spellings, one of them answering with a
    compiler-internal message: the second-path-stays-broken shape again, and the
    reason the fix belongs at this single exit rather than in the branch. }
  if CallsReturnedRoutine(node) then node := CurASTNode;
  if (node >= 0) and
     (((CurTok.Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq]) and
       ASTNodeIsCall(node)) or
      ((ASTKind[node] = AN_ASSIGN) and (ASTLeft[node] >= 0) and
       ASTNodeIsCall(ASTLeft[node]))) then
  begin
    ErrorRecover('cannot assign to the result of a function call');
    while not (CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkUntil, tkEOF]) do Next;
    node := AllocNode(AN_BLOCK);
    ASTLeft[node] := -1;
  end;
  Result := node;
end;

procedure ParseStatement;
var node: Integer;
begin
  node := ParseStatementAST;
  CompileAST(node);
  ASTNodeCount := ASTArenaFloor;
end;

{ The MAIN PROGRAM BODY (its only caller), so the globals' management
  operators are woven in here the way a routine's locals are in
  ParseSubroutine. }
procedure ParseBlock;
var node: Integer;
begin
  node := WrapEspUnhandledReport(WrapMainBodyManagementOps(ParseBlockAST));
  CompileAST(node);
  ASTNodeCount := ASTArenaFloor;
end;
