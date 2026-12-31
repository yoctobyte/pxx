{ GNU vector types, __attribute__ ((vector_size (N))): a vector is a record of
  one array member `v` of its N / sizeof (element) elements, N bytes and
  N-aligned. Copies, initializers, members and sizeof are the record's. An
  operator is lowered element by element: each operand evaluated once into a
  temporary, the result a compound literal. A vector of at most 8 bytes has a
  second member `s`, the integer over the same bytes, for casts to and from an
  integer of its size. On x86-64 a vector is passed and returned in an SSE
  register as gcc does (ABISysVWalkRec); not modelled elsewhere.
  feature-c-gnu-vector-types }

function CIsVecNode(e: Integer): Boolean;
begin
  Result := (CVecN > 0) and (e >= 0) and (IntToTypeKind(ASTTk[e]) = tyRecord) and
            (CVecFind(ResolveNodeRec(e)) >= 0);
  { an array of vectors is a pointer operand }
  if Result and CNodeDecaysToPointer(e) then Result := False;
end;

{ the vector of `bytes` bytes of tk elements }
function CVecRecOf(tk: TTypeKind; bytes: Integer): Integer;
var i, ci, es: Integer; stk: TTypeKind;
begin
  for i := 0 to CVecN - 1 do
    if (CVecTk[i] = Ord(tk)) and (CVecBytes[i] = bytes) then begin Result := CVecRec[i]; Exit; end;
  if not (TypeIsFloat(tk) or IsIntTypeKind(tk) or (tk = tyChar)) or (tk = tyExtended) or (tk = tyBool8) or (tk = tyBoolean) then
    Error('C: vector_size on a type that is no integer, float or double');
  es := TypeSlotSize(tk);
  if (bytes < es) or (bytes mod es <> 0) then
    Error('C: vector_size (' + AIntToStr(bytes) + ') is not a multiple of the element size');
  ci := AddUClass(TokCharsAppend('__pxx_vector'), 12);
  UClsIsRecord[ci] := True;
  UClsCaseSensFields[ci] := True;
  UClsBodySeen[ci] := True;
  UClsLayoutDropped[ci] := False;
  AddUField(ci, TokCharsAppend('v'), 1, 0, Ord(tk), REC_NONE);
  UFldIsArray[UFldCount - 1] := True;
  UFldArrLen[UFldCount - 1] := bytes div es;
  if bytes <= 8 then
  begin
    case bytes of
      1: stk := tyInt8;
      2: stk := tyInt16;
      4: stk := tyInt32;
    else stk := tyInt64;
    end;
    AddUField(ci, TokCharsAppend('s'), 1, 0, Ord(stk), REC_NONE);
  end;
  UClsSize_[ci] := bytes;
  UClsAlign[ci] := bytes;
  if (TargetArch = TARGET_ARM32) and (bytes > 8) then UClsAlign[ci] := 8;   { AAPCS32: never more }
  Result := REC_UCLASS_BASE + ci;
  if CVecN >= Length(CVecRec) then
  begin
    SetLength(CVecRec, CVecN + 16); SetLength(CVecTk, CVecN + 16); SetLength(CVecBytes, CVecN + 16);
  end;
  CVecRec[CVecN] := Result; CVecTk[CVecN] := Ord(tk); CVecBytes[CVecN] := bytes;
  Inc(CVecN);
end;

function CVecElemTk(rec: Integer): TTypeKind;
begin
  Result := IntToTypeKind(CVecTk[CVecFind(rec)]);
end;

function CVecCount(rec: Integer): Integer;
begin
  Result := CVecBytes[CVecFind(rec)] div TypeSlotSize(CVecElemTk(rec));
end;

{ member k (0 the elements, 1 the integer) of vector expression e }
function CVecMember(e, rec, k: Integer): Integer;
var fi: Integer;
begin
  fi := UClsFBase[rec - REC_UCLASS_BASE] + k;
  Result := AllocNode(AN_FIELD);
  ASTLeft[Result] := e;
  ASTSOffset[Result] := UFldNOff[fi]; ASTSLen[Result] := UFldNLen[fi];
  ASTTk[Result] := UFldTk[fi];
end;

function CVecElem(e, rec, idx: Integer): Integer;
begin
  Result := AllocNode(AN_INDEX);
  ASTLeft[Result] := CVecMember(e, rec, 0);
  ASTRight[Result] := idx;
  ASTTk[Result] := Ord(CVecElemTk(rec));
end;

function CVecIntLit(v: Int64): Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := v; ASTTk[Result] := Ord(tyInteger);
end;

function CVecVar(rec: Integer): Integer;
var saved: Integer;
begin
  saved := LastTypeRecId;
  LastTypeRecId := rec;
  Result := AllocVar('', tyRecord);
  LastTypeRecId := saved;
  if Result >= Length(CVecTmpStamp) then
  begin
    saved := Length(CVecTmpStamp);
    SetLength(CVecTmpStamp, Result + 1024);
    while saved < Length(CVecTmpStamp) do begin CVecTmpStamp[saved] := 0; Inc(saved); end;
  end;
  CVecTmpStamp[Result] := CurProc + 1;
end;

{ target := e, appended to seq }
procedure CVecStore(var seq: Integer; target, e: Integer);
var asn: Integer;
begin
  asn := AllocNode(AN_ASSIGN);
  ASTLeft[asn] := target; ASTRight[asn] := e; ASTTk[asn] := ASTTk[target];
  CSeqAppend(seq, asn);
end;

{ vector e in a new local }
function CVecTemp(var seq: Integer; e: Integer): Integer;
begin
  Result := CVecVar(ResolveNodeRec(e));
  CVecStore(seq, CVarRef(Result, tyRecord), e);
end;

{ the value of local sym after the statements of seq }
function CVecValue(seq, sym: Integer): Integer;
begin
  Result := AllocNode(AN_COMPOUND_LITERAL);
  ASTIVal[Result] := sym; ASTLeft[Result] := seq; ASTTk[Result] := Ord(tyRecord);
end;

{ an operand of an element-wise operation: a vector local, or a scalar one
  (rec REC_NONE) that stands for every element }
function CVecOperand(sym, rec: Integer; tk: TTypeKind; idx: Integer): Integer;
begin
  if rec = REC_NONE then Result := CVarRef(sym, tk)
  else Result := CVecElem(CVarRef(sym, tyRecord), rec, idx);
end;

const
  cvBinop = 0; cvCompare = 1; cvNeg = 2; cvNot = 3; cvConvert = 4; cvShuffle = 5; cvShuffle2 = 6; cvSelect = 7;

{ a new vector of record rec, each element made by `kind` from the same
  element of l and r (m: the shuffle mask); a loop above 8 elements }
function CVecEach(kind, cTok, rec: Integer; var seq: Integer; l, lrec, r, rrec, m, mrec: Integer; tk: TTypeKind): Integer;
var sym, n, i, isym, loop, body, w: Integer; etk: TTypeKind;

  function Idx: Integer;
  begin
    if isym >= 0 then Idx := CVarRef(isym, tyInteger) else Idx := CVecIntLit(i);
  end;

  function MaskAt(lim: Integer): Integer;
  begin
    MaskAt := CConvertAsIfAssigned(tyInteger,
      CMakeBinop(Ord(tkAmp), CVecElem(CVarRef(m, tyRecord), mrec, Idx), CVecIntLit(lim)));
  end;

  procedure One(var sq: Integer);
  var e, a: Integer;
  begin
    a := -1; e := -1;
    if kind < cvShuffle then a := CVecOperand(l, lrec, tk, Idx);
    case kind of
      cvBinop: e := CMakeBinop(cTok, a, CVecOperand(r, rrec, tk, Idx));
      cvCompare: e := CTern(CMakeBinop(cTok, a, CVecOperand(r, rrec, tk, Idx)), Ord(tyInteger), CVecIntLit(-1), CVecIntLit(0));
      cvNeg:
      begin
        a := CPromoteChar(a);
        e := AllocNode(AN_NEG); ASTLeft[e] := a;
        ASTTk[e] := Ord(CIntegerPromoteTk(IntToTypeKind(ASTTk[a])));
      end;
      cvNot: e := CMakeBinop(Ord(tkXor), a, CVecIntLit(-1));
      cvConvert: e := a;
      cvSelect: e := CTern(CMakeBinop(Ord(tkNeq), CVecElem(CVarRef(m, tyRecord), mrec, Idx), CVecIntLit(0)), Ord(etk),
                           CVecOperand(l, lrec, tk, Idx), CVecOperand(r, rrec, tk, Idx));
      cvShuffle: e := CVecElem(CVarRef(l, tyRecord), lrec, MaskAt(n - 1));
      cvShuffle2: e := CTern(CMakeBinop(Ord(tkLt), MaskAt(2 * n - 1), CVecIntLit(n)), Ord(etk),
                             CVecElem(CVarRef(l, tyRecord), lrec, MaskAt(n - 1)),
                             CVecElem(CVarRef(r, tyRecord), rrec, MaskAt(n - 1)));
    end;
    CVecStore(sq, CVecElem(CVarRef(sym, tyRecord), rec, Idx), CConvertAsIfAssigned(etk, e));
  end;

begin
  sym := CVecVar(rec);
  etk := CVecElemTk(rec);
  n := CVecCount(rec);
  isym := -1;
  i := 0;
  if n <= 8 then
    while i < n do begin One(seq); Inc(i); end
  else
  begin
    isym := AllocVar('', tyInteger);
    CVecStore(seq, CVarRef(isym, tyInteger), CVecIntLit(0));
    body := -1;
    One(body);
    CVecStore(body, CVarRef(isym, tyInteger), CMakeBinop(Ord(tkPlus), CVarRef(isym, tyInteger), CVecIntLit(1)));
    w := AllocNode(AN_BLOCK); ASTLeft[w] := body;
    loop := AllocNode(AN_WHILE);
    ASTLeft[loop] := CMakeBinop(Ord(tkLt), CVarRef(isym, tyInteger), CVecIntLit(n));
    ASTRight[loop] := w;
    CSeqAppend(seq, loop);
  end;
  Result := CVecValue(seq, sym);
end;

function CVecSignedOf(tk: TTypeKind): TTypeKind;
begin
  case TypeSlotSize(tk) of
    1: Result := tyInt8;
    2: Result := tyInt16;
    4: Result := tyInt32;
  else Result := tyInt64;
  end;
end;

{ ---- operators as SSE2 instructions ---- }

{ operation ops of vector locals x and y (-1: none) in a new local of rec }
function CVecOp(var seq: Integer; rec, ops, x, y: Integer): Integer;
var i, k, s, arg, m: Integer;
begin
  Result := CVecVar(rec);
  m := AllocNode(AN_BLOCK_MEM);
  ASTIVal[m] := VEC_OP_FLAG or ops; ASTTk[m] := Ord(tyPointer);
  arg := -1;
  for i := 2 downto 0 do
  begin
    s := y;
    if i = 1 then s := x else if i = 0 then s := Result;
    if s < 0 then Continue;
    k := AllocNode(AN_ARG);
    ASTLeft[k] := CVarRef(s, tyRecord); ASTRight[k] := arg;
    arg := k;
  end;
  ASTLeft[m] := arg;
  CSeqAppend(seq, m);
end;

{ can operators on record rec be instructions here? }
function CVecHasOps(rec: Integer): Boolean;
begin
  Result := (TargetArch = TARGET_X86_64) and not CGccGeneralRegs and (CurProc >= 0) and
            (CVecBytes[CVecFind(rec)] = 16);
end;

{ vector operand e as a local: the one a new value is in already, or a copy }
function CVecOperandSym(var seq: Integer; e: Integer): Integer;
begin
  if (ASTKind[e] = AN_COMPOUND_LITERAL) and (ASTLeft[e] >= 0) and (ASTKind[ASTLeft[e]] = AN_SEQ) and
     not Syms[ASTIVal[e]].IsArray then
  begin
    CSeqAppend(seq, ASTLeft[e]);
    Result := Integer(ASTIVal[e]);
  end
  else Result := CVecTemp(seq, e);
end;

{ x cTok y for vector locals of rec, the answer in a new local of res; -1:
  no short instruction sequence, element by element then }
function CVecFastBinop(cTok, rec, res: Integer; var seq: Integer; x, y: Integer): Integer;
var tk: TTypeKind; sz, op, t, a, b: Integer; uns, flip: Boolean;
begin
  Result := -1;
  tk := CVecElemTk(rec);
  sz := TypeSlotSize(tk);
  if TypeIsFloat(tk) then
  begin
    op := 0; flip := False; t := -1;
    if cTok = Ord(tkPlus) then op := $58
    else if cTok = Ord(tkMinus) then op := $5C
    else if cTok = Ord(tkStar) then op := $59
    else if cTok = Ord(tkSlash) then op := $5E
    else if cTok = Ord(tkEq) then t := 0
    else if cTok = Ord(tkNeq) then t := 4
    else if cTok = Ord(tkLt) then t := 1
    else if cTok = Ord(tkLe) then t := 2
    else if cTok = Ord(tkGt) then begin t := 1; flip := True; end
    else if cTok = Ord(tkGe) then begin t := 2; flip := True; end
    else Exit;
    if sz = 4 then op := op or $300 else if sz <> 8 then Exit;     { ..ps has no prefix, ..pd 66 }
    if t >= 0 then op := op or $C2 or VEC_OP_BINIMM or (t shl 16);
    if flip then Result := CVecOp(seq, res, op, y, x) else Result := CVecOp(seq, res, op, x, y);
    Exit;
  end;
  if not IsIntTypeKind(tk) then Exit;
  if cTok = Ord(tkAmp) then begin Result := CVecOp(seq, res, $DB, x, y); Exit; end;
  if cTok = Ord(tkPipe) then begin Result := CVecOp(seq, res, $EB, x, y); Exit; end;
  if cTok = Ord(tkXor) then begin Result := CVecOp(seq, res, $EF, x, y); Exit; end;
  if cTok = Ord(tkPlus) then
  begin
    case sz of 1: op := $FC; 2: op := $FD; 4: op := $FE; else op := $D4; end;
    Result := CVecOp(seq, res, op, x, y);
    Exit;
  end;
  if cTok = Ord(tkMinus) then
  begin
    case sz of 1: op := $F8; 2: op := $F9; 4: op := $FA; else op := $FB; end;
    Result := CVecOp(seq, res, op, x, y);
    Exit;
  end;
  if cTok = Ord(tkStar) then
  begin
    if sz = 2 then Result := CVecOp(seq, res, $D5, x, y)
    else if sz = 4 then
    begin
      { pmuludq multiplies elements 0 and 2; 1 and 3 are shifted there }
      t := CVecOp(seq, rec, $F4, x, y);
      a := CVecOp(seq, rec, $73 or VEC_OP_SHIFT or (32 shl 16) or (2 shl 24), x, -1);
      b := CVecOp(seq, rec, $73 or VEC_OP_SHIFT or (32 shl 16) or (2 shl 24), y, -1);
      a := CVecOp(seq, rec, $F4, a, b);
      t := CVecOp(seq, rec, $70 or VEC_OP_UN or ($08 shl 16), t, -1);
      a := CVecOp(seq, rec, $70 or VEC_OP_UN or ($08 shl 16), a, -1);
      Result := CVecOp(seq, res, $62, t, a);
    end;
    Exit;
  end;
  if (sz > 4) or not (cTok in [Ord(tkEq), Ord(tkNeq), Ord(tkLt), Ord(tkLe), Ord(tkGt), Ord(tkGe)]) then Exit;
  uns := not IsSignedOrdKind(tk);
  if cTok in [Ord(tkEq), Ord(tkNeq)] then
  begin
    Result := CVecOp(seq, res, $74 + sz div 2, x, y);
    flip := cTok = Ord(tkNeq);
  end
  else
  begin
    { x > y, or y > x; the others are their complements }
    if cTok in [Ord(tkLt), Ord(tkGe)] then begin a := y; b := x; end else begin a := x; b := y; end;
    flip := cTok in [Ord(tkLe), Ord(tkGe)];
    if uns and (sz <= 2) then
    begin
      { a <= b is a -sat b = 0 }
      t := CVecOp(seq, rec, $D8 + sz - 1, a, b);
      Result := CVecOp(seq, res, $74 + sz div 2, t, CVecOp(seq, rec, $EF, t, t));
      flip := not flip;
    end
    else
    begin
      if uns then
      begin
        { with the top bits turned over the signed order is the unsigned one }
        t := CVecOp(seq, rec, $72 or VEC_OP_SHIFT or (31 shl 16) or (6 shl 24), CVecOp(seq, rec, $76, x, x), -1);
        a := CVecOp(seq, rec, $EF, a, t);
        b := CVecOp(seq, rec, $EF, b, t);
      end;
      Result := CVecOp(seq, res, $64 + sz div 2, a, b);
    end;
  end;
  if flip then Result := CVecOp(seq, res, $EF, Result, CVecOp(seq, res, $76, x, x));
end;

{ x shifted by the constant n; -1: no instruction does it }
function CVecFastShift(cTok, rec: Integer; var seq: Integer; x: Integer; n: Int64): Integer;
var tk: TTypeKind; sz, ext: Integer;
begin
  Result := -1;
  tk := CVecElemTk(rec);
  sz := TypeSlotSize(tk);
  if not IsIntTypeKind(tk) or (sz < 2) or (n < 0) or (n >= sz * 8) then Exit;
  ext := 6;
  if cTok = Ord(tkShr) then
    if IsSignedOrdKind(tk) then ext := 4 else ext := 2;
  if (ext = 4) and (sz = 8) then Exit;
  Result := CVecOp(seq, rec, ($70 + sz div 4 + 1) or VEC_OP_SHIFT or (Integer(n) shl 16) or (ext shl 24), x, -1);
end;

function CVecBinop(cTok, l, r: Integer): Integer;
var seq, rec, lrec, rrec, ls, rs, kind, res, fast: Integer; tk: TTypeKind; imm: Int64;
begin
  lrec := REC_NONE; rrec := REC_NONE;
  if CIsVecNode(l) then lrec := ResolveNodeRec(l) else CRefuseRecordOperand(l, 'a vector operator');
  if CIsVecNode(r) then rrec := ResolveNodeRec(r) else CRefuseRecordOperand(r, 'a vector operator');
  if lrec <> REC_NONE then rec := lrec else rec := rrec;
  if (lrec <> REC_NONE) and (rrec <> REC_NONE) and
     ((CVecCount(lrec) <> CVecCount(rrec)) or
      (TypeSlotSize(CVecElemTk(lrec)) <> TypeSlotSize(CVecElemTk(rrec))) or
      (TypeIsFloat(CVecElemTk(lrec)) <> TypeIsFloat(CVecElemTk(rrec)))) then
    Error('C: the operands of a vector operator have different vector types');
  tk := CVecElemTk(rec);
  if TypeIsFloat(tk) and (cTok in [Ord(tkMod), Ord(tkAmp), Ord(tkPipe), Ord(tkXor), Ord(tkShl), Ord(tkShr)]) then
    Error('C: this operator needs a vector of integers');
  seq := -1;
  fast := -1;
  if (lrec <> REC_NONE) and (rrec = REC_NONE) and (cTok in [Ord(tkShl), Ord(tkShr)]) and CVecHasOps(rec) and
     (ASTKind[r] = AN_INT_LIT) and ASTConstIntValue(r, imm, 0) then
  begin
    ls := CVecOperandSym(seq, l);
    fast := CVecFastShift(cTok, rec, seq, ls, imm);
    if fast >= 0 then begin Result := CVecValue(seq, fast); Exit; end;
  end
  else if lrec <> REC_NONE then ls := CVecOperandSym(seq, l) else ls := CTempOf(seq, tk, l);
  if rrec <> REC_NONE then rs := CVecOperandSym(seq, r) else rs := CTempOf(seq, tk, r);
  kind := cvBinop; res := rec;
  if cTok in [Ord(tkEq), Ord(tkNeq), Ord(tkLt), Ord(tkLe), Ord(tkGt), Ord(tkGe)] then
  begin
    kind := cvCompare;
    res := CVecRecOf(CVecSignedOf(tk), CVecBytes[CVecFind(rec)]);
  end;
  if (lrec <> REC_NONE) and (rrec <> REC_NONE) and CVecHasOps(rec) then
  begin
    fast := CVecFastBinop(cTok, rec, res, seq, ls, rs);
    if fast >= 0 then begin Result := CVecValue(seq, fast); Exit; end;
  end;
  Result := CVecEach(kind, cTok, res, seq, ls, lrec, rs, rrec, -1, REC_NONE, tk);
end;

{ unary - and ~ }
function CVecUnary(kind, e: Integer): Integer;
var seq, rec, s: Integer;
begin
  rec := ResolveNodeRec(e);
  if (kind = cvNot) and TypeIsFloat(CVecElemTk(rec)) then Error('C: ~ needs a vector of integers');
  seq := -1;
  s := CVecOperandSym(seq, e);
  if CVecHasOps(rec) and IsIntTypeKind(CVecElemTk(rec)) then
  begin
    if kind = cvNot then s := CVecOp(seq, rec, $EF, s, CVecOp(seq, rec, $76, s, s))
    else s := CVecFastBinop(Ord(tkMinus), rec, rec, seq, CVecOp(seq, rec, $EF, s, s), s);
    Result := CVecValue(seq, s);
    Exit;
  end;
  Result := CVecEach(kind, 0, rec, seq, s, rec, -1, REC_NONE, -1, REC_NONE, CVecElemTk(rec));
end;

{ ++ and -- }
function CVecIncDec(lv: Integer; isInc, isPre: Boolean): Integer;
var seq, old, op: Integer;
begin
  seq := -1;
  if isInc then op := Ord(tkPlus) else op := Ord(tkMinus);
  old := CVecTemp(seq, lv);
  CVecStore(seq, lv, CVecBinop(op, CVarRef(old, tyRecord), CVecIntLit(1)));
  if isPre then CVecStore(seq, CVarRef(old, tyRecord), lv);
  Result := CVecValue(seq, old);
end;

{ e, a vector or an integer, as vector rec of the same size: the same bytes }
function CVecFrom(rec, e: Integer): Integer;
var seq, sym, bytes: Integer; stk: TTypeKind;
begin
  bytes := CVecBytes[CVecFind(rec)];
  if CIsVecNode(e) then
  begin
    if ResolveNodeRec(e) = rec then begin Result := e; Exit; end;
    if CVecBytes[CVecFind(ResolveNodeRec(e))] <> bytes then Error('C: a cast between vectors of different sizes');
  end
  else
  begin
    CRefuseRecordOperand(e, 'a cast to a vector type');
    if (not IsIntTypeKind(IntToTypeKind(ASTTk[e]))) or (TypeSlotSize(IntToTypeKind(ASTTk[e])) <> bytes) or (bytes > 8) then
      Error('C: a cast to a vector type needs a vector or an integer of its size');
  end;
  seq := -1;
  sym := CVecVar(rec);
  if CIsVecNode(e) then CVecStore(seq, CVarRef(sym, tyRecord), e)
  else
  begin
    stk := IntToTypeKind(UFldTk[UClsFBase[rec - REC_UCLASS_BASE] + 1]);
    CVecStore(seq, CVecMember(CVarRef(sym, tyRecord), rec, 1), CConvertAsIfAssigned(stk, e));
  end;
  Result := CVecValue(seq, sym);
end;

{ vector e as an integer of its size }
function CVecToInt(tk: TTypeKind; e: Integer): Integer;
var seq, rec, sym, t: Integer;
begin
  rec := ResolveNodeRec(e);
  if (not IsIntTypeKind(tk)) or (CVecBytes[CVecFind(rec)] > 8) or (TypeSlotSize(tk) <> CVecBytes[CVecFind(rec)]) then
    Error('C: a vector converts to an integer of its own size only');
  seq := -1;
  sym := CVecTemp(seq, e);
  t := AllocNode(AN_COMMA);
  ASTLeft[t] := CVecValue(seq, sym);
  ASTRight[t] := CConvertAsIfAssigned(tk, CVecMember(CVarRef(sym, tyRecord), rec, 1));
  ASTTk[t] := Ord(tk);
  Result := t;
end;

{ crtl's SSE2/SSSE3 intrinsics that are one instruction: name (without
  `_mm_`), form letter and opcode. b: a OP b; r: b OP a; u: OP a;
  i: a shuffle by an immediate; s: a shift by one (its opcode extension and
  opcode); p: OP (a, b, immediate). n: OP a, map 0F with no immediate;
  d: a OP a (a scalar one that keeps a's upper lanes); q: a compare, its
  predicate the fourth digit, and w the same with the operands swapped.
  $1xx is the F2 prefix, $2xx F3, $3xx none, $4xx the 0F38 map, $8xx 0F3A.
  Built from several of those (CVecIntrinsic's second half): x: a's result in
  a general register (w: 64 bits); y: the same with an immediate; k: ptest and
  its setcc; c: the low lanes compared; v: a vector of scalars (1: of what a
  pointer points to); g: the low lane stored; h: a with its low lane a
  converted integer; j: a with one lane replaced; o: blendv }
const
  CVecIntrinsics: AnsiString =
    ' add_epi8=b0FC add_epi16=b0FD add_epi32=b0FE add_epi64=b0D4 adds_epi8=b0EC adds_epi16=b0ED adds_epu8=b0DC' +
    ' adds_epu16=b0DD sub_epi8=b0F8 sub_epi16=b0F9 sub_epi32=b0FA sub_epi64=b0FB subs_epi8=b0E8 subs_epi16=b0E9' +
    ' subs_epu8=b0D8 subs_epu16=b0D9 mullo_epi16=b0D5 mulhi_epi16=b0E5 mulhi_epu16=b0E4 mul_epu32=b0F4' +
    ' madd_epi16=b0F5 sad_epu8=b0F6 avg_epu8=b0E0 avg_epu16=b0E3 min_epu8=b0DA max_epu8=b0DE min_epi16=b0EA' +
    ' max_epi16=b0EE packs_epi16=b063 packs_epi32=b06B packus_epi16=b067 unpacklo_epi8=b060 unpacklo_epi16=b061' +
    ' unpacklo_epi32=b062 unpacklo_epi64=b06C unpackhi_epi8=b068 unpackhi_epi16=b069 unpackhi_epi32=b06A' +
    ' unpackhi_epi64=b06D cmpeq_epi8=b074 cmpeq_epi16=b075 cmpeq_epi32=b076 cmpgt_epi8=b064 cmpgt_epi16=b065' +
    ' cmpgt_epi32=b066 cmplt_epi8=r064 cmplt_epi16=r065 cmplt_epi32=r066 and_si128=b0DB andnot_si128=b0DF' +
    ' or_si128=b0EB xor_si128=b0EF' +
    ' shuffle_epi8=b400 maddubs_epi16=b404 mulhrs_epi16=b40B hadd_epi16=b401 hadd_epi32=b402 abs_epi8=u41C' +
    ' abs_epi16=u41D abs_epi32=u41E alignr_epi8=p80F' +
    ' shuffle_epi32=i070 shufflelo_epi16=i170 shufflehi_epi16=i270' +
    ' srli_epi16=s271 srli_epi32=s272 srli_epi64=s273 srai_epi16=s471 srai_epi32=s472 slli_epi16=s671' +
    ' slli_epi32=s672 slli_epi64=s673 srli_si128=s373 slli_si128=s773' +
    ' setzero_si128=z0EF load_si128=l000 loadu_si128=l000 store_si128=t000 storeu_si128=t000' +
    ' cvtsi32_si128=m000 cvtsi64_si128=m200' +
    ' add_ps=b358 add_ss=b258 add_pd=b058 add_sd=b158 sub_ps=b35C sub_ss=b25C sub_pd=b05C sub_sd=b15C' +
    ' mul_ps=b359 mul_ss=b259 mul_pd=b059 mul_sd=b159 div_ps=b35E div_ss=b25E div_pd=b05E div_sd=b15E' +
    ' min_ps=b35D min_ss=b25D min_pd=b05D min_sd=b15D max_ps=b35F max_ss=b25F max_pd=b05F max_sd=b15F' +
    ' and_ps=b354 and_pd=b054 andnot_ps=b355 andnot_pd=b055 or_ps=b356 or_pd=b056 xor_ps=b357 xor_pd=b057' +
    ' unpacklo_ps=b314 unpacklo_pd=b014 unpackhi_ps=b315 unpackhi_pd=b015 cmpeq_ps=q3C20 cmpeq_ss=q2C20' +
    ' cmpeq_pd=q0C20 cmpeq_sd=q1C20 cmplt_ps=q3C21 cmplt_ss=q2C21 cmplt_pd=q0C21 cmplt_sd=q1C21 cmple_ps=q3C22' +
    ' cmple_ss=q2C22 cmple_pd=q0C22 cmple_sd=q1C22 cmpunord_ps=q3C23 cmpunord_ss=q2C23 cmpunord_pd=q0C23' +
    ' cmpunord_sd=q1C23 cmpneq_ps=q3C24 cmpneq_ss=q2C24 cmpneq_pd=q0C24 cmpneq_sd=q1C24 cmpnlt_ps=q3C25' +
    ' cmpnlt_ss=q2C25 cmpnlt_pd=q0C25 cmpnlt_sd=q1C25 cmpnle_ps=q3C26 cmpnle_ss=q2C26 cmpnle_pd=q0C26' +
    ' cmpnle_sd=q1C26 cmpord_ps=q3C27 cmpord_ss=q2C27 cmpord_pd=q0C27 cmpord_sd=q1C27 cmpgt_ps=w3C21' +
    ' cmpgt_pd=w0C21 cmpge_ps=w3C22 cmpge_pd=w0C22 cmpngt_ps=w3C25 cmpngt_pd=w0C25 cmpnge_ps=w3C26' +
    ' cmpnge_pd=w0C26 sqrt_ps=n351 sqrt_pd=n051 sqrt_ss=d251 sqrt_sd=b151 rcp_ps=n353 rcp_ss=d253' +
    ' rsqrt_ps=n352 rsqrt_ss=d252 move_ss=b210 move_sd=b110 movehl_ps=b312 movelh_ps=b316 shuffle_ps=p3C6' +
    ' shuffle_pd=p0C6 cvtepi32_ps=n35B cvtps_epi32=n05B cvttps_epi32=n25B cvtepi32_pd=n2E6 cvtpd_epi32=n1E6' +
    ' cvttpd_epi32=n0E6 cvtpd_ps=n05A cvtps_pd=n35A cvtsd_ss=b15A cvtss_sd=b25A castsi128_ps=n328' +
    ' castps_si128=n328 castpd_ps=n328 castps_pd=n328 castpd_si128=n328 castsi128_pd=n328 setzero_ps=z0EF' +
    ' setzero_pd=z0EF loadu_ps=l000 load_ps=l000 loadu_pd=l000 load_pd=l000 storeu_ps=t000 store_ps=t000' +
    ' storeu_pd=t000 store_pd=t000 hadd_ps=b17C hadd_pd=b07C hsub_ps=b17D hsub_pd=b07D addsub_ps=b1D0' +
    ' addsub_pd=b0D0 movehdup_ps=n216 moveldup_ps=n212 movedup_pd=n112 sll_epi16=b0F1 sll_epi32=b0F2' +
    ' sll_epi64=b0F3 srl_epi16=b0D1 srl_epi32=b0D2 srl_epi64=b0D3 sra_epi16=b0E1 sra_epi32=b0E2' +
    ' hadds_epi16=b403 hsub_epi16=b405 hsub_epi32=b406 hsubs_epi16=b407 sign_epi8=b408 sign_epi16=b409' +
    ' sign_epi32=b40A mullo_epi32=b440 mul_epi32=b428 cmpeq_epi64=b429 cmpgt_epi64=b437 packus_epi32=b42B' +
    ' min_epi8=b438 max_epi8=b43C min_epu16=b43A max_epu16=b43E min_epi32=b439 max_epi32=b43D min_epu32=b43B' +
    ' max_epu32=b43F minpos_epu16=u441 cvtepi8_epi16=u420 cvtepi8_epi32=u421 cvtepi8_epi64=u422' +
    ' cvtepi16_epi32=u423 cvtepi16_epi64=u424 cvtepi32_epi64=u425 cvtepu8_epi16=u430 cvtepu8_epi32=u431' +
    ' cvtepu8_epi64=u432 cvtepu16_epi32=u433 cvtepu16_epi64=u434 cvtepu32_epi64=u435 blend_epi16=p80E' +
    ' blend_ps=p80C blend_pd=p80D round_ps=i808 round_pd=i809 round_ss=p80A round_sd=p80B aesenc_si128=b4DC' +
    ' aesenclast_si128=b4DD aesdec_si128=b4DE aesdeclast_si128=b4DF aesimc_si128=u4DB clmulepi64_si128=p844' +
    ' aeskeygenassist_si128=i8DF sha256msg1_epu32=b7CC sha256msg2_epu32=b7CD' +
    ' movemask_epi8=x0D7- movemask_ps=x350- movemask_pd=x050- cvtss_f32=x07E- cvtsd_f64=x07Ew cvtsi128_si32=x07E-' +
    ' cvtsi128_si64=x07Ew cvtss_si32=x22D- cvtss_si64=x22Dw cvttss_si32=x22C- cvttss_si64=x22Cw cvtsd_si32=x12D-' +
    ' cvtsd_si64=x12Dw cvttsd_si32=x12C- cvttsd_si64=x12Cw' +
    ' extract_epi16=y0C5- extract_epi8=y814- extract_epi32=y816- extract_ps=y816- extract_epi64=y816w' +
    ' testz_si128=k094 testc_si128=k092 testnzc_si128=k097' +
    ' comieq_ss=c00 comilt_ss=c10 comile_ss=c20 comigt_ss=c30 comige_ss=c40 comineq_ss=c50' +
    ' ucomieq_ss=c00 ucomilt_ss=c10 ucomile_ss=c20 ucomigt_ss=c30 ucomige_ss=c40 ucomineq_ss=c50' +
    ' comieq_sd=c01 comilt_sd=c11 comile_sd=c21 comigt_sd=c31 comige_sd=c41 comineq_sd=c51' +
    ' ucomieq_sd=c01 ucomilt_sd=c11 ucomile_sd=c21 ucomigt_sd=c31 ucomige_sd=c41 ucomineq_sd=c51' +
    ' set_ss=v00 set_sd=v10 set1_ps=v20 set1_pd=v30 set1_epi32=v40 set1_epi16=v50 set1_epi8=v60 set1_epi64x=v70' +
    ' set_ps=v80 setr_ps=v90 set_pd=vA0 setr_pd=vB0 set_epi32=vC0 setr_epi32=vD0 set_epi64x=vE0' +
    ' load_ss=v01 load_sd=v11 load1_ps=v21 load1_pd=v31 loadl_epi64=vF1 loadu_si64=vF1' +
    ' store_ss=g0 store_sd=g1 storel_pd=g1 storel_epi64=g2 storeu_si64=g2' +
    ' cvtsi32_ss=h0 cvtsi64_ss=h0 cvtsi32_sd=h1 cvtsi64_sd=h1 insert_epi32=j0 insert_epi64=j1' +
    ' blendv_epi8=o0 blendv_ps=o1 blendv_pd=o2 ';

{ a call of one of them, as that instruction on vector locals; -1 when it is
  to stay a call (an immediate that is no constant). crtl's <emmintrin.h>
  declares __pxx_sse2_intrinsics, so the names are its functions here }
function CVecIntrinsic(const name: AnsiString; procIdx, args: Integer): Integer;
var p, op, k, rec, seq, n, e, sym, cur, prev: Integer; form: AnsiChar; key: AnsiString; imm: Int64;
    a: array[0..3] of Integer;

  function HexAt(at: Integer): Integer;
  var c: AnsiChar;
  begin
    c := CVecIntrinsics[at];
    if c <= '9' then HexAt := Ord(c) - Ord('0') else HexAt := Ord(c) - Ord('A') + 10;
  end;

  { vector argument e as a local: the one it already is, or a new one }
  function Operand(e: Integer): Integer;
  begin
    if (ASTKind[e] = AN_COMPOUND_LITERAL) and (ASTLeft[e] >= 0) and (ASTKind[ASTLeft[e]] = AN_SEQ) and
       not Syms[ASTIVal[e]].IsArray then
    begin
      CSeqAppend(seq, ASTLeft[e]);
      Operand := CVarRef(ASTIVal[e], tyRecord);
    end
    else if ASTKind[e] = AN_IDENT then Operand := e
    else Operand := CVarRef(CVecTemp(seq, e), tyRecord);
  end;

  { the operation, its operands an argument chain }
  procedure Emit(ops: Integer; x, y: Integer);
  var i, arg, m, opnd, link: Integer;
  begin
    m := AllocNode(AN_BLOCK_MEM);
    ASTIVal[m] := VEC_OP_FLAG or ops; ASTTk[m] := Ord(tyPointer);
    arg := -1;
    for i := 2 downto 0 do
    begin
      opnd := y;
      if i = 1 then opnd := x else if i = 0 then opnd := CVarRef(sym, tyRecord);
      if opnd < 0 then Continue;
      link := AllocNode(AN_ARG);
      ASTLeft[link] := opnd; ASTRight[link] := arg;
      arg := link;
    end;
    ASTLeft[m] := arg;
    CSeqAppend(seq, m);
  end;

  { the same into a new local }
  function Part(ops, x, y: Integer): Integer;
  var saved: Integer;
  begin
    saved := sym;
    sym := CVecVar(rec);
    Emit(ops, x, y);
    Part := CVarRef(sym, tyRecord);
    sym := saved;
  end;

  { scalar argument e as a value of type tk, whose bits movd takes }
  function Scalar(tk: TTypeKind; e: Integer): Integer;
  var t: Integer; etk: TTypeKind;
  begin
    Scalar := e;
    etk := IntToTypeKind(ASTTk[e]);
    if TypeIsFloat(tk) then
    begin
      if ((etk = tySingle) or (etk = tyDouble)) and not CNodeDecaysToPointer(e) then Exit;
    end
    else if IsIntTypeKind(etk) and not CNodeDecaysToPointer(e) and
            ((TypeSlotSize(tk) <= 4) or (TypeSlotSize(etk) = 8)) then Exit;
    t := AllocVar('', tk);
    CVecStore(seq, CVarRef(t, tk), CConvertAsIfAssigned(tk, e));
    Scalar := CVarRef(t, tk);
  end;

  { what pointer e points to, as a tk }
  function At(tk: TTypeKind; e: Integer): Integer;
  var c: Integer;
  begin
    c := AllocNode(AN_PTR_CAST);
    ASTLeft[c] := e; ASTIVal[c] := -1; ASTTk[c] := Ord(tyPointer);
    At := AllocNode(AN_DEREF);
    ASTLeft[At] := c; ASTTk[At] := Ord(tk);
  end;

  { a vector with e in its low lane, zeros above }
  function LowOf(tk: TTypeKind; e: Integer): Integer;
  var ops: Integer;
  begin
    e := Scalar(tk, e);
    ops := VEC_OP_MOVD;
    if tk = tySingle then ops := ops or $25A
    else if TypeSlotSize(tk) = 8 then ops := ops or $200;
    LowOf := Part(ops, e, -1);
  end;

  { instruction ops on x (and y), its result in a new local of type tk }
  function ToScalar(ops: Integer; tk: TTypeKind; x, y: Integer): Integer;
  var saved, t: Integer;
  begin
    saved := sym;
    t := AllocVar('', tk);
    sym := t;
    Emit(ops or VEC_OP_TOINT, x, y);
    sym := saved;
    ToScalar := CVarRef(t, tk);
  end;

  { e after the statements of seq }
  function After(e: Integer; tk: TTypeKind): Integer;
  begin
    After := AllocNode(AN_COMMA);
    ASTLeft[After] := seq; ASTRight[After] := e; ASTTk[After] := Ord(tk);
  end;

  function VecArg(k: Integer): Boolean;
  begin
    VecArg := CIsVecNode(a[k]) and (CVecBytes[CVecFind(ResolveNodeRec(a[k]))] = 16);
  end;

  { the forms made of several instructions; -1: stays a call }
  function Several: Integer;
  const
    CmpTok: array[0..5] of TTokenKind = (tkEq, tkLt, tkLe, tkGt, tkGe, tkNeq);
  var retTk, tk: TTypeKind; d1, d2, k, x, y, wide: Integer; v: Int64;
  begin
    Several := -1;
    retTk := Procs[procIdx].RetType;
    d1 := HexAt(p + 1); d2 := 0;
    if form in ['c', 'v'] then d2 := HexAt(p + 2);
    { which arguments are vectors, and the vector type made }
    case form of
      'x', 'y', 'h', 'j': if not VecArg(0) then Exit;
      'k', 'c': if not VecArg(0) or not VecArg(1) then Exit;
      'o': if not VecArg(0) or not VecArg(1) or not VecArg(2) then Exit;
      'g': if not VecArg(1) then Exit;
    end;
    if form = 'v' then rec := ProcRetRecId[procIdx]
    else if form = 'g' then rec := ResolveNodeRec(a[1])
    else rec := ResolveNodeRec(a[0]);
    if (CVecFind(rec) < 0) or (CVecBytes[CVecFind(rec)] <> 16) then Exit;
    v := 0;
    if (form in ['y', 'j']) and not ASTConstIntValue(a[n - 1], v, 0) then Exit;
    seq := -1;
    case form of
      'x', 'y':
      begin
        op := d1 * 256 + HexAt(p + 2) * 16 + HexAt(p + 3);
        wide := 0;
        if CVecIntrinsics[p + 4] = 'w' then wide := VEC_OP_WIDE;
        if op = $0C5 then v := v and 7
        else if op = $814 then v := v and 15
        else if wide <> 0 then v := v and 1
        else v := v and 3;
        Several := After(ToScalar(op or wide or (Integer(v) shl 16), retTk, Operand(a[0]), -1), retTk);
      end;
      'k':
      begin
        x := Operand(a[0]); y := Operand(a[1]);
        Several := After(ToScalar($417 or ((HexAt(p + 2) * 16 + HexAt(p + 3)) shl 16), retTk, x, y), retTk);
      end;
      'c':
      begin
        x := Operand(a[0]); y := Operand(a[1]);
        tk := tySingle; wide := $07E;
        if d2 = 1 then begin tk := tyDouble; wide := $07E or VEC_OP_WIDE; end;
        x := ToScalar(wide, tk, x, -1);
        y := ToScalar(wide, tk, y, -1);
        x := CMakeBinop(Ord(CmpTok[d1]), x, y);
        Several := After(x, IntToTypeKind(ASTTk[x]));
      end;
      'g':
      begin
        x := Operand(a[1]);
        case d1 of
          0: begin tk := tySingle; wide := $07E; end;
          1: begin tk := tyDouble; wide := $07E or VEC_OP_WIDE; end;
        else begin tk := tyInt64; wide := $07E or VEC_OP_WIDE; end;
        end;
        x := ToScalar(wide, tk, x, -1);
        CVecStore(seq, At(tk, a[0]), x);
        Several := After(CVecIntLit(0), tyInteger);
      end;
      'h':
      begin
        x := Operand(a[0]);
        if d1 = 0 then begin y := LowOf(tySingle, a[1]); k := $210; end
        else begin y := LowOf(tyDouble, a[1]); k := $110; end;
        sym := CVecVar(rec);
        Emit(k, x, y);
        Several := CVecValue(seq, sym);
      end;
      'j':
      begin
        x := Operand(a[0]);
        if d1 = 0 then begin y := LowOf(tyInteger, a[1]); k := $821 or VEC_OP_BINIMM or (Integer(v and 3) shl 20); end
        else begin
          y := LowOf(tyInt64, a[1]);
          if (v and 1) = 1 then k := $06C else k := $110;
        end;
        sym := CVecVar(rec);
        Emit(k, x, y);
        Several := CVecValue(seq, sym);
      end;
      'o':
      begin
        { the mask's top bits through its whole lanes, then (b & m) | (a & ~m) }
        x := Operand(a[0]); y := Operand(a[1]); k := Operand(a[2]);
        if d1 = 0 then
        begin
          cur := CVarRef(CVecVar(rec), tyRecord);
          sym := Integer(ASTIVal[cur]);
          Emit($0EF, cur, cur);
          k := Part($064, cur, k);
        end
        else begin
          k := Part($072 or VEC_OP_SHIFT or (31 shl 16) or (4 shl 24), k, -1);
          if d1 = 2 then k := Part($070 or VEC_OP_UN or ($F5 shl 16), k, -1);
        end;
        x := Part($0DF, k, x);
        y := Part($0DB, k, y);
        sym := CVecVar(rec);
        Emit($0EB, x, y);
        Several := CVecValue(seq, sym);
      end;
      'v':
      begin
        tk := tyInteger;
        case d1 of
          0, 2, 8, 9: tk := tySingle;
          1, 3, 10, 11: tk := tyDouble;
          5: tk := tyInt16;
          6: tk := tyInt8;
          7, 14, 15: tk := tyInt64;
        end;
        if d2 = 1 then a[0] := At(tk, a[0]);
        { setr has the low lane first }
        if d1 in [9, 13] then begin k := a[0]; a[0] := a[3]; a[3] := k; k := a[1]; a[1] := a[2]; a[2] := k; end;
        if d1 = 11 then begin k := a[0]; a[0] := a[1]; a[1] := k; end;
        x := LowOf(tk, a[n - 1]);
        case d1 of
          2: x := Part($3C6 or VEC_OP_BINIMM, x, x);
          3, 7: x := Part($06C, x, x);
          4: x := Part($070 or VEC_OP_UN, x, -1);
          5, 6:
          begin
            if d1 = 6 then x := Part($060, x, x);
            x := Part($170 or VEC_OP_UN, x, -1);
            x := Part($06C, x, x);
          end;
          8, 9, 12, 13:
          begin
            x := Part($062, x, LowOf(tk, a[2]));
            y := LowOf(tk, a[1]);
            y := Part($062, y, LowOf(tk, a[0]));
            x := Part($06C, x, y);
          end;
          10, 11, 14: x := Part($06C, x, LowOf(tk, a[0]));
        end;
        Several := CVecValue(seq, Integer(ASTIVal[x]));
      end;
    end;
  end;

  function VecPtr(e: Integer): Integer;
  begin
    VecPtr := AllocNode(AN_DEREF);
    ASTLeft[VecPtr] := e;
    ASTTk[VecPtr] := Ord(tyRecord);
    ASTIVal[VecPtr] := rec;
  end;

begin
  Result := -1;
  if (TargetArch <> TARGET_X86_64) or CGccGeneralRegs or (CurProc < 0) or (procIdx < 0) then Exit;
  key := ' ' + Copy(name, 5, Length(name)) + '=';
  p := Pos(key, CVecIntrinsics);
  if (p <= 0) or (FindProc('__pxx_sse2_intrinsics') < 0) then Exit;
  p := p + Length(key);
  form := CVecIntrinsics[p];
  op := HexAt(p + 1) * 256 + HexAt(p + 2) * 16 + HexAt(p + 3);
  n := 0;
  cur := args;
  while cur >= 0 do
  begin
    if n > 3 then Exit;
    a[n] := ASTLeft[cur]; Inc(n);
    cur := ASTRight[cur];
  end;
  if n <> Procs[procIdx].ParamCount then Exit;
  if form in ['x', 'y', 'k', 'c', 'v', 'g', 'h', 'j', 'o'] then begin Result := Several; Exit; end;
  if form = 't' then
  begin
    if not CIsVecNode(a[1]) then Exit;
    rec := ResolveNodeRec(a[1]);
  end
  else rec := ProcRetRecId[procIdx];
  if (CVecFind(rec) < 0) or (CVecBytes[CVecFind(rec)] <> 16) then Exit;
  { every vector argument must be one already }
  for k := 0 to n - 1 do
    if (form in ['b', 'r', 'u', 'n', 'd', 'q', 'w']) or ((form in ['i', 's']) and (k = 0)) or ((form = 'p') and (k < 2)) then
      if not CIsVecNode(a[k]) or (CVecBytes[CVecFind(ResolveNodeRec(a[k]))] <> 16) then Exit;
  imm := 0;
  if form in ['i', 's', 'p'] then
  begin
    if not ASTConstIntValue(a[n - 1], imm, 0) then Exit;
    if form = 's' then begin if (imm < 0) or (imm > 255) then imm := 255; end
    else if form = 'p' then begin if (imm < 0) or (imm > 255) then Exit; end
    else imm := imm and 255;
  end;
  seq := -1;
  if form = 't' then
  begin
    e := AllocNode(AN_ASSIGN);
    ASTLeft[e] := VecPtr(a[0]); ASTRight[e] := a[1]; ASTTk[e] := Ord(tyRecord);
    Result := AllocNode(AN_COMMA);
    ASTLeft[Result] := e; ASTRight[Result] := CVecIntLit(0);
    ASTTk[Result] := Ord(tyInteger);
    Exit;
  end;
  if form = 'l' then begin Result := VecPtr(a[0]); Exit; end;
  sym := CVecVar(rec);
  case form of
    'b': begin cur := Operand(a[0]); prev := Operand(a[1]); Emit(op, cur, prev); end;
    'r': begin cur := Operand(a[0]); prev := Operand(a[1]); Emit(op, prev, cur); end;
    'u': Emit(op or VEC_OP_UN, Operand(a[0]), -1);
    'n': Emit(op or VEC_OP_UN or VEC_OP_NOIMM, Operand(a[0]), -1);
    'd': begin cur := Operand(a[0]); Emit(op, cur, cur); end;
    'q', 'w':
    begin
      cur := Operand(a[0]); prev := Operand(a[1]);
      if form = 'w' then begin k := cur; cur := prev; prev := k; end;
      Emit(op or VEC_OP_BINIMM or (HexAt(p + 4) shl 16), cur, prev);
    end;
    'i': Emit(op or VEC_OP_UN or (Integer(imm) shl 16), Operand(a[0]), -1);
    'p': begin cur := Operand(a[0]); prev := Operand(a[1]); Emit(op or VEC_OP_BINIMM or (Integer(imm) shl 16), cur, prev); end;
    's': Emit((op and $FF) or VEC_OP_SHIFT or (Integer(imm) shl 16) or ((op shr 8) shl 24), Operand(a[0]), -1);
    'z': Emit(op, CVarRef(sym, tyRecord), CVarRef(sym, tyRecord));
    'm': Emit(op or VEC_OP_MOVD, a[0], -1);
  end;
  Result := CVecValue(seq, sym);
end;

{ ---- small static functions on vectors, inlined at -O2 ----

  pixman's helpers (`static force_inline __m128i pix_multiply_1x128 (__m128i a,
  __m128i b)`) cost more as calls than what they compute. A static function
  whose body is straight-line code on 16-byte vectors, integers and pointers,
  with at most one return, at the end, is kept as a tree when it is defined,
  and a call of it becomes a copy: statements, then the value, with new
  locals. Kept nodes live in Vb*, outside the tree arena, which is reused for
  every function. A local or parameter is a slot there: an identifier with
  IVal = -1000 - slot. }
type
  TCVecInts = array of Integer;
  TCVecLongs = array of Int64;
var
  VbN: Integer = 0;
  VbKind, VbLeft, VbRight, VbSOff, VbSLen, VbTk: TCVecInts;
  VbIVal: TCVecLongs;
  VbSlotN: Integer = 0;
  VbSlotSym, VbSlotTk, VbSlotRec, VbSlotFlags: TCVecInts;   { flags: 1 written, 2 its address or itself used but under a vector deref }
  VbProc: TCVecInts;        { by procedure: 1 + its row, 0 none }
  VbRowN: Integer = 0;
  VbRowStmts, VbRowRet, VbRowSlot0, VbRowSlots, VbRowStores: TCVecInts;
  VbOk, VbSawVec, VbStores: Boolean;
  VbSlot0, VbScope: Integer;

function CVecIs16(rec: Integer): Boolean;
begin
  Result := (CVecFind(rec) >= 0) and (CVecBytes[CVecFind(rec)] = 16);
end;

function VbNo: Integer;
begin
  VbOk := False;
  Result := -1;
end;

{ the slot of the function's own symbol s }
function VbSlotOf(s: Integer): Integer;
var i: Integer; tk: TTypeKind;
begin
  for i := VbSlot0 to VbSlotN - 1 do if VbSlotSym[i] = s then begin Result := i - VbSlot0; Exit; end;
  tk := Syms[s].TypeKind;
  if Syms[s].IsArray or Syms[s].IsRef or not (Syms[s].Kind in [skLocal, skParam]) or
     not ((IsIntTypeKind(tk) and (TypeSlotSize(tk) <= 8)) or (tk = tyPointer) or
          ((tk = tyRecord) and CVecIs16(SymTR[s].RecId))) then begin Result := VbNo; Exit; end;
  if VbSlotN >= Length(VbSlotSym) then
  begin
    SetLength(VbSlotSym, VbSlotN * 2 + 64); SetLength(VbSlotTk, VbSlotN * 2 + 64);
    SetLength(VbSlotRec, VbSlotN * 2 + 64); SetLength(VbSlotFlags, VbSlotN * 2 + 64);
  end;
  VbSlotSym[VbSlotN] := s; VbSlotTk[VbSlotN] := Ord(tk); VbSlotRec[VbSlotN] := REC_NONE; VbSlotFlags[VbSlotN] := 0;
  if tk = tyRecord then VbSlotRec[VbSlotN] := SymTR[s].RecId;
  Result := VbSlotN - VbSlot0;
  Inc(VbSlotN);
end;

function VbLocalIdent(n: Integer): Boolean;
begin
  Result := (n >= 0) and (ASTKind[n] = AN_IDENT) and (ASTIVal[n] >= VbScope);
end;

{ keep the tree at n; parent: what it is an operand of }
function VbKeep(n, parent: Integer): Integer;
var r, s, l: Integer; iv: Int64;
begin
  Result := -1;
  if (n < 0) or not VbOk then Exit;
  if (VbN > 100000) or (ASTUnaligned[n] <> ASTUnaligned[0]) then begin Result := VbNo; Exit; end;
  iv := ASTIVal[n];
  l := ASTLeft[n];
  case ASTKind[n] of
    AN_SEQ, AN_BLOCK, AN_ARG, AN_INT_LIT, AN_COMMA, AN_NEG, AN_NOT, AN_BINOP, AN_PTR_CAST, AN_FIELD, AN_INDEX: ;
    AN_CALL:
    begin
      if iv < 0 then begin Result := VbNo; Exit; end;
      VbStores := True;
    end;
    AN_BLOCK_MEM:
    begin
      if iv < VEC_OP_FLAG then begin Result := VbNo; Exit; end;
      VbSawVec := True;
      if VbLocalIdent(ASTLeft[l]) then
      begin
        s := VbSlotOf(Integer(ASTIVal[ASTLeft[l]]));
        if s >= 0 then VbSlotFlags[VbSlot0 + s] := VbSlotFlags[VbSlot0 + s] or 1;
      end;
    end;
    AN_ASSIGN, AN_ADDR:
      if VbLocalIdent(l) then
      begin
        s := VbSlotOf(Integer(ASTIVal[l]));
        if s >= 0 then VbSlotFlags[VbSlot0 + s] := VbSlotFlags[VbSlot0 + s] or 1;
      end
      else VbStores := True;
    AN_DEREF:
      if (ASTTk[n] <> Ord(tyRecord)) or not CVecIs16(Integer(iv)) then
        begin if not ((l >= 0) and (ASTKind[l] = AN_PTR_CAST)) then begin Result := VbNo; Exit; end; end
      else if VbLocalIdent(l) and (Syms[ASTIVal[l]].TypeKind = tyPointer) then
      begin
        s := VbSlotOf(Integer(ASTIVal[l]));
        if s >= 0 then
          if (VbSlotRec[VbSlot0 + s] <> REC_NONE) and (VbSlotRec[VbSlot0 + s] <> iv) then
            VbSlotFlags[VbSlot0 + s] := VbSlotFlags[VbSlot0 + s] or 2
          else VbSlotRec[VbSlot0 + s] := Integer(iv);
      end;
    AN_IDENT:
      if iv >= VbScope then
      begin
        s := VbSlotOf(Integer(iv));
        if s < 0 then Exit;
        if VbSlotTk[VbSlot0 + s] = Ord(tyPointer) then
        begin
          if not (parent in [AN_DEREF, AN_PTR_CAST, AN_ARG, AN_ASSIGN]) then begin Result := VbNo; Exit; end;
          if parent <> AN_DEREF then VbSlotFlags[VbSlot0 + s] := VbSlotFlags[VbSlot0 + s] or 2;
        end;
        iv := -1000 - s;
      end
      else if (iv < 0) or (Syms[iv].Kind <> skGlobal) or (SymTlsOffset[iv] >= 0) then begin Result := VbNo; Exit; end;
    AN_COMPOUND_LITERAL:
    begin
      if iv < VbScope then begin Result := VbNo; Exit; end;
      s := VbSlotOf(Integer(iv));
      if s < 0 then Exit;
      VbSlotFlags[VbSlot0 + s] := VbSlotFlags[VbSlot0 + s] or 1;
      iv := -1000 - s;
    end;
  else
    begin
      DbgInlineDeclinedStmt(CurProc, ASTKind[n]);
      Result := VbNo;
      Exit;
    end;
  end;
  if VbN >= Length(VbKind) then
  begin
    r := VbN * 2 + 256;
    SetLength(VbKind, r); SetLength(VbLeft, r); SetLength(VbRight, r); SetLength(VbSOff, r);
    SetLength(VbSLen, r); SetLength(VbTk, r); SetLength(VbIVal, r);
  end;
  r := VbN;
  Inc(VbN);
  VbKind[r] := ASTKind[n]; VbSOff[r] := ASTSOffset[n]; VbSLen[r] := ASTSLen[n]; VbTk[r] := ASTTk[n]; VbIVal[r] := iv;
  VbLeft[r] := l; VbRight[r] := ASTRight[n];
  if ASTLeftIsChild(n) then begin s := VbKeep(l, ASTKind[n]); VbLeft[r] := s; end;
  if ASTRightIsChild(n) then begin s := VbKeep(ASTRight[n], ASTKind[n]); VbRight[r] := s; end;
  Result := r;
end;

{ keep function procIdx's body when calls of it can be copies }
procedure CVecKeepBody(procIdx, body: Integer);
var i, s, n0, chain, last, st, ret, q: Integer; tk: TTypeKind;
begin
  if (TargetArch <> TARGET_X86_64) or CGccGeneralRegs or (OptLevel < 2) or (CVecN = 0) then Exit;
  if (procIdx < 0) or not ProcCStaticLink[procIdx] or ProcVariadic[procIdx] or (body < 0) or
     (ASTKind[body] <> AN_BLOCK) or CBodyMentionsVolatile then Exit;
  if (Procs[procIdx].RetType = tyRecord) and not CVecIs16(ProcRetRecId[procIdx]) then Exit;
  if (Procs[procIdx].RetType <> tyRecord) and Procs[procIdx].IsFunc then Exit;
  n0 := VbN; VbSlot0 := VbSlotN; VbScope := Procs[procIdx].ScopeBase;
  VbOk := True; VbSawVec := False; VbStores := False;
  { the parameters are the first slots, in order }
  for i := 0 to Procs[procIdx].ParamCount - 1 do
  begin
    s := Procs[procIdx].Params[i].SymIdx;
    if (s < VbScope) or (VbSlotOf(s) <> i) then VbOk := False;
    if not VbOk then Break;
  end;
  ret := -1; chain := -1; last := -1;
  st := ASTLeft[body];
  while (st >= 0) and VbOk do
  begin
    if ASTKind[st] <> AN_SEQ then begin VbOk := False; Break; end;
    if (ASTLeft[st] >= 0) and (ASTKind[ASTLeft[st]] = AN_EXIT) then
    begin
      if ASTRight[st] >= 0 then VbOk := False
      else ret := VbKeep(ASTLeft[ASTLeft[st]], AN_ASSIGN);
      Break;
    end;
    q := VbKeep(ASTLeft[st], AN_SEQ);
    if q >= 0 then
    begin
      { a statement list of Vb nodes, linked through a node of its own }
      if VbN >= Length(VbKind) then
      begin
        s := VbN * 2 + 256;
        SetLength(VbKind, s); SetLength(VbLeft, s); SetLength(VbRight, s); SetLength(VbSOff, s);
        SetLength(VbSLen, s); SetLength(VbTk, s); SetLength(VbIVal, s);
      end;
      VbKind[VbN] := AN_SEQ; VbLeft[VbN] := q; VbRight[VbN] := -1; VbSOff[VbN] := 0; VbSLen[VbN] := 0; VbTk[VbN] := 0; VbIVal[VbN] := 0;
      if last >= 0 then VbRight[last] := VbN else chain := VbN;
      last := VbN;
      Inc(VbN);
    end;
    st := ASTRight[st];
  end;
  tk := Procs[procIdx].RetType;
  if not VbOk or not VbSawVec or (VbN - n0 > 1500) or ((tk = tyRecord) <> (ret >= 0)) then
  begin
    VbN := n0; VbSlotN := VbSlot0;
    Exit;
  end;
  if VbRowN >= Length(VbRowStmts) then
  begin
    s := VbRowN * 2 + 32;
    SetLength(VbRowStmts, s); SetLength(VbRowRet, s); SetLength(VbRowSlot0, s); SetLength(VbRowSlots, s); SetLength(VbRowStores, s);
  end;
  VbRowStmts[VbRowN] := chain; VbRowRet[VbRowN] := ret; VbRowSlot0[VbRowN] := VbSlot0;
  VbRowSlots[VbRowN] := VbSlotN - VbSlot0; VbRowStores[VbRowN] := Ord(VbStores);
  Inc(VbRowN);
  if procIdx >= Length(VbProc) then
  begin
    s := Length(VbProc);
    SetLength(VbProc, procIdx + 1024);
    while s < Length(VbProc) do begin VbProc[s] := 0; Inc(s); end;
  end;
  VbProc[procIdx] := VbRowN;
  DbgInlineRetained(procIdx, 5);
end;

{ a call of procIdx with argument list args as a copy of its body; -1: a call }
function CVecInline(procIdx, args: Integer): Integer;
var row, i, n, a, seq, sym, s0, e: Integer; imm: Int64;
    slotSym, slotDeref: TCVecInts; slotLit: TCVecLongs; slotIsLit: array of Boolean;

  function Copy1(n: Integer): Integer;
  var s, l: Integer;
  begin
    if n < 0 then begin Copy1 := -1; Exit; end;
    if (VbKind[n] = AN_IDENT) and (VbIVal[n] <= -1000) then
    begin
      s := Integer(-1000 - VbIVal[n]);
      if slotIsLit[s] then begin Copy1 := CVecIntLit(slotLit[s]); Exit; end;
      Copy1 := CVarRef(slotSym[s], IntToTypeKind(VbTk[n]));
      Exit;
    end;
    if (VbKind[n] = AN_DEREF) and (VbKind[VbLeft[n]] = AN_IDENT) and (VbIVal[VbLeft[n]] <= -1000) then
    begin
      s := Integer(-1000 - VbIVal[VbLeft[n]]);
      if slotDeref[s] >= 0 then begin Copy1 := CVarRef(slotDeref[s], tyRecord); Exit; end;
    end;
    l := AllocNode(VbKind[n]);
    ASTIVal[l] := VbIVal[n]; ASTSOffset[l] := VbSOff[n]; ASTSLen[l] := VbSLen[n]; ASTTk[l] := VbTk[n];
    if VbKind[n] = AN_COMPOUND_LITERAL then ASTIVal[l] := slotSym[Integer(-1000 - VbIVal[n])];
    if ASTLeftIsChild(l) then begin s := Copy1(VbLeft[n]); ASTLeft[l] := s; end else ASTLeft[l] := VbLeft[n];
    if ASTRightIsChild(l) then begin s := Copy1(VbRight[n]); ASTRight[l] := s; end else ASTRight[l] := VbRight[n];
    Copy1 := l;
  end;

begin
  Result := -1;
  if (procIdx < 0) or (procIdx >= Length(VbProc)) or (VbProc[procIdx] = 0) or (CurProc < 0) or CGccGeneralRegs then Exit;
  row := VbProc[procIdx] - 1;
  n := 0; a := args;
  while a >= 0 do begin Inc(n); a := ASTRight[a]; end;
  if n <> Procs[procIdx].ParamCount then Exit;
  s0 := VbRowSlot0[row];
  { a vector parameter takes a vector of its own type }
  a := args;
  for i := 0 to n - 1 do
  begin
    e := ASTLeft[a];
    if (VbSlotTk[s0 + i] = Ord(tyRecord)) and (not CIsVecNode(e) or (ResolveNodeRec(e) <> VbSlotRec[s0 + i])) then Exit;
    a := ASTRight[a];
  end;
  SetLength(slotSym, VbRowSlots[row] + 1); SetLength(slotDeref, VbRowSlots[row] + 1);
  SetLength(slotLit, VbRowSlots[row] + 1); SetLength(slotIsLit, VbRowSlots[row] + 1);
  seq := -1;
  a := args;
  for i := 0 to VbRowSlots[row] - 1 do
  begin
    slotSym[i] := -1; slotDeref[i] := -1; slotIsLit[i] := False; slotLit[i] := 0;
    e := -1;
    if i < n then begin e := ASTLeft[a]; a := ASTRight[a]; end;
    if VbSlotTk[s0 + i] = Ord(tyRecord) then
    begin
      { an argument that is a new value already, or a local nothing in the
        body can change, needs no copy }
      if (e >= 0) and ((VbSlotFlags[s0 + i] and 1) = 0) then
        if (ASTKind[e] = AN_COMPOUND_LITERAL) and (ASTLeft[e] >= 0) and (ASTKind[ASTLeft[e]] = AN_SEQ) then
        begin
          CSeqAppend(seq, ASTLeft[e]);
          slotSym[i] := Integer(ASTIVal[e]);
        end
        else if (ASTKind[e] = AN_IDENT) and (VbRowStores[row] = 0) and (Syms[ASTIVal[e]].Kind in [skLocal, skParam]) then
          slotSym[i] := Integer(ASTIVal[e]);
      if slotSym[i] < 0 then
      begin
        slotSym[i] := CVecVar(VbSlotRec[s0 + i]);
        if e >= 0 then CVecStore(seq, CVarRef(slotSym[i], tyRecord), e);
      end;
      Continue;
    end;
    if (e >= 0) and ((VbSlotFlags[s0 + i] and 1) = 0) then
      if VbSlotTk[s0 + i] = Ord(tyPointer) then
      begin
        { `*p` of an argument `&v` is v }
        if (VbSlotFlags[s0 + i] = 0) and (ASTKind[e] = AN_ADDR) and (ASTKind[ASTLeft[e]] = AN_IDENT) and
           CIsVecNode(ASTLeft[e]) and (ResolveNodeRec(ASTLeft[e]) = VbSlotRec[s0 + i]) and
           (Syms[ASTIVal[ASTLeft[e]]].Kind in [skLocal, skParam, skGlobal]) then
        begin
          slotDeref[i] := Integer(ASTIVal[ASTLeft[e]]);
          Continue;
        end;
      end
      else if ASTConstIntValue(e, imm, 0) and (imm >= -2147483648) and (imm <= 2147483647) then
      begin
        slotIsLit[i] := True; slotLit[i] := imm;
        Continue;
      end;
    slotSym[i] := AllocVar('', IntToTypeKind(VbSlotTk[s0 + i]));
    if e >= 0 then CVecStore(seq, CVarRef(slotSym[i], IntToTypeKind(VbSlotTk[s0 + i])), e);
  end;
  i := VbRowStmts[row];
  while i >= 0 do
  begin
    CSeqAppend(seq, Copy1(VbLeft[i]));
    i := VbRight[i];
  end;
  if VbRowRet[row] < 0 then
  begin
    sym := AllocVar('', tyInteger);
    if seq < 0 then CVecStore(seq, CVarRef(sym, tyInteger), CVecIntLit(0));
    Result := AllocNode(AN_COMMA);
    e := CVecValue(seq, sym);
    ASTLeft[Result] := e; ASTRight[Result] := CVecIntLit(0); ASTTk[Result] := Ord(tyInteger);
    Exit;
  end;
  e := Copy1(VbRowRet[row]);
  if (ASTKind[e] = AN_COMPOUND_LITERAL) and (ASTLeft[e] >= 0) and (ASTKind[ASTLeft[e]] = AN_SEQ) then
  begin
    CSeqAppend(seq, ASTLeft[e]);
    sym := Integer(ASTIVal[e]);
  end
  else sym := CVecTemp(seq, e);
  Result := CVecValue(seq, sym);
end;

{ __pxx_vec_select (m, a, b), C++'s `m ? a : b` of a vector m: the element of
  a where m's is not zero, else b's; a scalar arm stands for every element }
function CParseVecSelect: Integer;
var m, a, b, seq, sm, sa, sb, mrec, arec, brec, rec, z: Integer; tk: TTypeKind;
begin
  Next;
  m := ParseCExpr;
  if not CIsVecNode(m) then Error('C: __pxx_vec_select needs a vector');
  mrec := ResolveNodeRec(m);
  Expect(tkComma, ',');
  a := ParseCExpr;
  Expect(tkComma, ',');
  b := ParseCExpr;
  Expect(tkRParen, ')');
  arec := REC_NONE; brec := REC_NONE;
  if CIsVecNode(a) then arec := ResolveNodeRec(a);
  if CIsVecNode(b) then brec := ResolveNodeRec(b);
  if arec <> REC_NONE then rec := arec
  else if brec <> REC_NONE then rec := brec
  else rec := CVecRecOf(IntToTypeKind(ASTTk[a]), CVecCount(mrec) * TypeSlotSize(IntToTypeKind(ASTTk[a])));
  if (CVecFind(rec) < 0) or (CVecCount(rec) <> CVecCount(mrec)) then Error('C: __pxx_vec_select of different element counts');
  tk := CVecElemTk(rec);
  seq := -1;
  sm := CVecOperandSym(seq, m);
  if arec <> REC_NONE then sa := CVecOperandSym(seq, a) else sa := CTempOf(seq, tk, a);
  if brec <> REC_NONE then sb := CVecOperandSym(seq, b) else sb := CTempOf(seq, tk, b);
  if (arec <> REC_NONE) and (brec <> REC_NONE) and CVecHasOps(rec) and (CVecBytes[CVecFind(mrec)] = 16) then
  begin
    { z: the elements of m that are zero }
    z := TypeSlotSize(CVecElemTk(mrec));
    m := $74 + z div 2;
    if z = 8 then m := $76;
    a := CVecOp(seq, mrec, m, sm, CVecOp(seq, mrec, $EF, sm, sm));
    if z = 8 then a := CVecOp(seq, mrec, $DB, a, CVecOp(seq, mrec, $70 or VEC_OP_UN or ($B1 shl 16), a, -1));
    sa := CVecOp(seq, rec, $DF, a, sa);                 { not z and a }
    sb := CVecOp(seq, rec, $DB, a, sb);
    Result := CVecValue(seq, CVecOp(seq, rec, $EB, sa, sb));
    Exit;
  end;
  Result := CVecEach(cvSelect, 0, rec, seq, sa, arec, sb, brec, sm, mrec, tk);
end;

{ __builtin_shuffle (a, mask), __builtin_shuffle (a, b, mask),
  __builtin_shufflevector (a, b, i...), __builtin_convertvector (a, type);
  CurTok is the `(` after the name }
function CParseVecBuiltin(const name: AnsiString): Integer;
var a, b, m, seq, sa, sb, sm, rec, brec, n, k, cnt: Integer; idx: array[0..127] of Int64; tk: TTypeKind;

  function Vec: Integer;
  begin
    Result := ParseCExpr;
    if not CIsVecNode(Result) then Error('C: ' + name + ' needs a vector argument');
  end;

begin
  Next;
  a := Vec;
  rec := ResolveNodeRec(a);
  Expect(tkComma, ',');
  seq := -1;
  if name = '__builtin_convertvector' then
  begin
    tk := ParseCDeclType;
    if (tk <> tyRecord) or (CVecFind(CTypeBaseRec) < 0) then Error('C: __builtin_convertvector needs a vector type');
    b := CTypeBaseRec;
    Expect(tkRParen, ')');
    if CVecCount(b) <> CVecCount(rec) then Error('C: __builtin_convertvector between different element counts');
    sa := CVecTemp(seq, a);
    Result := CVecEach(cvConvert, 0, b, seq, sa, rec, -1, REC_NONE, -1, REC_NONE, CVecElemTk(rec));
    Exit;
  end;
  b := Vec;
  brec := ResolveNodeRec(b);
  if name = '__builtin_shufflevector' then
  begin
    if CVecElemTk(brec) <> CVecElemTk(rec) then Error('C: __builtin_shufflevector of different element types');
    cnt := 0;
    while CurTok.Kind = tkComma do
    begin
      Next;
      if cnt > 127 then Error('C: too many indexes');
      idx[cnt] := CEvalConstExpr;
      Inc(cnt);
    end;
    Expect(tkRParen, ')');
    n := CVecCount(rec);
    sa := CVecTemp(seq, a); sb := CVecTemp(seq, b);
    m := CVecRecOf(CVecElemTk(rec), cnt * TypeSlotSize(CVecElemTk(rec)));
    sm := CVecVar(m);
    for k := 0 to cnt - 1 do
    begin
      if idx[k] >= n + CVecCount(brec) then Error('C: a __builtin_shufflevector index is out of range');
      if idx[k] < 0 then Continue;       { -1: any value }
      if idx[k] < n then a := CVecElem(CVarRef(sa, tyRecord), rec, CVecIntLit(idx[k]))
      else a := CVecElem(CVarRef(sb, tyRecord), brec, CVecIntLit(idx[k] - n));
      CVecStore(seq, CVecElem(CVarRef(sm, tyRecord), m, CVecIntLit(k)), a);
    end;
    Result := CVecValue(seq, sm);
    Exit;
  end;
  m := -1;
  if CurTok.Kind = tkComma then begin Next; m := Vec; end;
  Expect(tkRParen, ')');
  sa := CVecTemp(seq, a);
  sb := CVecTemp(seq, b);
  if m < 0 then
  begin
    if CVecCount(brec) <> CVecCount(rec) then Error('C: the __builtin_shuffle mask has another element count');
    Result := CVecEach(cvShuffle, 0, rec, seq, sa, rec, -1, REC_NONE, sb, brec, CVecElemTk(rec));
  end
  else
  begin
    if (brec <> rec) or (CVecCount(ResolveNodeRec(m)) <> CVecCount(rec)) then
      Error('C: __builtin_shuffle of different vector types');
    k := ResolveNodeRec(m);
    sm := CVecTemp(seq, m);
    Result := CVecEach(cvShuffle2, 0, rec, seq, sa, rec, sb, rec, sm, k, CVecElemTk(rec));
  end;
end;

{ log2 of the size attribute text s gives, `sizeof (T)` of a typedef T
  replaced by its size; 63 when it still cannot be read }
function CVecLogOfText(const s: AnsiString): Integer;
var o, w: AnsiString; i, j, k, td, sz: Integer;
begin
  o := '';
  i := 1;
  while i <= Length(s) do
  begin
    if (Copy(s, i, 6) = 'sizeof') and ((i = 1) or not (s[i - 1] in ['a'..'z', 'A'..'Z', '0'..'9', '_'])) then
    begin
      j := i + 6;
      while (j <= Length(s)) and (s[j] in [' ', '(', #9, #10]) do Inc(j);
      k := j;
      while (k <= Length(s)) and (s[k] in ['a'..'z', 'A'..'Z', '0'..'9', '_']) do Inc(k);
      w := Copy(s, j, k - j);
      while (k <= Length(s)) and (s[k] in [' ', #9, #10]) do Inc(k);
      td := -1;
      if (k <= Length(s)) and (s[k] = ')') and (w <> '') then td := FindCTypedef(w);
      if (td >= 0) and (CTypedefArrLen[td] < 0) then
      begin
        sz := TypeSlotSize(IntToTypeKind(CTypedefTk[td]));
        if CTypedefTk[td] = Ord(tyRecord) then sz := RecSize(CTypedefRec[td]);
        o := o + AIntToStr(sz);
        i := k + 1;
        Continue;
      end;
    end;
    o := o + LowerCase(s[i]);
    Inc(i);
  end;
  Result := CAttrVecLogOf(o);
end;

{ the vector_size mark on a token of [lo, hi]: log2 of the size, 63 for a
  size the lexer could not read; -1 none. The mark is taken off, or with
  keep flagged as used (bit 31): a parameter list is parsed twice, and with
  the mark gone `void f (double x __attribute__ (...))` had a vector
  parameter outside and a double inside }
function CVecTakeMark(lo, hi: Integer; keep: Boolean): Integer;
var k: Integer;
begin
  Result := -1;
  if not CVecSeen then Exit;
  if lo < 0 then lo := 0;
  for k := lo to hi do
    if (k < TokCount) and ((CAttrAlignValues[k] and $40000000) <> 0) then
    begin
      Result := (CAttrAlignValues[k] shr 24) and $3F;
      if keep then CAttrAlignValues[k] := CAttrAlignValues[k] or Integer($80000000)
      else CAttrAlignValues[k] := CAttrAlignValues[k] and $FFFFFF;
      if (Result >= 32) and (Result < 63) then Result := CVecLogOfText(CVecText[Result - 32]);
      if Result > 20 then Error('C: a vector_size pxx cannot read (a power of two, written with integers and sizeof)');
    end;
end;
