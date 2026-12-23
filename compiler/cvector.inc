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
  cvBinop = 0; cvCompare = 1; cvNeg = 2; cvNot = 3; cvConvert = 4; cvShuffle = 5; cvShuffle2 = 6;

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

function CVecBinop(cTok, l, r: Integer): Integer;
var seq, rec, lrec, rrec, ls, rs, kind, res: Integer; tk: TTypeKind;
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
  if lrec <> REC_NONE then ls := CVecTemp(seq, l) else ls := CTempOf(seq, tk, l);
  if rrec <> REC_NONE then rs := CVecTemp(seq, r) else rs := CTempOf(seq, tk, r);
  kind := cvBinop; res := rec;
  if cTok in [Ord(tkEq), Ord(tkNeq), Ord(tkLt), Ord(tkLe), Ord(tkGt), Ord(tkGe)] then
  begin
    kind := cvCompare;
    res := CVecRecOf(CVecSignedOf(tk), CVecBytes[CVecFind(rec)]);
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
  s := CVecTemp(seq, e);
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
  opcode); p: palignr. $1xx is the F2 prefix, $2xx F3, $4xx the 0F38 map,
  $8xx 0F3A }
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
    ' cvtsi32_si128=m000 cvtsi64_si128=m200 ';

{ a call of one of them, as that instruction on vector locals; -1 when it is
  to stay a call (an immediate that is no constant). crtl's <emmintrin.h>
  declares __pxx_sse2_intrinsics, so the names are its functions here }
function CVecIntrinsic(const name: AnsiString; procIdx, args: Integer): Integer;
var p, op, k, rec, seq, n, e, sym, cur, prev: Integer; form: AnsiChar; key: AnsiString; imm: Int64;
    a: array[0..2] of Integer;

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
  var i, arg, m: Integer;
  begin
    m := AllocNode(AN_BLOCK_MEM);
    ASTIVal[m] := VEC_OP_FLAG or ops; ASTTk[m] := Ord(tyPointer);
    arg := -1;
    for i := 2 downto 0 do
    begin
      e := y;
      if i = 1 then e := x else if i = 0 then e := CVarRef(sym, tyRecord);
      if e < 0 then Continue;
      k := AllocNode(AN_ARG);
      ASTLeft[k] := e; ASTRight[k] := arg;
      arg := k;
    end;
    ASTLeft[m] := arg;
    CSeqAppend(seq, m);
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
    if n > 2 then Exit;
    a[n] := ASTLeft[cur]; Inc(n);
    cur := ASTRight[cur];
  end;
  if n <> Procs[procIdx].ParamCount then Exit;
  if form = 't' then
  begin
    if not CIsVecNode(a[1]) then Exit;
    rec := ResolveNodeRec(a[1]);
  end
  else rec := ProcRetRecId[procIdx];
  if (CVecFind(rec) < 0) or (CVecBytes[CVecFind(rec)] <> 16) then Exit;
  { every vector argument must be one already }
  for k := 0 to n - 1 do
    if (form in ['b', 'r', 'u']) or ((form in ['i', 's']) and (k = 0)) or ((form = 'p') and (k < 2)) then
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
    'i': Emit(op or VEC_OP_UN or (Integer(imm) shl 16), Operand(a[0]), -1);
    'p': begin cur := Operand(a[0]); prev := Operand(a[1]); Emit(op or VEC_OP_BINIMM or (Integer(imm) shl 16), cur, prev); end;
    's': Emit((op and $FF) or VEC_OP_SHIFT or (Integer(imm) shl 16) or ((op shr 8) shl 24), Operand(a[0]), -1);
    'z': Emit(op, CVarRef(sym, tyRecord), CVarRef(sym, tyRecord));
    'm': Emit(op or VEC_OP_MOVD, a[0], -1);
  end;
  Result := CVecValue(seq, sym);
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
