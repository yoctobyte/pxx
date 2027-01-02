{ ===== pasparser_decl.inc — Pascal frontend: declaration parsing ==============

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: type / const / var / label declarations, the type-name resolver, and
  the nested-routine (lambda-lifting) machinery that closes over their scopes.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ ===== Declaration parsing ===== }

{ The STORAGE kind for an ordinal subrange `lo..hi` — the narrowest ordinal that
  spans the declared range, signed when the low bound is negative.

  WHY THE STORAGE KIND IS NOT THE DECLARED RANGE. `T = 0..255` is a type whose
  values need one byte; giving it tyInteger stored four, so an
  `array[0..N] of 0..255` cost 4x the memory the declaration asks for and every
  record containing a subrange field was wider than the language implies. That
  is the whole reason a program writes `array[0..N] of 0..255` instead of
  `array of Integer`. FPC 3.2.2 answers 1 for `0..255`, `-128..127` and `10..20`,
  and pxx answered 4 for all three.

  THE DECLARED BOUNDS ARE A SEPARATE FACT AND STAY SEPARATE. AliasSubLo/AliasSubHi
  (named form) and LastTypeSubLo/LastTypeSubHi (inline form) keep lo..hi for
  {$R+} checks, Low, High, Ord, Succ and Pred. This function answers only "how
  many bytes does one value occupy", and a {$R+} check must keep using the
  DECLARED bounds — `0..200` stores in a byte and still must reject 201.

  THE RESULT IS AN ORDINARY ORDINAL KIND, deliberately, rather than a new
  subrange kind: tyUInt8 is what `Byte` already resolves to, so every load,
  store, widen, compare and record-layout path this reaches is one the compiler
  already exercises. Mapping onto an existing representation is what makes this
  a sizing change instead of a codegen slice.

  compat-pascal-four-type-sizes-disagree-with-fpc-and-every-value-agrees }
function SubrangeStorageTk(lo, hi: Int64): TTypeKind;
begin
  if lo > hi then
  begin
    { An empty or malformed range: do not guess a narrow width for it. }
    Result := tyInteger;
    Exit;
  end;
  { The SIGNED-FIRST LADDER: the first rung that spans [lo, hi] wins. Measured
    off FPC 3.2.2's RTTI, not assumed -- `1..10` is otSByte there and `0..256`
    is otSWord, so "unsigned whenever lo >= 0" is NOT the rule. That shortcut
    picks the same WIDTH on every range -- which is why a size-only test passes
    with it -- and a different SIGNEDNESS. What that changes is the ordinal type
    TypeInfo reports, and matching FPC there costs nothing.

    It does NOT make a {$R-} store of an out-of-range value agree, and we are
    not trying to: measured, `d: 1..10; {$R-} d := 200` gives 200 under FPC and
    -56 here, because FPC labels the type otSByte and still loads it unsigned.
    That observable is reachable only by a program that has already stored
    outside the range its own declaration describes, so FPC's answer is not a
    specification -- on par with the LANGUAGE, not with FPC. No correct program
    can tell the two choices apart by value; TypeInfo is the one place it
    shows, and that is the one place we match. }
  if (lo >= -128) and (hi <= 127) then Result := tyInt8
  else if (lo >= 0) and (hi <= 255) then Result := tyUInt8
  else if (lo >= -32768) and (hi <= 32767) then Result := tyInt16
  else if (lo >= 0) and (hi <= 65535) then Result := tyUInt16
  else if (lo >= -2147483648) and (hi <= 2147483647) then Result := tyInt32
  else if (lo >= 0) and (hi <= 4294967295) then Result := tyUInt32
  else Result := tyInt64;
end;

{ Parse the element spec of `set of <X>` — CurTok is the token after `of`.
  Records BOTH halves of the element identity in the LastTypeSet* globals:
  the enum id (or -1) and the element TTypeKind ordinal. Shared by the inline
  `var s: set of X` path and the named-alias `TS = set of X` path, which used
  to keep its own reduced copy that recorded ONLY the enum id — so a named
  `set of Char` or `set of 0..7` lost its element kind and `for c in cs` was
  refused with an error naming the very kinds it refused.
  bug-a-for-in-over-a-set-variable-refuses-the-kinds-its-error-message-claims }
procedure ParseSetElemSpec;
var elemTk: TTypeKind;
    elemLo, elemHi: Int64;
begin
  LastTypeSemId := -1;
  elemLo := 0; elemHi := -1;   { Hi < Lo = the element is not a subrange }
  if CurTok.Kind = tkInteger then
  begin
    { `set of <subrange>` e.g. `set of 1..10` — consume lo..hi (the element
      is an integer subrange). Without this the `..hi` leaked and the
      type-skip loop in ParseVarSection corrupted the variable's type away
      from tySet, so set ops/membership read garbage. }
    { …and KEEP both bounds. They used to be evaluated and discarded, which is
      why Low/High of a `set of 1..10` had nothing to answer with.
      bug-p-low-and-high-of-a-set-do-not-answer-the-element-bounds }
    elemLo := ConstEvalOrdBound;
    Expect(tkDotDot, '..');
    elemHi := ConstEvalOrdBound;
    elemTk := tyInteger;
  end
  else
  begin
    elemTk := ParseTypeKind();
    { A subrange element that is NOT spelled with integer literals -- `set of
      'c'..'k'` -- reaches here instead of the arm above, because that arm is
      guarded on tkInteger. ParseTypeKind's own subrange tail parsed it and left
      the bounds in LastTypeSub*, correct and live, one line away and unread: so
      this procedure registered Hi < Lo, meaning "not a subrange", and Low/High
      fell back to the ELEMENT TYPE's full range -- 0 and 255 where fpc answers
      99 and 107.

      ONLY THE NAMED SPELLING WAS WRONG, which is what hid it. `var b: set of
      'c'..'k'` is parsed by ParseTypeKind's own set arm, which does capture the
      bounds, so the inline form answered 99 and 107 all along and only
      `type TCS = set of 'c'..'k'` lost them. Two paths for one concept, and the
      second one stayed broken -- normalise-dont-special-case.

      This is the BOUNDS half only. The element KIND is still dropped (both
      spellings print 99 and 107 where fpc prints c and k), and that half is
      decide-how-a-type-carries-an-identity-its-kind-cannot-hold's business, not
      this fix's -- but the bounds are needed under EITHER arm of that fork, so
      capturing them here pre-empts nothing.
      bug-p-a-type-alias-drops-the-enum-identity-and-a-set-drops-its-char-element-kind }
    if LastTypeIsSub then
    begin
      elemLo := LastTypeSubLo;
      elemHi := LastTypeSubHi;
    end;
  end;
  { the element parse records the enum identity in LastTypeSemId; carry it
    as the set's element enum for RTTI. }
  LastTypeSetEnumId := LastTypeSemId;
  LastTypeSetElemTk := Ord(elemTk);
  LastTypeSetElemLo := elemLo;
  LastTypeSetElemHi := elemHi;
  { AND THE ELEMENT'S SUBRANGE-NESS MUST NOT ESCAPE ONTO THE SET. The element
    parse above left LastTypeIsSub/SubLo/SubHi set for `set of 'c'..'k'`, and
    the AllocVar chokepoint copies those onto the SET symbol -- so the set
    variable came out flagged `SymIsSub` with bounds 99..107. Those bounds are
    the ELEMENT's and they already have a home three lines up.

    It was not merely redundant. TryOrdinalVarBound tests SymIsSub BEFORE its
    set arm, so `Low(s)` took the subrange arm, answered the right ordinal 99
    and typed it with the SET's own kind -- printing `99` where fpc prints `c`.
    The bounds were right and the KIND was the set's, which is why the reading
    looked like a lost element kind: SymSetElemTk was tyChar the whole time and
    the arm that would have used it was never reached. `for c in s` reads that
    same field and worked throughout, which is the measurement that separates
    the two explanations.
    bug-p-a-set-of-a-char-subrange-drops-its-element-kind }
  LastTypeIsSub := False; LastTypeSubLo := 0; LastTypeSubHi := 0;
end;

{ The STORAGE WIDTH of an enum type, decided once at its declaration.

  {$PACKENUM n} is a MINIMUM, not a size: a type whose largest member does not
  fit in n bytes widens anyway. That is the whole difference between this and
  "pack enums to one byte", and it is the row a naive implementation gets wrong
  -- `TBig = (bA, bB = 300)` is TWO bytes under {$PACKENUM 1}, which is why the
  test carries it as the discriminating case rather than only a 3-member enum
  whose answer is 1 under both readings.

  Frozen HERE and not recomputed where the type is used, because the directive
  governs the declarations that follow it: an enum declared under {$PACKENUM 1}
  keeps its byte when the unit later says {$PACKENUM 4}. Reading PackEnumVal at
  the use site would give the last directive in the file to every type in it. }
procedure FreezeEnumStorageSize(etid, packVal: Integer);
var i, base, n, fit: Integer; lo, hi: Int64;
begin
  base := EnumTypeValBase[etid];
  n := EnumTypeValCount[etid];
  lo := 0; hi := 0;
  for i := base to base + n - 1 do
  begin
    if EnumValOrd[i] < lo then lo := EnumValOrd[i];
    if EnumValOrd[i] > hi then hi := EnumValOrd[i];
  end;
  { A negative member forces the SIGNED range, so -1 needs a whole byte's sign
    bit and cannot share the 0..255 case. }
  if (lo >= 0) and (hi <= 255) then fit := 1
  else if (lo >= -128) and (hi <= 127) then fit := 1
  else if (lo >= 0) and (hi <= 65535) then fit := 2
  else if (lo >= -32768) and (hi <= 32767) then fit := 2
  else fit := 4;
  { packVal is PASSED, never read from the global here: directives run in the
    LEX pass, so PackEnumVal holds the last {$PACKENUM} in the FILE by the time
    any type section parses. The caller snapshots it off the declaration's own
    token. A single-directive file cannot distinguish the two -- every size
    comes out the same either way -- so this is a difference no one-directive
    test can fail on, and the test carries a second directive for that reason. }
  if fit < packVal then fit := packVal;
  EnumTypeSize[etid] := fit;
end;

{ The TTypeKind an enum's values travel in -- its WIDTH, with the identity
  carried beside it in SymSemId as it always was. Enums were unconditionally
  tyInteger, and the same one-line comment sat on both arms that said so; this
  is that decision in one place now that the answer can differ per type.
  A packed enum is UNSIGNED where it can be: an enum's ordinals are
  non-negative unless the source wrote otherwise, and a signed byte would halve
  the range that fits in one. }
function EnumStorageTypeKind(etid: Integer): TTypeKind;
var i, base, n: Integer; anyNeg: Boolean;
begin
  if (etid < 0) or (etid >= EnumTypeCount) then
  begin
    Result := tyInteger;
    Exit;
  end;
  anyNeg := False;
  base := EnumTypeValBase[etid];
  n := EnumTypeValCount[etid];
  for i := base to base + n - 1 do
    if EnumValOrd[i] < 0 then anyNeg := True;
  case EnumTypeSize[etid] of
    1: if anyNeg then Result := tyInt8 else Result := tyUInt8;
    2: if anyNeg then Result := tyInt16 else Result := tyUInt16;
  else
    Result := tyInteger;
  end;
end;

{ Does kind `tk` belong to enum type `etid` -- i.e. is this declaration actually
  OF that enum, rather than merely near it?

  Seven sites used to ask `tk = tyInteger` for this, which was exact while every
  enum was integer-sized and became wrong the moment {$PACKENUM} narrowed one.
  The kind half is NOT redundant with `etid >= 0` and must not simply be
  dropped: `set of TCol` leaves LastTypeSemId holding the ELEMENT's id, so the
  kind test is the only thing stopping a set from inheriting a member name and
  printing `cRed` for a bitset.

  So the test narrows instead of disappearing, and it asks the ENUM rather than
  a list of kinds -- there is no second table here to drift out of step with
  EnumStorageTypeKind, because this IS EnumStorageTypeKind. Enumerating
  [tyInteger, tyUInt8, tyUInt16, ...] would have worked today and rotted at the
  next width, which is the failure mode TypeIsAnyString's header records. }
function EnumKindMatches(tk: TTypeKind; etid: Integer): Boolean;
begin
  Result := (etid >= 0) and (tk = EnumStorageTypeKind(etid));
end;

{ The same test, generalised to every SEMANTIC IDENTITY family: is the type
  just declared actually the one `sem` names, or is `sem` merely the window
  channel's leftover from something NEARBY?

  This is the obligation the identity design is under, in one function. A bare
  "is there an identity" read hands `set of TCol` its ELEMENT's member names,
  because parsing the element is what filled the channel -- and the kind test
  is the only thing that stops it, exactly as EnumKindMatches's header says.
  Every family has to answer it, so every family answers it HERE rather than at
  the carry sites, where the copies would drift.

  Delegating per family rather than enumerating kinds, for the reason
  EnumKindMatches gives: a list of kinds is right today and rots at the next
  width. The boolean arm asks BoolStorageTypeKind, which is the one place the
  three widths map to kinds, so there is no second table.
  decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
function SemKindMatches(tk: TTypeKind; sem: Integer): Boolean;
begin
  if SemIsBool(sem) then Result := tk = BoolStorageKindOf(sem)
  else Result := EnumKindMatches(tk, SemEnumOf(sem));
end;

procedure ParseEnumMembers(etid: Integer);
{ The member list of an enum type: CurTok is on '(' at entry, past ')' at exit.
  Lifted out of ParseTypeSection so the ANONYMOUS form (`var c: (red, green)`,
  legal wherever a type is expected) parses through the same code as the named
  one -- an enum with explicit ordinals, holes and scoping is not a grammar to
  keep two copies of.
  EnumTypeScoped[etid] must already be set by the caller: it is read from the
  token position of the '(' and an anonymous enum has no name to scope under. }
var ordinal, hiVal, enumNOff, enumNLen, packHere: Integer;
    enumNm: AnsiString;
    done: Boolean;
begin
  { The {$PACKENUM} in force AT THE '(' -- CurTok is on it at entry, so TokPos-1
    is its index, the same position EnumTypeScoped is read from. }
  packHere := TokPackEnum[TokPos - 1] and (PACKENUM_MPLUS - 1);
  Next; ordinal := 0;
  done := False;
  { True and False can name members of a scoped enum: they are said with the
    type's name in front. FPC's own TUseBoolStrs is one. }
  while ((CurTok.Kind = tkIdent) or
         (EnumTypeScoped[etid] and (CurTok.Kind in [tkTrue, tkFalse]))) and not done do
  begin
    { Optional explicit ordinal: `(a = 1, b = 5, c)` -- a value sets the
      member's ordinal; the next valueless member continues from value+1
      (FPC semantics).

      BOTH spellings, unconditionally. FPC splits them by mode -- `=` in
      {$mode delphi}, `:=` in {$mode objfpc} -- but they are one concept with
      two surface tokens, and gating the second on a mode would be a second
      path for the same thing (normalise-dont-special-case). pxx's dialect is
      lax by default with FPC-parity strictness behind per-feature flags, so
      accepting a form FPC would reject in the other mode is explicitly not a
      defect here (the FPC-parity ceiling in CLAUDE.md). This is what lets
      FPC's own globtype.pas tmsgstate parse. }
    enumNOff := Tokens[TokPos-1].SOffset; enumNLen := Tokens[TokPos-1].SLen;
    enumNm := CurTok.SVal;
    Next;
    if (CurTok.Kind = tkEq) or (CurTok.Kind = tkAssign) then
    begin
      Next;                 { consume '=' or ':=' }
      hiVal := ordinal;     { the implicit next ordinal }
      ordinal := ConstEval; { explicit ordinal value }
      { A jump off the implicit 0..n-1 sequence makes the enum non-contiguous --
        for-in over the TYPE is then invalid (FPC, tforin20) and
        ordinal<->position no longer coincide. }
      if ordinal <> hiVal then EnumTypeHasHoles[etid] := True;
    end;
    AddEnumVal(enumNOff, enumNLen, ordinal);
    if not EnumTypeScoped[etid] then
      { An unscoped member is reachable as a bare name, and it used to become a
        plain Integer const -- so it arrived at an assignment carrying nothing but
        its ordinal, and `aColor := banana` silently stored TFruit's 1 as green
        (tenum4). Tag the const with its enum so the identity survives the lookup. }
      SymSemId[AddConst(enumNm, tyInteger, ordinal)] := etid;
    Inc(ordinal);
    if not Eat(tkComma) then done := True;
  end;
  Expect(tkRParen, ')');
  EnumTypeValCount[etid] := EnumValCount - EnumTypeValBase[etid];
  FreezeEnumStorageSize(etid, packHere);
end;


{ BareStringKind -- what a bare scalar `string` IS -- moved to util.inc beside
  RealTypeKind, its sibling one-answer helper, so that SizeOf's table can reach
  it too. It had TWO callers here (ParseTypeKind for a written `string`, and the
  `resourcestring` path, which is handed no type to parse) whose comment already
  said they MUST agree -- hardcoding tyString in the second gave a frozen 8.4 MB
  buffer behind a `^string` that means ^AnsiString, which read as an empty string
  and then segfaulted on the deref. BuiltinTypeNameTk was a THIRD caller that
  never asked, which is bug-p-sizeof-string-disagrees-with-the-storage-string-actually-gets. }

function BuiltinTypeNameNeedsDecl(const nm: AnsiString): Boolean;
{ The builtin type names whose arm in ParseTypeKind below sets something a
  TTypeKind cannot carry: `shortstring` a CAPACITY, `textfile` a RECORD ID,
  the three pointer names a POINTEE. They are exactly the names that cannot
  live in the side-effect-free table BuiltinScalarTypeKind /
  BuiltinTypeNameTk share, which is why `SizeOf(ShortString)` and the other
  four answered `SizeOf: unknown type or variable` while `var v: N` accepted
  every one of them and gave the right width.

  THIS LIST HOLDS NAMES, NEVER WIDTHS -- that distinction is the whole point.
  A fifth name-to-width table is what
  bug-p-sizeof-of-a-type-name-is-settled-against-a-kind-that-cannot-express-the-size
  forbids, and it is the drift BuiltinTypeNameTk's header already records three
  times (`Real`, bare `string`, `Extended`): a size written down twice diverges
  the moment one copy is edited. Here SizeOf re-parses the name through
  ParseTypeKind and sizes whatever comes back, so the arms below stay the only
  place a width is decided and a change to one is picked up with no edit here.
  The residual failure mode is omission -- a SIXTH such name added below and
  not added here -- and `test_sizeof_of_a_builtin_type_name.pas` is aimed at
  exactly that, asserting SizeOf(N) = SizeOf(v) as a RELATION for each name
  rather than any constant. }
begin
  Result := CaseEqual(nm, 'shortstring') or CaseEqual(nm, 'textfile')
         or CaseEqual(nm, 'file')
         or CaseEqual(nm, 'pchar') or CaseEqual(nm, 'pansichar')
         or IsPWideCharTypeName(nm);
end;

{ A SUBRANGE'S BOUNDS DO NOT HAVE TO BE LITERALS, and until 2026-09-05 this
  compiler required them to be. Both of the type-level subrange arms keyed on a
  TOKEN KIND -- tkInteger, tkMinus, tkString -- so a bound that was a NAME never
  reached them: it fell through to the tkIdent arm, which asks "is this a type",
  finds a constant, and reports `unknown type: sat`. Seven spellings, one rule,
  all seven accepted by fpc 3.2.2 and all seven refused here:

    type T = sat..sun          var v: sat..sun        record f: sat..sun; end
    set of sat..sun            function g: TW         a parameter of that type
    type T = Lo..Hi (named integer consts)            type T = False..True

  The failing bounds are enum members, named ordinal constants and True/False --
  i.e. every CONSTANT that is not spelled as a literal. The cluster label said
  "enums/subranges" and enums are only the most visible victim; the mechanism is
  the token test.

  The ARRAY INDEX parser never had the bug (`array[sat..sun]` always worked)
  because it goes straight to ConstEvalOrdBound with no literal guard, and that
  is the shape copied here: ConstEvalOrdBound already folds a named bound AND
  publishes what it was, through CEOrdTk (tyChar / tyBoolean / an unsigned kind)
  and CEEnumId (the enum type id when the value is a member). Nothing new had to
  be able to evaluate anything; the two arms simply never asked.

  The discriminator is the `..` AFTER THE BOUND -- the same peek the array-index
  parser uses to tell `array[TEnum]` from `array[lo..hi]`.

  IT WAS DELIBERATELY NARROWED TO A BARE IDENTIFIER, and the corpus has since
  produced the shape that narrowing excluded. The 2026-09-05 note read: "not a
  qualified `TEnum.member` and not an expression bound like `Lo+1..Hi`, because
  those are not among the shapes measured to matter". A CALL-SHAPED bound is now
  measured to matter: FPC's own compiler writes

      TCGNonRefLoc = low(TCGLoc)..pred(LOC_CREFERENCE);      { cgbase.pas:63 }

  and pxx answered `unknown type: low` -- the identical symptom the paragraph
  above describes, one spelling further out, because `low ( TE ) ..` puts three
  tokens between the identifier and the `..` and a two-token peek cannot see it.
  cgbase is `uses`d by most of FPC's compiler, so this one line is in front of
  a large part of the corpus (umbrella-pxx-compiles-fpc-itself).

  AND AGAIN NOTHING NEW HAD TO EVALUATE ANYTHING. ConstEvalOrdBound already
  folds `low(T)`, `high(T)`, `pred(x)` and `succ(x)` correctly -- measured
  against fpc through the array-index door, which has no guard:
  `array[low(TE)..pred(ec)] of Integer` compiles and indexes right, and always
  did. Only the PEEK was missing, in the one arm that has a peek.

  So the second bound-shape test is name-independent on purpose: it takes the
  MATCHING close paren and asks what follows it, rather than listing `low`,
  `high`, `pred`, `succ`. A list would be a fifth place that has to know which
  intrinsics fold, and ConstEvalOrdBound is already the one place that knows;
  a name it cannot fold gets its own diagnostic there rather than a wrong
  branch here. Nothing but a subrange can put `ident ( ... ) ..` in a type
  position, so the wider test cannot steal a spelling from anything.

  WHAT THIS FUNCTION IS NOT: the literal-token shapes (`1..5`, `-3..3`,
  `'a'..'z'`) are dispatched by ParseTypeKind's own `case` at tkInteger /
  tkMinus / tkString and never come here. This is only the half a `case` on
  CurTok.Kind CANNOT decide, which is why it exists at all. It was named
  SubrangeStartsHere and carried that half too -- and had NO CALLER, because
  both live sites had inlined their own copy of the peek. A function that
  states the rule while the rule is enforced somewhere else is the decoy this
  file's own comments keep warning about, so it is one routine with one caller
  now, and the name says which half it owns. }
function SubrangeIdentBoundStartsHere: Boolean;
var k, depth: Integer;
begin
  { True and False are NOT tkIdent -- the lexer gives them tkTrue/tkFalse of
    their own -- so a guard written only for identifiers misses `False..True`,
    which is why that spelling outlived the first version of this fix by one
    measurement. The `..` peek is required for them too, not because a bare
    `True` could name a type but because the guard should have one rule. }
  Result := ((CurTok.Kind = tkIdent) or (CurTok.Kind = tkTrue) or
             (CurTok.Kind = tkFalse)) and
            (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDotDot);
  if Result then Exit;
  { `low(TCGLoc)..` -- walk to the paren that closes this one and look past it.
    Bounded by TokCount, so an unbalanced source runs out rather than away. }
  if (CurTok.Kind <> tkIdent) or (TokPos >= TokCount) or
     (Tokens[TokPos].Kind <> tkLParen) then Exit;
  depth := 0;
  k := TokPos;
  while k < TokCount do
  begin
    if Tokens[k].Kind = tkLParen then Inc(depth)
    else if Tokens[k].Kind = tkRParen then
    begin
      Dec(depth);
      if depth = 0 then
      begin
        Result := (k + 1 < TokCount) and (Tokens[k + 1].Kind = tkDotDot);
        Exit;
      end;
    end;
    Inc(k);
  end;
end;

function ParseSubrangeTail: TTypeKind;
{ Consumes `lo .. hi` and answers the type the subrange is STORED in, with the
  bounds left in LastTypeSubLo/Hi and LastTypeIsSub set. The single body behind
  every subrange spelling -- the two arms it replaces each carried their own
  copy and each carried a comment saying the other must be kept in step, which
  is the shape normalise-dont-special-case is about. }
var tkLo: TTypeKind; eidLo: Integer;
begin
  LastTypeSubLo := ConstEvalOrdBound;
  tkLo := CEOrdTk; eidLo := CEEnumId;
  Expect(tkDotDot, '..');
  LastTypeSubHi := ConstEvalOrdBound;
  LastTypeIsSub := True;
  if eidLo >= 0 then
  begin
    { An ENUM subrange carries the enum IDENTITY, not just a width: `case d of
      mon:` resolves its members through it, and it is the pair an enum-valued
      expression already carries (tyInteger PLUS an id) -- the same convention
      the array-index arm records in LastArrIdxEnumId. }
    LastTypeSemId := eidLo;
    Result := tyInteger;
  end
  else if tkLo = tyChar then Result := tyChar
  else if tkLo = tyBoolean then Result := tyBoolean
  else
    { …and STORE it in the narrowest ordinal that spans it. A char subrange
      keeps tyChar: its storage is already one byte and its VALUES must stay
      chars. See SubrangeStorageTk. }
    Result := SubrangeStorageTk(LastTypeSubLo, LastTypeSubHi);
end;

{ ParseTypeKind proper is ParseTypeKindInner; this wrapper exists only to
  save and restore QualTypeOwnerCi.

  The global has to survive INTO the inner call, because two callers strip a
  `TOwner.` qualifier themselves before handing the bare member name over --
  Default() and SizeOf(), both in pasparser_expr.inc -- so the inner function
  cannot simply clear it on entry or their owner would be lost. It equally must
  not survive OUT: it widens alias visibility, so a value left behind would let
  a later unqualified lookup see some class's private alias. Save, let the inner
  body set it if it consumes a qualifier of its own, restore on the way out --
  which also makes it correct under the recursion the inner body does for
  `file of T` and element types.
  regression-test-core-test-record-nested-type-section }
procedure ResetLastTypeChannel;
{ Every LastType* channel a type parse hands to AllocVar and friends, cleared.
  ParseTypeKindInner's own preamble, lifted so a SYNTHESISED declaration (a
  hidden temp typed from an alias, BuildDisposeStmt) starts from the same
  clean channel a parsed one does. }
begin
  LastTypeRecId := REC_NONE;
  LastTypeAlias := -1;
  LastTypePointerElemTk := tyUnknown;
  LastTypePointerStrElemTk := 0;
  LastTypePointerStrCap := 0;
  LastTypeStrElemTk := tyUnknown;
  LastTypePointerElemRec := REC_NONE;
  LastTypePointerAlias := -1;
  LastTypePointerElemArrAi := -1;
  LastTypePointerElemAlias := -1;
  LastTypePointerDepth := 0;
  LastTypePointerBaseTk := Ord(tyUnknown);
  LastTypePointerBaseRec := REC_NONE;
  LastTypeProcSig := -1;
  LastTypeSemId := -1;
  LastTypeStrCap := 0;
  LastTypeFileRecSize := 0;
  LastTypeFileElemTk := 0;
  LastTypeDynElemRowLen := 0; LastTypeDynElemRowLo := 0; LastTypeDynElemRowAi := 0;
  LastTypeIsSub := False; LastTypeSubLo := 0; LastTypeSubHi := 0;
end;

procedure LoadPointerAliasChannel(aliasIdx: Integer);
{ The pointer-alias arm of ParseTypeKindInner: load the LastTypePointer*
  channel from alias `aliasIdx`, so a following AllocVar('', tyPointer) records
  exactly what `var p: <that alias>` records. One body for the parsed name and
  for a hidden temp typed from a call's result alias (BuildDisposeStmt). }
begin
  LastTypePointerElemTk := IntToTypeKind(AliasElemTk[aliasIdx]);
  LastTypePointerElemRec := AliasElemRec[aliasIdx];
  { The alias may still be an unresolved FORWARD (`PNode = ^TNode` ahead
    of TNode): its element is REC_NONE right now and only
    ResolvePendingPointerAliases fills it in. Record which alias this was
    so a field declared here can be re-read then. }
  LastTypePointerAlias := aliasIdx;
  { as `^T` leaves them: the bounds of what it points at }
  LastTypeIsSub := AliasPtrIsSub[aliasIdx];
  if LastTypeIsSub then
  begin
    LastTypeSubLo := AliasSubLo[aliasIdx];
    LastTypeSubHi := AliasSubHi[aliasIdx];
  end;
  LastTypePointerElemArrAi := AliasPtrElemArrAi[aliasIdx];
  LastTypePointerElemAlias := AliasPtrElemAlias[aliasIdx];
  LastTypePointerDepth := AliasPtrDepth[aliasIdx];
  LastTypePointerBaseTk := AliasPtrBaseTk[aliasIdx];
  LastTypePointerBaseRec := AliasPtrBaseRec[aliasIdx];
  { ...and the pointee's string width, so `var p: PWStr` stamps it
    on the symbol and Length(p^) counts characters. An alias is
    where a pointer type is almost always spelled, so without this
    the capture above reaches nothing. }
  LastTypePointerStrElemTk := AliasPtrStrElemTk[aliasIdx];
  LastTypePointerStrCap := AliasPtrStrCap[aliasIdx];
  LastTypeProcSig := AliasProcSig[aliasIdx];
end;

function ParseTypeKindInner: TTypeKind; forward;

procedure RecordPendingPtrTarget(const nm: AnsiString);
{ Park one pointee name the PtrElemDepth hatch is about to let through, so the
  end of the parse can ask whether it ever became a type. The hatch has to
  tolerate an unknown name -- `PNode = ^TNode;` above TNode is how every linked
  node in Pascal is spelled -- but it tolerated it FOREVER, and that is the
  defect: `PNever = ^TNeverDeclared` compiled clean and `SizeOf(p^)` answered 4,
  which is TypeStorageSize(tyUnknown) rather than any size at all. 4 is also
  sizeof(Integer), so the collision is the one CLAUDE.md names -- a blank answer
  wearing a plausible value.

  DEDUPED on the name, and not for speed: `PNode = ^TNode` in a unit included by
  forty others records the same unresolved name once per parse of the include,
  and the cap below would then be a function of include depth rather than of how
  many distinct names a program leaves open.

  The class scope goes with it because ParseTypeKindInner's own lookup asks
  FindNestedType against ParsingClassBodyCi and MethImplOwnerCi before it asks
  the flat table, and a drain that did not carry them would re-ask a NARROWER
  question than the one that failed -- i.e. would refuse a nested type that
  resolves perfectly well. }
var i: Integer;
begin
  if PendPtrCount >= MAX_PENDING_PTRTARGETS then Exit;
  for i := 0 to PendPtrCount - 1 do
    if (PendPtrClassCi[i] = ParsingClassBodyCi) and
       (PendPtrMethCi[i] = MethImplOwnerCi) and
       CaseEqual(GetTokenStrFromRaw(PendPtrNOff[i], PendPtrNLen[i]), nm) then Exit;
  PendPtrNOff[PendPtrCount]    := TokCharLen;
  PendPtrNLen[PendPtrCount]    := Length(nm);
  PendPtrLine[PendPtrCount]    := CurTok.Line;
  PendPtrTok[PendPtrCount]     := TokPos - 1;
  PendPtrClassCi[PendPtrCount] := ParsingClassBodyCi;
  PendPtrMethCi[PendPtrCount]  := MethImplOwnerCi;
  for i := 1 to Length(nm) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
    TokChars[TokCharLen] := nm[i];
    Inc(TokCharLen);
  end;
  Inc(PendPtrCount);
end;

function PendingPtrTargetResolved(i: Integer): Boolean;
{ Did the parked name become a type by the end of the parse? Every arm here is
  one ParseTypeKindInner asks for an identifier in type position, in the same
  order, and the set is deliberately WIDER than what ResolvePendingPointerAliases
  can repair: that pass only fixes classes, records, named arrays and pointer or
  record aliases, while a forward `^T` to an ENUM, a SUBRANGE or a plain scalar
  alias is legal, compiles and runs today and is repaired by nobody -- it simply
  never needed repairing. Measured 2026-09-06 against fpc 3.2.2: all three of
  those spellings print the same value under both compilers. Asking "was this
  row repaired" instead of "is this name a type" would have refused all three.

  The builtin scalar names are absent on purpose: they resolve far above the
  hatch, so a row carrying one cannot exist. }
var nm: AnsiString;
begin
  nm := GetTokenStrFromRaw(PendPtrNOff[i], PendPtrNLen[i]);
  PendingPtrTargetResolved := True;
  { ClassDeclaresTypeNamed and NOT FindNestedType, which is what these two arms
    asked until 2026-09-09. AddNestedType registers only CLASS-LIKE nested types,
    so FindNestedType answers -1 for a nested plain alias, pointer alias,
    subrange or procedural type -- and the flat arms below cannot cover them
    either, because FindTypeAlias filters candidates through AliasVisibleHere,
    which reads ParsingClassBodyCi. THIS DRAIN RUNS AT THE UNIT'S CLOSING `end.`,
    where ParsingClassBodyCi IS -1, so FindTypeAlias correctly reports that a
    nested alias is not visible FROM HERE and the row was refused. Every arm was
    working; none of them was asking the question this row is about.
    Observable: inside a class or record `type` section, `PA = ^PB; PB = ^LongInt;`
    was refused with `forward type not resolved: PB` while the identical pair at
    unit level compiled, and so did a forward to a nested RECORD, ARRAY or ENUM --
    those three resolve through IsRecordType / FindArrayType / FindEnumType, which
    carry no owner column and are therefore asked UNSCOPED. Five kinds passing and
    three failing is the per-table shape ClassDeclaresTypeNamed's own header
    describes, from the other side.
    That predicate is exactly this question -- "does this class, or an ancestor,
    declare a type of this name" -- it consults FindNestedType FIRST so nothing
    that resolved before can stop resolving, and it walks the ancestor chain,
    which these arms did not.
    bug-p-a-forward-pointer-in-a-class-type-section-is-not-resolved }
  if (PendPtrClassCi[i] >= 0) and ClassDeclaresTypeNamed(PendPtrClassCi[i], nm) then Exit;
  if (PendPtrMethCi[i] >= 0) and ClassDeclaresTypeNamed(PendPtrMethCi[i], nm) then Exit;
  if IsClassType(nm) then Exit;
  if FindUClass(nm) >= 0 then Exit;
  if IsRecordType(nm) <> REC_NONE then Exit;
  if FindTypeAlias(nm) >= 0 then Exit;
  if FindEnumType(nm) >= 0 then Exit;
  if FindArrayType(nm) >= 0 then Exit;
  if FindCTypedef(nm) >= 0 then Exit;
  PendingPtrTargetResolved := False;
end;

procedure DrainPendingPtrTargets(fromIdx: Integer);
{ Called at the closing `end.` of EACH COMPILATION UNIT -- ParseUnit passes the
  mark it took on entry, ParseProgram passes 0 -- beside the goto-label check,
  which is the same shape of question: a name the parse was allowed to defer and
  nobody ever supplied.

  NOT at the end of the type section, where ResolvePendingPointerAliases and
  DrainPendingConstraints run, and the two reasons are both measured:
    - `var p: ^TRec` and `const P: ^TRec = nil` are not inside a type section at
      all. They are how tgeneric83 and tgeneric85 write it, so a type-section
      drain would not see the rows this exists for.
    - `type PRec = ^TRec;` in one type section with `TRec` in the NEXT one is
      refused by fpc (`Forward type not resolved`) and compiles and prints the
      right answer under pxx. Accepting what fpc rejects is not a defect, so a
      section-end drain would be a regression bought for nothing.

  AND NOT ONCE, AT THE PROGRAM'S END, WHICH IS HOW THIS SHIPPED THE FIRST TIME
  AND HAD TO BE REVERTED (393fe0184 -> d11b8a1a9). That asks the name question
  from the PROGRAM's scope, and a type declared in a unit reached only
  transitively is not visible there: `uses syncobjs` was refused over palsync's
  `PMutex = ^TMutex;` sitting four lines above its own record, while `uses
  palsync` directly compiled. The argument for end-of-parse quoted above is
  about ORDER and is correct; the thing that actually varies is SCOPE, and a
  drain point decides both. `fromIdx` makes the pair stack-disciplined, which is
  what nested `uses` needs -- ParseUnit recurses, so an inner unit's rows are
  parked above the outer unit's mark and drain in the inner unit's own scope.

  ErrorAt, not Error: the parser is standing on a closing `end.`, so the `near:`
  window would splice that unit's last tokens onto a message about a declaration
  hundreds of lines up. The same reason ConstraintError exists. THE FILE IS IN
  THE MESSAGE TEXT because ErrorAt prints a line and no file, and a parked
  diagnostic naming a line without its file points at a REAL line in the WRONG
  file: `pascal26:26` here meant palsync.pas:26 and was read against
  syncobjs.pas:26, which is inside a comment block. }
var i: Integer; nm, whence: AnsiString;
begin
  for i := fromIdx to PendPtrCount - 1 do
    if (PendPtrNLen[i] > 0) and not PendingPtrTargetResolved(i) then
    begin
      nm := GetTokenStrFromRaw(PendPtrNOff[i], PendPtrNLen[i]);
      { A GENERIC's bare name is the interesting half of this population and it
        deserves its own sentence: `PTest = ^TTest` where TTest is a template is
        not a typo and not a missing declaration, so "never declared as a type"
        would send the reader looking for something that is right there. This is
        the tgeneric83/84/85 shape, and fpc says the same thing in its own words
        ("Generics without specialization cannot be used as a type").
        THE BARE NAME INSIDE THE TEMPLATE'S OWN BODY MEANS THE CURRENT
        INSTANTIATION, is legal, and must stay legal -- `generic TNode<T> =
        record next: ^TNode; end` is how a generic linked node is spelled, and it
        compiles and runs under both compilers (measured 2026-09-06). It does not
        reach here, and the reason is NOT that the template registers its bare
        name: it does not, which is exactly why the arm above fires for a use
        OUTSIDE the body even when the template is specialized elsewhere. It is
        that SpecializeTemplate REWRITES the template's own name inside the body
        to the specialization's name before that body is ever parsed (the
        `CaseEqual(s, SpecializeTemplateName)` arm in pasparser_generic.inc), so
        by the time the hatch could see it the token says `TNode$LongInt`.
        An UNSPECIALIZED template's body is never parsed at all, so a bad pointee
        in one is not diagnosed here either -- fpc does diagnose that; we do not,
        and that is the template model, not this list. }
      whence := PasSrcOfTok(PendPtrTok[i]);
      if Length(whence) > 0 then whence := ' (in ' + whence + ')' else whence := '';
      if FindNameableTemplate(nm, -1) >= 0 then
        ErrorAt(PendPtrLine[i], '`' + nm + '` is a generic and cannot be used as '
                + 'a type on its own -- `^' + nm + '` needs a specialization'
                + whence)
      else
        ErrorAt(PendPtrLine[i], 'forward type not resolved: `' + nm +
                '` is used as the target of a `^` and is never declared as a type'
                + whence);
    end;
  PendPtrCount := fromIdx;
end;

{ `class of TFoo` where a type is written (`var c: class of TFoo`): the same as
  naming it in a type section first. Leaves CurTok on that hidden name. }
procedure NameAnonymousClassRef;
var ci: Integer; nm, hidden: AnsiString;
begin
  Next;
  Expect(tkOf, 'of');
  if CurTok.Kind <> tkIdent then Error('expected base class after class of');
  nm := CurTok.SVal;
  ci := FindUClass(nm);
  if (ci < 0) and CaseEqual(nm, 'TObject') then begin CurTok.SVal := 'TClass'; Exit; end;
  if ci < 0 then
  begin
    ci := AddUClass(NestStrOff(nm), Length(nm));
    UClsForward[ci] := True;
  end;
  hidden := '__classof_' + MangleSuffix(ci);
  if FindTypeAlias(hidden) < 0 then
    RegisterClassRefAlias(NestStrOff(hidden), Length(hidden), REC_UCLASS_BASE + ci);
  CurTok.SVal := hidden;
end;

function ParseTypeKind: TTypeKind;
var savedQTO: Integer; savedDistinct: Boolean;
begin
  savedQTO := QualTypeOwnerCi;
  { DeclDistinctNow BELONGS TO THE DECLARATION, NOT TO ITS RIGHT-HAND SIDE.
    `type TMyB = type byte` sets it before the RHS is parsed, and the RHS may
    itself commit alias rows -- EnsureBuiltinPtrAlias mints one for a builtin
    pointer name, and the pending-forward resolver commits others. AliasCommit
    CONSUMES the flag, so without this the first row registered inside here
    would eat it and the declaration's own row would come out ordinary, or
    worse, an unrelated implicit row would come out distinct. Cleared for the
    inner parse and restored after, which is the same wrapper shape
    QualTypeOwnerCi above uses and for the same class of reason.
    bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  savedDistinct := DeclDistinctNow;
  DeclDistinctNow := False;
  if (CurTok.Kind = tkClass) and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkOf) then NameAnonymousClassRef;
  ParseTypeKind := ParseTypeKindInner;
  QualTypeOwnerCi := savedQTO;
  DeclDistinctNow := savedDistinct;
end;

{ PARSE A TYPE AND CAPTURE ITS SIZING COMPANIONS IN ONE EXPRESSION.

  `SizeOfSlot(tk, cap)` and `TypeStorageSize(tk, recId)` take a kind and a
  companion, and eleven of the thirteen SizeOfSlot call sites take both halves
  from ONE indexed carrier -- `Syms[i].ElemType` with `SymStrCap[i]`, `AliasTk[a]`
  with `AliasStrCap[a]` -- so a mismatched pair is not even expressible there.
  The two that did not are the reason this exists: they called ParseTypeKind and
  then read `LastTypeRecId` / `LastTypeStrCap`, which are GLOBALS that
  ParseTypeKind sets as a side effect and that the NEXT declaration parse
  overwrites. Nothing enforced the window, nothing named it, and neither
  ParseTypeKind nor SizeOfSlot can detect a violation -- a stale cap is a valid
  Integer and produces a plausible width.

  THAT WINDOW HAS ALREADY BEEN VIOLATED ONCE, WITH A SILENT WRONG VALUE.
  `ArrTypeElemStrCap` (defs.inc) exists because `array[..] of string[N]` read the
  cap at a USE of the alias, far from where `string[N]` was parsed, where
  LastTypeStrCap is whatever the last unrelated declaration left behind
  (bug-a-nd-array-function-result-indexes-the-wrong-slot). The fix that worked
  there was a DEDICATED CARRIER, not a tighter window, and this is the same move
  for the parse-time pair: the companions come back through the call that
  produced the kind, so a caller cannot pick them up late.

  It is not decoration at the SizeOf site in particular. There the read sat in an
  `else` arm with `RecSize(LastTypeRecId)` in the `if` arm between the parse and
  the read -- so the cap was captured AFTER an intervening call. RecSize parses
  nothing today, which is the whole character of a route-4 defect: correct until
  some callee it does not control starts parsing.

  refactor-p-the-frozen-string-cap-travels-to-its-sizer-in-a-global-whose-window-nobody-enforces }
function ParseTypeKindSized(var recId, strCap: Integer): TTypeKind;
begin
  ParseTypeKindSized := ParseTypeKind;
  recId  := LastTypeRecId;
  strCap := LastTypeStrCap;
  if PxxDbgEnabled('p.sized') then
    WriteLn('PXXDBG p.sized tk=', Ord(ParseTypeKindSized), ' rec=', recId, ' cap=', strCap);
end;

function ParseTypeKindInner: TTypeKind;
var lo: AnsiString; elemTk: TTypeKind; aliasIdx, ci, tkQUnit: Integer;
    qtOuter, qtNested: Integer;   { `TOuter.TInner` — the nested-type lookup }
    nestCi: Integer;              { the BARE `TInner` lookup, inside TOuter's own body }
    tnUserDecl: Boolean;   { a source/RTL DECLARATION of this name -- alias, record, class, array type or enum -- beats every builtin name }
    childDepth, childBaseTk, childBaseRec: Integer;
    ptrArrAi: Integer;   { `^TFixed`: the pointee's ArrType index, else -1 }
    fileElemTk: TTypeKind;             { `file of T`: T's kind }
    fileElemRec, fileElemCap: Integer; { …its record id, and its `string[N]` capacity }
    ptrPending: Boolean;
    childPtrAlias: Integer;   { `^TP`: the pointee's own pointer-alias index, else -1 }
    wasPacked: Boolean;
begin
  ResetLastTypeChannel;
  { A subrange whose bounds are NAMED (`sat..sun`) or CALL-SHAPED
    (`low(TCGLoc)..pred(LOC_CREFERENCE)`) rather than spelled as literals.
    Checked before the case because `case CurTok.Kind of` cannot dispatch on
    the lookahead that separates either of those from a plain type name. The
    peek used to be inlined here, which is why the function that documented it
    had no caller; see SubrangeIdentBoundStartsHere for the spellings and for
    what the two shapes have in common. }
  if SubrangeIdentBoundStartsHere then
  begin
    Result := ParseSubrangeTail;
    Exit;
  end;
  case CurTok.Kind of
    tkLParen:
    begin
      { ANONYMOUS enum type -- `var c: (red, green, blue);`, a record field, an
        array element. Ordinary Pascal (ISO and FPC both take it); pxx rejected
        it with "unknown type" because the member-list grammar lived only in
        ParseTypeSection's naming path. Same shape as the anonymous record and
        anonymous procedural arms below: mint the unnamed backing and hand back
        the SAME TTypeKind + LastType* the named form produces, so AllocVar,
        the record-field walker and every consumer see no difference.
        Scoping is off by definition -- {$SCOPEDENUMS} makes members reachable
        only as `TName.member`, and there is no TName here. }
      LastTypeSemId := RegisterEnumType(0, 0);
      EnumTypeScoped[LastTypeSemId] := False;
      ParseEnumMembers(LastTypeSemId);
      Result := EnumStorageTypeKind(LastTypeSemId);   { width per {$PACKENUM} }
      Exit;
    end;
    tkInteger, tkMinus, tkString:
    begin
      { ANONYMOUS ordinal subrange -- `var n: 1..5;`, `array[0..2] of 1..5`,
        `record f: 'a'..'z'; end`. The bounds are RETAINED, so {$R+} checks
        stores against them and Low/High answer the subrange rather than the
        base type. Body shared with the named-bound entry above ParseTypeKind:
        this arm and the ParseTypeSection one each used to carry their own copy
        plus a comment telling the reader to keep the other in step. }
      Result := ParseSubrangeTail;
      Exit;
    end;
    tkRecord, tkPacked:
    begin
      { Anonymous inline record type literal — `var x: record ... end;`,
        legal ISO/FPC anywhere a type is expected
        (feature-anonymous-record-type). Mint an unnamed UCls row
        (AddUClass(0,0), the EnsureMethodPtrRec precedent) and parse the
        fields with the shared named-record field parser. `packed` reaching
        here must introduce a record (`packed array` never routed through
        ParseTypeKind before either). }
      wasPacked := CurTok.Kind = tkPacked;
      if wasPacked then
      begin
        BitPackNext := PackedIsBit;
        Next;
        if CurTok.Kind = tkArray then begin Dec(TokPos); RefuseBitPackedArray; Inc(TokPos); end;
        Expect(tkRecord, 'record');
      end
      else
        Next;
      ci := AddUClass(0, 0);
      UClsParent[ci] := -1;
      UClsIsRecord[ci] := True;
      ParseRecordFields(ci, wasPacked, False);
      LastTypeRecId := REC_UCLASS_BASE + ci;
      Result := tyRecord;
      Exit;
    end;
    tkProcedure, tkFunction:
    begin
      { ANONYMOUS procedural type — `cb: procedure(l: LongInt)` written inline,
        as a record field, a var, a parameter or an array element, with no named
        alias. Ordinary Pascal, and FPC takes it; pxx rejected it outright
        because the grammar lived only in ParseTypeSection's naming path.
        Same shape as the anonymous inline record arm above: parse it here, mint
        the unnamed backing (a body-less Procs[] signature, the AddUClass(0,0)
        analogue), and hand back the same TTypeKind + LastType* the named alias
        would have produced — so every consumer (AllocVar, the record-field
        walker, the call sites gating on SymProcSig) sees no difference between
        the inline form and the aliased one.
        bug-a-an-anonymous-procedural-type-is-not-accepted }
      aliasIdx := ParseProcTypeSignature;
      if (CurTok.Kind = tkOf) or IsNestedTypeTail then
      begin
        { `of object` — a method pointer: a 16-byte {Code,Data} value, so the
          type kind is the shared method-pointer RECORD, exactly as
          RegisterMethodPtrTypeAlias sets it for the named form. }
        Next;
        if CurTok.Kind = tkIdent then Next;   { consume `object` }
        EatProcTypeCallConv(aliasIdx);
        LastTypeRecId := EnsureMethodPtrRec;
        LastTypeProcSig := aliasIdx;
        Result := tyRecord;
      end
      else
      begin
        { a plain procedural value is a code address — the pointer alias shape
          RegisterProcTypeAlias uses (tyPointer, depth 1, unknown pointee). }
        EatProcTypeCallConv(aliasIdx);
        LastTypePointerDepth := 1;
        LastTypeProcSig := aliasIdx;
        Result := tyPointer;
      end;
      Exit;
    end;
    tkCaret:
    begin
      Next;
      { `^TArr` where TArr is a named array type, FIXED or DYNAMIC. An array alias is not
        in the scalar alias table, so ParseTypeKind falls through its
        unknown-name default and answers tyInteger — the pointee then had a
        4-byte stride whatever its real element was, so `p^[i]` over
        `array[0..3] of Int64` read halves of the wrong elements and over an
        array of records read the wrong field, silently. Take the element shape
        from the ArrType entry, as the function-result and record-field paths
        already do, and keep the alias so the extent is still knowable.
        (A FORWARD `PA = ^TA` ahead of TA's own declaration is not covered — the
        entry does not exist yet — and falls back to the old default.) }
      ptrArrAi := -1;
      if CurTok.Kind = tkIdent then ptrArrAi := FindArrayType(CurTok.SVal);
      if ptrArrAi >= 0 then
      begin
        elemTk := IntToTypeKind(ArrTypePointeeTk(ptrArrAi));
        LastTypeRecId := ArrTypePointeeRec(ptrArrAi);
        Next;   { consume the alias name ParseTypeKind would have eaten }
      end
      else
      begin
        Inc(PtrElemDepth);          { a forward element name is legal here — see PtrElemDepth }
        PtrTargetPending := False;
        elemTk := ParseTypeKind();
        Dec(PtrElemDepth);
      end;
      ptrPending := PtrTargetPending and (ptrArrAi < 0);
      PtrTargetPending := False;
      childDepth := LastTypePointerDepth;
      childBaseTk := LastTypePointerBaseTk;
      childBaseRec := LastTypePointerBaseRec;
      { ...and, in the same one-statement window, WHICH named pointer alias the
        pointee was: the ParseTypeKind that produced elemTk has just returned,
        so LastTypePointerAlias still describes the POINTEE and is about to be
        overwritten by this arm's own answer. `TPP = ^TP` is the shape, and
        without this `pp^^[i]` had no way to learn that the middle level is a
        TP -- it segfaulted for three element kinds and silently wrote the
        wrong slot for the fourth. }
      childPtrAlias := LastTypePointerAlias;
      if (childPtrAlias < 0) and (elemTk <> tyPointer) then
        childPtrAlias := PtrLinkOfSem(elemTk, LastTypeSemId);
      if (LastTypeProcSig >= 0) and (elemTk = tyRecord) then childPtrAlias := LastTypeAlias;
      LastTypeProcSig := -1;       { the pointer itself is not callable }
      LastTypePointerElemTk := elemTk;
      { The pointee's managed-string WIDTH, captured in the ONE window where it
        is knowable: the ParseTypeKind that produced elemTk has just returned,
        so LastTypeStrElemTk still describes it. This is the only general `^T`
        site -- every other arm that sets LastTypePointerElemTk names a BUILTIN
        pointer type (PChar, PWideChar, PPChar, TClass, TObject), none of which
        can have a managed-string pointee -- so the width needs capturing here
        and nowhere else, even though the pointee KIND is set on 29 paths.
        Normalised like its siblings: 0 means "the pointee is not a managed
        string", never "narrow". feature-unicodestring-model }
      LastTypePointerStrElemTk := 0;
      if elemTk = tyAnsiString then
      begin
        if LastTypeStrElemTk = tyWideChar then LastTypePointerStrElemTk := Ord(tyWideChar)
        else LastTypePointerStrElemTk := Ord(tyChar);
      end;
      { ...and the FROZEN pointee's CAPACITY, in the same window and for the same
        reason. `p: ^string[8]` recorded the pointee kind and nothing else, so the
        store had no N to clamp to and wrote the SOURCE length -- sixteen chars
        into an eight-char slot, over the neighbour's length prefix, on every
        target and in both modes. A PLAIN frozen `string` pointee stays 0 rather
        than taking DEFAULT_STR_CAP, matching what AllocVar does for SymStrCap:
        0 means "no declared N", one meaning, and the 255 substitution stays
        where it already is.
        bug-a-a-store-through-a-pointer-loses-the-shortstring-capacity-clamp }
      LastTypePointerStrCap := 0;
      if TypeIsFrozenString(elemTk) and (elemTk <> tyString) then
        LastTypePointerStrCap := LastTypeStrCap;
      LastTypePointerElemRec := LastTypeRecId;
      if (elemTk = tyPointer) and (childDepth > 0) then
      begin
        LastTypePointerDepth := childDepth + 1;
        LastTypePointerBaseTk := childBaseTk;
        LastTypePointerBaseRec := childBaseRec;
      end
      else
      begin
        LastTypePointerDepth := 1;
        LastTypePointerBaseTk := Ord(elemTk);
        LastTypePointerBaseRec := LastTypeRecId;
      end;
      LastTypePointerElemArrAi := ptrArrAi;
      LastTypePointerElemAlias := childPtrAlias;
      { `m: ^PM` where the record PM points at is still open: as a named `^PM`,
        which ResolvePendingPointerAliases completes.
        bug-p-a-pointer-to-a-pointer-to-the-record-itself }
      if PasSourceNow and (elemTk = tyPointer) and (childPtrAlias >= 0) and (childPtrAlias < AliasCount) then
        if (AliasTk[childPtrAlias] = Ord(tyPointer)) and (AliasElemRec[childPtrAlias] = REC_NONE) and
           (AliasTargetNLen[childPtrAlias] > 0) and (Tokens[TokPos - 2].Kind = tkIdent) then
        begin
          ptrArrAi := FindTypeAlias('^' + GetTokenStr(TokPos - 2));
          if ptrArrAi < 0 then
          begin
            ptrArrAi := AliasCount;
            RegisterPtrAlias(NestStrOff('^' + GetTokenStr(TokPos - 2)), Tokens[TokPos - 2].SLen + 1,
                             Ord(tyPointer), REC_NONE, Tokens[TokPos - 2].SOffset, Tokens[TokPos - 2].SLen);
            AliasPtrElemAlias[ptrArrAi] := childPtrAlias;
            AliasPtrDepth[ptrArrAi] := LastTypePointerDepth;
            AliasPtrBaseTk[ptrArrAi] := LastTypePointerBaseTk;
            AliasPtrBaseRec[ptrArrAi] := LastTypePointerBaseRec;
          end;
          LastTypePointerAlias := ptrArrAi;
        end;
      { `r: ^TRec` in a record, TRec declared below: as a named `^TRec`, which
        ResolvePendingPointerAliases completes
        bug-p-a-field-that-points-to-a-later-record-cannot-be-dereferenced-twice }
      if PasSourceNow and ptrPending and (Tokens[TokPos - 2].Kind = tkIdent) then
      begin
        ptrArrAi := AliasCount;
        RegisterPtrAlias(NestStrOff('^' + GetTokenStr(TokPos - 2)), Tokens[TokPos - 2].SLen + 1,
                         Ord(elemTk), REC_NONE, Tokens[TokPos - 2].SOffset, Tokens[TokPos - 2].SLen);
        AliasPtrDepth[ptrArrAi] := 1;
        AliasPtrBaseTk[ptrArrAi] := Ord(elemTk);
        LastTypePointerAlias := ptrArrAi;
      end;
      Result := tyPointer;
      Exit;
    end;
    tkInteger_T:
    begin
      lo := CurTok.SVal;
      if CaseEqual(lo, 'shortint') then Result := tyInt8
      else if CaseEqual(lo, 'byte') then Result := tyUInt8
      else if CaseEqual(lo, 'smallint') then Result := tyInt16
      else if CaseEqual(lo, 'word') then Result := tyUInt16
      else if CaseEqual(lo, 'longint') then Result := tyInt32
      else if CaseEqual(lo, 'cardinal') then Result := tyUInt32
      else Result := tyInteger; { Integer }
    end;
    tkLongWord_T: Result := tyUInt32;
    tkBoolean_T: Result := tyBoolean;
    tkChar_T:    Result := tyChar;
    tkString_T:
      { Bare `string`: per-use promotion to managed AnsiString for AGGREGATE
        ELEMENTS only (the token right before `string` is `of`, as in `array of
        string` / `array[..] of string`), in managed-string mode (the default).
        A frozen `string` element is huge inline and can't be a dynarray element,
        so promoting it to a managed handle is what makes `array of string` work
        (bug-string-type-size-mismatch / the PCL list controls). SCALAR `string`
        stays frozen so Str/Val and other frozen-buffer builtins keep working
        (the full string-model arc / tyFixedString handles the rest). `string[N]`
        stays a frozen fixed-length string. }
      if (Tokens[TokPos].Kind = tkLBrack) then
      begin
        { `string[N]` -> frozen fixed-length string (tyFixedString: NativeInt
          length word + N chars, capacity N). We consume our own `[N]` here, so
          Exit before the trailing Next that the simple cases rely on. }
        Next;                          { consume `string` }
        Expect(tkLBrack, '[');
        LastTypeStrCap := ConstEval;
        Expect(tkRBrack, ']');
        { `string[N]`, 1 <= N <= 255, IS tyShortString: FPC's layout, a ONE-BYTE
          length prefix followed by N characters. This is phase 4 of
          feature-p-implement-the-real-tyshortstring-byte-prefix-layout and it
          landed 2026-09-04; the -dPXX_SHORTSTRING scaffolding flag and the
          per-backend TargetHasByteStrPrefixCodegen gate that guarded it are
          both gone, because there is no longer a second mode for them to
          select.

          N > 255 STAYS tyFixedString AND THE BOUND IS LOAD-BEARING, not tidy-up
          waiting to happen. A one-byte prefix cannot count past 255, so the
          wide kind is the only correct answer above it and remains so
          permanently. `lib/rtl/typinfo.pas` declares `TRttiStr = string[256]`
          for exactly this reason: there the cap is a KIND SELECTOR rather than
          a length, FPC rejects the declaration outright, and it sits one past
          the boundary on the side that cannot change. Removing this bound
          changes the RTL's shape underneath the compiler that builds itself.
          Measured 2026-09-04: SizeOf is 21 for string[20] and 256 for
          string[255], both FPC's answers, while string[256] stays 264. }
        if (LastTypeStrCap >= 1) and (LastTypeStrCap <= 255) then
          Result := tyShortString
        else
          Result := tyFixedString;
        Exit;
      end
      else
        { Scalar bare `string` -> managed AnsiString (slice 4p2: managed is the
          default string model). `string[N]`/`shortstring` stay frozen
          tyFixedString; `-uPXX_MANAGED_STRING` keeps everything frozen tyString.
          Answered by BareStringKind so the resourcestring path cannot drift. }
      begin
        Result := BareStringKind;
        { {$H-} makes that answer tyShortString, and a ShortString's CAPACITY
          has no carrier in the kind: `string[N]` sets LastTypeStrCap from N and
          the `shortstring` NAME sets 255 a few arms down. A bare `string` under
          {$H-} is the third spelling of the same type and must set it too --
          without this the kind was already right and the variable was allocated
          with capacity 0, so SizeOf answered 8 for a declaration that had
          correctly become a ShortString. The kind and the capacity are one
          fact and neither is sufficient. }
        if Result = tyShortString then LastTypeStrCap := 255;
      end;
    tkReal_T:     if (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32) then Result := tySingle else Result := tyDouble;
    tkSingle_T:   Result := tySingle;
    tkDouble_T:   Result := tyDouble;
    tkExtended_T: Result := tyDouble;   { Extended aliases Double — see below }
    else
    begin
      lo := CurTok.SVal;
      { Unit-qualified type reference — `sockets.Tin6_addr` (Synapse's
        `TInAddr6 = sockets.Tin6_addr`). Strip the qualifier and resolve the
        member name like a bare type; ConsumeUnitQualifier consumes nothing
        when the prefix is not a compiled unit. Types live in one global
        table, so the qualifier only disambiguates the parse, not the lookup. }
      tkQUnit := -1;
      if (CurTok.Kind = tkIdent) then tkQUnit := ConsumeUnitQualifier(lo);
      if PxxDbgEnabled('a.qual') then WriteLn('PXXDBG a.qual TYPEARM lo=', lo, ' qunit=', tkQUnit,
        ' foa_su=', FindUnitOrAlias('sysutils'), ' foa_py=', FindUnitOrAlias('pylib'),
        ' inunit=', FindUClassInUnit(lo, tkQUnit), ' flat=', FindUClass(lo));
      { lo is now the member name; CurTok sits on it. The unit index is KEPT —
        it used to be dropped on the floor because "types live in one global
        table, so the qualifier only disambiguates the parse, not the lookup".
        That invariant holds only while no two units declare a class of the same
        name, which stops being true the moment sysutils and pylib each declare
        their own `Exception`. Kept and threaded to the class lookup below so
        `var e: sysutils.Exception` means what it says. }

      { CLASS-qualified type reference — `TTest.TRecord`, a type nested inside a class
        body (`TTest = class public type TRecord = record ... end; end;`). A nested type
        section is already parsed and its members registered, but as GLOBAL aliases under
        their BARE name (pxx does not scope class-local types — see the class-body `type`
        branch), so `TRecord` resolved and the qualified spelling did not. Strip the class
        qualifier and resolve the member name, exactly as the unit-qualified path above
        does: the qualifier disambiguates the parse, not the lookup. (tdefault8) }
      if (CurTok.Kind = tkIdent) and (FindUClass(lo) >= 0) and
         (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) and
         (TokPos + 1 < TokCount) and (Tokens[TokPos + 1].Kind = tkIdent) then
      begin
        qtOuter := FindUClass(lo);
        { The member may be an ALIAS rather than a nested class or record -- a
          subrange, a scalar alias, a pointer alias. Those keep their bare name
          and are found through the alias table below, which is owner-scoped, so
          it has to be told which owner was just named. Nested classes/records
          need nothing here: FindNestedType rewrites `lo` to the qualified name.
          regression-test-core-test-record-nested-type-section }
        QualTypeOwnerCi := qtOuter;
        Next;                 { past the class name — CurTok is now '.' }
        Next;                 { past '.'            — CurTok is now the nested type name }
        lo := CurTok.SVal;
        { …and when THAT class declares a nested type of this name, the qualifier
          does not merely disambiguate the parse — it picks which type is meant.
          Two classes may each declare `TInner`, and only the first keeps the bare
          name, so stripping the qualifier and looking the bare name up bound
          `tother.tinner` to touter's — silently, since both are classes and the
          wrong one simply lacks the fields.
          bug-a-duplicate-class-name-check-is-scope-blind }
        qtNested := FindNestedType(qtOuter, lo);
        if qtNested >= 0 then
          lo := GetTokenStrFromRaw(UClsNOff[qtNested], UClsNLen[qtNested]);
        { `tthree.tmid.tleaf` — nesting goes deeper than one level, and this
          consumed exactly one qualifier, so a doubly-nested type could be
          declared and implemented but never NAMED ("unknown type"). Keep
          descending while the next qualifier is itself a nested type of the one
          just resolved; a non-nested member stops the walk and is left to the
          paths below, so an ordinary `TClass.TMember` is unaffected.
          bug-p-a-nested-class-method-implementation-takes-only-one-qualifier }
        while (qtNested >= 0) and
              (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) and
              (TokPos + 1 < TokCount) and (Tokens[TokPos + 1].Kind = tkIdent) and
              (FindNestedType(qtNested, GetTokenStr(TokPos + 1)) >= 0) do
        begin
          qtOuter := qtNested;
          QualTypeOwnerCi := qtOuter;   { deeper qualifier: the owner moves with it }
          Next;               { past the nested type name — CurTok is now '.' }
          Next;               { past '.' — CurTok is the next nested type name }
          lo := CurTok.SVal;
          qtNested := FindNestedType(qtOuter, lo);
          lo := GetTokenStrFromRaw(UClsNOff[qtNested], UClsNLen[qtNested]);
        end;
      end;
      if CaseEqual(lo, 'set') then
      begin
        Next;
        Expect(tkOf, 'of');
        ParseSetElemSpec;
        Result := tySet;
        Exit;
      end;
      { EVERY builtin type NAME below is skipped when a source/RTL alias of that name exists. The
        chain used to run BEFORE the alias table (which is only reached in its final else), so a
        builtin silently WON over a source declaration -- latent for widechar/tdatetime because nobody
        redeclares them, and fatal for PWord, which this compiler declares as ^NativeInt. Guarding each
        branch (rather than reordering) can only ever make an alias WIN, never the reverse: the class,
        record and alias handling in the final else stays reachable exactly as before. See b303/b304. }
      { ...and "alias" was too narrow a reading of "a source declaration". This
        was `FindTypeAlias(lo) >= 0` alone, so an alias beat a builtin name and a
        RECORD did not: with `type Currency = record a, b, c: Integer; end`,
        `SizeOf(Currency)` answered 12 in an expression and 8 inside an array
        bound TEN LINES APART in the same program, and `v: Currency` then refused
        `v.a := 1` with "a value of this type has no members". Self-inconsistent,
        so no oracle is needed to see it is wrong.

        The SizeOf site was fixed first (582e4de09) and consults SIX tables; this
        one consulted one. Same predicate, two places, one narrow -- which is the
        second path that stays broken (normalise-dont-special-case). It asks the
        TYPE tables only: a variable named `Currency` does not make `Currency` a
        type, whereas SizeOf legitimately takes a variable and so checks
        FindVarSym too.

        Widening cannot cost a builtin its name unless something really is
        declared under it, and the guarded-branch shape is unchanged, so this can
        only ever make a DECLARATION win -- never the reverse.
        bug-p-a-user-type-whose-name-shadows-a-builtin-is-unusable }
      tnUserDecl := (FindTypeAlias(lo) >= 0) or (IsRecordType(lo) <> REC_NONE) or
                    (FindUClass(lo) >= 0) or IsClassType(lo) or
                    (FindArrayType(lo) >= 0) or (FindEnumType(lo) >= 0);
      if ((not tnUserDecl) and CaseEqual(lo, 'textfile') or
          (tkQUnit = -2) and (CaseEqual(lo, 'textfile') or CaseEqual(lo, 'text'))) and
         (IORecType('text') <> REC_NONE) then
      begin
        { FPC: TextFile = Text. Resolve to the RTL `text` record — previously
          the unknown name fell through to a 4-byte integer slot. }
        LastTypeRecId := IORecType('text');
        Result := tyRecord;
      end
      else if (not tnUserDecl) and (CaseEqual(lo, 'file')) then
      begin
        { `file of T` and untyped `file` — the classic record-file idiom. Both
          resolve to the RTL `FileRec`, ONE record for every element type,
          exactly as `TextFile` resolves to the one `Text` above. What the
          element type contributes is a WIDTH, not a layout: Seek/FilePos/
          FileSize count in records, and Read/Write move SizeOf(T) bytes. So
          the width travels on LastTypeFileRecSize to whoever allocates, and
          the RECORD ITSELF is shared — a second record type per element would
          buy nothing and cost every RTL routine an overload.
          feature-pascal-typed-and-untyped-files }
        { CONSUME THE NAME HERE, like the `set of` arm above and unlike every
          other arm in this chain: the trailing `Next` the chain does for a
          one-token type name would land on `of` rather than past it, and a
          `file of T` whose `of` was never eaten reads as two types in a row. }
        Next;
        LastTypeFileRecSize := FILE_UNTYPED_RECSIZE;
        if CurTok.Kind = tkOf then
        begin
          Next;
          { This three-line capture WAS the discipline, and it is what
            ParseTypeKindSized generalises: the companions arrive with the kind
            instead of being picked up from globals afterwards. Nothing about
            this site was wrong -- it is the reference form, and now there is one
            place holding the rule rather than two callers each remembering it.
            refactor-p-the-frozen-string-cap-travels-to-its-sizer-in-a-global-whose-window-nobody-enforces }
          fileElemTk := ParseTypeKindSized(fileElemRec, fileElemCap);
          { FPC refuses a REFERENCE-COUNTED element outright ("Type 'ansistring'
            is not allowed as a file element") and it is right to: what would go
            on disk is the pointer, so the file is meaningless the moment the
            program exits. Refuse the same set rather than writing eight bytes
            of address per record. }
          if (fileElemTk = tyAnsiString) or (fileElemTk = tyVariant) or
             (fileElemTk = tyClass) then
            Error('a reference-counted or reference type is not allowed as a file element type');
          if TypeIsFrozenString(fileElemTk) then
            LastTypeFileRecSize := SizeOfSlot(fileElemTk, fileElemCap)
          else
            LastTypeFileRecSize := TypeStorageSize(fileElemTk, fileElemRec);
          LastTypeFileElemTk := Ord(fileElemTk);
          if LastTypeFileRecSize <= 0 then
            Error('file element type has no known size');
        end;
        LastTypeRecId := IORecType('filerec');
        if LastTypeRecId = REC_NONE then
          { --no-default-rtl, or an ESP target, where neither textfile nor
            filerec is compilable: the old refusal is still the honest answer. }
          Error('file types are not supported (use TextFile for text I/O)');
        Result := tyRecord;
        Exit;
      end
      else if (not tnUserDecl) and (CaseEqual(lo, 'shortstring')) then
      begin
        { `shortstring` IS `string[255]` -- one type with two spellings, so it
          takes the SAME kind the `string[N]` arm above hands back. It was
          tyFixedString (8-byte word prefix) while that arm moved to
          tyShortString (one-byte prefix) in phase 4 (`fd186a975`), and the
          two spellings then disagreed about LAYOUT, not merely about SizeOf:
          264 vs 256, data at offset 8 vs offset 1. Values still agreed
          everywhere the compiler copied through a normalising path, which is
          why it read green -- but `var s: ShortString` bound to a `string[255]`
          aliases the raw storage, read the wrong prefix width, and printed
          `Length` = 122511465736197. Ordinary declared source, no diagnostic,
          wrong number.
          The 255 bound is the same one the `string[N]` arm documents: a
          one-byte prefix cannot count past 255, and `shortstring` is exactly
          at it, never over. }
        LastTypeStrCap := 255;
        Result := tyShortString;
      end
      { EVERY side-effect-free builtin scalar name, from the ONE table shared
        with the built-in typecast in pasparser_expr.inc. It used to be ~40
        arms here and a ~12-arm subset there, so a name added at this site did
        not become CASTABLE and where the two overlapped they disagreed.
        BuiltinScalarTypeKind (pasparser_lval.inc) carries the list and the
        reasoning; the arms that survive below it are the ones that do more
        than name a kind (LastTypeStrCap, LastTypePointerElemTk, an Error).
        bug-a-the-builtin-type-name-table-exists-twice-and-the-two-disagree }
      else if (not tnUserDecl) and (BuiltinScalarTypeKind(lo) <> tyUnknown) then
      begin
        Result := BuiltinScalarTypeKind(lo);
        { …and the MEANING the kind cannot hold, from the shadow table. The
          sized booleans are the only names that answer; every other one leaves
          the channel at the SEM_NONE ParseTypeKind reset it to.
          A side effect on the CALLER's arm for the same reason the widestring
          alias break below is one: the table itself must stay pure, because it
          has speculative callers that ask it only whether a token names a type.
          decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
        LastTypeSemId := BuiltinScalarSemId(lo);
        { THE ALIAS BREAK. WideString/UnicodeString keep the same KIND as
          AnsiString -- that is Option B: one managed-string kind carrying an
          element WIDTH, rather than a second kind -- and differ from it only
          here, by handing tyWideChar to the width channel the five carriers
          read.
          It has to be a side effect ON this arm rather than a dedicated arm
          BELOW it, unlike pwidechar and the builtin pointer names: those names
          return tyUnknown from BuiltinScalarTypeKind and so fall THROUGH to
          their own arms, while `widestring` returns tyAnsiString and is caught
          right here. An arm below this one would never fire.
          BuiltinScalarTypeKind itself stays pure. It has speculative callers --
          pasparser_expr.inc:3638 and :3670 ask `<> tyUnknown` merely to test
          whether a token names a type -- and a lookup that set a parser-wide
          channel would poison the window for whatever type is parsed next.
          GATED. WHY THE GATE WAS ADDED, and it is no longer why it stays:
          breaking the alias made the COMPILER believe UTF-16 while the RUNTIME
          still stored UTF-8, because the four wide functions in
          builtin/builtinwide.pas were then called from NOWHERE --
          pasparser_prog.inc only decides whether to `uses` the unit -- so
          nothing converted a literal on assignment, concatenated in wide, or
          converted back for Write. Measured then: `w := 'abcd'` gave
          Length(w) = 2 and w[2] = 'c', because Length halved a byte count that
          was never doubled and indexing stepped two bytes through UTF-8.

          THAT SENTENCE IS NOW STALE and the lowering it waited for EXISTS.
          Step 7c landed: ir.inc's IRStrWidthConv calls PXXWideFromStr /
          PXXStrFromWide, IRWideWriteValue transcodes for Write, and the concat
          arm calls PXXWideCat. Measured at 1b252b0eb05e with -dPXX_WIDE_PAYLOAD,
          which is what corrected this note: `w := 'AB'` stores 65 0 66 0 (four
          payload bytes, genuine UTF-16LE) with Length(w) = 2;
          `w := WideChar(256) + WideChar(65)` stores 0 1 65 0 with w[1] = 256
          and w[2] = 65; and Write(w) emits the two characters as UTF-8. All
          four of the behaviours this paragraph says are missing are present.

          So the gate remains but its REASON is now an open question, not this
          arm's to answer: whether to make the payload the default is a separate
          call that wants a sweep behind it, and nothing here should be read as
          having made it. Default builds are still byte-for-byte unaffected:
          without the define `widestring` stays exactly the alias it has always
          been. feature-unicodestring-model step 7b }
        if (Result = tyAnsiString) and
           PasDefineExists('PXX_WIDE_PAYLOAD') and
           (CaseEqual(lo, 'widestring') or CaseEqual(lo, 'unicodestring')) then
          LastTypeStrElemTk := tyWideChar;
      end
      else if (not tnUserDecl) and IsPWideCharTypeName(lo) then
      begin
        { tyWideChar, not tyUInt16 — the element of a PWideChar IS a WideChar,
          and `WriteLn(p^)` printed the ordinal for exactly as long as this said
          otherwise. Found by grepping for the sibling arm of
          bug-a-writeln-of-a-widechar-prints-its-ordinal, per
          normalise-dont-special-case. Width is unchanged (TypeSlotSize 31 = 2), so
          pointer arithmetic still steps by two bytes. }
        LastTypePointerElemTk := tyWideChar;
        { DEPTH and ULTIMATE BASE too — the same three lines `pchar` two arms
          down carries and this one did not, which is the dropped-field pattern
          the builtin-pointer-name arm below already names. The symptom is not a
          wrong `p^`: SymTR.PtrDepth stayed 0, so every predicate that asks "a
          one-level pointer over WHAT" answered "unknown" for PWideChar and
          "tyChar" for PChar — and "unknown" is the untyped-`Pointer` sentinel,
          so overload matching could not tell the two apart at all and
          `f(p: pchar)` / `f(p: pwidechar)` bound by declaration order. Three
          sibling arms set these; this was the fourth.
          bug-p-a-pchar-and-a-pwidechar-parameter-are-one-overload }
        LastTypePointerDepth := 1;
        LastTypePointerBaseTk := Ord(tyWideChar);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      { The built-in pointer names — PInteger, PByte, PDouble, ...

        The FindTypeAlias test is EXPLICIT and load-bearing. The comment above claims the alias
        table is consulted before this chain; it is NOT — the chain runs first, and every name in
        it therefore shadows a source declaration of the same name. For `widechar`/`tdatetime`
        that is latent (nobody redeclares them). For the P-names it is fatal: this compiler
        declares `PWord = ^NativeInt` (the machine word), and a builtin `PWord = ^UInt16`
        silently re-types it — `pw^` then reads two bytes instead of eight. Caught here by a test
        that declared its own PWord; the self-host gate did NOT catch it, so do not rely on that
        alone.

        (The chain's ordering is wrong in general and should be fixed at the top rather than
        per-name — filed as bug-pascal-builtin-typename-shadows-source-alias.) }
      else if (not tnUserDecl) and (BuiltinPtrNameElemTk(lo) <> tyUnknown) and
              not (CaseEqual(lo, 'ppchar') or CaseEqual(lo, 'ppansichar') or
                   CaseEqual(lo, 'pppchar') or CaseEqual(lo, 'pppansichar') or
                   CaseEqual(lo, 'ppwidechar') or CaseEqual(lo, 'ppunicodechar')) then   { below }
      begin
        LastTypePointerElemTk := BuiltinPtrNameElemTk(lo);
        LastTypePointerElemRec := REC_NONE;
        if LastTypePointerElemTk = tyShortString then LastTypePointerStrCap := 255;
        LastTypePointerStrElemTk := 0;
        if BuiltinPtrNameIsWide(lo) then LastTypePointerStrElemTk := Ord(tyWideChar)
        else if LastTypePointerElemTk = tyAnsiString then LastTypePointerStrElemTk := Ord(tyChar);
        { DEPTH and ULTIMATE BASE too, not just the immediate pointee. A builtin
          pointer NAME is a one-level typed pointer exactly like the `^Byte` a
          user writes, and the caret arm above builds `^PByte` by adding one to
          whatever its element reported — so leaving these unset here made
          `^PChar` come out as depth 1 over a base of tyPointer, and every
          predicate that asks "how many levels, over what" got a wrong answer for
          a pointer to a builtin pointer alias. The dropped-field pattern this
          ticket is about, one construct further in.
          refactor-centralize-managed-string-pchar-conversion }
        LastTypePointerDepth := 1;
        LastTypePointerBaseTk := Ord(LastTypePointerElemTk);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      { `object` in type-REFERENCE position (`var o: object`) used to resolve
        here to a rooted object reference — tyPointer with a tyClass element and
        no class id. It was a stopgap for "a lightweight root, like TObject
        without a unit" (feature-object-reference-type, 2026-07-03) and builtin
        TObject superseded it nine days later (RegisterBuiltinTObject,
        2026-07-12): the `tobject` arm below mints the IDENTICAL representation,
        so the two were the same type wearing different spellings. Retired so the
        keyword can carry its one settled Object Pascal meaning — a value type,
        record-with-methods — which real FPC source uses and we could not parse.
        Write `TObject` for the reference. See
        decided/decide-revisit-object-types-rtl-generics-fired-the-trigger. }
      else if (not tnUserDecl) and (CaseEqual(lo, 'pchar') or CaseEqual(lo, 'pansichar')) then
      begin
        LastTypePointerElemTk := tyChar;
        { see the depth/base note on the builtin-pointer-name arm above }
        LastTypePointerDepth := 1;
        LastTypePointerBaseTk := Ord(tyChar);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      { PPChar / PPAnsiChar — a pointer to PChar, which FPC's System declares and
        which is how a C `char**` (argv, an environment block, a
        NULL-terminated name table) is spelled in Pascal. It was simply not a
        known type name here: `var p: PPChar` failed with "unknown type". Two
        levels over a char base, so `p^` is a PChar and everything that
        recognises one — WriteLn, concat, Length, comparison — answers for it.
        refactor-centralize-managed-string-pchar-conversion }
      else if (not tnUserDecl) and (CaseEqual(lo, 'ppchar') or CaseEqual(lo, 'ppansichar')) then
      begin
        LastTypePointerElemTk := tyPointer;
        LastTypePointerDepth := 2;
        LastTypePointerBaseTk := Ord(tyChar);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      else if (not tnUserDecl) and (CaseEqual(lo, 'ppwidechar') or CaseEqual(lo, 'ppunicodechar')) then
      begin
        LastTypePointerElemTk := tyPointer;
        LastTypePointerDepth := 2;
        LastTypePointerBaseTk := Ord(tyWideChar);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      else if (not tnUserDecl) and (CaseEqual(lo, 'pppchar') or CaseEqual(lo, 'pppansichar')) then
      begin
        LastTypePointerElemTk := tyPointer;
        LastTypePointerDepth := 3;
        LastTypePointerBaseTk := Ord(tyChar);
        LastTypePointerBaseRec := REC_NONE;
        Result := tyPointer;
      end
      { PROMOTABLE INT (feature-a-promotable-int). Opt-in and explicitly typed,
        so no existing Pascal program changes behaviour by naming nothing.
        `PromoInt` picks the target's default storage class; the numbered names
        pin a class explicitly, and the number IS the usable inline width. }
      else if (not tnUserDecl) and (CaseEqual(lo, 'promoint') or CaseEqual(lo, 'promoint32')
                                    or CaseEqual(lo, 'promoint64')) then
      begin
        { PromoInt32 is reserved but not yet declarable: its arithmetic would
          have to trap in 32-bit width, and the backend's overflow check only
          covers 64-bit ops today (bug-a-qplus-misses-32bit-overflow). Shipping
          it now would mean a promotable int that silently wraps at 2^31 — the
          precise defect this type removes. Blocked, not faked. }
        if CaseEqual(lo, 'promoint32') then Result := tyPromoInt32
        else if CaseEqual(lo, 'promoint64') then Result := tyPromoInt64
        else Result := PromoIntDefaultKind;
        { The numbered spellings ASSERT the target's native width rather than
          offering a narrower class on a wider host: the slot is two machine
          words by definition, so PromoInt32 on a 64-bit target is not a thing
          that exists. PromoInt is the portable spelling. }
        if Result <> PromoIntDefaultKind then
          Error('this target''s promotable int is native-word sized; the other '
                + 'numbered spelling does not exist here — write PromoInt');

      end
      else if (not tnUserDecl) and (EnableAutoVar and CaseEqual(lo, 'auto')) then Result := tyAuto
      else
      begin
        { `Text`/`TextFile` resolve here as the record from the implicitly-loaded
          textfile unit (loaded up front in ParseProgram when a Text token is
          present), so no special-case is needed at this point. }
        ci := -1;
        if tkQUnit >= 0 then ci := FindUClassInUnit(lo, tkQUnit);
        if ci < 0 then ci := FindUClass(lo);
        { A nested type named by its BARE name inside its OWNER's own body
          resolves through the class scope FIRST. AddClassLikeType registers a
          nested type under its QUALIFIED name whenever the bare one is already
          taken in this unit — that is what keeps `TOuter.TInner` and
          `TOther.TInner` distinct — and it says the two spellings should "find
          the same entry", but only the qualified spelling was ever wired: every
          FindNestedType call site keys on a `.`. So a bare reference from
          inside the body fell through to the flat unit table and found
          whichever same-named type was registered FIRST.

          Two specializations of one generic, and two generics each declaring a
          `TPair`, are the same collision — a specialization re-materialises the
          nested type per instantiation, so the second one's `array of TPair`
          silently took the first's layout. Whichever was specialized SECOND
          broke, which is what pinned the cause.
          The class body is only HALF the owner's own body: the out-of-line
          method implementations are the other half, and there
          ParsingClassBodyCi is -1 -- it is set only while a class DECLARATION
          is being parsed. So `var x: TInner` inside `TOuter.Probe`'s body fell
          through to the flat table too, and so did the impl HEADER's own types
          -- `function TOuter.Make: TInner` is already outside the class body.
          MethImplOwnerCi carries the owner across that boundary; the two are
          one concept in two ranges of source, which is why the lookup needs
          both arms.

          Measured cost of the missing arm: FPC prints 9 and we printed 1 for a
          plain non-generic `TOuter.Probe` calling `TInner.GetIt` with a decoy
          `TInner` declared first in the unit -- a WRONG METHOD, silently. In a
          generic it is loud instead: the template's own nested row is the
          decoy, it is registered when the template is declared and never gets a
          body, so the call lands on a bodiless proc and comes out as
          `unresolved forward: TInner.GetIt` at link time.
          bug-p-a-nested-class-method-called-from-inside-its-generic-outer-is-unresolved }
        nestCi := -1;
        if tkQUnit < 0 then nestCi := NestedTypeInScope(lo);
        if nestCi >= 0 then
        begin
          LastTypeRecId := REC_UCLASS_BASE + nestCi;
          if UClsIsRecord[nestCi] or UClsIsInterface[nestCi] then
            Result := tyRecord
          else
            Result := tyClass;
        end
        else if (ci >= 0) and UClsIsInterface[ci] then
        begin
          { Interface-typed variable: ONE MACHINE WORD, the instance pointer.
            Modelled as a tyRecord whose rec id is the interface's UCls entry --
            the tyRecord spelling is about how the type is CARRIED (rec id, ABI,
            addressability), not about the width. }
          LastTypeRecId := REC_UCLASS_BASE + ci;
          Result := tyRecord;
        end
        else if IsClassType(lo) then
        begin
          ci := -1;
          if tkQUnit >= 0 then ci := FindUClassInUnit(lo, tkQUnit);
          if ci < 0 then ci := FindUClass(lo);
          if ci >= 0 then
            LastTypeRecId := REC_UCLASS_BASE + ci
          else
            LastTypeRecId := REC_NONE;
          Result := tyClass;
        end
        else
        begin
          LastTypeRecId := IsRecordType(lo);
          { A user `type X = ...` declaration SHADOWS a same-named builtin
            record. The compiler exposes its OWN internal descriptor records
            (TToken, TSymbol, TProc, TParam, ...) under common names, because
            the self-host needs compiler.pas's own records to carry known ids;
            a user program defining e.g. `type TProc = procedure(...)` must get
            its own type, not the builtin (FPC does not reserve these).

            THE ALIAS TABLE WAS NOT THE WHOLE OF "user-declared". An ENUM is
            registered in the enum table and is not an alias, so
            `TToken = (tkEOF, ...)` -- fcl-passrc's, and a name fourteen of
            these occupy -- lost to the compiler's own TToken record: `array of
            TToken` recorded a tyRecord element while `t: TToken` stayed
            tyInteger, and pscanner's three-line swap was refused as
            `incompatible types` with no position, three times. The row that
            did NOT complain is the tell: `Sorted[J] := Sorted[J+K]` is
            element-to-element, both sides wrong the same way, so the agreement
            check agrees. Only the mixed assignments could see it.

            Case mattered too, which is how one program held both readings:
            IsRecordType's list is compared case-SENSITIVELY, so the same unit's
            `array of TToken` took the record and `Array[ttoken] of String` took
            the enum.
            bug-p-a-user-enum-loses-its-name-to-a-compiler-internal-record }
          if (LastTypeRecId <> REC_NONE) and (FindTypeAlias(lo) < 0) and
             (FindEnumType(lo) < 0) then
            Result := tyRecord
          else
          begin
            { Not the builtin record after all -- do not leave its id behind for
              whoever reads LastTypeRecId next (AllocFromDeclTypeDesc threads it
              into ElemRecName). }
            LastTypeRecId := REC_NONE;
            aliasIdx := FindTypeAlias(lo);
            if aliasIdx >= 0 then
            begin
              if AliasTk[aliasIdx] = Ord(tySet) then
              begin
                { Named set type: element enum kept in AliasElemTk but not
                  exposed as LastTypeSemId, so the property kind stays SET.
                  Expose it as LastTypeSetEnumId for RTTI typeRef. }
                LastTypeSetEnumId := AliasElemTk[aliasIdx];
                LastTypeSetElemTk := AliasSetElemTk[aliasIdx];
                LastTypeSetElemLo := AliasSetElemLo[aliasIdx];
                LastTypeSetElemHi := AliasSetElemHi[aliasIdx];
                Result := tySet;
              end
              else if AliasTk[aliasIdx] = Ord(tyPointer) then
              begin
                LoadPointerAliasChannel(aliasIdx);
                Result := tyPointer;
              end
              else
              begin
                LastTypeRecId := AliasElemRec[aliasIdx];
                { …and WHICH alias answered, which nothing carried before. The
                  kind alone cannot distinguish `var x: TMyB` from `var b: byte`
                  once `TMyB = type byte` has resolved, so a declaration site
                  that wants the NAME has to read it here. The pointer arm above
                  has had its twin (LastTypePointerAlias) since forward-pointer
                  resolution needed it; the general arm never did.
                  bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
                LastTypeAlias := aliasIdx;
                LastTypeProcSig := AliasProcSig[aliasIdx];  { method-pointer record carries a call signature }
                { …and a frozen-string alias hands back its capacity, so Alloc*
                  stamps SymStrCap and the store clamps at N }
                if AliasStrCap[aliasIdx] > 0 then
                  LastTypeStrCap := AliasStrCap[aliasIdx];
                { …and a FILE alias hands back its element width, so
                  `type TIntFile = file of Integer; var f: TIntFile` records the
                  4 that FileSize(f) divides by. }
                if AliasFileRecSize[aliasIdx] > 0 then
                begin
                  LastTypeFileRecSize := AliasFileRecSize[aliasIdx];
                  LastTypeFileElemTk := AliasFileElemTk[aliasIdx];
                end;
                { …and a managed-string alias hands back its ELEMENT width, so
                  Alloc* stamps Syms[].ElemType and `x[i]` uses the right stride }
                if AliasStrElemTk[aliasIdx] <> 0 then
                  LastTypeStrElemTk := IntToTypeKind(AliasStrElemTk[aliasIdx]);
                { …and an alias hands back its SEMANTIC IDENTITY, so the decl
                  site stamps SymSemId: an enum alias so WriteLn prints the
                  member name rather than the ordinal, and `type TFlag =
                  LongBool` so the alias is still a boolean. Sixth in this list;
                  see RegisterGeneralAlias for why it is stored +1 and why that
                  bias survives the wider domain unchanged. }
                if AliasSemId[aliasIdx] <> 0 then
                  LastTypeSemId := AliasSemId[aliasIdx] - 1;
                if AliasIsSub[aliasIdx] then
                begin
                  { named subrange: hand the retained bounds to Alloc* for
                    {$R+} store checks (feature-pascal-range-checks-r-plus). }
                  LastTypeIsSub := True;
                  LastTypeSubLo := AliasSubLo[aliasIdx];
                  LastTypeSubHi := AliasSubHi[aliasIdx];
                end;
                Result := IntToTypeKind(AliasTk[aliasIdx]);
              end;
            end
            else
            begin
              LastTypeSemId := FindEnumType(lo);
              if (LastTypeSemId < 0) and CaseEqual(lo, 'tclass') then
              begin
                { TClass — a class REFERENCE (metaclass). It was never recognised, so it
                  fell through to tyInteger: `var c: TClass` was a 4-byte int and a class
                  reference stored in it TRUNCATED. In pxx a class reference is the
                  address of the class RTTI blob, so it is pointer-sized with a tyClass
                  element, exactly like the TObject row below. A user-declared TClass
                  still wins (IsClassType / FindTypeAlias are checked before here). }
                LastTypePointerElemTk := tyClass;
                Result := tyPointer;
              end
              else if (LastTypeSemId < 0) and CaseEqual(lo, 'tobject') then
              begin
                { Builtin root class with no user TObject row (a user-declared
                  TObject won via IsClassType above): same rooted object
                  reference as `object` — pointer-sized, elem tyClass. It used
                  to fall through to tyInteger, silently TRUNCATING every
                  `Sender: TObject` param to 32 bits
                  (bug-tobject-param-truncated-32bit). }
                LastTypePointerElemTk := tyClass;
                Result := tyPointer;
              end
              else if LastTypeSemId >= 0 then
                Result := EnumStorageTypeKind(LastTypeSemId)   { width per {$PACKENUM} }
              else if PtrElemDepth > 0 then
              begin
                { A `^` ELEMENT may name a type that does not exist yet — `PNode = ^TNode;`
                  before TNode is the classic forward reference, and
                  ResolvePendingPointerAliases fixes the element up afterwards, BY NAME.
                  This is the one case the old catch-all fallback ever legitimately served.

                  TOLERATED IS NOT THE SAME AS ACCEPTED, and until 2026-09-06 this
                  arm made them the same thing: nothing ever came back to ask
                  whether the name showed up. `PNever = ^TNeverDeclared` compiled
                  clean, and `SizeOf(p^)` answered 4 -- TypeStorageSize(tyUnknown),
                  which happens to equal sizeof(Integer), so the blank could not be
                  told from a real answer. fpc says `Forward type not resolved`.
                  Park the name; DrainPendingPtrTargets re-asks at the closing
                  `end.` OF THE UNIT THAT WROTE IT, when "not declared yet" is no
                  longer a possible reading and the scope is still the one the
                  question was asked in.
                  bug-p-an-unspecialized-generic-name-used-as-a-type-is-accepted-and-sized-as-nothing }
                RecordPendingPtrTarget(lo);
                PtrTargetPending := True;
                Result := tyInteger;
              end
              else if FindCTypedef(lo) >= 0 then
                { A C-imported typedef (`typedef void* PGtkWidget;`) lives in the C
                  typedef table, which the Pascal type lookups above do not consult. The
                  NAME is known, so this is not the silent-typo hazard — but note the
                  result is still tyInteger, which for a POINTER typedef is the very
                  truncation this fallback is famous for. Giving C typedefs their real
                  Pascal type is a separate fix (bug-c-typedef-not-a-pascal-type); this
                  only stops the strict check from rejecting a name that IS declared. }
                Result := tyInteger
              else if FindArrayType(lo) >= 0 then
                { A named ARRAY type (`TByteArray = array of Byte`) lives in its own table,
                  not the alias table, so it does not resolve above. Callers that can take
                  an array (var/field/return type) look it up themselves; ParseTypeKind
                  only has to not reject it. The NAME is known, so this is not the
                  silent-typo hazard the catch-all was. }
                Result := tyInteger
              else
                { Everywhere else an unknown name used to land on tyInteger too, silently
                  becoming a 4-byte Integer. That was a trap, not a tolerance: `var x:
                  Integr;` (a typo) compiled; a pointer type the source never declared
                  became a 32-bit int and TRUNCATED every address stored through it; and
                  `absolute` was swallowed whole, its target name parsed as a "type". It is
                  the hole bug-tobject-param-truncated-32bit came through — that fix patched
                  the one symptom (TObject, just above), and the hole went on to produce
                  TClass, Int8/Int16 and `absolute`. Closed here. }
              begin
                { RECOVERABLE: report it and stand in an Integer, so the rest of
                  the file is still checked and its other mistakes come out in
                  the same run. Exactly the tyInteger the catch-all used to
                  produce silently — the difference, and the whole point, is
                  that it is now reported and the compile fails.
                  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
                ErrorRecover('unknown type: ' + lo);
                Result := tyInteger;
              end;
            end;
          end;
        end;
      end;
    end;
  end;
  Next;
end;

{ ---------------------------------------------------------------------------
  DECLARATION TYPE DESCRIPTOR — parse a type once, allocate N symbols from it.

  `var x, y: T` and `class var x, y: T` need the same two steps, in this order:
  read a type, then reserve storage per name. Before this they each had their
  own copy, and the class-var copy was the two-liner `ParseTypeKind + AllocVar`,
  which cannot express an array at all: an inline `array[0..3] of Integer` died
  as `unknown type: array`, and a NAMED array type reached AllocVar as a scalar,
  so it indexed correctly but `Length()` answered garbage with NO diagnostic
  (bug-p-a-class-var-takes-no-array-type-and-a-named-one-is-silently-a-scalar).

  Copying a slice of ParseVarSection into the class-var branch would have made a
  fifth copy of array-declaration parsing in this file — and wall 18 of the
  generics corpus was exactly that disease one level down: four inline copies of
  the array-BOUND parser, one of which stayed broken after the other three were
  fixed. So the split is by RESPONSIBILITY instead:

    ParseDeclTypeDesc      consumes the type tokens, fills the VD* descriptor,
                           and makes no storage decision whatsoever;
    AllocFromDeclTypeDesc  turns that descriptor into exactly one symbol and
                           reads no tokens.

  Neither knows who is asking. Record fields and class fields are the next two
  callers to fold in — add a THIRD caller, never a third copy
  (devdocs/dev/normalise-dont-special-case.md).

  The LastType* globals stay the side channel they already were (record id,
  pointer element, proc signature, enum id, set element). They are live from the
  parse to the alloc, so a caller must keep that window free of any other type
  parsing — which is what every caller already did, since the alloc immediately
  follows. The VD* descriptor is a global for the same reason and with the same
  rule: fill it, consume it, do not nest. }
{ A named FIXED array type's dimensions, normalised into ArrDimList* --
  ArrTypeNDims entries for an N-D type, ONE entry synthesised from ArrTypeLo/Hi
  for a 1-D one. `array[0..2] of TG` (TG = `array[0..3] of T`) has to lay out
  exactly like `array[0..2,0..3] of T`; ParseTypeKind cannot do it, because
  array-type aliases live in the ArrType table and not the scalar alias table,
  so it resolves TG to its bare base scalar and the element stride collapses.

  Three declaration paths merge a named array type into an enclosing dimension
  list -- var, type, const -- and this branch had a copy in each of the first
  two and was simply ABSENT from the third, which is why
  `const a: array[1..3] of T` reported SizeOf 12 for a 9-byte object, with no
  diagnostic and a wrong-sized store. A missing copy is what the fourth site
  looks like when the rule is spelled out per caller rather than named once. }
procedure ArrTypeDimList(ai: Integer);
var d: Integer;
begin
  if ArrTypeNDims[ai] >= 2 then
  begin
    ArrDimListCnt := ArrTypeNDims[ai];
    for d := 0 to ArrDimListCnt - 1 do
    begin
      ArrDimListLo[d]   := ArrTypeDimLo[ai * MAX_ARR_DIMS + d];
      ArrDimListSpan[d] := ArrTypeDimSpan[ai * MAX_ARR_DIMS + d];
    end;
  end
  else
  begin
    ArrDimListCnt     := 1;
    ArrDimListLo[0]   := ArrTypeLo[ai];
    ArrDimListSpan[0] := ArrTypeHi[ai] - ArrTypeLo[ai] + 1;
  end;
end;

{ A DYNAMIC ARRAY WHOSE ELEMENT IS A FIXED ARRAY (a "row"), where no symbol can
  carry the row's length: as an array element, as a record field, nested
  deeper than one level, or with managed row elements. The element is a hidden
  record around the row, so stride, SetLength, copy and release are those of a
  dynamic array of records, and the memory is the row's own. The parser puts
  the field selector after the subscript that yields such an element
  (RowElemNode), so the program never sees the record.
  bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
procedure LoadWrapElem(rec: Integer);
{ the element channels for a wrapper record }
begin
  LastTypeRecId := rec;
  LastTypeProcSig := -1;
  LastTypePointerElemTk := tyUnknown;
  LastTypePointerElemRec := REC_NONE;
  LastTypeStrCap := 0;
end;

procedure LoadArrAliasElem(ai: Integer; var tk: TTypeKind; var enumId: Integer);
{ The element of a named array type used as an ELEMENT or a FIELD: for a
  dynamic array of rows that is the row's wrapper. }
begin
  if ArrTypeIsDyn[ai] and (ArrTypeElemRowLen[ai] > 0) then
  begin
    tk := tyRecord;
    enumId := -1;
    LoadWrapElem(ArrTypeElemWrap[ai]);
    Exit;
  end;
  tk := IntToTypeKind(ArrTypeElemTk[ai]);
  enumId := ArrTypeElemEnumId[ai];
  LastTypeRecId := ArrTypeElemRec[ai];
  LoadPointeeFromArrType(ai);
  LastTypeStrCap := ArrTypeElemStrCap[ai];
  if tk = tyAnsiString then LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[ai]);
end;

procedure NotePlacedField(off, natAlign: Integer);
{ A field whose type wants natAlign stands at off in the record being laid out:
  raise RecPlacedAlign to what its place keeps of that.
  bug-p-a-packed-record-inside-a-record-is-not-aligned-as-in-fpc }
begin
  while (natAlign > 1) and ((off mod natAlign) <> 0) do natAlign := natAlign div 2;
  if natAlign > RecPlacedAlign then RecPlacedAlign := natAlign;
end;

function RecordFieldAlign(rec: Integer): Integer;
{ The alignment a field of record type `rec` wants inside another record }
begin
  Result := UClsAlign[rec - REC_UCLASS_BASE];
  if UClsPlacedAlign[rec - REC_UCLASS_BASE] > Result then Result := UClsPlacedAlign[rec - REC_UCLASS_BASE];
end;

function AnonRowArrType(nd: Integer): Integer; forward;
function RowWrapRec(ai: Integer): Integer;
var ci, nd, d, n, sz, al, fi: Integer; tk: TTypeKind;
begin
  if ArrTypeRowWrap[ai] <> 0 then begin Result := ArrTypeRowWrap[ai]; Exit; end;
  tk := IntToTypeKind(ArrTypeElemTk[ai]);
  LastTypeRecId := ArrTypeElemRec[ai];
  LoadPointeeFromArrType(ai);
  LastTypeProcSig := ArrTypeElemProcSig[ai];
  LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[ai]);
  n := ArrTypeHi[ai] - ArrTypeLo[ai] + 1;
  if ArrTypeElemDynDepth[ai] > 0 then
  begin sz := TARGET_PTR_SIZE; al := TARGET_PTR_SIZE; end
  else if tk = tyString then
  begin sz := LOCAL_STR_CAP + 8; al := TARGET_PTR_SIZE; end
  else if (tk = tyFixedString) or (tk = tyShortString) then
  begin sz := FrozenStrSlotSize(tk, ArrTypeElemStrCap[ai]); al := FrozenStrAlign(tk); end
  else if tk = tyRecord then
  begin
    sz := RecSize(ArrTypeElemRec[ai]);
    if ArrTypeElemRec[ai] >= REC_UCLASS_BASE then al := UClsAlign[ArrTypeElemRec[ai] - REC_UCLASS_BASE]
    else al := TARGET_PTR_SIZE;
  end
  else
  begin sz := TypeSlotSize(tk); al := TypeFieldAlign(tk); end;
  ci := AddUClass(TokCharsAppend('$row'), 4);
  UClsIsRecord[ci] := True;
  UClsIsRowWrap[ci] := True;
  UClsSize_[ci] := sz * n;
  UClsAlign[ci] := al;
  if (tk = tyRecord) and (ArrTypeElemDynDepth[ai] = 0) and (ArrTypeElemRec[ai] >= REC_UCLASS_BASE) then
    UClsPlacedAlign[ci] := RecordFieldAlign(ArrTypeElemRec[ai]);
  if tk = tyFixedString then
    AddUField(ci, UClsNOff[ci], 4, 0, Ord(tyString), ArrTypeElemRec[ai])
  else
    AddUField(ci, UClsNOff[ci], 4, 0, Ord(tk), ArrTypeElemRec[ai]);
  fi := UFldCount - 1;
  UFldIsArray[fi] := True;
  UFldArrLen[fi] := n;
  UFldElemDynDepth[fi] := ArrTypeElemDynDepth[ai];
  if (tk = tyFixedString) or (tk = tyShortString) then UFldStrCap[fi] := ArrTypeElemStrCap[ai];
  if SemKindMatches(tk, ArrTypeElemEnumId[ai]) then UFldSemId[fi] := ArrTypeElemEnumId[ai];
  nd := ArrTypeNDims[ai];
  if nd >= 2 then
  begin
    UFldArrNDims[fi] := nd;
    for d := 0 to nd - 1 do
    begin
      UFldArrDimLo[fi * MAX_ARR_DIMS + d] := ArrTypeDimLo[ai * MAX_ARR_DIMS + d];
      UFldArrDimSpan[fi * MAX_ARR_DIMS + d] := ArrTypeDimSpan[ai * MAX_ARR_DIMS + d];
    end;
  end
  else
    UFldArrDimLo[fi * MAX_ARR_DIMS] := ArrTypeLo[ai];
  Result := REC_UCLASS_BASE + ci;
  ArrTypeRowWrap[ai] := Result;
end;

function RowNeedsWrap(tk: TTypeKind; rec: Integer): Boolean;
{ A row whose elements are strings or managed: only the record form can release
  them, at any depth. }
begin
  Result := (tk = tyAnsiString) or (tk = tyString) or (tk = tyFixedString) or
            (tk = tyShortString) or (tk = tyVariant) or
            (((tk = tyRecord) or (tk = tyClass)) and RecIsComInterface(rec)) or TypeIsPromoInt(tk) or
            ((tk = tyRecord) and RecordHasManagedFields(rec));
end;

function AnonRowType(nd, elemDyn: Integer): Integer;
{ AnonRowArrType for a row that a wrapper will hold: one dimension keeps its
  bounds, and the element's string shape and dynamic depth go along. }
var cap, wide: Integer;
begin
  cap := LastTypeStrCap; wide := Ord(LastTypeStrElemTk);
  Result := AnonRowArrType(nd);
  ArrTypeElemDynDepth[Result] := elemDyn;
  if (VDElemTk = tyFixedString) or (VDElemTk = tyShortString) then ArrTypeElemStrCap[Result] := cap;
  if VDElemTk = tyAnsiString then ArrTypeStrElemTk[Result] := wide;
  if nd = 1 then
  begin
    ArrTypeNDims[Result] := 0;
    ArrTypeLo[Result] := VDNdDimLo[0];
    ArrTypeHi[Result] := VDNdDimLo[0] + VDNdDimSpan[0] - 1;
  end;
end;

{ CurTok starts a fixed array type, named or spelled out, that is the element of
  a dynamic array: consume it and return its wrapper record, with the element
  channels set for it. -1, nothing consumed, for any other type. }
function EatRowElement: Integer;
var ai, ei, nd, d, lo, hi, depth: Integer; tk: TTypeKind;
    dLo, dSpan, oLo, oSpan: array[0..MAX_ARR_DIMS-1] of Integer;
  procedure AddDim(l, s: Integer);
  begin
    if nd >= MAX_ARR_DIMS then Error('too many array dimensions');
    dLo[nd] := l; dSpan[nd] := s; Inc(nd);
  end;
begin
  Result := -1;
  ai := -1;
  if CurTok.Kind = tkIdent then
  begin
    ai := FindArrayType(CurTok.SVal);
    if (ai < 0) or ArrTypeIsDyn[ai] then Exit;
    Next;
  end
  else if (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack) then
  begin
    nd := 0;
    repeat
      Next;                     { 'array' }
      repeat
        Next;                   { '[' or ',' }
        ParseArrayDimBounds(lo, hi);
        AddDim(lo, hi - lo + 1);
      until CurTok.Kind <> tkComma;
      Expect(tkRBrack, ']');
      Expect(tkOf, 'of');
    until not ((CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack));
    depth := 0;
    while CurTok.Kind = tkArray do begin Next; Expect(tkOf, 'of'); Inc(depth); end;
    { an array of rows inside the row: the same again }
    if depth > 0 then ei := EatRowElement else ei := -1;
    if ei >= 0 then begin tk := tyRecord; VDElemEnumId := -1; end
    else
    begin
      if CurTok.Kind = tkIdent then ei := FindArrayType(CurTok.SVal);
      if ei >= 0 then
      begin
        if not ArrTypeIsDyn[ei] then
        begin
          ArrTypeDimList(ei);
          for d := 0 to ArrDimListCnt - 1 do AddDim(ArrDimListLo[d], ArrDimListSpan[d]);
          depth := ArrTypeElemDynDepth[ei];
        end
        else depth := depth + ArrTypeDynDepth[ei];
        LoadArrAliasElem(ei, tk, VDElemEnumId);
        Next;
      end
      else
      begin
        tk := ParseTypeKind;
        VDElemEnumId := LastTypeSemId;
      end;
    end;
    VDElemTk := tk;
    { VDNdDim* still hold the ENCLOSING array's dimensions }
    for d := 0 to nd - 1 do
    begin
      oLo[d] := VDNdDimLo[d]; oSpan[d] := VDNdDimSpan[d];
      VDNdDimLo[d] := dLo[d]; VDNdDimSpan[d] := dSpan[d];
    end;
    ai := AnonRowType(nd, depth);
    for d := 0 to nd - 1 do begin VDNdDimLo[d] := oLo[d]; VDNdDimSpan[d] := oSpan[d]; end;
  end
  else Exit;
  LastRowAi := ai;
  Result := RowWrapRec(ai);
  LoadWrapElem(Result);
end;

procedure AddArrDim(lo, span: Integer);
begin
  if ArrDimListCnt >= MAX_ARR_DIMS then Error('too many array dimensions');
  ArrDimListLo[ArrDimListCnt] := lo;
  ArrDimListSpan[ArrDimListCnt] := span;
  Inc(ArrDimListCnt);
end;

{ An ArrType row without a name for the multi-dimensional row of an inline
  `array of array[a, b] of T`. The dimensions are VDNdDimLo/VDNdDimSpan, the
  element VDElemTk/VDElemEnumId and the LastType* globals. }
function AnonRowArrType(nd: Integer): Integer;
var d, flat: Integer;
begin
  if ArrTypeCount >= MAX_TYPEALIAS then Error('too many array types');
  Result := ArrTypeCount;
  flat := 1;
  for d := 0 to nd - 1 do
  begin
    ArrTypeDimLo[Result * MAX_ARR_DIMS + d]   := VDNdDimLo[d];
    ArrTypeDimSpan[Result * MAX_ARR_DIMS + d] := VDNdDimSpan[d];
    flat := flat * VDNdDimSpan[d];
  end;
  ArrTypeName[Result] := '';
  ArrTypeLo[Result] := 0;
  ArrTypeHi[Result] := flat - 1;
  ArrTypeElemTk[Result] := Ord(VDElemTk);
  ArrTypeElemEnumId[Result] := VDElemEnumId;
  ArrTypeElemRec[Result] := LastTypeRecId;
  StorePointeeToArrType(Result);
  ArrTypeIdxTk[Result] := 0;
  ArrTypeIdxEnumId[Result] := -1;
  ArrTypeNDims[Result] := nd;
  ArrTypeIsDyn[Result] := False;
  ArrTypeDynDepth[Result] := 0;
  ArrTypeElemRowLen[Result] := 0;
  ArrTypeElemRowLo[Result] := 0;
  ArrTypeElemRowAi[Result] := 0;
  ArrTypeElemDynDepth[Result] := 0;
  ArrTypeElemStrCap[Result] := 0;
  ArrTypeStrElemTk[Result] := 0;
  ArrTypeAliasOf[Result] := -1;
  ArrTypeUnitIdx[Result] := CurrentUnitIdx;
  ArrTypeDeclImpl[Result] := DeclInImplNow;
  ArrTypeOwnerProc[Result] := NoteLocalType(ArrTypeName[Result]); ArrTypeOwnerCi[Result] := ParsingClassBodyCi;
  Inc(ArrTypeCount);
end;

procedure ParseDeclTypeDesc;
var rowElemDyn, rowWrap: Integer;
    ai, di, dLo, dHi, flatLen, rowDims: Integer;
    moreDims, elemResolved: Boolean;
    qualNm: AnsiString;
begin
    VDIsArr := False; VDIsDyn := False; VDArrLo := 0; VDArrHi := 0; VDElemTk := tyInteger;
    elemResolved := False; VDElemDynDepth := 0;
    VDElemRowLen := 0; VDElemRowLo := 0; VDElemRowAi := 0;
    VDElemProcSig := -1;
    VDAliasIdx := -1;
    VDElemEnumId := -1;
    VDIdxTk := 0; VDIdxEnumId := -1;
    VDArrAi := 0;
    VDIsArrND := False; VDNdCnt := 0;
    ai := -1;
    { STRIP `TOwner.` FIRST, because the array probe below reads CurTok.SVal and
      for `var a: TOwn.TPArr` that is the OWNER, not the type. FindArrayType
      answered -1 for `TOwn`, the descriptor fell through to ParseTypeKind --
      which does its own strip -- and the declaration was ACCEPTED as a scalar.
      No diagnostic at the declaration; the error arrived at the first `[` as
      `this value cannot be indexed`, which is the shape a fallthrough-to-a-
      default produces rather than a refusal.

      The nested RECORD spelling was right through the same qualifier all along,
      and that is the whole localisation: it reaches ParseTypeKind with ai = -1
      and gets the strip there. Only the two kinds this routine probes BEFORE
      ParseTypeKind -- named arrays here -- were reading an unstripped name.

      Not the array lookup made owner-scoped: `ArrType*` carries no owner column
      (nor does `EnumType*`), which is why the qualified CAST answers those two
      kinds unscoped too. Adding the column is a separate change and wants both
      tables at once. See ClassDeclaresTypeNamed's header.
      bug-p-a-nested-array-type-is-refused-in-a-qualified-declaration }
    if CurTok.Kind = tkIdent then
    begin
      qualNm := CurTok.SVal;
      { consumes nothing and returns False when there is no `TOwner.` to eat, so
        it is the test as well as the strip -- see the routine's own header }
      if EatQualifiedArrayTypePrefix(qualNm) then ;
    end;
    if CurTok.Kind = tkIdent then ai := FindArrayType(CurTok.SVal);
    if ai >= 0 then
    begin
      { Variable of a named array type. }
      VDIsArr := True;
      VDElemTk := IntToTypeKind(ArrTypeElemTk[ai]); VDTk := VDElemTk;
      VDElemEnumId := ArrTypeElemEnumId[ai];
      VDIdxTk := ArrTypeIdxTk[ai]; VDIdxEnumId := ArrTypeIdxEnumId[ai];
      VDArrAi := ai + 1;   { the array type's IDENTITY, which shape alone cannot supply; +1 so an unwritten slot means NONE }
      LastTypeRecId := ArrTypeElemRec[ai];
      LoadPointeeFromArrType(ai);
      { The alias records its frozen-string element width; LastTypeStrCap here
        is whatever the last unrelated `string[N]` anywhere left behind. }
      if (VDElemTk = tyFixedString) or (VDElemTk = tyShortString) then
        LastTypeStrCap := ArrTypeElemStrCap[ai];
        if ArrTypeStrElemTk[ai] <> 0 then
          LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[ai]);
      if ArrTypeIsDyn[ai] then
      begin
        { dynamic-array alias -> AllocDynArray below }
        VDIsDyn := True; VDDynDepth := ArrTypeDynDepth[ai];
        { alias whose element is a named FIXED array: thread the row shape to
          AllocDynArray below (via LastTypeDynElemRowLen at the call). }
        VDElemRowLen := ArrTypeElemRowLen[ai];
        VDElemRowLo  := ArrTypeElemRowLo[ai];
        VDElemRowAi  := ArrTypeElemRowAi[ai];
      end
      else
      begin
        VDArrLo := ArrTypeLo[ai]; VDArrHi := ArrTypeHi[ai];
        { alias whose ELEMENT is a named dynamic array: pointer-sized handle
          slots, the same shape the inline declaration records below. }
        VDElemDynDepth := ArrTypeElemDynDepth[ai];
        if ArrTypeNDims[ai] >= 2 then
        begin
          VDIsArrND := True; VDNdCnt := ArrTypeNDims[ai];
          for di := 0 to VDNdCnt - 1 do
          begin
            VDNdDimLo[di]   := ArrTypeDimLo[ai * MAX_ARR_DIMS + di];
            VDNdDimSpan[di] := ArrTypeDimSpan[ai * MAX_ARR_DIMS + di];
          end;
        end;
      end;
      Next; { consume the type name }
    end
    else if (CurTok.Kind = tkArray) or
            ((CurTok.Kind = tkPacked) and (TokPos < TokCount) and
             (Tokens[TokPos].Kind = tkArray)) then
    begin
      { `packed` on an array only affects ELEMENT padding, and pxx already lays
        elements out contiguously — so accept it and parse the array as usual
        (same rule as the record-field path). }
      if CurTok.Kind = tkPacked then begin RefuseBitPackedArray; Next; end;
      VDIsArr := True; Next;
      if CurTok.Kind = tkLBrack then
      begin
        { One or more comma-separated dimensions: `array[a..b, c..d, ...] of T`.
          An anonymous nested fixed array (`array[a] of array[b] of T`) has the
          SAME layout as `array[a,b] of T` in FPC, so merge the inner dims into
          the outer list. 1 dimension is an ordinary array; >=2 flattens to 1-D
          (N-D indexing via BuildFlatNDIndex). }
        VDNdCnt := 0;
        moreDims := True;
        while moreDims do
        begin
          Next;   { consume '[' }
          repeat
            ParseArrayDimBounds(dLo, dHi);
            { dimension 0 only: Low/High report the first dimension, and
              LastArrIdxTk is clobbered by the next call }
            if VDNdCnt = 0 then
            begin VDIdxTk := LastArrIdxTk; VDIdxEnumId := LastArrIdxEnumId; end;
            if VDNdCnt >= MAX_ARR_DIMS then Error('too many array dimensions');
            VDNdDimLo[VDNdCnt] := dLo; VDNdDimSpan[VDNdCnt] := dHi - dLo + 1; Inc(VDNdCnt);
          until not Eat(tkComma);
          Expect(tkRBrack, ']');
          Expect(tkOf, 'of');
          { Continue only for a FIXED nested array (`array [`), not a dynamic
            `array of` element or a scalar/record element type. }
          moreDims := (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack);
          if moreDims then Next;   { consume 'array'; loop head consumes '[' }
        end;
        if VDNdCnt = 1 then
        begin VDArrLo := VDNdDimLo[0]; VDArrHi := VDNdDimLo[0] + VDNdDimSpan[0] - 1; end
        else
        begin
          VDIsArrND := True;
          flatLen := 1;
          for di := 0 to VDNdCnt - 1 do flatLen := flatLen * VDNdDimSpan[di];
          VDArrLo := 0; VDArrHi := flatLen - 1;
        end;
      end
      else
      begin
        VDIsDyn := True;   { 'array of T' without bounds is a dynamic array }
        VDDynDepth := 1;
        Expect(tkOf, 'of');
        { Nested dynamic arrays: array of array of ... of BaseType — and, at the
          innermost level, an ANONYMOUS FIXED array element. }
        while (CurTok.Kind = tkArray) and (not elemResolved) do
        begin
          Next;
          if CurTok.Kind = tkLBrack then
          begin
            { `array of array[0..2] of LongInt`. This used to answer *"mixed
              static/dynamic nested arrays not supported"*, and that sentence was
              FALSE ABOUT THE CAPABILITY: `type TR = array[0..2] of LongInt; var
              v: array of TR` compiles and runs correctly today, through the
              alias arm below, which models the element as a ROW of
              ArrTypeHi-ArrTypeLo+1 base elements. The refusal was about the
              SPELLING, and a diagnostic saying "not supported" about a shape the
              compiler supports sends every reader to build what already exists.
              Same asymmetry, same fix, as `array[0..2] of array of LongInt` in
              the other direction (0455ce596).

              THE FIELDS SET HERE ARE EXACTLY THE ALIAS ARM'S, deliberately: the
              symbol the two spellings produce must be indistinguishable, because
              TWO separate functions answer "how deep is this array"
              (NodeDynDepth in ast_arena.inc, NodeArrNDInfo in pasparser_call.inc)
              and they answer it differently -- NodeArrNDInfo refuses to answer
              for a rank-1 array at all. A construct whose two spellings build one
              symbol cannot be the place a third divergence appears.

              CORRECTED 2026-09-06: this said THREE and named DynArrayNodeDepth,
              which `45391912a` deleted on 2026-09-03 -- three days before the
              count was relayed to me and an hour before I committed it. The
              conclusion is unchanged and the premise was weaker than stated. A
              comment naming a function that does not exist is invisible to the
              build, the gate, and a reviewer reading the diff, which is exactly
              how it travelled.
              refactor-a-two-dyn-array-depth-functions-that-drift }
            Next;                       { '[' }
            ParseArrayDimBounds(dLo, dHi);
            ArrDimListCnt := 0;
            AddArrDim(dLo, dHi - dLo + 1);
            while Eat(tkComma) do
            begin
              ParseArrayDimBounds(dLo, dHi);
              AddArrDim(dLo, dHi - dLo + 1);
            end;
            Expect(tkRBrack, ']');
            Expect(tkOf, 'of');
            { `array of array[a] of array[b] of T`: the row of a row merges }
            while (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack) do
            begin
              Next;                     { 'array' }
              repeat
                Next;                   { '[' or ',' }
                ParseArrayDimBounds(dLo, dHi);
                AddArrDim(dLo, dHi - dLo + 1);
              until CurTok.Kind <> tkComma;
              Expect(tkRBrack, ']');
              Expect(tkOf, 'of');
            end;
            rowDims := ArrDimListCnt;
            for di := 0 to rowDims - 1 do
            begin VDNdDimLo[di] := ArrDimListLo[di]; VDNdDimSpan[di] := ArrDimListSpan[di]; end;
            ai := -1;
            rowElemDyn := 0;
            while (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkOf) do
            begin
              Next; Next;               { a row of dynamic arrays }
              Inc(rowElemDyn);
            end;
            if rowElemDyn > 0 then rowWrap := EatRowElement else rowWrap := -1;
            if (rowWrap < 0) and (CurTok.Kind = tkIdent) then ai := FindArrayType(CurTok.SVal);
            if rowWrap >= 0 then
            begin VDElemTk := tyRecord; VDElemEnumId := -1; end
            else if (ai >= 0) and ArrTypeIsDyn[ai] then
            begin
              rowElemDyn := rowElemDyn + ArrTypeDynDepth[ai];
              LoadArrAliasElem(ai, VDElemTk, VDElemEnumId);
              Next;
            end
            else if ai >= 0 then
            begin
              if rowElemDyn = 0 then rowElemDyn := ArrTypeElemDynDepth[ai];
              { ...and so does a named fixed array as the row's element }
              ArrTypeDimList(ai);
              for di := 0 to ArrDimListCnt - 1 do
              begin
                if rowDims >= MAX_ARR_DIMS then Error('too many array dimensions');
                VDNdDimLo[rowDims] := ArrDimListLo[di]; VDNdDimSpan[rowDims] := ArrDimListSpan[di];
                Inc(rowDims);
              end;
              VDElemTk := IntToTypeKind(ArrTypeElemTk[ai]);
              VDElemEnumId := ArrTypeElemEnumId[ai];
              LastTypeRecId := ArrTypeElemRec[ai];
              LoadPointeeFromArrType(ai);
              Next;
            end
            else
            begin
              VDElemTk := ParseTypeKind;
              VDElemEnumId := LastTypeSemId;
            end;
            if (VDDynDepth > 1) or (rowElemDyn > 0) or RowNeedsWrap(VDElemTk, LastTypeRecId) then
            begin
              LoadWrapElem(RowWrapRec(AnonRowType(rowDims, rowElemDyn)));
              VDElemTk := tyRecord;
              VDElemEnumId := -1;
            end
            else
            begin
              VDElemRowLen := 1;
              for di := 0 to rowDims - 1 do VDElemRowLen := VDElemRowLen * VDNdDimSpan[di];
              if rowDims = 1 then VDElemRowLo := VDNdDimLo[0]
              else VDElemRowAi := AnonRowArrType(rowDims) + 1;
            end;
            VDTk := VDElemTk;
            elemResolved := True;
          end
          else
          begin
            Inc(VDDynDepth);
            Expect(tkOf, 'of');
          end;
        end;
        { A named dynamic-array alias as the element (`array of TA` where
          `TA = array of Integer`) composes its depth: the result is
          `array of (dyn TA)`, i.e. our VDDynDepth plus the alias's depth, with the
          alias's BASE element type. ParseTypeKind cannot do this — array-type
          aliases live in the ArrType table, not the scalar alias table, so it
          would resolve `TA` to a bare base type and drop the dynamic dimension. }
        if (CurTok.Kind = tkIdent) and (not elemResolved) then
        begin
          { Same strip as at the top of this routine, for the ELEMENT position:
            `array of TOwn.TDyn` puts CurTok on the OWNER, so the probe missed
            and the dynamic dimension was dropped silently. }
          qualNm := CurTok.SVal;
          if EatQualifiedArrayTypePrefix(qualNm) then ;
          ai := FindArrayType(CurTok.SVal);
          if (ai >= 0) and ArrTypeIsDyn[ai] then
          begin
            LoadArrAliasElem(ai, VDElemTk, VDElemEnumId);
            VDDynDepth := VDDynDepth + ArrTypeDynDepth[ai];
            Next;                 { consume the alias name }
            VDTk := VDElemTk;
            elemResolved := True;
          end
          else if (ai >= 0) and ((VDDynDepth > 1) or (ArrTypeElemDynDepth[ai] > 0) or
                  RowNeedsWrap(IntToTypeKind(ArrTypeElemTk[ai]), ArrTypeElemRec[ai])) then
          begin
            LoadWrapElem(RowWrapRec(ai));
            VDElemTk := tyRecord;
            VDElemEnumId := -1;
            Next;                 { consume the alias name }
            VDTk := VDElemTk;
            elemResolved := True;
          end
          else if (ai >= 0) and (not ArrTypeIsDyn[ai]) then
          begin
            { `array of T` where T is a named FIXED array: the element is a whole
              ROW of ArrTypeHi-ArrTypeLo+1 base elements (flattened for N-D T).
              Without this, ParseTypeKind resolves T to its bare base scalar and
              the element stride collapses to the base type's size — d[i] lands on
              the wrong row and r := d[i] copies one scalar
              (bug-pascal-openarray-of-array-param-marshal). Row semantics are
              modelled for depth 1 only; deeper nesting stays unsupported. }
            VDElemTk := IntToTypeKind(ArrTypeElemTk[ai]);
          VDElemEnumId := ArrTypeElemEnumId[ai];
            VDElemEnumId := ArrTypeElemEnumId[ai];
            LastTypeRecId := ArrTypeElemRec[ai];
            LoadPointeeFromArrType(ai);
            VDElemRowLen := ArrTypeHi[ai] - ArrTypeLo[ai] + 1;
            VDElemRowLo  := ArrTypeLo[ai];
            if ArrTypeNDims[ai] >= 2 then VDElemRowAi := ai + 1;
            Next;                 { consume the alias name }
            VDTk := VDElemTk;
            elemResolved := True;
          end;
        end;
      end;
      { A FIXED array whose element is a dynamic-array alias
        (`array[0..3] of TA`, TA = `array of T`): each element slot holds a
        pointer-sized dyn-array handle. Record the element's dyn depth in
        VDElemDynDepth (threaded into SymElemDynDepth via LastTypeElemDynDepth at
        AllocArray); base element type/rec come from the alias. The dynamic-outer
        case above already handled its own alias element. }
      if VDIsArr and (not VDIsDyn) and (not elemResolved) and (CurTok.Kind = tkIdent) then
      begin
        { Same strip again -- `array[0..1] of TOwn.TDyn`. }
        qualNm := CurTok.SVal;
        if EatQualifiedArrayTypePrefix(qualNm) then ;
        ai := FindArrayType(CurTok.SVal);
        if (ai >= 0) and ArrTypeIsDyn[ai] then
        begin
          LoadArrAliasElem(ai, VDElemTk, VDElemEnumId);
          VDElemDynDepth := ArrTypeDynDepth[ai];
          Next;                 { consume the alias name }
          VDTk := VDElemTk;
          elemResolved := True;
        end
        else if (ai >= 0) and (not ArrTypeIsDyn[ai]) then
        begin
          { A FIXED array whose element is a FIXED named-array type
            (`array[0..2] of TG`, `TG = array[0..3] of T`): same flat layout as
            `array[0..2,0..3] of T` — merge TG's dims into the outer list, like
            the anonymous-nested form. Without this ParseTypeKind drops TG's
            dimension and the element stride collapses to the base type's size. }
          ArrTypeDimList(ai);
          for di := 0 to ArrDimListCnt - 1 do
          begin
            if VDNdCnt >= MAX_ARR_DIMS then Error('too many array dimensions');
            VDNdDimLo[VDNdCnt]   := ArrDimListLo[di];
            VDNdDimSpan[VDNdCnt] := ArrDimListSpan[di];
            Inc(VDNdCnt);
          end;
          VDIsArrND := True;
          flatLen := 1;
          for di := 0 to VDNdCnt - 1 do flatLen := flatLen * VDNdDimSpan[di];
          VDArrLo := 0; VDArrHi := flatLen - 1;
          VDElemTk := IntToTypeKind(ArrTypeElemTk[ai]);
          VDElemEnumId := ArrTypeElemEnumId[ai];
          VDElemDynDepth := ArrTypeElemDynDepth[ai];
          LastTypeRecId := ArrTypeElemRec[ai];
          LoadPointeeFromArrType(ai);
          { `array[0..1] of TF`, TF = array[1..2] of string[7]: the slots had
            the default capacity, 256 bytes each, unlike TF's own }
          LastTypeStrCap := ArrTypeElemStrCap[ai];
          VDTk := VDElemTk;
          elemResolved := True;
          Next;                 { consume the named array type }
        end;
      end;
      { …and the ANONYMOUS spelling of the same thing:
        `array[0..2] of array of LongInt`. The named-alias arm just above has
        worked for as long as SymElemDynDepth has; this one answered
        `unknown type: array`, because the element falls through to
        ParseTypeKind and that has no arm for a bare `array`. One slot shape,
        two spellings, one implemented — see normalise-dont-special-case.md.
        fpc-testsuite tarray15/tarray16 both declare it. }
      if VDIsArr and (not VDIsDyn) and (not elemResolved) and
         (CurTok.Kind = tkArray) and (TokPos < TokCount) and
         (Tokens[TokPos].Kind = tkOf) then
      begin
        VDElemDynDepth := 0;
        while (CurTok.Kind = tkArray) and (TokPos < TokCount) and
              (Tokens[TokPos].Kind = tkOf) do
        begin
          Next;                 { 'array' }
          Expect(tkOf, 'of');
          Inc(VDElemDynDepth);
        end;
        ai := -1;
        if EatRowElement >= 0 then
        begin VDElemTk := tyRecord; VDElemEnumId := -1; end
        else
        begin
          if CurTok.Kind = tkIdent then ai := FindArrayType(CurTok.SVal);
          if ai >= 0 then        { a dynamic one: a fixed one is a row }
          begin
            VDElemDynDepth := VDElemDynDepth + ArrTypeDynDepth[ai];
            LoadArrAliasElem(ai, VDElemTk, VDElemEnumId);
            Next;
          end
          else
          begin
            VDElemTk := ParseTypeKind;
            VDElemEnumId := LastTypeSemId;
          end;
        end;
        VDTk := VDElemTk;
        elemResolved := True;
      end;
      if not elemResolved then
      begin
        VDElemTk := ParseTypeKind;
        VDElemEnumId := LastTypeSemId;
        VDTk := VDElemTk;
        { array of <proctype>: element carries a call signature (plain proc =>
          tyPointer, method pointer => tyRecord). Captured for indexed indirect
          calls `arr[i](args)`. }
        if (VDElemTk = tyPointer) or (VDElemTk = tyRecord) then
          VDElemProcSig := LastTypeProcSig;
      end;
    end
    else
    begin
      { Skip qualifiers like pointer, ^, etc. Stop at `=` so a scalar
        initializer (`var x: Integer = 5`) is left for the init handler below.
        Stop at `absolute` too: it is a plain identifier, so this loop used to hand it
        (and the target name after it) to ParseTypeKind, where they fell through the
        unknown-name default and quietly became Integers. That is how `absolute` came to
        be silently IGNORED — the overlay never happened and the variable got its own
        storage. Handled properly just below. }
      if CurTok.Kind in [tkProcedure, tkFunction] then
        { `var cb: procedure(l: LongInt);` — an ANONYMOUS procedural type. The
          loop below treats these two tokens as the var section's terminator,
          which is right at a DECLARATION position (a routine follows) and wrong
          here: nothing but a type can follow the colon, so a routine
          declaration is not one of the readings. Take the type and skip the
          loop; ParseTypeKind's tkProcedure/tkFunction arm (and, for `of
          object`, the method-pointer record it hands back) does the rest.
          bug-a-an-anonymous-procedural-type-is-not-accepted }
        VDTk := ParseTypeKind
      else
      while not (CurTok.Kind in [tkSemicolon, tkEq, tkBegin, tkVar, tkConst, tkType,
                 tkProcedure, tkFunction, tkEnd, tkEOF]) and
            not ((CurTok.Kind = tkIdent) and
                 (CaseEqual(CurTok.SVal, 'absolute') or CaseEqual(CurTok.SVal, 'cvar') or
                  CaseEqual(CurTok.SVal, 'external') or CaseEqual(CurTok.SVal, 'public') or
                  { …and at a HINT DIRECTIVE, for the same reason `absolute`
                    stops it: both are plain identifiers, and handing one to
                    ParseTypeKind reads it as a second type name. }
                  IsHintDirectiveName(CurTok.SVal))) do
      begin
        VDTk := ParseTypeKind;
      end;
    end;
    { The alias NAME the declared type resolved through, captured HERE, at the
      end of the routine that ran ParseTypeKind, and not at the allocation site
      a few lines further on. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
    if not (VDIsArr or VDIsDyn) then VDAliasIdx := LastTypeAlias;
end;

{ One symbol from the descriptor ParseDeclTypeDesc just filled. Reads no tokens.
  The caller owns everything that is about the DECLARATION rather than the type:
  the declared-type name span, `absolute` overlays, initializers, and (for a
  class var) the ClassVar registry row. }
function AllocFromDeclTypeDesc(const nm: AnsiString): Integer;
var idx, di: Integer;
begin
  if VDIsArr then
  begin
    if VDIsDyn then
    begin
      LastTypeDynElemRowLen := VDElemRowLen;  { fixed-array row element (consumed + reset by AllocDynArray) }
      LastTypeDynElemRowLo := VDElemRowLo;
      LastTypeDynElemRowAi := VDElemRowAi;
      idx := AllocDynArray(nm, VDElemTk, VDDynDepth);
      SymArrAi[idx] := VDArrAi;
    end
    else
    begin
      LastTypeElemDynDepth := VDElemDynDepth;  { fixed array of a dyn-array element (consumed + reset by AllocArray) }
      idx := AllocArray(nm, VDElemTk, VDArrLo, VDArrHi);
      SymArrIdxTk[idx] := VDIdxTk; SymArrIdxEnumId[idx] := VDIdxEnumId;
      SymArrAi[idx] := VDArrAi;
      if VDElemTk = tyRecord then
      begin
        Syms[idx].ElemRecName := LastTypeRecId;
        SymSyncTypeRef(idx);
      end;
      if VDIsArrND then
      begin
        SymArrNDims[idx] := VDNdCnt;
        for di := 0 to VDNdCnt - 1 do
        begin
          SymArrDimLo[idx * MAX_ARR_DIMS + di]   := VDNdDimLo[di];
          SymArrDimSpan[idx * MAX_ARR_DIMS + di] := VDNdDimSpan[di];
        end;
      end;
    end;
    if (VDElemProcSig < 0) and ((VDElemTk = tyPointer) or (VDElemTk = tyRecord)) then
      VDElemProcSig := LastTypeProcSig;
    if VDElemProcSig >= 0 then SymElemProcSig[idx] := VDElemProcSig;  { array of proc-type: indexed indirect call arr[i](args) }
    { array of TEnum: the element's enum identity. NOT SymSemId — that one means
      "this value is an enum", and an array is not one. }
    if SemKindMatches(VDElemTk, VDElemEnumId) then SymElemEnumId[idx] := VDElemEnumId;
  end
  else
  begin
    idx := AllocVar(nm, VDTk);
    if SemKindMatches(VDTk, LastTypeSemId) then SymSemId[idx] := LastTypeSemId;
    { …and the alias NAME the declaration was written through, read from the
      same still-live LastType* channel the enum identity above is read from.
      -1 for every declaration that did not go through a named alias.
      bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
    SymAliasIdx[idx] := VDAliasIdx;
    if (VDTk = tyRecord) or (VDTk = tyClass) then
    begin
      Syms[idx].RecName := LastTypeRecId;
      SymProcSig[idx] := LastTypeProcSig;   { method-pointer record: callable }
      SymSyncTypeRef(idx);
    end
    else if VDTk = tyPointer then
    begin
      { The whole triple from LastTypePointer*, which the type parser sets
        together -- the Alloc* chokepoints read all five from there, and this
        arm read two of them, so a `^PChar` declared through this path came out
        indistinguishable from a `PChar`.
        feature-a-typeref-migrate-consumers }
      SetSymPointerType(idx, LastTypePointerElemTk, LastTypePointerElemRec,
                        LastTypePointerDepth, LastTypePointerBaseTk,
                        LastTypePointerBaseRec);
      SymProcSig[idx] := LastTypeProcSig;
      SymSyncTypeRef(idx);
    end
    else if VDTk = tySet then
    begin
      SymSetEnumId[idx] := LastTypeSetEnumId;
      SymSetElemTk[idx] := LastTypeSetElemTk;
      SymSetElemLo[idx] := LastTypeSetElemLo;
      SymSetElemHi[idx] := LastTypeSetElemHi;
    end;
  end;
  Result := idx;
end;

{ `(f1: v1; f2: v2; ...)` — FPC's named-field record initialiser, for a typed
  CONST and for an initialised VAR alike. Each field becomes one pending init
  whose TARGET is a path: `sym.f`, `sym[e].f`, `sym.f[k]`, `sym.p.x`,
  `sym.a[k].y`, to any depth. The emitter walks that path; see
  PendingInitPStart in defs.inc.

  Extracted from ParseConstSection, which was the only caller, because the VAR
  path did not have it: `var R: TRec = (n: 7)` answered *"parenthesised
  initializer requires an array variable"* — the var path had learned
  parenthesised initialisers for ARRAYS only and the record arm was never wired
  up beside it, while the identical const declaration worked. One concept, two
  spellings, one implemented (devdocs/dev/normalise-dont-special-case.md). Both
  call this now, so a fix to the field rules cannot land on one and miss the
  other.
  bug-p-a-record-typed-var-initialiser-is-refused }

procedure PIPathAdd(spanOff, spanLen: Integer);
{ one more step of the target being parsed: a field name's span, or, with
  spanLen = -1, the index spanOff }
begin
  EnsurePIPathCapacity(PIPathCount);
  PIPathOff[PIPathCount] := spanOff;
  PIPathLen[PIPathCount] := spanLen;
  Inc(PIPathCount);
end;

function PIPathExtend(start, count, spanOff, spanLen: Integer): Integer;
{ The path [start, count) and one step more, copied to the end of the pool: each
  initialiser's steps stay contiguous and a sibling cannot see them move. }
var k: Integer;
begin
  Result := PIPathCount;
  for k := 0 to count - 1 do PIPathAdd(PIPathOff[start + k], PIPathLen[start + k]);
  PIPathAdd(spanOff, spanLen);
end;

procedure ParseRecordInitFieldsInto(symIdx, recId, elemIdx: Integer; isLocal: Boolean;
                                    baseFOff, baseFLen, basePStart, basePCount: Integer); forward;

procedure AppendRecordInit(symIdx, elemIdx: Integer; isLocal: Boolean; fTk: TTypeKind;
                           fOff, fLen, pStart, pCount, kind, aux: Integer; val: Int64);
{ one value for the field target the path names }
begin
  if isLocal then
  begin
    if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
    LocalInitSym[LocalInitCount]    := symIdx;
    LocalInitElem[LocalInitCount]   := elemIdx;
    LocalInitFOff[LocalInitCount]   := fOff;
    LocalInitFLen[LocalInitCount]   := fLen;
    LocalInitPStart[LocalInitCount] := pStart;
    LocalInitPCount[LocalInitCount] := pCount;
    LocalInitKind[LocalInitCount]   := kind;
    LocalInitVal[LocalInitCount]    := val;
    LocalInitValAux[LocalInitCount] := aux;
    LocalInitTk[LocalInitCount]     := Ord(fTk);
    Inc(LocalInitCount);
    Exit;
  end;
  EnsurePendingInitCapacity(PendingInitCount);
  PendingInitSym[PendingInitCount]    := symIdx;
  PendingInitElem[PendingInitCount]   := elemIdx;
  PendingInitFOff[PendingInitCount]   := fOff;
  PendingInitFLen[PendingInitCount]   := fLen;
  PendingInitPStart[PendingInitCount] := pStart;
  PendingInitPCount[PendingInitCount] := pCount;
  PendingInitKind[PendingInitCount]   := kind;
  PendingInitVal[PendingInitCount]    := val;
  PendingInitValAux[PendingInitCount] := aux;
  PendingInitTk[PendingInitCount]     := Ord(fTk);
  Inc(PendingInitCount);
end;

procedure ParseRecordInitLeaf(symIdx, elemIdx: Integer; isLocal: Boolean;
                              fTk: TTypeKind; fPtrElemTk, dynNode,
                              fOff, fLen, pStart, pCount: Integer);
{ One value of a record constant. dynNode >= 0: the element list of a dynamic
  array, parsed already (kind 10). }
var kind, aux: Integer; val: Int64;
begin
  aux := 0;
  if dynNode >= 0 then begin kind := 10; val := dynNode; end
  else if (fTk = tyPointer) and (CurTok.Kind = tkIdent) and (FindSym(CurTok.SVal) < 0) and
          (FindUClass(CurTok.SVal) >= 0) then
  begin
    { `Cls: TCircle`, a class reference
      bug-p-a-class-reference-field-of-a-record-constant-is-refused }
    if isLocal then kind := 5 else kind := 8;
    val := FindUClass(CurTok.SVal);
    Next;
  end
  else if not TryParseInitValForm(fTk, fPtrElemTk, kind, val, aux) then
  begin
    kind := 0; aux := 0;
    val := ParseInitValTk(fTk);
  end;
  AppendRecordInit(symIdx, elemIdx, isLocal, fTk, fOff, fLen, pStart, pCount, kind, aux, val);
end;

procedure ParseRecordInitArrayInto(symIdx, recId, elemIdx: Integer; isLocal: Boolean;
                                   const fName: AnsiString; dim, flat,
                                   fOff, fLen, pStart, pCount: Integer);
{ The element list of an array-valued field, one dimension at a time. An index
  step holds the element's own index, from the field's LOW BOUND, for one
  dimension, and the row-major position from 0 for more, which is what the
  subscript of such a field is after `[i, j]` is folded. }
var fi, nd, span, k, p, d, sOff, sLen: Integer; fTk: TTypeKind; ch: Int64;
begin
  fTk := RecFieldType(recId, fName);
  nd := 1; span := RecFieldArrLen(recId, fName);
  if (recId >= REC_UCLASS_BASE) and (BuiltinRecFieldCount(recId) = 0) then
  begin
    fi := FindUField(recId - REC_UCLASS_BASE, fName);
    if (fi >= 0) and (UFldArrNDims[fi] >= 2) then
    begin
      nd := UFldArrNDims[fi];
      span := UFldArrDimSpan[fi * MAX_ARR_DIMS + dim];
    end;
  end;
  { `c: 'abc'` for an array of Char, short of its length or not }
  if (fTk = tyChar) and (dim = nd - 1) and (CurTok.Kind <> tkLParen) then
  begin
    if not TakeStrInitSpan(sOff, sLen) then Error('expected a string or an element list for ' + fName);
    if sLen > span then Error('string length is larger than array of char length');
    for k := 0 to span - 1 do
    begin
      if k < sLen then ch := Ord(TokChars[sOff + k]) else ch := 0;
      if nd >= 2 then d := flat + k else d := RecFieldArrLo(recId, fName) + k;
      p := PIPathExtend(pStart, pCount, d, -1);
      AppendRecordInit(symIdx, elemIdx, isLocal, tyChar, fOff, fLen, p, pCount + 1, 0, 0, ch);
    end;
    Exit;
  end;
  Expect(tkLParen, '(');
  k := 0;
  while CurTok.Kind <> tkRParen do
  begin
    if (span >= 0) and (k >= span) then Error('too many values for the array field ' + fName);
    if dim < nd - 1 then
      ParseRecordInitArrayInto(symIdx, recId, elemIdx, isLocal, fName, dim + 1,
                               (flat + k) * UFldArrDimSpan[fi * MAX_ARR_DIMS + dim + 1],
                               fOff, fLen, pStart, pCount)
    else
    begin
      if nd >= 2 then d := flat + k else d := RecFieldArrLo(recId, fName) + k;
      p := PIPathExtend(pStart, pCount, d, -1);
      if (fTk = tyRecord) and (CurTok.Kind = tkLParen) then
      begin
        d := RecFieldRecId(recId, fName);
        if d = REC_NONE then Error('unknown record type for field in record constant: ' + fName);
        ParseRecordInitFieldsInto(symIdx, d, elemIdx, isLocal, fOff, fLen, p, pCount + 1);
      end
      else
        ParseRecordInitLeaf(symIdx, elemIdx, isLocal, fTk, Ord(RecFieldPtrElemTk(recId, fName)), -1,
                            fOff, fLen, p, pCount + 1);
    end;
    Inc(k);
    if not Eat(tkComma) then Break;
  end;
  Expect(tkRParen, ')');
end;

procedure ParseRecordInitFieldsInto(symIdx, recId, elemIdx: Integer; isLocal: Boolean;
                                    baseFOff, baseFLen, basePStart, basePCount: Integer);
{ `(name: value; ...)`. baseFOff < 0 means "this record IS the symbol (or its
  element)", so the field named here is the FIRST step and goes in FOff/FLen.
  Otherwise this is inside a nested aggregate: FOff/FLen stay the outer field's
  and the field is appended to the path, which holds names and indexes alike. }
var
  fName: AnsiString;
  fNameOff, fNameLen, fRec, dynNode: Integer;
  myFOff, myFLen, myPStart, myPCount: Integer;
  fTk: TTypeKind;
  fIsArr: Boolean;
begin
  { `const F: IThing = nil`: the storage is zero already
    bug-p-an-interface-constant-cannot-be-nil }
  if PasSourceNow and (CurTok.Kind = tkNil) and (recId >= REC_UCLASS_BASE) and UClsIsInterface[recId - REC_UCLASS_BASE] then
  begin
    Next;
    Exit;
  end;
  { `const F: TMethodType = nil`
    bug-p-a-method-pointer-constant-cannot-be-nil }
  if PasSourceNow and (CurTok.Kind = tkNil) and (recId <> REC_NONE) and (recId = MethodPtrRecId) then
  begin
    if isLocal then
    begin
      ParseFactor;
      AppendRecordInit(symIdx, elemIdx, isLocal, tyRecord, baseFOff, baseFLen, basePStart, basePCount, 10, 0, CurASTNode);
      if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
    end
    else Next;   { the storage is zero already }
    Exit;
  end;
  Expect(tkLParen, '(');
  while CurTok.Kind <> tkRParen do
  begin
    if CurTok.Kind <> tkIdent then Error('expected field name in record constant');
    fName := CurTok.SVal;
    fNameOff := Tokens[TokPos-1].SOffset;
    fNameLen := Tokens[TokPos-1].SLen;
    Next;
    Expect(tkColon, ':');
    fTk := RecFieldType(recId, fName);
    if fTk = tyUnknown then Error('unknown field in record constant: ' + fName);
    fIsArr := RecFieldIsArray(recId, fName);

    if baseFOff < 0 then
    begin
      myFOff := fNameOff; myFLen := fNameLen;
      myPStart := 0; myPCount := 0;
    end
    else
    begin
      myFOff := baseFOff; myFLen := baseFLen;
      myPStart := PIPathExtend(basePStart, basePCount, fNameOff, fNameLen);
      myPCount := basePCount + 1;
    end;

    { a dynamic array: its element list, as the declaration of a variable
      takes one (kind 10); nil is what the field already holds }
    dynNode := -1;
    if fIsArr and (RecFieldDynDepth(recId, fName) > 0) then
    begin
      if (CurTok.Kind = tkLParen) or (CurTok.Kind = tkLBrack) then
      begin
        dynNode := ParseDynArrayInitElemsAST(0);
        if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
      end
      else if CurTok.Kind = tkNil then
      begin
        Next;
        if not Eat(tkSemicolon) then Eat(tkComma);
        Continue;
      end;
    end;

    if (fTk = tyRecord) and (not fIsArr) and (CurTok.Kind = tkLParen) then
    begin
      fRec := RecFieldRecId(recId, fName);
      if fRec = REC_NONE then Error('unknown record type for field in record constant: ' + fName);
      ParseRecordInitFieldsInto(symIdx, fRec, elemIdx, isLocal, myFOff, myFLen, myPStart, myPCount);
    end
    else if fIsArr and (dynNode < 0) and ((CurTok.Kind = tkLParen) or (fTk = tyChar)) then
      ParseRecordInitArrayInto(symIdx, recId, elemIdx, isLocal, fName, 0, 0, myFOff, myFLen, myPStart, myPCount)
    else
      ParseRecordInitLeaf(symIdx, elemIdx, isLocal, fTk, Ord(RecFieldPtrElemTk(recId, fName)), dynNode,
                          myFOff, myFLen, myPStart, myPCount);
    { FPC separates fields with `;`; tolerate a trailing `,` too. }
    if not Eat(tkSemicolon) then Eat(tkComma);
  end;
  Expect(tkRParen, ')');
end;

procedure DropInitParens;
{ `= (value);` is `= value;` }
var k, depth: Integer; text: Boolean;
begin
  { `('a' + 'b') + C`: text only, so no parenthesis means anything }
  k := TokPos - 1; text := False;
  while (k < TokCount) and (Tokens[k].Kind in [tkString, tkPlus, tkLParen, tkRParen, tkIdent]) and
        not ((Tokens[k].Kind = tkLParen) and (k >= TokPos) and (Tokens[k - 1].Kind = tkIdent)) do
  begin
    if Tokens[k].Kind = tkString then text := True;
    Inc(k);
  end;
  if PasSourceNow and text and (k < TokCount) and (Tokens[k].Kind = tkSemicolon) then
  begin
    depth := k - 1;
    while depth >= TokPos - 1 do
    begin
      if Tokens[depth].Kind in [tkLParen, tkRParen] then RemoveTokens(depth, 1);
      Dec(depth);
    end;
    Dec(TokPos);
    Next;
    Exit;
  end;
  while PasSourceNow and (CurTok.Kind = tkLParen) do
  begin
    k := TokPos; depth := 1;
    while (k < TokCount) and (depth > 0) do
    begin
      if Tokens[k].Kind = tkLParen then Inc(depth)
      else if Tokens[k].Kind = tkRParen then Dec(depth)
      else if Tokens[k].Kind = tkSemicolon then Exit;
      Inc(k);
    end;
    if (depth > 0) or (Tokens[k].Kind <> tkSemicolon) then Exit;
    RemoveTokens(k - 1, 1);
    RemoveTokens(TokPos - 1, 1);
    Dec(TokPos);
    Next;
  end;
end;

function ParenIsList(k: Integer): Boolean;
{ k: the token after a `(`. Is the group a list, `(1, 2)` or `((1, 2))`, and not
  the start of an expression? The rows of a dynamic array may have more
  dimensions than the array they are laid out in. }
var d: Integer;
begin
  Result := False;
  if (k < TokCount) and (Tokens[k].Kind = tkLParen) then
    if ParenIsList(k + 1) then begin Result := True; Exit; end;
  d := 1;
  while (k < TokCount) and (d > 0) and (Tokens[k].Kind <> tkSemicolon) do
  begin
    if (Tokens[k].Kind = tkLParen) or (Tokens[k].Kind = tkLBrack) then Inc(d)
    else if (Tokens[k].Kind = tkRParen) or (Tokens[k].Kind = tkRBrack) then Dec(d)
    else if (Tokens[k].Kind = tkComma) and (d = 1) then begin Result := True; Exit; end;
    Inc(k);
  end;
end;

procedure ParseRecordInitializerInto(symIdx, recId, elemIdx: Integer; isLocal: Boolean);
{ Entry point: the record IS the symbol (or the symbol's element elemIdx), so
  there is no inherited field path yet. }
begin
  ParseRecordInitFieldsInto(symIdx, recId, elemIdx, isLocal, -1, 0, 0, 0);
end;

{ A string INITIALISER's text span, from either spelling that can carry one.

  Four sites -- two array-constant element loops, the scalar typed-string const
  and its `+` concatenation arm -- each asked `CurTok.Kind <> tkString` and
  errored otherwise, so `const s1 = 'S1'; A: array[0..0] of ShortString = (s1);`
  and its scalar twin `const X: ShortString = s1` were refused with
  `expected a string or char literal` while naming a constant whose literal text
  the compiler was already holding.

  THE CONTROL THAT IDENTIFIES THE CAUSE: `const n1 = 7; A: array[0..0] of
  Integer = (n1)` COMPILES. Named constants are folded in initialisers; it is
  only the STRING path that never looked. So this was not a missing feature, it
  was four copies of a token test standing in for a question about the program.

  One helper rather than four edits, because the substitution is exact: an
  untyped string const is STORED as its literal's (SOffset, SLen) span into
  TokChars (see StrConstSOff/StrConstSLen in defs.inc), which is the very pair
  every one of these sites already captures from the token. There is no copy and
  no conversion -- the same span arrives from a different table.

  Returns False without consuming anything when the token is neither, so each
  caller keeps its own error text and its own recovery.
  bug-p-a-typed-constant-initialiser-accepts-only-a-string-literal }
function TakeStrInitSpan(var sOff, sLen: Integer): Boolean;
var sci: Integer;
begin
  TakeStrInitSpan := False;
  if (CurTok.Kind in [tkString, tkIdent]) and (Tokens[TokPos].Kind = tkPlus) then
  begin
    { `('a' + LineEnding, C + 'b')`
      bug-p-an-array-constants-string-element-cannot-be-a-concatenation }
    ReserveLineBreak;
    sOff := TokCharLen; sLen := 0;
    if not AppendStrInitText(sLen) then Exit;
    while Eat(tkPlus) do
      if not AppendStrInitText(sLen) then
        Error('const string concatenation: expected a string or char literal');
    TakeStrInitSpan := True;
    Exit;
  end;
  if CurTok.Kind = tkString then
  begin
    sOff := Tokens[TokPos - 1].SOffset;
    sLen := Tokens[TokPos - 1].SLen;
    Next;
    TakeStrInitSpan := True;
  end
  else if CurTok.Kind = tkIdent then
  begin
    sci := NearStrConst(CurTok.SVal);
    if sci >= 0 then
    begin
      sOff := StrConstSOff[sci];
      sLen := StrConstSLen[sci];
      Next;
      TakeStrInitSpan := True;
    end
    else
    begin
      { ...and a ONE-CHARACTER const is not in that table at all, which is why
        `const c1 = 'A'; A: array[0..1] of ShortString = (c1, c2)` was still
        refused after the four sites were funnelled through here. Nothing is
        wrong with either decision that produces this: ParseConstSection routes
        a single-char literal to `AddConst(name, tyChar, Ord(...))` ON PURPOSE
        (bug-pascal-ord-of-a-one-char-string-const-is-its-address -- `Ord(C)`
        must be the character's ordinal and not a string's address), and this
        helper looks in the string table because that is where the multi-char
        ones live. TWO CORRECT DECISIONS, EACH RIGHT ALONE, that between them
        refuse a program: the length of the literal picks the storage class,
        and only one storage class was reachable from here.
        THE CONTROL THAT SEPARATES THEM, measured: the same declaration with
        two-character values compiles. Length is the only variable.
        A char has no span to point at -- it is an ordinal, not text -- so this
        arm MINTS one, which is the single place this helper copies rather than
        re-points. Same thing AppendStrInitText already does for its own
        callers, and the cost is one byte of TokChars per use.
        bug-p-a-one-character-named-constant-is-not-a-string-initialiser }
      sci := FindSym(CurTok.SVal);
      if (sci >= 0) and (Syms[sci].Kind = skConst) and
         (Syms[sci].TypeKind = tyChar) and
         (Syms[sci].ConstVal >= 0) and (Syms[sci].ConstVal <= 255) then
      begin
        if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
        ReserveLineBreak;
        sOff := TokCharLen;
        TokChars[TokCharLen] := Chr(Syms[sci].ConstVal);
        Inc(TokCharLen);
        sLen := 1;
        Next;
        TakeStrInitSpan := True;
      end;
    end;
  end;
end;

{ TakeStrInitSpan's copying twin, for the `+` concatenation arm, which builds a
  fresh span in TokChars instead of pointing at an existing one. Appends the
  current token's text -- a string literal's, or a named untyped string const's,
  read back out of TokChars via its own span -- and advances past it. Returns
  False without consuming when the token is neither, so the caller keeps its own
  error text. Grows sLen by what it appended. }
function AppendStrInitText(var sLen: Integer): Boolean;
var si, sci, k: Integer;
begin
  AppendStrInitText := False;
  if CurTok.Kind = tkString then
  begin
    for si := 1 to Length(CurTok.SVal) do
    begin
      if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
      TokChars[TokCharLen] := CurTok.SVal[si]; Inc(TokCharLen); Inc(sLen);
    end;
    Next;
    AppendStrInitText := True;
  end
  else if CurTok.Kind = tkIdent then
  begin
    sci := NearStrConst(CurTok.SVal);
    if sci >= 0 then
    begin
      for k := 0 to StrConstSLen[sci] - 1 do
      begin
        if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
        TokChars[TokCharLen] := TokChars[StrConstSOff[sci] + k];
        Inc(TokCharLen); Inc(sLen);
      end;
      Next;
      AppendStrInitText := True;
    end
    else
    begin
      { The one-character const, in the copying twin. Extended in the SAME
        commit as TakeStrInitSpan's arm and not after it, because this pair is
        a documented double case: the note on the concatenation arm says
        fixing only the single-operand side would leave
        `const c1 = 'A'; X: ShortString = c1 + 'b'` refused while
        `X: ShortString = c1` compiled. That is the sibling this file already
        knows about, so leaving it for later would be leaving a known one. }
      sci := FindSym(CurTok.SVal);
      if (sci >= 0) and (Syms[sci].Kind = skConst) and
         (Syms[sci].TypeKind = tyChar) and
         (Syms[sci].ConstVal >= 0) and (Syms[sci].ConstVal <= 255) then
      begin
        if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
        TokChars[TokCharLen] := Chr(Syms[sci].ConstVal);
        Inc(TokCharLen); Inc(sLen);
        Next;
        AppendStrInitText := True;
      end;
    end;
  end;
end;

{ One ORDINAL element of a flat array store, routed to whichever pending-init
  table this section is filling. The two tables are the same six columns under
  two names, and every caller that appends to one has to know which. }
procedure AppendOrdElemInit(symIdx, elem: Integer; v: Int64; etk: TTypeKind;
                            localInit: Boolean);
begin
  if localInit then
  begin
    if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
    LocalInitSym[LocalInitCount]  := symIdx;
    LocalInitElem[LocalInitCount] := elem;
    LocalInitFOff[LocalInitCount] := -1;
    LocalInitKind[LocalInitCount] := 0;
    LocalInitVal[LocalInitCount]  := v;
    LocalInitTk[LocalInitCount]   := Ord(etk);
    Inc(LocalInitCount);
  end
  else
  begin
    EnsurePendingInitCapacity(PendingInitCount);
    PendingInitSym[PendingInitCount]  := symIdx;
    PendingInitElem[PendingInitCount] := elem;
    PendingInitFOff[PendingInitCount] := -1;
    PendingInitKind[PendingInitCount] := 0;
    PendingInitVal[PendingInitCount]  := v;
    PendingInitTk[PendingInitCount]   := Ord(etk);
    Inc(PendingInitCount);
  end;
end;

{ A string literal standing in for the element list of an `array[..] of Char`:
  `const c: array[1..4] of Char = 'ABCD'`, and one ROW of a multi-dimensional
  char array inside a parenthesised list, `('abc', 'def')`. Ordinary Pascal, and
  the shape `tarray3` and `tforin12` are written in.

  ZERO-PADDED on the right when the literal is shorter, refused when it is
  longer -- both edges measured against fpc 3.2.2, which is the language's rule
  here and not a parity chase: a char array is a fixed-width field, so a short
  literal has a defined remainder and a long one has nowhere to go. The pad is
  #0 and not a space, and that is worth stating because a terminal renders the
  two identically: `[AB  ]` on screen was `[AB\0\0]` in the bytes, and only
  `cat -A` on the oracle's output separated them.

  Emitted as `want` ordinary CHAR element inits rather than as a Kind=1 string
  span, because the destination is not a string: the flat store holds one Char
  per element and the emitter's string-literal path would assign a managed
  string to element zero. }
procedure SpreadCharLiteral(symIdx, firstElem, want, sOff, sLen: Integer;
                            localInit: Boolean);
var k: Integer; ch: Int64;
begin
  if sLen > want then Error('string length is larger than array of char length');
  for k := 0 to want - 1 do
  begin
    if k < sLen then ch := Ord(TokChars[sOff + k]) else ch := 0;
    AppendOrdElemInit(symIdx, firstElem + k, ch, tyChar, localInit);
  end;
end;

procedure RegisterVarInitElem(symIdx, elemIdx, gKind: Integer; val: Int64;
                              valAux, tkOrd: Integer; isLocal: Boolean);
{ Record ONE initializer element for a `var` declaration, into whichever table
  the declaration's SCOPE calls for: LocalInit* inside a routine, PendingInit*
  at file scope.

  It exists because the choice was made SEVEN times inline in ParseVarSection's
  array loop, and every one of them wrote PendingInit* unconditionally — so a
  routine-local `var a: array[...] of T = (...)` had nowhere to go and the whole
  form was refused with *"local var-section ARRAY initializer not supported"*.
  The GLOBAL spelling of the same declaration has always worked, and so has the
  local `const` spelling, which forks exactly like this at each of its own
  element sites. The capability was present twice over; only this fork was
  missing.

  `gKind` is the GLOBAL kind numbering, because that is what every call site
  already spoke. The local table numbers a metaclass reference 5 where the
  global one numbers it 8 (CompilePendingGlobalInits and FlushLocalInits are
  two emitters that must not drift, and they did not agree on this one), so the
  translation lives here — once — rather than at each caller.

  Kind 10 (an element list carried as an AST NODE) reaches BOTH tables now.
  It used to be refused here, with the reason "FlushLocalInits reads kinds
  0/1/2/4/5/9 and nothing that holds a node" -- true when written and false
  since a routine-local `var g: TGUID = ICom` gave that emitter a kind-10 arm of
  its own (pasparser_proc.inc). Nothing about the dynamic-array case needed
  building; the refusal had simply outlived its cause, which is why this ticket
  came in as a feature and went out as two deletions.

  The local flush's own comment says why a kind may not be known to one emitter
  and not the other: its `else` is a silent catch-all that turns an unknown kind
  into an AN_INT_LIT holding the raw Val, so a NODE INDEX becomes an integer
  and the program takes a wrong value with no diagnostic. Both emitters, always.
  `val` IS Int64 AND MUST STAY Int64. It was Integer for four hours and that
  TRUNCATED EVERY 64-BIT INITIALIZER ELEMENT on the GLOBAL path this helper was
  only meant to pass through unchanged: PendingInitVal and LocalInitVal are both
  `array of Int64`, and a float element arrives here as ExDecDoubleToBits' full
  IEEE pattern, so the narrowing threw away the high word and 35.75 read back as
  0.00 while 6000000000 read back as 1705032704 (= it mod 2^32). Three test-core
  rows, none of them local and none of them mine to change. The declaration is
  split across two lines rather than sharing one type with its neighbours
  precisely so the width is stated for `val` alone and cannot be re-absorbed into
  the Integer run by a later edit.
  regression-test-core-test-cross-{float-const,global-init}, -single-const-value
  feature-p-a-local-var-section-array-initializer }
var lk: Integer;
begin
  if isLocal then
  begin
    if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
    lk := gKind;
    if lk = 8 then lk := 5;   { metaclass reference: the two tables number it differently }
    LocalInitSym[LocalInitCount]    := symIdx;
    LocalInitElem[LocalInitCount]   := elemIdx;
    LocalInitFOff[LocalInitCount]   := -1;
    LocalInitFLen[LocalInitCount]   := 0;
    LocalInitPStart[LocalInitCount] := 0;
    LocalInitPCount[LocalInitCount] := 0;
    LocalInitKind[LocalInitCount]   := lk;
    LocalInitVal[LocalInitCount]    := val;
    LocalInitValAux[LocalInitCount] := valAux;
    LocalInitTk[LocalInitCount]     := tkOrd;
    Inc(LocalInitCount);
  end
  else
  begin
    EnsurePendingInitCapacity(PendingInitCount);
    PendingInitSym[PendingInitCount]    := symIdx;
    PendingInitElem[PendingInitCount]   := elemIdx;
    PendingInitFOff[PendingInitCount]   := -1;
    PendingInitFLen[PendingInitCount]   := 0;
    PendingInitPStart[PendingInitCount] := 0;
    PendingInitPCount[PendingInitCount] := 0;
    PendingInitKind[PendingInitCount]   := gKind;
    PendingInitVal[PendingInitCount]    := val;
    PendingInitValAux[PendingInitCount] := valAux;
    PendingInitTk[PendingInitCount]     := tkOrd;
    Inc(PendingInitCount);
  end;
end;

function TryAssignThreadVarStorage(idx: Integer; const spelling: AnsiString;
                                  var why: AnsiString;
                                  var reason: Integer): Boolean;
{ Give one thread-local variable its slot in the TLS block's user area, or
  answer False with the reason in `why`. THE CALLER DECIDES WHAT A REFUSAL
  MEANS, which is the whole point of the split.

  IT IS A FUNCTION AND NOT A PROCEDURE BECAUSE THE TWO FRONTENDS MUST DIFFER
  HERE, AND ONLY HERE. Pascal turns every `why` into an Error: `threadvar` has
  never compiled, so refusing costs nothing and is the honest failure. C must
  NOT, because `__thread` compiles TODAY -- it is skipped, the variable gets one
  shared copy, and for a single-threaded program one copy shared IS one copy per
  thread, so those programs are correct and refusing would break them. See the
  C caller, which warns and leaves the shared storage in place.

  Everything ABOVE that fork is identical for both and lives here once: the same
  five refusal reasons, the same bump allocator, the same TlsUserUsed. A second
  copy of this list is the thing normalise-dont-special-case names -- two
  spellings of "may this be thread-local" that agree today and drift the first
  time one of them learns a sixth reason.

  `reason` CARRIES WHICH ONE, because the caller's policy is not uniform across
  the five and a string cannot be branched on. Pascal ignores it and Errors on
  all of them; C Errors on TLSREFUSE_AREAFULL alone and warns on the rest. The
  split is argued at the TLSREFUSE_* constants in defs.inc, with the
  measurement: four of the five fire in an ordinary build with no flag, so
  "C should just Error too" would delete `__thread` on every target but x86-64
  and in every --emit-obj build, for programs that are CORRECT today.
  THE POLICY STAYS IN THE CALLERS. This function still decides storage and
  nothing else -- an `if frontend = C` here is the shape the split prevents.

  THE STORAGE IS THE ONLY THING THIS DECIDES. Addressing happens later and in
  one place -- ThreadVarRewriteRange, run from CompileAST -- which is why there
  is no second copy of "is this thread-local" anywhere between here and the
  backend, and why the C frontend needs no addressing code at all. The symbol
  has ALREADY been given ordinary global BSS storage by the time this runs; that
  storage is simply never used. Leaving it costs a few bytes and buys the
  failure mode argued for at SymTlsOffset: a path nobody taught reads a
  process-wide global instead of a wild address.

  feature-p-threadvar-is-not-supported-at-any-scope
  bug-c-__thread-is-accepted-and-silently-ignored-so-thread-local-storage-is-shared }
var tk: TTypeKind; sz, align, off: Integer;
begin
  { EVERY `why` BELOW STATES A FACT AND NEVER A CONSEQUENCE. One caller refuses
    on it and the other degrades on it, so a reason that says "this refuses
    instead" is wrong in C's mouth -- it was, for one build -- and a reason that
    says "one copy is shared" would be wrong in Pascal's. Each caller appends
    what it did. }
  TryAssignThreadVarStorage := False;
  why := '';
  reason := TLSREFUSE_NONE;
  if not TargetHasTlsBlock then
  begin
    why := spelling + ' needs a per-thread block, and only x86-64, i386, aarch64 and '
         + 'arm32 install one (see TargetHasTlsBlock). Answering with the parent '
         + 'thread''s block would be a plausible wrong address rather than a null '
         + 'anything could test for -- the same reason __pxxTlsBase refuses here.';
    reason := TLSREFUSE_ARCH;
    Exit;
  end;
  if not TlsMainInstalled then
  begin
    why := spelling + ' needs the per-thread block the program entry point installs, '
         + 'and --emit-obj/--shared have no ELF entry point, so nothing installs '
         + 'one. `gs:` with no base does not read 0, it FAULTS -- and inside a '
         + 'glibc host it succeeds and returns glibc''s TCB, which is worse.';
    reason := TLSREFUSE_NOINSTALL;
    Exit;
  end;

  tk := Syms[idx].TypeKind;
  { A C array (and below, a C struct) is placed here too: IRAppend redirects
    the symbol's ADDRESS, which is the only way C reaches either.
    feature-c-thread-local-arrays }
  if (Syms[idx].IsArray or (SymDynDepth[idx] > 0))
     and not (CProgramMode and Syms[idx].IsArray and (SymDynDepth[idx] = 0)) then
  begin
    why := spelling + ' ' + Syms[idx].Name + ': an array is not supported yet. '
         + 'The mechanism is the TLS block''s user area and an array fits it; what is '
         + 'missing is that several paths reach an array through its SYMBOL (bounds, '
         + 'dynamic-array handles, the element type) and a thread-local reference is '
         + 'rewritten into a pointer dereference before they see it. Scalars first.';
    reason := TLSREFUSE_ARRAY;
    Exit;
  end;
  if not (TypeIsOrdinal(tk) or TypeIsFloat(tk) or (tk = tyCurrency) or (CProgramMode and (tk = tyRecord))) then
  begin
    why := spelling + ' ' + Syms[idx].Name + ': only ordinal, pointer and floating-point '
         + 'thread-local variables are supported. A managed type (string, interface, '
         + 'dynamic array, Variant) additionally needs per-thread INITIALISATION and '
         + 'FINALISATION at thread start and exit, which no thread hook exists for yet; '
         + 'a record or set is reached through its symbol by paths that never see the '
         + 'rewritten reference. Both are rungs above this one.';
    reason := TLSREFUSE_TYPE;
    Exit;
  end;

  sz := SymAllocSize[idx];
  if sz <= 0 then sz := TypeSlotSize(tk);
  align := TypeAlign(tk);
  { a C struct may carry any alignment up to max_align_t's; the per-record
    answer (CRecAlign) lives in the C frontend, included later }
  if CProgramMode and (tk = tyRecord) then align := 16;
  if align < 1 then align := 1;
  off := AlignTo(TlsUserUsed, align);
  if off + sz > TlsUserBytes then
  begin
    why := spelling + ' ' + Syms[idx].Name + ': the per-thread variable area is full ('
         + AIntToStr(TlsUserBytes) + ' bytes). It is a fixed cap and not a shortage '
         + 'of memory: the block is reserved by EmitTlsMainInstall, which runs before '
         + 'parsing, so its size is baked in before any thread-local has been seen. '
         + 'Raise it on the COMMAND LINE and recompile this program -- no compiler '
         + 'rebuild: -dPXX_TLS_USER_4K, _8K or _16K (also _0, _1K, _2K to shrink it). '
         + 'lib/rtl/palthread.pas reads the real size through __pxxTlsBlockSize, so '
         + 'it follows without being edited.';
    reason := TLSREFUSE_AREAFULL;
    Exit;
  end;
  SymTlsOffset[idx] := TLS_USER_FIRST_OFF + off;
  TlsUserUsed := off + sz;
  TryAssignThreadVarStorage := True;
end;

function CElfTlsByAddress(sym: Integer): Boolean;
{ The ELF TLS twin of CTlsReachedByAddress: an array or struct `__thread` in an
  x86-64 object keeps its symbol, and IRAppend redirects its address.
  feature-c-thread-local-in-x86-64-objects }
begin
  Result := CProgramMode and (sym >= 0) and (sym < SymCount) and SymElfTls[sym]
            and (Syms[sym].IsArray or (Syms[sym].TypeKind = tyRecord));
end;

function CTlsReachedByAddress(sym: Integer): Boolean;
{ A C thread-local that keeps its symbol (an array or a struct): IRAppend
  redirects its address and ThreadVarRewriteRange leaves it alone. Scalars
  are rewritten into AN_DEREF(AN_TLSBASE) instead. feature-c-thread-local-arrays }
begin
  Result := CProgramMode and (sym >= 0) and (sym < SymCount)
            and (SymTlsOffset[sym] >= 0)
            and (Syms[sym].IsArray or (Syms[sym].TypeKind = tyRecord));
end;

procedure AssignThreadVarStorage(idx: Integer);
{ Pascal's arm of the fork above: every refusal is an Error.

  REFUSING IS A FEATURE HERE, not a gap to apologise for -- `threadvar` has
  never compiled at any scope, so no working program can regress, and every
  refusal names what would have to change. The C frontend reaches the same
  allocator and does NOT do this; see TryAssignThreadVarStorage for why the two
  are allowed to differ at exactly this point and nowhere else. }
var why: AnsiString; reason: Integer;
begin
  { `reason` is read by the C caller and deliberately ignored here: Pascal's
    policy is uniform across all five, which is what makes refusing free. }
  if not TryAssignThreadVarStorage(idx, 'threadvar', why, reason) then Error(why);
  TlsStrictUsed := True;
end;

procedure ImportExternVars(const idx: array of Integer; n: Integer);
{ `external ['lib'] [name 'sym'];` behind variables, CurTok behind `external`.
  Each gets an imported procedure of that link name, declared by tokens put in
  front of what follows: its address, which the dynamic linker fills in, is the
  variable's. IRAppend redirects every access.
  feature-p-external-variables-in-executables }
var lib, sym: AnsiString; i, at, m, sOff, sLen: Integer;
    t: array[0..15] of TRawToken;
  procedure Put(k: TTokenKind; const s: AnsiString);
  begin
    t[m] := Tokens[at - 1];
    t[m].Kind := k;
    t[m].SOffset := TokCharsAppend(s);
    t[m].SLen := Length(s);
    Inc(m);
  end;
begin
  lib := ''; sym := '';
  if (CurTok.Kind <> tkSemicolon) and not ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'name')) then
  begin
    if not TakeStrInitSpan(sOff, sLen) then Error('external: expected the name of a library');
    lib := GetTokenStrFromRaw(sOff, sLen);
  end;
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'name') then
  begin
    Next;
    if not TakeStrInitSpan(sOff, sLen) then Error('external name: expected a string');
    sym := GetTokenStrFromRaw(sOff, sLen);
  end;
  if CurTok.Kind <> tkSemicolon then Error('external: expected '';'' after a variable directive');
  { CurTok is the `;`; what follows it starts at TokPos }
  at := TokPos;
  { back into the var section, if more of it follows }
  if (Tokens[at].Kind = tkIdent) and
     ((Tokens[at + 1].Kind = tkColon) or (Tokens[at + 1].Kind = tkComma)) then
  begin
    m := 0;
    Put(tkVar, 'var');
    InsertTokens(at, t, m);
  end;
  for i := 0 to n - 1 do
    if idx[i] >= 0 then
    begin
      if ExtVarCount >= Length(ExtVarSym) then
      begin
        SetLength(ExtVarSym, ExtVarCount + 16);
        SetLength(ExtVarProc, ExtVarCount + 16);
      end;
      ExtVarSym[ExtVarCount] := idx[i];
      ExtVarProc[ExtVarCount] := -1;
      m := 0;
      Put(tkProcedure, 'procedure');
      Put(tkIdent, '__pxxextvar' + AIntToStr(ExtVarCount));
      Put(tkSemicolon, ';');
      Put(tkIdent, 'cdecl');
      Put(tkSemicolon, ';');
      Put(tkIdent, 'external');
      if lib <> '' then Put(tkString, lib);
      Put(tkIdent, 'name');
      if sym <> '' then Put(tkString, sym) else Put(tkString, Syms[idx[i]].Name);
      Put(tkSemicolon, ';');
      InsertTokens(at, t, m);
      Inc(ExtVarCount);
    end;
  Next;
end;

procedure ParseVarSection;
var semiTok: array[0..0] of TRawToken;
    names: array[0..MAX_DECL_NAMES-1] of AnsiString; n, i, idx: Integer; tk: TTypeKind;
    isArr, isDyn: Boolean; arrLo, arrHi: Integer; elemTk: TTypeKind;
    initElem: Integer; initVal: Int64;
    absTarget: Integer;   { `x: T absolute y` — y's symbol, or -1 }
    absBss, absOff, absFld, absRec: Integer;   { `x: T absolute y.f`: f's offset in y }
    initDepth, scOff, scLen: Integer;
    vNDims, vRowSpan: Integer;   { the declared array's dimension count and INNERMOST span, for a char-array row literal }
    vIsLocal: Boolean;   { this declaration is inside a routine: elements go to LocalInit*, not PendingInit* }
    declTypeNOff, declTypeNLen: Integer;   { single-named-type span, for `parallel for` capture }
    grpIdx: array[0..MAX_DECL_NAMES-1] of Integer;  { the previous declaration group's symbols }
    grpN: Integer;                                   { ...and how many; 0 before the first }
    dirName, dupKind, dupName: AnsiString;
  grpHadInit: Boolean;
    fvKind, fvAux: Integer; fvVal: Int64;   { TryParseInitValForm's non-ordinal value form }
    dynRowsReal, drRows, drRowLen, drRowLo, drDepth, drK, drNode: Integer;   { see the dyn-of-rows arm }
begin
  grpHadInit := False;
  Next;
  dynRowsReal := -1;
  { Stop at section / declaration-introducer keywords: these are plain
    identifiers in this dialect, so a `var` block would otherwise consume the
    next one as a variable name. Besides the section words (implementation/
    initialization/finalization), this includes the decl-introducers that may
    follow a var section — `constructor`/`destructor` (method-impl bodies),
    `generic`/`specialize`/`operator`, and `label` — matching the top-level
    decl loop's soft-ident set. Without this, `var g: Integer; destructor
    TFoo.Destroy;` mis-reads `destructor` as a var name (real tokens like
    tkProcedure/tkFunction/tkBegin already stop the loop; the soft ones did
    not). See bug-var-section-eats-constructor-destructor. }
  { WHICH TABLE every initializer element in this section goes into. Read once,
    at the TOP, rather than at each registration: the seven sites that used to
    write PendingInit* unconditionally are exactly why a routine-local array
    initializer was refused instead of supported.

    IT USED TO BE READ IN THE MIDDLE, after the dynamic-array arm rather than
    before it, and that is what made the eighth site's fix wrong at first: the
    dynamic arm called RegisterVarInitElem with whatever the PREVIOUS
    declaration group had left in vIsLocal, so a routine-local `var v: array of
    Integer = (1,2,3)` registered a FILE-SCOPE initializer, the program entry
    assigned into a symbol index belonging to a rolled-back routine scope, and
    Length(v) read 0 and the first index SEGFAULTED. `CurProc` does not change
    inside this procedure, so there was never a reason for the read to sit
    anywhere but here. A "read once" that is read once per SHAPE is not read
    once. }
  vIsLocal := CurProc >= 0;
  grpN := 0;
  while (CurTok.Kind = tkIdent) and
        not CaseEqual(CurTok.SVal, 'implementation') and
        not CaseEqual(CurTok.SVal, 'initialization') and
        not CaseEqual(CurTok.SVal, 'finalization') and
        not CaseEqual(CurTok.SVal, 'constructor') and
        not CaseEqual(CurTok.SVal, 'destructor') and
        not CaseEqual(CurTok.SVal, 'generic') and
        not CaseEqual(CurTok.SVal, 'specialize') and
        not CaseEqual(CurTok.SVal, 'operator') and
        { ...and `threadvar`, which introduces a section of its own. Without it
          `var a: Integer; threadvar t: Integer;` reads `threadvar` as the next
          variable NAME and `t` as a syntax error two tokens later -- a
          diagnostic about the wrong token, which is how the previous soft
          section words got onto this list too. }
        not CaseEqual(CurTok.SVal, 'threadvar') and
        not CaseEqual(CurTok.SVal, 'resourcestring') and
        not CaseEqual(CurTok.SVal, 'label') do
  begin
    { A TRAILING VAR DIRECTIVE -- `var GCount: Integer; cvar;` -- which is how a
      global says it is part of this object's linkable surface. It follows the
      semicolon that ENDS the declaration, exactly as a routine's `cdecl` does,
      so it arrives here looking like the start of the next declaration; what
      separates the two is the token AFTER it (a variable name is followed by
      `,` or `:`, a directive by `;`).

      WHY AN EXPLICIT MARKER, when the C half exports every file-scope variable
      a translation unit defines. That asymmetry is the two LANGUAGES, not an
      inconsistency: C 6.9.2 gives a file-scope variable external linkage as a
      language rule, so exporting it is reading C. Pascal gives a program's
      `var` block no linkage concept at all, so there is nothing to read and the
      compiler must choose -- and this writer already chose, one screen up, for
      routines: only `cdecl` exports, "so an object cannot collide with its host
      over an RTL name". Exporting every global would contradict that in the
      same file, and it is the loud kind of wrong: `var i: Integer` in two pxx
      objects, or against a host's own `i`, is a duplicate definition the link
      refuses. `cvar` is FPC's spelling for the same intent and did not parse at
      all before this, so nothing existing changes meaning.

      The marker is the WHOLE condition -- no provenance test beside it. An
      earlier version marked every global of the file the user named, which is
      wrong in both directions: a unit of a multi-unit program that writes
      `cvar` means it, and a program's unmarked globals are not an interface
      just because the user typed the filename.
      bug-a-a-pascal-cdecl-program-emits-no-data-symbols-either }
    if (grpN > 0) and (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
       (Tokens[TokPos].Kind <> tkColon) and (Tokens[TokPos].Kind <> tkComma) and
       (CaseEqual(CurTok.SVal, 'cvar') or CaseEqual(CurTok.SVal, 'public') or
        CaseEqual(CurTok.SVal, 'external')) then
    begin
      dirName := CurTok.SVal;
      Next;
      { `external` on a variable is an IMPORT and only an object can hold one.
        Outside --emit-obj there is nothing for the name to bind to, and the
        keyword would do what it did before this was implemented: allocate our
        own storage and read zero forever. Refused rather than accepted,
        because a silent zero is the failure this whole family is about.
        bug-a-a-pascal-global-cannot-import-a-c-global }
      if CaseEqual(dirName, 'external') then
      begin
        if grpHadInit then
          Error('external: an imported variable cannot have an initializer -- '
                + 'the definition is elsewhere and this value would never be '
                + 'written anywhere');
        if not EmitObjMode then
        begin
          if CurProc >= 0 then Error('external: a local variable has no linkage');
          ImportExternVars(grpIdx, grpN);
          Continue;
        end;
      end;
      if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'name') then
        Error(dirName + ' name ''...'': an explicit link name for a variable is '
              + 'not supported yet; `cvar` exports it under the identifier as '
              + 'written, case preserved');
      if CurTok.Kind <> tkSemicolon then
        Error(dirName + ': expected '';'' after a variable directive');
      if CurProc >= 0 then
        Error(dirName + ': a local variable has no linkage');
      for i := 0 to grpN-1 do
        if (grpIdx[i] >= 0) and (Syms[grpIdx[i]].Name <> '') then
        begin
          SymObjDataScope[grpIdx[i]] := True;
          { The import direction. Its storage stays allocated and unused, which
            is what the C half does too (measured: an `extern int Big[1000];`
            translation unit has the same .bss as the defining one) -- the
            writer retargets every reference to the UND symbol, so the slot is
            never addressed. Filed separately rather than fixed here, because
            it is one wasted reservation in both frontends and not a wrong
            value: feature-a-an-extern-only-variable-still-reserves-its-storage }
          if CaseEqual(dirName, 'external') then
            SymObjDataExternOnly[grpIdx[i]] := True;
          if PxxDbgEnabled('a.plink') then
            WriteLn('PXXDBG a.plink export ', Syms[grpIdx[i]].Name,
                    ' off=', Syms[grpIdx[i]].Offset,
                    ' size=', SymAllocSize[grpIdx[i]],
                    ' via=', dirName,
                    ' import=', Ord(SymObjDataExternOnly[grpIdx[i]]));
        end;
      Eat(tkSemicolon);
      Continue;
    end;
    n := 0;
    repeat
      if n >= MAX_DECL_NAMES then Error('too many comma-separated names in one var declaration');
      dupKind := VarNameTakenHere(CurTok.SVal, False, True, True);
      if dupKind <> '' then
      begin
        { a reference to a nested routine has already been rewritten to its
          mangled name (Inner$82), token span included; name the routine }
        dupName := CurTok.SVal;
        if Pos('$', dupName) > 1 then dupName := Copy(dupName, 1, Pos('$', dupName) - 1);
        ErrorRecover('duplicate identifier "' + dupName + '": already declared in this scope as '
                     + dupKind);
      end;
      names[n] := CurTok.SVal; Inc(n); Next;
    until not Eat(tkComma);
    Expect(tkColon, ':');
    { Record a SINGLE named type's span (`x: TGrid;`) for `parallel for` capture —
      the worker names its accessor `^TGrid`. Anonymous types (`array[..] of T`,
      `^P`, `set of ...`) leave it 0 (Phase B-2 synthesizes a name). }
    declTypeNOff := 0; declTypeNLen := 0;
    if (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
       ((Tokens[TokPos].Kind = tkSemicolon) or (Tokens[TokPos].Kind = tkBegin) or
        (Tokens[TokPos].Kind = tkEnd)) then
    begin
      declTypeNOff := Tokens[TokPos-1].SOffset;
      declTypeNLen := Tokens[TokPos-1].SLen;
    end;
    ParseDeclTypeDesc;
    { Mirror the descriptor into the locals the initializer handling below reads.
      That code is about the `= value` clause, not about types, so it keeps the
      names it always had. }
    isArr := VDIsArr; isDyn := VDIsDyn; arrLo := VDArrLo; arrHi := VDArrHi;
    elemTk := VDElemTk; tk := VDTk;

    { `var v: Integer deprecated;` -- a HINT DIRECTIVE on a variable. `type` and
      `const` declarations and routine headers already skipped these; a var
      declaration did not, and answered `unknown type: deprecated` because the
      leftover identifier was read as the next declaration. fpc takes a hint
      before `absolute`, after it, and around an `= value` clause alike, so the
      skip runs here and again before the terminating `;`. Both calls are
      no-ops when there is nothing to skip. }
    SkipHintDirectives;
    { `x: cint cvar; external;` -- fpc wants no semicolon in front of the first
      directive either. feature-p-external-variables-in-executables }
    if (CurTok.Kind = tkIdent) and (CurProc < 0) and
       (CaseEqual(CurTok.SVal, 'cvar') or CaseEqual(CurTok.SVal, 'external') or
        CaseEqual(CurTok.SVal, 'public')) then
    begin
      semiTok[0] := Tokens[TokPos - 1];
      semiTok[0].Kind := tkSemicolon;
      InsertTokens(TokPos - 1, semiTok, 1);
      Dec(TokPos);
      Next;
    end;

    { `b: Integer absolute a;` — b SHARES a's storage (a classic Pascal overlay).
      `absolute` was not recognised at all and was silently swallowed, so b became an
      INDEPENDENT variable: reading it gave 0 and writing it never touched a. Wrong
      values, no diagnostic.

      Aliasing is exactly "same storage": give the new symbol the target's offset and
      scope instead of allocating its own. Only a plain named variable may be the
      target, and it must live in the same scope class (both global, or both local to
      this routine) — anything else is rejected loudly rather than half-supported. }
    absTarget := -1;
    absOff := 0;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'absolute') then
    begin
      Next;
      if CurTok.Kind <> tkIdent then Error('absolute: expected a variable name');
      absTarget := FindSym(CurTok.SVal);
      if absTarget < 0 then Error('absolute: unknown variable ' + CurTok.SVal);
      if Syms[absTarget].Kind = skConst then
        Error('absolute: target must be a variable, not a constant');
      { A by-ref target used to be refused here, on the reasoning that its slot
        holds an ADDRESS so copying the Offset would alias the pointer word
        rather than the pointee. The reasoning is right; the conclusion was
        wrong, because the compiler already HAS the representation for "the
        storage is at this slot's contents" -- it is what IsRef means, and every
        read, write, @ and SizeOf path already honours it.

        So the overlay copies the target's ADDRESSING MODE, not just its offset
        (see the alloc loop below): Kind and IsRef come from the target and the
        declared type stays the declaration's. Nothing new is lowered.

        This matters because an untyped `var x` has NO other spelling: you get a
        name with no type, and `absolute` is one of the two ways to give it one
        (the other being a hard cast). Turbo Pascal, Delphi and FPC code all use
        it, so bit-level work over an untyped buffer hit this at its first
        routine. bug-a-absolute-cannot-overlay-an-untyped-var-parameter }
      { A local overlaying a global (or the reverse) would alias a FRAME offset onto a
        DATA offset — two different address spaces. Reject rather than half-support. }
      if (CurProc >= 0) and (Syms[absTarget].Kind = skGlobal) and not PasSourceNow then
        Error('absolute: a local cannot overlay a global');
      if (CurProc < 0) and (Syms[absTarget].Kind <> skGlobal) then
        Error('absolute: a global can only overlay a global');
      { a dynamic array is a handle, and so must be what it overlays
        bug-p-a-dynamic-array-cannot-overlay-a-variable }
      if VDIsDyn and not (PasSourceNow and
         ((Syms[absTarget].IsArray and (Syms[absTarget].ArrLen = -1)) or
          (not Syms[absTarget].IsArray and (Syms[absTarget].TypeKind in [tyAnsiString, tyPointer])))) then
        Error('absolute: a dynamic array can only overlay a dynamic array, a string or a pointer');
      Next;
      { `c: Char absolute d.f.g` -- a field's storage. FPC's SysUtils declares
        DecimalSeparator so, over DefaultFormatSettings. }
      absFld := -1;
      absRec := Syms[absTarget].RecName;
      while CurTok.Kind = tkDot do
      begin
        if absFld < 0 then
        begin
          if (Syms[absTarget].TypeKind <> tyRecord) or Syms[absTarget].IsArray then
            Error('absolute: only a record variable has fields to overlay');
          if Syms[absTarget].IsRef then
            Error('absolute: a field of a by-reference parameter cannot be overlaid');
        end
        else if (UFldTk[absFld] <> Ord(tyRecord)) or UFldIsArray[absFld] then
          Error('absolute: only a record field has fields to overlay');
        Next;
        if (CurTok.Kind <> tkIdent) or (absRec < REC_UCLASS_BASE) then
          Error('absolute: expected a field name');
        absFld := FindUField(absRec - REC_UCLASS_BASE, CurTok.SVal);
        if absFld < 0 then Error('absolute: unknown field ' + CurTok.SVal);
        absOff := absOff + UFldOff_[absFld];
        absRec := UFldRec_[absFld];
        Next;
      end;
    end;

	    grpN := n;
	    grpHadInit := False;
	    for i := 0 to n-1 do
	    begin
	      grpIdx[i] := -1;
	      absBss := BSSSize;
	      idx := AllocFromDeclTypeDesc(names[i]);
	      if (absTarget >= 0) and (Syms[idx].Kind = skGlobal) then
	        BSSSize := absBss;   { an overlay needs no storage of its own }
	      grpIdx[i] := idx;   { the group a trailing `cvar`/`public` would apply to }
	      { A `threadvar` section runs this same parser -- one grammar, one set of
	        type rules, one place that knows about `absolute` and initialisers --
	        and differs only in where the storage comes from. }
	      if ParsingThreadVar then
	      begin
	        { `threadvar t: Integer absolute x` would ask for one variable to be
	          both per-thread and an overlay of a process-wide one. Refused here
	          rather than left to produce the overlay silently -- the overlay arm
	          below writes Syms[].Offset, and a threadvar is not addressed through
	          Syms[].Offset at all, so the request would have been ACCEPTED and
	          IGNORED. }
	        if absTarget >= 0 then
	          Error('threadvar ' + names[i] + ': `absolute` overlays a specific '
	              + 'variable''s storage, which is process-wide; a threadvar has one '
	              + 'copy per thread. The two cannot both be true of one name.');
	        AssignThreadVarStorage(idx);
	      end;
	      if declTypeNOff <> 0 then begin SymDeclTypeNOff[idx] := declTypeNOff; SymDeclTypeNLen[idx] := declTypeNLen; end;
	      { `absolute` overlay: take the target's storage instead of our own. The alloc
	        already reserved a slot; a global's was given back above, a local's is left,
	        which costs a few bytes of frame.
	        A FIXED array overlays exactly the same way — its Offset is the base of
	        its contiguous storage — and `b: array[0..3] of Byte absolute i` is the
	        canonical byte-view idiom, so it is included. It used to be excluded and
	        the exclusion was SILENT: the array kept its own slot, read 0 and swallowed
	        writes. A DYNAMIC array is refused instead, loudly: its slot holds a heap
	        handle, so overlaying it would reinterpret the target's bytes as a pointer
	        and free them.
	        bug-a-an-absolute-array-overlay-is-silently-ignored }
	      if absTarget >= 0 then
	      begin
	        { Storage is OFFSET **plus ADDRESSING MODE**, and taking only the
	          first is what made the by-ref case unrepresentable. A by-ref
	          parameter's slot holds an ADDRESS, so an overlay that copied the
	          offset alone read the pointer word as the user's data -- eight bytes
	          of address -- which is exactly why that case was refused outright.

	          Copying Kind and IsRef makes the alias faithful for every access path
	          at once -- read, write, @, SizeOf -- instead of needing a new flag
	          consulted per lowering, because "where does this symbol's storage
	          live" is what those two fields already answer.

	          By-REF targets ONLY, and that is the whole of it: a by-VALUE
	          parameter and a local share ONE space -- both are `-FrameSize`
	          rbp-relative, allocated by the same counter -- so the plain Offset
	          copy already aliases a by-value param faithfully. (An earlier note
	          here guessed at a separate "parameter space" to explain the by-value
	          case reading wrong. It measured -O2, where the real cause was
	          register residency, and copying skParam onto the overlay segfaults
	          because the two Kinds differ in PROLOGUE SPILL, not in address
	          space.) bug-a-absolute-cannot-overlay-an-untyped-var-parameter }
	        Syms[idx].Offset := Syms[absTarget].Offset + absOff;
	        { Two symbol indices, ONE slot -- and this is the only alias in the
	          language that takes no ADDRESS, so the IR_LEA/IR_SLOTADDR scan that
	          every register-residency and inlining guard runs cannot see it. Six
	          copies of that scan each answered "not aliased" and the -O2 param
	          residency then cached `v` in r14 while a write through the overlay
	          went to the frame slot: `procedure P(v: Integer); var w: Byte
	          absolute v; begin w := 5 ... end` was correct at -O0/-O1 and silently
	          wrong at -O2. Recorded on BOTH sides, because either index is equally
	          a residency candidate, and read by SymSlotEscapes.
	          bug-a-an-absolute-overlay-of-a-by-value-parameter-is-lost }
	        SymAbsAliased[idx]       := True;
	        SymIsOverlay[idx]        := True;
	        SymAbsAliased[absTarget] := True;
	        { a local over a global: the storage is the global's
	          bug-p-a-local-cannot-overlay-a-global-by-absolute }
	        if (Syms[absTarget].Kind = skGlobal) and (Syms[idx].Kind <> skGlobal) then
	          Syms[idx].Kind := skGlobal;
	        if Syms[absTarget].IsRef then
	        begin
	          Syms[idx].Kind  := Syms[absTarget].Kind;
	          Syms[idx].IsRef := True;
	        end;
	      end;
	    end;
	    grpHadInit := Eat(tkEq);
	    { A `threadvar` cannot carry one. HERE, at the `=` itself, and not in
	      RegisterVarInitElem: that helper is the funnel for the ARRAY element
	      forms only -- the plain scalar arm below writes PendingInit* inline, so
	      a guard there let `threadvar t: LongInt = 5` compile clean and silently
	      initialise the main thread's copy alone. Measured, not reasoned: the
	      first version of this refusal WAS in the helper, and this exact line is
	      the row that walked past it.

	      The reason it is refused at all is not syntax. Both initializer tables
	      are flushed ONCE, by program-entry code on the main thread, so the value
	      would reach that thread's copy and no other -- accepted, silent, and
	      wrong in precisely the threads the declaration exists for. }
	    if ParsingThreadVar and grpHadInit then
	      Error('a threadvar cannot have an initializer: the initializers run once, '
	          + 'at program entry on the main thread, so the value would reach that '
	          + 'thread''s copy and no other. Every thread''s copy starts zeroed (the '
	          + 'clone stub zeroes the whole block); assign it from the thread itself.');
	    if grpHadInit then
	    begin
	      { Constant initializer `= v` / `= (e0,e1,...)`. Recorded as pending
	        assignments compiled into the program entry just before `main begin`
	        (was silently discarded → globals read 0). Constants only; globals
	        only — a local section initializer should use inline `var x := v`. }
	      if n <> 1 then Error('initializer requires a single variable');
	      if (not isArr) and (not isDyn) and (tk <> tyRecord) then DropInitParens;
	      if CurProc >= 0 then
	      begin
	        { LOCAL var-section initializer `var a: UInt32 = 1;` — FPC-legal (an
	          assignment on entry, every call). Reuse the routine-local
	          typed-const machinery (flushed into the prologue): scalar
	          ordinal/float consts and string literals. Aggregates keep the
	          error. (rtl-generics' Adler32 declares two of these.) }
	        if (not isArr) and (not isDyn) and (tk = tyRecord) and (CurTok.Kind = tkLParen) then
	        begin
	          { …and the LOCAL record form, `var L: TRec = (n: 9)`, through the
	            same routine — the local typed-CONST spelling already used it. }
	          ParseRecordInitializerInto(idx, Syms[idx].RecName, PI_ELEM_NONE, True);
	          SkipHintDirectives;
	          Eat(tkSemicolon);
	          Continue;
	        end;
	        { A FIXED ARRAY falls THROUGH to the shared initializer loop below, which
	          reads its dimensions off the SYMBOL and now forks each element into
	          LocalInit* (see RegisterVarInitElem). It used to be refused here with
	          *"local var-section ARRAY initializer not supported; assign in
	          statements"* — a message that reads like a missing capability and was
	          a missing FORK: the same declaration at file scope has always worked,
	          and so has the local `const` spelling.

	          A DYNAMIC array falls through as well, since 2026-09-09. It used to be
	          refused here, narrowed to the half that was genuinely absent -- its
	          element list is an AST node and the local flush read only kinds that
	          hold a constant. That stopped being true when a routine-local
	          `var g: TGUID = ICom` gave FlushLocalInits a kind-10 arm, and the
	          refusal outlived its reason by three days. What was missing after
	          that was one FORK: the dynamic arm below wrote PendingInit* by hand
	          instead of going through RegisterVarInitElem, which is the same
	          defect this whole block was created to remove and the seventh
	          instance of it.
	          feature-p-a-routine-local-dynamic-array-initializer }
	        if not isArr then
	        begin
	        if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
	        LocalInitSym[LocalInitCount]  := idx;
	        LocalInitElem[LocalInitCount] := PI_ELEM_NONE;
	        LocalInitFOff[LocalInitCount] := -1;
	        if (((CurTok.Kind = tkString) and (Tokens[TokPos].Kind = tkPlus)) or
	            ((CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkPlus) and
	             (tk in [tyString, tyAnsiString, tyFixedString, tyShortString]))) and
	           TakeStrInitSpan(scOff, scLen) then
	        begin
	          LocalInitKind[LocalInitCount]   := 1;
	          LocalInitVal[LocalInitCount]    := scOff;
	          LocalInitValAux[LocalInitCount] := scLen;
	          LocalInitTk[LocalInitCount]     := Ord(tk);
	        end
	        else if CurTok.Kind = tkString then
	        begin
	          LocalInitKind[LocalInitCount] := 1;
	          LocalInitVal[LocalInitCount]  := Tokens[TokPos - 1].SOffset;
	          LocalInitValAux[LocalInitCount] := Tokens[TokPos - 1].SLen;
	          LocalInitTk[LocalInitCount]     := Ord(tk);
	          Next;
	        end
	        else if TryParseInitValForm(tk, Ord(Syms[idx].PtrElemTk),
	                                    fvKind, fvVal, fvAux) then
	        begin
	          { The routine-local twin of the global `= @Something` arm
	            further down this same procedure. FlushLocalInits already
	            reads kinds 2 and 4; only the parse was missing. }
	          LocalInitKind[LocalInitCount]   := fvKind;
	          LocalInitVal[LocalInitCount]    := fvVal;
	          LocalInitValAux[LocalInitCount] := fvAux;
	          LocalInitTk[LocalInitCount]     := Ord(tk);
	        end
	        else
	        begin
	          LocalInitKind[LocalInitCount] := 0;
	          LocalInitVal[LocalInitCount]  := ParseInitValTk(tk);
	          LocalInitTk[LocalInitCount]   := Ord(tk);
	        end;
	        Inc(LocalInitCount);
	        Eat(tkSemicolon);
	        Continue;
	        end;   { not isArr }
	      end;
	      { `var v6: array of array[0..2] of LongInt = ((1, 2, 3), (4, 5, 6))`
	        (fpc-testsuite tarray15, line 36): a dynamic array of fixed ROWS from
	        an element list. fpc accepts it at a declaration and refuses the
	        statement spelling. The literal is laid out as a hidden STATIC
	        `array[0..rows-1, rowLo..rowHi]` by the parenthesised initialiser
	        below, unchanged, and the declaration then becomes `v6 := hidden` --
	        the fixed-array-to-dyn assignment ir.inc already row-copies
	        (FixedArrayAsArrayCtor). That assignment is registered AFTER the
	        hidden array's elements, at the bottom of this loop, so a local's
	        elements are stored before they are copied. Plain ordinal and float
	        rows only: a managed element would be copied without the retain the
	        element path gives, and the refusal below still names everything else.
	        bug-a-a-static-array-assigned-to-a-dynamic-array-stores-its-address }
	      if isDyn and (SymDynElemRowLen[idx] > 0) and (CurTok.Kind = tkLParen) and
	         (TypeIsOrdinal(elemTk) or TypeIsFloat(elemTk) or (elemTk = tyCurrency)) then
	      begin
	        drRows := 1; drDepth := 1; drK := TokPos;
	        while (drK < TokCount) and (drDepth > 0) do
	        begin
	          if Tokens[drK].Kind = tkLParen then Inc(drDepth)
	          else if Tokens[drK].Kind = tkRParen then Dec(drDepth)
	          else if (Tokens[drK].Kind = tkComma) and (drDepth = 1) then Inc(drRows);
	          Inc(drK);
	        end;
	        drRowLen := SymDynElemRowLen[idx];
	        drRowLo := VDElemRowLo;
	        dynRowsReal := idx;
	        idx := AllocArray('$dynrows' + AIntToStr(dynRowsReal), elemTk, 0, drRows * drRowLen - 1);
	        SymArrNDims[idx] := 2;
	        SymArrDimLo[idx * MAX_ARR_DIMS]       := 0;
	        SymArrDimSpan[idx * MAX_ARR_DIMS]     := drRows;
	        SymArrDimLo[idx * MAX_ARR_DIMS + 1]   := drRowLo;
	        SymArrDimSpan[idx * MAX_ARR_DIMS + 1] := drRowLen;
	        isDyn := False; isArr := True;
	        arrLo := 0; arrHi := drRows * drRowLen - 1;
	      end;
	      if isDyn then
	      begin
	        { `var v: array of LongInt = (1, 2, 3);` -- objfpc spells it with
	          parens (fpc-testsuite tarray15), Delphi with brackets (tarray16).
	          A dynamic array is a HEAP object, so there is no constant form to
	          bake into Data[]: the initialiser stays an expression and runs at
	          program entry as the assignment it is (PendingInit kind 10). That
	          also means it meets the SAME retag in ir.inc's AN_ASSIGN the
	          statement spelling meets, so `v := (1,2,3)` at declaration and
	          `v := [1,2,3]` below it cannot disagree about what the literal is.

	          `= Nil` needs nothing: a dynamic array is already nil, and emitting
	          an assignment for it would only give the entry code work to do. }
	        if CurTok.Kind = tkNil then
	        begin
	          Next;
	          SkipHintDirectives;
	          Eat(tkSemicolon);
	          Continue;
	        end;
	        if (CurTok.Kind <> tkLParen) and (CurTok.Kind <> tkLBrack) then
	          Error('dynamic array initializer must be nil or an element list');
	        { THROUGH RegisterVarInitElem, not by hand: this arm wrote PendingInit*
	          directly, so a ROUTINE-LOCAL declaration recorded a FILE-SCOPE
	          initializer against a symbol whose index is rolled back with the
	          routine. That is the eighth instance of the fork this helper exists
	          to own, and it is the whole of what was missing once the local flush
	          learned kind 10. }
	        initVal := ParseDynArrayInitElemsAST(0);
	        RegisterVarInitElem(idx, PI_ELEM_NONE, 10, initVal, 0, Ord(tk), vIsLocal);
	        { THE AST ARENA IS PER-PROC SCRATCH and this is the one pending-init
	          kind that keeps a NODE rather than a constant, so it is the one that
	          can be handed out again before it is read. Every proc body parsed
	          between here and CompilePendingGlobalInits resets ASTNodeCount to the
	          floor, and so does that emitter itself after EACH init -- so with two
	          initialised arrays the second one's nodes were re-allocated as the
	          first one's assignment and the compile died with `invalid IR node
	          reference in store_mem value`. One array was fine; the shape needed
	          the first list to be at least as long as the second. Raise the floor,
	          which is exactly what ASTArenaFloor exists for (see defs.inc, and
	          bug-nilpy-module-ast-recycled-by-nested-unit-compile, the same defect
	          in the NilPy module parse). }
	        if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
	        SkipHintDirectives;
	        Eat(tkSemicolon);
	        Continue;
	      end;
	      { How many dimensions the flat store really has -- SymArrNDims is 0 for a
	        1-D array and >= 2 otherwise -- read here because BOTH initialiser
	        shapes below need it: the parenthesised loop to tell a char ROW from a
	        single Char, and the bare-literal arm to refuse an N-D array. }
	      vNDims := SymArrNDims[idx];
	      if vNDims < 2 then vNDims := 1;
	      if (CurTok.Kind = tkLParen) and (isArr or (tk = tyRecord) or not PasSourceNow) then
	      begin
	        { …or a RECORD var: `var R: TRec = (n: 7; s: 'seven')`. FPC treats a
	          var initialiser as a writable typed const, and the const spelling
	          has worked here for as long as records have — this path had learned
	          parenthesised initialisers for ARRAYS only, so the record form was
	          answered with *"requires an array variable"*, a diagnostic that
	          names the gap it is. Same routine both sides now.
	          bug-p-a-record-typed-var-initialiser-is-refused }
	        if (not isArr) and (tk = tyRecord) then
	        begin
	          ParseRecordInitializerInto(idx, Syms[idx].RecName, PI_ELEM_NONE, False);
	          SkipHintDirectives;
	          Eat(tkSemicolon);
	          Continue;
	        end;
	        if not isArr then Error('parenthesised initializer requires an array variable');
	        Next;
	        initElem := 0;
	        { N-D array initializers nest one paren level per dimension
	          (`array[0..1,0..2] of T = ((a,b,c),(d,e,f))`); the flat store
	          fills in row-major order regardless of nesting depth, same as
	          ParseConstSection's array-constant loop. This used to be a flat
	          comma list (1-D only, no paren-depth tracking at all), so any
	          2+ dimensional var initializer broke structurally -- see
	          bug-array-const-too-many-elements-synapse. }
	        initDepth := 1;
	        while initDepth > 0 do
	        begin
	          { An array-of-RECORD element with NAMED fields —
	            `var A: TArr = ((n: 1; s: 'a'), (n: 2; s: 'b'))`. Must be tested
	            BEFORE the paren-depth arm below, which would otherwise read the
	            element's `(` as another dimension and then hit `n` where it
	            wanted a constant ("not a constant"). Same routine the const
	            spelling uses; the element index is a parameter.
	            bug-p-a-record-typed-var-initialiser-is-refused }
	          if (elemTk = tyRecord) and (CurTok.Kind = tkLParen) and
	             (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
	             (Tokens[TokPos + 1].Kind = tkColon) then
	          begin
	            if initElem > (arrHi - arrLo) then Error('too many array initializer elements');
	            ParseRecordInitializerInto(idx, Syms[idx].ElemRecName, arrLo + initElem, vIsLocal);
	            Eat(tkComma);
	            Inc(initElem);
	          end
	          else if (initDepth = 1) and (SymElemDynDepth[idx] > 0) and
	                  (CurTok.Kind in [tkNil, tkLParen, tkLBrack]) then
	          begin
	            { A FIXED array of DYNAMIC arrays, initialised element by element:
	              `v: array[0..2] of array of LongInt = (Nil, (), (1, 2, 3))`.
	              Each element is a heap handle, so it cannot be baked and cannot
	              be counted as a flat run either -- the paren-depth arm below
	              read the inner lists as extra DIMENSIONS and the whole thing
	              came back as `too many array initializer elements`. One pending
	              init per element, the same kind-10 AST the 1-D case records, so
	              `v[k] := (...)` and a written `v[k] := [...]` meet the same
	              retag. `Nil` needs nothing: the element is already nil. }
	            if initElem > (arrHi - arrLo) then Error('too many array initializer elements');
	            if CurTok.Kind = tkNil then Next
	            else
	            begin
	              if (CurTok.Kind <> tkLParen) and (CurTok.Kind <> tkLBrack) then
	                Error('dynamic array element initializer must be nil or an element list');
	              initVal := ParseDynArrayInitElemsAST(0);
	              if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
	              RegisterVarInitElem(idx, arrLo + initElem, 10, initVal, 0,
	                                  Ord(elemTk), vIsLocal);
	            end;
	            Eat(tkComma);
	            Inc(initElem);
	          end
	          else if (elemTk = tyChar) and (vNDims >= 2) and (initDepth < vNDims) and
	                  (CurTok.Kind = tkString) then
	          begin
	            { One ROW of a multi-dimensional char array written as a literal --
	              `var a: array[1..3] of T = ('asd', 'sdf', 'ddf')`, T = array[1..3]
	              of Char. The const twin carries the reasoning; the guard is the
	              DEPTH, because at a depth below the last dimension the element at
	              this position is itself an array. }
	            vRowSpan := SymArrDimSpan[idx * MAX_ARR_DIMS + vNDims - 1];
	            if initElem + vRowSpan > (arrHi - arrLo + 1) then
	              Error('too many array initializer elements');
	            if not TakeStrInitSpan(scOff, scLen) then
	              Error('array constant: expected a string or char literal');
	            SpreadCharLiteral(idx, arrLo + initElem, vRowSpan, scOff, scLen, vIsLocal);
	            initElem := initElem + vRowSpan;
	          end
	          else if (CurTok.Kind = tkLParen) and
                  not (PasSourceNow and (elemTk <> tyRecord) and (initDepth >= vNDims) and (vNDims >= 1) and not ParenIsList(TokPos)) then
          begin Next; Inc(initDepth); end
	          else if CurTok.Kind = tkRParen then begin Next; Dec(initDepth); end
	          else if CurTok.Kind = tkComma then Next
	          else
	          begin
	            if initElem > (arrHi - arrLo) then Error('too many array initializer elements');
	            if elemTk in [tyString, tyAnsiString, tyFixedString, tyShortString] then
	            begin
	              { String/AnsiString elements can't go through ParseInitVal/
	                ConstEval -- ConstEvalFactor only special-cases single-char
	                literals as an ordinal; a multi-char literal falls through
	                without consuming the token, desyncing initElem from the
	                real token stream (same underlying bug as
	                bug-const-array-of-ansistring-literal-too-many-elements,
	                fixed there for ParseConstSection but never mirrored here
	                for ParseVarSection). Capture the literal's span directly
	                and record it as a Kind=1 (string literal) init, same as
	                ParseConstSection's array-constant string handling. }
	              if not TakeStrInitSpan(scOff, scLen) then
	                Error('array constant: expected a string or char literal');
	              RegisterVarInitElem(idx, arrLo + initElem, 1, scOff, scLen,
	                                  Ord(elemTk), vIsLocal);
	            end
	            else if (elemTk = tyPointer) and (CurTok.Kind = tkIdent) and
	                    (FindUClass(CurTok.SVal) >= 0) then
	            begin
	              { CLASS-REFERENCE element (an initialised VAR array of metaclasses) --
	                the same shape the const path handles; see there. fpjson declares
	                DefaultJSONInstanceTypes as a Var, and MinJSONInstanceTypes as a Const. }
	              RegisterVarInitElem(idx, arrLo + initElem, 8, FindUClass(CurTok.SVal), 0,
	                                  Ord(tyPointer), vIsLocal);
	              Next;
	            end
	            { THE SHARED HELPER, AND THIS IS THE VAR ARM OF A DOUBLE CASE THE
	              CONST ARM ALREADY CLOSED. ParseConstSection's element loop calls
	              TryParseInitValForm right here and this one did not, so every
	              non-ordinal element form the helper carries -- a SET literal, a
	              PChar, an `@X` -- reached the ordinal fallback below, which
	              cannot evaluate them AND DOES NOT CONSUME THEM EITHER. The loop
	              then spun on one token while Inc(initElem) counted a slot per
	              spin, until the length check tripped:

	                var a: array[0..0] of set of TF = ([]);
	                -> too many array initializer elements
	                   near: of set of TF = ( >>> [ ] )

	              ONE element, ONE slot. The count in that message is not the
	              defect and never was -- `array[0..5]` with three elements fails
	              identically, and the `near:` marker stays on the FIRST element
	              through every spin, which is the tell: a size complaint about a
	              correct size, with TokPos never moving. The const loop's own
	              comment records this same paragraph four times over (string,
	              PChar, set, `@X`) and concluded it had to be a shared helper
	              rather than a fifth hand-written arm. It was right; the var side
	              was simply never wired to it.

	              Measured 2026-09-16, and the storage class is the whole
	              discriminator -- eight of the nine cells were already green:

	                const array of set   OK      var array of set   REFUSED
	                var   plain set      OK      var array of Int   OK
	                var   array[TF] of set                          REFUSED

	              So neither the set type nor the enum bound is implicated; it is
	              a set AS AN ARRAY ELEMENT, in a VAR. FPC's own
	              compiler/x86_64/cpuinfo.pas opens `cpu_capabilities` with `[]`,
	              which is one of the two walls behind 132 of its 207 compiler
	              units.

	              Placed AFTER the string and class-reference arms above, not
	              before: those two key on the DESTINATION type and decide a
	              genuinely ambiguous token (a one-char literal into a tyChar
	              element is an ordinal, not a string), so moving the helper ahead
	              of them would re-open a bug they were written to close.
	              bug-p-an-array-constant-with-a-set-element-type-cannot-be-initialised }
	            else if TryParseInitValForm(elemTk, Ord(Syms[idx].PtrElemTk),
	                                        fvKind, fvVal, fvAux) then
	              RegisterVarInitElem(idx, arrLo + initElem, fvKind, fvVal, fvAux,
	                                  Ord(elemTk), vIsLocal)
	            else
	            begin
	              initVal := ParseInitValTk(tk);
	              RegisterVarInitElem(idx, arrLo + initElem, 0, initVal, 0,
	                                  Ord(elemTk), vIsLocal);
	            end;
	            Inc(initElem);
	          end;
	        end;
	      end
	      else
	      begin
	        { `var c: array[1..4] of Char = 'ABCD'` -- the same literal shorthand the
	          const spelling takes, and the same 1-D-only rule; FPC accepts a var
	          initialiser wherever it accepts the typed const. This site answered
	          `array initializer must be parenthesised` and its sibling one routine
	          away answered `expected '(' before ...`: two diagnostics, one missing
	          rule, which is what a double case looks like from the outside.
	          bug-p-a-char-array-typed-constant-cannot-be-initialised-from-a-string-literal }
	        if isArr and (elemTk = tyChar) and (vNDims = 1) and
	           TakeStrInitSpan(scOff, scLen) then
	        begin
	          SpreadCharLiteral(idx, arrLo, arrHi - arrLo + 1, scOff, scLen, vIsLocal);
	          SkipHintDirectives;
	          Eat(tkSemicolon);
	          Continue;
	        end;
	        if isArr then Error('array initializer must be parenthesised');
	        EnsurePendingInitCapacity(PendingInitCount);
	        { AN INTERFACE NAME IS EXCLUDED HERE AND THAT IS THE WHOLE VAR-SIDE
	          FIX. An interface is a class type, so it satisfied every clause of
	          this guard and was initialised as a METACLASS -- kind 5, an
	          AN_CLASSREF VMT address -- which is why `var g: TGUID = ICom` held
	          `0x00410BD8` in its first eight bytes instead of the GUID. The
	          statement path had the identical defect and fixed it the identical
	          way, by asking about interfaces FIRST
	          (bug-a-an-interface-name-as-a-guid-value-copies-rtti). Falling
	          through reaches TryParseInitValForm, which now carries the GUID arm
	          for both sections. }
	        if (CurTok.Kind = tkIdent) and IsClassType(CurTok.SVal) and
	           (FindSym(CurTok.SVal) < 0) and
	           (not IsInterfaceTypeName(CurTok.SVal)) then
	        begin
	          { initialized metaclass var: `SSLImplementation: TSSLClass = TSSLNone;`
	            (blcksock) — init kind 5, an AN_CLASSREF (VMT address) assignment;
	            same shape as ParseConstSection's typed metaclass const. }
	          initVal := FindUClass(CurTok.SVal);
	          if initVal < 0 then Error('unknown class in initializer');
	          Next;
	          PendingInitKind[PendingInitCount] := 5;
	          PendingInitTk[PendingInitCount]   := Ord(tyPointer);
	        end
	        else if (((CurTok.Kind = tkString) and (Tokens[TokPos].Kind = tkPlus)) or
	                 ((CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkPlus) and
	                  (tk in [tyString, tyAnsiString, tyFixedString, tyShortString]))) and
	                TakeStrInitSpan(scOff, scLen) then
	        begin
	          initVal := scOff;
	          PendingInitValAux[PendingInitCount] := scLen;
	          PendingInitKind[PendingInitCount] := 1;
	          PendingInitTk[PendingInitCount]   := Ord(tk);
	        end
	        else if (CurTok.Kind = tkString) and not InitIsGuidText(tk) then
	        begin
	          { initialised STRING var `s: String = 'seeded';` (b335) — the
	            LOCAL twin landed with b329; the global path lacked the case.
	            Kind 1 = string literal; Val/ValAux carry the token span,
	            exactly what the pending-init flush already reads. }
	          initVal := Tokens[TokPos - 1].SOffset;
	          PendingInitValAux[PendingInitCount] := Tokens[TokPos - 1].SLen;
	          PendingInitKind[PendingInitCount] := 1;
	          PendingInitTk[PendingInitCount]   := Ord(tk);
	          Next;
	        end
	        else if TryParseInitValForm(tk, Ord(Syms[idx].PtrElemTk),
	                                    fvKind, fvVal, fvAux) then
	        begin
	          { `var P: Pointer = @Something` -- the same non-ordinal value
	            forms the typed-CONST path already takes, through the same
	            helper and the same emitter kinds (2 = AN_PROCADDR,
	            4 = AN_ADDR). A var and a const initialiser are one grammar;
	            only the const half was ever wired to them.
	
	            What that cost was not a refusal. ConstEval cannot evaluate
	            `@` and does not CONSUME it either, so the loop desynced,
	            `Eat(tkSemicolon)` quietly failed, the section ended on a
	            token that cannot start a declaration, and the program
	            reported `expected 'begin' before '@'` -- a diagnostic about
	            a var section that had already ended, naming a construct the
	            user never got wrong. TryParseInitValForm's own header calls
	            out that desync for the record-field path; this is the third
	            caller that needed it.
	
	            Its string arm cannot fire from here: tkString is taken by
	            the arm above, for EVERY destination type rather than only a
	            char pointer, so a var keeps its broader string rule. }
	          PendingInitKind[PendingInitCount]   := fvKind;
	          initVal                             := fvVal;
	          PendingInitValAux[PendingInitCount] := fvAux;
	          PendingInitTk[PendingInitCount]     := Ord(tk);
	        end
	        else
	        begin
	          initVal := ParseInitValTk(tk);
	          PendingInitKind[PendingInitCount] := 0;
	          PendingInitTk[PendingInitCount]   := Ord(tk);
	        end;
	        PendingInitSym[PendingInitCount]  := idx;
	        PendingInitElem[PendingInitCount] := PI_ELEM_NONE;
        PendingInitFOff[PendingInitCount] := -1;
	        PendingInitVal[PendingInitCount]  := initVal;
	        Inc(PendingInitCount);
	      end;
	    end;
	    { the dyn-of-rows arm above: the hidden array is filled; now the
	      declaration's own `v := hidden`, after its elements }
	    if dynRowsReal >= 0 then
	    begin
	      drNode := AllocNode(AN_IDENT);
	      ASTIVal[drNode] := idx;
	      ASTTk[drNode] := Ord(Syms[idx].TypeKind);
	      RegisterVarInitElem(dynRowsReal, PI_ELEM_NONE, 10, drNode, 0, Ord(tk), vIsLocal);
	      if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
	      idx := dynRowsReal;
	      dynRowsReal := -1;
	    end;
	    SkipHintDirectives;   { `absolute w deprecated;` / `= 5 deprecated;` }
	    Eat(tkSemicolon);
	  end;
	end;

procedure ParseThreadVarSection;
{ `threadvar t: Integer;` -- FPC's only source-level spelling of thread-local
  storage, and the language's.

  ONE PARSER, NOT TWO. This is ParseVarSection with a flag, so the grammar, the
  type rules, `absolute`, the hint directives and the group handling are shared
  by construction rather than by discipline; the flag is read at exactly two
  places (the storage assignment and the initialiser refusal) and nowhere else.
  A copied section parser is how the class-var branch drifted from this one --
  see the note above ParseVarSection's array loop.

  SAVED AND RESTORED rather than set and cleared, because a TYPE inside the
  section can pull in a unit on demand, and that unit's own `var` sections are
  parsed by a nested call to this same routine. The nested unit-compile entry in
  pasparser_proc.inc clears the flag for its duration for the same reason; this
  is the caller's half of that, and either alone leaves a hole.

  SCOPE: unit and program level only, which is FPC's rule. The routine-level
  decl loops refuse it by name instead of falling through to `expected 'begin'`,
  which is the diagnostic this ticket was filed on.
  feature-p-threadvar-is-not-supported-at-any-scope }
var saved: Boolean;
begin
  saved := ParsingThreadVar;
  ParsingThreadVar := True;
  ParseVarSection;
  ParsingThreadVar := saved;
end;

{ One array DIMENSION bound pair: `lo..hi`, or an ordinal TYPE naming its whole range.

  FPC lets an array be indexed by an ordinal type rather than a literal range:

      ElementSeps : Array[Boolean] of TJSONStringType = (', ', ',');   { fpjson }
      Counts      : array[TJSONtype] of Integer;
      Table       : array[Char] of Byte;

  which mean [0..1], [0..High(TJSONtype)] and [0..255]. Only `lo..hi` parsed before, so the
  type name went straight into ConstEval and died on the missing `..`.

  A bare identifier is ambiguous -- `array[MaxLen..2]` starts with one too -- so an ident is
  only read as a TYPE when it is not followed by `..` AND it names an enum type. Otherwise
  it falls through to the ordinary constant range. }
procedure ParseArrayDimBounds(var lo, hi: Integer);
{ Also records the dimension's INDEX TYPE in LastArrIdxTk/LastArrIdxEnumId, so
  Low/High can answer 'a' rather than 97 for `array['a'..'e']`. The bounds
  themselves are plain Integers and always were; the index type is a separate
  fact that used to be dropped here and could not be recovered downstream --
  which is the whole of bug-a-low-high-of-a-char-indexed-array-answer-the-ordinal.

  0 means "an ordinary integer range", and it is also what an unwritten table
  slot holds, so a caller that does not capture these keeps the old answer. }
var eid: Integer; btk: TTypeKind; blo, bhi: Int64; bLoUns, bHiUns: Boolean;
begin
  LastArrIdxTk := 0; LastArrIdxEnumId := -1;
  if CurTok.Kind = tkBoolean_T then
  begin
    lo := 0; hi := 1; LastArrIdxTk := Ord(tyBoolean); Next; Exit;
  end;
  if CurTok.Kind = tkChar_T then
  begin
    lo := 0; hi := 255; LastArrIdxTk := Ord(tyChar); Next; Exit;
  end;
  { A SMALL ordinal type as the whole index: `array[Byte] of ...`
    (rtl-generics' bucket tables). Only when the type IS the dimension (next
    token ends it) — `array[Byte(x)..2]` keeps the constant-range path. The
    32/64-bit ordinals stay errors: a 4-billion-element static array is a
    mistake, and FPC's own targets reject most of them too. }
  if ((CurTok.Kind = tkInteger_T) or (CurTok.Kind = tkLongWord_T)) and
     (TokPos < TokCount) and
     ((Tokens[TokPos].Kind = tkRBrack) or (Tokens[TokPos].Kind = tkComma)) then
  begin
    btk := ParseTypeKind;
    if OrdinalTypeBound(btk, False, blo) and OrdinalTypeBound(btk, True, bhi) and
       (bhi - blo < 65536) then
    begin
      lo := blo; hi := bhi; Exit;
    end;
    Error('array index type too large (use an explicit small range)');
  end;
  if (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
     (Tokens[TokPos].Kind <> tkDotDot) then
  begin
    eid := FindEnumType(CurTok.SVal);
    if (eid >= 0) and (Tokens[TokPos].Kind <> tkDot) then   { `TOp.opAdd..` is a range }
    begin
      EnumTypeOrdRange(eid, lo, hi);
      { an enum index reads back as tyInteger PLUS the enum identity -- the same
        pair an enum-valued expression carries, so the folded bound prints the
        member name through the ordinary WriteLn path }
      LastArrIdxTk := Ord(tyInteger); LastArrIdxEnumId := eid;
      Next; Exit;
    end;
    { ...and the small ordinal types whose names the lexer has no keyword for:
      `array[Word]`, `array[ShortInt]`, `array[AnsiChar]`, or an alias of one }
    if ((Tokens[TokPos].Kind = tkRBrack) or (Tokens[TokPos].Kind = tkComma)) and
       (FindSym(CurTok.SVal) < 0) and
       ((BuiltinScalarTypeKind(CurTok.SVal) <> tyUnknown) or (FindTypeAlias(CurTok.SVal) >= 0)) then
    begin
      btk := ParseTypeKind;
      { `TK = TColor`: another name of an enumeration
        bug-p-an-alias-of-an-enumeration-cannot-index-an-array }
      if (LastTypeSemId >= 0) and (LastTypeSemId < EnumTypeCount) and TypeIsMachineInt(btk) then
      begin
        LastArrIdxTk := Ord(tyInteger); LastArrIdxEnumId := LastTypeSemId;
        if LastTypeIsSub then begin lo := LastTypeSubLo; hi := LastTypeSubHi; end
        else EnumTypeOrdRange(LastArrIdxEnumId, lo, hi);
        Exit;
      end;
      if LastTypeIsSub then
      begin
        blo := LastTypeSubLo; bhi := LastTypeSubHi;
      end
      else if not (OrdinalTypeBound(btk, False, blo) and OrdinalTypeBound(btk, True, bhi)) then
        Error('an array index type must be an ordinal type');
      { a subrange the program wrote out may be any size, `array[TIdx]` with
        TIdx = 0..100000 as well as `array[0..100000]`
        bug-p-an-array-indexed-by-a-large-subrange-type-is-refused }
      if (bhi < blo) or ((not LastTypeIsSub) and ((bhi > 65535) or (blo < -32768))) or
         (bhi > 2147483647) or (blo < -2147483648) or (bhi - blo > 2147483646) then
        Error('array index type too large (use an explicit small range)');
      lo := blo; hi := bhi;
      if (btk = tyBoolean) or (btk = tyChar) then LastArrIdxTk := Ord(btk);
      Exit;
    end;
  end;
  { A CHARACTER range (`array['a'..'e']`) is an ordinary constant range as far
    as the bounds go -- it is only the literal in front of ConstEval that says
    the index is a Char, and after ConstEval that evidence is gone. Peek here.
    Deliberately narrow: a bare single-character literal, not a named Char
    constant or a `#65`, because those are the shapes measured to matter and
    widening the guess is how a wrong type gets stamped on a right value. }
  if (CurTok.Kind = tkString) and (Length(CurTok.SVal) = 1) then
    LastArrIdxTk := Ord(tyChar);
  blo := ConstEvalOrdBound;
  bLoUns := TkIsUnsigned64(CEOrdTk);
  Expect(tkDotDot, '..');
  bhi := ConstEvalOrdBound;
  bHiUns := TkIsUnsigned64(CEOrdTk);
  { An UNSIGNED bound arrives as a bit pattern, so `High(PtrUInt)` is -1 here and
    would sail through the 32-bit range test below as a perfectly ordinary
    negative bound -- `array[0..High(ptruint)]` becoming an EMPTY array rather
    than a rejected one. The kind is the only thing that separates the two
    readings, and ConstEval now carries it. }
  if (bLoUns and (blo < 0)) or (bHiUns and (bhi < 0)) then
    Error('array range too large: its element count does not fit the address range');
  { The same rule the index-TYPE arm above already enforces ("a 4-billion-element
    static array is a mistake, and FPC's own targets reject most of them too"),
    applied to the RANGE spelling of the same thing, which never had it: `lo` and
    `hi` are Integers and ConstEval answers an Int64, so `array[0..High(PtrUInt)]
    of Byte` truncated in silence and produced an array of nothing.
    FPC rejects it -- its tarray5.pp is a %fail test whose whole comment is
    "the number of elements doesn't fit in the address range" -- and pxx accepted
    it, allocated 0 bytes and let the program index into whatever followed.

    Only reachable now that High(QWord)/High(PtrUInt) FOLD at all; before that
    the same declaration failed as "undefined variable", which is why the hole
    stayed hidden. `array[0..High(Int64)]` had it open the whole time.

    The cap is the representation's own: both bounds must fit a 32-bit signed
    Integer (which is what lo/hi and AllocArray's totalSize are), and the element
    COUNT must fit one too. ZenGL's `array[0..High(LongWord) shr 1 - 1]` -- the
    largest real declaration in any corpus here -- is exactly 2147483647
    elements and stays legal.
    feature-p-const-evaluator-carries-unsigned-64-bit }
  if (blo < -2147483648) or (blo > 2147483647) or
     (bhi < -2147483648) or (bhi > 2147483647) then
    Error('array range bound does not fit a 32-bit index');
  if (bhi >= blo) and (bhi - blo + 1 > 2147483647) then
    Error('array range too large: its element count does not fit the address range');
  lo := blo;
  hi := bhi;
end;

{ Accumulate a constant set TERM into mask[0..31]: either a `[...]` literal (elements and
  `lo..hi` ranges, all ConstEval-able) or the NAME of an already-baked set constant, whose
  mask is read straight back out of Data[]. }
procedure ConstSetTerm(var mask: array of Byte);
var lo, hi, vv, i, bit, k, sci, srcOff: Integer;
begin
  if CurTok.Kind = tkIdent then
  begin
    sci := FindSetConst(CurTok.SVal);
    if sci < 0 then
      Error('set constant expected: ' + CurTok.SVal);
    srcOff := SetConstOff[sci];
    for i := 0 to 31 do mask[i] := Data[srcOff + i];
    Next;
    Exit;
  end;

  Expect(tkLBrack, '[');
  for i := 0 to 31 do mask[i] := 0;
  if CurTok.Kind <> tkRBrack then
    repeat
      lo := ConstEval;
      hi := lo;
      if Eat(tkDotDot) then hi := ConstEval;
      if lo < 0 then lo := 0;
      if hi > 255 then hi := 255;
      for vv := lo to hi do
      begin
        { bit := 1 shl (vv mod 8) — built with *2 to avoid `shl` in compiler
          source (Shl8_ lives in ir.inc, included after this file). }
        bit := 1;
        for k := 1 to (vv mod 8) do bit := bit * 2;
        mask[vv div 8] := mask[vv div 8] or bit;
      end;
    until not Eat(tkComma);
  Expect(tkRBrack, ']');
end;

procedure ConstSetMask(var mask: array of Byte);
{ the value of a constant set expression, see BakeSetConst }
var rhs: array[0..31] of Byte;
    i: Integer;
    op: TTokenKind;
begin
  ConstSetTerm(mask);
  while CurTok.Kind in [tkPlus, tkMinus, tkStar, tkOr, tkAnd] do
  begin
    op := CurTok.Kind;
    Next;
    ConstSetTerm(rhs);
    for i := 0 to 31 do
      case op of
        tkPlus, tkOr:   mask[i] := mask[i] or rhs[i];
        tkMinus:        mask[i] := mask[i] and (255 - rhs[i]);
        tkStar, tkAnd:  mask[i] := mask[i] and rhs[i];
      end;
  end;
end;

function BakeSetConst: Integer;
{ Evaluate a constant SET EXPRESSION and bake its 32-byte (256-bit) mask into Data[];
  return the Data offset. Same blob shape IR_SET_LIT emits for an all-constant literal, so
  a use resolves to that address.

  A term is a `[...]` literal or the name of an earlier set constant, and terms combine
  with the set operators, left-associative:

      +   union          (FPC also spells it `or` for sets)
      -   difference
      *   intersection   (`and`)

  This is what lets one set constant be defined from another --
  `ActualValueJSONTypes = ValueJSONTypes - [jtNull]` (fpjson) — which is the ordinary way
  FPC code writes these. Previously only a bare literal parsed, and a named set on the
  right-hand side fell into the integer ConstEval and died there.

  CurTok is on the first token of the expression. }
var mask: array[0..31] of Byte;
    i, idx: Integer;
begin
  ConstSetMask(mask);

  { emit the folded mask }
  while (DataLen mod 8) <> 0 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0; Inc(DataLen);
  end;
  idx := DataLen;
  for i := 0 to 31 do
  begin
    DataEnsure(1);
    Data[DataLen] := mask[i]; Inc(DataLen);
  end;
  Result := idx;
end;

{ THE parser for a parameter's declared default value, `= <literal>`. CurTok is
  on the token AFTER the `=`; on return every out-parameter is set and the
  default's tokens are consumed.

  There are four parameter parsers in this file (free routine, class method,
  interface/forward method, record method) and each used to carry its own copy
  of this. The copies drifted exactly as `normalise-dont-special-case` predicts:
  sets were taught to two of them, floats to none, and the record-method copy
  still carries a comment claiming "the same two shapes the other parameter
  parsers take" — which stopped being true when the third shape landed. A FLOAT
  default (`d: Double = 2.5`) therefore matched no arm anywhere, fell through to
  the integer ConstEval, and was returned WITHOUT CONSUMING THE TOKEN — so the
  error surfaced on the NEXT parameter as a bare "unexpected token" and pointed
  at innocent code (bug-p-float-literal-default-in-a-parameter-list-fails-to-parse).

  Shapes, in the order they are recognised:
    string literal  isStr,   soff/slen locate the text
    float literal   isFloat, val holds the IEEE 754 BITS (what tkFloat lexes to,
                             and what ProcParamDefaultIsFloat documents)
    set expression  isSet,   val holds the baked 32-byte mask's Data[] offset
    otherwise       ordinal, val holds the folded Int64 }
{ True for the string kinds a bare ordinal must never be handed to. Deliberately
  NOT tyChar: a Char parameter taking an ordinal is an ordinary Pascal idiom. }
function TypeKindIsStringy(tk: TTypeKind): Boolean;
begin
  TypeKindIsStringy := (tk = tyAnsiString) or (tk = tyString) or
                       (tk = tyShortString) or (tk = tyFixedString);
end;

procedure ParseParamDefaultValue(paramTk: TTypeKind; paramPtrElemTk: Integer;
                                 paramTakesNoDefault: Boolean;
                                 var val: Int64;
                                 var isStr, isFloat, isSet: Boolean;
                                 var soff, slen: Integer);
begin
  val := 0; isStr := False; isFloat := False; isSet := False; soff := 0; slen := 0;

  { A DEFAULT VALUE ON AN OPEN-ARRAY PARAMETER CANNOT MEAN ANYTHING, and this
    refusal used to live in ParseSubroutine, AFTER the default had been parsed
    and stored -- so it guarded the FREE-ROUTINE parameter list and nothing
    else. There are four parameter parsers and they all call THIS function, so
    this is the one place that sees every parameter list; the caller passes the
    half only it knows (whether the type it just parsed can hold a default at
    all) and the refusal is asked once.

    MEASURED 2026-09-06, and the three unguarded parsers were not a cosmetic
    gap: `TC.M(const a: array of string = 'x')` declared in a CLASS BODY and
    implemented without the default compiled clean, printed High(a) =
    1073741823, and the next call segfaulted. fpc refuses at the `=`. The
    implementation header goes through ParseSubroutine, so it refused -- which
    is why the shape survived: writing the default in BOTH places is caught and
    writing it in the declaration alone is not. An INTERFACE method has no
    implementation header at all and was never asked.

    IT ALSO HAD TO MOVE BEFORE THE SHAPE CHECKS BELOW, not merely into a shared
    home: `array of string = ['x']` was already refused, but as `a string
    parameter's default must be a string literal` -- an open-array parameter
    records its ELEMENT kind in paramTk, so the stringy check saw a string
    parameter and asked for the literal that the array check would then have
    rejected. A refusal that tells you to write the thing it is about to refuse
    is a wrong diagnostic, not a differing one.

    `paramTakesNoDefault` is the CALLER's question because only the caller can
    tell an open array from a named DYNAMIC array type: `TArr = array of
    Integer; a: TArr = nil` is a handle, nil is meaningful, and fpc compiles it.
    ParseSubroutine's `isArr` is true for all three of open / named-fixed /
    named-dynamic, so it asks `isArr and (paramDynDepth <= 0)`; the three method
    parsers set their flag only on the literal `array of` spelling, so for them
    the flag alone is the answer.
    bug-p-a-default-value-is-accepted-on-an-open-array-parameter }
  if paramTakesNoDefault then
    Error('a parameter of an open-array or fixed-array type cannot have a '
          + 'default value: there is no array literal to write there, so '
          + 'the value would be a scalar whose bytes the callee reads as a '
          + 'length header. A named DYNAMIC array type takes a default '
          + '(`a: TArr = nil`) because it is a handle '
          + '(bug-a-managed-string-arg-temp-predicate-is-duplicated-seven-'
          + 'times-and-guarded-nowhere)');

  { `s: string = Name`, `= Name + 'x'`, `= 'a' + 'b'`: text put together from
    constants. bug-p-a-named-constant-is-refused-as-a-string-parameters-default }
  if (TypeKindIsStringy(paramTk) or InitValDestTakesStrLit(paramTk, paramPtrElemTk)) and
     (((CurTok.Kind = tkString) and (Tokens[TokPos].Kind = tkPlus)) or
      ((CurTok.Kind = tkIdent) and
       ((NearStrConst(CurTok.SVal) >= 0) or (CharConstSymOf(CurTok.SVal) >= 0) or
        CaseEqual(CurTok.SVal, 'LineEnding')))) then
  begin
    ReserveLineBreak;
    soff := TokCharLen;
    repeat
      if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'LineEnding') and
         (NearStrConst(CurTok.SVal) < 0) then
      begin
        if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
        TokChars[TokCharLen] := #10; Inc(TokCharLen); Inc(slen);
        Next;
      end
      else if not AppendStrInitText(slen) then
        Error('a string parameter''s default must be a string literal');
    until not Eat(tkPlus);
    isStr := True;
  end
  else if (paramTk = tyAnsiString) and (CurTok.Kind = tkNil) then
  begin
    { a dynamic array of strings, whose kind here is its element's: no value is
      nil for it and for a string alike
      bug-p-a-string-array-parameter-cannot-default-to-nil }
    Next;
    Exit;
  end
  else if (CurTok.Kind = tkString) and
          not ((paramTk in [tyChar, tyWideChar]) and
               ((Tokens[TokPos-1].SLen = 1) or (WideCharTokCode(CurTok) > 0))) then
  begin
    soff := Tokens[TokPos-1].SOffset;
    slen := Tokens[TokPos-1].SLen;
    isStr := True;
    Next;
  end
  { `d: Char = ','` goes to ConstEval below: a character is an ordinal, and as
    text the call passed a byte of the literal's address
    bug-p-a-character-parameters-default-is-a-byte-of-an-address }
  else if (paramTk = tyCurrency) and (CurTok.Kind <> tkLBrack) and (CurTok.Kind <> tkString) then
    val := ConstEvalCur
  else if CurTok.Kind = tkFloat then
  begin
    val := CurTok.IVal;   { StrToDoubleBits — already the IEEE bits }
    isFloat := True;
    Next;
  end
  { A REAL PARAMETER'S DEFAULT IS A REAL, whatever the literal looks like. The
    stored value is read back at the call as IEEE bits (DefaultArgValueNode's
    float arm), but `w: Double = -1` took the ORDINAL path below: the integer
    -1 went out as an INT_LIT whose all-ones bits a Double reads as NaN, and
    `= -1.5` did not parse at all (ConstEval has no real factor). tkinter.pas's
    `width: Double = -1` "unset" sentinel therefore failed its own `d < 0`
    test, Tk got `-width nan` and drew every create_rectangle outline at width
    0 -- invisible (songformatter). ConstEvalF takes integers, reals, unary
    minus and named real consts alike. A set or string literal keeps its own
    arm, so `= []` and the string-on-a-real refusal below are untouched.
    bug-p-a-negative-default-on-a-real-parameter-is-nan }
  else if TypeIsFloat(paramTk) and (CurTok.Kind <> tkLBrack) and
          (CurTok.Kind <> tkString) then
  begin
    val := ExDecDoubleToBits(ConstEvalF);
    isFloat := True;
  end
  else if (CurTok.Kind = tkLBrack) or
          ((CurTok.Kind = tkIdent) and (FindSetConst(CurTok.SVal) >= 0)) then
  begin
    { `Options: TFormatOptions = []` or `= DefaultFormat` (fpjson's FormatJSON is
      both). A set is a 32-byte mask, not an ordinal, so bake it and keep the
      Data[] offset; the call rebuilds an AN_SET_CONST_REF from it. }
    val := BakeSetConst;
    isSet := True;
  end
  else
    val := ConstEval;

  { The shape above comes from the LITERAL's token kind; nothing so far has
    looked at what it is defaulting. `s: AnsiString = 1` therefore compiled
    clean and handed the callee the ordinal 1 as a string pointer — a segfault
    wherever the string was first touched, with no diagnostic anywhere near the
    declaration (bug-p-integer-default-on-a-string-parameter-is-accepted-and-segfaults).
    FPC rejects it outright, so reject it here: a real error at the declaration
    beats a crash three frames away. A tyVariant parameter is exempt — every
    shape is legitimately boxed into it. }
  if paramTk = tyVariant then Exit;
  if TypeKindIsStringy(paramTk) and (not isStr) then
    Error('a string parameter''s default must be a string literal');
  { …but a CHAR POINTER takes one, and FPC agrees: `procedure D(p: PChar = '-')`
    and `= '--'` both print their default there. This arm refused BOTH lengths,
    which is what separated it from the one-character family — nothing here
    depended on the literal being one character, so it was not the same bug and
    is fixed by the same rule. The call site rebuilds an AN_STR_LIT and the
    ordinary argument marshalling gives a pointer parameter the +8 character-data
    address, exactly as for a literal written out at the call.
    InitValDestTakesStrLit is the same question asked of a typed-const slot.
    bug-p-three-mechanisms-decide-what-becomes-a-pchar-and-they-disagree }
  if isStr and (not TypeKindIsStringy(paramTk)) and (paramTk <> tyChar) and
     (not InitValDestTakesStrLit(paramTk, paramPtrElemTk)) then
    Error('a string literal cannot be the default for a non-string parameter');
end;

{ FPC hint directives — `deprecated ['msg']`, `platform`, `experimental`,
  `unimplemented`, `library` — may trail a const value, a type declaration, or a
  routine header. They only drive an optional compiler warning, so pxx parses and
  ignores them (no code effect). Soft identifiers in this dialect, so consume a
  run of them here rather than choke. `deprecated` takes an optional string
  message. See feature-hint-directives-deprecated-platform. }
function IsHintDirectiveName(const nm: AnsiString): Boolean;
{ The hint directives, in ONE place. They are plain identifiers, so anything
  that scans for "a type name follows" has to know to stop at them -- the var
  section's type loop did not, and `var v: Integer deprecated;` answered
  `unknown type: deprecated` because the loop handed the directive to
  ParseTypeKind as a second type. Same list SkipHintDirectives consumes;
  keeping the two in step is the point of the function. }
begin
  Result := CaseEqual(nm, 'deprecated') or
            CaseEqual(nm, 'platform') or
            CaseEqual(nm, 'experimental') or
            CaseEqual(nm, 'unimplemented') or
            CaseEqual(nm, 'library');
end;

procedure SkipHintDirectives;
begin
  while (CurTok.Kind = tkIdent) and IsHintDirectiveName(CurTok.SVal) do
  begin
    if CaseEqual(CurTok.SVal, 'deprecated') then
    begin
      Next;
      if CurTok.Kind = tkString then Next;   { optional 'use X instead' message }
    end
    else
      Next;
  end;
end;

{ Storage + a kind-1 pending init for a string-literal span: the two things a
  named string needs to be a VARIABLE rather than a literal alias. Shared by the
  typed-const arm (`const S: string = 'x'`) and by `resourcestring`, which is the
  same object under another keyword — FPC calls a resourcestring a
  runtime-replaceable variable, and that is what makes `@S` legal there.

  Factored out rather than copied because these two arms have already drifted
  apart once: the typed arm carried a StrConst registration with no storage until
  bug-p-a-typed-string-constant-cannot-be-assigned, and the tell was the same
  NAME-RESOLUTION diagnostic (`undefined variable`) that resourcestrings still
  gave afterwards. One arm was fixed, its sibling was not, and the sibling stayed
  broken for exactly as long as the two mechanisms existed separately. }
procedure DeclareInitialisedStringVar(const nm: AnsiString; sOff, sLen: Integer;
                                      tk: TTypeKind);
var vIdx, savedRecId: Integer; savedIsSub: Boolean;
begin
  { AllocVar reads the AMBIENT type context -- `Syms[].RecName := LastTypeRecId`
    and `SymIsSub := LastTypeIsSub` -- which every caller that reached it through
    a parsed type declaration has just set for itself. This one did not: it is
    handed a TTypeKind directly, so without this the new symbol inherits whatever
    type was parsed last and is born wearing a stale record id. Measured, not
    theorised: a `resourcestring` in a program that had parsed a record gave an
    8.4 MB bss for one string and segfaulted on the first deref, while reading it
    by name still worked -- so the value was right and only the SHAPE was wrong,
    which is the far-from-the-cause failure the debugging playbook warns about.
    Stack discipline on both, for the nested on-demand unit compile. }
  savedRecId := LastTypeRecId;
  savedIsSub := LastTypeIsSub;
  LastTypeRecId := REC_NONE;
  LastTypeIsSub := False;
  vIdx := AllocVar(nm, tk);
  LastTypeRecId := savedRecId;
  LastTypeIsSub := savedIsSub;
  EnsurePendingInitCapacity(PendingInitCount);
  PendingInitSym[PendingInitCount]    := vIdx;
  PendingInitElem[PendingInitCount]   := PI_ELEM_NONE;
  PendingInitFOff[PendingInitCount]   := -1;
  PendingInitKind[PendingInitCount]   := 1;
  PendingInitVal[PendingInitCount]    := sOff;
  PendingInitValAux[PendingInitCount] := sLen;
  PendingInitTk[PendingInitCount]     := Ord(tk);
  Inc(PendingInitCount);
end;

procedure FoldChrInConcat;
{ `const M = Chr($7F) + 'ELF'`: from the name of a constant to its `;`, a
  Chr(...) beside a `+` becomes the character's own token.
  bug-p-chr-in-a-constant-string-concatenation }
var k, p, d, savedPos: Integer; v: Int64; savedTok: TToken;
begin
  k := TokPos;
  while (k + 2 < TokCount) and (Tokens[k].Kind <> tkSemicolon) and (Tokens[k].Kind <> tkEOF) do
  begin
    if (Tokens[k].Kind = tkIdent) and (Tokens[k].SLen = 3) and (Tokens[k + 1].Kind = tkLParen) and
       CaseEqual(GetTokenStrFromRaw(Tokens[k].SOffset, 3), 'chr') and (FindProc('Chr') < 0) then
    begin
      p := k + 2;
      d := 1;
      while (p < TokCount) and (d > 0) and (Tokens[p].Kind <> tkSemicolon) do
      begin
        if Tokens[p].Kind = tkLParen then Inc(d) else if Tokens[p].Kind = tkRParen then Dec(d);
        Inc(p);
      end;
      if (d = 0) and ((Tokens[p].Kind = tkPlus) or (Tokens[k - 1].Kind = tkPlus)) then
      begin
        savedPos := TokPos;
        savedTok := CurTok;
        TokPos := k + 2;
        Next;
        v := ConstEval;
        TokPos := savedPos;
        CurTok := savedTok;
        if (v < 0) or (v > 255) then Error('Chr: the value of a character constant must be 0..255');
        if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
        ReserveLineBreak;
        Tokens[k].Kind := tkString;
        Tokens[k].SOffset := TokCharLen;
        Tokens[k].SLen := 1;
        Tokens[k].IVal := v;
        TokChars[TokCharLen] := Chr(v);
        Inc(TokCharLen);
        RemoveTokens(k + 1, p - k - 1);
      end;
    end;
    Inc(k);
  end;
end;

function ConstWholeCastTk: TTypeKind;
{ `const A = Word(1);`: the value that starts at the current token is one cast
  and nothing else -- the kind it casts to, tyUnknown for anything else }
var i, depth, ai: Integer;
begin
  Result := tyUnknown;
  if (not PasSourceNow) or (CurTok.Kind in [tkLParen, tkString, tkInteger]) or (TokPos >= TokCount) then Exit;
  { `const B = A` has the type of A }
  if (CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkSemicolon) then
  begin
    i := FindSym(CurTok.SVal);
    if (i >= 0) and (Syms[i].Kind = skConst) then
      if SymConstCast[i] <> 0 then Result := IntToTypeKind(SymConstCast[i]);
    Exit;
  end;
  if Tokens[TokPos].Kind <> tkLParen then Exit;
  depth := 0;
  i := TokPos;
  while i < TokCount do
  begin
    if Tokens[i].Kind = tkLParen then Inc(depth)
    else if Tokens[i].Kind = tkRParen then
    begin
      Dec(depth);
      if depth = 0 then break;
    end;
    Inc(i);
  end;
  if (i + 1 >= TokCount) or (Tokens[i + 1].Kind <> tkSemicolon) then Exit;
  ai := FindTypeAlias(CurTok.SVal);
  if ai >= 0 then Result := IntToTypeKind(AliasTk[ai])
  else if (FindEnumType(CurTok.SVal) >= 0) or (BuiltinScalarSemId(CurTok.SVal) <> SEM_NONE) then Exit
  else Result := BuiltinTypeNameTk(CurTok.SVal);
end;

procedure ParseConstSection(clsCi, clsVis: Integer; isResStr: Boolean);
{ clsCi >= 0 (the owning UClass) when this is a class-body `const` section, else
  -1 for a unit/program/record const section. The class context is held in the
  GLOBAL ParsingClassConstCi (so ConstEvalFactor can resolve a SIBLING class const
  in a value expression) but with STACK discipline: saved on entry, restored on
  exit. This is what keeps a class const section from tainting a UNIT const that
  gets parsed by a NESTED on-demand unit compile fired mid-value — that nested
  ParseConstSection(-1,..) sets the global to -1 for its own duration and restores
  ours after (bug-pascal-class-const-visibility, C-frontend crtl-autopull leak). }
var wcTk: TTypeKind;
    tcK, tcDepth: Integer;   { dyn-array typed const -> var, see the loop head }
    tcIns: array[0..0] of TRawToken;
    name: AnsiString; v: Int64;
    cElemSem: Integer;
    cTk, cElemTk: TTypeKind; cLo, cHi, cIdx, cElem, cClassIdx: Integer;
    cSem: Integer;   { typed const of an enum type: its enum index, else -1 }
    cOrdIdx: Integer;   { the sym just added for a folded ENUM const, to stamp SymSemId on }
    isLocalConst: Boolean;
    constIsStatic: Boolean;   { routine-local typed const -> static BSS storage }
    cRec, fNameOff, fNameLen: Integer; fName: AnsiString; fTk: TTypeKind;
    fvKind, fvAux: Integer; fvVal: Int64;   { non-ordinal record-field init form }
    cnNDims, cFlatLen, cDi, cDepth: Integer;
    cSetOff: Integer;
    scOff, scLen, si, sci2, cCi, cAi: Integer;
    savedCCi, savedCVis: Integer;
    cnDimLo, cnDimSpan: array[0..MAX_ARR_DIMS-1] of Integer;
    cBssBefore, cBssAfter, cFirstPI: Integer;   { typed-const-array -> .data promotion, see TryBakeConstArrayIntoData }
    cBaked: Boolean;
    dupKind: AnsiString;
begin
  savedCCi := ParsingClassConstCi; savedCVis := ParsingClassConstVis;
  ParsingClassConstCi := clsCi; ParsingClassConstVis := clsVis;
  Next;
  { `constructor`/`destructor`/`operator` and the unit section words are plain
    identifiers in this dialect (not keyword tokens like `procedure`/`function`,
    which terminate the loop naturally). Without these guards a const section
    directly followed by a constructor/destructor body — or ending an interface
    before `implementation` — would consume that word as the next const NAME and
    then fail expecting `=`. Mirrors the type-section terminator set. }
  { ...and, for a `const` section inside a CLASS BODY, the visibility markers, which are
    likewise plain identifiers. Without them the section ran straight through
    `strict private` and consumed `strict` as the next const NAME
    (IsClassMemberStartWord covers private/protected/public/published + ctor/dtor). }
  { ...and the three SECTION keywords that were missing, which is the whole
    reason the comment above says "mirrors the type-section terminator set"
    while not mirroring it. The type-section walk
    (pasparser_generic.inc, DGenIdentIs) stops at `threadvar`,
    `resourcestring` and `label`; this list did not, so a const block followed
    by any of them ate the keyword as the next const NAME and died on the
    `=` that never came:

      const nFoo = 1030;
      resourcestring SErr = '...';   -> expected '=' before 'SErr'

    Found by attempting rung 7 of the Pascal corpus ladder (fcl-passrc): it is
    the FIRST wall in `pscanner.pp`, at :74, and fpc 3.2.2 compiles the same
    file. Two hand-maintained lists of one concept had drifted, and reading
    them against each other is what the comment already claimed to have done.

    STOP HERE, DO NOT JUDGE LEGALITY. Whether a section may appear in this
    position is the enclosing dispatcher's question, and it still answers it:
    `resourcestring` inside a ROUTINE's declaration part is refused by fpc and
    is still refused here, because breaking the loop hands the word to a
    dispatcher that does not accept it. Measured both directions rather than
    assumed -- of the six context x keyword pairs probed against fpc 3.2.2,
    four were pxx-only refusals and two are refused by both.
    feature-pascal-corpus-expansion (rung 7) }
  while (CurTok.Kind = tkIdent) and
        (not IsClassMemberStartWord(CurTok.SVal)) and
        (not CaseEqual(CurTok.SVal, 'strict')) and
        (not CaseEqual(CurTok.SVal, 'operator')) and
        (not CaseEqual(CurTok.SVal, 'implementation')) and
        (not CaseEqual(CurTok.SVal, 'initialization')) and
        (not CaseEqual(CurTok.SVal, 'threadvar')) and
        (not CaseEqual(CurTok.SVal, 'resourcestring')) and
        (not CaseEqual(CurTok.SVal, 'label')) and
        (not CaseEqual(CurTok.SVal, 'finalization')) do
  begin
    if PasSourceNow then FoldChrInConcat;
    { A TYPED CONST OF A DYNAMIC ARRAY -- `ce: array of LongInt = nil`,
      `= (1, 2, 3)`, or through a named dyn type / `specialize TArray<T>` --
      is, in FPC, an initialised writable variable, and pxx already has that:
      the var-section initialiser. So at unit or program level the
      declaration is handed to the var section by rewriting the tokens:
      `const a = 1; ce: T = x; b = 2;` reads as `const a = 1; var ce: T = x;
      const b = 2;`. Routine-local typed consts are STATIC (they keep their
      value across calls), which a local var is not, so those take the arm
      just below instead; class consts and resourcestrings keep today's
      answer. fpc 3.2.2 prints 0 and
      3 for the two forms; pxx refused the inline one (`expected '[' before
      'of'`) and typed the TArray one as Integer.
      bug-p-a-typed-const-of-an-inline-specialize-tarray-is-an-unknown-type }
    if (clsCi < 0) and (not isResStr) and
       (TokPos + 2 < TokCount) and (Tokens[TokPos].Kind = tkColon) and
       (((Tokens[TokPos + 1].Kind = tkArray) and (Tokens[TokPos + 2].Kind = tkOf)) or
        ((Tokens[TokPos + 1].Kind = tkIdent) and (Tokens[TokPos + 2].Kind = tkEq) and
         (FindArrayType(GetTokenStrFromRaw(Tokens[TokPos + 1].SOffset,
                                           Tokens[TokPos + 1].SLen)) >= 0) and
         ArrTypeIsDyn[FindArrayType(GetTokenStrFromRaw(Tokens[TokPos + 1].SOffset,
                                                       Tokens[TokPos + 1].SLen))])) then
    begin
      if CurProc >= 0 then
      begin
        { ROUTINE-LOCAL: STATIC, as every local typed const is here -- fpc
          keeps the array across calls (`SetLength(c, Length(c) + 1)` in one
          call is seen by the next). BSS storage via AllocStaticLocal, and the
          initialiser recorded on the GLOBAL path (PendingInit kind 10, run once
          at program entry), which SymRollbackTo keeps valid because it keeps
          static locals. The element list is a constant, so running it at entry
          rather than first call is not observable. }
        name := CurTok.SVal; Next;
        Next;   { ':' }
        ParseDeclTypeDesc;
        AllocStaticLocal := True;
        cIdx := AllocFromDeclTypeDesc(name);
        AllocStaticLocal := False;
        Expect(tkEq, '=');
        if CurTok.Kind = tkNil then Next
        else
        begin
          if (CurTok.Kind <> tkLParen) and (CurTok.Kind <> tkLBrack) then
            Error('dynamic array initializer must be nil or an element list');
          if SymDynElemRowLen[cIdx] > 0 then
            Error('an element list cannot initialise a dynamic array of fixed rows');
          v := ParseDynArrayInitElemsAST(0);
          RegisterVarInitElem(cIdx, PI_ELEM_NONE, 10, v, 0, Ord(Syms[cIdx].TypeKind), False);
          if ASTNodeCount > ASTArenaFloor then ASTArenaFloor := ASTNodeCount;
        end;
        SkipHintDirectives;
        Eat(tkSemicolon);
        Continue;
      end;
      tcK := TokPos; tcDepth := 0;
      while (tcK < TokCount) and
            not ((Tokens[tcK].Kind = tkSemicolon) and (tcDepth = 0)) do
      begin
        if (Tokens[tcK].Kind = tkLParen) or (Tokens[tcK].Kind = tkLBrack) then Inc(tcDepth)
        else if (Tokens[tcK].Kind = tkRParen) or (Tokens[tcK].Kind = tkRBrack) then Dec(tcDepth);
        Inc(tcK);
      end;
      if (tcK + 2 < TokCount) and (Tokens[tcK + 1].Kind = tkIdent) and
         ((Tokens[tcK + 2].Kind = tkEq) or (Tokens[tcK + 2].Kind = tkColon)) then
      begin
        tcIns[0].Kind := tkConst; tcIns[0].IVal := 0; tcIns[0].Line := Tokens[tcK].Line;
        tcIns[0].SOffset := 0; tcIns[0].SLen := 0;
        InsertTokens(tcK + 1, tcIns, 1);
      end;
      Dec(TokPos);
      tcIns[0].Kind := tkVar; tcIns[0].IVal := 0; tcIns[0].Line := Tokens[TokPos].Line;
      tcIns[0].SOffset := 0; tcIns[0].SLen := 0;
      InsertTokens(TokPos, tcIns, 1);
      Next;   { CurTok is now `var`: this section ends, the var section takes it }
      Break;
    end;
    name := CurTok.SVal; Next;
    { a const after a var, string const, set const or type of the same name
      (the var-first order is checked in ParseVarSection). Renamed after the
      report so CaseDupRefuse does not report the pair a second time.
      bug-p-a-const-or-type-may-redeclare-a-var-declared-before-it }
    if clsCi < 0 then
    begin
      dupKind := VarNameTakenHere(name, True, True, False);
      if dupKind <> '' then
      begin
        ErrorRecover('duplicate identifier "' + name + '": already declared in this scope as '
                     + dupKind);
        name := name + '$dup';
      end;
    end;
    if CurTok.Kind = tkColon then
    begin
      { Typed constant: `const Name: type = value | (e0,e1,...)`. FPC typed
        constants are writable storage with an initial value, so allocate storage
        and reuse the pending-init machinery (same as a `var = init`).

        A routine-LOCAL one is STATIC: FPC gives it storage that outlives the
        call and initialises it once, which is what makes the `const calls:
        Integer = 0; begin Inc(calls)` counter idiom work. This used to allocate
        a STACK slot and re-run the initialiser from the prologue, so the counter
        printed 1 on every call, `const d: Double = 1.5; d := d * 2` printed 3.00
        forever, and a string-typed one did not compile at all
        (bug-p-a-routine-local-typed-const-is-reinitialised-on-every-call).

        So force BSS storage (AllocStaticLocal, restored below with stack
        discipline -- a nested on-demand unit compile can run inside the value)
        and take the GLOBAL recording path throughout: PendingInit, compiled once
        before `main begin`. The symbol keeps its routine BlockId, so it is still
        only visible inside the routine. }
      { STATIC storage, but the initialiser stays INLINE in the routine, run
        once behind a guard -- the shape the C frontend already uses for
        block-scope `static` (CWrapStaticInitOnce, cparser.inc). Recording it
        into PendingInit instead cannot work: leaving the routine calls
        SymRollbackTo, so by the time main is compiled the record names a
        symbol index past SymCount and IR validation rejects it. }
      constIsStatic := CurProc >= 0;
      isLocalConst := False;
      { A TYPED class-body const gets the same registry row + mangled backing
        name the untyped forms below get. It used to keep its BARE name and
        ordinary global storage — "rare; tracked as a follow-up", said the note
        in the untyped arm — and the consequence was not merely that
        `TFoo.X` could not resolve it: two classes each declaring
        `const TAG: array[1..2] of Integer` shared ONE slot, so TA's method read
        TB's value with no diagnostic, where FPC reads TA's.
        bug-p-two-classes-typed-consts-of-the-same-name-collide

        Registered here, BEFORE the storage is allocated, so AllocVar/AllocArray
        names the mangled key. Access goes through the registry at every site
        (qualified, bare-in-method, const-fold), and because a typed const is
        STORAGE rather than a literal, those sites resolve the mangled key to a
        SYMBOL and re-enter — exactly what a `class var` already does. }
      if ParsingClassConstCi >= 0 then
      begin
        if ClassConstCount >= MAX_TYPEALIAS then Error('too many class constants');
        ClassConstCi[ClassConstCount]   := ParsingClassConstCi;
        ClassConstName[ClassConstCount] := name;
        ClassConstVis[ClassConstCount]  := ParsingClassConstVis;
        Inc(ClassConstCount);
        name := ClassConstMangle(ParsingClassConstCi, name);
      end;
      Next;
      { A NAMED fixed-array type (`Action0: TLogonActions = (...)`, ftpsend)
        takes the same array-constant path as the inline `array[..] of T`
        form: load its dims/element from the ArrType tables. }
      cAi := -1;
      if CurTok.Kind = tkIdent then
      begin
        cAi := FindArrayType(CurTok.SVal);
        if (cAi >= 0) and ArrTypeIsDyn[cAi] then cAi := -1;
      end;
      if (CurTok.Kind = tkArray) or (cAi >= 0) then
      begin
        if cAi >= 0 then
        begin
          Next;   { consume the named array type }
          ArrTypeDimList(cAi);
          cnNDims := ArrDimListCnt;
          for cDi := 0 to cnNDims - 1 do
          begin
            cnDimLo[cDi]   := ArrDimListLo[cDi];
            cnDimSpan[cDi] := ArrDimListSpan[cDi];
          end;
          cElemTk := IntToTypeKind(ArrTypeElemTk[cAi]); cElemSem := ArrTypeElemEnumId[cAi];
          LastTypeRecId := ArrTypeElemRec[cAi];
          LoadPointeeFromArrType(cAi);
        end
        else
        begin
        Next;
        Expect(tkLBrack, '[');
        { One or more comma-separated dimensions, mirroring the var-section ND
          path. >=2 dims flatten to a 1-D row-major store indexed as an N-D array
          (SymArrNDims), so `const M: array[0..1,0..1] of T = ((..),(..))` works
          like the var form. }
        cnNDims := 0;
        repeat
          ParseArrayDimBounds(cLo, cHi);
          if cnNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
          cnDimLo[cnNDims] := cLo; cnDimSpan[cnNDims] := cHi - cLo + 1; Inc(cnNDims);
        until not Eat(tkComma);
        Expect(tkRBrack, ']');
        Expect(tkOf, 'of');
        { `array[a] of array[b] of T` is `array[a, b] of T`
          bug-p-a-nested-array-constant-is-an-unknown-type }
        while (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack) do
        begin
          Next;                     { 'array' }
          repeat
            Next;                   { '[' or ',' }
            ParseArrayDimBounds(cLo, cHi);
            if cnNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
            cnDimLo[cnNDims] := cLo; cnDimSpan[cnNDims] := cHi - cLo + 1; Inc(cnNDims);
          until CurTok.Kind <> tkComma;
          Expect(tkRBrack, ']');
          Expect(tkOf, 'of');
        end;
        { ...including a named FIXED array as the ELEMENT
          (`const a: array[1..3] of T`, T = `array[1..3] of Char`), which merges
          T's dimensions onto this list exactly as the var and type paths do.
          This site went straight to ParseTypeKind, so T resolved to its bare
          base scalar: the const declared 3 elements of the base type's size
          instead of 9 chars -- SizeOf answered 12 against FPC's 9, with no
          diagnostic, and the store was both wrong-sized and wrong-strided. }
        cAi := -1;
        if CurTok.Kind = tkIdent then
        begin
          cAi := FindArrayType(CurTok.SVal);
          if (cAi >= 0) and ArrTypeIsDyn[cAi] then cAi := -1;
        end;
        if cAi >= 0 then
        begin
          ArrTypeDimList(cAi);
          for cDi := 0 to ArrDimListCnt - 1 do
          begin
            if cnNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
            cnDimLo[cnNDims]   := ArrDimListLo[cDi];
            cnDimSpan[cnNDims] := ArrDimListSpan[cDi];
            Inc(cnNDims);
          end;
          cElemTk := IntToTypeKind(ArrTypeElemTk[cAi]); cElemSem := ArrTypeElemEnumId[cAi];
          LastTypeRecId := ArrTypeElemRec[cAi];
          LoadPointeeFromArrType(cAi);
          Next;   { consume the named array type }
        end
        else
        begin
          cElemTk := ParseTypeKind; cElemSem := LastTypeSemId;
        end;
        end;
        if cnNDims = 1 then
        begin
          cLo := cnDimLo[0]; cFlatLen := cnDimSpan[0];
        end
        else
        begin
          cFlatLen := 1;
          for cDi := 0 to cnNDims - 1 do cFlatLen := cFlatLen * cnDimSpan[cDi];
          cLo := 0;
        end;
        cHi := cLo + cFlatLen - 1;
        AllocStaticLocal := constIsStatic;
        cBssBefore := BSSSize;
        cIdx := AllocArray(name, cElemTk, cLo, cHi);
        cBssAfter := BSSSize;
        AllocStaticLocal := False;
        if (cElemTk = tyPointer) or (cElemTk = tyRecord) then
          SymElemProcSig[cIdx] := LastTypeProcSig;   { a constant dispatch table: K[i](args) }
        if cElemTk = tyRecord then
        begin
          Syms[cIdx].ElemRecName := LastTypeRecId;
          SymSyncTypeRef(cIdx);
        end;
        if cnNDims >= 2 then
        begin
          SymArrNDims[cIdx] := cnNDims;
          for cDi := 0 to cnNDims - 1 do
          begin
            SymArrDimLo[cIdx * MAX_ARR_DIMS + cDi]   := cnDimLo[cDi];
            SymArrDimSpan[cIdx * MAX_ARR_DIMS + cDi] := cnDimSpan[cDi];
          end;
        end;
        Expect(tkEq, '=');
        { Nested-paren initializer flattened in row-major encounter order. A 1-D
          array is one paren level; an N-D one nests one level per dimension, but
          the flat store fills in order regardless of nesting depth. }
        cFirstPI := PendingInitCount;
        { `const c: array[1..4] of Char = 'ABCD'` -- a string literal standing in
          for the whole element list. ONE-DIMENSIONAL only, deliberately: FPC
          refuses the bare literal for an N-D array (`Syntax error, "(" expected`)
          and so do we, for free, by falling through to the Expect below. A named
          untyped string const is accepted on the same footing as the literal,
          via TakeStrInitSpan -- the two are one span by then.
          bug-p-a-char-array-typed-constant-cannot-be-initialised-from-a-string-literal }
        if (cElemTk = tyChar) and (cnNDims = 1) and (CurTok.Kind <> tkLParen) and
           TakeStrInitSpan(scOff, scLen) then
        begin
          SpreadCharLiteral(cIdx, cLo, cFlatLen, scOff, scLen, isLocalConst);
          cElem := cFlatLen;
        end
        else
        begin
        Expect(tkLParen, '(');
        cDepth := 1; cElem := 0;
        while cDepth > 0 do
        begin
          { at any depth: the rows of a table of records
            bug-p-a-table-of-records-of-two-dimensions-cannot-be-a-constant }
          if (cElemTk = tyRecord) and (CurTok.Kind = tkLParen) and
             (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
             (Tokens[TokPos+1].Kind = tkColon) or
             (cElemTk = tyRecord) and (CurTok.Kind = tkNil) and
             (Syms[cIdx].ElemRecName >= REC_UCLASS_BASE) and UClsIsInterface[Syms[cIdx].ElemRecName - REC_UCLASS_BASE] then
          begin
            { Array-of-RECORD element with NAMED-field initializers —
              `(name: 'AND'; c: CSTII_and)` (Pascal Script's keyword table).
              Each field becomes a `sym[elem].field := value` init; the emitter
              already combines Elem + FOff.

              This used to be a THIRD hand-written copy of the record-field
              loop, beside the scalar const arm and (missing entirely) the var
              arm — three mechanisms for one concept, which
              devdocs/dev/root-cause-over-microfix.md calls a design flaw rather
              than a smell. They are one routine now, and the element index is
              just a parameter.
              bug-p-a-record-typed-var-initialiser-is-refused }
            if cElem >= cFlatLen then Error('too many array constant elements');
            ParseRecordInitializerInto(cIdx, Syms[cIdx].ElemRecName, cLo + cElem, isLocalConst);
            Eat(tkComma);
            Inc(cElem);
          end
          else if (cElemTk = tyChar) and (cnNDims >= 2) and (cDepth < cnNDims) and
                  (CurTok.Kind = tkString) then
          begin
            { One ROW of a multi-dimensional char array written as a literal:
              `const c: array[1..2,1..3] of Char = ('abc', 'def')`, and the same
              thing spelled `array[1..2] of T` with `T = array[1..3] of Char`,
              which flattens to exactly this. The guard is the DEPTH, not the
              token: at a depth below the last dimension the element at this
              position is itself an array, so a literal fills a row; at the
              innermost depth it is a single Char and the ordinal path below is
              right. Without it the literal was counted as ONE element against
              an array whose elements are arrays, and the diagnostic named the
              COUNT -- which was correct -- while the question was the element
              TYPE. }
            if cElem + cnDimSpan[cnNDims - 1] > cFlatLen then
              Error('too many array constant elements');
            if not TakeStrInitSpan(scOff, scLen) then
              Error('array constant: expected a string or char literal');
            SpreadCharLiteral(cIdx, cLo + cElem, cnDimSpan[cnNDims - 1],
                              scOff, scLen, isLocalConst);
            cElem := cElem + cnDimSpan[cnNDims - 1];
          end
          else if (CurTok.Kind = tkLParen) and
                  not (PasSourceNow and (cElemTk <> tyRecord) and (cDepth >= cnNDims) and (cnNDims >= 1) and not ParenIsList(TokPos)) then
          begin Next; Inc(cDepth); end   { deeper: an expression's own
            bug-p-an-array-constant-element-that-starts-with-a-parenthesis }
          else if CurTok.Kind = tkRParen then begin Next; Dec(cDepth); end
          else if CurTok.Kind = tkComma then Next
          else
          begin
            if cElem >= cFlatLen then Error('too many array constant elements');
            if (cElemTk in [tyString, tyAnsiString, tyFixedString, tyShortString]) or
               ((CurTok.Kind = tkString) and
                InitValDestTakesStrLit(cElemTk, Ord(Syms[cIdx].PtrElemTk))) then
            begin
              { An array of PCHAR reaches the same arm, and for the same reason
                the scalar `const GP: PChar = '-'` does — see
                InitValDestTakesStrLit. `('-', '--')` reported *too many array
                constant elements*: the one-character element folded to its
                ordinal and the two-character one did not consume its token at
                all, so cElem and the token stream desynced and the count came
                out wrong. Guarded on the TOKEN as well as the type, because a
                PChar element may equally be `nil` or `@buf`, which belong on
                the ordinal path below; a string-KINDED element has no such
                second form, which is why that half of the test stays a plain
                type check and keeps its own diagnostic.

                String/AnsiString array-const elements can't go through
                ParseInitVal/ConstEval (ConstEvalFactor only special-cases
                single-char literals as an ordinal; a multi-char literal falls
                through without consuming the token, desyncing cElem from the
                real token stream -- bug-const-array-of-ansistring-literal-too-
                many-elements). Capture the literal's span directly, exactly
                like the scalar typed-string-const path above, and record it as
                a Kind=1 (string literal) init so the emitter builds an
                AN_STR_LIT assignment -- same managed-string coercion any
                ordinary `s := 'literal'` already gets. }
              if not TakeStrInitSpan(scOff, scLen) then
                Error('array constant: expected a string or char literal');
              if isLocalConst then
              begin
                if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
                LocalInitSym[LocalInitCount]  := cIdx;
                LocalInitElem[LocalInitCount] := cLo + cElem;
                LocalInitFOff[LocalInitCount] := -1;
                LocalInitKind[LocalInitCount] := 1;
                LocalInitVal[LocalInitCount]  := scOff;
                LocalInitValAux[LocalInitCount] := scLen;
                LocalInitTk[LocalInitCount]   := Ord(cElemTk);
                Inc(LocalInitCount);
              end
              else
              begin
                EnsurePendingInitCapacity(PendingInitCount);
                PendingInitSym[PendingInitCount]    := cIdx;
                PendingInitElem[PendingInitCount]   := cLo + cElem;
                PendingInitFOff[PendingInitCount]   := -1;
                PendingInitKind[PendingInitCount]   := 1;
                PendingInitVal[PendingInitCount]    := scOff;
                PendingInitValAux[PendingInitCount] := scLen;
                PendingInitTk[PendingInitCount]     := Ord(cElemTk);
                Inc(PendingInitCount);
              end;
            end
            else if (cElemTk = tyPointer) and (CurTok.Kind = tkIdent) and
                    (FindUClass(CurTok.SVal) >= 0) then
            begin
              { A CLASS REFERENCE element: an array of metaclasses initialised with class
                NAMES —

                  DefaultJSONInstanceTypes : Array[TJSONInstanceType] of TJSONDataClass =
                    (TJSONData, TJSONIntegerNumber, ... );      { fpjson }

                The value is the class's RTTI blob address, which is only known after
                EmitRTTI — so it cannot be a ConstEval ordinal. Record the class INDEX and
                let the initializer emit an AN_CLASSREF, exactly as a class name used as a
                value anywhere else does; the blob address is patched in at link time
                through the same per-class data-ref sentinel. }
              cClassIdx := FindUClass(CurTok.SVal);
              Next;
              if isLocalConst then
              begin
                { A ROUTINE-LOCAL const array of class references. Every other element kind
                  around here already forks on isLocalConst; this branch did not, and
                  registered a PENDING GLOBAL initializer holding the routine-local symbol
                  index. That index is rolled back with the routine's scope
                  (SymRollbackTo), so by the time main ran the pending initializers it
                  pointed past the end of the symbol table -- the strict-IR verifier caught
                  it as "invalid symbol in lea", with a dangling IR_LEA in main.

                  Local inits already carry kind 5 = AN_CLASSREF (the scalar metaclass
                  const), and the flush honours LocalInitElem, so an array ELEMENT needs
                  nothing new. fcl-json's testjsondata.pp does exactly this:
                    Const MyJSONInstanceTypes : Array[TJSONInstanceType] of TJSONDataClass
                            = (TJSONData, TMyInteger, ...); }
                if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
                LocalInitSym[LocalInitCount]  := cIdx;
                LocalInitElem[LocalInitCount] := cLo + cElem;
                LocalInitFOff[LocalInitCount] := -1;
                LocalInitKind[LocalInitCount] := 5;      { AN_CLASSREF }
                LocalInitVal[LocalInitCount]  := cClassIdx;
                LocalInitTk[LocalInitCount]   := Ord(tyPointer);
                Inc(LocalInitCount);
              end
              else
              begin
                EnsurePendingInitCapacity(PendingInitCount);
                PendingInitSym[PendingInitCount]  := cIdx;
                PendingInitElem[PendingInitCount] := cLo + cElem;
                PendingInitFOff[PendingInitCount] := -1;
                PendingInitKind[PendingInitCount] := 8;
                PendingInitVal[PendingInitCount]  := cClassIdx;
                PendingInitTk[PendingInitCount]   := Ord(tyPointer);
                Inc(PendingInitCount);
              end;
            end
            { THE SET ELEMENT ARM USED TO BE WRITTEN OUT HERE and is now one of
              TryParseInitValForm's, below -- the fifth caller of that helper is
              what showed it had to be: a set-typed RECORD FIELD had no arm at
              all, and a hand-written copy here could never have given it one.
              bug-p-a-const-array-of-sets-is-rejected-as-too-many-elements }
            else if TryParseInitValForm(cElemTk, Ord(Syms[cIdx].PtrElemTk),
                                        fvKind, fvVal, fvAux) then
            begin
              { An `@X` ELEMENT -- `array[..] of Pointer = (@Sel, nil)`, and
                rtl-generics' `ComparerInstances` table, which is 20 rows of
                `@TComparerService.SelectXComparer`.

                THE FOURTH CALLER OF THIS HELPER AND THE FOURTH INSTANCE OF ONE
                SHAPE in this loop: ConstEval cannot evaluate `@` and does not
                CONSUME it either, so the fallback below left TokPos on the `@`,
                the loop spun, and `Inc(cElem)` counted the same token once per
                declared slot until the length check tripped. The diagnostic was
                `too many array constant elements` with TokPos still on the FIRST
                element -- a size complaint about a correct size. The string,
                PChar and set arms above each record the identical failure; this
                is the same paragraph a fourth time and the reason it is a shared
                helper rather than a fourth hand-written arm.

                Kinds 2 (AN_PROCADDR) and 4 (AN_ADDR) are what it yields, and
                both flushes already build the value node independently of the
                target, so an ELEMENT target (Elem >= 0 -> AN_INDEX) needs
                nothing new on either side.
                bug-p-an-address-of-element-in-a-const-array-is-counted-as-many }
              if isLocalConst then
              begin
                if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
                LocalInitSym[LocalInitCount]    := cIdx;
                LocalInitElem[LocalInitCount]   := cLo + cElem;
                LocalInitFOff[LocalInitCount]   := -1;
                LocalInitKind[LocalInitCount]   := fvKind;
                LocalInitVal[LocalInitCount]    := fvVal;
                LocalInitValAux[LocalInitCount] := fvAux;
                LocalInitTk[LocalInitCount]     := Ord(cElemTk);
                Inc(LocalInitCount);
              end
              else
              begin
                EnsurePendingInitCapacity(PendingInitCount);
                PendingInitSym[PendingInitCount]    := cIdx;
                PendingInitElem[PendingInitCount]   := cLo + cElem;
                PendingInitFOff[PendingInitCount]   := -1;
                PendingInitKind[PendingInitCount]   := fvKind;
                PendingInitVal[PendingInitCount]    := fvVal;
                PendingInitValAux[PendingInitCount] := fvAux;
                PendingInitTk[PendingInitCount]     := Ord(cElemTk);
                Inc(PendingInitCount);
              end;
            end
            else if isLocalConst then
            begin
              if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
              LocalInitSym[LocalInitCount]  := cIdx;
              LocalInitElem[LocalInitCount] := cLo + cElem;
              LocalInitFOff[LocalInitCount] := -1;
              LocalInitVal[LocalInitCount]  := ParseInitValTk(cElemTk);
              LocalInitTk[LocalInitCount]   := Ord(cElemTk);
              Inc(LocalInitCount);
            end
            else
            begin
              EnsurePendingInitCapacity(PendingInitCount);
              PendingInitSym[PendingInitCount]  := cIdx;
              PendingInitElem[PendingInitCount] := cLo + cElem;
              PendingInitFOff[PendingInitCount] := -1;
              PendingInitVal[PendingInitCount]  := ParseInitValTk(cElemTk);
              PendingInitTk[PendingInitCount]   := Ord(cElemTk);
              Inc(PendingInitCount);
            end;
            Inc(cElem);
          end;
        end;
        end;
        if cElem <> cFlatLen then Error('wrong number of array constant elements');
        { The whole extent is now recorded as one pending store per element. If
          every one of them is a plain ordinal/float literal, bake the bytes
          into .data instead and drop the stores -- see
          TryBakeConstArrayIntoData for the measurement that made this worth
          doing, and for why it fails closed. }
        cBaked := False;
        if not isLocalConst then
          cBaked := TryBakeConstArrayIntoData(cIdx, cFirstPI, cBssBefore, cBssAfter);
        { An array OF RECORDS is refused above (its inits are field paths, not
          elements) and has its own baker. }
        if not cBaked and not isLocalConst and (cElemTk = tyRecord) then
          cBaked := TryBakeConstRecordIntoData(cIdx, cFirstPI, cBssBefore, cBssAfter);
        if cBaked and PxxDbgEnabled('a.constdata') then
          writeln('PXXDBG a.constdata baked ', name, ' n=', Syms[cIdx].ArrLen,
                  ' elemsize=', TypeStorageSize(cElemTk, Syms[cIdx].ElemRecName),
                  ' dataoff=', Syms[cIdx].Offset - DATA_SYM_BIAS);
      end
      else
      begin
        cTk := ParseTypeKind;
        cSem := LastTypeSemId;
        if cTk = tySet then
        begin
          { Typed set constant `const S: TS = [..]`: bake the 32-byte mask and
            record it in the SetConst table; uses resolve to AN_SET_CONST_REF.
            No runtime var symbol is allocated — the const carries no storage, and
            a phantom var would shadow a same-named variable case-insensitively
            (bug-set-of-char-const-corrupts-char-codegen). }
          Expect(tkEq, '=');
          if cTk <> tyRecord then DropInitParens;
          if SetConstCount >= MAX_TYPEALIAS then Error('too many set constants');
          SetConstName[SetConstCount]   := name;
        SetConstOwner[SetConstCount]  := CurProc;   { routine scope; see FindSetConst }
          SetConstEnumId[SetConstCount] := LastTypeSetEnumId;
          { `const S: TS = [a]` is a variable with a value, as every typed
            constant: a symbol over the mask's own 32 bytes, so a store and a
            use of the name see the same storage. A class's constant stays
            read-only. bug-p-a-typed-set-constant-cannot-be-assigned }
          if PasSourceNow and (ParsingClassConstCi < 0) then
          begin
            AllocStaticLocal := constIsStatic;
            cBssBefore := BSSSize;
            cIdx := AllocVar(name, cTk);
            cBssAfter := BSSSize;
            AllocStaticLocal := False;
            SymSetEnumId[cIdx] := LastTypeSetEnumId;
            SymSetElemTk[cIdx] := LastTypeSetElemTk;
            SymSetElemLo[cIdx] := LastTypeSetElemLo;
            SymSetElemHi[cIdx] := LastTypeSetElemHi;
          end
          else cIdx := -1;
          SetConstOff[SetConstCount]    := BakeSetConst;
          if cIdx >= 0 then
          begin
            Syms[cIdx].Offset := DATA_SYM_BIAS + SetConstOff[SetConstCount];
            if BSSSize = cBssAfter then BSSSize := cBssBefore;
          end;
          SetConstUnitIdx[SetConstCount] := CurrentUnitIdx; SetConstDeclImpl[SetConstCount] := DeclInImplNow; Inc(SetConstCount);
        end
        else if cTk in [tyString, tyAnsiString, tyFixedString, tyShortString] then
        begin
          { Typed string constant `const Name: string = 'literal'` (and the
            `'a' + 'b'` / `#65 + #66` concatenation form). REAL STORAGE plus a
            kind-1 pending init — the same two lines every other typed const
            gets, and nothing else.

            It used to be registered in the StrConst table instead, as a
            read-only alias for the literal span, with no storage var at all.
            The tell that this was wrong was the diagnostic: `S := 'b'` answered
            *undefined variable (S)*, a NAME-RESOLUTION error, where a genuine
            read-only constant would have said "cannot assign". There was no
            storage to be read-only. Reading worked because a use expanded to
            AN_STR_LIT, so only the store failed, and only for this one type —
            `const N: Integer = 0`, `const C: Char = 'x'` and
            `const A: array[..] of Integer = (..)` have always been assignable.

            The two reasons the old comment gave were both real once and neither
            is now. "ParseInitVal has no string case" — TryParseInitValForm has
            had one since the record-field work, and init kind 1 is exactly this
            assignment. "A phantom var would shadow a same-named variable" — that
            is bug-set-of-char-const-corrupts-char-codegen, and it is why the SET
            arm above still carries no storage; but a typed const of every OTHER
            type already calls AllocVar with the bare name a few lines below, so
            the string case was the outlier, not the rule.

            This also matches FPC, which treats a TYPED const as an initialised
            variable and refuses it in a constant expression: `const A: string =
            'x'; B = A + 'y';` is *Illegal expression* there. The UNTYPED form
            `const Name = 'literal'` is a literal alias in FPC too and keeps its
            StrConst registration, untouched, in the arm further down.
            bug-p-a-typed-string-constant-cannot-be-assigned }
          Expect(tkEq, '=');
          if cTk <> tyRecord then DropInitParens;
          { NO PRE-GUARD HERE. There was one, and it restated the acceptance
            test of the two helpers below -- `tkString, or an ident that
            FindStrConst knows` -- which is the shape that cannot stay correct:
            it is a COPY of a predicate that lives somewhere else, so it does
            not move when that predicate does. It did not move. When
            TakeStrInitSpan learned to accept a one-character named const, this
            gate went on refusing it two lines earlier and the helper never ran,
            so the fix looked inert at exactly one of its four call sites.
            Nothing is lost by deleting it: both arms below already fail with
            this same message when neither helper can take the token, and they
            fail on the CURRENT predicate rather than on a snapshot of it.
            bug-p-a-one-character-named-constant-is-not-a-string-initialiser }
          if (Tokens[TokPos].Kind = tkPlus) then
          begin
            { The CONCATENATION arm copies characters rather than taking a span,
              so it cannot use TakeStrInitSpan -- but it is the same double case
              and fixing only the single-operand arm would leave
              `const s1 = 'a'; X: ShortString = s1 + 'b'` refused while
              `X: ShortString = s1` compiled. AppendStrInitText is the copying
              twin: it appends from EITHER spelling and errors on neither. }
            ReserveLineBreak;
            scOff := TokCharLen; scLen := 0;
            if not AppendStrInitText(scLen) then
              Error('typed string constant: expected a string or char literal');
            while CurTok.Kind = tkPlus do
            begin
              Next;
              if not AppendStrInitText(scLen) then
                Error('const string concatenation: expected a string or char literal');
            end;
          end
          else
          begin
            if not TakeStrInitSpan(scOff, scLen) then
              Error('typed string constant: expected a string or char literal');
          end;
          AllocStaticLocal := constIsStatic;
          DeclareInitialisedStringVar(name, scOff, scLen, cTk);
          AllocStaticLocal := False;
        end
        else
        begin
        AllocStaticLocal := constIsStatic;
        cBssBefore := BSSSize;
        cIdx := AllocVar(name, cTk);
        cBssAfter := BSSSize;
        AllocStaticLocal := False;
        { `const K: TEnum = Two` is an enum-typed value like any var of that type. }
        if SemKindMatches(cTk, cSem) then SymSemId[cIdx] := cSem;
        if cTk = tyPointer then
        begin
          { metaclass / pointer typed const: keep the pointee info so uses
            (SSLImplementation.Create) dispatch like a var of the type }
          SetSymPointerType(cIdx, LastTypePointerElemTk, LastTypePointerElemRec,
                            LastTypePointerDepth, LastTypePointerBaseTk,
                            LastTypePointerBaseRec);
          { ...INCLUDING the call signature, which is what makes a procedural
            type callable: `const K: TFn = @Sq;` then `K(7)`. The var arm above
            copies it, this one did not, so a procvar CONST could be declared
            and assigned to a variable but never called — the statement and
            expression call sites both gate on SymProcSig >= 0 and saw -1.
            bug-a-a-typed-procvar-constant-cannot-be-called }
          SymProcSig[cIdx] := LastTypeProcSig;
          SymSyncTypeRef(cIdx);
        end
        else if PasSourceNow and (cTk = tyRecord) and (Syms[cIdx].RecName = MethodPtrRecId) then
          SymProcSig[cIdx] := LastTypeProcSig;
        Expect(tkEq, '=');
        if cTk <> tyRecord then DropInitParens;
        if (cTk = tyPointer) and (CurTok.Kind = tkIdent) and
           IsClassType(CurTok.SVal) and (FindSym(CurTok.SVal) < 0) and
           ((TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkDot)) then
        begin
          { Metaclass typed const initialized with a class NAME —
            `SSLImplementation: TSSLClass = TSSLNone;` (blcksock). Init kind 5:
            the emitter builds an AN_CLASSREF (VMT address) assignment.

            TWO GUARDS, BOTH ABOUT WHAT THIS ARM IS FOR, and the arm used to
            have neither.

            THE DESTINATION. `cTk <> tyRecord` accepted every non-record slot,
            so `const V2: Integer = TA;` took this arm and stored the VMT
            ADDRESS in an Integer -- pxx printed 4261440 where fpc 3.2.2
            refuses with `Illegal expression`. A metaclass const reaches here as
            tyPointer (the `class of` branch a dozen lines up is the one that
            calls SetSymPointerType), which is the type this arm can actually
            initialise; `<> tyRecord` was a test for the ONE destination that
            had its own arm, not a test for this one's.

            THE DOT. A class name followed by `.` is not a class REFERENCE, it
            is a qualified member: `V2: Integer = TObj.Val` names a class const.
            This arm ate the type name and returned, leaving the `.` to the
            class member loop, which reported `this token is not a class member`
            -- a diagnostic about the CLASS BODY for a defect in the const
            VALUE, and the reason tclass13d.pp's wall looked like a missing
            `const` section rather than a missing lookahead. A record body did
            NOT show it (IsClassType is False for a record), so the identical
            declaration compiled in one type body and not the other.
            bug-p-a-class-const-is-not-a-constant-when-named-through-its-type }
          cCi := FindUClass(CurTok.SVal);
          if cCi < 0 then Error('unknown class in constant initializer');
          Next;
          if isLocalConst then
          begin
            if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
            LocalInitSym[LocalInitCount]  := cIdx;
            LocalInitElem[LocalInitCount] := PI_ELEM_NONE;
            LocalInitFOff[LocalInitCount] := -1;
            LocalInitKind[LocalInitCount] := 5;
            LocalInitVal[LocalInitCount]  := cCi;
            LocalInitTk[LocalInitCount]   := Ord(tyPointer);
            Inc(LocalInitCount);
          end
          else
          begin
            EnsurePendingInitCapacity(PendingInitCount);
            PendingInitSym[PendingInitCount]  := cIdx;
            PendingInitElem[PendingInitCount] := PI_ELEM_NONE;
            PendingInitFOff[PendingInitCount] := -1;
            PendingInitKind[PendingInitCount] := 5;
            PendingInitVal[PendingInitCount]  := cCi;
            PendingInitTk[PendingInitCount]   := Ord(tyPointer);
            Inc(PendingInitCount);
          end;
        end
        else if (cTk = tyRecord) and
                ((CurTok.Kind = tkIdent) and IsInterfaceTypeName(CurTok.SVal) or
                 InitIsGuidText(cTk)) then
        begin
          { `const g: TGUID = ICom` -- the CONST half of the same cell as the var
            arm above. A record-typed const goes straight to the parenthesised
            record-constant parser, so an interface name met `Expect(tkLParen)`
            and answered `expected '(' before 'ICom'`: a refusal, where the var
            spelling accepted and stored an address. Two paths, two different
            wrong answers, opposite directions -- which is the argument the
            ticket makes for one shared path and is why this routes through the
            same helper both var arms now use.

            A DEDICATED BRANCH RATHER THAN WIDENING THE SCALAR ONE. Letting a
            record-typed const fall through to the general const path would also
            hand LOCAL consts to TryParseInitValForm for the first time, and its
            STRING arm fires on the destination type -- so `const S: ShortString
            = 'x'` inside a routine would change behaviour. That is a separate
            question with its own extent to enumerate; this branch moves only
            interface names.
            bug-p-an-interface-name-in-a-var-initialiser-stores-the-guids-address-not-the-guid }
          if not TryParseInitValForm(cTk, Ord(Syms[cIdx].PtrElemTk),
                                     fvKind, fvVal, fvAux) then
            Error('interface "' + CurTok.SVal + '" is not usable as an initialiser here');
          if isLocalConst then
          begin
            if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
            LocalInitSym[LocalInitCount]    := cIdx;
            LocalInitElem[LocalInitCount]   := PI_ELEM_NONE;
            LocalInitFOff[LocalInitCount]   := -1;
            LocalInitKind[LocalInitCount]   := fvKind;
            LocalInitVal[LocalInitCount]    := fvVal;
            LocalInitValAux[LocalInitCount] := fvAux;
            LocalInitTk[LocalInitCount]     := Ord(cTk);
            Inc(LocalInitCount);
          end
          else
          begin
            EnsurePendingInitCapacity(PendingInitCount);
            PendingInitSym[PendingInitCount]    := cIdx;
            PendingInitElem[PendingInitCount]   := PI_ELEM_NONE;
            PendingInitFOff[PendingInitCount]   := -1;
            PendingInitFLen[PendingInitCount]   := 0;
            PendingInitPStart[PendingInitCount] := 0;
            PendingInitPCount[PendingInitCount] := 0;
            PendingInitKind[PendingInitCount]   := fvKind;
            PendingInitVal[PendingInitCount]    := fvVal;
            PendingInitValAux[PendingInitCount] := fvAux;
            PendingInitTk[PendingInitCount]     := Ord(cTk);
            Inc(PendingInitCount);
          end;
        end
        else if cTk = tyRecord then
        begin
          cFirstPI := PendingInitCount;
          ParseRecordInitializerInto(cIdx, Syms[cIdx].RecName, PI_ELEM_NONE, isLocalConst);
          { A record const whose every field is a plain literal is .data, not
            BSS plus one startup store per field -- TryBakeConstRecordIntoData. }
          if not isLocalConst and
             TryBakeConstRecordIntoData(cIdx, cFirstPI, cBssBefore, cBssAfter) and
             PxxDbgEnabled('a.constdata') then
            writeln('PXXDBG a.constdata baked record ', name, ' size=', RecSize(Syms[cIdx].RecName),
                    ' dataoff=', Syms[cIdx].Offset - DATA_SYM_BIAS);
        end
        else if isLocalConst then
        begin
          if LocalInitCount >= MAX_LOCAL_INITS then Error('too many local initializers');
          LocalInitSym[LocalInitCount]  := cIdx;
          LocalInitElem[LocalInitCount] := PI_ELEM_NONE;
          LocalInitFOff[LocalInitCount] := -1;
          LocalInitKind[LocalInitCount] := 0;   { slots are reused; clear a stale kind }
          LocalInitVal[LocalInitCount]  := ParseInitValTk(cTk);
          LocalInitTk[LocalInitCount]   := Ord(cTk);
          Inc(LocalInitCount);
        end
        else
        begin
          EnsurePendingInitCapacity(PendingInitCount);
          PendingInitSym[PendingInitCount]  := cIdx;
          PendingInitElem[PendingInitCount] := PI_ELEM_NONE;
          PendingInitFOff[PendingInitCount] := -1;
          { Same non-ordinal value forms the record-field path takes, for a
            SCALAR typed const: `const P: Pointer = @Something`.
            @proc / @var / @TClass.Method all reach it; rtl-generics publishes
            its comparer instances this way
            (`Comparer_Int8_Instance: Pointer = @Comparer_Int8_VMT`).

            The string arm reaches it too, for ONE destination: a char pointer.
            A string-TYPED const is still handled well above this point (it has
            no storage at all — see the StrConst arm), but `const GP: PChar =
            '-'` has real pointer storage and lands here, which is where it used
            to fold to the ordinal 45 and compile. Syms[cIdx].PtrElemTk is
            already populated: SetSymPointerType ran a few lines up, before the
            `=`. }
          if TryParseInitValForm(cTk, Ord(Syms[cIdx].PtrElemTk), fvKind, fvVal, fvAux) then
          begin
            PendingInitKind[PendingInitCount]   := fvKind;
            PendingInitVal[PendingInitCount]    := fvVal;
            PendingInitValAux[PendingInitCount] := fvAux;
          end
          else
          begin
            PendingInitKind[PendingInitCount] := 0;
            PendingInitVal[PendingInitCount]  := ParseInitValTk(cTk);
          end;
          PendingInitTk[PendingInitCount]   := Ord(cTk);
          Inc(PendingInitCount);
        end;
        end;
      end;
    end
    else
    begin
      Expect(tkEq, '=');
      { Class-body const (`type TFoo = class const Max = 5`): register a registry
        row (owner + visibility) and mangle the backing NAME so this scalar/string/
        set const does not collide with another class's `Max` or a unit global —
        bug-pascal-class-const-visibility. Only the untyped forms below are scoped;
        typed (`const X: T = ..`) class consts have real storage and stay global
        (rare; tracked as a follow-up). The bare name is captured first. }
      if ParsingClassConstCi >= 0 then
      begin
        if ClassConstCount >= MAX_TYPEALIAS then Error('too many class constants');
        ClassConstCi[ClassConstCount]   := ParsingClassConstCi;
        ClassConstName[ClassConstCount] := name;
        ClassConstVis[ClassConstCount]  := ParsingClassConstVis;
        Inc(ClassConstCount);
        name := ClassConstMangle(ParsingClassConstCi, name);
      end;
      if (CurTok.Kind = tkLBrack) or
         ((CurTok.Kind = tkIdent) and (FindSetConst(CurTok.SVal) >= 0)) then
      begin
        { Untyped set constant `const S = [1,2,3]`: bake a plain-ordinal set mask
          (no element enum type) and record it; uses resolve to AN_SET_CONST_REF.

          The value may be a set EXPRESSION, not just a literal -- `S2 = S1 - [b]` --
          so it can also START with the name of an earlier set constant. Without that
          second test the name fell through to the integer const path and died in
          ConstEval. }
        if SetConstCount >= MAX_TYPEALIAS then Error('too many set constants');
        SetConstName[SetConstCount]   := name;
        SetConstOwner[SetConstCount]  := CurProc;   { routine scope; see FindSetConst }
        SetConstEnumId[SetConstCount] := -1;
        SetConstOff[SetConstCount]    := BakeSetConst;
        SetConstUnitIdx[SetConstCount] := CurrentUnitIdx; SetConstDeclImpl[SetConstCount] := DeclInImplNow; Inc(SetConstCount);
      end
      else if (ConstSpanRel(TokPos - 1, ConstSpanEnd(TokPos - 1)) < 0) and
              (((CurTok.Kind = tkString) and
               { `const K = #1234` is a WideChar, an ordinal }
               (not ((WideCharTokCode(CurTok) > 0) and (Tokens[TokPos].Kind <> tkPlus))) and
               { …but a ONE-CHARACTER literal followed by a RELATIONAL operator
                 is an OPERAND of a folded boolean expression, not the constant
                 itself: `const F = 'a' < 'b'` is a Boolean const in fpc. Without
                 this the char/string arm below consumed `'a'` and the
                 declaration died on the `<`. ConstEvalFactor has its own
                 single-char-literal arm, so the comparison folds there. Only
                 length 1, because a longer literal has no ordinal value for
                 this evaluator to compare and would trade one error for
                 another. }
               (not ((Tokens[TokPos-1].SLen = 1) and
                     (Tokens[TokPos].Kind in [tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe])))) or
              ((CurTok.Kind = tkIdent) and (NearStrConst(CurTok.SVal) >= 0)) or
              ((CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkPlus) and
               (CharConstSymOf(CurTok.SVal) >= 0))) then
      begin
        if (CurTok.Kind = tkIdent) or (Tokens[TokPos].Kind = tkPlus) then
        begin
          { `+`-concatenation of string/char literals and NAMED string consts,
            e.g. `const T = #65 + #66`, `'foo' + 'bar'`, or blcksock's
            `CRLF = CR + LF` (CR/LF are prior #$0d/#$0a consts). #65 and 'A'
            both arrive as tkString tokens whose decoded value is in SVal; a
            named const contributes its recorded TokChars span. Build the
            concatenated value into a fresh TokChars span and point the string
            const at it; a use expands to an AN_STR_LIT over that span, like a
            single literal (bug-char-literal-concat-in-const-expr). A single
            named-const operand (`A = CR;`) shares the source span. }
          ReserveLineBreak;
          scOff := TokCharLen; scLen := 0;
          repeat
            if CurTok.Kind = tkString then
            begin
              for si := 1 to Length(CurTok.SVal) do
              begin
                if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
                TokChars[TokCharLen] := CurTok.SVal[si]; Inc(TokCharLen); Inc(scLen);
              end;
            end
            else if (CurTok.Kind = tkIdent) and (NearStrConst(CurTok.SVal) >= 0) then
            begin
              sci2 := NearStrConst(CurTok.SVal);
              for si := StrConstSOff[sci2] to StrConstSOff[sci2] + StrConstSLen[sci2] - 1 do
              begin
                if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
                TokChars[TokCharLen] := TokChars[si]; Inc(TokCharLen); Inc(scLen);
              end;
            end
            else if (CurTok.Kind = tkIdent) and (CharConstSymOf(CurTok.SVal) >= 0) then
            begin
              { a named CHAR const as an operand — `const Sep = '/'; P = Sep + 'x'`.
                One-character untyped consts are typed Char now
                (bug-pascal-ord-of-a-one-char-string-const-is-its-address), so
                blcksock's `CRLF = CR + LF` shape reaches this arm instead of the
                string-const one above; without it the whole concatenation fell
                through to the integer ConstEval path and produced garbage. }
              if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
              TokChars[TokCharLen] := Chr(Syms[CharConstSymOf(CurTok.SVal)].ConstVal and $FF);
              Inc(TokCharLen); Inc(scLen);
            end
            else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'LineEnding') then
            begin
              { System.LineEnding — FPC has it with no `uses`, and fcl-fpcunit builds its
                message formats out of it (`'Expected:' + LineEnding + '"%s"'`). A
                FALLBACK, reached only after FindStrConst misses, so a source that
                declares its own LineEnding still wins — registering it up front would
                shadow that, which is the trap bug-pascal-builtin-pointer-type-cast
                records. Posix line ending; Windows is not a target. }
              if not TokCharFits(TokCharLen + 1) then Error('string constant buffer overflow');
              TokChars[TokCharLen] := #10; Inc(TokCharLen); Inc(scLen);
            end
            else
              Error('const string concatenation: expected a string/char literal or string constant');
            Next;
          until not Eat(tkPlus);
          if isResStr then
            { `resourcestring S = 'a' + 'b'` — storage, not a literal alias. }
            DeclareInitialisedStringVar(name, scOff, scLen, BareStringKind)
          else
          begin
            if StrConstCount >= MAX_TYPEALIAS then Error('too many string constants');
            StrConstName[StrConstCount] := name;
            StrConstOwner[StrConstCount] := CurProc;
            StrConstSOff[StrConstCount] := scOff;
            StrConstSLen[StrConstCount] := scLen;
            StrConstUnitIdx[StrConstCount] := CurrentUnitIdx; StrConstDeclImpl[StrConstCount] := DeclInImplNow; Inc(StrConstCount);
          end;
        end
        else if (Tokens[TokPos-1].SLen = 1) and (not isResStr) then
        begin
          { NOT for a `resourcestring`: a one-character one is still a STRING with
            an address (`resourcestring SComma = ',';` then `@SComma`), and
            collapsing it to a Char const would put back the very thing this
            parameter removes — silently, and only for the one-character ones. It
            falls through to the plain-literal arm below.

            A ONE-CHARACTER untyped constant is a CHAR, which is what FPC types
            it as — not a string of length one. Registered as a char const here,
            at the point of CLASSIFICATION, rather than teaching each consumer
            to recognise a one-character AN_STR_LIT: measured against FPC 3.2.2,
            SIX consumers were wrong for `const C = 'z'`, not one —

              Ord(C)            gave the string's ADDRESS (4288109) not 122
              c := C            gave a byte of the address, not 'z'
              Chr(Ord(C))       likewise
              C in ['a','z']    FALSE
              Ord(Succ(C))      an address again
              (case C of / C = 'z' were the only two that worked)

            so a fix at any one consumer would have left the other five, which
            is the two-mechanisms-for-one-concept smell
            devdocs/dev/normalise-dont-special-case.md names.
            String contexts keep working because a Char already converts into
            them: `C + 'x'`, assigning to an AnsiString, and passing to a
            string parameter all go through the existing char->string paths.
            bug-pascal-ord-of-a-one-char-string-const-is-its-address }
          AddConst(name, tyChar, Ord(TokChars[Tokens[TokPos-1].SOffset]));
          Next;
        end
        else
        begin
          { Untyped string constant: remember the literal's source span; a use of
            the name builds an AN_STR_LIT over it. A `resourcestring` instead gets
            real storage initialised from that span — same span, different object:
            a variable, which is what makes `@S` legal and what FPC's
            runtime-replaceable resourcestring actually is. }
          if isResStr then
            DeclareInitialisedStringVar(name, Tokens[TokPos-1].SOffset,
                                        Tokens[TokPos-1].SLen, BareStringKind)
          else
          begin
            if StrConstCount >= MAX_TYPEALIAS then Error('too many string constants');
            StrConstName[StrConstCount] := name;
            StrConstOwner[StrConstCount] := CurProc;
            StrConstSOff[StrConstCount] := Tokens[TokPos-1].SOffset;
            StrConstSLen[StrConstCount] := Tokens[TokPos-1].SLen;
            StrConstUnitIdx[StrConstCount] := CurrentUnitIdx; StrConstDeclImpl[StrConstCount] := DeclInImplNow; Inc(StrConstCount);
          end;
          Next;
        end;
      end
      else if ConstExprIsFloat then
      begin
        { Untyped real constant (`const EPS = 0.001;` / `= -2.5` / `= 1e-9`). FPC
          infers a real-typed const. Store the IEEE-754 double bits tagged
          tyDouble (sign handled by ParseInitVal); a use builds an AN_FLOAT_LIT. }
        wcTk := ConstWholeCastTk;
        cOrdIdx := AddConst(name, tyDouble, ParseInitVal);
        if wcTk = tySingle then SymConstCast[cOrdIdx] := Ord(tySingle);
      end
      else if (CurTok.Kind in [tkTrue, tkFalse]) and
              (Tokens[TokPos].Kind = tkSemicolon) then
      begin
        { Untyped BOOLEAN constant (`const S = True;`). ConstEval collapses it
          to an integer, which then boxed as vtInteger in `array of const` —
          fpjson's TJSONArray.Create([S]) built a NUMBER element for a Boolean
          (FPC: vtBoolean). Bare True/False only; a folded boolean EXPRESSION
          still lands in the integer path below. }
        if CurTok.Kind = tkTrue then v := 1 else v := 0;
        Next;
        AddConst(name, tyBoolean, v);
      end
      else
      begin
        wcTk := ConstWholeCastTk;
        v := ConstEval;
        if (wcTk = tyChar) or (wcTk = tyWideChar) then
          AddConst(name, wcTk, v)
        else if (wcTk in [tyInt8, tyUInt8, tyInt16, tyUInt16, tyUInt32, tyInt64, tyUInt64]) and (CEEnumId < 0) then
        begin
          cOrdIdx := AddConst(name, tyInteger, v);
          if wcTk = tyUInt64 then Syms[cOrdIdx].TypeKind := tyUInt64
          else if (v > 2147483647) or (v < -2147483648) then Syms[cOrdIdx].TypeKind := tyInt64;
          SymConstCast[cOrdIdx] := Ord(wcTk);
        end
        else if CEOrdTk = tyBoolean then
          { A folded BOOLEAN expression -- `const F = 1 > 0`,
            `const G = (a > b) and (c < d)`, `const H = not F`. ConstEval
            collapses every ordinal to an Int64, so without the CEOrdTk channel
            the const is declared tyInteger and prints 1 instead of TRUE, boxes
            as vtInteger in `array of const`, and does not match a Boolean
            parameter. The bare True/False arm above already had this; a folded
            EXPRESSION did not, which its own comment noted. }
          AddConst(name, tyBoolean, v)
        else if CEOrdTk = tyChar then
          { A folded CHAR expression -- `const W = Low(TC)` over
            `TC = array['a'..'e'] of ...`, `const C = Chr(65)`, `const D = C`.
            The one-character LITERAL arm far above already declared tyChar at
            its own site, which is what made this look narrower than it is:
            a char survived only when it was written as a literal. }
          AddConst(name, tyChar, v)
        else if TkIsUnsigned64(CEOrdTk) then
          { A folded UNSIGNED 64-BIT expression -- `const HQ = High(QWord)`,
            `const D2 = High(QWord) div 2`. The VALUE always survived (ConstVal
            is an Int64 and the bit pattern is exact); declaring it tyInteger is
            what made `WriteLn(HQ)` print -1, because the write path picks
            signed or unsigned formatting from the declared type and nothing
            else. The Int64-widening arm below cannot reach this case: 2^64-1
            looks like -1 to its range test, so it would declare tyInteger.
            feature-p-const-evaluator-carries-unsigned-64-bit }
          AddConst(name, CEOrdTk, v)
        else if CEEnumId >= 0 then
        begin
          { A folded ENUM expression -- `const X = eB`, `const Z = Low(TE)`,
            `const E = Succ(eA)`. An enum is not a TTypeKind here: an enum
            symbol is tyInteger carrying SymSemId, the same shape
            ParseVarDecl produces for `var e: TE`, so WriteLn resolves the
            member name from the id. }
          cOrdIdx := AddConst(name, tyInteger, v);
          SymSemId[cOrdIdx] := CEEnumId;
        end
        else
        { Widen to Int64 when the value does not fit a 32-bit Integer. The value
          itself always survived (ConstVal is an Int64); it was the declared TYPE
          that collapsed, so the 32-bit backends materialized only the low word
          and sign-extended it — `const K = UInt64($FFFFFFFF00000001)` loaded as
          1 on i386/arm32/riscv32 while being right on x86-64, where every
          register is 64 bits wide and the truncation could not show
          (bug-64bit-named-const-truncated-32bit-targets). Small constants stay
          tyInteger so nothing else moves. }
        if (v > 2147483647) or (v < -2147483648) then
          AddConst(name, tyInt64, v)
        else
          AddConst(name, tyInteger, v);
      end;
    end;
    SkipHintDirectives;   { const K = v deprecated; }
    Eat(tkSemicolon);
  end;
  ParsingClassConstCi := savedCCi; ParsingClassConstVis := savedCVis;
end;

{ Parse a variant part `case [tag:] T of c1,..: (fields); ...` into UCls
  entry `ci`, starting with CurTok on the `case` keyword. All branches are a
  union — their fields share the same base offset, and the record grows by
  the largest branch. A branch body may itself end in a nested variant part
  (`case f: T of` inside the parens — synsock's TVarSin), handled by direct
  recursion; a tagged discriminant declares its tag as an ordinary field at
  the variant offset; const case labels are skipped like any label list.
  Stops (without consuming) at the record's `end` (top level) or the
  enclosing branch's `)` (nested). Returns the field offset just past the
  variant part (base + largest branch). Scalar / fixed-array / record branch
  fields are supported. }
function FieldNameHere: Boolean;
{ CurTok starts a field declaration. Read, Write, ReadLn and WriteLn are tokens
  of their own and names like any other: `read: PByte;` of zlib's state record.
  In front of a `:` they become identifiers.
  bug-p-a-field-named-read-or-write-is-refused }
var k: Integer;
begin
  if PasSourceNow and (TokPos > 0) and IsMemberNameKind(CurTok.Kind) and (CurTok.Kind <> tkDefault) then
  begin
    k := TokPos - 1;
    while (Tokens[k + 1].Kind = tkComma) and IsMemberNameKind(Tokens[k + 2].Kind) do k := k + 2;
    if Tokens[k + 1].Kind = tkColon then
    begin
      while k >= TokPos - 1 do
      begin
        Tokens[k].Kind := tkIdent;
        k := k - 2;
      end;
      if CurTok.Kind <> tkIdent then
      begin
        CurTok.Kind := tkIdent;
        CurTok.SVal := GetTokenStr(TokPos - 1);
      end;
    end;
  end;
  Result := CurTok.Kind = tkIdent;
end;

function ParseRecordVariantPart(ci: Integer; isPackedRecord: Boolean;
  startOff: Integer; var classAlign: Integer): Integer;
var
  bitW, bitSh, bitBytes: Integer; bitZext: Boolean;
  variantBaseOff, variantMax, branchFieldOff, curOff: Integer;
  arrLen, loVal, hiVal, fRec, fSize, fAlign, nFldNames, fni: Integer;
  fStrCap: Integer;
  fSem: Integer;   { the field's ENUM identity -- see the stamp below }
  fAi: Integer;       { a NAMED array type named in a branch, else -1 }
  isArr: Boolean;
  fTk: TTypeKind;
  fldNOffs: array[0..255] of Integer;   { comma-separated field-name spans }
  fldNLens: array[0..255] of Integer;
  vFirstFld, vMaxAlign, vNewBase, vDelta, vfi: Integer;
begin
  curOff := startOff;
  vMaxAlign := 1;
  Next;   { consume 'case' }
  if (CurTok.Kind = tkIdent) and (Tokens[TokPos].Kind = tkColon) then
  begin
    { discriminant is also a real (tag) field: `case tag: T of` }
    fldNOffs[0] := Tokens[TokPos-1].SOffset; fldNLens[0] := Tokens[TokPos-1].SLen;
    Next; Next;   { tag name, ':' }
    fTk := ParseTypeKind; fRec := LastTypeRecId;
    fSize := TypeStorageSize(fTk, fRec);
    fAlign := TypeFieldAlign(fTk);
    vfi := fAlign;
    if isPackedRecord then fAlign := 1;
    curOff := AlignTo(curOff, fAlign);
    NotePlacedField(curOff, vfi);
    bitW := -1;
    if BitPackOn then bitW := PackedBitsOf(fTk, LastTypeSemId, bitZext);
    if (bitW > 0) and ((BitPackSpare > 0) or (bitW <> fSize * 8)) then
    begin
      fSize := 0;
      vfi := PlaceBitField(curOff, bitW, bitSh, bitBytes);
      AddUField(ci, fldNOffs[0], fldNLens[0], vfi, Ord(fTk), fRec);
      UFldBitWidth[UFldCount-1] := bitW;
      UFldBitShift[UFldCount-1] := bitSh;
      UFldBitBytes[UFldCount-1] := bitBytes;
      UFldBitPas[UFldCount-1] := 1 + Ord(bitZext);
    end
    else
      AddUField(ci, fldNOffs[0], fldNLens[0], curOff, Ord(fTk), fRec);
    UFldIsArray[UFldCount-1] := False; UFldArrLen[UFldCount-1] := 1;
    UFldDynDepth[UFldCount-1] := 0;
    curOff := curOff + fSize;
    if fAlign > classAlign then classAlign := fAlign;
  end
  else
    ParseTypeKind;   { discriminant type only (no field) }
  BitPackSpare := 0;   { the branches start on a byte }
  Expect(tkOf, 'of');
  if isPackedRecord then
    variantBaseOff := curOff   { packed: branches overlay right after the tag }
  else
    { THE MAXIMUM FIELD ALIGNMENT, NOT THE POINTER SIZE, and the difference is
      the whole of bug-a-xtensa-variant-record-arms-start-at-different-offsets.
      The paragraph below promises a base that "satisfies EVERY alignment" and
      TARGET_PTR_SIZE does not deliver one: on every 32-bit target whose Int64
      is 8-aligned as a MEMBER -- xtensa, arm32, riscv32 -- the pointer is 4,
      so an Int64 branch field got aligned UP to 8 while an Integer branch
      started at 4, and the two arms of one variant part began at different
      offsets. Writing through one arm and reading through the other then
      returns the wrong bytes, which is the variant record's entire purpose.
      Measured 2026-09-19: `record Tag: Integer; case Integer of 0: (A: Int64);
      1: (L, H: Integer); end` gave A@8 L@4 on those three and A@8 L@8 on
      x86-64, A@4 L@4 on i386. The ticket named xtensa; it is three targets,
      and i386 escapes only because TypeFieldAlign caps its scalars at 4.

      DERIVED FROM TypeAlign RATHER THAN SPELLED AS 8, so this site and the cap
      cannot drift apart: TypeAlign's own ladder tops out at 8 for anything
      larger than 4 bytes, so TypeAlign(tyInt64) IS the maximum a field of any
      type -- including a nested record, whose alignment is its widest member's
      -- can ever ask for. If a 16-byte type ever arrives, that ladder is where
      it lands and this follows it.

      The downward shift below then does all the real work, and it can now
      never be skipped for the wrong reason: variantBaseOff is >= vNewBase by
      construction, because vMaxAlign cannot exceed the value used here. It
      USED to be able to go negative -- vDelta = 4 - 8 on xtensa -- and the
      `if vDelta > 0` guard silently did nothing, which is why this shipped
      looking like a layout table that merely disagreed. }
    variantBaseOff := AlignTo(curOff, TypeAlign(tyInt64));
  { Laid out from a base that satisfies EVERY alignment, then shifted back down
    to the alignment the branches actually need — because that need is only
    known once they are parsed, and laying out from an under-aligned base would
    change the fields' offsets RELATIVE to each other. The shift is a multiple
    of the branch alignment, so those relative offsets survive it.

    Without the shift the variant part always began on an 8-byte boundary, and
    `record case k: Integer of 0: (i: Integer) end` measured 12 bytes where FPC
    says 8 — the tag's own 4 bytes of padding, charged twice. Values were right
    (the branches do overlay), so this is a LAYOUT divergence: SizeOf, the
    stride of an array of the record, and anything reading such a record from a
    file or a C library. bug-p-a-tagged-variant-record-is-padded-to-eight }
  vFirstFld := UFldCount;
  variantMax := 0;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkRParen) and
        (CurTok.Kind <> tkEOF) do
  begin
    { constant label list, e.g. `0, 1:` / `true:` / `AF_INET:` — skip to ':' }
    while (CurTok.Kind <> tkColon) and (CurTok.Kind <> tkEOF) do Next;
    Expect(tkColon, ':');
    Expect(tkLParen, '(');
    branchFieldOff := variantBaseOff;
    while (CurTok.Kind <> tkRParen) and (CurTok.Kind <> tkEOF) do
    begin
      if CurTok.Kind = tkCase then
      begin
        { nested variant part — grammatically the last item of the branch }
        branchFieldOff := ParseRecordVariantPart(ci, isPackedRecord,
          branchFieldOff, classAlign);
        break;
      end;
      if not FieldNameHere then Error('expected field name in variant part');
      { The third copy. Its per-field block was the same grammar again, with
        single-dimension bookkeeping and no dynamic-array arm; routing it here
        gives a branch field the fixed part's multi-dimension table and the
        fixed part's ALIGNMENT, and takes the deliberate refusal above in place
        of the accidental one. vMaxAlign is the running max this routine
        maintains; classAlign is the whole record's and can only grow, so
        folding one into the other after the call is the same answer.
        refactor-p-the-field-declaration-parser-exists-twice }
      ParseFieldDeclInto(ci, branchFieldOff, vMaxAlign, isPackedRecord, True, True,
                         0, VIS_PUBLIC);
      if vMaxAlign > classAlign then classAlign := vMaxAlign;
      { The separator is the CALLER's, in all three loops -- the shared routine
        stops after the hint directives. Dropping this line when the block was
        lifted cost a whole gate: `0: (MinValue: Int64; MaxValue: Int64)` in
        lib/rtl/typinfo.pas re-entered the loop sitting on the `;` and said
        `expected field name in variant part`. }
      Eat(tkSemicolon);
    end;
    Expect(tkRParen, ')');
    Eat(tkSemicolon);
    BitPackSpare := 0;
    if (branchFieldOff - variantBaseOff) > variantMax then
      variantMax := branchFieldOff - variantBaseOff;
  end;
  { the shift promised above; a packed record already starts right after the tag }
  if not isPackedRecord then
  begin
    vNewBase := AlignTo(curOff, vMaxAlign);
    vDelta := variantBaseOff - vNewBase;
    if vDelta > 0 then
    begin
      for vfi := vFirstFld to UFldCount - 1 do
        UFldOff_[vfi] := UFldOff_[vfi] - vDelta;
      variantBaseOff := vNewBase;
    end;
  end;
  Result := variantBaseOff + variantMax;
end;

{ Parse a record body's fields into UCls entry `ci`, from just after the
  `record` keyword through its closing `end` (consumed). Shared by named
  records (ParseTypeSection) and anonymous inline records
  (ParseTypeKind's tkRecord/tkPacked case — feature-anonymous-record-type).
  Handles comma field lists, nested fixed/dynamic array fields, and
  case/variant sections; sets UClsSize_/UClsAlign. }
procedure ParsePropIndexDecl(var cnt: Integer; var sig: Int64);
{ `[const a, b: T; c: U]` behind an indexed property's name: how many index
  parameters and, a byte each, their kinds. The names mean nothing. }
var names, k: Integer; tk: TTypeKind;
begin
  Expect(tkLBrack, '[');
  cnt := 0; sig := 0;
  while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do
  begin
    names := 1;
    while not (CurTok.Kind in [tkColon, tkRBrack, tkSemicolon, tkEOF]) do
    begin
      if CurTok.Kind = tkComma then Inc(names);
      Next;
    end;
    if CurTok.Kind = tkColon then
    begin
      Next;
      tk := ParseTypeKind;
      for k := 1 to names do
      begin
        if cnt < 8 then sig := sig or (Int64(Ord(tk)) shl (cnt * 8));
        Inc(cnt);
      end;
    end;
    if CurTok.Kind = tkSemicolon then Next;
  end;
  Expect(tkRBrack, ']');
end;

procedure ParseRecordPropertyDecl(ci: Integer);
{ `property Height: Longint read cy write cy;` inside a record. FPC's own RTL uses this —
  typshrdh.inc's TSize and TRect are records with properties — so nothing that includes them
  parses without it.

  BOTH accessor forms are supported: read/write may name a FIELD or a METHOD, and which one
  it is is decided by looking the name up, so one syntax serves both (typshrdh.inc's TSize is
  field-backed and TRect method-backed). This comment used to say the opposite -- "only the
  FIELD-BACKED form is supported ... a method-backed accessor is rejected loudly" -- while the
  code twenty lines below it already captured rMOff/rMLen and the inner comment already said
  both were in use. COMMENT AND CODE DISAGREED AND THE CODE WAS RIGHT: measured 2026-09-06, a
  record with `property Y: Integer read GetY write SetY` reads AND writes correctly through
  both accessors. The stale half was not harmless -- it told the next reader that a feature
  which exists is rejected, which is the direction that costs someone an implementation.

  INDEXED properties are supported too, and by the same registry the class path uses:
  UPropIsIndexed / UPropIsDefault are shared columns, and every lowering site already keys on
  them without caring whether the owner is a class or a record. Only the DECLARATION was
  class-only, so `property Test[Index: Integer]: Integer read GetTest; default;` failed at
  `expected ':' before '['` -- a parse error standing in for a feature that was otherwise
  complete. Of the index clause the row remembers the parameters' number and kinds
  (ParsePropIndexDecl), which choose between overloaded accessors.
  bug-p-a-record-property-cannot-be-indexed-or-default }
var
  pnOff, pnLen, pri: Integer;
  rFOff, rFLen, wFOff, wFLen: Integer;
  rMOff, rMLen, wMOff, wMLen: Integer;
  pTk: TTypeKind;
  pRec: Integer;
  rPropIsIndexed, rPropIsDefault: Boolean;
  idxCnt: Integer; idxSig: Int64;
    pathDone: Boolean; accNm: AnsiString;   { an accessor path: ParseAccessorPath }
begin
  pathDone := False;
  Next;  { consume `property` }
  if not IsMemberNameTok then Error('expected record property name');
  pnOff := Tokens[TokPos-1].SOffset;
  pnLen := Tokens[TokPos-1].SLen;
  Next;

  { The index clause, mirrored from ParsePropertyDecl including its discard. }
  rPropIsIndexed := False;
  rPropIsDefault := False;
  idxCnt := 0; idxSig := 0;
  if CurTok.Kind = tkLBrack then
  begin
    rPropIsIndexed := True;
    ParsePropIndexDecl(idxCnt, idxSig);
  end;

  Expect(tkColon, ':');
  pTk := ParseTypeKind;
  pRec := LastTypeRecId;

  rFOff := 0; rFLen := 0; rMOff := 0; rMLen := 0;
  wFOff := 0; wFLen := 0; wMOff := 0; wMLen := 0;

  { `read` / `write` are TOKENS here (tkRead / tkwrite — they double as the I/O builtins),
    not identifiers. Testing for tkIdent silently never matched. }
  while (CurTok.Kind = tkRead) or (CurTok.Kind = tkwrite) do
  begin
    { An accessor is either a FIELD (`read cy`) or a METHOD (`read getHeight`) — FPC's
      typshrdh.inc uses both, TSize field-backed and TRect method-backed. Which one it is
      is decided by looking it up, so the same syntax serves both. }
    if CurTok.Kind = tkRead then
    begin
      Next;
      if not IsMemberNameTok then Error('expected record property read accessor');
      if FindUField(ci, CurTok.SVal) >= 0 then
      begin
        rFOff := Tokens[TokPos-1].SOffset;
        rFLen := Tokens[TokPos-1].SLen;
        if Tokens[TokPos].Kind in [tkDot, tkLBrack] then
        begin
          accNm := CurTok.SVal; Next;
          ParseAccessorPath(ci, accNm, rFOff, rFLen);
          pathDone := True;
        end;
      end
      else if (FindUMeth(ci, CurTok.SVal) >= 0) or
              (FindClassVar(ci, CurTok.SVal) >= 0) then
      begin
        rMOff := Tokens[TokPos-1].SOffset;
        rMLen := Tokens[TokPos-1].SLen;
      end
      else
        Error('record property accessor is neither a field, a method nor a ' +
              'class var: ' + CurTok.SVal);
      if pathDone then pathDone := False else Next;
    end
    else
    begin
      Next;
      if not IsMemberNameTok then Error('expected record property write accessor');
      if FindUField(ci, CurTok.SVal) >= 0 then
      begin
        wFOff := Tokens[TokPos-1].SOffset;
        wFLen := Tokens[TokPos-1].SLen;
        if Tokens[TokPos].Kind in [tkDot, tkLBrack] then
        begin
          accNm := CurTok.SVal; Next;
          ParseAccessorPath(ci, accNm, wFOff, wFLen);
          pathDone := True;
        end;
      end
      else if (FindUMeth(ci, CurTok.SVal) >= 0) or
              (FindClassVar(ci, CurTok.SVal) >= 0) then
      begin
        wMOff := Tokens[TokPos-1].SOffset;
        wMLen := Tokens[TokPos-1].SLen;
      end
      else
        Error('record property accessor is neither a field, a method nor a ' +
              'class var: ' + CurTok.SVal);
      if pathDone then pathDone := False else Next;
    end;
  end;
  Eat(tkSemicolon);

  { `default;` after the semicolon -- the marker that makes `r[i]` lower through
    this property. Only the bare `default;` spelling sets it; `default <expr>`
    on a record property is a VALUE and is not accepted here, the same way the
    class path separates the two. }
  if CurTok.Kind = tkDefault then
  begin
    Next;
    if CurTok.Kind <> tkSemicolon then
      Error('a record property''s `default` takes no value -- write `default;`');
    rPropIsDefault := True;
    Eat(tkSemicolon);
  end;

  pri := AddUProperty(ci, pnOff, pnLen, Ord(pTk), pRec);
  UPropReadFOff[pri] := rFOff;  UPropReadFLen[pri] := rFLen;
  UPropReadMOff[pri] := rMOff;  UPropReadMLen[pri] := rMLen;
  UPropWriteFOff[pri] := wFOff; UPropWriteFLen[pri] := wFLen;
  UPropWriteMOff[pri] := wMOff; UPropWriteMLen[pri] := wMLen;
  UPropIsIndexed[pri] := rPropIsIndexed;
  UPropIdxCnt[pri] := idxCnt; UPropIdxSig[pri] := idxSig;
  UPropIsDefault[pri] := rPropIsDefault;
  UPropPub[pri] := 0;
end;

function ParamNamedArrayType(var tk: TTypeKind; var dynDepth: Integer): Boolean;
{ CurTok may be a TYPE NAME naming an array type (`TDyn = array of Integer`,
  `TFix = array[0..2] of Integer`). Consume it and answer with the ELEMENT kind,
  the pointee, and the dynamic depth; the caller sets its own IsArray flag.

  THE FOUR PARAMETER PARSERS KNEW ONLY THE LITERAL `array of` SPELLING. A named
  array type reached `ParseTypeKind`, which collapses it to a scalar, so the row
  recorded IsArray = False and the element kind as the parameter's OWN kind:

    type TDyn = array of Integer;
    TBase = class procedure Dy(a: TDyn); virtual; abstract; end;
    b.Dy(d);   -> no overload of Dy matches these arguments

  ParseSubroutine has had this arm since the named-fixed-array work and the
  three method parsers never grew it. THAT ASYMMETRY IS WHY IT LOOKED LIKE AN
  INTERFACE BUG: a class or record method is declared here and then declared
  AGAIN by its implementation header, which goes through ParseSubroutine and
  overwrites the row -- so the wrong row exists for every method and is repaired
  for every method that has a body in the same unit. An INTERFACE method has no
  implementation header, and neither does `virtual; abstract`, and those are the
  two spellings where it survives to the call site.

  WHAT THIS DOES NOT FIX, stated because a half-filled row is the defect the
  durable-param-row note in pasparser_proc.inc is about: ParseSubroutine's arm
  also records the FIXED length and low bound, the N-D dimensions, and the
  element-row geometry, and the three method parsers have no channels for those.
  A named FIXED array parameter of an abstract or interface method therefore
  still carries the open-array `ArrLen := 1000` placeholder, which is wrong for
  a whole-array assignment inside the callee and right for reading, indexing and
  High(). Adding those channels is the rest of the job.
  bug-p-an-interface-dispatched-call-passing-a-named-dynamic-array-segfaults }
var pnAi: Integer;
begin
  Result := False;
  dynDepth := 0;
  if CurTok.Kind <> tkIdent then Exit;
  pnAi := FindArrayType(CurTok.SVal);
  if pnAi < 0 then Exit;
  tk := IntToTypeKind(ArrTypeElemTk[pnAi]);
  LastTypeRecId := ArrTypeElemRec[pnAi];
  LoadPointeeFromArrType(pnAi);
  { below zero: a FIXED array type, minus its row plus one }
  if ArrTypeIsDyn[pnAi] then dynDepth := ArrTypeDynDepth[pnAi] else dynDepth := -1 - pnAi;
  Next;                      { consume the type name }
  Result := True;
end;

function StaticDirectiveAheadInMethodHeader(atDirectives: Boolean): Boolean;
{ Does the method header at CurTok carry the `static` DIRECTIVE?

  Two entry points, because the two declaration parsers are at different places
  when they need the answer. `atDirectives = False`: CurTok is the token straight
  after the method NAME -- `(`, `:` or `;` -- so this skips the parameter list by
  paren depth, then the return type, and reads the directive run after the
  header's `;`. `atDirectives = True`: CurTok is already the first directive
  (the class member loop has eaten the `;` by then).

  It is a LOOKAHEAD and not a flag set while parsing because both declaration
  parsers build Self at index 0 BEFORE they reach the directives: the record one
  writes `pn[0] := 'Self'` immediately after the name, and the class member loop
  registers the proc row roughly seventy lines before the directive loop runs.
  Learning about `static` afterwards would mean shifting every one of ~30
  per-param columns back down and re-registering -- which is the shape that has
  already produced two bugs in this file by forgetting a column.

  Only the KNOWN directive names continue the run. Stopping on anything else is
  what keeps a following FIELD from being scanned: a record body is
  `name: type;`, so the `:` ends it. }
var i, depth, guard: Integer;
    r, inDirs, isDir: Boolean;
    ds: string;
begin
  r := False; inDirs := False; depth := 0; guard := 0; i := TokPos;
  if atDirectives then
  begin
    inDirs := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'static') then r := True;
  end
  else if CurTok.Kind = tkLParen then depth := 1
  else if CurTok.Kind = tkSemicolon then inDirs := True;
  while (not r) and (i < TokCount) and (guard < 512) do
  begin
    guard := guard + 1;
    if inDirs then
    begin
      if (Tokens[i].Kind = tkSemicolon) or (Tokens[i].Kind = tkOverload) then
        i := i + 1
      else if Tokens[i].Kind = tkIdent then
      begin
        ds := GetTokenStr(i);
        if CaseEqual(ds, 'static') then r := True
        else
        begin
          isDir := CaseEqual(ds, 'virtual') or CaseEqual(ds, 'override') or
                   CaseEqual(ds, 'abstract') or CaseEqual(ds, 'dynamic') or
                   CaseEqual(ds, 'inline') or CaseEqual(ds, 'reintroduce') or
                   CaseEqual(ds, 'final') or CaseEqual(ds, 'deprecated') or
                   CaseEqual(ds, 'platform') or CaseEqual(ds, 'experimental') or
                   CaseEqual(ds, 'overload') or CaseEqual(ds, 'cdecl') or
                   CaseEqual(ds, 'stdcall') or CaseEqual(ds, 'register') or
                   CaseEqual(ds, 'safecall') or CaseEqual(ds, 'pascal') or
                   CaseEqual(ds, 'varargs') or CaseEqual(ds, 'noreturn');
          if isDir then i := i + 1 else i := TokCount;
        end;
      end
      else i := TokCount;   { not a directive -- the header is over }
    end
    else
    begin
      if Tokens[i].Kind = tkLParen then depth := depth + 1
      else if Tokens[i].Kind = tkRParen then depth := depth - 1
      else if (Tokens[i].Kind = tkSemicolon) and (depth <= 0) then inDirs := True;
      i := i + 1;
    end;
  end;
  StaticDirectiveAheadInMethodHeader := r;
end;

function ParseArrayOfConstElem(var tk: TTypeKind): Boolean; forward;
function ParseOpenArrayElem: TTypeKind; forward;
procedure NoteOpenElem(param: Integer); forward;
procedure ApplyOpenElems(proc, start, shift: Integer); forward;

procedure ParseRecordMethodDecl(ci: Integer; isObjectType: Boolean; vis: Integer);
{ A method SIGNATURE inside an advanced record ({$modeswitch advancedrecords} in FPC; its
  own RTL leans on it — TPoint/TSize/TRect are all advanced records).

  A record method is an ordinary method whose implicit Self is the RECORD, passed BY
  REFERENCE. There is no VMT: records have no inheritance, so every call is static, which
  makes this far smaller than the class-method path. The IMPLEMENTATION side is the shared
  ParseSubroutine — FindUClass already finds record rows, and its Self injection is now
  record-aware.

  Registers the proc as `TRec.Method` with Self at param 0 and adds a UMeth entry, which is
  what makes `r.Method(...)` resolve through the ordinary member-call path. }
var
  isFunc, byref, sawConst, isCtor: Boolean;
  rmSelfClassRef: Boolean;   { a plain record's `class` method: Self is the bare class-reference DUMMY -- see the arm below }
  mname, recNm, fullNm: AnsiString;
  mnOff, mnLen, mpi, i, nP, startIdx, k, openStart: Integer;
  retPtrDepth, retPtrBaseTk, retPtrBaseRec: Integer;   { ...and the depth + ultimate base beside it: feature-a-typeref-migrate-consumers }
  retStrElemTk: Integer;   { managed-string RETURN: element width ord, 0 = not one }
  retStrCap: Integer;      { frozen-string RETURN: declared capacity N, 0 = none }
  retPtrElemTk, retPtrElemRec, retPtrAlias: Integer;   { A pointer RETURN type's element kind, captured at the declaration exactly like
    mRetRecId above it. Without it a DECL-only PChar method — abstract, or an
    interface method, the two shapes whose call resolves to the DECL's procIdx and
    never to an implementation's — leaves ProcRetPtrElemTk = tyUnknown, IsNodePChar
    answers False, and `AnsiString(ref.GetP())` lowers as a raw pointer cast:
    an EMPTY string where FPC gives the text. Silent wrong value, no diagnostic.
    refactor-centralize-managed-string-pchar-conversion }
  retPtrStrElemTk: Integer;   { ...and that pointee's element width when it is a managed string }
  { ...and the rest of ParseFuncReturnTypeShape's answer }
  retIsDynArr: Boolean; retElemTk: TTypeKind;
  retDynDepth, retElemRec, retFixedArrBytes, retArrAi, retSem, retSetEnumId, retSetElemTk, retRecId, retProcSig: Integer;
  pn: array[0..MAX_PROC_PARAMS-1] of AnsiString;
  pt: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  ptRec: array[0..MAX_PROC_PARAMS-1] of Integer;
  pRef: array[0..MAX_PROC_PARAMS-1] of Boolean;
  rmHasDef, rmStrDef, rmArr: array[0..MAX_PROC_PARAMS-1] of Boolean;
  rmConst: array[0..MAX_PROC_PARAMS-1] of Boolean;   { `const` per parameter -- see the note at the row-write below }
  rmDyn: Integer;   { ParamNamedArrayType's dynamic depth -- see the note there }
  rmDynA: array[0..MAX_PROC_PARAMS-1] of Integer;   { ...per parameter. A `var a: TDyn` needs the by-ref HANDLE ABI and reads as an open array without it -- measured: it segfaulted. }
  rmFloatDef, rmSetDef: array[0..MAX_PROC_PARAMS-1] of Boolean;
  rmIsArr: Boolean;
  rmValDef: array[0..MAX_PROC_PARAMS-1] of Int64;
  rmSOffDef, rmSLenDef: array[0..MAX_PROC_PARAMS-1] of Integer;
  rmDefVal: Int64;
  rmDefSOff, rmDefSLen: Integer;
  rmDefIsStr, rmDefIsFloat, rmDefIsSet: Boolean;
  curTk, retTk: TTypeKind;
  rmSawStatic: Boolean;
  rmNoSelf: Boolean;
  rmEnumRole: Integer;   { `enumerator MoveNext` on this record method: 1, 2 or 0 }
  rmClassCtorDtor: Boolean;   { `class constructor`/`class destructor` in a record -- inherently static, see the check below }
  rmMandatory: Integer;
  hlpAi: Integer;   { the helper target's ArrType row, when it has one }
  rmSig: Integer; rmSigA, rmPtrE, rmPtrR: array[0..MAX_PROC_PARAMS-1] of Integer;   { ParamSigAlias / ParamPtrElemOf per parameter }
begin
  for i := 0 to MAX_PROC_PARAMS - 1 do begin rmSigA[i] := -1; rmPtrE[i] := Ord(tyUnknown); rmPtrR[i] := REC_NONE; end;
  for k := 0 to MAX_PROC_PARAMS - 1 do
  begin
    rmHasDef[k] := False; rmStrDef[k] := False; rmArr[k] := False; rmDynA[k] := 0;
    rmConst[k] := False;
    rmFloatDef[k] := False; rmSetDef[k] := False;
    rmValDef[k] := 0; rmSOffDef[k] := 0; rmSLenDef[k] := 0;
  end;
  rmDefVal := 0; rmDefSOff := 0; rmDefSLen := 0;
  rmDefIsStr := False; rmDefIsFloat := False; rmDefIsSet := False;
  { A record CONSTRUCTOR fills a fresh receiver rather than returning anything, so it
    registers exactly like a procedure whose Self is the record. Only the CALL differs. }
  { `class constructor` is NOT an instance constructor: it takes no receiver and
    allocates nothing. RecordMethodClassPrefix is True here only for a `class X`
    spelling, so the pair identifies it exactly -- no second flag needed. }
  rmClassCtorDtor := RecordMethodClassPrefix and (CurTok.Kind = tkIdent) and
                     (CaseEqual(CurTok.SVal, 'constructor') or
                      CaseEqual(CurTok.SVal, 'destructor'));
  isCtor := (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'constructor')
            and not RecordMethodClassPrefix;
  if isCtor then isFunc := False
  else isFunc := CurTok.Kind = tkFunction;
  Next;
  if not IsMethodNameTok then Error('expected record method name');
  mname := GetTokenStr(TokPos - 1);   { keyword-token names carry no SVal }
  mnOff := Tokens[TokPos-1].SOffset;
  mnLen := Tokens[TokPos-1].SLen;
  Next;

  { THE `static` DIRECTIVE MEANS NO SELF AT ALL, and it is spelled on nearly
    every one of rtl-generics' record class functions. Read here, from a
    lookahead, because param 0 is written before the directives are parsed.
    RecordMethodClassPrefix on its own is NOT this question -- it says "class
    method", and a record's class method without `static` keeps the dummy Self
    both sides already agree on.
    bug-p-a-static-class-functions-address-carries-a-hidden-self }
  if DelphiMode then NoteDeclHeader(GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]) + '.' + mname);
  rmNoSelf := rmClassCtorDtor or StaticDirectiveAheadInMethodHeader(False);

  { Self at param 0: the record, by reference. For a TYPE HELPER, Self is a
    reference to the TARGET type instead (s.ToLower reads Self as the string). }
  nP := 1;
  pn[0] := 'Self';
  rmSelfClassRef := False;
  openStart := OpenElemTop;
  if rmNoSelf then nP := 0 else
  if RecordMethodClassPrefix and (UClsHelperTk[ci] = Ord(tyClass)) then
  begin
    { A CLASS HELPER'S `class function`: Self is the METACLASS, exactly as it is
      for an ordinary class method (pasparser_proc.inc's `class method: Self is
      the metaclass -- a class reference` arm), and NOT the target instance.
      That distinction is the whole of "layer 3" in this ticket: with Self typed
      as a TA instance, the call site's class reference is read as an object and
      `Self.ClassName` fetches the VMT word from inside the RTTI blob. It did
      not error -- it segfaulted, which is the same failure the ticket recorded
      as Runtime error 216 and the reason it was parked as a design question.
      It is not one: Delphi passes the class reference the call was spelled on,
      and both sides of this compiler already know how to carry that.
      The impl side forks identically -- they must agree or the impl never
      binds, which is the b321 lesson this file already records twice.
      bug-p-a-class-helpers-class-method-is-refused-by-the-record-metaclass-rule }
    pt[0] := tyPointer;
    ptRec[0] := REC_NONE;
    pRef[0] := False;
  end
  else if UClsHelperTk[ci] >= 0 then
  begin
    pt[0] := IntToTypeKind(UClsHelperTk[ci]);
    ptRec[0] := UClsHelperRec[ci];
    { A helper whose target is a named ARRAY type. UClsHelperTk cannot say so --
      there is no tyArray in TTypeKind -- so it holds ParseTypeKind's unknown-name
      default and Self read as an Integer, whatever the element type and whether
      the array was dynamic or fixed. The ArrType row is the only place the shape
      exists, so Self is typed from it: the ELEMENT kind plus the array flags, which
      is exactly how an ordinary array PARAMETER is carried. The impl side forks
      identically and must -- they agree or the impl never binds (the b321 lesson). }
    if UClsHelperArrAi[ci] > 0 then
    begin
      hlpAi := UClsHelperArrAi[ci] - 1;
      pt[0] := IntToTypeKind(ArrTypeElemTk[hlpAi]);
      ptRec[0] := ArrTypeElemRec[hlpAi];
      rmArr[0] := True;
      if ArrTypeIsDyn[hlpAi] then rmDynA[0] := ArrTypeDynDepth[hlpAi];
    end;
    { a `class function ...; static;` helper method takes Self BY VALUE (the
      body may not use Self, per FPC static rules) so a TYPE-NAME call site
      (TU32Helper.GetSignMask) can pass a dummy literal.

      A CLASS helper's Self is by value too, whatever the prefix: a class
      instance is already a pointer, so by-ref would hand the method the
      address OF the reference. The impl side forks on the same question. }
    pRef[0] := (not RecordMethodClassPrefix) and (pt[0] <> tyClass);
  end
  else if RecordMethodClassPrefix then
  begin
    { A plain RECORD's `class` method -- which is STATIC by construction here,
      UMthIsStatic below is set from this same flag. Self is a DUMMY the body may
      not use, and it is registered exactly as the IMPLEMENTATION side registers
      it: the bare class-reference shape, tyPointer / REC_NONE / by value with
      PtrElemTk = tyClass (pasparser_proc.inc's `class method: Self is the
      metaclass` arm, which fires for every static method and has no record
      fork).

      A record has no metaclass and neither side pretends the value means
      anything. What matters is that the two AGREE, and they did not: this arm
      did not exist, so the declaration registered Self as tyRecord BY REFERENCE
      against the impl's tyPointer, FindProcOverloadRec could not match them, and
      the implementation minted a SECOND proc row instead of filling this one.
      Invisible while every caller is parsed AFTER the implementation -- it binds
      to the row that has the body and the bodyless one is never called. A
      SPECIALIZED body is materialised early, before a later implementation is
      parsed, so it binds to THIS row and gets `unresolved forward: TInst.Mk` out
      of ApplyCallFixups at link time, naming the appended builtin unit and not
      the call. That is the rtl-generics `uses Generics.Defaults` wall.

      Making the IMPL side adopt the record-by-reference shape is the other way
      to make the two agree and it is the wrong one -- measured: the row binds,
      and every such call then segfaults, because a static call site has no
      instance to pass.
      bug-p-a-records-static-class-function-has-no-body-when-the-call-is-in-a-specialized-body }
    pt[0] := tyPointer;
    ptRec[0] := REC_NONE;
    pRef[0] := False;
    rmSelfClassRef := True;
  end
  else
  begin
    pt[0] := tyRecord;
    ptRec[0] := REC_UCLASS_BASE + ci;
    pRef[0] := True;
  end;

  if CurTok.Kind = tkLParen then
  begin
    Next;
    while CurTok.Kind <> tkRParen do
    begin
      byref := False; sawConst := False;
      if (CurTok.Kind = tkVar) or
         ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'out')) then
      begin byref := True; Next; end
      else if IsConstParamTok then begin sawConst := True; Next; end;

      startIdx := nP;
      rmSig := -1;
      while IsDeclNameTok do
      begin
        CheckParamCap(nP);
        pn[nP] := CurTok.SVal; Inc(nP); Next;
        if not Eat(tkComma) then break;
      end;
      Expect(tkColon, ':');
      { open-array param: `const Points: array of TPoint` (typshrdh.inc's TRect.Union) }
      rmIsArr := False;
      rmDyn := 0;
      if CurTok.Kind = tkArray then
      begin
        { open-array param `const Points: array of TPoint` (typshrdh.inc's
          TRect.Union) — same shape as the class/interface method paths: the
          IsArray flag is all the CALLER needs (pxx open arrays carry their
          length INLINE at data-8; the shared arg builder adapts static
          arrays). The old segfault predated the unified call-arg path (b287);
          b334 pins call + High() + indexing. }
        Next;
        Expect(tkOf, 'of');
        rmIsArr := True;
        curTk := ParseOpenArrayElem;
        for k := startIdx to nP - 1 do NoteOpenElem(k);
        rmSig := -1;
      end
      { ...and the NAMED array type, which this parser did not know about at all
        -- see ParamNamedArrayType above. }
      else if ParamNamedArrayType(curTk, rmDyn) then
      begin
        rmIsArr := True;
        rmSig := -1;
      end
      else
      begin
        curTk := ParseTypeKind;
        rmSig := ParamSigAlias(curTk, False);
      end;
      for k := startIdx to nP - 1 do
      begin
        pt[k] := curTk;
        ptRec[k] := LastTypeRecId;
        rmSigA[k] := rmSig;
        if curTk = tyPointer then rmPtrE[k] := ParamPtrElemOf(curTk);
        rmPtrR[k] := ParamPtrRecOf(curTk);
        rmArr[k] := rmIsArr;
        rmDynA[k] := rmDyn;
        { a const record/variant param goes by reference, as everywhere else }
        pRef[k] := byref or (sawConst and not rmIsArr and ((curTk = tyRecord) or (curTk = tyVariant)));
        rmConst[k] := sawConst;
      end;
      { default value: `Normalize: Boolean = False` (typshrdh.inc's TRect.Contains).
        Every shape, via the one shared parser — this site used to know only two
        of them. }
      if CurTok.Kind = tkEq then
      begin
        Next;
        ParseParamDefaultValue(curTk, Ord(LastTypePointerElemTk), rmIsArr and (rmDyn <= 0), rmDefVal, rmDefIsStr, rmDefIsFloat, rmDefIsSet,
                               rmDefSOff, rmDefSLen);
        for k := startIdx to nP - 1 do
        begin
          rmHasDef[k] := True;
          rmValDef[k] := rmDefVal;
          rmStrDef[k] := rmDefIsStr;
          rmFloatDef[k] := rmDefIsFloat;
          rmSetDef[k] := rmDefIsSet;
          rmSOffDef[k] := rmDefSOff;
          rmSLenDef[k] := rmDefSLen;
        end;
      end;
      if not Eat(tkSemicolon) then break;
    end;
    Expect(tkRParen, ')');
  end;

  retTk := tyInteger;
  LastTypeRecId := REC_NONE;
  retPtrElemTk := Ord(tyUnknown);
  retPtrAlias := -1;
  retPtrStrElemTk := 0;
  retPtrElemRec := REC_NONE;
  retStrElemTk := 0;
  retStrCap := 0;
  retPtrDepth := 0; retPtrBaseTk := Ord(tyUnknown); retPtrBaseRec := REC_NONE;
  retIsDynArr := False; retElemTk := tyUnknown; retDynDepth := 0; retElemRec := REC_NONE;
  retFixedArrBytes := 0; retArrAi := -1; retSem := SEM_NONE; retSetEnumId := -1; retSetElemTk := 0;
  retRecId := REC_NONE; retProcSig := -1;
  if isFunc then
  begin
    Expect(tkColon, ':');
    { the shared parse: a method called above its own body has only this row, and
      without the result's record the caller's temporary was never cleared
      bug-p-a-record-method-called-before-its-body-releases-stack-garbage }
    ParseFuncReturnTypeShape(retTk, retIsDynArr, retDynDepth, retElemTk,
                             retElemRec, retFixedArrBytes, retArrAi,
                             retSem, retSetEnumId, retSetElemTk, retStrElemTk, retStrCap,
                             retRecId, retProcSig,
                             retPtrElemTk, retPtrStrElemTk, retPtrElemRec,
                             retPtrDepth, retPtrBaseTk, retPtrBaseRec, retPtrAlias);
  end;
  Eat(tkSemicolon);

  { parse-and-ignore directives: records have no VMT, so none of the dispatch ones mean
    anything here. `static` is the exception — it is REQUIRED on a record's class method
    (below), so its presence has to be observed rather than skipped. }
  rmSawStatic := False;
  while (CurTok.Kind = tkOverload) or IsCallConvDirectiveTok or
        IsInertRoutineDirectiveTok or
        ((CurTok.Kind = tkIdent) and
         (CaseEqual(CurTok.SVal, 'inline') or CaseEqual(CurTok.SVal, 'static') or
          CaseEqual(CurTok.SVal, 'deprecated'))) do
  begin
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'static') then rmSawStatic := True;
    Next;
    Eat(tkSemicolon);
  end;

  { OLD-STYLE OBJECT, the other refused half. `virtual`/`dynamic`/`override`/`abstract`
    are not in the loop above because a record has no VMT to dispatch through, so on a
    record they fall out here and are then misread as the next field -- a confusing
    error for a construct nobody writes. On an `object` somebody DOES write them, and
    the confusing error is the failure mode this ticket exists to prevent: say what is
    refused and why. Only the object arm is checked; the record arm's behaviour is
    unchanged, and improving it is a separate ticket.
    bug-p-object-value-types-standard-meaning }
  if isObjectType and (CurTok.Kind = tkIdent) and
     (CaseEqual(CurTok.SVal, 'virtual') or CaseEqual(CurTok.SVal, 'dynamic') or
      CaseEqual(CurTok.SVal, 'override') or CaseEqual(CurTok.SVal, 'abstract')) then
    Error('an object type cannot have a ' + CurTok.SVal +
          ' method -- pxx lowers `object` as a value type with no VMT ' +
          '(bug-p-object-value-types-standard-meaning); use a class for dynamic dispatch');

  { A record's `class procedure` / `class function` must be `static` (terecs5). A
    non-static class method dispatches on the runtime metaclass, and a record has none —
    no VMT, no class reference. FPC rejects it; pxx used to consume `class` and treat the
    method as an ordinary one, so the declaration compiled and meant something else. }
  { …and the rule is about the TARGET, not about which parser is running. A
    `class helper for TA` is parsed by ParseRecordMethodDecl too -- helpers live
    in the UCls tables with UClsIsRecord set -- and its target IS a class, which
    HAS a metaclass, so a non-static `class function` in one is legal and fpc
    compiles it. Refusing it here told the reader their class helper was a
    record, and the workaround (adding `static`) makes it compile, which is how
    the wrong message survives: it looks like advice.
    UClsHelperTk[ci] carries the extended type's kind and is set before this
    runs, so `record helper` and `type helper for LongInt` stay refused exactly
    as terecs5 requires -- neither of those targets has a metaclass either.
    bug-p-a-class-helpers-class-method-is-refused-by-the-record-metaclass-rule }
  { ...but a `class constructor`/`class destructor` IS static by construction --
    it has no receiver and is never called through one -- and Delphi does not
    spell `static` on it. terecs_u1.pp is the corpus case and it does not.
    Demanding the keyword here refused the exact source this rule was written to
    keep compiling. }
  if RecordMethodClassPrefix and not rmSawStatic and not rmClassCtorDtor and
     (UClsHelperTk[ci] <> Ord(tyClass)) then
    Error('a class method of a record must be declared static');

  { A record CONSTRUCTOR needs at least one MANDATORY parameter (terecs17 / terecs17a).
    A record always exists — it is a value, not an allocation — so a parameterless ctor
    would be indistinguishable from the record's own default state and would collide with
    the implicit initialisation. FPC rejects both the no-parameter form and the form whose
    only parameter has a DEFAULT, since that one is still callable with none: terecs17a's
    `constructor Create(I: integer = 0)` is the same hole spelled differently. }
  { ...AND IT IS A RECORD RULE, NOT A CONSTRUCTOR RULE -- `isObjectType` excludes
    the old-style object, 2026-09-17. The reason above is the whole discriminator:
    the collision is with the IMPLICIT INITIALISATION of a value produced by
    `TR.Create(...)` as an EXPRESSION, which is the Delphi record spelling. An
    old-style object's constructor is called on an ALREADY EXISTING instance as a
    STATEMENT -- `v.init;` -- so there is no default state to be indistinguishable
    from and nothing to collide with, and fpc accepts the parameterless form
    accordingly. FPC's own versioncmp.pas:35 declares `constructor invalidate;`
    with no parameters at all, so this rule applied to objects would refuse the
    corpus source that motivated accepting them.
    feature-p-legacy-value-object-types }
  if isCtor and not isObjectType then
  begin
    rmMandatory := 0;
    for k := 1 to nP - 1 do    { param 0 is the implicit Self — not a user parameter }
      if not rmHasDef[k] then rmMandatory := rmMandatory + 1;
    if rmMandatory = 0 then
      Error('a record constructor must have at least one parameter without a default value');
  end;

  { AN OLD-STYLE OBJECT'S CONSTRUCTOR RETURNS A BOOLEAN: `ok := o.Init(4)` and
    `if o.Init(7) then` are FPC, True unless the body ran `Fail`. Registered as
    a procedure it compiled and returned whatever the result register held --
    measured FALSE where fpc prints TRUE, a silent wrong answer. A record (Delphi)
    constructor stays a procedure; that is what tells the two apart later
    (CurProcIsObjectCtor). feature-p-legacy-value-object-types }
  if isCtor and isObjectType then
  begin
    isFunc := True;
    retTk := tyBoolean;
  end;

  recNm := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]);
  fullNm := recNm + '.' + mname;

  mpi := RegisterProc(fullNm, isFunc, retTk, nP, pn, pt);
  ApplyOpenElems(mpi, openStart, 0);
  ProcNoSelf[mpi] := rmNoSelf;
  Procs[mpi].BodyAddr := -1;
  if isFunc and (retTk = tyAnsiString) then
    ProcRetStrElemTk[mpi] := retStrElemTk;
  if isFunc then
  begin
    ProcRetStrCap[mpi] := retStrCap;
    if (retTk = tyClass) or (retTk = tyRecord) then ProcRetRecId[mpi] := retRecId;
    if SemKindMatches(retTk, retSem) then ProcRetSemId[mpi] := retSem;
    ProcRetIsDynArray[mpi] := retIsDynArr;
    ProcRetDynDepth[mpi] := retDynDepth;
    ProcRetFixedArrBytes[mpi] := retFixedArrBytes;
    ProcRetArrAi[mpi] := retArrAi;
    ProcRetElemTk[mpi] := retElemTk;
    ProcRetElemRec[mpi] := retElemRec;
    ProcRetSetEnumId[mpi] := retSetEnumId;
    ProcRetSetElemTk[mpi] := retSetElemTk;
    ProcRetProcSig[mpi] := retProcSig;
  end;
  if isFunc and (retTk = tyPointer) then
  begin
    ProcRetPtrElemTk[mpi] := retPtrElemTk;
    ProcRetPtrAlias[mpi] := retPtrAlias;
    ProcRetPtrElemStrTk[mpi] := retPtrStrElemTk;
    ProcRetPtrElemRec[mpi] := retPtrElemRec;
    ProcRetPtrDepth[mpi] := retPtrDepth;
    ProcRetPtrBaseTk[mpi] := retPtrBaseTk;
    ProcRetPtrBaseRec[mpi] := retPtrBaseRec;
  end;
  for i := 0 to nP - 1 do
  begin
    Procs[mpi].Params[i].IsRef := pRef[i] or ParamGoesByAddress(pt[i], ptRec[i], rmArr[i]);
    if i < MAX_PROC_PARAMS then ProcParamFixedArr[mpi * MAX_PROC_PARAMS + i] := rmArr[i] and (rmDynA[i] < 0);
    if (i < MAX_PROC_PARAMS) and rmArr[i] and (rmDynA[i] < 0) then ProcParamArrAi[mpi * MAX_PROC_PARAMS + i] := -rmDynA[i];
    Procs[mpi].Params[i].IsArray := rmArr[i];
    { ...and ProcParamExplicitByRef, the column that tells a genuine source-level
      `var`/`out`/`const` from a parameter the >8-byte record ABI promoted to
      by-ref on its own. NONE of the four parameter parsers in this file wrote
      it; only ParseSubroutine did. A method is declared TWICE -- class body plus
      implementation header -- and the header goes through ParseSubroutine, so
      the row was repaired for every method with a body and stayed False for the
      three declarations that have no implementation header: an interface
      method, a `virtual; abstract` method, and a procedural TYPE.
      MEASURED 2026-09-06: `procedure Bump(var r: TBig)` with a 24-byte record,
      one file, six receivers -- pxx 301/401/1/1/501/1 against fpc
      301/401/101/201/501/401. ir.inc's by-ref arm reads the False and takes the
      private-copy path meant for an ABI-promoted by-value param, so THE
      CALLEE'S WRITE GOES TO A TEMP AND THE CALLER'S RECORD IS NEVER TOUCHED.
      No crash, no diagnostic, a plausible value.
      ProcParamIsConst goes with it and is not optional: symtab.inc's
      ByRefArgNeedsLvalue asks `ExplicitByRef and not IsConst`, so writing one
      without the other turns a `const` record parameter -- which carries
      by-ref for exactly the ABI reason above -- into one that refuses a
      non-lvalue argument.
      bug-p-a-var-record-parameters-write-back-is-dropped-for-every-declaration-that-has-no-implementation-header }
    if i < MAX_PROC_PARAMS then
    begin
      ProcParamExplicitByRef[mpi * MAX_PROC_PARAMS + i] := pRef[i];
      ProcParamIsConst[mpi * MAX_PROC_PARAMS + i] := rmConst[i];
    end;
    if (i < MAX_PROC_PARAMS) and (rmDynA[i] > 0) then
      ProcParamDynDepth[mpi * MAX_PROC_PARAMS + i] := rmDynA[i];
    if (pt[i] = tyRecord) or (pt[i] = tyClass) then
      ProcParamRecId[mpi * MAX_PROC_PARAMS + i] := ptRec[i];
    if i < MAX_PROC_PARAMS then
    begin
      SetParamSigAlias(mpi, i, rmSigA[i]);
      ProcParamPtrElemTk[mpi * MAX_PROC_PARAMS + i] := rmPtrE[i];
      ProcParamPtrElemRec[mpi * MAX_PROC_PARAMS + i] := rmPtrR[i];
    end;
    { the bare class-reference Self of a record `class` method: PtrElemTk is
      part of the signature FindProcOverloadRec compares, so the impl's
      `ptypesPtrElemTk[0] := tyClass` has to be met here or the two rows still
      do not match. See the Self arm above. }
    if (i = 0) and rmSelfClassRef and (i < MAX_PROC_PARAMS) then
      ProcParamPtrElemTk[mpi * MAX_PROC_PARAMS + i] := Ord(tyClass);
    if rmHasDef[i] then
    begin
      ProcParamHasDefault[mpi * MAX_PROC_PARAMS + i] := True;
      ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + i] := rmValDef[i];
      ProcParamDefaultIsStr[mpi * MAX_PROC_PARAMS + i] := rmStrDef[i];
      ProcParamDefaultIsFloat[mpi * MAX_PROC_PARAMS + i] := rmFloatDef[i];
      ProcParamDefaultIsSet[mpi * MAX_PROC_PARAMS + i] := rmSetDef[i];
      ProcParamDefaultSOff[mpi * MAX_PROC_PARAMS + i] := rmSOffDef[i];
      ProcParamDefaultSLen[mpi * MAX_PROC_PARAMS + i] := rmSLenDef[i];
    end;
  end;

  MarkCdeclMethod(mpi, CdeclTokBehindHeader, -1);
  AddUMeth(ci, mnOff, mnLen, mpi);
  { `enumerator MoveNext;` -- THE THIRD ARM. A record parses its methods here and
    not in the class member loop, so wiring the class arm alone left
    `function Step: Boolean; enumerator MoveNext;` failing on a RECORD with
    `expected ':' before MoveNext` while the identical class compiled. Found by
    writing the fixture rather than by reading: three declaration parsers is one
    more than anybody remembers. }
  rmEnumRole := EatEnumeratorMemberDirective;
  if rmEnumRole = 1 then UClsEnumMoveNextM[ci] := UMthCount - 1
  else if rmEnumRole = 2 then
    Error('enumerator Current: expected on a property, not a method');
  UMthIsStatic[UMthCount - 1] := RecordMethodClassPrefix;
  UMthNoSelf[UMthCount - 1] := rmNoSelf;
  UMthIsCtor[UMthCount - 1] := isCtor;
  UMthVirSlot[UMthCount - 1] := -1;   { no VMT — records have no inheritance }
  UMthPub[UMthCount - 1] := 0;
  { A record method's visibility, from the section marker ParseRecordFields is
    now tracking. Was never stamped, so it read as VIS_PUBLIC (=0) and
    EnforceMethVis returned without checking. }
  UMthVis[UMthCount - 1] := vis;
end;

procedure ParseClassVarSection(ci: Integer);
{ `class var x[, y]: T;` -- ONE shared global slot per type, not per instance,
  addressed as TType.x (or obj.x). Registered in the ClassVar table keyed by
  `ci`; the storage is an anonymous global, allocated through the same
  ParseDeclTypeDesc + AllocFromDeclTypeDesc path a `var` section uses, so a
  class var takes every type a global can.

  ONE COPY, TWO CALLERS -- the class/object body in ParseTypeSection and the
  RECORD body in ParseRecordFields. It was the class body's only, and the record
  body carried a flat refusal whose comment said pxx had "no shared-storage
  model for record class vars". That was not a limitation of the storage: the
  registry is keyed by a type index a record already has, and the allocation
  never looked at whether the owner was a class. The comment described the
  absence of a caller, and read as the absence of a mechanism.

  Enters with CurTok on `var`, the `class` ALREADY CONSUMED by the caller.
  It used to eat both, but the class body's `class` is now eaten by the shared
  opener there (one lookahead point for every `class X` member), so the callee
  can no longer assume the keyword is still in front of it. The record body,
  which has no such opener yet, consumes it at the call site. }
var
  nFldNames, fni, i, cvAlias: Integer;
  cvNOffs: array[0..255] of Integer;
  cvNLens: array[0..255] of Integer;
  isTls: Boolean;
begin
  { `class threadvar` enters here too: the same one-slot-per-type member, with
    its slot in the per-thread area instead of the data segment. FPC accepts it
    (tclass16, terecs20) and refuses the PLAIN `threadvar` in a body, which the
    refusals at both callers keep doing.
    feature-p-class-threadvar-in-a-class-or-record-body }
  isTls := (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'threadvar');
  Next;   { consume 'var' / 'threadvar'; the caller has already eaten 'class' }
  while (CurTok.Kind = tkIdent) and (not IsClassMemberStartWord(CurTok.SVal)) do
  begin
    nFldNames := 0;
    repeat
      if CurTok.Kind <> tkIdent then Error('expected class var name');
      if nFldNames > High(cvNOffs) then Error('more than 256 class var names in one list');
      cvNOffs[nFldNames] := Tokens[TokPos-1].SOffset;
      cvNLens[nFldNames] := Tokens[TokPos-1].SLen;
      Inc(nFldNames); Next;
    until not Eat(tkComma);
    Expect(tkColon, ':');
    ParseDeclTypeDesc;
    cvAlias := LastTypePointerAlias;
    for fni := 0 to nFldNames - 1 do
    begin
      if ClassVarCount >= MAX_TYPEALIAS then Error('too many class variables');
      i := AllocFromDeclTypeDesc('');
      ClassVarCi[ClassVarCount]   := ci;
      ClassVarNOff[ClassVarCount] := cvNOffs[fni];
      ClassVarNLen[ClassVarCount] := cvNLens[fni];
      ClassVarSym[ClassVarCount]  := i;
      ClassVarPtrAliasP1[ClassVarCount] := 0;
      if (Syms[i].TypeKind = tyPointer) and (not Syms[i].IsArray) then
        ClassVarPtrAliasP1[ClassVarCount] := cvAlias + 1;
      ClassVarPyOvr[ClassVarCount] := False;   { a Pascal/ClassVar-annotated slot never needs the NilPy per-instance override }
      Inc(ClassVarCount);
      if isTls then AssignThreadVarStorage(i);   { refuses what a plain threadvar refuses }
    end;
    Eat(tkSemicolon);
  end;
end;

procedure ParseFieldDeclInto(ci: Integer; var curFieldOff, classAlign: Integer;
                             isPackedRecord, inRecordBody, inVariantPart: Boolean;
                             pub, vis: Integer);
{ ONE field-declaration parser for `X, Y: T;` -- in a record body, a class body
  and (next commit) a variant branch. It parses the comma-separated names and
  the type (inline fixed or dynamic array, named array alias, scalar, frozen
  string), computes size and alignment, appends the fields, and eats the
  trailing hint directives. It does NOT eat the separating `;` -- that belongs
  to the caller's loop, which is where all three copies had it.

  IT EXISTED THREE TIMES. Not two: the ticket said two and undercounted, which
  is the dangerous direction -- ParseRecordVariantPart is a third copy and had
  two silent defects the other two did not. The copies were kept in step by
  hand, and the failure mode is silent by construction: a field-level feature
  added to one copy works on records and not on classes, which reads as a
  mysterious dialect gap rather than as a missing paste.

  AND IT HAD ALREADY DRIFTED. Measured before this lift:
  `entries: packed array[0..0] of TRec` -- fcl-fpcunit's own spelling --
  compiles as a RECORD field and is `expected 'record' before 'array'` as a
  CLASS field and in a variant branch. fpc 3.2.2 takes all three.

  inRecordBody now gates only the THREE arms that are record-only BY RIGHTS --
  {$PACKRECORDS} and `packed record` say nothing about a class, and a by-value
  field of the enclosing type is only infinitely recursive when that type is a
  value type. The fourth arm, the packed-array skip, was gated for exactly one
  commit so that the lift and the fix carried separate evidence; it is
  unconditional now, which is what makes the three declaring kinds agree with
  fpc and with each other. test_packed_array_field_on_every_kind.pas pins all
  three, each against an UNPACKED twin, because `packed` on an array must change
  nothing about the layout here -- a parser that accepted the word and then took
  a different path would compile every line of that file and fail its pairs.
  refactor-p-the-field-declaration-parser-exists-twice }
var
  bitW, bitSh, bitBytes, bitOff, natAlign: Integer; bitZext, bitFld: Boolean;
  arrLen, fAi, fAlign, fDynDepth, fRec, fSize, fStrCap, fElemDyn, fElemAi: Integer;
  hiVal, loVal, i, nFldNames, fni, fNDims: Integer;
  tdLo, tdHi, tdi: Integer;
  fSem: Integer;   { enum type index of the field's type (its ELEMENT type when the field is an array), else -1 }
  fQualNm: AnsiString;
  isArr, fIsDyn: Boolean;
  fTk: TTypeKind;
  fldNOffs: array[0..255] of Integer;   { comma-separated field-name spans }
  fldNLens: array[0..255] of Integer;
  tdDimLo, tdDimSpan: array[0..MAX_ARR_DIMS-1] of Integer;
begin
  { comma-separated names share one type: `X, Y: Integer` }
  fldNOffs[0] := Tokens[TokPos-1].SOffset;
  fldNLens[0] := Tokens[TokPos-1].SLen;
  nFldNames := 1;
  Next;
  while CurTok.Kind = tkComma do
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('expected field name after ","');
    { the spans used to be array[0..15], written past its end by a 17th name }
    if nFldNames > High(fldNOffs) then Error('more than 256 field names in one list');
    fldNOffs[nFldNames] := Tokens[TokPos-1].SOffset;
    fldNLens[nFldNames] := Tokens[TokPos-1].SLen;
    Inc(nFldNames);
    Next;
  end;
  Expect(tkColon, ':');
  isArr := False;
  fSem := -1;   { `f: TEnum` / `array[..] of TEnum`: the enum type index }
  arrLen := 1;
  fIsDyn := False;
  fDynDepth := 0;
  fElemDyn := 0;
  fNDims := 0;
  { `entries: packed array[0..0] of TRec;` (fcl-fpcunit's testutils) — `packed`
    is legal on an array field, not just on a record. It only affects ELEMENT
    padding, and pxx already lays array elements out contiguously, so it is
    accepted and the array parsed exactly as an unpacked one. Without this the
    field type parser fell through to ParseTypeKind, whose tkPacked case assumes
    a record and demanded one. }
  if (CurTok.Kind = tkPacked) and (TokPos < TokCount) and
     (Tokens[TokPos].Kind = tkArray) then
  begin
    RefuseBitPackedArray;
    Next;
  end;
  if CurTok.Kind = tkArray then
  begin
    Next;
    if CurTok.Kind = tkLBrack then
    begin
      Next;
      { Bounds through ParseArrayDimBounds: const EXPRESSIONS (`0..N - 1`,
        bug-inline-array-field-const-bound) and a whole ordinal TYPE as the
        index (`array[Byte]`, `array[TKind]`) alike. }
      ParseArrayDimBounds(loVal, hiVal);
      arrLen := hiVal - loVal + 1;
      { N-D field: collect dim0 then any comma dims. }
      fNDims := 1; tdDimLo[0] := loVal; tdDimSpan[0] := hiVal - loVal + 1;
      while CurTok.Kind = tkComma do
      begin
        Eat(tkComma);
        ParseArrayDimBounds(tdLo, tdHi);
        if fNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
        tdDimLo[fNDims] := tdLo; tdDimSpan[fNDims] := tdHi - tdLo + 1;
        arrLen := arrLen * tdDimSpan[fNDims];
        Inc(fNDims);
      end;
      Expect(tkRBrack, ']');
      Expect(tkOf, 'of');
      { ...of a FIXED array, inline or named: one flat array with the dimensions
        of both, as for a variable }
      while (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack) do
      begin
        Next;                     { 'array' }
        repeat
          Next;                   { '[' or ',' }
          ParseArrayDimBounds(tdLo, tdHi);
          if fNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
          tdDimLo[fNDims] := tdLo; tdDimSpan[fNDims] := tdHi - tdLo + 1;
          arrLen := arrLen * tdDimSpan[fNDims];
          Inc(fNDims);
        until CurTok.Kind <> tkComma;
        Expect(tkRBrack, ']');
        Expect(tkOf, 'of');
      end;
      { ...OF A DYNAMIC ARRAY, inline (`array of T`, nested) or named (`TDyn`):
        each slot is a handle, and the element depth is recorded rather than
        collapsed to the base scalar (which ParseTypeKind does for the alias
        and refuses for the inline spelling). FPC cmsgs.pas:56.
        bug-p-a-record-field-of-a-named-fixed-array-of-dynamic-arrays-loses-its-element-depth }
      fElemAi := -1;
      if CurTok.Kind = tkIdent then fElemAi := FindArrayType(CurTok.SVal);
      if CurTok.Kind = tkArray then
      begin
        repeat
          Next;
          Inc(fElemDyn);
          Expect(tkOf, 'of');
          fRec := EatRowElement;
        until (fRec >= 0) or (CurTok.Kind <> tkArray);
        if (fRec < 0) and (CurTok.Kind = tkIdent) then fElemAi := FindArrayType(CurTok.SVal);
        if fRec >= 0 then
        begin fTk := tyRecord; fSem := -1; end
        else if fElemAi >= 0 then
        begin
          fElemDyn := fElemDyn + ArrTypeDynDepth[fElemAi];
          LoadArrAliasElem(fElemAi, fTk, fSem);
          fRec := LastTypeRecId;
          fStrCap := ArrTypeElemStrCap[fElemAi];
          Next;
        end
        else
        begin
          fTk := ParseTypeKind;
          fRec := LastTypeRecId;
          fSem := LastTypeSemId;
        end;
      end
      else if (fElemAi >= 0) and (not ArrTypeIsDyn[fElemAi]) then
      begin
        fElemDyn := ArrTypeElemDynDepth[fElemAi];
        ArrTypeDimList(fElemAi);
        for tdi := 0 to ArrDimListCnt - 1 do
        begin
          if fNDims >= MAX_ARR_DIMS then Error('too many array dimensions');
          tdDimLo[fNDims] := ArrDimListLo[tdi]; tdDimSpan[fNDims] := ArrDimListSpan[tdi];
          arrLen := arrLen * ArrDimListSpan[tdi];
          Inc(fNDims);
        end;
        fTk := IntToTypeKind(ArrTypeElemTk[fElemAi]);
        fRec := ArrTypeElemRec[fElemAi];
        fSem := ArrTypeElemEnumId[fElemAi];
        LoadPointeeFromArrType(fElemAi);
        LastTypeStrCap := ArrTypeElemStrCap[fElemAi];
        Next;
      end
      else if (fElemAi >= 0) and ArrTypeIsDyn[fElemAi] then
      begin
        fElemDyn := ArrTypeDynDepth[fElemAi];
        LoadArrAliasElem(fElemAi, fTk, fSem);
        fRec := LastTypeRecId;
        fStrCap := ArrTypeElemStrCap[fElemAi];
        Next;   { consume the element alias }
      end
      else
      begin
        fTk := ParseTypeKind;
        fRec := LastTypeRecId;
        fSem := LastTypeSemId;
      end;
      isArr := True;
    end
    else
    begin
      { Dynamic-array field: `array of T`, including nested. }
      fIsDyn := True;
      fDynDepth := 1;
      Expect(tkOf, 'of');
      fRec := EatRowElement;
      while (fRec < 0) and (CurTok.Kind = tkArray) do
      begin
        Next;
        Inc(fDynDepth);
        Expect(tkOf, 'of');
        fRec := EatRowElement;
      end;
      { `array of TDyn`: one level more, as for a variable }
      fAi := -1;
      if (fRec < 0) and (CurTok.Kind = tkIdent) then fAi := FindArrayType(CurTok.SVal);
      if fRec >= 0 then
      begin fTk := tyRecord; fSem := -1; end
      else if fAi >= 0 then
      begin
        fDynDepth := fDynDepth + ArrTypeDynDepth[fAi];
        LoadArrAliasElem(fAi, fTk, fSem);
        fRec := LastTypeRecId;
        Next;
      end
      else
      begin
        fTk := ParseTypeKind;
        fRec := LastTypeRecId;
        fSem := LastTypeSemId;
      end;
      { THE ELEMENT'S CAPACITY, CAPTURED HERE BECAUSE NOTHING ELSE WILL.
        `fIsDyn` short-circuits the frozen-field arm below, which is the one
        place fStrCap was ever assigned -- so a dynamic-array field kept
        whatever the PREVIOUS field in the same record had left in it.
        Measured: `record row: array of string[N] end` clamped every store
        at 3 for every N (3 being the leftover from the builtin prelude,
        hence constant across programs and easy to mistake for a real
        answer), and putting `pad: string[17]` in front of it made the same
        field clamp at 17. LastTypeStrCap is correct HERE and only here --
        ParseTypeKind has just run on the element.
        bug-a-a-frozen-dynamic-array-field-records-a-junk-element-capacity }
      if (fTk = tyFixedString) or (fTk = tyShortString) then
        fStrCap := LastTypeStrCap
      else
        fStrCap := 0;
    end;
  end
  else
  begin
    { Named dynamic-array type field (`TDynArr = array of T`): mirror
      the inline `array of T` field so SetLength/Length/indexing see a
      real dynamic array. Without this the field's UFldDynDepth stayed
      0 and SetLength(Self.field, n) misrouted to the string path. }
    fAi := -1;
    { `f: TOwn.TArr` -- strip the OWNER before probing, exactly as
      ParseDeclTypeDesc does for a var section. Without it the probe missed and
      ParseTypeKind (which strips for itself) resolved the field to the ELEMENT
      scalar: `h.f[1] := 8` indexed correctly through the lvalue path while
      SizeOf(the record) answered 4 against fpc's 16, so the write went past the
      record and nothing said so. The indexing row is exactly the reason this
      site looked healthy.
      bug-p-a-nested-array-type-is-refused-in-a-qualified-declaration }
    if CurTok.Kind = tkIdent then
    begin
      fQualNm := CurTok.SVal;
      if EatQualifiedArrayTypePrefix(fQualNm) then ;
    end;
    if CurTok.Kind = tkIdent then fAi := FindArrayType(CurTok.SVal);
    if (fAi >= 0) and ArrTypeIsDyn[fAi] then
    begin
      fIsDyn := True;
      fDynDepth := ArrTypeDynDepth[fAi];
      LoadArrAliasElem(fAi, fTk, fSem);
      fRec := LastTypeRecId;
      { The alias row is the carrier here -- same reason as the inline arm
        above, one spelling over. }
      fStrCap := ArrTypeElemStrCap[fAi];
      { AddUField reads the pointee record for a tyPointer field straight off
        the LastTypePointerElemRec global -- prime it here (see
        ArrTypePtrElemRec's comment in defs.inc for the general landmine).
        LoadArrAliasElem did. }
      Next;   { consume the named array type }
    end
    else if (fAi >= 0) and (not ArrTypeIsDyn[fAi]) then
    begin
      { Named FIXED-array type field (`a: TG`, `TG = array[..] of T`):
        make it a real array field (1-D or flattened N-D) so a.x[i]
        indexes with the right stride. Without this ParseTypeKind drops
        TG's dimension and the field collapses to a single base element
        (corrupting r.field[i] and r.field passed as a var array arg). }
      isArr := True;
      fTk := IntToTypeKind(ArrTypeElemTk[fAi]);
      fRec := ArrTypeElemRec[fAi];
      fSem := ArrTypeElemEnumId[fAi];
      LoadPointeeFromArrType(fAi);
      LastTypeStrCap := ArrTypeElemStrCap[fAi];   { string[N] elements; the slot size below reads it }
      { `TFD = array[..] of TDyn`: the alias row already knows its elements are
        handles (ArrTypeElemDynDepth, the variable fix); the field takes it too. }
      fElemDyn := ArrTypeElemDynDepth[fAi];
      if fElemDyn > 0 then fStrCap := ArrTypeElemStrCap[fAi];
      if ArrTypeNDims[fAi] >= 2 then
      begin
        fNDims := ArrTypeNDims[fAi];
        arrLen := 1;
        for tdi := 0 to fNDims - 1 do
        begin
          tdDimLo[tdi]   := ArrTypeDimLo[fAi * MAX_ARR_DIMS + tdi];
          tdDimSpan[tdi] := ArrTypeDimSpan[fAi * MAX_ARR_DIMS + tdi];
          arrLen := arrLen * tdDimSpan[tdi];
        end;
      end
      else
      begin
        fNDims := 1;
        tdDimLo[0]   := ArrTypeLo[fAi];
        tdDimSpan[0] := ArrTypeHi[fAi] - ArrTypeLo[fAi] + 1;
        arrLen := tdDimSpan[0];
      end;
      Next;   { consume the named array type }
    end
    else
    begin
      fTk := ParseTypeKind;
      fRec := LastTypeRecId;
      fSem := LastTypeSemId;
    end;
  end;
  if fIsDyn or (fElemDyn > 0) then
  begin
    fSize := TARGET_PTR_SIZE;   { a handle; times arrLen below for the fixed outer array }
    fAlign := TARGET_PTR_SIZE;
  end
  else if fTk = tyString then
  begin
    fSize := LOCAL_STR_CAP + 8;
    fAlign := TARGET_PTR_SIZE;
  end
  else if (fTk = tyFixedString) or (fTk = tyShortString) then
  begin
    { `string[N]` field: inline [len][chars:N] slot, same layout as a
      tyString field but capacity N. Stored as tyString (identical read/
      write codegen) with UFldStrCap = N driving the truncating store.

      tyShortString WAS MISSING FROM THIS TEST and fell through to
      TypeSlotSize, which answers a POINTER WIDTH for a string kind: under
      -dPXX_SHORTSTRING a `record x, y: string[10]` measured 16 bytes with y
      at offset 8, so y OVERLAPPED x by three bytes and writing y silently
      truncated x. FPC says 22 and offset 11. The variant-part arm a few
      hundred lines up already tested both kinds; this one and its class
      sibling did not. }
    fStrCap := LastTypeStrCap;
    if fStrCap <= 0 then fStrCap := DEFAULT_STR_CAP;
    fSize := FrozenStrSlotSize(fTk, fStrCap);
    fAlign := FrozenStrAlign(fTk);
  end
  else if fTk = tyRecord then
  begin
    fSize := RecSize(fRec);
    if inRecordBody and (fRec >= REC_UCLASS_BASE) then
      fAlign := RecordFieldAlign(fRec)
    else
      fAlign := TARGET_PTR_SIZE;
  end
  else
  begin
    fSize := TypeSlotSize(fTk);
    fAlign := TypeFieldAlign(fTk);
  end;
  natAlign := fAlign;
  bitW := -1;
  bitZext := False;
  if inRecordBody and BitPackOn and not (isArr or fIsDyn or (fElemDyn > 0)) then
    bitW := PackedBitsOf(fTk, fSem, bitZext);
  if inRecordBody then
  begin
    if isPackedRecord then
      fAlign := 1
    else if fAlign > TokPackRecords[TokPos - 1] then
      fAlign := TokPackRecords[TokPos - 1];
  end;
  { A VARIANT BRANCH may not hold a reference-counted type: its storage is
    shared with the other branches, so nothing can know which finaliser to run.
    fpc says so ("Data types which require initialization/finalization cannot be
    used in variant records") and this copy used to say it too -- by ACCIDENT.
    It simply had no dynamic-array arm, so `array of Integer` came out as
    `expected '[' before 'of'`, a grammar complaint that happened to land on the
    right answer. Now that the arm exists here, the refusal has to be deliberate
    or the merge would have quietly ADDED a construct fpc rejects.
    NOT COVERED and measured: `string` and `IUnknown` in a branch are accepted by
    pxx and refused by fpc today, on a path that does not come through here.
    That is a separate gap and it is older than this routine. }
  if inVariantPart and fIsDyn then
    Error('a dynamic array is not allowed in a variant part -- its storage is '
          + 'shared with the other branches, so nothing can know which '
          + 'finaliser to run');
  if isArr then
    fSize := fSize * arrLen;
  { A by-value field of the record's OWN type (direct or transitive) is
    infinitely recursive — FPC rejects it (terecs9); pxx used to lay out a
    zero-sized field silently. Dynarray fields (heap indirection) are fine
    and skipped by the walk. }
  if inRecordBody and (fTk = tyRecord) and (not fIsDyn) and (fRec <> REC_NONE) and
     RecContainsRecId(fRec, REC_UCLASS_BASE + ci) then
    Error('record field cannot be of the enclosing record type');
  for fni := 0 to nFldNames - 1 do
  begin
    curFieldOff := AlignTo(curFieldOff, fAlign);
    if inRecordBody then NotePlacedField(curFieldOff, natAlign);
    bitFld := False;
    if BitPackOn and inRecordBody then
    begin
      { a bitpacked record is as aligned as its best placed field is }
      if ((bitW < 0) or (BitPackSpare = 0)) and (natAlign > classAlign) then classAlign := natAlign;
      if bitW < 0 then BitPackSpare := 0
      else if (BitPackSpare > 0) or (bitW <> fSize * 8) then
      begin
        bitOff := PlaceBitField(curFieldOff, bitW, bitSh, bitBytes);
        AddUField(ci, fldNOffs[fni], fldNLens[fni], bitOff, Ord(fTk), fRec);
        UFldBitWidth[UFldCount-1] := bitW;
        UFldBitShift[UFldCount-1] := bitSh;
        UFldBitBytes[UFldCount-1] := bitBytes;
        UFldBitPas[UFldCount-1] := 1 + Ord(bitZext);
        bitFld := True;
      end;
    end;
    { A FROZEN FIELD CARRIES ITS CAPACITY WHICHEVER KIND IT IS. tyFixedString
      is recorded AS tyString (identical read/write codegen, the capacity in
      UFldStrCap); tyShortString must keep its OWN tag, because that tag is
      where its one-byte prefix width comes from -- but it needs the cap
      just the same, and it was getting neither the cap nor a real size. }
    if bitFld then begin end
    else if (fTk = tyFixedString) or (fTk = tyShortString) then
    begin
      if fTk = tyFixedString then
        AddUField(ci, fldNOffs[fni], fldNLens[fni], curFieldOff, Ord(tyString), fRec)
      else
        AddUField(ci, fldNOffs[fni], fldNLens[fni], curFieldOff, Ord(fTk), fRec);
      UFldStrCap[UFldCount-1] := fStrCap;
    end
    else
      AddUField(ci, fldNOffs[fni], fldNLens[fni], curFieldOff, Ord(fTk), fRec);
    if SemKindMatches(fTk, fSem) then UFldSemId[UFldCount-1] := fSem;
    UFldIsArray[UFldCount-1] := isArr or fIsDyn;
    if fIsDyn then UFldArrLen[UFldCount-1] := -1
    else UFldArrLen[UFldCount-1] := arrLen;
    UFldDynDepth[UFldCount-1] := fDynDepth;
    UFldElemDynDepth[UFldCount-1] := fElemDyn;
    if fNDims >= 2 then
    begin
      UFldArrNDims[UFldCount-1] := fNDims;
      for tdi := 0 to fNDims - 1 do
      begin
        UFldArrDimLo[(UFldCount-1) * MAX_ARR_DIMS + tdi]   := tdDimLo[tdi];
        UFldArrDimSpan[(UFldCount-1) * MAX_ARR_DIMS + tdi] := tdDimSpan[tdi];
      end;
    end
    else if isArr and (not fIsDyn) then
      { 1-D static array field: record its LOW BOUND in dim 0 of the same table.
        UFldArrNDims deliberately stays 0 — nothing dispatches differently — this
        is only where the index lowering reads a field array's `lo` from. Without
        it the low was never subtracted: `array[1..3]` wrote one element past its
        extent and `array[-2..2]` two before it, corrupting the neighbouring field
        (or, on a class, the object header — Free then segfaulted).
        bug-p-record-field-array-with-a-non-zero-low-bound-writes-out-of-bounds }
      UFldArrDimLo[(UFldCount-1) * MAX_ARR_DIMS] := tdDimLo[0];
    { The class body's own stamp. A record caller passes AddUField's own
      defaults (0 / VIS_PUBLIC), so this line is behaviour-identical there. }
    UFldPub[UFldCount-1] := pub;
    UFldVis[UFldCount-1] := vis;
    if not bitFld then curFieldOff := curFieldOff + fSize;
  end;
  if fAlign > classAlign then classAlign := fAlign;
  SkipHintDirectives;   { `f: Integer deprecated;` -- a hint on a FIELD, the
                          record/class twin of the var-section skip }
end;

procedure ParseRecordFields(ci: Integer; isPackedRecord, isObjectType: Boolean);
var
  savedBitOn: Boolean; savedBitSpare: Integer;   { the enclosing bitpacked record }
  arrLen, curFieldOff, fAi, fAlign, fDynDepth, fRec, fSize, fStrCap: Integer;
  hiVal, loVal, i, nFldNames, fni, fNDims: Integer;
  tdLo, tdHi, tdi, classAlign: Integer;
  fSem: Integer;   { enum type index of the field's type (its ELEMENT type when the field is an array), else -1 }
  opDepth: Integer;   { paren nesting while skipping a `class operator` signature }
  savedPCB: Integer;  { ParsingClassBodyCi around this body -- see below }
  recEnumRole: Integer;   { `enumerator Current` on the record property just parsed: 1, 2 or 0 }
  curVis: Integer;        { current member visibility (VIS_*) for this record body }
  curStrictVis: Boolean;  { the pending `strict` prefix, consumed by the next section marker }
  isArr, fIsDyn: Boolean;
  fTk: TTypeKind;
  fldNOffs: array[0..255] of Integer;   { comma-separated field-name spans }
  fldNLens: array[0..255] of Integer;
  savedPlaced: Integer;
  tdDimLo, tdDimSpan: array[0..MAX_ARR_DIMS-1] of Integer;
begin
  savedBitOn := BitPackOn; savedBitSpare := BitPackSpare;
  savedPlaced := RecPlacedAlign; RecPlacedAlign := 1;
  BitPackOn := BitPackNext; BitPackNext := False; BitPackSpare := 0;
  curFieldOff := 0;
  classAlign := 1;
  curVis := VIS_PUBLIC;   { an unmarked record body is public, as an unmarked class body is }
  curStrictVis := False;
  { Types declared from here to the matching `end` belong to THIS record, exactly
    as the class body claims its own (ParseTypeSection's class arm). Without it a
    nested type parsed but was registered flat, invisible to FindNestedType — so
    the out-of-line `function TOuter.TSub.M` header could not walk into it. }
  savedPCB := ParsingClassBodyCi;
  UClsEnclosingCi[ci] := savedPCB;   { the lexical chain, for AliasOwnsThrough }
  ParsingClassBodyCi := ci;
  while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
  begin
    { `class var` inside a RECORD. Accepted for a NAMED record at unit scope
      through the same ParseClassVarSection the class body uses; still refused
      in the two contexts FPC refuses, and those are not a courtesy — terecs12c
      (record in a LOCAL type section) and terecs13c (ANONYMOUS record) are
      `%FAIL` tests that are NOT skip-listed, so they pass today BY REFUSAL.
      Lifting the rejection wholesale would fix five conformance rows and break
      those two, which is why the arm splits rather than disappearing.

      Measured 2026-09-05: fpc 3.2.2 accepts the named case under
      $modeswitch advancedrecords (implied by mode delphi) and rejects both of
      these. Probing it WITHOUT the modeswitch makes fpc reject all three, which
      reads as fpc agreeing with the old refusal -- the bare-mode answer is a
      different question from the one the corpus asks.

      A record has no per-instance metaclass, so the discriminators are the
      record's own identity, not its contents: an anonymous record has no name
      to qualify the access with (UClsNLen = 0), and a local type has no global
      storage the slot could live in (CurProc >= 0). }
    if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
       ((Tokens[TokPos].Kind = tkVar) or
        ((Tokens[TokPos].Kind = tkIdent) and TokenCaseEqual(TokPos, 'threadvar'))) then
    begin
      if UClsNLen[ci] = 0 then
        Error('class var is not allowed in an anonymous record type -- ' +
              'it has no type name to qualify the access with')
      else if CurProc >= 0 then
        Error('class var is not allowed in a record type declared inside a ' +
              'routine -- its storage is global and the type is not')
      else
      begin
        Next;   { consume 'class'; ParseClassVarSection enters on 'var' / 'threadvar' }
        ParseClassVarSection(ci);
        continue;
      end;
    end;

    { `const` section inside a record — same treatment as in a class body, and
      that now means SCOPED to the record, not global.

      This used to pass -1 (no owner) on the reasoning that "a constant has no
      storage and pxx does not scope declarations, so there is nothing to
      scope". Both halves are false for a TYPED const (`const X: T = ...`),
      which FPC defines as writable storage with an initial value — so two
      records, or two type HELPERS, declaring the same const name shared one
      global slot and read each other's values, and `TRec.X` could not resolve
      it at all because no registry row existed.
      bug-p-two-classes-typed-consts-of-the-same-name-collide

      Visibility is passed as 0 (public): a record's sections are already
      restricted above (protected and published are refused outright), and
      record consts were never visibility-checked, so this keeps today's
      behaviour rather than quietly tightening it. }
    if CurTok.Kind = tkConst then
    begin
      ParseConstSection(ci, 0, False);
      continue;
    end;

    { ADVANCED members (visibility sections, consts, methods, properties) are only legal
      on a record type declared with a NAME in a type section at unit/program level.
      They are rejected on:
        - an ANONYMOUS inline record type (`var R: record ... end`) — it has no name, so
          a method could never be given an implementation (terecs13a/13b/13d);
        - a record type declared LOCALLY inside a routine — same problem: the
          implementation would have nowhere to live (terecs12a/12b).
      Plain FIELDS remain legal in both, which is the only thing either form is for.
      pxx used to accept the whole advanced surface here and silently register methods
      that could never be defined. }
    if (UClsNLen[ci] = 0) or (CurProc >= 0) then
    begin
      if (CurTok.Kind = tkProperty) or (CurTok.Kind = tkProcedure) or
         (CurTok.Kind = tkFunction) or (CurTok.Kind = tkConst) or
         (CurTok.Kind = tkType) or
         (CurTok.Kind = tkClass) or
         ((CurTok.Kind = tkIdent) and
          (CaseEqual(CurTok.SVal, 'constructor') or CaseEqual(CurTok.SVal, 'strict') or
           CaseEqual(CurTok.SVal, 'private') or CaseEqual(CurTok.SVal, 'protected') or
           CaseEqual(CurTok.SVal, 'public') or CaseEqual(CurTok.SVal, 'published'))) then
      begin
        if UClsNLen[ci] = 0 then
          Error('an anonymous record type can only have fields (no methods, properties, consts or visibility sections)')
        else
          Error('a record type declared inside a routine can only have fields (no methods, properties, consts or visibility sections)');
      end;
    end;

    { Nested `type` section inside a RECORD body — the exact arm a CLASS body has
      had all along (see ParseTypeSection's caller in the class member loop).
      A record was the only structured type that did not take one, so

        TTest = record
        type
          TSub = record ... end;
        var
          X: Integer;
        end;

      failed with `Expected: :` — the `type` keyword fell through to the field
      parser, which demanded a ':' after the name it thought it had read. Two
      mechanisms for one concept, and the second one was simply missing; the
      classic double-case of normalise-dont-special-case.

      Same semantics as the class arm, deliberately: parsed as GLOBAL type
      aliases, because pxx does not scope member types (`TRec.TSub` resolves via
      the flat name, which is what makes the qualified spelling work at all).
      TypeSectionDepth is what tells ParseTypeSection it is nested and must stop
      at the first ident not followed by '=' — i.e. at the next member word.

      Unblocks the generic-record family too: tgeneric63/64/65 are `generic
      TTest<T> = record type TTestSub = ... end` and failed here, not in the
      generics machinery. }
    if CurTok.Kind = tkType then
    begin
      Inc(TypeSectionDepth);
      ParseTypeSection;
      Dec(TypeSectionDepth);
      continue;
    end;

    { ADVANCED RECORDS: visibility sections and methods. Access is still not ENFORCED
      (that is a separate job), but the sections a record may legally OPEN are checked —
      a record is not a class, and two of the four are meaningless on it:

        - `protected` / `strict protected` presuppose inheritance, and records do not
          inherit (terecs19);
        - `published` presupposes RTTI-driven streaming of an object, which a record has
          no place in (terecs2).

      Both used to be consumed and dropped, so the declaration compiled and the modifier
      silently meant nothing. }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'strict') and
       (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
       (TokenCaseEqual(TokPos, 'private') or
        TokenCaseEqual(TokPos, 'protected')) then
    begin
      if TokenCaseEqual(TokPos, 'protected') and not isObjectType then
        Error('a record cannot have protected members (records do not inherit)');
      curStrictVis := True;   { the section marker one token ahead consumes this }
      Next;
    end;
    if (CurTok.Kind = tkIdent) and
       (CaseEqual(CurTok.SVal, 'private') or CaseEqual(CurTok.SVal, 'protected') or
        CaseEqual(CurTok.SVal, 'public') or CaseEqual(CurTok.SVal, 'published')) then
    begin
      { `protected` is refused on a record because records do not inherit -- but an
        `object` may legally OPEN the section (FPC accepts it, and generics.collections'
        TCustomPointersCollection uses it). It is inert either way: nothing derives from
        a pxx `object`, so protected and public differ in no observable respect. Opening
        it is what real source does; enforcing it is a separate job from both. }
      if CaseEqual(CurTok.SVal, 'protected') and not isObjectType then
        Error('a record cannot have protected members (records do not inherit)');
      if CaseEqual(CurTok.SVal, 'published') then
        Error('a record cannot have a published section');
      { RECORD the section rather than dropping it. Until 2026-09-09 this arm
        consumed the marker and moved on, so every record field and method was
        stamped VIS_PUBLIC and `--strict-visibility` -- which is wired at the
        record ACCESS path already (EnforceFieldVis, pasparser_lval.inc) -- had
        nothing to enforce and silently passed every record row it was given.
        The default stays lax: EnforceMemberVis exits on `not StrictVisibility`
        before it reads any of this. }
      if CaseEqual(CurTok.SVal, 'private') then
      begin
        if curStrictVis then curVis := VIS_STRICT_PRIVATE else curVis := VIS_PRIVATE;
      end
      else if CaseEqual(CurTok.SVal, 'protected') then
      begin
        if curStrictVis then curVis := VIS_STRICT_PROTECTED else curVis := VIS_PROTECTED;
      end
      else
        curVis := VIS_PUBLIC;
      curStrictVis := False;
      Next;
      continue;
    end;
    { OLD-STYLE OBJECT, `constructor` / `destructor`: ACCEPTED as plain methods,
      2026-09-17, and the refusal this replaces was guarding a case that cannot
      arise here. Its reasoning was that a constructor's job is to set the VMT
      pointer `virtual` dispatch reads -- true, and pxx hard-errors on BOTH ways
      an object can acquire a VMT: an ancestor (see the `object(TParent)` arm)
      and a `virtual`/`dynamic`/`override`/`abstract` method directive (see the
      method-directive arm). So every `object` that reaches this loop is VMT-less
      BY CONSTRUCTION, and on a VMT-less object a `constructor` is semantically a
      plain method -- there is nothing for it to set, under fpc either. The old
      message refused the only shape we can already represent correctly.
      MEASURED, not reasoned: FPC's own compiler declares three such objects and
      not one of them has a parent or a virtual member -- versioncmp.pas:29
      (`constructor init` / `constructor invalidate`), cgbase.pas:376
      (`constructor init` / `copyfrom` / `destructor done`), cmsgs.pas:46
      (`constructor Init` / `destructor Done`). They are 161 of the diagnostics
      across the 207-unit corpus and 18 units' COMPLETE failure set.
      STILL REFUSED, and deliberately: `virtual`, inheritance, and the extended
      `New(p, Init)` / `Dispose(p, Done)` forms, which DO go through the VMT.
      feature-p-legacy-value-object-types }
    if (CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction) or
       ((CurTok.Kind = tkIdent) and (CaseEqual(CurTok.SVal, 'constructor') or
                                     CaseEqual(CurTok.SVal, 'destructor'))) then
    begin
      ParseRecordMethodDecl(ci, isObjectType, curVis);
      continue;
    end;
    if CurTok.Kind = tkProperty then
    begin
      ParseRecordPropertyDecl(ci);
      { `enumerator Current;` -- THE FOURTH AND LAST declaration site. A record
        has its own property parser as well as its own method parser, so the four
        are: interface method, interface property, class member loop (both), and
        this pair. Each was found by a probe that failed after the previous one
        was wired; none of them by reading. }
      recEnumRole := EatEnumeratorMemberDirective;
      if recEnumRole = 1 then
        Error('enumerator MoveNext: expected on a method, not a property')
      else if recEnumRole = 2 then
        UClsEnumCurrentP[ci] := UPropCount - 1;
      continue;
    end;
    { `class function` / `class procedure` in a record: consume the prefix and treat it as
      an ordinary record method. There is no per-instance state to distinguish, and pxx
      resolves the call the same way. }
    if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
       ((Tokens[TokPos].Kind = tkProcedure) or (Tokens[TokPos].Kind = tkFunction)) then
    begin
      Next;
      RecordMethodClassPrefix := True;
      ParseRecordMethodDecl(ci, isObjectType, curVis);
      RecordMethodClassPrefix := False;
      continue;
    end;
    { ...and `class constructor` / `class destructor` in a record, which is the
      spelling terecs_u1.pp uses ({$mode delphi}) and the reason the interim
      WARNED rather than refused: it is valid Delphi somebody meant to write.
      Same treatment as the class-body arm -- a static record method, not a
      constructor -- and ParseSubroutine registers the IMPLEMENTATION body in
      InitProcs/FiniProcs, which is what makes it run.
      bug-p-a-class-constructor-is-accepted-and-never-runs }
    if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
       (Tokens[TokPos].Kind = tkIdent) and
       (TokenCaseEqual(TokPos, 'constructor') or
        TokenCaseEqual(TokPos, 'destructor')) then
    begin
      Next;
      RecordMethodClassPrefix := True;
      ParseRecordMethodDecl(ci, isObjectType, curVis);
      RecordMethodClassPrefix := False;
      continue;
    end;

    { `threadvar` / `class threadvar` in a RECORD body. The class body's twin of
      this refusal is beside its `class operator` one; this is the second copy
      and it exists because the two bodies have separate member loops -- the
      class arm alone left terecs20 (`record ... public class threadvar`) still
      failing as `expected ':' before Test`, i.e. with the threadvar read as a
      field name. Grep for the sibling before closing one arm of a double case.
      Only the PLAIN form reaches here now: `class threadvar` is a per-thread
      class var and the class-var opener above takes it, as FPC does
      (feature-p-class-threadvar-in-a-class-or-record-body).
      feature-p-threadvar-is-not-supported-at-any-scope }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'threadvar') then
      Error('threadvar is not allowed in a class or record body: it declares '
          + 'per-thread storage with the lifetime of the program, and a record body '
          + 'declares members of a VALUE. FPC rejects the plain form here too. '
          + 'Declare it at unit or program level; `class var` is the type-wide '
          + '(process-wide) member this looks like.');

    { `class operator + (const a, b: TPt): TPt;` inside a record — the SIGNATURE only. pxx
      keys an operator on its OPERAND TYPES, so the in-record declaration carries nothing the
      definition does not; it is parsed and discarded, and the `class operator TPt.+(...)`
      DEFINITION (top level) is what actually registers it. Skip to the terminating ';'. }
    if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
       (Tokens[TokPos].Kind = tkIdent) and TokenCaseEqual(TokPos, 'operator') then
    begin
      { Skip to the ';' that ENDS the signature — the one at paren depth 0. A
        parameter list separates groups with ';' too, so a depth-blind scan
        stopped inside the parens and left `k: Integer): TVec;` to be parsed as
        a field. That made every MIXED-TYPE operator a syntax error
        (`class operator * (const a: TVec; k: Integer): TVec`, i.e. scaling a
        vector — one of the commonest overloads there is), while the
        homogeneous `(const a, b: TVec)` form parsed fine because it has no
        inner ';'. bug-a-a-mixed-type-record-operator-signature-fails-to-parse }
      opDepth := 0;
      while ((CurTok.Kind <> tkSemicolon) or (opDepth > 0)) and
            (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
      begin
        if CurTok.Kind = tkLParen then Inc(opDepth)
        else if CurTok.Kind = tkRParen then Dec(opDepth);
        Next;
      end;
      Eat(tkSemicolon);
      continue;
    end;

    if FieldNameHere then
    begin
      ParseFieldDeclInto(ci, curFieldOff, classAlign, isPackedRecord, True, False,
                         0, curVis);
      Eat(tkSemicolon);
    end
    else if CurTok.Kind = tkCase then
      { Variant part — see ParseRecordVariantPart. (Previously `case` fell to
        the skip-`else` below, so branch fields were laid out sequentially
        and r.i:=x; r.c read 0.) }
      curFieldOff := ParseRecordVariantPart(ci, isPackedRecord, curFieldOff,
        classAlign)
    else if (CurTok.Kind = tkSemicolon) or (CurTok.Kind = tkVar) or
            (CurTok.Kind = tkClass) then
      { The SECTION KEYWORDS, skipped deliberately and named so. `var` reopens a
        field list after a nested `type` section and `class` introduces
        `class var`; the members themselves are picked up by the arms above, so
        all that is needed here is to step over the keyword. Both are verified
        against fpc 3.2.2 -- `class var` in a record stays shared across
        instances and is excluded from SizeOf, exactly as fpc has it -- so this
        skip demotes nothing.

        THIS USED TO BE A BARE `else Next`, i.e. a catch-all that discarded ANY
        token, and a record body therefore accepted `42 43;` and ran. Censused
        over 2276 files before narrowing: 11 fires, tkVar x8 and tkClass x3, and
        no others -- so this list is the whole of the live traffic and the
        `Error` below cannot reach a construct the corpus uses.
        bug-p-a-class-or-record-body-silently-swallows-any-token-it-does-not-recognise }
      begin
        { `class constructor` / `class destructor` no longer reach here: each
          member loop has its own opener arm for them, above, and each registers
          the IMPLEMENTATION body in InitProcs/FiniProcs so it actually RUNS.
          They used to fall through to this terminus, which stepped over the
          `class` and let the ORDINARY constructor arm take what was left -- the
          class-ness discarded, the body compiled into code nothing could reach,
          and class-level state left at its zero value with no diagnostic. The
          interim WARNING that stood here between d754eeef1 and the fix is gone
          with it: a warning saying "NEVER RUNS" would now be false, and a false
          diagnostic is worse than none.
          bug-p-a-class-constructor-is-accepted-and-never-runs }
        Next;
      end
    else
      Error('this token is not a record member: expected a field, method, ' +
            'property, a var/class/type/case section, or end');
  end;
  ParsingClassBodyCi := savedPCB;
  UClsSize_[ci] := AlignTo(curFieldOff, classAlign);
  if BitPackOn then
  begin
    UClsSize_[ci] := curFieldOff;   { not padded, as in fpc }
    FitBitUnits(ci, curFieldOff);
  end;
  BitPackOn := savedBitOn; BitPackSpare := savedBitSpare;
  UClsAlign[ci] := classAlign;
  UClsPlacedAlign[ci] := RecPlacedAlign;
  RecPlacedAlign := savedPlaced;
  Expect(tkEnd, 'end');
end;

function QualClassAliasCi: Integer;
{ `T = someunit.TClass;` — the class row someunit declares, or -1 when the shape
  ahead is not a unit-qualified class alias. Pure lookahead: consumes nothing.

  The UNQUALIFIED alias branch in ParseTypeSection cannot answer this. Its
  lookahead requires a semicolon immediately after the first identifier, so a
  qualified target fell through to the plain-type-alias path and no UClass alias
  row was ever registered — `TThread = palthreadobj.TThread;` in classes.pas was
  a no-op, and `uses Classes` never got TThread. Invisible for as long as `uses`
  was transitive, because the importer then found palthreadobj's row directly
  through the leak; closing the leak (2026-08-15, VisibilityAllows) is what made
  the dead re-export observable.

  Requires the qualifier to name a real UNIT. `TOuter.TInner` is a NESTED type,
  not a re-export, and aliasing it to the flat first match of `TInner` is the
  bind-to-the-wrong-class failure the duplicate-class work exists to prevent —
  so an unresolvable qualifier declines here and the general-alias path keeps it.
  bug-p-unit-qualified-class-alias-is-never-registered }
var ti, u: Integer; qn, mem: AnsiString;
begin
  Result := -1;
  if CurTok.Kind <> tkIdent then Exit;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkDot) then Exit;
  qn := CurTok.SVal;
  mem := '';
  ti := TokPos;                       { points at the first '.' }
  { Split the dotted name: every `.ident` with a further `.ident` behind it
    belongs to the unit name (`System.Generics.Collections.TList`); the last one
    is the member. }
  while (ti + 1 < TokCount) and (Tokens[ti].Kind = tkDot) and
        (Tokens[ti + 1].Kind = tkIdent) do
  begin
    if (ti + 3 < TokCount) and (Tokens[ti + 2].Kind = tkDot) and
       (Tokens[ti + 3].Kind = tkIdent) then
    begin
      AppendChar(qn, '.');
      AppendString(qn, GetTokenStr(ti + 1));
      ti := ti + 2;
    end
    else
    begin
      mem := GetTokenStr(ti + 1);
      ti := ti + 2;
      Break;
    end;
  end;
  if mem = '' then Exit;
  { A hint directive may sit before that ';' -- `T = someunit.TClass deprecated;`.
    Without this the qualified re-export declines and the general-alias path
    keeps it, which is the dead-re-export failure this function exists to fix,
    reintroduced for anyone who annotates the alias. }
  if not TokAfterHintsIsSemicolon(ti) then Exit;
  u := PyFindUnitDotted(qn);
  if u < 0 then Exit;
  Result := FindUClassInUnit(mem, u);
  { an instance of that unit's generic is a row of the unit that made it }
  if (Result < 0) and (Pos('$', mem) > 1) then Result := FindUClass(mem);
end;

procedure ParseFuncReturnTypeShape(var retType: TTypeKind;
                                   var retIsDynArr: Boolean;
                                   var retDynDepth: Integer;
                                   var retElemTk: TTypeKind;
                                   var retElemRec: Integer;
                                   var retFixedArrBytes: Integer;
                                   var retArrAi: Integer;
                                   var retSem: Integer;
                                   var retSetEnumId: Integer;
                                   var retSetElemTk: Integer;
                                   var retStrElemTk: Integer;
                                   var retStrCap: Integer;
                                   var retRecId: Integer;
                                   var retProcSig: Integer;
                                   var retPtrElemTk: Integer;
                                   var retPtrStrElemTk: Integer;
                                   var retPtrElemRec: Integer;
                                   var retPtrDepth: Integer;
                                   var retPtrBaseTk: Integer;
                                   var retPtrBaseRec: Integer;
                                   var retPtrAlias: Integer);
{ A FUNCTION'S RETURN TYPE AND EVERY FACT THE DECLARATION RECORDS ABOUT IT.
  CurTok is on the type; on return it is past it. Every out-parameter must be
  initialised by the caller -- this only OVERWRITES what the type says, exactly
  as the inline version did.

  Lifted whole out of ParseSubroutine 2026-09-06 rather than copied into the
  second caller, because copying is what produced the ticket.
  ParseProcTypeSignature parsed its return with a bare ParseTypeKind, which
  answers the ELEMENT kind for an array alias and cannot parse `array of T` at
  all -- so the six array columns (IsDynArray, DynDepth, FixedArrBytes, ArrAi,
  ElemTk, ElemRec) were never filled on a procedural type's signature row, and
  ApplyCallResultPtrSuffix reads exactly those to pick its arm. `fp(3)[2]` and
  `fq(4)[2]` were refused with `expected ")" before "["` where fpc 3.2.2 answers
  14 and 12. The DIRECT-call spelling of each was measured working throughout,
  which is what says this is the signature path and not the feature.
  bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type

  THE ENUM/SET/STRING/RECORD/POINTER ARMS COME WITH IT AND ARE NOT OPTIONAL.
  Each reads a LastType* channel that only the type just parsed leaves
  meaningful, and each carries its own array guard because an array result
  arrives with retType = the ELEMENT kind and is indistinguishable at that line
  from a scalar of the element type. Taking the parse without them is how a
  caller ends up recording an array result as an enum, which is the shape of
  three of the four dropped fields this function has already produced. }
var paramAi: Integer;
    retQualNm: AnsiString;
begin
  retStrCap := 0;
  { `function F: TOwn.TArr` -- strip the OWNER once, ahead of BOTH array probes
    below, which read CurTok.SVal and would otherwise see the owner. Placed
    before the tkArray fork because it is a no-op on anything that is not
    `TOwner . member`, the enum/record/pointer arms included: it then consumes
    nothing and ParseTypeKind does its own strip exactly as before.
    bug-p-a-nested-array-type-is-refused-in-a-qualified-declaration }
  if CurTok.Kind = tkIdent then
  begin
    retQualNm := CurTok.SVal;
    if EatQualifiedArrayTypePrefix(retQualNm) then ;
  end;
  if CurTok.Kind = tkArray then
  begin
    { `array of T` result: a pointer-sized dynamic-array handle. retType holds
      the element type so the result is non-aggregate; the dyn-array nature is
      tracked separately in ProcRetIsDynArray. }
    Next;
    Expect(tkOf, 'of');
    retType := ParseTypeKind;
    retIsDynArr := True;
    retDynDepth := 1;
    retElemTk := retType;
    retElemRec := LastTypeRecId;
  end
  else if (CurTok.Kind = tkIdent) and (FindArrayType(CurTok.SVal) >= 0) and
          ArrTypeIsDyn[FindArrayType(CurTok.SVal)] then
  begin
    { Named dynamic-array type alias as the result (e.g. TByteArray =
      array of Byte): same handle ABI as a literal `array of T` result, so
      Result is a resizable dyn-array local (SetLength/indexing work). }
    paramAi := FindArrayType(CurTok.SVal);
    retType := ParseTypeKind;            { consume the alias name }
    retIsDynArr := True;
    { Kept for a DYNAMIC alias too, so the Result slot gets the type's fixed
      ROW (`function F: TDR`, TDR = array of TRow). Both readers outside this
      function test `not ArrTypeIsDyn` first, and the fixed-alias block below
      is gated on `not retIsDynArr`.
      bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
    retArrAi := paramAi;
    retDynDepth := ArrTypeDynDepth[paramAi];
    if retDynDepth < 1 then retDynDepth := 1;
    retElemTk := IntToTypeKind(ArrTypeElemTk[paramAi]);
    retElemRec := ArrTypeElemRec[paramAi];
    { The one restore that lands in LOCALS rather than the LastTypePointer*
      channel, so it cannot use LoadPointeeFromArrType -- but it wants the
      same six facts, and it was carrying three. retPtrDepth/BaseTk/BaseRec
      are declared beside the others and threaded to ProcRetPtr* below; a
      `function F: TPtrArr` returning `array of PPC` answered depth 0 over
      tyUnknown for its elements without these.
      bug-a-an-unused-pointer-to-record-alias-changes-an-unrelated-deref }
    retPtrElemTk  := ArrTypePtrElemTk[paramAi];
    retPtrStrElemTk := ArrTypePtrElemStrTk[paramAi];
    retPtrElemRec := ArrTypePtrElemRec[paramAi];
    retPtrDepth   := ArrTypePtrDepth[paramAi];
    retPtrBaseTk  := ArrTypePtrBaseTk[paramAi];
    retPtrBaseRec := ArrTypePtrBaseRec[paramAi];
  end
  else
  begin
    { A named FIXED-array result (`function F: TArr` where TArr =
      array[0..2] of Integer). ParseTypeKind answers the ELEMENT kind, so
      without recording the aggregate here the result looked like a plain
      Integer: no hidden destination was allocated, the callee returned
      element 0 in a register and the caller stored that one scalar —
      `a := MkArr` gave `8 0 0` where FPC gives `8 9 10`, silently.
      Measured against FPC, 2026-08-09.
      bug-a-set-and-array-function-results-come-back-empty }
    if (CurTok.Kind = tkIdent) and (FindArrayType(CurTok.SVal) >= 0) and
       not ArrTypeIsDyn[FindArrayType(CurTok.SVal)] then
    begin
      { The 32-bit pair does not carry it yet: measured, i386 and arm32 both
        fault on the hidden-destination call for an array result even with the
        whole path wired (arm32 faulted BEFORE this work too — the shape has
        never worked there). Refuse with a diagnostic rather than emit a call
        that crashes: on arm32 that replaces a SIGSEGV, and on i386 it says
        plainly what its old "arrays not yet supported" meant.
        bug-a-fixed-array-function-result-faults-on-i386-and-arm32 }
      paramAi := FindArrayType(CurTok.SVal);
      retArrAi := paramAi;
      { ArrTypeLo/Hi are the FLATTENED bounds for an N-D alias too (the type
        decl stores 0..prod(spans)-1), so this byte count covers both. }
      retFixedArrBytes := (ArrTypeHi[paramAi] - ArrTypeLo[paramAi] + 1) *
                          TypeSlotSize(IntToTypeKind(ArrTypeElemTk[paramAi]));
      { a call above the body has this count only, not the one restated there
        bug-p-a-forward-function-returning-an-array-of-records-crashes }
      if IntToTypeKind(ArrTypeElemTk[paramAi]) = tyRecord then
        retFixedArrBytes := (ArrTypeHi[paramAi] - ArrTypeLo[paramAi] + 1) * RecSize(ArrTypeElemRec[paramAi])
      else if TypeIsFrozenString(IntToTypeKind(ArrTypeElemTk[paramAi])) then
        retFixedArrBytes := (ArrTypeHi[paramAi] - ArrTypeLo[paramAi] + 1) *
                            FrozenStrSlotSize(IntToTypeKind(ArrTypeElemTk[paramAi]), ArrTypeElemStrCap[paramAi]);
      if ArrTypeElemDynDepth[paramAi] > 0 then
        retFixedArrBytes := (ArrTypeHi[paramAi] - ArrTypeLo[paramAi] + 1) * TARGET_PTR_SIZE;
    end;
    if (retArrAi >= 0) and (not retIsDynArr) then
    begin
      { An array-type alias is NOT in the scalar alias table, so ParseTypeKind
        falls through its unknown-name default and answers tyInteger. That is
        right by accident for `array of Integer` and wrong for every other
        element: `array[0..2] of string[8]` and `array[0..2] of TRec` both
        returned an Integer-strided Result, so the callee's own
        `MkR[2].a := 5` landed mid-element. Take the element type from the
        ArrType entry, as ParseVarSection does for a variable of the alias. }
      retType := IntToTypeKind(ArrTypeElemTk[retArrAi]);
      LastTypeRecId := ArrTypeElemRec[retArrAi];
      LoadPointeeFromArrType(retArrAi);
      if (retType = tyFixedString) or (retType = tyShortString) then
        LastTypeStrCap := ArrTypeElemStrCap[retArrAi];
      { NOT nested under the frozen-string guard above -- deliberately a
        separate statement, and now indented like one. 6cf371d817 wrote it at
        the inner level, where it read as though the frozen-string arm gated
        it. A MANAGED string element (tyAnsiString) has a width but no
        capacity, so it must restore the channel on a path where that arm
        does not fire at all. Correct but misindented is one begin/end away
        from being neither. }
      if ArrTypeStrElemTk[retArrAi] <> 0 then
        LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[retArrAi]);
      Next;   { consume the alias name ParseTypeKind would have eaten }
    end
    else
      retType := ParseTypeKind;
    { Only a type just parsed by ParseTypeKind leaves a meaningful
      LastTypeSemId. An ARRAY result reaches here with retType = the ELEMENT
      kind and whatever enum the last unrelated parse left behind, and the
      RESULT of such a call is an array, not an enum value — so it gets -1
      rather than its element's identity. }
    { SemKindMatches and not `retType = tyInteger`: that spelling was exact
      while every carrier of an identity was integer-sized, and {$PACKENUM} and
      the sized booleans (tyInt8/tyInt16) each broke it. It also IS the window
      guard -- the `set of TCol` rule the paragraph above states -- so the two
      questions are one call. }
    if (retArrAi >= 0) or retIsDynArr then retSem := SEM_NONE
    else if SemKindMatches(retType, LastTypeSemId) then retSem := LastTypeSemId
    else retSem := SEM_NONE;
    { The SET result's element identity, under exactly the rule the enum arm
      above states and for the same reason: an ARRAY result reaches here with
      retType = the ELEMENT kind, so `function F: array of TMs` would be
      indistinguishable at this line from `function F: TMs`. The result of the
      first is an array and records no set element type -- that belongs to the
      array type's own row.

      THIS IS THE SIXTH CARRIER AND IT NEVER EXISTED. LastTypeSetEnumId and
      LastTypeSetElemTk are set by ParseTypeKind for every set type and were
      dropped on the floor here, so a set RESULT was the one place in this
      frontend that could not answer what its elements are -- while a
      variable, a record field, a property, a parameter and a type alias all
      could. }
    if retType = tySet then
    begin
      if (retArrAi >= 0) or retIsDynArr then
      begin
        retSetEnumId := -1; retSetElemTk := 0;
      end
      else
      begin
        retSetEnumId := LastTypeSetEnumId;
        retSetElemTk := LastTypeSetElemTk;
      end;
    end;
    { The managed-string RESULT's element width, under exactly the rule the
      enum arm states above and for the same reason: an ARRAY result reaches
      here with retType = the ELEMENT kind, so `function F: array of
      AnsiString` is indistinguishable at this line from `function F:
      AnsiString`. The RESULT of the first is an array, not a string, and
      records no width -- the ELEMENTS' width is the array type's business
      (ArrTypeStrElemTk), not the result's. Getting this exact distinction
      wrong on the PARAMETER side broke the self-host fixedpoint earlier in
      6c: Syms[].ElemType for an `array of AnsiString` param legitimately IS
      tyAnsiString, and overwriting it with tyChar retyped the elements to a
      1-byte stride. }
    if retType = tyAnsiString then
    begin
      if (retArrAi >= 0) or retIsDynArr then retStrElemTk := 0
      else if LastTypeStrElemTk = tyWideChar then retStrElemTk := Ord(tyWideChar)
      else retStrElemTk := Ord(tyChar);
    end;
    { …and the FROZEN-string result's declared capacity, under the SAME array
      rule the width above states -- `function F: array of String[8]` reaches
      this line with retType = the ELEMENT kind, and 8 is the ELEMENTS' capacity
      (ArrTypeElemStrCap), not the result's. A different kind from the width
      beside it: `string[N]` is tyShortString/tyFixedString and never
      tyAnsiString, so it cannot ride in that arm. }
    if (retArrAi < 0) and (not retIsDynArr) then
      retStrCap := LastTypeStrCap;
    if (retType = tyRecord) or (retType = tyClass) then
      retRecId := LastTypeRecId;
    { …and the procedural SIGNATURE the same alias carries, for exactly the
      same reason retRecId is captured here: a `procedure of object` return
      type is a tyRecord whose call signature lives in LastTypeProcSig, and a
      plain `procedure` return type is a tyPointer with the same. Without it
      the implicit Result symbol is allocated from the return KIND alone and
      comes out as a plain record/pointer var, so every consumer that asks
      "is this lvalue a procedural value?" by testing SymProcSig >= 0 answers
      no for Result and yes for a declared local of the identical type.
      bug-p-result-is-not-a-method-pointer-lvalue }
    if ((retType = tyRecord) or (retType = tyPointer)) and (retArrAi < 0) and
       (not retIsDynArr) then
      retProcSig := LastTypeProcSig;
    if retType = tyPointer then
    begin
      retPtrElemTk := Ord(LastTypePointerElemTk);
      retPtrStrElemTk := LastTypePointerStrElemTk;
      retPtrDepth := LastTypePointerDepth;
      retPtrBaseTk := LastTypePointerBaseTk;
      retPtrBaseRec := LastTypePointerBaseRec;
      retPtrElemRec := LastTypePointerElemRec;
      retPtrAlias := LastTypePointerAlias;
    end;
  end;
end;

function ParseArrayOfConstElem(var tk: TTypeKind): Boolean;
{ The element type after `array of`, when that element is `const`: a TVarRec
  open array (`Format`, `Exception.CreateFmt`). The callee reads it like any
  open array of records; the call site builds the element vector
  (AN_VARREC_ARRAY). Returns False and consumes nothing when the element is
  anything else, so every caller keeps its own default arm.

  ONE COPY BECAUSE THERE WERE ALREADY THREE PLACES THAT NEEDED IT AND ONLY TWO
  THAT HAD IT. The free-routine list (pasparser_proc.inc) and the method list
  (~7155 below) each carried these eight lines character for character; the
  PROCEDURAL-TYPE list (~5600 below) did not, so
  `TCb = procedure(Args: array of const)` was `unknown type: const` while the
  identical routine and method declarations compiled.
  bug-p-array-of-const-in-a-method-pointer-type-is-refused-and-parsing-it-is-the-trap }
begin
  Result := CurTok.Kind = tkConst;
  if not Result then Exit;
  if TVarRecId = REC_NONE then
    Error('array of const requires the builtinheap unit (use an array/heap feature)');
  Next;
  tk := tyRecord;
  LastTypeRecId := TVarRecId;
end;

function ParseOpenArrayElem: TTypeKind;
{ The element type after `array of` in a parameter list, for every kind of
  header. A named FIXED array makes the element a whole row, a named DYNAMIC
  array a handle; ParseTypeKind collapses both to their base element. Only
  ParseSubroutine knew, so a method called before its body, and an abstract,
  interface or procedural-type one always, was called with the wrong stride.
  bug-p-a-method-header-forgets-the-rows-of-an-open-array-parameter }
var ai: Integer; tk: TTypeKind; qual: AnsiString;
begin
  LastOpenRowLen := 0; LastOpenRowLo := 0; LastOpenRowAi := 0; LastOpenDyn := 0;
  if ParseArrayOfConstElem(tk) then begin Result := tk; Exit; end;
  ai := -1;
  { `a: array of TOwn.TRow` }
  if CurTok.Kind = tkIdent then
  begin
    qual := CurTok.SVal;
    if EatQualifiedArrayTypePrefix(qual) then ;
  end;
  if CurTok.Kind = tkIdent then ai := FindArrayType(CurTok.SVal);
  if ai < 0 then begin Result := ParseTypeKind; Exit; end;
  if not ArrTypeIsDyn[ai] and
     ((ArrTypeElemDynDepth[ai] > 0) or
      RowNeedsWrap(IntToTypeKind(ArrTypeElemTk[ai]), ArrTypeElemRec[ai])) then
  begin
    { rows that own references are hidden one-field records here too, as in a
      dynamic array of them }
    LoadWrapElem(RowWrapRec(ai));
    Next;
    Result := tyRecord;
    Exit;
  end;
  if ArrTypeIsDyn[ai] and (ArrTypeElemRowLen[ai] > 0) and (ArrTypeElemWrap[ai] >= REC_UCLASS_BASE) then
  begin
    { `x: array of T2`, T2 = array of T1, T1 a fixed array: the element's own
      elements are rows, hidden records as in a variable of that shape
      bug-p-an-open-array-of-dynamic-arrays-of-rows-is-refused }
    LoadWrapElem(ArrTypeElemWrap[ai]);
    LastOpenDyn := ArrTypeDynDepth[ai];
    if LastOpenDyn <= 0 then LastOpenDyn := 1;
    Next;
    Result := tyRecord;
    Exit;
  end;
  Result := IntToTypeKind(ArrTypeElemTk[ai]);
  LastTypeRecId := ArrTypeElemRec[ai];
  LoadPointeeFromArrType(ai);
  if ArrTypeIsDyn[ai] then
  begin
    LastOpenDyn := ArrTypeDynDepth[ai];
    if LastOpenDyn <= 0 then LastOpenDyn := 1;
  end
  else
  begin
    LastOpenRowLen := ArrTypeHi[ai] - ArrTypeLo[ai] + 1;
    LastOpenRowLo := ArrTypeLo[ai];
    if ArrTypeNDims[ai] >= 2 then LastOpenRowAi := ai + 1;
  end;
  Next;                      { consume the type name }
end;

procedure NoteOpenElem(param: Integer);
{ parameter `param` of the header being parsed is `array of` the element that
  ParseOpenArrayElem just read }
begin
  if (LastOpenRowLen = 0) and (LastOpenDyn = 0) then Exit;
  if OpenElemTop > 255 then Error('too many open array parameters of arrays in one header');
  OpenElemParam[OpenElemTop] := param;
  OpenElemRowLen[OpenElemTop] := LastOpenRowLen;
  OpenElemRowLo[OpenElemTop] := LastOpenRowLo;
  OpenElemDyn[OpenElemTop] := LastOpenDyn;
  Inc(OpenElemTop);
end;

procedure ApplyOpenElems(proc, start, shift: Integer);
{ ...onto the row of the routine; `shift` 1 when Self was put in front }
var i, k: Integer;
begin
  for i := start to OpenElemTop - 1 do
    if OpenElemParam[i] + shift < MAX_PROC_PARAMS then
    begin
      k := proc * MAX_PROC_PARAMS + OpenElemParam[i] + shift;
      ProcParamElemRowLen[k] := OpenElemRowLen[i];
      ProcParamElemRowLo[k] := OpenElemRowLo[i];
      ProcParamElemDynDepth[k] := OpenElemDyn[i];
    end;
  OpenElemTop := start;
end;

function IsNestedTypeTail: Boolean;
{ CurTok is the `is` of `function(...): R is nested`; the caller eats it and the
  word behind it, as it does for `of object` }
begin
  IsNestedTypeTail := False;
  if (CurTok.Kind <> tkIdent) or not CaseEqual(CurTok.SVal, 'is') then Exit;
  if (TokPos >= TokCount) or not TokenCaseEqual(TokPos, 'nested') then Exit;
  NestedTypeSeen := True;
  IsNestedTypeTail := True;
end;

function ParseProcTypeSignature: Integer;
{ `procedure(...)` / `function(...): R` — the SIGNATURE only, from the keyword
  up to (not including) any `of object`. Returns the body-less Procs[] index
  that AliasProcSig / SymProcSig carry so an indirect call `v(args)` marshals
  args and return value through the same machinery as a direct call.

  Extracted from ParseTypeSection's named-alias arm, which was the only place
  that could parse this. That is why `cb: procedure(l: LongInt)` written inline
  — as a record field, a var, or a parameter — was a hard syntax error while the
  identical shape behind a named alias worked: the grammar lived in the naming
  path instead of in the type path.
  bug-a-an-anonymous-procedural-type-is-not-accepted }
var
  mIsFunc, mDoneArgs, mIsByRef, mSawConst, mDoneParam, mIsArr: Boolean;
  mNParams, mStartIdx, mpi, i: Integer;
  mRetType, mTk: TTypeKind;
  { The return shape, in the same twenty locals ParseSubroutine keeps, so the
    shared ParseFuncReturnTypeShape can fill them and every ProcRet* column is
    written from ONE place per path rather than from whichever LastType* channel
    happened to survive. This function had already dropped six of them.
    bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type }
  mRetIsDynArr: Boolean;
  mRetElemTk: TTypeKind;
  mRetDynDepth, mRetElemRec, mRetFixedArrBytes, mRetArrAi: Integer;
  mRetSem, mRetSetEnumId, mRetSetElemTk, mRetStrElemTk, mRetStrCap: Integer;
  mRetRecId, mRetProcSig: Integer;
  mRetPtrElemTk, mRetPtrStrElemTk, mRetPtrElemRec: Integer;
  mRetPtrDepth, mRetPtrBaseTk, mRetPtrBaseRec, mRetPtrAlias: Integer;
  mPNames: array[0..MAX_PROC_PARAMS-1] of AnsiString;
  mPTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  mPTypesRec: array[0..MAX_PROC_PARAMS-1] of Integer;
  mPArr, mPByRef: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPConstPT: array[0..MAX_PROC_PARAMS-1] of Boolean;   { `const` per parameter -- see the note at the row-write below }
  mPDynA: array[0..MAX_PROC_PARAMS-1] of Integer;   { see rmDynA }
  mDyn: Integer;   { ParamNamedArrayType's dynamic depth -- see the note there }
  mSubAi: Integer; mPSubPT: array[0..MAX_PROC_PARAMS-1] of Integer;  { the alias row of a subrange type, else -1 }
  mPStrCapPT: array[0..MAX_PROC_PARAMS-1] of Integer;  { the frozen `string[N]` capacity of each param, 0 = none. See the note at its fill site. }
  { A DEFAULT VALUE per parameter -- the fifth dropped column of this routine,
    and the only one that was not dropped but MISSING: this was the one of the
    four parameter parsers with no ParseParamDefaultValue call at all, so
    `TCb = procedure(n: Integer = 5)` was a hard syntax error (`expected ')'
    before '='`) for every parameter type, while the identical routine, method
    and interface-method declarations compiled.
    bug-p-a-procedural-types-parameter-cannot-carry-a-default-value }
  mPDefaultPT, mPDefaultIsStrPT, mPDefaultIsFloatPT, mPDefaultIsSetPT: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPDefaultValPT: array[0..MAX_PROC_PARAMS-1] of Int64;
  mPDefaultSOffPT, mPDefaultSLenPT: array[0..MAX_PROC_PARAMS-1] of Integer;
  mHasDefaultPT, mDefIsStrPT, mDefIsFloatPT, mDefIsSetPT: Boolean;
  mDefValPT: Int64;
  mDefSOffPT, mDefSLenPT, mOpenStart: Integer;
  mUntyped: Boolean;
  mPUntypedPT: array[0..MAX_PROC_PARAMS-1] of Boolean;
begin
      mIsFunc := (CurTok.Kind = tkFunction);
      Next;
      mOpenStart := OpenElemTop;
      mNParams := 0;
      mRetType := tyInteger;
      { Exactly ParseSubroutine's own initial values -- ParseFuncReturnTypeShape
        only OVERWRITES what the type says, so a `procedure` (no return type at
        all) must leave every column at the same neutral value a routine's does. }
      mRetIsDynArr := False; mRetElemTk := tyUnknown; mRetElemRec := REC_NONE;
      mRetDynDepth := 0;
      mRetFixedArrBytes := 0; mRetArrAi := -1;
      mRetSetEnumId := -1; mRetSetElemTk := 0;
      mRetStrElemTk := 0; mRetStrCap := 0; mRetSem := -1;
      mRetRecId := REC_NONE; mRetProcSig := -1;
      mRetPtrElemTk := Ord(tyUnknown); mRetPtrElemRec := REC_NONE; mRetPtrAlias := -1;
      mRetPtrStrElemTk := 0;
      mRetPtrDepth := 0; mRetPtrBaseTk := Ord(tyUnknown); mRetPtrBaseRec := REC_NONE;
      if CurTok.Kind = tkLParen then
      begin
        Next;
        mDoneArgs := False;
        while (CurTok.Kind <> tkRParen) and not mDoneArgs do
        begin
          mIsByRef := False;
          mSawConst := False;
          if (CurTok.Kind = tkVar) or
             ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'out')) then
          begin mIsByRef := True; Next; end
          else if IsConstParamTok then
          begin mSawConst := True; Next; end;
          mStartIdx := mNParams;
          mDoneParam := False;
          while IsDeclNameTok and not mDoneParam do
          begin
            CheckParamCap(mNParams);
            mPNames[mNParams] := CurTok.SVal; Inc(mNParams); Next;
            if not Eat(tkComma) then mDoneParam := True;
            if CurTok.Kind = tkColon then mDoneParam := True;
          end;
          { `const a, b` with no type, as in a routine's own heading
            bug-p-a-procedural-type-cannot-have-untyped-parameters }
          mUntyped := (CurTok.Kind <> tkColon) and (mIsByRef or mSawConst) and
                      (mNParams > mStartIdx);
          if not mUntyped then Expect(tkColon, ':');
          mIsArr := False;
          mDyn := 0;
          if mUntyped then
          begin
            mIsByRef := True;
            mTk := tyPointer;
            LastTypeRecId := REC_NONE; LastTypePointerElemTk := tyUnknown;
            LastTypePointerElemRec := REC_NONE; LastTypeProcSig := -1;
          end
          else if CurTok.Kind = tkArray then
          begin
            Next; Expect(tkOf, 'of');
            mTk := ParseOpenArrayElem;
            mIsArr := True;
            for i := mStartIdx to mNParams-1 do NoteOpenElem(i);
          end
          { ...and the NAMED array type -- see ParamNamedArrayType. }
          else if ParamNamedArrayType(mTk, mDyn) then
            mIsArr := True
          else
            mTk := ParseTypeKind;
          if mIsArr then mSubAi := -1 else mSubAi := ParamSubAlias(mTk);
          { Default value: `n: Integer = 5` — mirror the three sibling parsers,
            including the open-array refusal flag they pass. `mIsArr and (mDyn
            <= 0)` and not the bare flag: IsArray is true for a NAMED array type
            too, and only the literal `array of` spelling may not carry one. }
          mHasDefaultPT := False; mDefValPT := 0;
          mDefIsStrPT := False; mDefIsFloatPT := False; mDefIsSetPT := False;
          mDefSOffPT := 0; mDefSLenPT := 0;
          if CurTok.Kind = tkEq then
          begin
            Next;
            ParseParamDefaultValue(mTk, Ord(LastTypePointerElemTk), mIsArr and (mDyn <= 0),
                                   mDefValPT, mDefIsStrPT, mDefIsFloatPT,
                                   mDefIsSetPT, mDefSOffPT, mDefSLenPT);
            mHasDefaultPT := True;
          end;
          { A `const` record/variant param is passed by reference — must match
            ParseSubroutine's rule (pasparser_*.inc ~11403) so an INDIRECT call
            through this proc-type marshals the arg the same way the callee
            receives it (else the address/value mismatch segfaults — see
            bug-proc-typed-call-const-record-arg). }
          if mSawConst and ((mTk = tyRecord) or (mTk = tyVariant)) and not mIsArr then
            mIsByRef := True;
          for i := mStartIdx to mNParams-1 do
          begin
            mPTypes[i] := mTk;
            mPTypesRec[i] := LastTypeRecId;
            mPArr[i] := mIsArr;
            mPDynA[i] := mDyn;
            mPByRef[i] := mIsByRef;
            mPConstPT[i] := mSawConst;
            mPUntypedPT[i] := mUntyped;
            mPDefaultPT[i] := mHasDefaultPT;
            mPDefaultValPT[i] := mDefValPT;
            mPDefaultIsStrPT[i] := mDefIsStrPT;
            mPDefaultIsFloatPT[i] := mDefIsFloatPT;
            mPDefaultIsSetPT[i] := mDefIsSetPT;
            mPDefaultSOffPT[i] := mDefSOffPT;
            mPDefaultSLenPT[i] := mDefSLenPT;
            { ...and the frozen CAPACITY of a `string[N]` parameter, which is the
              FOURTH instance of the dropped-field pattern this routine's own
              comments already name three times for the RESULT (the pointee, the
              enum identity, the record id). Same shape, param side: a call
              through `TCb = procedure(st: string[4])` reached the callee holding
              ten characters where fpc 3.2.2 truncates to four, while the DIRECT
              call to the same routine truncated correctly -- so the row that
              could not answer was the procedural type's, not the routine's.
              Read in ParseTypeKind's window, like every other field here.
              bug-p-a-string-n-value-parameter-does-not-truncate-to-its-own-capacity }
            mPStrCapPT[i] := ParamStrCapOf(mTk);
            mPSubPT[i] := mSubAi;
          end;
          if not Eat(tkSemicolon) then mDoneArgs := True;
        end;
        Expect(tkRParen, ')');
      end;
      if mIsFunc then
      begin
        Expect(tkColon, ':');
        ParseFuncReturnTypeShape(mRetType, mRetIsDynArr, mRetDynDepth, mRetElemTk,
                                 mRetElemRec, mRetFixedArrBytes, mRetArrAi,
                                 mRetSem, mRetSetEnumId, mRetSetElemTk, mRetStrElemTk, mRetStrCap,
                                 mRetRecId, mRetProcSig,
                                 mRetPtrElemTk, mRetPtrStrElemTk, mRetPtrElemRec,
                                 mRetPtrDepth, mRetPtrBaseTk, mRetPtrBaseRec, mRetPtrAlias);
      end;
      mpi := RegisterProc('$proctype', mIsFunc, mRetType, mNParams, mPNames, mPTypes);
      ApplyOpenElems(mpi, mOpenStart, 0);
      Procs[mpi].BodyAddr := -1;
      { EVERY ProcRet* COLUMN, FROM THE SHARED PARSE ABOVE -- not one at a time
        from whichever LastType* channel survived. Read the same order
        ParseSubroutine writes them in; a column missing from this block is a
        column a procedural type cannot answer about its own result.

        THE HISTORY IS THE ARGUMENT FOR WRITING IT THIS WAY. This one function
        dropped SIX columns and each was found separately, by its own
        silent-wrong-value bug, over five weeks:

          StrElemTk   `AnsiString(fp(...))` mis-lowered -- a PAnsiChar result
                      left ProcRetPtrElemTk at tyUnknown so IsNodePChar could
                      not tell an indirect call returns char*.
                      bug-pascal-ansistring-cast-of-fnptr-call-result
          EnumId      `Writeln(fp(1))` printed 1 where fpc prints cGreen, while
                      the DIRECT call printed cGreen on both. A call node has no
                      symbol and no field to ask, so the callee row is the only
                      place the identity can live.
          RecId       `h.fn(8).c` resolved REC_NONE, found no field, and applied
                      `.c` at OFFSET 0: 8 where fpc prints 24. It did not
                      refuse -- it answered. `r := h.fn(8)` was correct
                      throughout because the DESTINATION carries the record
                      there and nothing has to ask the signature.
                      bug-p-member-access-on-a-procedural-variable-call-result-is-rejected
          ProcSig     `fo()(41)` refused outright where fpc answers 42.
          IsDynArray/DynDepth/ElemTk/ElemRec and FixedArrBytes/ArrAi
                      `fp(3)[2]` and `fq(4)[2]` refused with `expected ")"
                      before "["` where fpc answers 14 and 12. These six needed
                      the array-return PARSE this path did not have, which is
                      why they outlived the other four: the column was not
                      merely unwritten, the value was unobtainable.

        A CENSUS FOUND THE LAST SIX, NOT A REPORT (2026-09-04, after the third
        dropped field in a row): ParseSubroutine fills all 17, the three
        declaration paths here filled the same 11 and dropped the same 6. The
        one row the census cleared is worth keeping -- RecId on
        ParseRecordMethodDecl is NOT reachable, because a record method's row is
        filled again when its BODY goes through ParseSubroutine, and only a
        declaration-ONLY routine (an interface method) stays unfilled. A real
        asymmetry in the matrix that is not a defect.

        Sharing the parse is what closes the class rather than the seventh
        instance of it. }
      ProcRetIsDynArray[mpi] := mRetIsDynArr;
      ProcRetDynDepth[mpi] := mRetDynDepth;
      ProcRetFixedArrBytes[mpi] := mRetFixedArrBytes;
      ProcRetArrAi[mpi] := mRetArrAi;
      ProcRetElemTk[mpi] := mRetElemTk;
      ProcRetElemRec[mpi] := mRetElemRec;
      ProcRetSetEnumId[mpi] := mRetSetEnumId;
      ProcRetSetElemTk[mpi] := mRetSetElemTk;
      ProcRetStrElemTk[mpi] := mRetStrElemTk;
      ProcRetStrCap[mpi] := mRetStrCap;
      ProcRetSemId[mpi] := mRetSem;
      ProcRetRecId[mpi] := mRetRecId;
      ProcRetProcSig[mpi] := mRetProcSig;
      ProcRetPtrElemTk[mpi] := mRetPtrElemTk;
      ProcRetPtrAlias[mpi] := mRetPtrAlias;
      ProcRetPtrElemStrTk[mpi] := mRetPtrStrElemTk;
      ProcRetPtrElemRec[mpi] := mRetPtrElemRec;
      ProcRetPtrDepth[mpi] := mRetPtrDepth;
      ProcRetPtrBaseTk[mpi] := mRetPtrBaseTk;
      ProcRetPtrBaseRec[mpi] := mRetPtrBaseRec;
      for i := 0 to mNParams-1 do
      begin
        if i < MAX_PROC_PARAMS then ProcParamFixedArr[mpi * MAX_PROC_PARAMS + i] := mPArr[i] and (mPDynA[i] < 0);
        if (i < MAX_PROC_PARAMS) and mPArr[i] and (mPDynA[i] < 0) then ProcParamArrAi[mpi * MAX_PROC_PARAMS + i] := -mPDynA[i];
        Procs[mpi].Params[i].IsArray := mPArr[i];
        Procs[mpi].Params[i].IsRef := mPByRef[i] or ParamGoesByAddress(mPTypes[i], mPTypesRec[i], mPArr[i]);
        { ...and ProcParamExplicitByRef, the column that tells a genuine source-level
      `var`/`out`/`const` from a parameter the >8-byte record ABI promoted to
      by-ref on its own. NONE of the four parameter parsers in this file wrote
      it; only ParseSubroutine did. A method is declared TWICE -- class body plus
      implementation header -- and the header goes through ParseSubroutine, so
      the row was repaired for every method with a body and stayed False for the
      three declarations that have no implementation header: an interface
      method, a `virtual; abstract` method, and a procedural TYPE.
      MEASURED 2026-09-06: `procedure Bump(var r: TBig)` with a 24-byte record,
      one file, six receivers -- pxx 301/401/1/1/501/1 against fpc
      301/401/101/201/501/401. ir.inc's by-ref arm reads the False and takes the
      private-copy path meant for an ABI-promoted by-value param, so THE
      CALLEE'S WRITE GOES TO A TEMP AND THE CALLER'S RECORD IS NEVER TOUCHED.
      No crash, no diagnostic, a plausible value.
      ProcParamIsConst goes with it and is not optional: symtab.inc's
      ByRefArgNeedsLvalue asks `ExplicitByRef and not IsConst`, so writing one
      without the other turns a `const` record parameter -- which carries
      by-ref for exactly the ABI reason above -- into one that refuses a
      non-lvalue argument.
      bug-p-a-var-record-parameters-write-back-is-dropped-for-every-declaration-that-has-no-implementation-header }
        if i < MAX_PROC_PARAMS then
        begin
          ProcParamExplicitByRef[mpi * MAX_PROC_PARAMS + i] := mPByRef[i];
          ProcParamIsConst[mpi * MAX_PROC_PARAMS + i] := mPConstPT[i];
          ProcParamUntyped[mpi * MAX_PROC_PARAMS + i] := mPUntypedPT[i];
        end;
        if (i < MAX_PROC_PARAMS) and mPDefaultPT[i] then
        begin
          ProcParamHasDefault[mpi * MAX_PROC_PARAMS + i] := True;
          ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + i] := mPDefaultValPT[i];
          ProcParamDefaultIsStr[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsStrPT[i];
          ProcParamDefaultIsFloat[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsFloatPT[i];
          ProcParamDefaultIsSet[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsSetPT[i];
          ProcParamDefaultSOff[mpi * MAX_PROC_PARAMS + i] := mPDefaultSOffPT[i];
          ProcParamDefaultSLen[mpi * MAX_PROC_PARAMS + i] := mPDefaultSLenPT[i];
        end;
        if (i < MAX_PROC_PARAMS) and (mPDynA[i] > 0) then
          ProcParamDynDepth[mpi * MAX_PROC_PARAMS + i] := mPDynA[i];
        { ...and the parameter's class/record id, which this path COMPUTED into
          mPTypesRec above and then dropped -- the same dropped-field pattern as
          the return type just above and as the interface-method path. It was
          invisible while nothing asked a signature what record a parameter is,
          and it stopped being invisible the moment Arg32Class started asking:
          an unwritten ProcParamRecId is not an error, it is a leftover, so the
          band test `RecSize(...) in 5..8` answered about SOME OTHER record.
          MEASURED on riscv32 before this line existed: every by-value record
          argument through an indirect call classified as the 8-byte pair, so
          the 4-, 12- and 16-byte rows of
          test_byvalue_record_param_every_call_shape each lost the argument
          after the record -- all three exactly one word out of place. }
        if i < MAX_PROC_PARAMS then
          ProcParamRecId[mpi * MAX_PROC_PARAMS + i] := mPTypesRec[i];
        { ...and the frozen `string[N]` CAPACITY, the same dropped field one
          type family over and in the loop the RecId note above was written
          for. `TCb = procedure(st: string[4])` left ProcParamStrCap at 0, so
          the by-value copy at an indirect call sized its temp 255 and the
          callee received TEN characters where fpc 3.2.2 truncates to four --
          while the DIRECT call to the same routine truncated correctly, which
          is the tell that the row and not the clamp was wrong. The census note
          above says a procedural type's row dropped six columns for the
          RESULT; this is the param side of the same accounting.
          bug-p-a-string-n-value-parameter-does-not-truncate-to-its-own-capacity }
        if i < MAX_PROC_PARAMS then
          ProcParamStrCap[mpi * MAX_PROC_PARAMS + i] := mPStrCapPT[i];
          ProcParamSubAi[mpi * MAX_PROC_PARAMS + i] := mPSubPT[i];
      end;
  Result := mpi;
end;

procedure EatProcTypeCallConv(mpi: Integer);
{ Optional calling-convention directive on a procedural type
  (`T = function(...): R; cdecl;`). Shared by the named and anonymous forms.

  ACCEPTS every spelling IsCallConvName knows. This was the last of the four
  directive positions still hard-coding `cdecl` alone, so `stdcall` on a
  procedural type was a parse error while the same word one line lower inside a
  class body was fine — which spelling worked depended on where it was written
  (compat-pascal-calling-convention-directives-uneven).

  Only `cdecl` MARKS anything: it makes the signature C-ABI so an indirect call
  through a value of this type marshals System V, which is what a dlsym'd C
  function needs, and it is the one spelling whose meaning pxx models. The rest
  are decoration — a calling convention is the target's, and on the targets pxx
  has there is no second one to name. `register` in particular must NOT become
  C-ABI: it is FPC's own convention, not C's. Whether `stdcall` and `safecall`
  should mark anything is a question a real Windows target answers, not this
  one (feature-port-windows-pe). --os=nt answers it for `stdcall`: there a
  stdcall routine's body is C-ABI (its addresses are Windows callbacks
  through winabi's adapter, which calls SysV), so a stdcall procedural type
  is C-ABI too, or the address would not fit the type. }
begin
  if (CurTok.Kind = tkSemicolon) and (TokPos < TokCount) and
     (Tokens[TokPos].Kind = tkIdent) and IsCallConvName(GetTokenStr(TokPos)) then
  begin
    if TokenCaseEqual(TokPos, 'cdecl') then
    begin
      ProcCdecl[mpi] := True;
      if TargetSelectsCdecl then
      begin
        NoteCdeclConstRecs(mpi, TokPos);
        SetCdeclRecParams(mpi);
      end;
    end;
    if TokenCaseEqual(TokPos, 'stdcall') and (TargetKernel = KERNEL_WINDOWS) and
       TargetSelectsCdecl then ProcCdecl[mpi] := True;
    Next;   { consume ';' }
    Next;   { consume the directive }
  end
  else if PasSourceNow and (CurTok.Kind = tkSemicolon) and (TokPos + 1 < TokCount) and
          (Tokens[TokPos].Kind = tkIdent) and (Tokens[TokPos + 1].Kind = tkSemicolon) and
          (TokenCaseEqual(TokPos, 'far') or TokenCaseEqual(TokPos, 'near')) then
  begin   { 16-bit words: bug-p-far-behind-a-procedural-type }
    Next;
    Next;
  end;
  { `; varargs;`, `; deprecated;` behind it
    bug-p-varargs-and-hints-behind-a-procedural-type }
  if PasSourceNow then
    while (CurTok.Kind = tkSemicolon) and (TokPos + 2 < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
          ((Tokens[TokPos + 1].Kind = tkSemicolon) or
           ((Tokens[TokPos + 1].Kind = tkString) and (Tokens[TokPos + 2].Kind = tkSemicolon))) and
          (TokenCaseEqual(TokPos, 'varargs') or IsHintDirectiveName(GetTokenStr(TokPos))) do
    begin
      Next;
      Next;
      if CurTok.Kind = tkString then Next;
    end;
end;

{ A `property` declaration, wherever it appears.

  ONE PARSER FOR TWO DECLARATION FORMS. This was ~170 lines inline in the CLASS
  body loop, so an INTERFACE body -- parsed by a different routine a thousand
  lines up -- simply had no arm for `property` at all: the member loop accepted
  only `procedure`/`function`, a `property` ended the loop, and the following
  `Expect(tkEnd)` reported `expected 'end' before 'property'` at the property's
  line. FPC's own IEnumerator and fcl-xml's IXmlLineInfo both declare properties
  on interfaces, so the whole DOM corpus stopped on it.

  Writing a second, smaller parser for the interface case was the obvious move
  and is the one normalise-dont-special-case.md exists to refuse: interface
  properties take `index`, `default`, hint directives and inherited
  redeclaration exactly as class properties do, and the second path is the one
  that stays broken. Extracted verbatim instead -- no behaviour change for the
  class case, which is what makes it reviewable.

  `ci` is the class-like type (a class OR an interface -- interfaces live in the
  same UCls tables). An interface has no FIELDS, so FindUField always misses and
  a read/write name always lands in the METHOD slot, which is the correct
  reading for an interface property with no further work.
  bug-p-a-property-in-an-interface-declaration-is-rejected }
procedure ParsePropertyTailDirectives(ci: Integer; var isDefaultIndexed: Boolean; isClassProp: Boolean);
{ Everything a property declaration may carry after its accessors: `stored`,
  `default <value>` / `nodefault`, and the hint directives. One copy, called from
  both the ordinary and the REDECLARATION branch of ParsePropertyDecl, which had
  written the `default` arm and the hint loop out twice and had the same bug in
  both.

  `default` IS TWO UNRELATED CLAUSES SHARING ONE KEYWORD, and one arm served
  both:

    property Items[i: Integer]: Integer read GetItem; default;   THE default
                                                                 indexed property
    property Depth: Integer read FDepth write FDepth default 16; an RTTI/streaming
                                                                 default VALUE

  Only the first may set propIsDefault. The second was setting it too, so a class
  that declared a value clause BEFORE a genuine indexed `default;` had the slot
  stolen: `t[2]` was refused with `default property is write-only` where fpc 3.2.2
  prints 100. ORDER-DEPENDENT -- write the indexed property first and both print
  100 -- so a probe that declares them in the natural order sees nothing. Even
  with no indexed property in the class at all the flag is visible: `t[0]` said
  `default property is write-only` where fpc says `No default property available`.
  pxx believes a default indexed property EXISTS.
  bug-p-a-property-default-value-clause-is-read-as-the-default-indexed-property-marker

  THE VALUE IS A CONSTANT EXPRESSION AND WAS A LITERAL. `default DefaultDepth` and
  `default DefaultDepth + 1` were refused with `expected ':' before ';'` -- fpc's
  own pscanner.pp:893 uses the named-constant form. `nodefault` was refused
  outright. The value goes to TPropInfo.Default (StorePropTail).

  `stored` decides whether a streaming system writes a property out, so its
  consumer is lib/pcl and any .lfm round-trip. It takes ONE token -- a constant, a
  field name, or a parameterless boolean method name -- which
  goes to TPropInfo.StoredProc.
  feature-p-a-property-stored-clause-is-not-supported

  WHY `default 16` APPEARED TO WORK WHILE `default DefaultDepth` WAS A HARD ERROR,
  measured 2026-09-06 rather than reasoned: the class-member loop ends in a
  catch-all `else Next`, which SILENTLY SKIPS any token it does not recognise.
  `property Depth: Integer read FDepth write FDepth default 16 77 88 99;`
  compiles clean today. A NAME, though, takes the loop's tkIdent branch and is
  parsed as a field declaration, which demands a ':'. One missing arm, and which
  spelling you probe decides whether you see a bug at all. The catch-all is its
  own defect and is filed rather than changed here, because what legitimately
  reaches it has not been counted. }
var v: Int64; k: Integer; mask: array[0..31] of Byte;
begin
  PropTailStored := -1; PropTailHasDef := -1; PropTailDef := 0;
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'stored') then
  begin
    { A CLASS PROPERTY CANNOT BE STORED, and that is the SAME RULE as the
      `published` refusal in the member loop rather than a second one. A class
      property has no instance, so nothing about streaming applies to it --
      which is why fpc refuses both spellings and why the two fpc-testsuite
      %FAIL rows say it in one sentence twice:

        tclass14a  "class properties are not for sreaming therefore 'stored'
                    is not supported"
        tclass14b  "class properties are not for sreaming therefore publishing
                    them is not supported"

      We already implemented the `published` half (`a class property cannot be
      published`, the member loop's `class property` arm) and would have
      accepted this one, which is one concept on two paths with the second left
      broken -- normalise-dont-special-case. THE ARGUMENT IS INTERNAL
      CONSISTENCY, NOT FPC PARITY: us accepting what fpc rejects is not a defect
      by itself, and without the sibling arm already in the tree this would have
      stayed a divergence we chose. frankS found the sibling.

      Wording deliberately mirrors the other arm so the two read as one rule.
      feature-p-a-property-stored-clause-is-not-supported }
    if isClassProp then
      Error('a class property cannot be stored');
    Next;
    if CurTok.Kind = tkSemicolon then
      Error('"stored" needs a constant, a field name or a parameterless boolean method')
    else if (CurTok.Kind = tkIdent) and
            ((FindUField(ci, CurTok.SVal) >= 0) or (FindUMeth(ci, CurTok.SVal) >= 0)) then
    begin
      PropTailStored := 2;
      PropTailStOff := Tokens[TokPos-1].SOffset;
      PropTailStLen := Tokens[TokPos-1].SLen;
      Next;
    end
    else
      PropTailStored := Ord(ConstEval = 0);
    Eat(tkSemicolon);
  end;
  Eat(tkSemicolon);
  if CurTok.Kind = tkDefault then
  begin
    Next;
    if CurTok.Kind = tkSemicolon then
    begin
      isDefaultIndexed := True;     { `default;` -- the indexed marker, the ONLY
                                      spelling that may set this }
      Eat(tkSemicolon);
    end
    else
    begin
      PropTailHasDef := 1;          { `default <const expr>` -- a VALUE }
      if (CurTok.Kind = tkLBrack) or
         ((CurTok.Kind = tkIdent) and (FindSetConst(CurTok.SVal) >= 0)) then
      begin
        { a set expression: its first 32 members, as fpc has it
          bug-p-a-named-set-is-refused-as-the-default-of-a-property }
        ConstSetMask(mask);
        v := 0;
        for k := 3 downto 0 do v := v * 256 + mask[k];
      end
      else v := ConstEval;
      PropTailDef := LongInt(v and $FFFFFFFF);
      Eat(tkSemicolon);
    end;
  end
  else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'nodefault') then
  begin
    Next;
    PropTailHasDef := 0;
    Eat(tkSemicolon);
  end;
  { Trailing hint directives -- `property Tests: TFPList read FTests;
    deprecated;` (fpcunit). Parse-and-ignore, like the method path: they only
    drive an FPC warning. Unconsumed, `deprecated` was read as the next FIELD
    name and demanded a ':'. `deprecated` may carry a message literal. }
  while (CurTok.Kind = tkIdent) and
        (CaseEqual(CurTok.SVal, 'deprecated') or
         CaseEqual(CurTok.SVal, 'platform') or
         CaseEqual(CurTok.SVal, 'experimental') or
         CaseEqual(CurTok.SVal, 'unimplemented')) do
  begin
    if CaseEqual(CurTok.SVal, 'deprecated') and (TokPos < TokCount) and
       (Tokens[TokPos].Kind = tkString) then
      Next; { skip the message literal (consumed by the Next below) }
    Next;
    Eat(tkSemicolon);
  end;
end;

procedure StorePropTail(pri: Integer);
{ the `stored` and `default` clauses just read, into property row pri }
begin
  if PropTailStored >= 0 then
  begin
    UPropStored[pri] := PropTailStored;
    UPropStOff[pri] := PropTailStOff; UPropStLen[pri] := PropTailStLen;
  end;
  if PropTailHasDef = 1 then UPropDef[pri] := PropTailDef
  else if PropTailHasDef = 0 then UPropDef[pri] := -2147483647 - 1;
end;

procedure ParseAccessorPath(ci: Integer; const first: AnsiString; var nOff, nLen: Integer);
{ `read FPos.X`, `write FList[1]`: an accessor that is a field IN the field
  `first`, whose name was just consumed. The whole path becomes a row of its own
  -- its text the name, the inner field's type, the summed offset -- in a hidden
  record beside the class (UClsAccPaths), so every reader of the accessor finds
  it by name like any field, and nothing that walks the class's fields counts
  the storage twice. feature-p-a-property-accessor-may-be-a-path }
var src, off, rec, es, acc, row, own: Integer; k, lo: Int64; txt, last: AnsiString; elem: Boolean;
begin
  src := FindUField(ci, first);
  off := UFldOff_[src];
  txt := first; last := first; own := REC_UCLASS_BASE + ci;
  elem := False;
  while (CurTok.Kind = tkDot) or (CurTok.Kind = tkLBrack) do
  begin
    if CurTok.Kind = tkDot then
    begin
      Next;
      rec := UFldRec_[src];
      if (IntToTypeKind(UFldTk[src]) <> tyRecord) or (UFldIsArray[src] and (not elem)) or (rec < REC_UCLASS_BASE) then
        Error('a property accessor path goes through records and fixed arrays: ' + txt);
      if CurTok.Kind <> tkIdent then Error('expected a field name after ' + txt);
      own := rec; last := CurTok.SVal;
      txt := txt + '.' + CurTok.SVal;
      src := FindUField(rec - REC_UCLASS_BASE, CurTok.SVal);
      if src < 0 then Error('property accessor: unknown field ' + txt);
      off := off + UFldOff_[src];
      elem := False;
      Next;
    end
    else
    begin
      if elem or (not UFldIsArray[src]) or (UFldDynDepth[src] <> 0) or (UFldElemDynDepth[src] <> 0) or
         (UFldArrLen[src] <= 0) or (UFldArrNDims[src] > 1) then
        Error('a property accessor path indexes a one-dimensional fixed array: ' + txt);
      Next;
      k := ConstEval;
      Expect(tkRBrack, ']');
      lo := UFldArrDimLo[src * MAX_ARR_DIMS];
      if (k < lo) or (k >= lo + UFldArrLen[src]) then Error('property accessor: index out of range in ' + txt);
      es := RecFieldByteSize(own, last) div UFldArrLen[src];
      off := off + Integer(k - lo) * es;
      txt := txt + '[' + AIntToStr(k) + ']';
      elem := True;
    end;
  end;
  nOff := NestStrOff(txt);
  nLen := Length(txt);
  if FindUField(ci, txt) >= 0 then Exit;   { the `read` half made it }
  if UClsAccPaths[ci] = 0 then
  begin
    acc := AddUClass(0, 0);
    UClsIsRecord[acc] := True;
    UClsAccPaths[ci] := acc;
  end;
  acc := UClsAccPaths[ci];
  AddUField(acc, nOff, nLen, off, UFldTk[src], UFldRec_[src]);
  row := UFldCount - 1;
  CopyUField(row, src);
  UFldNOff[row] := nOff; UFldNLen[row] := nLen; UFldOff_[row] := off;
  if elem then
  begin
    UFldIsArray[row] := False;
    UFldArrLen[row] := 1;
    UFldArrNDims[row] := 0;
    UFldProcSig[row] := UFldElemProcSig[row];
  end;
end;

procedure DelegateInterface(ci, intf: Integer; const prop: AnsiString);
{ `property P: I read FP implements I;`: a function and a procedure that hand
  Self.P out as I. Declared by tokens spliced in front of the current one; the
  bodies wait in DelegToks. An object of the class converted to I IS Self.P
  then, as in fpc: the object itself is not counted.
  feature-p-a-property-may-implement-an-interface }
var toks: array of TRawToken; n, ln, i: Integer; fn, pr: AnsiString;

  procedure Tok(k: TTokenKind; const txt: AnsiString);
  begin
    if n >= Length(toks) then SetLength(toks, n * 2 + 64);
    toks[n].Kind := k; toks[n].IVal := 0; toks[n].Line := ln; toks[n].SOffset := 0; toks[n].SLen := Length(txt);
    if txt <> '' then toks[n].SOffset := NestStrOff(txt);
    Inc(n);
  end;

  procedure Qual(c: Integer);
  { a class row's name, dots as tokens }
  var i: Integer; nm, part: AnsiString;
  begin
    nm := GetTokenStrFromRaw(UClsNOff[c], UClsNLen[c]);
    part := '';
    for i := 1 to Length(nm) do
      if nm[i] = '.' then begin Tok(tkIdent, part); Tok(tkDot, '.'); part := ''; end
      else AppendChar(part, nm[i]);
    Tok(tkIdent, part);
  end;

  procedure Headers(bodies: Boolean);
  begin
    Tok(tkFunction, 'function');
    if bodies then begin Qual(ci); Tok(tkDot, '.'); end;
    Tok(tkIdent, fn); Tok(tkColon, ':'); Qual(intf); Tok(tkSemicolon, ';');
    if bodies then
    begin
      Tok(tkBegin, 'begin'); Tok(tkIdent, 'Result'); Tok(tkAssign, ':='); Tok(tkIdent, 'Self'); Tok(tkDot, '.');
      Tok(tkIdent, prop); Tok(tkSemicolon, ';'); Tok(tkEnd, 'end'); Tok(tkSemicolon, ';');
    end;
    Tok(tkProcedure, 'procedure');
    if bodies then begin Qual(ci); Tok(tkDot, '.'); end;
    Tok(tkIdent, pr); Tok(tkLParen, '('); Tok(tkVar, 'var'); Tok(tkIdent, '$r'); Tok(tkColon, ':'); Qual(intf);
    Tok(tkRParen, ')'); Tok(tkSemicolon, ';');
    if bodies then
    begin
      Tok(tkBegin, 'begin'); Tok(tkIdent, '$r'); Tok(tkAssign, ':='); Tok(tkIdent, 'Self'); Tok(tkDot, '.');
      Tok(tkIdent, prop); Tok(tkSemicolon, ';'); Tok(tkEnd, 'end'); Tok(tkSemicolon, ';');
    end;
  end;

begin
  ln := CurTok.Line;
  fn := '$dlf_' + prop + '_' + AIntToStr(intf);
  pr := '$dlp_' + prop + '_' + AIntToStr(intf);
  if DelegCount >= Length(DelegCls) then
  begin
    SetLength(DelegCls, DelegCount * 2 + 8);
    SetLength(DelegIntf, DelegCount * 2 + 8);
    SetLength(DelegFn, DelegCount * 2 + 8);
    SetLength(DelegPr, DelegCount * 2 + 8);
  end;
  DelegCls[DelegCount] := ci; DelegIntf[DelegCount] := intf;
  DelegFn[DelegCount] := fn; DelegPr[DelegCount] := pr;
  Inc(DelegCount);
  n := 0;
  Headers(False);
  InsertTokens(TokPos - 1, toks, n);
  Dec(TokPos);
  Next;
  n := 0;
  Headers(True);
  if DelegTokCount + n > Length(DelegToks) then SetLength(DelegToks, (DelegTokCount + n) * 2);
  for i := 0 to n - 1 do DelegToks[DelegTokCount + i] := toks[i];
  Inc(DelegTokCount, n);
end;

function DelegRowFor(ci, intf: Integer): Integer;
{ the `implements` of class ci that covers intf: for the interface itself, else
  for a descendant of it; -1 = none }
var i, c: Integer;
begin
  for i := 0 to DelegCount - 1 do
    if (DelegCls[i] = ci) and (DelegIntf[i] = intf) then begin DelegRowFor := i; Exit; end;
  DelegRowFor := -1;
  { IUnknown is the object's own, not that of the property's
    bug-p-as-iunknown-of-a-class-with-implements-answers-the-delegate }
  if CaseEqual(GetTokenStrFromRaw(UClsNOff[intf], UClsNLen[intf]), 'IInterface') and
     (FindUMeth(ci, '_AddRef') >= 0) then Exit;
  for i := 0 to DelegCount - 1 do
    if DelegCls[i] = ci then
    begin
      c := DelegIntf[i];
      while (c >= 0) and (c <> intf) do c := UClsParent[c];
      if c = intf then begin DelegRowFor := i; Exit; end;
    end;
  DelegRowFor := -1;
end;

procedure ParsePropertyDecl(ci: Integer; curPublished: Integer; isClassProp: Boolean);
var
  propName, readName, writeName: AnsiString;
  pnOff, pnLen, rnOff, rnLen, wnOff, wnLen: Integer;
  rFOff, rFLen, rMOff, rMLen, wFOff, wFLen, wMOff, wMLen: Integer;
  propTk: TTypeKind;
  propRec, propEnumId, propSetEnumId, propIndexVal, propBase, i: Integer;
  propTyTok, propTiCat, propTiKey: Integer;
  propTyName: AnsiString;
  propIsIndexed, propIsDefault, propHasIndex, propRedecl: Boolean;
  idxCnt: Integer; idxSig: Int64;
  implIntf: array[0..15] of Integer; implCnt: Integer;   { `implements I1, I2` }

  procedure ReadAccessors;
  { `read X write Y` }
  begin
    rFOff := 0; rFLen := 0;
    rMOff := 0; rMLen := 0;
    wFOff := 0; wFLen := 0;
    wMOff := 0; wMLen := 0;

    if CurTok.Kind = tkRead then
    begin
      Next;
      if CurTok.Kind <> tkIdent then Error('expected read field or method name');
      readName := CurTok.SVal;
      rnOff := Tokens[TokPos-1].SOffset;
      rnLen := Tokens[TokPos-1].SLen;
      Next;
      if FindUField(ci, readName) >= 0 then
      begin
        if (CurTok.Kind = tkDot) or (CurTok.Kind = tkLBrack) then ParseAccessorPath(ci, readName, rnOff, rnLen);
        rFOff := rnOff; rFLen := rnLen;
      end
      else
      begin
        rMOff := rnOff; rMLen := rnLen;
      end;
    end;

    if CurTok.Kind = tkwrite then
    begin
      Next;
      if CurTok.Kind <> tkIdent then Error('expected write field or method name');
      writeName := CurTok.SVal;
      wnOff := Tokens[TokPos-1].SOffset;
      wnLen := Tokens[TokPos-1].SLen;
      Next;
      if FindUField(ci, writeName) >= 0 then
      begin
        if (CurTok.Kind = tkDot) or (CurTok.Kind = tkLBrack) then ParseAccessorPath(ci, writeName, wnOff, wnLen);
        wFOff := wnOff; wFLen := wnLen;
      end
      else
      begin
        wMOff := wnOff; wMLen := wnLen;
      end;
    end;
  end;

begin
  Next;
  if not IsMemberNameTok then Error('expected property name');
  propName := GetTokenStr(TokPos - 1);   { keyword-token names (ParamCount) carry no SVal }
  pnOff := Tokens[TokPos-1].SOffset;
  pnLen := Tokens[TokPos-1].SLen;
  Next;
  { Indexed (array) property: `property Items[i: TIdx]: T ...`. The index
    parameter's name/type are defined by the accessor signature, so the
    declaration clause is parsed and discarded; we only mark the property
    indexed so accesses pass the subscript as an extra accessor arg. }
  propIsIndexed := False;
  propIsDefault := False;

  { `property Items;` / `property Items; default;` -- a REDECLARATION of an
    INHERITED property. FPC lets a descendant re-expose an ancestor's property by
    naming it alone, optionally adding a directive (fpjson's TJSONArray does
    exactly `property Items;default;` to make the inherited indexed property the
    class's default one). No type, no accessors: everything comes from the
    ancestor.

    Re-register it on THIS class with the ancestor's accessors copied, rather
    than just letting FindUProp find the ancestor's entry -- because the point of
    the redeclaration is usually to CHANGE something (here, `default`), and that
    change must not be written onto the ancestor's row. }
  propRedecl := (CurTok.Kind <> tkColon) and (CurTok.Kind <> tkLBrack);
  if propRedecl then
  begin
    { `property P write SetP;`, `property P stored False;`: what is given here
      replaces the ancestor's
      bug-p-a-redeclared-property-takes-no-accessors-or-stored-clause }
    ReadAccessors;
    Eat(tkSemicolon);
    ParsePropertyTailDirectives(ci, propIsDefault, isClassProp);

    propBase := FindUProp(ci, propName);
    if propBase < 0 then
      Error('redeclared property has no ancestor declaration: ' + propName);
    i := AddUProperty(ci, pnOff, pnLen, UPropTk[propBase], UPropRec[propBase]);
    UPropReadFOff[i] := UPropReadFOff[propBase]; UPropReadFLen[i] := UPropReadFLen[propBase];
    UPropReadMOff[i] := UPropReadMOff[propBase]; UPropReadMLen[i] := UPropReadMLen[propBase];
    UPropWriteFOff[i] := UPropWriteFOff[propBase]; UPropWriteFLen[i] := UPropWriteFLen[propBase];
    UPropWriteMOff[i] := UPropWriteMOff[propBase]; UPropWriteMLen[i] := UPropWriteMLen[propBase];
    if (rFLen > 0) or (rMLen > 0) then
    begin
      UPropReadFOff[i] := rFOff; UPropReadFLen[i] := rFLen;
      UPropReadMOff[i] := rMOff; UPropReadMLen[i] := rMLen;
    end;
    if (wFLen > 0) or (wMLen > 0) then
    begin
      UPropWriteFOff[i] := wFOff; UPropWriteFLen[i] := wFLen;
      UPropWriteMOff[i] := wMOff; UPropWriteMLen[i] := wMLen;
    end;
    UPropPub[i] := curPublished;
    UPropEnumId[i] := UPropEnumId[propBase];
    UPropSetEnumId[i] := UPropSetEnumId[propBase];
    UPropTiCat[i] := UPropTiCat[propBase]; UPropTiKey[i] := UPropTiKey[propBase];
    UPropIsIndexed[i] := UPropIsIndexed[propBase];
    UPropIdxCnt[i] := UPropIdxCnt[propBase]; UPropIdxSig[i] := UPropIdxSig[propBase];
    UPropIsDefault[i] := propIsDefault or UPropIsDefault[propBase];
    UPropHasIndex[i] := UPropHasIndex[propBase];
    UPropIndexVal[i] := UPropIndexVal[propBase];
    UPropDef[i] := UPropDef[propBase]; UPropStored[i] := UPropStored[propBase];
    UPropStOff[i] := UPropStOff[propBase]; UPropStLen[i] := UPropStLen[propBase];
    StorePropTail(i);
  end
  else
  begin
  idxCnt := 0; idxSig := 0;
  if CurTok.Kind = tkLBrack then
  begin
    propIsIndexed := True;
    ParsePropIndexDecl(idxCnt, idxSig);
  end;
  Expect(tkColon, ':');
  LastTypeSetEnumId := -1;
  propTyTok := TokPos;
  propTyName := GetTokenStr(TokPos - 1);
  propTk := ParseTypeKind;
  propRec := LastTypeRecId;
  propEnumId := LastTypeSemId;
  propSetEnumId := LastTypeSetEnumId;
  if TokPos <> propTyTok + 1 then propTyName := '';
  PropTypeInfoReq(propTyName, propTk, propRec, propEnumId, propTiCat, propTiKey);

  { `index N` — a COMPILE-TIME constant handed to the accessor as its first
    argument, so several properties can share one getter/setter. Distinct from an
    indexed property, whose index is a runtime subscript. }
  propHasIndex := False;
  propIndexVal := 0;
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'index') then
  begin
    Next;
    propIndexVal := ConstEval;
    propHasIndex := True;
  end;

  ReadAccessors;

  implCnt := 0;
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'implements') then
    repeat
      Next;
      if implCnt > High(implIntf) then Error('implements: too many interfaces');
      implIntf[implCnt] := FindUClass(CurTok.SVal);
      if implIntf[implCnt] >= 0 then
        if not UClsIsInterface[implIntf[implCnt]] then implIntf[implCnt] := -1;
      if implIntf[implCnt] < 0 then Error('implements: not an interface: ' + CurTok.SVal);
      Inc(implCnt);
      Next;
    until CurTok.Kind <> tkComma;
  ParsePropertyTailDirectives(ci, propIsDefault, isClassProp);
  i := AddUProperty(ci, pnOff, pnLen, Ord(propTk), propRec);
  UPropReadFOff[i] := rFOff; UPropReadFLen[i] := rFLen;
  UPropReadMOff[i] := rMOff; UPropReadMLen[i] := rMLen;
  UPropWriteFOff[i] := wFOff; UPropWriteFLen[i] := wFLen;
  UPropWriteMOff[i] := wMOff; UPropWriteMLen[i] := wMLen;
  UPropPub[i] := curPublished;
  UPropEnumId[i] := propEnumId;
  UPropSetEnumId[i] := propSetEnumId;
  UPropTiCat[i] := propTiCat; UPropTiKey[i] := propTiKey;
  UPropIsIndexed[i] := propIsIndexed;
  UPropIdxCnt[i] := idxCnt; UPropIdxSig[i] := idxSig;
  UPropIsDefault[i] := propIsDefault;
  UPropHasIndex[i] := propHasIndex;
  UPropIndexVal[i] := propIndexVal;
  { without a clause: 0 for a string or a real, as in fpc }
  if not ((propTk in [tyString, tyAnsiString]) or TypeIsFrozenString(propTk) or TypeIsFloat(propTk)) then UPropDef[i] := -2147483647 - 1;
  StorePropTail(i);
  for i := 0 to implCnt - 1 do DelegateInterface(ci, implIntf[i], propName);
  end;   { close the non-redeclaration branch }
end;

procedure ParseHelperAncestor(ci: Integer);
{ `type helper(TBase) for T`: the members of another helper come along.
  bug-p-a-type-helper-with-an-ancestor-is-refused }
var p: Integer;
begin
  if CurTok.Kind <> tkLParen then Exit;
  Next;
  p := -1;
  if CurTok.Kind = tkIdent then p := FindUClass(CurTok.SVal);
  if p < 0 then Error('unknown ancestor helper');
  if UClsHelperTk[p] < 0 then Error('the ancestor of a helper must be a helper');
  Next;
  Expect(tkRParen, ')');
  UClsParent[ci] := p;
end;

function InstanceIsTheUnits(const nm: AnsiString; ci: Integer): Boolean;
{ nm is a minted instance name (`TFn$Integer`) met in class ci's body, and none
  of its arguments is a type of a class. }
var i, a, k: Integer; part: AnsiString;
begin
  Result := False;
  if (ci < 0) or (Pos('$', nm) <= 1) then Exit;
  part := '';
  for i := Pos('$', nm) + 1 to Length(nm) + 1 do
    if (i > Length(nm)) or (nm[i] = '$') then
    begin
      if part <> '' then
      begin
        a := FindTypeAlias(part);
        if (a >= 0) and (AliasOwnerCi[a] >= 0) then Exit;
        a := FindArrayType(part);
        if (a >= 0) and (ArrTypeOwnerCi[a] >= 0) then Exit;
        a := ci;
        while a >= 0 do
        begin
          if FindNestedType(a, part) >= 0 then Exit;
          k := 0;
          while (k < NestedTypeCount) and (NestedTypeCi[k] <> a) do Inc(k);
          if k < NestedTypeCount then a := NestedTypeOwner[k] else a := -1;
        end;
      end;
      part := '';
    end
    else AppendChar(part, nm[i]);
  Result := True;
end;

procedure ParseTypeSection;
{ Handles enum types, record/class type declarations }
var
  intfCom: Boolean;   { the interfaces directive in force at the declaration }
  ordinal: Int64;
  tname: AnsiString;
  done, stopTypes: Boolean; loVal, hiVal, arrLen: Integer; isArr: Boolean; isPackedRecord: Boolean;
  fIsDyn: Boolean; fDynDepth: Integer; fAi: Integer; tMoreDims: Boolean;
  tnOff, tnLen, ci, fnOff, fnLen, curFieldOff, fRec, fSize, fStrCap, fAlign, classAlign, depth, targetNOff, targetNLen: Integer;
  subLoVal, subHiVal: Int64;
  variantBaseOff, variantMax, branchFieldOff: Integer;
  enumNOff, enumNLen: Integer; enumNm: AnsiString;
  isPtr: Boolean;
  fTk: TTypeKind;
  parentCi, slot, mmi, mnOff, mnLen, pnOff, pnLen, rFOff, rFLen, rMOff, rMLen, wFOff, wFLen, wMOff, wMLen, rnOff, rnLen, wnOff, wnLen, propRec, i, vmtSlots, vmtStart: Integer;
  implIntf: array[0..15] of Integer; implCnt, tmpCi, ii, imSlot, imProc: Integer;
  imSig: Integer;   { the INTERFACE method's proc row — arity check below }
  imIface: AnsiString;   { the interface's OWN name for the slot, before a resolution clause rewrites it }
  parentIntfCi, ancCur, ij, implOrig: Integer; alreadyImpl: Boolean;
  imName: AnsiString;
  isConstructor, isDestructor, isVirtual, isOverride, isAbstract, isClassMethod: Boolean;
  isClassCtorDtor: Boolean;   { `class constructor`/`class destructor` -- see the opener arm }
  isOverloadDir: Boolean;   { the `overload` directive on this declaration — its absence is what HIDES the inherited methods of the name }
  mNoSelf: Boolean;         { the `static` directive: NO Self at all, unlike `class` }
  hadParens: Boolean;
  clsSealed, clsAbstract: Boolean;
  savedPCB: Integer;   { nested-type scoping — see AddClassLikeType }
  sysNm: AnsiString;
  baseQualCi: Integer;   { `class(TOuter.TInner)` — see the ancestor list }
  gmKw: Integer;       { first token of a generic METHOD header — see ExpandGenericMethod }
  msgK, msgI: Integer;   { a message method, see ClassMsgNth }
  msgId: Int64;
  msgTxtAt: array of Integer;   { by MsgTxt index: the text's place in this class's block }
  mrIntfCi, mrMOff, mrMLen, mrIOff, mrILen, mrK: Integer;  { method resolution clause — see MethResolCls }
  mrResolved: Integer;
  mname, propName, readName, writeName: AnsiString;
  propTk: TTypeKind;
  mIsFunc, mDoneArgs, mDoneParam, mIsArr, mIsByRef, mSawConst, mIsUntyped: Boolean;
  mCdeclTok, mOverridden: Integer;   { MarkCdeclMethod }
  mRetType, mTk: TTypeKind;
  mNParams, mStartIdx, mTokKindOrd, mpi, mSelfIdx, mFullNameOff, mFullNameLen: Integer;
  curPublished: Integer;  { 1 while inside a published section of the current class body }
  curPublishedExplicit: Boolean;  { the section was an EXPLICIT `published` marker (not the implicit default) — the class-property publish check keys on it }
  sawClassKw: Boolean;           { this member began with the `class` keyword — see the opener }
  sawClassProp: Boolean;          { this member began with `class property` — both the publish and the `stored` refusal key on it }
  curVis, cvFrom: Integer;   { current member visibility (VIS_*) for the class body section; stamped onto each field/method (enforced only under StrictVisibility) }
  curStrictVis: Boolean;  { the pending section was introduced by `strict` }
  etid, propEnumId, propSetEnumId: Integer;
  tDupKind: AnsiString;   { see the type-name read below }
  propIsIndexed, propIsDefault, propRedecl, propHasIndex: Boolean;
  propIndexVal: Int64;   { indexed (array) property + `default;` + `property X;` redeclaration }
  propBase: Integer;                                   { the ancestor row a redeclaration copies }
  mFullName: AnsiString;
  aLo, aHi: Integer; aElemTk: TTypeKind;
  tdCnt, tdLo, tdHi, tdi, tflatLen, fNDims: Integer;
  tdIdxTk, tdIdxEnumId: Integer;   { dimension 0's index type -> ArrTypeIdxTk }
  aElemStrCap: Integer;   { `array[..] of string[N]`: N, captured where it is parsed }
  aElemEnumId: Integer;   { `array[..] of TEnum`: the enum type index, captured where it is parsed }
  fSem2: Integer;      { CLASS-body field: enum type of the field (its ELEMENT for an array field), else -1 }
  aPtrArrAi: Integer;     { `PFixed = ^TFixed`: the pointee's ArrType index, else -1 }
  rowNamed: Boolean;
  rowRec, rowElemRec: Integer;   { `array of <fixed array>`: its element record; the one an alias of rows keeps for ArrTypeElemWrap }
  aElemDynDepth: Integer; { `array[..] of TRow`, TRow a named DYNAMIC array: TRow's dyn depth }
  tdDimLo, tdDimSpan: array[0..MAX_ARR_DIMS-1] of Integer;
  mPNames: array[0..MAX_PROC_PARAMS-1] of AnsiString;
  mPTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  mPTypesRec: array[0..MAX_PROC_PARAMS-1] of Integer;
  mPAliases: array[0..MAX_PROC_PARAMS-1] of Integer;   { the alias each param was declared through, -1 = none. Filled beside mPTypesRec. }
  mSig: Integer;   { ...of the group being parsed }
  { A managed-string PARAMETER's element width, Ord(tyChar) / Ord(tyWideChar),
    0 = not a managed string. The declaration-side twin of ParseSubroutine's
    ptypesStrElemTk, and it has to be captured HERE, in the window right after
    ParseTypeKind, for the reason LastTypeRecId is read on the line above: the
    return channel describes the type just parsed and nothing else. Without it
    a method row declaring `WideString` registered at width 0, which reads as
    NARROW -- so the DECL and its out-of-line IMPL disagreed on the signature
    the moment overload matching started reading the width. }
  mPStrElemTk: array[0..MAX_PROC_PARAMS-1] of Integer;
  { ...and the frozen CAPACITY, captured in the same window and dropped by this
    path for the same reason: an INTERFACE method has no out-of-line
    implementation header, so the class-body row is the ONLY registration its
    signature ever gets. Without this a `string[4]` parameter reached the callee
    through an interface reference holding ten characters, while the identical
    method called on the CLASS truncated correctly -- the two registrations
    disagreeing, exactly as mPStrElemTk's note above describes for the width.
    bug-p-a-string-n-value-parameter-does-not-truncate-to-its-own-capacity }
  mPStrCap: array[0..MAX_PROC_PARAMS-1] of Integer;
  { A typed POINTER parameter's pointee kind — the same duplicate-signature
    question one type family over, and it has to be captured HERE for the
    reason mPStrElemTk above does.

    ParseTypeSection recorded NO pointee for a method row until 2026-09-05, so
    `procedure P(p: PChar)` and `procedure P(p: PWideChar)` on one class were
    one DECL row (both said tyUnknown, the untyped-`Pointer` sentinel), and then
    both out-of-line implementations bound to that single row and the second
    body won. Free routines were fixed by the same day's registration rule and
    methods were not, which is the half-fix
    devdocs/dev/normalise-dont-special-case.md warns about: the arm nobody
    exercised is the one that stays broken.

    A CONSEQUENCE WORTH STATING because it is a behaviour change beyond the
    duplicate check: MatchParamCompatible reads ProcParamPtrElemTk to refuse a
    class ARGUMENT for a typed-pointer parameter (the narrowing behind
    bug-p-a-class-instance-converts-implicitly-to-any-typed-pointer, whose
    symptom was GetPropInfo binding a PClassRTTI arm and segfaulting). That
    guard has been inert for every method declared in a type section, because
    the column it reads was never written. Writing it makes methods answer the
    way free routines already do. }
  mPPtrElemTk: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  mPPtrRec: array[0..MAX_PROC_PARAMS-1] of Integer;   { ...and the record it points to }
  mPArr: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPDynA: array[0..MAX_PROC_PARAMS-1] of Integer;   { see rmDynA }
  mPElemDyn: array[0..MAX_PROC_PARAMS-1] of Integer;
  mOpenStart, mOpenShift: Integer;   { NoteOpenElem }
  mDyn: Integer;   { ParamNamedArrayType's dynamic depth -- see the note there }
  fldNOffs: array[0..MAX_PROC_PARAMS-1] of Integer;   { comma-separated field-name spans }
  fldNLens: array[0..MAX_PROC_PARAMS-1] of Integer;
  nFldNames, fni: Integer;
  mPByRef: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPConst: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPUntyped: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPDefault: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPDefaultVal: array[0..MAX_PROC_PARAMS-1] of Int64;
  mPDefaultIsStr: array[0..MAX_PROC_PARAMS-1] of Boolean;
  mPDefaultIsSet: array[0..MAX_PROC_PARAMS-1] of Boolean;   { twin of mPDefaultIsStr, for SET defaults }
  mPDefaultIsFloat: array[0..MAX_PROC_PARAMS-1] of Boolean; { ...and for FLOAT defaults (`d: Double = 2.5`): mPDefaultVal holds the IEEE bits }
  mDefaultIsSet: Boolean;
  mRetRecId: Integer;      { the DECL's return-type class/record id (ProcRetRecId) }
  mRetSem: Integer;     { …and its ENUM identity (ProcRetSemId), for a DECL-ONLY method that no body will ever fill }
  mRetPtrDepth, mRetPtrBaseTk, mRetPtrBaseRec: Integer;   { ...and the depth + ultimate base: feature-a-typeref-migrate-consumers }
  mRetStrElemTk: Integer;   { managed-string RETURN: element width ord, 0 = not one }
  mRetIsDynArr: Boolean;    { an array RETURN, as in ParseSubroutine }
  mRetElemTk: TTypeKind;
  mRetDynDepth, mRetElemRec, mRetFixedArrBytes, mRetArrAi: Integer;
  mRetSetEnumId, mRetSetElemTk, mRetProcSig: Integer;
  mRetStrCap: Integer;      { frozen-string RETURN: declared capacity N, 0 = none }
  mEnumRole: Integer;       { `enumerator MoveNext` / `enumerator Current` on the member just parsed: 1, 2 or 0 }
  mRetPtrElemTk, mRetPtrElemRec, mRetPtrAlias: Integer;   { A pointer RETURN type's element kind, captured at the declaration exactly like
    mRetRecId above it. Without it a DECL-only PChar method — abstract, or an
    interface method, the two shapes whose call resolves to the DECL's procIdx and
    never to an implementation's — leaves ProcRetPtrElemTk = tyUnknown, IsNodePChar
    answers False, and `AnsiString(ref.GetP())` lowers as a raw pointer cast:
    an EMPTY string where FPC gives the text. Silent wrong value, no diagnostic.
    refactor-centralize-managed-string-pchar-conversion }
  mRetPtrStrElemTk: Integer;   { ...and that pointee's element width when it is a managed string }
  mPDefaultSOff: array[0..MAX_PROC_PARAMS-1] of Integer;
  mPDefaultSLen: array[0..MAX_PROC_PARAMS-1] of Integer;
  mHasDefault: Boolean;
  mDefaultVal: Int64;
  mDefaultIsStr, mDefaultIsFloat: Boolean;
  mDefaultSOff, mDefaultSLen: Integer;
  hlpTgtNm: AnsiString;   { a `helper for` target's NAME, captured before ParseTypeKind consumes it }
  secBodyCi: Integer;     { the class whose body this section is in, -1 outside one }
begin
  Next;
  stopTypes := False;
  secBodyCi := ParsingClassBodyCi;
  { A plain entry must look like `Name = ...` — an ident NOT followed by `=`
    (e.g. `protected` resuming members after a NESTED class-body type section)
    ends the section instead of desyncing on Expect('='). generic/operator
    keep their keyword forms. }
  { TypeDeclNameTokIsIdent, not `CurTok.Kind = tkIdent`: the name being declared
    may be one of the nine builtin type names that lex as a KEYWORD, and this is
    the door they were turned away at. See pasparser_name.inc for why the fix is
    a demotion rather than a resolver taught to ~110 keyword arms.
    compat-p-nine-builtin-type-names-cannot-be-redeclared-at-all }
  while TypeDeclNameTokIsIdent and (not CaseEqual(CurTok.SVal, 'constructor')) and (not CaseEqual(CurTok.SVal, 'destructor')) and (not CaseEqual(CurTok.SVal, 'implementation')) and (not CaseEqual(CurTok.SVal, 'initialization')) and (not CaseEqual(CurTok.SVal, 'finalization')) and not stopTypes and
        (CaseEqual(CurTok.SVal, 'generic') or CaseEqual(CurTok.SVal, 'specialize') or CaseEqual(CurTok.SVal, 'operator') or
         ((TokPos < TokCount) and (Tokens[TokPos].Kind = tkEq)) or
         ((not CaseEqual(CurTok.SVal, 'operator')) and
          (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLt))) do
  begin
    { an instance minted for a nested type's right-hand side is the unit's: the
      method bodies of its template stand there
      bug-p-a-nested-alias-of-a-generic-hides-the-instances-it-needs }
    if InstanceIsTheUnits(CurTok.SVal, secBodyCi) then ParsingClassBodyCi := -1
    else ParsingClassBodyCi := secBodyCi;
    { `TFoo<T> = class` — Delphi-style generic template. Accepted in every
      mode (not just {$mode delphi}): at type-declaration position the
      `ident <` shape is unambiguous — except `operator < (...)` overload
      definitions, which the operator branch below owns. }
    if (not CaseEqual(CurTok.SVal, 'operator')) and
       (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLt) then
    begin
      { mode-Delphi generic template `TFoo<T> = class ... end;` — the name
        comes first; ParseGenericTemplateNamed captures the template and
        desugars all later Delphi-surface uses (see DelphiRewriteGenericUses). }
      ParseGenericTemplateNamed(CurTok.SVal, True);
    end
    else if CaseEqual(CurTok.SVal, 'generic') then
    begin
      { `generic` opens a TYPE (`generic TFoo<T> = class`) or a ROUTINE
        (`generic function F<T>(a: T): T;`), and only the token after it says
        which. The routine form ends the type section exactly as `operator`
        does below -- without this it reached ParseGenericTemplate and died as
        `expected generic class name`, so a generic routine could not be
        declared beneath a type section at all. FPC 3.2.2 accepts it.
        bug-p-a-generic-function-cannot-be-declared-in-a-unit }
      if (TokPos < TokCount) and
         ((Tokens[TokPos].Kind = tkFunction) or (Tokens[TokPos].Kind = tkProcedure)) then
        stopTypes := True
      else
        ParseGenericTemplate;
    end
    else if CaseEqual(CurTok.SVal, 'operator') then
      stopTypes := True  { top-level operator def follows type section }
    else
    begin
      tnOff := Tokens[TokPos-1].SOffset;
      tnLen := Tokens[TokPos-1].SLen;
      tname := CurTok.SVal; Next;
      { a type after a var, string const or set const of the same name (the
        var-first order is checked in ParseVarSection). Not against other
        types: a forward class declaration states its name twice. Not inside
        a class or record body: a nested type has its own scope.
        bug-p-a-const-or-type-may-redeclare-a-var-declared-before-it }
      if ParsingClassBodyCi < 0 then
      begin
        tDupKind := VarNameTakenHere(tname, True, False, False);
        if tDupKind <> '' then
          ErrorRecover('duplicate identifier "' + tname + '": already declared in this scope as '
                       + tDupKind);
      end;
      Expect(tkEq, '=');
      { A generic class specialization streams the concrete class body in place
        and leaves CurTok on 'class', falling through to the class-binding
        branch below — the concrete name comes from the saved tnOff/tnLen. }
      if CaseEqual(CurTok.SVal, 'specialize') then
        { True = handled, nothing to bind, go round again — either the
          declaration was deferred behind its nested generic prerequisites and
          re-emitted, or it was an exact re-statement of a specialization that
          another deferral had already queued. }
        if ParseSpecialization(tname) then Continue;
      { a generic method's own `TList<T>` is declared ahead of the class }
      if (CurTok.Kind = tkClass) and (TokPos >= 3) and (Tokens[TokPos - 2].Kind = tkEq) then
        if DeclareGenMethodPrereqs(TokPos - 3) then
        begin
          TokPos := TokPos - 3;
          Next;
          Continue;
        end;
      { `T = type Base` -- the DISTINCT-TYPE declaration, the standard Pascal
        strong-typedef idiom. FPC's `type` keyword here says "layout-identical to
        Base, a DIFFERENT type for overload resolution, var-parameter matching
        and RTTI". pxx reported `unknown type: type` and stopped the file: the
        keyword was not consumed anywhere, so `type TMyB = type byte;` -- common
        in FPC RTL headers and Delphi-lineage code -- could not be compiled at
        all. compat-pascal-distinct-type-declaration

        Consumed HERE, ahead of the whole binding chain, so every RHS shape
        (`type byte`, `type PByte`, `type array[0..3] of Char`) takes the arm it
        would have taken without the keyword and no arm below learns a new case.

        `type helper for T` is the OTHER meaning of tkType in this position and
        keeps its own arm further down, so it is excluded by name.

        WHAT THIS DOES NOT DO: the type is an ALIAS, not yet distinct.
        pxx has no type-IDENTITY channel for aliases -- no LastTypeAlias, no
        Syms[].AliasIdx, no ProcParam alias carrier beside ProcParamRecId and
        ProcParamSetEnumId -- so a value declared through the name arrives at
        overload matching as its base kind. Measured: FPC prints `base` then
        `distinct` for the two-overload probe; pxx warns `duplicate definition
        of 'P' with the same parameter types` and binds both to one body, which
        is what it ALREADY does for a plain `= byte` alias. So this spelling
        reaches an existing loud behaviour rather than adding a silent one.
        bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
      DeclDistinctNow := False;
      if (CurTok.Kind = tkType) and
         not ((TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
              CaseEqual(GetTokenStrFromRaw(Tokens[TokPos].SOffset,
                                           Tokens[TokPos].SLen), 'helper')) then
      begin
        { …AND THE TYPE IS NOW ACTUALLY DISTINCT, which the paragraph above used
          to say it was not. AliasCommit stamps AliasIsDistinct from this flag
          and clears it, ParseTypeKind saves and restores it around the RHS, and
          the two overload-decision points read it. Measured against fpc 3.2.2:
          `P(b: byte)` / `P(m: TMyB)` now bind two bodies and print `base` then
          `distinct`, where this warned `duplicate definition` and ran one.
          bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
        DeclDistinctNow := True;
        Next;
      end;
      if CurTok.Kind = tkLParen then
      begin
        etid := RegisterEnumType(tnOff, tnLen);
        { {$SCOPEDENUMS ON} at this token: members only under TEnum.member }
        EnumTypeScoped[etid] := TokScopedEnums[TokPos-1];
        ParseEnumMembers(etid);
      end
      else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'interface') then
      begin
        { `IFoo = interface [guid] <method signatures> end;` — CORBA-style.
          The interface is a UCls entry with no fields; its methods are slot
          signatures (declaration order = IMT slot). A var of it is ONE MACHINE
          WORD -- the instance pointer; the IMT is recovered per call from the
          instance's RTTI by PXXIntfIMTOf. }
        intfCom := (TokPackEnum[TokPos - 1] and PACKENUM_CORBA) = 0;
        Next;
        { FORWARD declaration: `IFoo = interface;` with nothing after it. The
          CLASS arm two hundred lines down has had this since forever
          (`UClsForward[ci] := (not hadParens) and (CurTok.Kind = tkSemicolon)`)
          and the interface arm never got it, so the parser walked into a body
          that is not there and asked for the `end` that is not coming:
          `expected 'end' before ';'` on line 4 of a six-line program. A double
          case with one arm missing — normalise-dont-special-case.

          The stub is a real UCls row so that a later `specialize
          TGeneric<IFoo>` has something to name; the full declaration below
          completes THIS row rather than shadowing it, exactly as the class arm
          does, because FindUClass answers with the first match and a second row
          would take every later use with it.
          bug-p-a-forward-interface-declaration-is-not-parsed }
        if CurTok.Kind = tkSemicolon then
        begin
          ci := AddClassLikeType(FindUClass(tname), tnOff, tnLen, tname);
          UClsIsInterface[ci] := True;
          UClsIsComInterface[ci] := intfCom;
          if intfCom then ComInterfaceUsed := True;
          UClsSize_[ci] := TARGET_PTR_SIZE;
          UClsAlign[ci] := TARGET_PTR_SIZE;
          UClsParent[ci] := -1;
          UClsForward[ci] := True;
          Eat(tkSemicolon);
          Continue;
        end;
        { optional parent interface: `IBar = interface(IFoo)`. IFoo's method
          signatures are inherited at the leading IMT slots, so a value of IBar
          dispatches its inherited methods and a class implementing IBar also
          satisfies IFoo (the ancestor IMTs are built at the class below). }
        parentIntfCi := -1;
        if CurTok.Kind = tkLParen then
        begin
          Next;
          if CurTok.Kind <> tkIdent then Error('expected parent interface name');
          parentIntfCi := FindUClass(CurTok.SVal);
          if (parentIntfCi < 0) or not UClsIsInterface[parentIntfCi] then
            Error('the parent of an interface must be an interface');
          Next;
          Expect(tkRParen, ')');
        end;
        { COM/ARC interface ({$interfaces com}): with no explicit parent, derive
          implicitly from IInterface so the three reserved slots QueryInterface /
          _AddRef / _Release occupy IMT slots 0..2 (ARC dispatches _Release via
          slot 2). IInterface's own declaration finds no prior IInterface, so it
          does not self-parent and supplies the three slots itself. }
        if intfCom and (parentIntfCi < 0) then
        begin
          parentIntfCi := FindUClass('IInterface');
          if parentIntfCi < 0 then parentIntfCi := FindUClass('IUnknown');
          if (parentIntfCi >= 0) and not UClsIsInterface[parentIntfCi] then
            parentIntfCi := -1;
        end;
        { …and COMPLETE a stub of this name rather than shadowing it, the same
          re-anchoring the class arm does: the counts are 0 on a stub and other
          types may have registered members since, so the member windows move to
          the current tails. Restricted to a stub THIS unit wrote, for the reason
          the class arm's own comment gives — filling another unit's stub merges
          two unrelated types into one row. }
        ci := FindUClass(tname);
        if (ci >= 0) and UClsForward[ci] and UClsIsInterface[ci] and
           (UClsUnitIdx[ci] = CurrentUnitIdx) and (ParsingClassBodyCi < 0) then
        begin
          UClsFBase[ci] := UFldCount;
          UClsMBase[ci] := UMthCount;
          UClsPBase[ci] := UPropCount;
          UClsMCount[ci] := 0;
          UClsVirtCount[ci] := 0;
          UClsForward[ci] := False;
        end
        else
          ci := AddClassLikeType(ci, tnOff, tnLen, tname);
        UClsIsInterface[ci] := True;
        UClsIsComInterface[ci] := intfCom;
        if intfCom then ComInterfaceUsed := True;
        { An interface VALUE is ONE pointer — the instance (FPC's ABI), so
          Pointer(intf) roundtrips and an interface fits any pointer-shaped
          container (fcl-fpcunit stores its listeners in a TFPList exactly so).
          The IMT is recovered per call from the instance's RTTI blob by
          interface id — see __pxxIntfIMT. }
        UClsSize_[ci] := TARGET_PTR_SIZE;
        UClsAlign[ci] := TARGET_PTR_SIZE;
        if UClsParentWouldCycle(ci, parentIntfCi) then
          Error('circular inheritance: ' +
                GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]) +
                ' would be its own ancestor')
        else
          UClsParent[ci] := parentIntfCi;
        { Inherit the parent interface's methods first (contiguously, before this
          interface's own), so IMT slot order is [parent methods..., own...]. }
        if parentIntfCi >= 0 then
          for i := 0 to UClsMCount[parentIntfCi] - 1 do
          begin
            AddUMeth(ci, UMthNOff[UClsMBase[parentIntfCi] + i],
                     UMthNLen[UClsMBase[parentIntfCi] + i],
                     UMthProc_[UClsMBase[parentIntfCi] + i]);
            UMthVirSlot[UMthCount - 1] := UClsMCount[ci] - 1;
            UMthIsStatic[UMthCount - 1] := False;
          end;
        { optional GUID literal ['{...}'] — RECORDED (it used to be skipped). It is
          the key TObject.GetInterface looks an interface up by at runtime, so
          discarding it left nothing to search. Anything that is not a well-formed
          '{8-4-4-4-12}' string is still skipped, exactly as before. }
        if CurTok.Kind = tkLBrack then
        begin
          if (CurTok.Kind = tkLBrack) and (TokPos < TokCount) and
             (Tokens[TokPos].Kind = tkString) then
          begin
            Next;                          { now on the string literal }
            ParseGuidLiteral(ci, CurTok.SVal);
          end
          else if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) then
            ParseGuidLiteral(ci, NamedStrConstText(GetTokenStr(TokPos)));
          while (CurTok.Kind <> tkRBrack) and (CurTok.Kind <> tkEOF) do Next;
          Expect(tkRBrack, ']');
        end;
        while (CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction) or
              (CurTok.Kind = tkProperty) do
        begin
          { A PROPERTY on an interface -- `property HasLineInfo: Boolean read
            GetHasLineInfo;`. Pure sugar over the accessor methods declared
            beside it: an interface has no fields, so the read/write name always
            resolves to a method, and the ordinary property-access path then
            dispatches through the IMT like any other interface call.

            The same parser the CLASS body uses, extracted for this (see
            ParsePropertyDecl). Only the member LOOP had to learn the keyword;
            everything about a property declaration -- `index`, `default`, hint
            directives, inherited redeclaration -- is unchanged and shared,
            which is the point. Published is 0: an interface has no visibility
            sections and nothing streams from one.

            FPC's own IEnumerator declares one, and fcl-xml's IXmlLineInfo
            declares three, so this held the whole DOM corpus at its first unit.
            bug-p-a-property-in-an-interface-declaration-is-rejected }
          if CurTok.Kind = tkProperty then
          begin
            ParsePropertyDecl(ci, 0, False);   { an interface has no class properties }
            { `enumerator Current;` TRAILS the property's own ';', so it is read
              here rather than inside ParsePropertyDecl -- the property parser
              ends at its terminator and this is a separate directive after it. }
            mEnumRole := EatEnumeratorMemberDirective;
            if mEnumRole = 1 then
              Error('enumerator MoveNext: expected on a method, not a property')
            else if mEnumRole = 2 then
              UClsEnumCurrentP[ci] := UPropCount - 1;
            continue;
          end;
          mIsFunc := CurTok.Kind = tkFunction;
          Next;
          if CurTok.Kind <> tkIdent then Error('expected interface method name');
          mname := CurTok.SVal;
          mnOff := Tokens[TokPos-1].SOffset; mnLen := Tokens[TokPos-1].SLen;
          Next;
          mNParams := 0; mRetType := tyInteger; mOpenStart := OpenElemTop;
          if CurTok.Kind = tkLParen then
          begin
            Next; mDoneArgs := False;
            while (CurTok.Kind <> tkRParen) and not mDoneArgs do
            begin
              mIsByRef := False;
              mSawConst := False;
              if (CurTok.Kind = tkVar) or ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'out')) then
              begin mIsByRef := True; Next; end
              else if IsConstParamTok then begin mSawConst := True; Next; end;
              mStartIdx := mNParams; mSig := -1; mDoneParam := False;
              while IsDeclNameTok and not mDoneParam do
              begin
                CheckParamCap(mNParams);
                mPNames[mNParams] := CurTok.SVal; Inc(mNParams); Next;
                if not Eat(tkComma) then mDoneParam := True;
                if CurTok.Kind = tkColon then mDoneParam := True;
              end;
              mIsArr := False;
              mDyn := 0;
              mIsUntyped := CurTok.Kind <> tkColon;
              if mIsUntyped then
              begin
                { Untyped INTERFACE-method param (`out Obj`, no type) — the
                  class-method and standalone paths already allowed this; this one
                  demanded a ':' unconditionally, so IInterface.QueryInterface's
                  `out Obj` would not parse. By-ref, any arg type, address passed. }
                if not (mIsByRef or mSawConst) then
                  Error('untyped parameter requires var, const, or out');
                mIsByRef := True;
                mTk := tyPointer;
                LastTypeRecId := REC_NONE;
              end
              else
              begin
                Expect(tkColon, ':');
                if CurTok.Kind = tkArray then begin Next; Expect(tkOf, 'of'); mTk := ParseOpenArrayElem; mIsArr := True;
                  for i := mStartIdx to mNParams-1 do NoteOpenElem(i); end
                { ...and the NAMED array type -- see ParamNamedArrayType. THIS is
                  the arm the bug was reported against, because an interface
                  method has no implementation header to repair its row. }
                else if ParamNamedArrayType(mTk, mDyn) then mIsArr := True
                else begin mTk := ParseTypeKind; mSig := ParamSigAlias(mTk, False); end;
              end;
              { Default value: `n: Integer = 5` — mirror ParseSubroutine. }
              mHasDefault := False; mDefaultVal := 0;
              mDefaultIsStr := False; mDefaultIsFloat := False; mDefaultIsSet := False;
              mDefaultSOff := 0; mDefaultSLen := 0;
              if CurTok.Kind = tkEq then
              begin
                Next;
                ParseParamDefaultValue(mTk, Ord(LastTypePointerElemTk), mIsArr and (mDyn <= 0), mDefaultVal, mDefaultIsStr, mDefaultIsFloat,
                                       mDefaultIsSet, mDefaultSOff, mDefaultSLen);
                mHasDefault := True;
              end;
              { `const` record/variant param = by-ref, matching ParseSubroutine
                (sibling of the class-method fix; interface methods dispatch
                indirectly, so the mismatch would corrupt the arg silently).
                See bug-method-call-before-body-byvalue-small-record-arg. }
              if mSawConst and ((mTk = tyRecord) or (mTk = tyVariant)) and not mIsArr then
                mIsByRef := True;
              for i := mStartIdx to mNParams-1 do
              begin mPTypes[i] := mTk; mPTypesRec[i] := LastTypeRecId; mPStrElemTk[i] := ParamStrElemOf(mTk); mPStrCap[i] := ParamStrCapOf(mTk); mPPtrElemTk[i] := IntToTypeKind(ParamPtrElemOf(mTk)); mPPtrRec[i] := ParamPtrRecOf(mTk); mPAliases[i] := mSig; mPUntyped[i] := mIsUntyped; mPArr[i] := mIsArr; mPDynA[i] := mDyn; mPByRef[i] := mIsByRef; mPConst[i] := mSawConst; mPDefault[i] := mHasDefault; mPDefaultVal[i] := mDefaultVal; mPDefaultIsStr[i] := mDefaultIsStr; mPDefaultIsFloat[i] := mDefaultIsFloat; mPDefaultIsSet[i] := mDefaultIsSet; mPDefaultSOff[i] := mDefaultSOff; mPDefaultSLen[i] := mDefaultSLen; end;
              if not Eat(tkSemicolon) then mDoneArgs := True;
            end;
            Expect(tkRParen, ')');
          end;
          mRetRecId := REC_NONE;
          mRetSem := -1;
          mRetPtrElemTk := Ord(tyUnknown);
          mRetPtrAlias := -1;
          mRetPtrStrElemTk := 0;
          mRetPtrElemRec := REC_NONE;
          mRetStrElemTk := 0;
          mRetStrCap := 0;
          mRetPtrDepth := 0; mRetPtrBaseTk := Ord(tyUnknown); mRetPtrBaseRec := REC_NONE;
          mRetIsDynArr := False; mRetDynDepth := 0; mRetElemTk := tyUnknown; mRetElemRec := REC_NONE;
          mRetFixedArrBytes := 0; mRetArrAi := -1; mRetProcSig := -1;
          mRetSetEnumId := -1; mRetSetElemTk := 0;
          if mIsFunc then
          begin
            Expect(tkColon, ':');
            { The shared parse: a method called above its own body, and an interface
              method, have only this row to say that the result is an array.
              bug-p-an-array-result-of-a-method-called-before-its-body-is-an-element }
            mRetRecId := REC_NONE;
            mRetSem := SEM_NONE;
            ParseFuncReturnTypeShape(mRetType, mRetIsDynArr, mRetDynDepth, mRetElemTk,
                                     mRetElemRec, mRetFixedArrBytes, mRetArrAi,
                                     mRetSem, mRetSetEnumId, mRetSetElemTk, mRetStrElemTk, mRetStrCap,
                                     mRetRecId, mRetProcSig,
                                     mRetPtrElemTk, mRetPtrStrElemTk, mRetPtrElemRec,
                                     mRetPtrDepth, mRetPtrBaseTk, mRetPtrBaseRec, mRetPtrAlias);
          end;
          Eat(tkSemicolon);
          while EatIntfMethodDirective do ;
          { `enumerator MoveNext;` -- recorded now, applied after AddUMeth below,
            because the row it names does not exist until the signature is fully
            registered. Read after the ordinary directives so `overload;
            enumerator MoveNext;` works in either order. }
          mEnumRole := EatEnumeratorMemberDirective;
          while EatIntfMethodDirective do ;
          mCdeclTok := CdeclTokBehindHeader;
          if mEnumRole = 0 then mEnumRole := EatEnumeratorMemberDirective;
          if mEnumRole = 2 then
            Error('enumerator Current: expected on a property, not a method');
          { inject implicit Self (the instance) at param 0, like a class method }
          CheckParamCap(mNParams);   { Self takes a slot }
          for i := mNParams downto 1 do
          begin mPNames[i] := mPNames[i-1]; mPTypes[i] := mPTypes[i-1]; mPTypesRec[i] := mPTypesRec[i-1]; mPStrElemTk[i] := mPStrElemTk[i-1]; mPStrCap[i] := mPStrCap[i-1]; mPPtrElemTk[i] := mPPtrElemTk[i-1]; mPPtrRec[i] := mPPtrRec[i-1]; mPAliases[i] := mPAliases[i-1]; mPArr[i] := mPArr[i-1]; mPDynA[i] := mPDynA[i-1]; mPByRef[i] := mPByRef[i-1]; mPConst[i] := mPConst[i-1]; mPUntyped[i] := mPUntyped[i-1]; mPDefault[i] := mPDefault[i-1]; mPDefaultVal[i] := mPDefaultVal[i-1]; mPDefaultIsStr[i] := mPDefaultIsStr[i-1]; mPDefaultIsFloat[i] := mPDefaultIsFloat[i-1]; mPDefaultIsSet[i] := mPDefaultIsSet[i-1]; mPDefaultSOff[i] := mPDefaultSOff[i-1]; mPDefaultSLen[i] := mPDefaultSLen[i-1]; end;
          mPNames[0] := 'Self'; mPTypes[0] := tyClass; mPTypesRec[0] := REC_NONE; mPStrElemTk[0] := 0; mPStrCap[0] := 0; mPPtrElemTk[0] := tyUnknown; mPPtrRec[0] := REC_NONE; mPAliases[0] := -1; mPArr[0] := False; mPDynA[0] := 0; mPByRef[0] := False; mPConst[0] := False; mPUntyped[0] := False; mPDefault[0] := False; mPDefaultVal[0] := 0; mPDefaultIsStr[0] := False; mPDefaultIsFloat[0] := False; mPDefaultIsSet[0] := False; mPDefaultSOff[0] := 0; mPDefaultSLen[0] := 0;
          mNParams := mNParams + 1;
          { The ROW's name, for the reason the class and record arms give: a
            NESTED interface is registered qualified when the bare name is
            taken, and naming its procs from `tname` splits the type in two.
            Third of three arms -- the record one already read the row, which is
            how the class one was found to be the odd one out. }
          if ci >= 0 then
            mFullName := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci])
          else
            mFullName := tname;
          AppendChar(mFullName, '.');
          for i := 1 to Length(mname) do AppendChar(mFullName, mname[i]);
          mpi := RegisterProc(mFullName, mIsFunc, mRetType, mNParams, mPNames, mPTypes);
          Procs[mpi].BodyAddr := -1;
          ApplyOpenElems(mpi, mOpenStart, 1);
          { Record the return type's class/record id AT THE DECLARATION. It used to be set
            only when the method's BODY was parsed -- so a method called before its own
            implementation appeared (an ordinary thing inside one unit: fpjson's
            TJSONData.DumpJSON reads `O.Items[I].DumpJSON(S)` long before
            TJSONObject.GetItem's body) had ProcRetRecId = REC_NONE, and a selector on its
            result could not resolve. `.DumpJSON` silently degraded to a FIELD access, and the
            statement then demanded a ':='. }
          if (mRetType = tyClass) or (mRetType = tyRecord) then ProcRetRecId[mpi] := mRetRecId;
          if mIsFunc and SemKindMatches(mRetType, mRetSem) then ProcRetSemId[mpi] := mRetSem;
          if mIsFunc and (mRetType = tyAnsiString) then
            ProcRetStrElemTk[mpi] := mRetStrElemTk;
          { OUTSIDE the `if` ABOVE, DELIBERATELY, AND IT USED TO LOOK LIKE IT WAS
            INSIDE IT. Every other declaration path writes ProcRetStrCap
            unconditionally beside ProcRetStrElemTk (pasparser_proc.inc has three
            such pairs, ParseRecordMethodDecl a fourth); only this arm guards the
            ELEMENT WIDTH, because AnsiString and WideString share one TTypeKind
            and a decl that records no width says NARROW. Capacity has no such
            sentinel collision -- mRetStrCap is reset to 0 per member and a
            non-string return simply carries 0. The line was written under an
            unbraced `if` and indented as though guarded, which is a lie the
            compiler does not check and the next person to add a line here would
            have inherited. Same value, stated on purpose. }
          ProcRetStrCap[mpi] := mRetStrCap;
          if mIsFunc then
          begin
            ProcRetIsDynArray[mpi] := mRetIsDynArr;
            ProcRetDynDepth[mpi] := mRetDynDepth;
            ProcRetFixedArrBytes[mpi] := mRetFixedArrBytes;
            ProcRetArrAi[mpi] := mRetArrAi;
            ProcRetElemTk[mpi] := mRetElemTk;
            ProcRetElemRec[mpi] := mRetElemRec;
            ProcRetSetEnumId[mpi] := mRetSetEnumId;
            ProcRetSetElemTk[mpi] := mRetSetElemTk;
            ProcRetProcSig[mpi] := mRetProcSig;
          end;
          if mIsFunc and (mRetType = tyPointer) then
          begin
            ProcRetPtrElemTk[mpi] := mRetPtrElemTk;
            ProcRetPtrAlias[mpi] := mRetPtrAlias;
            ProcRetPtrElemStrTk[mpi] := mRetPtrStrElemTk;
            ProcRetPtrElemRec[mpi] := mRetPtrElemRec;
            ProcRetPtrDepth[mpi] := mRetPtrDepth;
            ProcRetPtrBaseTk[mpi] := mRetPtrBaseTk;
            ProcRetPtrBaseRec[mpi] := mRetPtrBaseRec;
          end;
          for i := 0 to mNParams-1 do
          begin
            if i < MAX_PROC_PARAMS then ProcParamFixedArr[mpi * MAX_PROC_PARAMS + i] := mPArr[i] and (mPDynA[i] < 0);
            if (i < MAX_PROC_PARAMS) and mPArr[i] and (mPDynA[i] < 0) then ProcParamArrAi[mpi * MAX_PROC_PARAMS + i] := -mPDynA[i];
            { `out Obj` takes any argument; without this it was a Pointer }
            if i < MAX_PROC_PARAMS then ProcParamUntyped[mpi * MAX_PROC_PARAMS + i] := mPUntyped[i];
            Procs[mpi].Params[i].IsArray := mPArr[i]; Procs[mpi].Params[i].IsRef := mPByRef[i] or ParamGoesByAddress(mPTypes[i], mPTypesRec[i], mPArr[i]);
            { ...and ProcParamExplicitByRef: see the note in ParseRecordMethodDecl.
              THIS arm and the `virtual; abstract` one are two of the three
              declarations that no implementation header ever repairs, so they
              are where the dropped `var` write-back was measured. }
            if i < MAX_PROC_PARAMS then
              ProcParamExplicitByRef[mpi * MAX_PROC_PARAMS + i] := mPByRef[i];
            if (i < MAX_PROC_PARAMS) and (mPDynA[i] > 0) then
              ProcParamDynDepth[mpi * MAX_PROC_PARAMS + i] := mPDynA[i];
            { ...and the parameter's class/record id, which this path computed and
              then dropped -- so a class-typed interface PARAMETER was REC_NONE and
              nothing downstream could tell two overloads of it apart. The
              class-method path has always recorded it. }
            if i < MAX_PROC_PARAMS then ProcParamRecId[mpi * MAX_PROC_PARAMS + i] := mPTypesRec[i];
            { ...and the managed-string ELEMENT WIDTH, dropped by this path for
              the same reason and with the same consequence one type family
              over: AnsiString and WideString are one TTypeKind, so a decl that
              records no width says NARROW, and its out-of-line implementation
              (which does record one) no longer matches the row it belongs to. }
            if i < MAX_PROC_PARAMS then ProcParamStrElemTk[mpi * MAX_PROC_PARAMS + i] := mPStrElemTk[i];
            if i < MAX_PROC_PARAMS then ProcParamStrCap[mpi * MAX_PROC_PARAMS + i] := mPStrCap[i];
            { ...and the pointee, for the reason mPPtrElemTk's declaration gives }
            if i < MAX_PROC_PARAMS then ProcParamPtrElemTk[mpi * MAX_PROC_PARAMS + i] := Ord(mPPtrElemTk[i]);
            if i < MAX_PROC_PARAMS then ProcParamPtrElemRec[mpi * MAX_PROC_PARAMS + i] := mPPtrRec[i];
            SetParamSigAlias(mpi, i, mPAliases[i]);
            if i < MAX_PROC_PARAMS then ProcParamIsConst[mpi * MAX_PROC_PARAMS + i] := mPConst[i];
            if (i < MAX_PROC_PARAMS) and mPDefault[i] then
            begin
              ProcParamHasDefault[mpi * MAX_PROC_PARAMS + i] := True;
              ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + i] := mPDefaultVal[i];
              ProcParamDefaultIsStr[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsStr[i];
              ProcParamDefaultIsFloat[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsFloat[i];
              ProcParamDefaultIsSet[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsSet[i];
              ProcParamDefaultSOff[mpi * MAX_PROC_PARAMS + i] := mPDefaultSOff[i];
              ProcParamDefaultSLen[mpi * MAX_PROC_PARAMS + i] := mPDefaultSLen[i];
            end;
          end;
          MarkCdeclMethod(mpi, mCdeclTok, -1);
          AddUMeth(ci, mnOff, mnLen, mpi);
          { slot = method position within this interface (IMT index) }
          UMthVirSlot[UMthCount-1] := UClsMCount[ci] - 1;
          UMthIsStatic[UMthCount-1] := False;
          if mEnumRole = 1 then UClsEnumMoveNextM[ci] := UMthCount - 1;
        end;
        Expect(tkEnd, 'end');
        Eat(tkSemicolon);
      end
      else if (CurTok.Kind = tkClass) and (Tokens[TokPos].Kind = tkOf) then
      begin
        { Named metaclass alias: TFooClass = class of TFoo. Values use the
          existing RTTI-pointer class-reference representation. }
        Next;
        Expect(tkOf, 'of');
        if CurTok.Kind <> tkIdent then Error('expected base class after class of');
        ci := FindUClass(CurTok.SVal);
        { the builtin TObject has no row: the reference is TClass, any class fits }
        if (ci < 0) and CaseEqual(CurTok.SVal, 'TObject') then
          ci := REC_NONE - REC_UCLASS_BASE
        else if ci < 0 then
        begin
          { FPC allows `TFooClass = class of TFoo` BEFORE TFoo's declaration in
            the same type section (generics.defaults' THashServiceClass): mint
            a FORWARD class row; the real declaration completes it, exactly
            like `TFoo = class;`. }
          ci := AddUClass(Tokens[TokPos-1].SOffset, Tokens[TokPos-1].SLen);
          UClsForward[ci] := True;
        end;
        RegisterClassRefAlias(tnOff, tnLen, REC_UCLASS_BASE + ci);
        Next;
        Eat(tkSemicolon);
      end
      else if (CurTok.Kind = tkClass) and (Tokens[TokPos].Kind = tkIdent) and
              CaseEqual(GetTokenStrFromRaw(Tokens[TokPos].SOffset, Tokens[TokPos].SLen), 'helper') and
              (TokPos + 1 < TokCount) and
              ((Tokens[TokPos + 1].Kind = tkFor) or (Tokens[TokPos + 1].Kind = tkLParen)) then
      begin
        { `class helper for <class>` — the CLASS flavour of the helper machinery
          that already backs `record helper for` / `type helper for`. One row,
          one marker: UClsHelperTk = Ord(tyClass) and UClsHelperRec = the
          extended class's rec id, so FindHelperForType answers it like any
          other helper and the member lookup redirects through it.

          The one thing that is NOT shared with the record flavour: Self. A
          class instance IS a pointer, so a class helper takes Self BY VALUE,
          where a record/scalar helper takes the target by reference. Both
          sides (decl here, impl in pasparser_proc) key that off the target
          kind rather than off the helper flavour, so the two agree.

          Members are parsed with the advanced-record member machinery — a
          class helper may declare methods and properties but no fields, which
          is exactly the subset ParseRecordFields already accepts here. }
        Next;                       { class }
        Next;                       { helper }
        mmi := -1;
        if Eat(tkLParen) then
        begin
          { `class helper(TAncestorHelper) for T`: the ancestor's members are
            this helper's too, and `inherited` reaches them }
          if CurTok.Kind <> tkIdent then Error('expected ancestor helper name');
          mmi := FindUClass(CurTok.SVal);
          if (mmi >= 0) and (UClsHelperTk[mmi] < 0) then Error('class helper: the ancestor must be a helper');
          Next;
          Expect(tkRParen, ')');
        end;
        Expect(tkFor, 'for');
        ci := AddClassLikeType(FindUClass(tname), tnOff, tnLen, tname);
        UClsParent[ci] := mmi;
        UClsIsRecord[ci] := True;
        fTk := ParseTypeKind;
        if fTk <> tyClass then
          Error('class helper: the extended type must be a class');
        UClsHelperTk[ci] := Ord(fTk);
        UClsHelperRec[ci] := LastTypeRecId;
        ParseRecordFields(ci, False, False);
      end
      else if CurTok.Kind = tkClass then
      begin
        Next;
        { `class sealed` / `class abstract` — Delphi class modifiers, sitting between
          `class` and the heritage list. Unconsumed, `sealed` was read as the
          heritage/first member and the whole declaration desynced.

          `sealed` IS enforced now (no descendants; and no abstract methods, since a
          sealed class can never have a descendant to supply them — tsealed1/tsealed2).
          The two modifiers are also mutually exclusive: `abstract` means "must be
          derived from", `sealed` means "cannot be" (tsealed3).

          `abstract` alone is still only recorded, not enforced — forbidding
          instantiation of an abstract class is a separate check. }
        clsSealed := False;
        clsAbstract := False;
        while (CurTok.Kind = tkIdent) and
              (CaseEqual(CurTok.SVal, 'sealed') or CaseEqual(CurTok.SVal, 'abstract')) do
        begin
          if CaseEqual(CurTok.SVal, 'sealed') then clsSealed := True
          else clsAbstract := True;
          Next;
        end;
        if clsSealed and clsAbstract then
          Error('a class cannot be both abstract and sealed');
        parentCi := -1;
        implCnt := 0;
        hadParens := CurTok.Kind = tkLParen;
        if Eat(tkLParen) then
        begin
          { (ParentClass) and/or (Iface1, Iface2, ...): an interface name in the
            list is an implemented interface; a class name is the parent. }
          repeat
            if CurTok.Kind <> tkIdent then Error('expected base class or interface name');
            { `class(TOuter.TInner)` -- a QUALIFIED NESTED TYPE in the ANCESTOR
              position. This loop read one identifier and handed the `.` to the
              Expect(tkRParen) below, so tclass13a.pp answered `expected ')'
              before '.'`: a diagnostic about the parenthesis for a name that
              was never looked up. Every OTHER position already took the
              qualified spelling -- `var n: tc.tnest`, `tc.tnest.Create`,
              `SizeOf`, `Default`, `Low`/`High` -- which is what makes this an
              absent copy rather than a missing capability. `is`/`as` was the
              third one missing it; both now ask the same function.
              EatQualifiedNestedClassRef (pasparser_class.inc) consumes nothing
              unless the run resolves to a class-like row. }
            if PasSourceNow and CaseEqual(CurTok.SVal, 'System') then
            begin
              sysNm := CurTok.SVal;
              if EatSystemQualifier(sysNm) then;
            end;
            baseQualCi := EatQualifiedNestedClassRef;
            if baseQualCi >= 0 then tmpCi := baseQualCi
            else tmpCi := FindUClass(CurTok.SVal);
            if (tmpCi < 0) and PasSourceNow and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) then
            begin
              { a dotted unit: `class(Generics.Collections.TList<string>)` }
              sysNm := CurTok.SVal;
              if ConsumeUnitQualifier(sysNm) >= 0 then tmpCi := FindUClass(sysNm);
            end;
            { TObject is a registered builtin class row now, so exclude it from
              the parent lookup by name — a real-parent link would relocate
              every `class(TObject)` VMT and break the implicit-root model
              (and the COM/ARC synthesis for TInterfacedObject). }
            if CaseEqual(CurTok.SVal, 'TObject') then tmpCi := -1;
            if (tmpCi < 0) and CaseEqual(CurTok.SVal, 'TObject') then
            begin
              { Explicit root base `class(TObject)` == the implicit root: leave
                parentCi = -1, same as a plain `class`. TObject is excluded from
                the parent lookup above, so accept it by name rather than
                erroring. (TInterfacedObject used to be accepted-as-root here
                too — silently DROPPING its refcount contract, so COM ARC
                dispatched through a garbage IMT slot and crashed at scope
                exit. It is a real builtinheap class now, so it resolves like
                any other base; on targets without it (ESP) the name errors
                like any unknown base. bug-pascal-tinterfacedobject-missing-
                silent-segfault) }
            end
            else
            begin
              if (tmpCi < 0) and CaseEqual(CurTok.SVal, 'TThread') and not ThreadSafeMode then
                Error('base type not found: TThread (compile with --threadsafe to use threads)');
              if tmpCi < 0 then Error('base type not found: ' + CurTok.SVal);
              if UClsIsInterface[tmpCi] then
              begin
                if implCnt > 15 then Error('too many implemented interfaces (v1: max 16)');
                implIntf[implCnt] := tmpCi; Inc(implCnt);
              end
              else
              begin
                if parentCi >= 0 then Error('a class may have only one parent class');
                parentCi := tmpCi;
              end;
            end;
            Next;
          until not Eat(tkComma);
          Expect(tkRParen, ')');
        end;

        { A class implementing a derived interface also implements every ancestor
          interface — add the ancestors so an IMT is built for each, making
          `is`/`as`/`Supports` and class->base-interface assignment work. }
        implOrig := implCnt;
        for ii := 0 to implOrig - 1 do
        begin
          ancCur := UClsParent[implIntf[ii]];
          while ancCur >= 0 do
          begin
            alreadyImpl := False;
            for ij := 0 to implCnt - 1 do
              if implIntf[ij] = ancCur then alreadyImpl := True;
            if not alreadyImpl then
            begin
              if implCnt > 15 then Error('too many implemented interfaces (v1: max 16)');
              implIntf[implCnt] := ancCur; Inc(implCnt);
            end;
            ancCur := UClsParent[ancCur];
          end;
        end;

        { A forward stub `TFoo = class;` already minted an entry that `class of`
          aliases and field types point at — the full decl must fill THAT entry.
          Registering a second one shadows it (FindUClass returns the first
          match), so the base + fields land on an entry no reference sees.

          A stub belongs to the unit that WROTE it: filling a stub some OTHER
          unit registered merges two unrelated classes into one row. NilPy's
          shell pre-pass registers a forward row per `class X` in the .npy
          BEFORE any import is parsed, so an imported Pascal unit declaring a
          class of the same name filled the program's row — the NilPy class and
          its own intended base became literally the same class, and
          `class PBase(probeu.PBase)` made the class its own parent and hung the
          ancestor walk (bug-nilpy-class-named-after-its-imported-base-hangs). }
        ci := FindUClass(tname);
        if (ci >= 0) and UClsForward[ci] and (UClsUnitIdx[ci] = CurrentUnitIdx) then
        begin
          { counts are 0 on a stub; re-anchor the member windows to the current
            tails (other classes may have registered members in between). }
          UClsFBase[ci] := UFldCount;
          UClsMBase[ci] := UMthCount;
          UClsPBase[ci] := UPropCount;
          UClsVirtCount[ci] := 0;
          UClsForward[ci] := False;
        end
        else
        begin
          { A SECOND class of this name in the same unit. It is accepted today
            and every USE of the name binds to the FIRST declaration, so the
            diagnostics land far away: implementing collections.Counter as
            `TPyCounter = class(TPyDict)` in pylib — where TPyCounter already
            existed — reported its methods' own fields as undefined and its own
            constructor as taking arguments it was not given. Each message was
            true about the OTHER class, which is what made it a long detour in a
            4000-line unit (bug-pascal-duplicate-class-name-silently-shadows).

            Scoped to the DECLARING UNIT: the same name in two units is
            legitimate and is what --strict-uses scopes properly
            (bug-pascal-uses-is-transitive). A FORWARD stub is not a duplicate and
            is handled above. TObject and TGuid are pre-registered by the
            compiler before any source is parsed, with whatever CurrentUnitIdx
            holds at the time, so a program declaring its own — which
            test_object_ref_array_identity.pas does, legitimately — must not
            read as one. }
          if (ci >= 0) and (UClsUnitIdx[ci] = CurrentUnitIdx) and
             not UClsIsRecord[ci] and (UClsEnclosingCi[ci] < 0) and
             not CaseEqual(tname, 'TObject') and not CaseEqual(tname, 'TGuid') and
             (ParsingClassBodyCi < 0) then
            Error('duplicate class name ' + tname
                  + ' — one of that name is already declared in this unit, and'
                  + ' every use of the name binds to the FIRST declaration');
          { …but INSIDE A CLASS BODY the name is not the unit's, it is that
            class's: `touter.tinner` and `tother.tinner` are two legal, distinct
            types, and a generic's nested type is re-materialized once per
            specialization ON PURPOSE (tgeneric72 exists to assert those two are
            unique). The flat per-unit class table read both as redeclarations,
            so legal Pascal did not compile. Register the later one under its
            QUALIFIED name — the first keeps the bare one, so every existing
            unqualified use resolves exactly as before — and let the nested-type
            registry below make it reachable.
            bug-a-duplicate-class-name-check-is-scope-blind }
          ci := AddClassLikeType(ci, tnOff, tnLen, tname);
        end;
        UClsSealed[ci] := clsSealed;
        UClsAbstractCls[ci] := clsAbstract;
        { `sealed` is a promise that the class has no descendants — so deriving from one
          is an error, not a silently-accepted hierarchy (tsealed1). }
        if (parentCi >= 0) and UClsSealed[parentCi] then
          Error('cannot derive from the sealed class ' +
                GetTokenStrFromRaw(UClsNOff[parentCi], UClsNLen[parentCi]));
        { A cycle here spins the compiler forever in any of the ~72 unbounded
          UClsParent walks, with no message and no exit. Refuse the link instead:
          bug-a-four-ancestor-chain-walks-in-symtab-have-no-cycle-guard }
        if UClsParentWouldCycle(ci, parentCi) then
          Error('circular inheritance: ' +
                GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]) +
                ' would be its own ancestor')
        else
          UClsParent[ci] := parentCi;
        { `TFoo = class(TBase) deprecated;` -- a hint directive on a bodiless
          class. Consumed here so both the forward test below and the
          empty-body shorthand test further down see the ';' they ask for;
          without it the member loop ran and answered `expected ':' before ';'`.

          Guarded on a ';' actually following, and that guard is the whole
          subtlety: `library`, `platform` and `experimental` are ORDINARY
          identifiers, so `TFoo = class library: Integer; end;` is a class with
          a field called `library` and must stay one. TokAfterHintsIsSemicolon
          asks the question that separates the two, rather than assuming a
          directive name is a directive. CurTok sits at TokPos - 1. }
        if TokAfterHintsIsSemicolon(TokPos - 1) then SkipHintDirectives;
        { bare `class;` with no heritage = a forward declaration (FPC).
          `class(TBase);` stays the empty-body shorthand. }
        UClsForward[ci] := (not hadParens) and (CurTok.Kind = tkSemicolon);

        curFieldOff := 0;
        classAlign := 1;
        if parentCi >= 0 then
        begin
          curFieldOff := UClsSize_[parentCi];
          UClsVirtCount[ci] := UClsVirtCount[parentCi];
        end
        else
        begin
          curFieldOff := 8; { reserve offset 0 for VMT pointer }
          { ...and the leading VMT slots for TObject's root virtuals. A root
            class's own virtuals therefore start at RootVMTSlotCount, and a
            descendant inherits the count through the branch above, so the
            reservation is made exactly once per hierarchy. 0 under
            --compact-classes = today's layout.
            feature-a-tobject-root-method-vmt-slots. }
          if not UClsIsRecord[ci] and not UClsIsInterface[ci] then
            UClsVirtCount[ci] := RootVMTSlotCount;
        end;

        { The implicit first section is published for a class declared under
          $M+ and for its descendants (TPersistent's), else public. It used to
          be published for every class, and the RTTI row of each unmarked
          method kept its body in the program. }
        UClsMPlus[ci] := (TokPackEnum[TokPos - 1] and PACKENUM_MPLUS) <> 0;
        if parentCi >= 0 then
          if UClsMPlus[parentCi] then UClsMPlus[ci] := True;
        if UClsMPlus[ci] then curPublished := 1 else curPublished := 0;
        curPublishedExplicit := False;
        curVis := VIS_PUBLIC;   { the implicit first section is public (published for RTTI) }
        { FPC shorthand: `TFoo = class(TBase);` — semicolon closes the type
          declaration immediately with an empty body; no `end` needed. }
        if CurTok.Kind <> tkSemicolon then
        begin
        { types declared from here to the matching `end` belong to THIS class }
        savedPCB := ParsingClassBodyCi;
        UClsEnclosingCi[ci] := savedPCB;   { the lexical chain, for AliasOwnsThrough }
        ParsingClassBodyCi := ci;
        while (CurTok.Kind <> tkEnd) and (CurTok.Kind <> tkEOF) do
        begin
          { `strict private` / `strict protected` (FPC/Delphi): TYPE-scoped variants.
            Consume the `strict` marker and record it so the following
            private/protected section is stamped as the strict (type-scoped) level. }
          curStrictVis := False;
          if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'strict') and
             (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
             (TokenCaseEqual(TokPos, 'private') or
              TokenCaseEqual(TokPos, 'protected')) then
          begin curStrictVis := True; Next; end;

          { Visibility section markers. Not reserved words, so treat as section
            switch only when immediately at member-start position. curVis drives
            access control under StrictVisibility; curPublished the RTTI flag. }
          if (CurTok.Kind = tkIdent) and
             (CaseEqual(CurTok.SVal, 'private') or CaseEqual(CurTok.SVal, 'protected') or
              CaseEqual(CurTok.SVal, 'public') or CaseEqual(CurTok.SVal, 'published')) then
          begin
            if CaseEqual(CurTok.SVal, 'published') then
            begin curPublished := 1; curPublishedExplicit := True; curVis := VIS_PUBLIC; end
            else
            begin
              curPublished := 0; curPublishedExplicit := False;
              if CaseEqual(CurTok.SVal, 'private') then
                begin if curStrictVis then curVis := VIS_STRICT_PRIVATE else curVis := VIS_PRIVATE; end
              else if CaseEqual(CurTok.SVal, 'protected') then
                begin if curStrictVis then curVis := VIS_STRICT_PROTECTED else curVis := VIS_PROTECTED; end
              else
                curVis := VIS_PUBLIC;    { public }
            end;
            Next;
            continue;
          end;

          { Nested `type` section inside a class body (fgl's private types:
            TCompareFunc = function(...), PT = ^T, ...). Parsed as GLOBAL type
            aliases — pxx does not scope class-local types (access control is
            unenforced project-wide). ParseTypeSection now stops at the first
            ident not followed by `=`, i.e. the next member/visibility word.
            NOTE: two specializations of one generic re-register the same
            names; first registration wins on lookup. }
          if CurTok.Kind = tkType then
          begin
            Inc(TypeSectionDepth);
            ParseTypeSection;
            Dec(TypeSectionDepth);
            continue;
          end;

          { `const` / `class const` section inside a class body (FPC/Delphi):

              TFoo = class
              const MaxItems = 16;
              class const Version = 3;

            Parsed as GLOBAL constants, exactly as the nested `type` section above is
            parsed as global type aliases — pxx does not scope class-local declarations
            (access control is unenforced project-wide), and a constant has no storage,
            so there is nothing to scope. `class const` and `const` are the same thing:
            a constant is already per-class, not per-instance. Neither parsed before —
            `const` fell into the field parser, which demanded a ':' after the name. }
          { THE `class` OPENER — ONE lookahead point, not five, and it
            DIAGNOSES. Each member kind used to carry its own `(tkClass) and
            (Tokens[TokPos].Kind = X)` test, so `class X` for an X nobody had
            enumerated matched none of them, fell to the member-loop terminus,
            and was SKIPPED: the `class` was stepped over and whatever followed
            was parsed as an ordinary member. `class wibble: LongInt;` compiled
            as a plain INSTANCE field — the class-ness discarded, no
            diagnostic. That is the same silent-absorption this loop has been
            bitten by twice already (`class constructor` wired to nothing, a
            property's `default <value>` operand).

            BOTH KEYWORD ORDERS ARE REAL, which is why this is a loop and not
            two tests. `class generic function Twice<T>` is ours
            (test/generic_xunit_method_units/uxgm.pas:10); `generic class
            function Add<T>` is FPC's, and it is what tgenfunc3.pp actually
            contains — measured, because the ticket recorded that file as
            `class class function` and it is not. A repeated `class` is
            absorbed rather than refused: nothing in the corpus writes it, and
            accepting what FPC rejects is not a defect.

            `class of` is a TYPE, never a member, so it is left alone.

            The list below is still an enumeration — `class` genuinely changes
            what each kind MEANS (a class var is not a var, a class property is
            not a property), so no dispatch can be written without knowing the
            set. What changes is that there is now ONE of it and it ERRORS,
            instead of five that fall through in silence.
            bug-p-the-class-body-class-opener-is-a-hand-maintained-lookahead-list }
          sawClassKw := False;
          while True do
          begin
            if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
               (Tokens[TokPos].Kind <> tkOf) then
            begin
              sawClassKw := True;
              Next;
            end
            else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'generic') and
                    (TokPos < TokCount) and
                    ((Tokens[TokPos].Kind = tkProcedure) or
                     (Tokens[TokPos].Kind = tkFunction) or
                     (Tokens[TokPos].Kind = tkClass)) then
              Next
            else
              Break;
          end;
          { `class operator` is a REAL construct that pxx does not implement in a
            CLASS body -- the record body has its own arm for it
            (ParseRecordFields, the signature-only skip) and this loop has
            none. It gets its own sentence because the generic list below would
            read as "you mistyped", and the writer did not: they wrote a
            construct we do not support. Measured against pin v407, which
            refuses it too -- as `expected ':' before <name>`, i.e. the
            silent-absorption symptom this opener exists to end: the `class`
            was stepped over and `operator` was read as a FIELD NAME. So this
            is a better message for the same refusal, not a narrowing. No file
            outside test/ writes it in a class body. }
          if sawClassKw and (CurTok.Kind = tkIdent) and
             CaseEqual(CurTok.SVal, 'operator') then
            Error('`class operator` is not supported in a class body yet — ' +
                  'it is implemented for RECORD types only');
          { `threadvar` / `class threadvar` in a class or record body, for the
            same reason and by the same argument as `class operator` above: the
            writer wrote a construct, and without this the `threadvar` is read as
            a FIELD NAME and the complaint arrives one token later as `expected
            ':' before Test`. That symptom is what tclass17 and terecs21 were
            passing on -- they are %FAIL rows, so ANY refusal passes them, and
            the refusal they were getting had nothing to do with their subject.
            Re-measured 2026-09-09 after plain `threadvar` landed, which is when
            the ticket said to look. Four rows: tclass17, terecs21 (plain) and
            tclass16, terecs20 (`class threadvar`). Only the plain form is
            refused now: after `class` it is a per-thread class var, which FPC
            accepts and ParseClassVarSection parses (tclass16, terecs20 compile).
            feature-p-class-threadvar-in-a-class-or-record-body
            feature-p-threadvar-is-not-supported-at-any-scope }
          if (not sawClassKw) and (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'threadvar') then
            Error('threadvar is not allowed in a class or record body: it declares '
                + 'per-thread storage with the lifetime of the program, and a class '
                + 'body declares members of an INSTANCE. FPC rejects it here too. '
                + 'Declare it at unit or program level; `class var` is the class-wide '
                + '(process-wide) member this looks like.');
          if sawClassKw and
             not ((CurTok.Kind = tkConst) or (CurTok.Kind = tkVar) or
                  (CurTok.Kind = tkProperty) or (CurTok.Kind = tkProcedure) or
                  (CurTok.Kind = tkFunction) or
                  ((CurTok.Kind = tkIdent) and
                   (CaseEqual(CurTok.SVal, 'constructor') or
                    CaseEqual(CurTok.SVal, 'destructor') or
                    CaseEqual(CurTok.SVal, 'threadvar')))) then
            Error('`class` here must be followed by const, var, threadvar, property, ' +
                  'procedure, function, constructor or destructor');

          if (CurTok.Kind = tkConst) then
          begin
            { Scope this const section to the class: each entry registers under a
              mangled key + a ClassConst registry row (owner ci + visibility)
              instead of the global tables — bug-pascal-class-const-visibility. }
            ParseConstSection(ci, curVis, False);
            continue;
          end;

          { class var x[, y]: T; — one shared GLOBAL slot per class (not per
            instance), addressed as TClass.x or obj.x. Registered in the ClassVar
            table; storage is an anonymous global var (CurProc < 0 here).

            THE BODY MOVED TO ParseClassVarSection so the RECORD body can call
            the same one. It used to live here, and the record arm carried a
            refusal saying pxx had no shared-storage model for record class
            vars — which was true only in the sense that nothing called this.
            The SAME type parser + allocator the `var` section uses is what
            makes a class var take every type a global can: arrays (inline and
            named, fixed and dynamic, N-D), sets, pointers, enums, proc types.
            It used to be `ParseTypeKind + AllocVar`, which reserved a SCALAR
            slot for an array type — indexing worked, Length() silently answered
            garbage, and an inline `array[...] of T` did not parse at all. }
          if sawClassKw and ((CurTok.Kind = tkVar) or
             ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'threadvar'))) then
          begin
            cvFrom := ClassVarCount;
            ParseClassVarSection(ci);
            while cvFrom < ClassVarCount do begin ClassVarVis[cvFrom] := curVis; Inc(cvFrom); end;
            continue;
          end;

          { `class property` — parsed like a plain property below (its accessors
            are static class methods; dispatch is b299). FPC forbids PUBLISHING
            one — class properties are not streamable (tclass14b %FAIL). The
            implicit default section stays lenient (pxx treats every class as
            $M+, so erroring there would reject plain Delphi code). }
          sawClassProp := False;
          if sawClassKw and (CurTok.Kind = tkProperty) then
          begin
            if curPublishedExplicit then
              Error('a class property cannot be published');
            sawClassProp := True;   { …and `stored` is the same rule; see ParsePropertyTailDirectives }
          end;

          { `generic` before a method header -- the objfpc surface of a generic
            METHOD -- WAS CONSUMED HERE, by an arm identical to the one now in
            the opener above. It is gone rather than kept as a second chance:
            the opener runs unconditionally before this point with the same
            predicate, and the only arms between the two `continue` instead of
            advancing the token, so this could never fire again. A dead arm
            that looks live is the next reader's wrong answer.
            feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }

          isClassMethod := False;
          isClassCtorDtor := False;
          if sawClassKw and ((CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction)) then
            isClassMethod := True
          { ...and `class constructor` / `class destructor`, which are neither
            constructors nor ordinary class methods: FPC runs them ONCE,
            automatically, around the program rather than at a call site. They
            were not in this opener at all, so they fell past every arm to the
            member-loop terminus, which stepped over the `class` and let the
            ORDINARY constructor arm take what was left. The class-ness was
            discarded and the routine was wired to nothing: the body compiled,
            `TC.Init;` was refused with `expected ':=' before ';'`, and class
            state a class constructor sets stayed at its zero value with no
            diagnostic until d754eeef1 added a warning.

            Registered here as a STATIC class method and NOT as a constructor --
            UMthIsCtor drives instance allocation, which this must never do --
            so the name resolves like any `class procedure`. What makes it RUN
            is the implementation header, in ParseSubroutine: it registers the
            body in InitProcs/FiniProcs, the same list a unit's
            `initialization` section uses.
            bug-p-a-class-constructor-is-accepted-and-never-runs }
          else if sawClassKw and (CurTok.Kind = tkIdent) and
                  (CaseEqual(CurTok.SVal, 'constructor') or
                   CaseEqual(CurTok.SVal, 'destructor')) then
          begin
            isClassMethod := True;
            isClassCtorDtor := True;
          end;

          if (CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction) or
             ((CurTok.Kind = tkIdent) and (CaseEqual(CurTok.SVal, 'constructor') or CaseEqual(CurTok.SVal, 'destructor'))) then
          begin
            { `{$PYSTAR}` on the line above this member — the class-method twin
              of the capture in ParseSubroutine, which this path does NOT go
              through (it registers its own proc at FindProcOverloadRec/
              RegisterProc below). Same convention: the marker recorded the
              token index this header STARTS at, which is TokPos - 1 with CurTok
              on the `function`/`procedure`/`constructor` keyword. Consumed by
              the RegisterProc further down. }
            PasHdrPyStar := False;
            for i := 0 to PasPyStarCount - 1 do
              if PasPyStarTok[i] = TokPos - 1 then
              begin
                PasHdrPyStar := True;
                PasPyStarUsed[i] := True;
                Break;
              end;
            mIsFunc := CurTok.Kind = tkFunction;
            isConstructor := False;
            isDestructor := False;
            if CurTok.Kind = tkIdent then
            begin
              { `class constructor` is NOT a constructor -- see the opener
                above. Leaving isConstructor True here would give it
                UMthIsCtor, and a `TC.Init` call would allocate an instance. }
              isConstructor := CaseEqual(CurTok.SVal, 'constructor') and not isClassCtorDtor;
              isDestructor := CaseEqual(CurTok.SVal, 'destructor') and not isClassCtorDtor;
              Next;
            end
            else
              Next;

            if not IsMethodNameTok then Error('expected method name');
            mname := GetTokenStr(TokPos - 1);   { keyword-token names carry no SVal }
            mnOff := Tokens[TokPos-1].SOffset;
            mnLen := Tokens[TokPos-1].SLen;
            Next;

            { A METHOD RESOLUTION CLAUSE, not a method: what was just read as
              the member name is an INTERFACE name and the `.` proves it --

                function IFoo.SomeMethod = IFoo_SomeMethod;

              It declares nothing. It redirects one interface SLOT to a
              differently-named method of this class, which is the only way to
              spell a class implementing two interfaces that both declare
              `Execute`. Recorded by NAME and resolved at the IMT build: the
              implementing method is allowed to appear BELOW the clause, so
              there is nothing to bind to yet at this point.

              Placed before the generic-method arm because that arm keys on a
              `<` and this shape has a `.`, so neither can shadow the other;
              placed after the name read because the interface name arrives
              through exactly the same IsMethodNameTok path a member name does.
              feature-p-interface-method-resolution-clauses }
            if CurTok.Kind = tkDot then
            begin
              mrIntfCi := FindUClass(mname);
              if mrIntfCi < 0 then
                Error('method resolution clause names an unknown interface: ' + mname);
              if not UClsIsInterface[mrIntfCi] then
                Error('method resolution clause needs an INTERFACE before the dot, got: ' + mname);
              Next;
              if not IsMethodNameTok then Error('expected interface method name after ''.''');
              mrMOff := Tokens[TokPos-1].SOffset; mrMLen := Tokens[TokPos-1].SLen;
              Next;
              Expect(tkEq, '=');
              if not IsMethodNameTok then Error('expected implementing method name after ''=''');
              mrIOff := Tokens[TokPos-1].SOffset; mrILen := Tokens[TokPos-1].SLen;
              Next;
              if CurTok.Kind = tkSemicolon then Next;
              if MethResolCount >= MAX_METHRESOL then
                Error('too many method resolution clauses');
              MethResolCls[MethResolCount]   := ci;
              MethResolIntf[MethResolCount]  := mrIntfCi;
              MethResolMNOff[MethResolCount] := mrMOff;
              MethResolMNLen[MethResolCount] := mrMLen;
              MethResolINOff[MethResolCount] := mrIOff;
              MethResolINLen[MethResolCount] := mrILen;
              Inc(MethResolCount);
              continue;
            end;

            { `Add<T>` -- a generic METHOD. Rewrite the declaration, its
              definition and every use into one ordinary method per concrete
              type argument, then re-read this member from the first token
              written. Both surfaces arrive here: the objfpc `generic` keyword
              was consumed above and the Delphi spelling never had one.
              feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
            if (CurTok.Kind = tkLt) and (TokPos >= 3) and
               ((Tokens[TokPos - 3].Kind = tkFunction) or
                (Tokens[TokPos - 3].Kind = tkProcedure)) then
            begin
              gmKw := TokPos - 3;
              if (gmKw >= 1) and (Tokens[gmKw - 1].Kind = tkClass) then Dec(gmKw);
              ExpandGenericMethod(gmKw, TokPos - 1);
              continue;
            end;

            if DelphiMode and (ci >= 0) then
              NoteDeclHeader(GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci]) + '.' + mname);
            mNParams := 0; mOpenStart := OpenElemTop;
            mRetType := tyInteger;
            if CurTok.Kind = tkLParen then
            begin
              Next;
              mDoneArgs := False;
              while (CurTok.Kind <> tkRParen) and not mDoneArgs do
              begin
                mIsByRef := False;
                mSawConst := False;
                if (CurTok.Kind = tkVar) or
                   ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'out')) then
                begin
                  mIsByRef := True;
                  Next;
                end
                else if IsConstParamTok then
                begin mSawConst := True; Next; end;
                mStartIdx := mNParams; mSig := -1;
                mDoneParam := False;
                while IsDeclNameTok and not mDoneParam do
                begin
                  CheckParamCap(mNParams);
                  mPNames[mNParams] := CurTok.SVal; Inc(mNParams); Next;
                  if not Eat(tkComma) then mDoneParam := True;
                  if CurTok.Kind = tkColon then mDoneParam := True;
                end;
                mIsArr := False;
                mDyn := 0;
                mIsUntyped := False;
                mHasDefault := False;
                mDefaultVal := 0;
                mDefaultIsStr := False;
                mDefaultIsFloat := False;
                mDefaultIsSet := False;
                mDefaultSOff := 0;
                mDefaultSLen := 0;
                if CurTok.Kind <> tkColon then
                begin
                  { Untyped method param (`var B` / `const B`, no type) — mirror the
                    standalone-routine path: by-ref, any arg type, address passed. }
                  if not (mIsByRef or mSawConst) then
                    Error('untyped parameter requires var, const, or out');
                  mIsUntyped := True; mIsByRef := True; mTk := tyPointer;
                  LastTypeRecId := REC_NONE;
                end
                else
                begin
                  Expect(tkColon, ':');
                  if CurTok.Kind = tkArray then
                  begin
                    Next;
                    Expect(tkOf, 'of');
                    mTk := ParseOpenArrayElem;
                    mIsArr := True;
                    for i := mStartIdx to mNParams-1 do NoteOpenElem(i);
                  end
                  { ...and the NAMED array type -- see ParamNamedArrayType. The
                    implementation header repairs this row for an ordinary
                    method, which is why `virtual; abstract` is where it shows. }
                  else if ParamNamedArrayType(mTk, mDyn) then
                    mIsArr := True
                  else
                  begin
                    mTk := ParseTypeKind;
                    mSig := ParamSigAlias(mTk, False);
                  end;
                  { Default value: `n: Integer = 5` — mirror ParseSubroutine
                    (~13915). Constant-folded; a call omitting the trailing arg
                    supplies it (ctor fill at ~5609, general fill in ir.inc). }
                  if CurTok.Kind = tkEq then
                  begin
                    Next;
                    ParseParamDefaultValue(mTk, Ord(LastTypePointerElemTk), mIsArr and (mDyn <= 0), mDefaultVal, mDefaultIsStr, mDefaultIsFloat,
                                           mDefaultIsSet, mDefaultSOff, mDefaultSLen);
                    mHasDefault := True;
                  end;
                end;
                { A `const` record/variant param is passed by reference — must
                  match ParseSubroutine's rule, or a call lowered BEFORE the
                  implementation body uses the by-value convention while the
                  compiled body expects an address (silently truncating on
                  x86-64 only when RecSize<=8; a hard backend error on i386).
                  See bug-method-call-before-body-byvalue-small-record-arg. }
                if mSawConst and ((mTk = tyRecord) or (mTk = tyVariant)) and not mIsArr then
                  mIsByRef := True;
                for i := mStartIdx to mNParams-1 do
                begin
                  mPTypes[i] := mTk;
                  mPTypesRec[i] := LastTypeRecId;
                  mPStrElemTk[i] := ParamStrElemOf(mTk); mPStrCap[i] := ParamStrCapOf(mTk);
                  mPPtrElemTk[i] := IntToTypeKind(ParamPtrElemOf(mTk)); mPPtrRec[i] := ParamPtrRecOf(mTk);
                  mPAliases[i] := mSig;
                  mPArr[i] := mIsArr;
                  mPDynA[i] := mDyn;
                  mPByRef[i] := mIsByRef;
                  mPConst[i] := mSawConst;
                  mPUntyped[i] := mIsUntyped;
                  mPDefault[i] := mHasDefault;
                  mPDefaultVal[i] := mDefaultVal;
                  mPDefaultIsStr[i] := mDefaultIsStr;
                  mPDefaultIsFloat[i] := mDefaultIsFloat;
                  mPDefaultIsSet[i] := mDefaultIsSet;
                  mPDefaultSOff[i] := mDefaultSOff;
                  mPDefaultSLen[i] := mDefaultSLen;
                end;
                if not Eat(tkSemicolon) then mDoneArgs := True;
              end;
              Expect(tkRParen, ')');
            end;

            mRetPtrElemTk := Ord(tyUnknown);
            mRetPtrAlias := -1;
            mRetPtrStrElemTk := 0;
            mRetPtrElemRec := REC_NONE;
            mRetStrElemTk := 0;
            mRetStrCap := 0;
            mRetPtrDepth := 0; mRetPtrBaseTk := Ord(tyUnknown); mRetPtrBaseRec := REC_NONE;
            mRetIsDynArr := False; mRetDynDepth := 0; mRetElemTk := tyUnknown; mRetElemRec := REC_NONE;
            mRetFixedArrBytes := 0; mRetArrAi := -1; mRetProcSig := -1;
            mRetSetEnumId := -1; mRetSetElemTk := 0;
            if mIsFunc then
            begin
              Expect(tkColon, ':');
              { The shared parse: a method called above its own body, and an interface
                method, have only this row to say that the result is an array.
                bug-p-an-array-result-of-a-method-called-before-its-body-is-an-element }
              mRetRecId := REC_NONE;
              mRetSem := SEM_NONE;
              ParseFuncReturnTypeShape(mRetType, mRetIsDynArr, mRetDynDepth, mRetElemTk,
                                       mRetElemRec, mRetFixedArrBytes, mRetArrAi,
                                       mRetSem, mRetSetEnumId, mRetSetElemTk, mRetStrElemTk, mRetStrCap,
                                       mRetRecId, mRetProcSig,
                                       mRetPtrElemTk, mRetPtrStrElemTk, mRetPtrElemRec,
                                       mRetPtrDepth, mRetPtrBaseTk, mRetPtrBaseRec, mRetPtrAlias);
            end
            else
            begin
              mRetRecId := REC_NONE;
              mRetSem := -1;
            end;
            Eat(tkSemicolon);

            { ...unless the method is `static`, which in FPC means NO Self at
              all -- read here by lookahead over the directive run, which the
              loop seventy lines below has not reached yet, and which discards
              `static` as parse-and-ignore on the reasoning that "`class`
              already makes a method static". It does not: an ordinary `class
              function` HAS a hidden Self (the metaclass) and depends on it.
              bug-p-a-static-class-functions-address-carries-a-hidden-self }
            mNoSelf := isClassCtorDtor or StaticDirectiveAheadInMethodHeader(True);

            { The DECL side's twin of the impl-side Self injection: every method carries a
              Self at index 0, and a CLASS method's Self is the metaclass -- a class
              reference (tyPointer), not an instance. The two sides must agree or the
              impl never binds to its declaration ("unresolved forward"). }
            if not mNoSelf then
            begin
              CheckParamCap(mNParams);   { Self takes a slot }
              for i := mNParams downto 1 do
              begin
                mPNames[i] := mPNames[i-1];
                mPTypes[i] := mPTypes[i-1];
                mPTypesRec[i] := mPTypesRec[i-1];
                mPStrElemTk[i] := mPStrElemTk[i-1]; mPStrCap[i] := mPStrCap[i-1];
                mPPtrElemTk[i] := mPPtrElemTk[i-1]; mPPtrRec[i] := mPPtrRec[i-1];
                mPAliases[i] := mPAliases[i-1];
                mPArr[i]   := mPArr[i-1];
                mPDynA[i]  := mPDynA[i-1];
                mPByRef[i] := mPByRef[i-1];
                mPConst[i] := mPConst[i-1];
                mPUntyped[i] := mPUntyped[i-1];
                mPDefault[i] := mPDefault[i-1];
                mPDefaultVal[i] := mPDefaultVal[i-1];
                mPDefaultIsStr[i] := mPDefaultIsStr[i-1];
                { ...AND the float flag, which this loop alone forgot. The
                  INTERFACE-method shift loop in this same file copies all six
                  default channels; this one copied five, so a class method's
                  `d: Double = 2.5` moved one slot right with its IEEE-bits
                  value and a stale IsFloat beside it. I could not construct a
                  program that reads the wrong value -- the defaults that reach
                  a call come from the IMPLEMENTATION row, so the declaration
                  row's flag is not consulted on any path I could reach -- and
                  it is fixed anyway, because the loop's contract is "shift the
                  row" and a sibling loop twenty lines of file away shows what
                  the row is. An omission that is currently unreachable is still
                  an omission, and the next path to read this row inherits it. }
                mPDefaultIsFloat[i] := mPDefaultIsFloat[i-1];
                mPDefaultIsSet[i] := mPDefaultIsSet[i-1];
                mPDefaultSOff[i] := mPDefaultSOff[i-1];
                mPDefaultSLen[i] := mPDefaultSLen[i-1];
              end;
              mPNames[0] := 'Self';
              if isClassMethod then mPTypes[0] := tyPointer
              else mPTypes[0] := tyClass;
              mPTypesRec[0] := REC_NONE;   { must agree with the impl side's Self }
              mPStrElemTk[0] := 0; mPStrCap[0] := 0;
              mPPtrElemTk[0] := tyUnknown; mPPtrRec[0] := REC_NONE;
              mPAliases[0] := -1;
              mPArr[0]   := False;
              mPDynA[0]  := 0;
              mPByRef[0] := False;
              mPConst[0] := False;
              mPUntyped[0] := False;
              mPDefault[0] := False;
              mPDefaultVal[0] := 0;
              mPDefaultIsStr[0] := False;
              mPDefaultIsSet[0] := False;
              mPDefaultSOff[0] := 0;
              mPDefaultSLen[0] := 0;
              mNParams := mNParams + 1;
            end;

            { The ROW's registered name, not `tname` as written. AddClassLikeType
              gives a NESTED type a qualified name (`TOuter.TInner`) whenever the
              bare one is already taken, so `tname` and the row disagree exactly
              in the nested case -- and the out-of-line implementation names its
              proc after the row. Two spellings, two procs: the declaration's had
              the callers and no body. Same reason the impl side reads the row;
              one source of truth, so they cannot drift.
              bug-p-a-nested-class-method-called-from-inside-its-generic-outer-is-unresolved }
            if ci >= 0 then
              mFullName := GetTokenStrFromRaw(UClsNOff[ci], UClsNLen[ci])
            else
              mFullName := tname;
            AppendChar(mFullName, '.');
            for i := 1 to Length(mname) do AppendChar(mFullName, mname[i]);

            { REC-AWARE decl lookup and registration: two same-arity overloads whose
              class/record param identities differ are DIFFERENT overloads. The
              rec-blind FindProcOverload found `Add(AnObject: TJSONObject)` when
              registering `Add(Item: TJSONData)`'s sibling, so both DECLS shared one
              proc and each IMPL body clobbered the other's — fpjson's
              `Add(TJSONData(AnObject))` then re-dispatched to Add(TJSONObject) and
              recursed to stack overflow (bug-pascal-overload-impl-decl-signature-match). }
            { Self was put in front unless the method is static }
            mOpenShift := 0;
            if mNParams > 0 then mOpenShift := Ord(mPNames[0] = 'Self');
            for i := 0 to mNParams-1 do mPElemDyn[i] := 0;
            for i := mOpenStart to OpenElemTop - 1 do
              mPElemDyn[OpenElemParam[i] + mOpenShift] := OpenElemDyn[i];
            SigNoSelf := Ord(mNoSelf);
            SigArrOn := True;
            for i := 0 to mNParams - 1 do
              if i < MAX_PROC_PARAMS then SigArrAi[i] := -mPDynA[i];
            mpi := FindProcOverloadRec(mFullName, mNParams, mPTypes, mPTypesRec, mPStrElemTk, mPPtrElemTk, mPPtrRec, mPArr, mPByRef, mPAliases, mPDynA, mPElemDyn);
            if mpi >= 0 then OpenElemTop := mOpenStart;
            if mpi < 0 then
            begin
              mpi := RegisterProc(mFullName, mIsFunc, mRetType, mNParams, mPNames, mPTypes);
              ApplyOpenElems(mpi, mOpenStart, mOpenShift);
              Procs[mpi].BodyAddr := -1;
              for i := 0 to mNParams-1 do
              begin
                if (i < MAX_PROC_PARAMS) and
                   ((mPTypes[i] = tyClass) or (mPTypes[i] = tyRecord)) then
                  ProcParamRecId[mpi * MAX_PROC_PARAMS + i] := mPTypesRec[i];
                { see the twin site above: the width and the pointee are both
                  part of the signature }
                if i < MAX_PROC_PARAMS then
                  ProcParamStrElemTk[mpi * MAX_PROC_PARAMS + i] := mPStrElemTk[i];
                if i < MAX_PROC_PARAMS then
                  ProcParamStrCap[mpi * MAX_PROC_PARAMS + i] := mPStrCap[i];
                if i < MAX_PROC_PARAMS then
                  begin
                  ProcParamPtrElemTk[mpi * MAX_PROC_PARAMS + i] := Ord(mPPtrElemTk[i]);
                  ProcParamPtrElemRec[mpi * MAX_PROC_PARAMS + i] := mPPtrRec[i];
                  end;
                SetParamSigAlias(mpi, i, mPAliases[i]);
              end;
              if (mRetType = tyClass) or (mRetType = tyRecord) then ProcRetRecId[mpi] := mRetRecId;
              if mIsFunc and SemKindMatches(mRetType, mRetSem) then ProcRetSemId[mpi] := mRetSem;
              if mIsFunc and (mRetType = tyAnsiString) then
                ProcRetStrElemTk[mpi] := mRetStrElemTk;
              { Unguarded on purpose -- the twin of this pair a thousand lines up
                carries the reasoning. Both were written under an unbraced `if`
                and indented as though guarded. }
              ProcRetStrCap[mpi] := mRetStrCap;
              if mIsFunc then
              begin
                ProcRetIsDynArray[mpi] := mRetIsDynArr;
                ProcRetDynDepth[mpi] := mRetDynDepth;
                ProcRetFixedArrBytes[mpi] := mRetFixedArrBytes;
                ProcRetArrAi[mpi] := mRetArrAi;
                ProcRetElemTk[mpi] := mRetElemTk;
                ProcRetElemRec[mpi] := mRetElemRec;
                ProcRetSetEnumId[mpi] := mRetSetEnumId;
                ProcRetSetElemTk[mpi] := mRetSetElemTk;
                ProcRetProcSig[mpi] := mRetProcSig;
              end;
              if mIsFunc and (mRetType = tyPointer) then
              begin
                ProcRetPtrElemTk[mpi] := mRetPtrElemTk;
                ProcRetPtrAlias[mpi] := mRetPtrAlias;
                ProcRetPtrElemStrTk[mpi] := mRetPtrStrElemTk;
                ProcRetPtrElemRec[mpi] := mRetPtrElemRec;
                ProcRetPtrDepth[mpi] := mRetPtrDepth;
                ProcRetPtrBaseTk[mpi] := mRetPtrBaseTk;
                ProcRetPtrBaseRec[mpi] := mRetPtrBaseRec;
              end;
              for i := 0 to mNParams-1 do
              begin
                if (i < MAX_PROC_PARAMS) then ProcParamUntyped[mpi * MAX_PROC_PARAMS + i] := mPUntyped[i];
                if (i < MAX_PROC_PARAMS) and mPDefault[i] then
                begin
                  ProcParamHasDefault[mpi * MAX_PROC_PARAMS + i] := True;
                  ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + i] := mPDefaultVal[i];
                  ProcParamDefaultIsStr[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsStr[i];
                  ProcParamDefaultIsFloat[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsFloat[i];
                  ProcParamDefaultIsSet[mpi * MAX_PROC_PARAMS + i] := mPDefaultIsSet[i];
                  ProcParamDefaultSOff[mpi * MAX_PROC_PARAMS + i] := mPDefaultSOff[i];
                  ProcParamDefaultSLen[mpi * MAX_PROC_PARAMS + i] := mPDefaultSLen[i];
                end;
                if i < MAX_PROC_PARAMS then ProcParamFixedArr[mpi * MAX_PROC_PARAMS + i] := mPArr[i] and (mPDynA[i] < 0);
                if (i < MAX_PROC_PARAMS) and mPArr[i] and (mPDynA[i] < 0) then ProcParamArrAi[mpi * MAX_PROC_PARAMS + i] := -mPDynA[i];
                Procs[mpi].Params[i].IsArray := mPArr[i];
                Procs[mpi].Params[i].IsRef := mPByRef[i] or ParamGoesByAddress(mPTypes[i], mPTypesRec[i], mPArr[i]);
                { ...and ProcParamExplicitByRef: see the note in
                  ParseRecordMethodDecl. A method WITH an implementation header
                  had this repaired by ParseSubroutine; `virtual; abstract` has
                  no header, and this is the write that reaches it. }
                if i < MAX_PROC_PARAMS then
                  ProcParamExplicitByRef[mpi * MAX_PROC_PARAMS + i] := mPByRef[i];
                if (i < MAX_PROC_PARAMS) and (mPDynA[i] > 0) then
                  ProcParamDynDepth[mpi * MAX_PROC_PARAMS + i] := mPDynA[i];
                if i < MAX_PROC_PARAMS then ProcParamIsConst[mpi * MAX_PROC_PARAMS + i] := mPConst[i];
                if (mPTypes[i] = tyClass) or (mPTypes[i] = tyRecord) then
                  Procs[mpi].Params[i].SymIdx := -1;
              end;
            end;

            isVirtual := False;
            isOverride := False;
            isAbstract := False;
            isOverloadDir := False;
            { `overload` is a real TOKEN (tkOverload), every other directive is a
              plain identifier — so a tkIdent-only guard silently walked past it.
              A lone trailing `overload;` then got skipped by luck, but
              `reintroduce; overload; virtual;` left `virtual` to be read as a
              FIELD name, which demands ':' and died on the ';'
              (bug-pascal-class-body-overload-directive). }
            while ((CurTok.Kind = tkIdent) and
                  (CaseEqual(CurTok.SVal, 'virtual') or
                   CaseEqual(CurTok.SVal, 'override') or
                   CaseEqual(CurTok.SVal, 'abstract') or
                   CaseEqual(CurTok.SVal, 'dynamic') or
                   CaseEqual(CurTok.SVal, 'inline') or
                   CaseEqual(CurTok.SVal, 'static') or
                   CaseEqual(CurTok.SVal, 'reintroduce') or
                   { `final` — seals a virtual method against further override. pxx does
                     not enforce it (nothing else here is enforced either), so it is
                     parse-and-ignore like `reintroduce`. Unconsumed it desynced the
                     member loop. }
                   CaseEqual(CurTok.SVal, 'final') or
                   CaseEqual(CurTok.SVal, 'deprecated') or
                   CaseEqual(CurTok.SVal, 'platform') or
                   CaseEqual(CurTok.SVal, 'unimplemented') or
                   CaseEqual(CurTok.SVal, 'library') or
                   CaseEqual(CurTok.SVal, 'experimental'))) or
                  (CurTok.Kind = tkOverload) or IsCallConvDirectiveTok or
                  IsInertRoutineDirectiveTok do
            begin
              { virtual/override/abstract drive dispatch; dynamic = virtual
                (FPC: same semantics, different table — pxx has one VMT).
                inline/overload/static/reintroduce + hint directives are
                parse-and-ignore: overload resolution is signature-keyed
                anyway, `class` already makes a method static, and
                reintroduce only silences an FPC hint. `deprecated` may
                carry a message string literal. }
              if CaseEqual(CurTok.SVal, 'virtual') or CaseEqual(CurTok.SVal, 'dynamic') then isVirtual := True;
              if CaseEqual(CurTok.SVal, 'override') then isOverride := True;
              { `overload` is no longer parse-and-ignore. Its ABSENCE is what
                makes a descendant method HIDE every inherited method of the
                same name, which is the rule the note above assumed away:
                "overload resolution is signature-keyed anyway" holds only
                while no two candidates both accept the argument. When they
                do, the call went silently to the parent's.
                bug-p-a-descendant-method-does-not-hide-the-inherited-one }
              if CurTok.Kind = tkOverload then isOverloadDir := True;
              if CaseEqual(CurTok.SVal, 'abstract') then
              begin
                isVirtual := True;   { abstract implies virtual }
                isAbstract := True;
                { An abstract method has no body and relies on a descendant to supply one.
                  A sealed class can never HAVE a descendant, so the method could never be
                  implemented and any call would dispatch into nothing (tsealed2). }
                if (ci >= 0) and UClsSealed[ci] then
                  Error('a sealed class cannot have an abstract method');
              end;
              if CaseEqual(CurTok.SVal, 'deprecated') and (TokPos < TokCount) and
                 (Tokens[TokPos].Kind = tkString) then
                Next; { skip the message literal (consumed by the Next below) }
              Next;
              Eat(tkSemicolon);
            end;
            if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'message') and
               (not (Tokens[TokPos].Kind in [tkColon, tkComma])) then   { a FIELD may be called message }
            begin
              Next;
              if CurTok.Kind = tkString then
              begin
                if Length(CurTok.SVal) > 255 then Error('message text is longer than 255 characters');
                if MsgTxtCount >= Length(MsgTxt) then SetLength(MsgTxt, MsgTxtCount * 2 + 16);
                { the same text, the same id }
                msgI := 0;
                while (msgI < MsgTxtCount) and (MsgTxt[msgI] <> CurTok.SVal) do Inc(msgI);
                if msgI = MsgTxtCount then
                begin
                  MsgTxt[msgI] := CurTok.SVal;
                  Inc(MsgTxtCount);
                end;
                msgId := -Int64(msgI) - 1;
                Next;
              end
              else msgId := ConstEval;
              if MsgMethCount >= Length(MsgMethCls) then
              begin
                SetLength(MsgMethCls, MsgMethCount * 2 + 16);
                SetLength(MsgMethIdx, MsgMethCount * 2 + 16);
                SetLength(MsgMethId, MsgMethCount * 2 + 16);
              end;
              MsgMethCls[MsgMethCount] := ci;
              MsgMethIdx[MsgMethCount] := UMthCount;   { the row AddUMeth makes next }
              MsgMethId[MsgMethCount] := msgId;
              Inc(MsgMethCount);
              Eat(tkSemicolon);
            end;

            mCdeclTok := CdeclTokBehindHeader;
            mOverridden := -1;
            AddUMeth(ci, mnOff, mnLen, mpi);
            mmi := UMthCount - 1;
            UMthIsStatic[mmi] := isClassMethod;
            UMthNoSelf[mmi] := mNoSelf;
            if UMthProc_[mmi] >= 0 then ProcNoSelf[UMthProc_[mmi]] := mNoSelf;
            { `enumerator MoveNext;` on a CLASS or RECORD method -- the sibling of
              the interface arm, and it had to be read HERE rather than at the top
              of the member loop: a class body has FIELDS, so an unconsumed
              `enumerator` is taken as a field name and the loop answers
              `expected ':' before 'MoveNext'`. The directive belongs to the
              method just registered, and this is the first point where that
              method has a row to point at. }
            mEnumRole := EatEnumeratorMemberDirective;
            if mEnumRole = 1 then UClsEnumMoveNextM[ci] := mmi
            else if mEnumRole = 2 then
              Error('enumerator Current: expected on a property, not a method');
            { No `overload` and no `override` => this declaration HIDES every
              inherited method of the name. A CONSTRUCTOR is excluded: FPC
              treats constructors as always overloaded across a hierarchy
              (`TDer.Create` alongside an inherited `Create(x)` is ordinary),
              and hiding them would break every class that adds a ctor. }
            UMthHidesInherited[mmi] :=
              (not isOverloadDir) and (not isOverride) and (not isConstructor);
            UMthIsCtor[mmi] := isConstructor;
            UMthPub[mmi] := curPublished;
            UMthVis[mmi] := curVis;

            { OVERRIDE BEATS THE VIRTUAL THAT `abstract` IMPLIES, and the
              precedence is the whole bug. `procedure Say; override; abstract;`
              sets BOTH flags -- isAbstract sets isVirtual above, correctly,
              because an abstract method IS dispatched -- and this test used to
              be a bare `if isVirtual`, so the abstract row took the ALLOCATE
              arm and minted a fresh slot instead of inheriting its parent's.

              THE COMMENT ABOVE IS TRUE AND THE INFERENCE FROM IT IS NOT.
              "abstract implies virtual" is right; "therefore allocate a slot"
              does not follow, because `virtual` and `override` differ in
              exactly one respect -- whether the slot is NEW -- and abstract
              says nothing about that. Only the ROOT spelling `virtual;
              abstract;` allocates, and it still does: isOverride is False
              there.

              What it cost: for A -> B -> C with B declaring `override;
              abstract;` and C supplying a body, B minted slot 1, C's override
              found slot 1 through B, and A's slot 0 still pointed at TA.Say.
              So a call through an A-typed reference to a C instance ran A's
              body and printed a plausible wrong answer with no diagnostic,
              while `TB(a).Say` and `TC(a).Say` both reached C -- the two
              spellings that look like the harder cases were the ones that
              worked. bug-p-an-abstract-override-in-the-middle-of-a-chain-hides-the-concrete-override-below-it }
            if isVirtual and (not isOverride) then
            begin
              slot := UClsVirtCount[ci];
              UClsVirtCount[ci] := UClsVirtCount[ci] + 1;
              UMthVirSlot[mmi] := slot;
            end
            else if isOverride then
            begin
              slot := FindOverriddenSlot(parentCi, mname, mpi);
              { A root virtual has a slot number fixed at the ROOT, not one
                allocated per hierarchy — that is the whole point of reserving
                them, and it is what lets a static-TObject receiver dispatch.
                Checked before the materialisation hack below, so `Destroy`
                takes slot ROOT_VMT_DESTROY rather than a fresh one. }
              if slot < 0 then slot := RootVMTSlotOf(mname);
              if (slot < 0) and CaseEqual(mname, 'FreeInstance') then
              begin
                { TObject.FreeInstance: not a VMT slot but ext slot
                  EXT_SLOT_FREEINSTANCE of the class's extended data block
                  (UClsFreeInstMth). Called statically by name; Free's tail
                  reaches it through PXXFreeInstance on the runtime class. }
                UClsFreeInstMth[ci] := mmi;
                UMthVirSlot[mmi] := -1;
                FreeInstOverrideMet;
              end
              else if (slot < 0) and CaseEqual(mname, 'AfterConstruction') then
              begin
                { a construction through a class reference that is compiled
                  already does not look for the hook: compile again }
                UClsAfterMth[ci] := mmi;
                UMthVirSlot[mmi] := -1;
                AfterConstrMet := True;
                if MetaNewPlain then FreeInstOverrideMet;
              end
              else if (slot < 0) and CaseEqual(mname, 'BeforeDestruction') then
              begin
                if RootVMTSlotCount <= ROOT_VMT_DESTROY then
                  Error('cannot override BeforeDestruction: --compact-classes reserves no' +
                        ' root VMT slots (it is implied by --platform=esp)');
                UClsBeforeMth[ci] := mmi;
                UMthVirSlot[mmi] := -1;
              end
              else if (slot < 0) and (CaseEqual(mname, 'DefaultHandler') or CaseEqual(mname, 'Dispatch')) then
              begin
                { TObject's two message hooks: a slot of this hierarchy's own for
                  typed receivers, an ext slot for PXXDispatch }
                if CaseEqual(mname, 'Dispatch') then UClsDispMth[ci] := mmi else UClsDefHMth[ci] := mmi;
                slot := UClsVirtCount[ci];
                UClsVirtCount[ci] := UClsVirtCount[ci] + 1;
                UMthVirSlot[mmi] := slot;
              end
              else if (slot < 0) and (CaseEqual(mname, 'Destroy') or CaseEqual(mname, 'Create')) then
              begin
                { FPC's TObject.Destroy (and TComponent-style virtual Create) are
                  virtual, but pxx's implicit root carries no method table, so
                  `override` finds no parent slot. Materialise the root virtual on
                  first override: allocate a fresh slot exactly as `virtual` would,
                  so `destructor Destroy; override;` compiles and dispatches
                  (Free's desugar already calls Destroy virtually). A descendant's
                  own `Destroy; override;` then finds THIS slot via
                  FindParentVirtualSlot and chains correctly. inherited Destroy /
                  Create at the root boundary is a no-op (ParseInheritedCallAST).
                  See bug-tobject-destroy-not-virtual-override.

                  STILL REACHED, and deliberately: `Create` is not one of the
                  reserved root virtuals (FPC's TObject.Create is not virtual —
                  the virtual-constructor idiom is TComponent's), and under
                  --compact-classes nothing is reserved at all, so this is the
                  compact path for `Destroy` too. }
                slot := UClsVirtCount[ci];
                UClsVirtCount[ci] := UClsVirtCount[ci] + 1;
                UMthVirSlot[mmi] := slot;
              end
              else
              begin
                if slot < 0 then
                begin
                  { …and the one place --compact-classes has to say so by name.
                    Overriding Equals/GetHashCode/ToString needs a reserved root
                    slot; without one there is nothing for a static-TObject call
                    to dispatch through, and silently allocating a fresh
                    per-hierarchy slot is exactly the wrong answer that got
                    option A rejected. }
                  if CompactClasses and (CaseEqual(mname, 'Equals') or
                     CaseEqual(mname, 'GetHashCode') or CaseEqual(mname, 'ToString')) then
                    Error('cannot override ' + mname +
                          ': --compact-classes reserves no root VMT slots, so there is' +
                          ' no TObject.' + mname + ' to override. Drop --compact-classes' +
                          ' (it is implied by --platform=esp) to enable the root methods');
                  Error('cannot override: no virtual method found in parent chain: ' + mname);
                end;
                mOverridden := ResolveVMTSlotProc(parentCi, slot);
                UMthVirSlot[mmi] := slot;
              end;
            end;
            MarkCdeclMethod(mpi, mCdeclTok, mOverridden);
          end
          else if CurTok.Kind = tkProperty then
          begin
            ParsePropertyDecl(ci, curPublished, sawClassProp);
            if UPropCount > 0 then begin UPropVis[UPropCount - 1] := curVis; UPropIsClass[UPropCount - 1] := sawClassProp; end;
            mEnumRole := EatEnumeratorMemberDirective;
            if mEnumRole = 1 then
              Error('enumerator MoveNext: expected on a method, not a property')
            else if mEnumRole = 2 then
              UClsEnumCurrentP[ci] := UPropCount - 1;
          end
          else if FieldNameHere then
          begin
            ParseFieldDeclInto(ci, curFieldOff, classAlign, False, False, False,
                               curPublished, curVis);
          end
          else if (CurTok.Kind = tkSemicolon) or (CurTok.Kind = tkVar) or
                  (CurTok.Kind = tkClass) then
            { A stray `;`, `var` reopening a field list after a nested `type`
              section, and `class` — which a class body's own arms handle for
              the shapes they know, and which still arrives here for at least
              one they do not: `class generic function` (test/
              generic_xunit_method_units/uxgm.pas:10). Skipped, as it was before
              this arm was narrowed.

              I EXCLUDED `class` HERE AND THE CENSUS AGREED WITH ME, WRONGLY.
              The sweep compiled each corpus file STANDALONE, and pxx cannot
              compile a unit standalone — it refuses before parsing the class
              body — so every construct living only in a unit contributed zero
              fires no matter what it was. `class` read as 0 of 6287 because the
              instrument could not see the file, not because the corpus does not
              use it. The full suite found it in one run. A census that compiles
              its population needs the population to be COMPILABLE, and a
              file that fails early is not a null result, it is an absence.

              THIS USED TO BE A BARE `else Next`. A class body accepted
              `42 43 44;`, `+ - * ;` and `'oops';` and compiled them away in
              silence, and it was where a property's `default <value>` operand
              went before that clause was parsed properly -- which is why
              `default 16` looked supported for as long as it did. Censused over
              2276 files before narrowing: 6287 fires, 6283 tkSemicolon and 4
              tkVar, no others.
              bug-p-a-class-or-record-body-silently-swallows-any-token-it-does-not-recognise }
            begin
              { `class constructor` / `class destructor` no longer reach here: each
                member loop has its own opener arm for them, above, and each registers
                the IMPLEMENTATION body in InitProcs/FiniProcs so it actually RUNS.
                They used to fall through to this terminus, which stepped over the
                `class` and let the ORDINARY constructor arm take what was left -- the
                class-ness discarded, the body compiled into code nothing could reach,
                and class-level state left at its zero value with no diagnostic. The
                interim WARNING that stood here between d754eeef1 and the fix is gone
                with it: a warning saying "NEVER RUNS" would now be false, and a false
                diagnostic is worse than none.
                bug-p-a-class-constructor-is-accepted-and-never-runs }
              Next;
            end
          else
            Error('this token is not a class member: expected a field, ' +
                  'method, property, a visibility section, var/class/type, ' +
                  'or end');
        end;
        Expect(tkEnd, 'end');
        ParsingClassBodyCi := savedPCB;
        end; { end of non-shorthand body block }
        UClsSize_[ci] := AlignTo(curFieldOff, classAlign);

        { Always reserve at least one slot so every class has a DISTINCT VMT
          address — that address is the per-class runtime identity used by is/as
          and stored at [instance+0]. Without this, classes with no virtual
          methods get 0-byte VMTs that all alias the same offset, so `obj is
          AnyClass` would match every class. The padding slot is never dispatched
          (the class has no virtuals), so it is harmless. }
        { RTTI backlink, one word IMMEDIATELY BEFORE the VMT (EmitRTTI patches it).
          [instance+0] holds the VMT address, and the RTTI blob points AT the VMT
          (+24) but nothing pointed back — so an INSTANCE could not find its own
          class RTTI, which is what published-method reflection needs. Putting it at
          VMT-8 keeps UClsVMTOffset on slot 0, so every virtual slot index is
          unchanged and is/as keep comparing VMT addresses exactly as before.
          Stays 0 for a class with no RTTI blob (no published members). }
        { ...and the LAYOUT backlink one word before THAT (VMT-16): points at the
          class's managed-field layout descriptor (EmitLayoutRTTI patches it), so
          PXXClassFinalize can release string/dynarray/record/COM-interface fields
          on Free by the instance's RUNTIME class. Stays 0 (nil = nothing to
          finalize) for classes with no managed fields
          (bug-a-class-managed-fields-not-finalized-on-destroy). }
        { 8-ALIGNED: the backlink words and every VMT slot are pointers, and the
          ESP32-S3 (and every strict-alignment target) faults on an unaligned
          pointer load. TObject's VMT sat at Data offset 42 on every target.
          bug-a-vmt-placed-at-an-unaligned-data-offset }
        while (DataLen and 7) <> 0 do begin DataEnsure(1); Data[DataLen] := 0; Inc(DataLen); end;
        vmtStart := DataLen;
        { EXTENDED CLASS DATA, below the two backlinks: only a class that
          overrides FreeInstance, or descends from one. Ext slot i sits at
          VMT-24-8*i, so the block grows downward and a slot's offset never
          moves: emitted highest slot first. Ext slot 0 is the slot count,
          ext slot 1 the effective FreeInstance. RTTI flatCount bit 25 says
          the block is there (rtti_emit). Every other class: no words. }
        if (ClassExtWords(ci) > EXT_SLOT_COUNT) and (MsgTxtCount > 0) then
        begin
          { the texts first, inside the class's own block: it moves as one }
          SetLength(msgTxtAt, MsgTxtCount);
          for i := 0 to MsgTxtCount - 1 do msgTxtAt[i] := -1;
          for i := 0 to (ClassExtWords(ci) - EXT_SLOT_COUNT) div 2 - 1 do
          begin
            msgK := ClassMsgNth(ci, i);
            if (msgK >= 0) and (MsgMethId[msgK] < 0) then
            begin
              msgI := -Integer(MsgMethId[msgK]) - 1;
              if msgTxtAt[msgI] < 0 then
              begin
                msgTxtAt[msgI] := DataLen;
                DataEnsure(Length(MsgTxt[msgI]) + 1);
                Data[DataLen] := Length(MsgTxt[msgI]);
                for slot := 1 to Length(MsgTxt[msgI]) do Data[DataLen + slot] := Ord(MsgTxt[msgI][slot]);
                DataLen := DataLen + Length(MsgTxt[msgI]) + 1;
              end;
            end;
          end;
          while (DataLen and 7) <> 0 do begin DataEnsure(1); Data[DataLen] := 0; Inc(DataLen); end;
        end;
        if ClassExtWords(ci) > 0 then
          for i := ClassExtWords(ci) - 1 downto 0 do
          begin
            DataEnsure(8);
            for slot := 0 to 7 do Data[DataLen + slot] := 0;
            if i = 0 then
            begin
              Data[DataLen] := ClassExtWords(ci) and 255;
              Data[DataLen + 1] := (ClassExtWords(ci) shr 8) and 255;
            end
            else if i >= EXT_SLOT_COUNT then
            begin
              { a message method: its number in the even step, its code after it }
              msgK := ClassMsgNth(ci, (i - EXT_SLOT_COUNT) div 2);
              if msgK < 0 then begin end   { the (0, nil) pair before the texts }
              else if Odd(i - EXT_SLOT_COUNT) then
              begin
                slot := -1;
                if UMthVirSlot[MsgMethIdx[msgK]] >= 0 then slot := ResolveVMTSlotProc(ci, UMthVirSlot[MsgMethIdx[msgK]]);
                if slot < 0 then slot := UMthProc_[MsgMethIdx[msgK]];
                AddMethodFix(DataLen, slot, MFK_VMT);
              end
              else
              begin
                msgId := MsgMethId[msgK];
                if msgId < 0 then msgId := msgTxtAt[-msgId - 1] - Int64(DataLen);
                for slot := 0 to 7 do Data[DataLen + slot] := (msgId shr (8 * slot)) and 255;
              end;
            end
            else
            begin
              slot := -1;
              case i of
                EXT_SLOT_FREEINSTANCE:
                  if ClassFreeInstMth(ci) >= 0 then slot := UMthProc_[ClassFreeInstMth(ci)];
                EXT_SLOT_AFTERCONSTR: slot := ClassHookProc(ci, False);
                EXT_SLOT_BEFOREDESTR: slot := ClassHookProc(ci, True);
                EXT_SLOT_DEFHANDLER: slot := ClassMsgHook(ci, False);
                EXT_SLOT_DISPATCH: slot := ClassMsgHook(ci, True);
                EXT_SLOT_DESTROY:
                  if ClassHookProc(ci, True) >= 0 then slot := ResolveVMTSlotProc(ci, ROOT_VMT_DESTROY);
              end;
              if slot >= 0 then AddMethodFix(DataLen, slot, MFK_VMT);
            end;
            Inc(DataLen, 8);
          end;
        for i := 0 to 15 do
        begin
          DataEnsure(1);
          Data[DataLen] := 0;
          Inc(DataLen);
        end;
        UClsVMTOffset[ci] := DataLen;

        vmtSlots := UClsVirtCount[ci];
        if vmtSlots < 1 then vmtSlots := 1;
        for i := 0 to vmtSlots * 8 - 1 do
        begin
          DataEnsure(1);
          Data[DataLen] := 0;
          Inc(DataLen);
        end;
        RttiRoMark(vmtStart, DataLen);
        Inc(DataMapVmt, DataLen - vmtStart);   { a.datamap -- outside the guard; see rtti_emit.inc }
        { Fill every VMT slot from the effective method (own override or an
          inherited one). The per-override fixup loop only covers subclasses
          that already exist when the override is parsed, so a subclass
          declared later (or in a later unit) would leave inherited slots null
          and crash on dispatch. This makes each class's VMT self-contained. }
        for i := 0 to UClsVirtCount[ci] - 1 do
        begin
          slot := ResolveVMTSlotProc(ci, i);
          if slot >= 0 then
          begin
            AddMethodFix(UClsVMTOffset[ci] + i * 8, VmtSlotTarget(ci, i, slot), MFK_VMT);
          end;
        end;

        { Build one Interface Method Table per implemented interface: a Data[]
          array of code addresses, slot k = the class method implementing the
          interface's method k (matched by name), wired via MethodFixups like the
          VMT. A class->interface assignment captures the IMT address. }
        for ii := 0 to implCnt - 1 do
        begin
          tmpCi := implIntf[ii];
          if IMTCount >= MAX_IMT then Error('too many interface method tables');
          IMTClass[IMTCount] := ci;
          IMTIntf[IMTCount] := tmpCi;
          IMTOff[IMTCount] := DataLen;
          IMTMthBase[IMTCount] := IMTMthCount;
          Inc(IMTCount);
          IMTDeleg[IMTCount - 1] := DelegRowFor(ci, tmpCi) + 1;
          for imSlot := 0 to UClsMCount[tmpCi] - 1 do
          begin
            if IMTDeleg[IMTCount - 1] > 0 then
            begin
              mmi := FindUMeth(ci, DelegPr[IMTDeleg[IMTCount - 1] - 1]);
              AddIMTSlot(mmi, UMthProc_[mmi]);
              Continue;
            end;
            imName := '';
            for i := 0 to UMthNLen[UClsMBase[tmpCi] + imSlot] - 1 do
              AppendChar(imName, TokChars[UMthNOff[UClsMBase[tmpCi] + imSlot] + i]);
            { By SIGNATURE, not by name: an OVERLOADED interface method has one
              slot per signature, and FindUMeth answers the class's FIRST method
              of the name for every one of them -- so `IThing.Pick(x)` and
              `IThing.Pick(x, y)` both dispatched to TThing.Pick(x) and the extra
              argument was read as garbage. Silent, and only through the
              interface: the direct class call resolved correctly all along
              (bug-p-interface-method-overload-picks-the-first-slot). }
            { A resolution clause for THIS (class, interface, method) renames the
              method the slot looks for, and NOTHING ELSE about the search.
              Searched by name because that is what the clause carries -- see
              MethResolCls for why it cannot carry an index.

              THE SIGNATURE IS A PREFERENCE HERE, NOT A REQUIREMENT, and that is
              inherited rather than introduced: FindUMethForSig deliberately
              falls back to the first NAME match when no signature matches, and
              its own comment hands the refusal to "the IMT builder's
              diagnostic" -- which only fires when no method of the name exists
              at all. So a clause naming a method of the wrong shape binds
              exactly as a wrong-shaped SAME-named method already does, with no
              diagnostic from either party. Measured both ways: with the clause
              and without it, an arity mismatch compiles here and is refused by
              fpc. Filed as bug-p-the-imt-signature-fallback-hands-off-a-refusal-nobody-makes;
              do not "fix" it by adding a check on this path alone, which would
              make the clause stricter than the plain spelling it desugars to. }
            mrResolved := -1;
            for mrK := 0 to MethResolCount - 1 do
              if (MethResolCls[mrK] = ci) and (MethResolIntf[mrK] = tmpCi) and
                 CaseEqual(GetSliceName(MethResolMNOff[mrK], MethResolMNLen[mrK]), imName) then
                mrResolved := mrK;
            imIface := imName;   { kept for the diagnostic: a clause rewrites
                                   imName to the TARGET, and a refusal that
                                   names the target tells the reader about the
                                   method they wrote rather than the obligation
                                   they failed to meet. }
            if mrResolved >= 0 then
              imName := GetSliceName(MethResolINOff[mrResolved], MethResolINLen[mrResolved]);
            imSig := UMthProc_[UClsMBase[tmpCi] + imSlot];
            mmi := FindUMethForSig(ci, imName, imSig);
            if mmi < 0 then Error('class does not implement interface method: ' + imName);

            { ARITY IS THE HALF OF THE SIGNATURE THE FALLBACK MUST NOT FORGIVE.
              FindUMethForSig prefers an exact signature and falls back to the
              first NAME match, deliberately, so an implementation differing
              only cosmetically keeps binding. Its comment hands the refusal to
              "the IMT builder's diagnostic" -- and that diagnostic is the
              `mmi < 0` line above, which only fires when NO method of the name
              exists. So an arity mismatch was refused by NOBODY: each half is
              defensible alone and the pair had a hole. `IFoo.M(a: LongInt)`
              implemented by a class `M` taking no argument compiled clean, and
              `f.M(1)` through the interface called the 0-argument body.

              CHECKED HERE, AT THE SHARED LINE, WHICH IS THE POINT. A method
              resolution clause rewrites imName a few lines above and then
              reaches this same lookup, so a check inside that branch would make
              `procedure IThing.Pick = MyPick` stricter than the plain
              same-named spelling it desugars to -- a second divergence wearing
              the shape of a fix. This one line governs both.

              ARITY AND NOT THE WHOLE SIGNATURE, because the fallback's tolerance
              is load-bearing: a parameter whose type kind differs only
              cosmetically (an alias, an unrecorded record id) must still bind,
              which is why FindUMethForSig has a fallback at all. A count cannot
              be cosmetic -- a body taking a different number of arguments cannot
              implement the method under any reading -- so this refuses exactly
              what fpc refuses and leaves the tolerance intact.
              bug-p-the-imt-signature-fallback-hands-off-a-refusal-nobody-makes }
            if (UMthProc_[mmi] >= 0) and (imSig >= 0) and
               (Procs[UMthProc_[mmi]].ParamCount <> Procs[imSig].ParamCount) then
              Error('no matching implementation for interface method "' + imIface
                    + '" found (the class method is "' + imName
                    + '"): the interface declares it with '
                    + AIntToStr(Procs[imSig].ParamCount - 1)
                    + ' parameter(s) and the class method takes '
                    + AIntToStr(Procs[UMthProc_[mmi]].ParamCount - 1));
            imProc := UMthProc_[mmi];
            { the call goes by the interface's declaration }
            if (imProc >= 0) and (imSig >= 0) and (ProcCdecl[imProc] <> ProcCdecl[imSig]) and
               TargetSelectsCdecl then
              Error('no matching implementation for interface method "' + imIface
                    + '" found: "' + Procs[imProc].Name + '" has another calling convention');
            AddIMTSlot(mmi, imProc);
          end;
        end;
        InheritIMTs(ci);
      end
      else if (CurTok.Kind = tkPacked) or (CurTok.Kind = tkRecord) then
      begin
        isPackedRecord := CurTok.Kind = tkPacked;
        if isPackedRecord then
        begin
          BitPackNext := PackedIsBit;
          Next;
          if CurTok.Kind = tkArray then begin Dec(TokPos); RefuseBitPackedArray; Inc(TokPos); end;
          Expect(tkRecord, 'record');
        end
        else
          Next;
        ci := AddClassLikeType(FindUClass(tname), tnOff, tnLen, tname);
        UClsParent[ci] := -1;
        UClsIsRecord[ci] := True;
        if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'helper') and
           (Tokens[TokPos].Kind in [tkFor, tkLParen]) then
        begin
          { `record helper for <type>` — a TYPE HELPER: methods dispatch on
            values of the TARGET type; Self (param 0) is the target BY
            REFERENCE. Parsed with the advanced-record member machinery; the
            helper marker forks Self's type on both the decl and impl sides
            (they must agree — the b321 lesson). }
          Next;                       { helper }
          ParseHelperAncestor(ci);
          Expect(tkFor, 'for');
          if CurTok.Kind = tkIdent then hlpTgtNm := CurTok.SVal else hlpTgtNm := '';
          fTk := ParseTypeKind;
          UClsHelperTk[ci] := Ord(fTk);
          UClsHelperRec[ci] := LastTypeRecId;
          if SemIsEnum(LastTypeSemId) and SemKindMatches(fTk, LastTypeSemId) then
            UClsHelperSem[ci] := LastTypeSemId;
          { The target's NAME, captured above because ParseTypeKind has consumed it by
            here and an array type is not in the scalar alias table for it to report.
            The CLASS-helper site does not need this: it refuses any target that is not
            a class, so an array target cannot reach it. }
          NoteHelperArrayTarget(ci, hlpTgtNm);
        end;
        ParseRecordFields(ci, isPackedRecord, False);
      end
      else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'object') then
      begin
        { `TFoo = object ... end` -- the STANDARD Pascal old-style object type, in
          type-DECLARATION position. A value type with methods: the same shape as an
          advanced record, and lowered as exactly that (UClsIsRecord, no VMT, Self by
          reference). There is no second object model here and deliberately so; what is
          out of scope is refused loudly, at the three places below and in
          ParseRecordMethodDecl.

          This is not a new dialect extension -- it is the keyword's ONLY meaning in
          Pascal, which pxx had spent on something else. Until today `object` in type-
          REFERENCE position (`var o: object`) resolved to a rooted class reference, a
          2026-07-03 stopgap for "a lightweight root, like TObject without a unit" that
          builtin TObject superseded nine days later. Part 1 of this ticket retired it,
          which is what leaves the keyword free to mean what it means everywhere else.

          The trigger was real source, not tidiness: rtl-generics' generics.collections
          declares exactly one `= object` (TCustomPointersCollection, a stateless
          methods-only handle) and it stopped the unit at line 146. CLAUDE.md's compat
          table calls that a bug, not a compat item -- real Pascal source that does not
          compile. bug-p-object-value-types-standard-meaning }
        Next;
        if CurTok.Kind = tkLParen then
          Error('an object type cannot have an ancestor -- pxx lowers `object` as a ' +
                'value type with no VMT (bug-p-object-value-types-standard-meaning); ' +
                'use a class to inherit');
        ci := AddClassLikeType(FindUClass(tname), tnOff, tnLen, tname);
        UClsParent[ci] := -1;
        UClsIsRecord[ci] := True;
        ParseRecordFields(ci, False, True);
      end
      else if (CurTok.Kind = tkType) and (Tokens[TokPos].Kind = tkIdent) and
              CaseEqual(GetTokenStrFromRaw(Tokens[TokPos].SOffset, Tokens[TokPos].SLen), 'helper') and
              (TokPos + 1 < TokCount) and (Tokens[TokPos + 1].Kind in [tkFor, tkLParen]) then
      begin
        { `type helper for <type>` — FPC's alternate spelling of `record helper
          for <type>`. Same machinery: a helper-marked class-like entry whose
          methods dispatch on values of the TARGET type, Self by reference. The
          `record`/`type` keyword is cosmetic in FPC; both build the same helper. }
        Next;                       { type }
        ci := AddUClass(tnOff, tnLen);
        UClsParent[ci] := -1;
        UClsIsRecord[ci] := True;
        Next;                       { helper }
        ParseHelperAncestor(ci);
        Expect(tkFor, 'for');
        if CurTok.Kind = tkIdent then hlpTgtNm := CurTok.SVal else hlpTgtNm := '';
        fTk := ParseTypeKind;
        UClsHelperTk[ci] := Ord(fTk);
        UClsHelperRec[ci] := LastTypeRecId;
        if SemIsEnum(LastTypeSemId) and SemKindMatches(fTk, LastTypeSemId) then
          UClsHelperSem[ci] := LastTypeSemId;
        { The target's NAME, captured above because ParseTypeKind has consumed it by
          here and an array type is not in the scalar alias table for it to report.
          The CLASS-helper site does not need this: it refuses any target that is not
          a class, so an array target cannot reach it. }
        NoteHelperArrayTarget(ci, hlpTgtNm);
        ParseRecordFields(ci, False, False);
      end
      else if CurTok.Kind = tkCaret then
      begin
        { Named pointer type alias: PFoo = ^TFoo }
        Next;
        targetNOff := Tokens[TokPos-1].SOffset;
        targetNLen := Tokens[TokPos-1].SLen;
        { `PArr = ^TArr`, TArr a named array type (fixed or dynamic) — the alias form of
          the same shape ParseTypeKind's `^` arm handles. Without it the alias
          recorded a tyInteger pointee and every variable of it inherited a
          4-byte stride. }
        aPtrArrAi := -1;
        if CurTok.Kind = tkIdent then aPtrArrAi := FindArrayType(CurTok.SVal);
        if aPtrArrAi >= 0 then
        begin
          fTk := IntToTypeKind(ArrTypePointeeTk(aPtrArrAi));
          LastTypeRecId := ArrTypePointeeRec(aPtrArrAi);
          Next;   { consume the alias name }
        end
        else
        begin
          Inc(PtrElemDepth);        { `PFoo = ^TFoo` may forward-reference TFoo }
          fTk := ParseTypeKind;
          Dec(PtrElemDepth);
        end;
        { WHICH alias the pointee was, captured before RegisterPtrAlias runs:
          for `TPP = ^TP` the ParseTypeKind above has just resolved TP and left
          its index in LastTypePointerAlias. Reading AliasPtrElemAlias[TP]
          instead would answer about TP's OWN pointee, one level too deep --
          which is what the alias arm in ParseTypeKind wants and this arm does
          not. Two spellings of `^`, two different right answers. }
        LastTypePointerElemAlias := LastTypePointerAlias;
        if (aPtrArrAi < 0) and (LastTypePointerElemAlias < 0) and (fTk <> tyPointer) then
          LastTypePointerElemAlias := PtrLinkOfSem(fTk, LastTypeSemId);
        if (aPtrArrAi < 0) and (LastTypeProcSig >= 0) and (fTk = tyRecord) then
          LastTypePointerElemAlias := LastTypeAlias;      { ^TMethodPointerType }
        { `PCell = ^TCell` inside a class body, where TCell is declared BELOW it
          in that same body -- ordinary Pascal, and how every linked node is
          spelled. The name is not unknown here, so the PtrElemDepth deferral
          does not trigger: another class already declared a TCell and won the
          bare spelling, so ParseTypeKind resolves eagerly to THAT record and
          the alias silently points into a different class.

          Force it back onto the pending path when the pointee we just resolved
          is some OTHER class's nested type. ResolvePendingPointerAliases runs
          after the type section, asks this class's own nested types first, and
          gets the right answer; a field declared through the alias meanwhile
          keeps UFldPtrAlias and is re-read by that same pass, which is the
          machinery a genuinely-forward `^T` already relies on.

          NOT fixed up after the body closes, which was tried first and is
          worse: by then `head: PCell` has captured the wrong pointee, so the
          program compiles and prints a garbage integer for a string field --
          a refusal turned into a silent wrong value.
          bug-p-a-pointer-to-a-generic-nested-type-is-shared-across-specializations }
        if (ParsingClassBodyCi >= 0) and (LastTypeRecId >= REC_UCLASS_BASE) and
           IsNestedTypeOfOther(LastTypeRecId - REC_UCLASS_BASE, ParsingClassBodyCi) then
          LastTypeRecId := REC_NONE;
        RegisterPtrAlias(tnOff, tnLen, Ord(fTk), LastTypeRecId, targetNOff, targetNLen);
        if (aPtrArrAi < 0) and LastTypeIsSub and (fTk <> tyPointer) then
        begin
          AliasPtrIsSub[AliasCount - 1] := True;
          AliasSubLo[AliasCount - 1] := LastTypeSubLo;
          AliasSubHi[AliasCount - 1] := LastTypeSubHi;
        end;
        AliasPtrElemArrAi[AliasCount-1] := aPtrArrAi;
        { ...and AFTER the call, for the same reason the line above is:
          RegisterPtrAlias clears both slots itself, so a value written before
          it is thrown away. That is why the ArrAi line has always been here
          rather than riding the LastTypePointer* channel like its siblings in
          RegisterGeneralAlias. }
        AliasPtrElemAlias[AliasCount-1] := LastTypePointerElemAlias;
        { The pointee's managed-string width rides with the alias -- and it comes
          from LastTypeStrElemTk, NOT LastTypePointerStrElemTk. Both arms above
          parse the POINTEE directly (`fTk := ParseTypeKind`, or the element of
          a named fixed-array type), so the live channel here describes the
          pointee itself; the pointer-side channel belongs to ParseTypeKind's
          own `^` arm and is 0 on this path. Reading it here would have recorded
          nothing, silently, for every `PWStr = ^WideString` -- which is the one
          spelling the whole carrier exists to serve.
          The two arms differ in WHERE the width lives, so both are handled:
          a parsed pointee leaves it in the channel, an array-type pointee has
          it in that type's ArrTypeStrElemTk row (6b's carrier). }
        { The frozen twin, and it reads the same channel for the same reason:
          both arms above parse the POINTEE directly, so LastTypeStrCap describes
          it. `PStr = ^string[8]` is the spelling this serves, and an alias is
          where a pointer type is almost always written. }
        AliasPtrStrCap[AliasCount-1] := 0;
        if TypeIsFrozenString(fTk) and (fTk <> tyString) then
          AliasPtrStrCap[AliasCount-1] := LastTypeStrCap;
        AliasPtrStrElemTk[AliasCount-1] := 0;
        if fTk = tyAnsiString then
        begin
          if aPtrArrAi >= 0 then
          begin
            if ArrTypeStrElemTk[aPtrArrAi] <> 0 then
              AliasPtrStrElemTk[AliasCount-1] := ArrTypeStrElemTk[aPtrArrAi]
            else
              AliasPtrStrElemTk[AliasCount-1] := Ord(tyChar);
          end
          else if LastTypeStrElemTk = tyWideChar then
            AliasPtrStrElemTk[AliasCount-1] := Ord(tyWideChar)
          else
            AliasPtrStrElemTk[AliasCount-1] := Ord(tyChar);
        end;
        if fTk = tyPointer then
        begin
          AliasPtrDepth[AliasCount-1] := LastTypePointerDepth + 1;
          AliasPtrBaseTk[AliasCount-1] := LastTypePointerBaseTk;
          AliasPtrBaseRec[AliasCount-1] := LastTypePointerBaseRec;
        end
        else
        begin
          AliasPtrDepth[AliasCount-1] := 1;
          AliasPtrBaseTk[AliasCount-1] := Ord(fTk);
          AliasPtrBaseRec[AliasCount-1] := LastTypeRecId;
        end;
        Eat(tkSemicolon);
      end
      else if CaseEqual(CurTok.SVal, 'set') then
      begin
        { Named set type: TFooSet = set of TFoo }
        Next;
        Expect(tkOf, 'of');
        ParseSetElemSpec;
        RegisterSetAlias(tnOff, tnLen, LastTypeSetEnumId, LastTypeSetElemTk,
                         LastTypeSetElemLo, LastTypeSetElemHi);
        while not (CurTok.Kind in [tkSemicolon,tkEOF]) do Next;
      end
      else if CurTok.Kind = tkArray then
      begin
        Next; { consume 'array' }
        if CurTok.Kind = tkLBrack then
        begin
          { Named fixed-array type `TA = array[a..b (, c..d, ...)] of T` —
            register it so a var/field/param of type TA becomes a real array
            (1-D or flattened N-D). An anonymous nested fixed array
            (`array[a] of array[b] of T`) is merged into `array[a,b] of T`
            (identical FPC layout). Previously skipped → TA was not an array. }
          tdCnt := 0;
          tdIdxTk := 0; tdIdxEnumId := -1;
          tMoreDims := True;
          while tMoreDims do
          begin
            Next;   { consume '[' }
            repeat
              ParseArrayDimBounds(tdLo, tdHi);
              { dimension 0 only -- see the var-decl twin }
              if tdCnt = 0 then
              begin tdIdxTk := LastArrIdxTk; tdIdxEnumId := LastArrIdxEnumId; end;
              if tdCnt >= MAX_ARR_DIMS then Error('too many array dimensions');
              tdDimLo[tdCnt] := tdLo; tdDimSpan[tdCnt] := tdHi - tdLo + 1; Inc(tdCnt);
            until not Eat(tkComma);
            Expect(tkRBrack, ']');
            Expect(tkOf, 'of');
            { Continue only for a FIXED nested array, not a dynamic `array of`. }
            tMoreDims := (CurTok.Kind = tkArray) and (Tokens[TokPos].Kind = tkLBrack);
            if tMoreDims then Next;   { consume 'array'; loop head consumes '[' }
          end;
          { A FIXED named-array type as the element (`array[a..b] of TG`,
            `TG = array[c..d] of T`) has the SAME flat layout as `array[a..b,
            c..d] of T` — merge TG's dimensions into the outer list, exactly as
            the anonymous-nested form above does. Without this, ParseTypeKind
            resolves TG to its bare base element and the inner dimension is lost
            (the element stride collapses to the base type's size, corrupting
            p[i][j]). TG is already flattened in its own ArrType entry, so one
            merge covers arbitrary nesting depth. }
          fAi := -1;
          aElemStrCap := 0;
          aElemEnumId := -1;
          aElemDynDepth := 0;
          if CurTok.Kind = tkIdent then fAi := FindArrayType(CurTok.SVal);
          if (fAi >= 0) and ArrTypeIsDyn[fAi] then
          begin
            { A named DYNAMIC array as the element (`TFD = array[0..1] of TRow`,
              `TRow = array of Integer`): each slot holds a pointer-sized
              HANDLE. The identical INLINE declaration (`var f: array[0..1] of
              TRow`) already recorded this in VDElemDynDepth, but the type table
              had nowhere to keep it, so the alias reached ParseTypeKind, which
              resolves TRow to its BASE scalar — `SetLength(f[0], 1)` was then
              refused with `SetLength expects an array variable in IR codegen`
              while the inline spelling of the same type compiled and ran.
              bug-p-a-named-fixed-array-of-a-dynamic-array-type-loses-its-element-depth }
            LoadArrAliasElem(fAi, aElemTk, aElemEnumId);
            aElemStrCap := ArrTypeElemStrCap[fAi];
            aElemDynDepth := ArrTypeDynDepth[fAi];
            Next;   { consume the alias name }
          end
          else if (fAi >= 0) and (not ArrTypeIsDyn[fAi]) then
          begin
            aElemStrCap := ArrTypeElemStrCap[fAi];
            ArrTypeDimList(fAi);
            for tdi := 0 to ArrDimListCnt - 1 do
            begin
              if tdCnt >= MAX_ARR_DIMS then Error('too many array dimensions');
              tdDimLo[tdCnt]   := ArrDimListLo[tdi];
              tdDimSpan[tdCnt] := ArrDimListSpan[tdi];
              Inc(tdCnt);
            end;
            aElemTk := IntToTypeKind(ArrTypeElemTk[fAi]);
            aElemEnumId := ArrTypeElemEnumId[fAi];
            aElemDynDepth := ArrTypeElemDynDepth[fAi];
            LastTypeRecId := ArrTypeElemRec[fAi];
            LoadPointeeFromArrType(fAi);
            Next;   { consume the named array type }
          end
          else
          begin
            { `= array[0..1] of array of T`, spelled out }
            rowRec := -1;
            while (rowRec < 0) and (CurTok.Kind = tkArray) do
            begin
              Next; Expect(tkOf, 'of'); Inc(aElemDynDepth);
              rowRec := EatRowElement;
            end;
            if (aElemDynDepth > 0) and (rowRec < 0) and (CurTok.Kind = tkIdent) then fAi := FindArrayType(CurTok.SVal);
            if rowRec >= 0 then aElemTk := tyRecord
            else if fAi >= 0 then
            begin
              aElemDynDepth := aElemDynDepth + ArrTypeDynDepth[fAi];
              LoadArrAliasElem(fAi, aElemTk, aElemEnumId);
              aElemStrCap := LastTypeStrCap;
              Next;
            end
            else
            begin
              aElemTk := ParseTypeKind;
              aElemEnumId := LastTypeSemId;
              aElemStrCap := LastTypeStrCap;
            end;
          end;
          if tdCnt = 1 then
          begin aLo := tdDimLo[0]; aHi := tdDimLo[0] + tdDimSpan[0] - 1; end
          else
          begin
            tflatLen := 1;
            for tdi := 0 to tdCnt - 1 do tflatLen := tflatLen * tdDimSpan[tdi];
            aLo := 0; aHi := tflatLen - 1;
          end;
          if ArrTypeCount >= MAX_TYPEALIAS then Error('too many array types');
          ArrTypeName[ArrTypeCount] := tname;
          ArrTypeLo[ArrTypeCount] := aLo;
          ArrTypeHi[ArrTypeCount] := aHi;
          ArrTypeElemTk[ArrTypeCount] := Ord(aElemTk);
          ArrTypeElemEnumId[ArrTypeCount] := aElemEnumId;
          ArrTypeElemRec[ArrTypeCount] := LastTypeRecId;
          StorePointeeToArrType(ArrTypeCount);
          ArrTypeIdxTk[ArrTypeCount]      := tdIdxTk;
          ArrTypeIdxEnumId[ArrTypeCount]  := tdIdxEnumId;
          if tdCnt >= 2 then ArrTypeNDims[ArrTypeCount] := tdCnt
          else ArrTypeNDims[ArrTypeCount] := 0;
          for tdi := 0 to tdCnt - 1 do
          begin
            ArrTypeDimLo[ArrTypeCount * MAX_ARR_DIMS + tdi]   := tdDimLo[tdi];
            ArrTypeDimSpan[ArrTypeCount * MAX_ARR_DIMS + tdi] := tdDimSpan[tdi];
          end;
          ArrTypeIsDyn[ArrTypeCount] := False;
          ArrTypeElemRowLen[ArrTypeCount] := 0;
          ArrTypeElemRowLo[ArrTypeCount] := 0; ArrTypeElemRowAi[ArrTypeCount] := 0;
          ArrTypeElemDynDepth[ArrTypeCount] := aElemDynDepth;
          if (aElemTk = tyFixedString) or (aElemTk = tyShortString) then
            ArrTypeElemStrCap[ArrTypeCount] := aElemStrCap
          else
            ArrTypeElemStrCap[ArrTypeCount] := 0;
          if aElemTk = tyAnsiString then
            ArrTypeStrElemTk[ArrTypeCount] := Ord(LastTypeStrElemTk)
          else
            ArrTypeStrElemTk[ArrTypeCount] := 0;
          ArrTypeAliasOf[ArrTypeCount] := -1;   { a real row, not a `TB = TA` indirection }
          ArrTypeUnitIdx[ArrTypeCount] := CurrentUnitIdx; ArrTypeDeclImpl[ArrTypeCount] := DeclInImplNow; ArrTypeOwnerProc[ArrTypeCount] := NoteLocalType(ArrTypeName[ArrTypeCount]); ArrTypeOwnerCi[ArrTypeCount] := ParsingClassBodyCi; Inc(ArrTypeCount);
        end
        else
        begin
          { Dynamic-array type alias `TArr = array of T` (nested: array of array
            of T). Register it so `var a: TArr` becomes a real dynamic array. }
          Expect(tkOf, 'of');
          if ArrTypeCount >= MAX_TYPEALIAS then Error('too many array types');
          tdCnt := 1; { reuse as dyn depth }
          rowRec := -1;
          if CurTok.Kind = tkArray then rowRec := EatRowElement;
          while (rowRec < 0) and (CurTok.Kind = tkArray) do
          begin Next; Inc(tdCnt); Expect(tkOf, 'of'); if CurTok.Kind = tkArray then rowRec := EatRowElement; end;
          { Element that is a named FIXED array (`TDA = array of T`): record the
            row shape so vars of this alias get SymDynElemRowLen; ParseTypeKind
            would collapse T to its base scalar and lose the row stride
            (bug-pascal-openarray-of-array-param-marshal). Depth-1 only. }
          ArrTypeElemRowLen[ArrTypeCount] := 0;
          ArrTypeElemRowLo[ArrTypeCount] := 0; ArrTypeElemRowAi[ArrTypeCount] := 0;
          fAi := -1;
          aElemStrCap := 0;
          aElemEnumId := -1;
          if (rowRec < 0) and (CurTok.Kind = tkIdent) then fAi := FindArrayType(CurTok.SVal);
          rowElemRec := 0;
          if (fAi >= 0) and (not ArrTypeIsDyn[fAi]) and
             ((tdCnt > 1) or (ArrTypeElemDynDepth[fAi] > 0) or
              RowNeedsWrap(IntToTypeKind(ArrTypeElemTk[fAi]), ArrTypeElemRec[fAi])) then
            rowRec := EatRowElement;
          rowNamed := True;
          if (rowRec >= 0) and (tdCnt = 1) and RowWrapIsPlain(rowRec) then
          begin
            { `T = array of array[0..2] of U`, spelled out: the row form a named
              row gets below, so both declare the same kind of parameter }
            fAi := LastRowAi; rowRec := -1; rowNamed := False;
          end;
          if rowRec >= 0 then
            aElemTk := tyRecord
          else if (fAi >= 0) and ArrTypeIsDyn[fAi] then
          begin
            { A named DYNAMIC-array alias as the element (`TIA2 = array of TIA`
              where `TIA = array of Integer`) composes its depth, exactly as the
              var-declaration path already did for the same type spelled inline
              (`var m: array of TIA`). Without this the else-arm below reached
              ParseTypeKind, which resolves TIA to its BASE scalar -- array-type
              aliases live in the ArrType table, not the scalar alias table -- so
              the alias silently became `array of Integer`. `m[0][0]` then read a
              heap handle as an Integer and printed a different number every run,
              and Length(m[0]) did the same; only SetLength(m[0], n) was loud,
              and only because codegen refused a depth-1 target.
              bug-p-array-of-a-named-dynamic-array-alias-loses-a-dimension }
            LoadArrAliasElem(fAi, aElemTk, aElemEnumId);
            aElemStrCap := ArrTypeElemStrCap[fAi];
            tdCnt := tdCnt + ArrTypeDynDepth[fAi];
            Next;               { consume the alias name }
          end
          else if (fAi >= 0) and (not ArrTypeIsDyn[fAi]) then
          begin
            rowElemRec := RowWrapRec(fAi);
            aElemTk := IntToTypeKind(ArrTypeElemTk[fAi]);
            aElemEnumId := ArrTypeElemEnumId[fAi];
            LastTypeRecId := ArrTypeElemRec[fAi];
            LoadPointeeFromArrType(fAi);
            ArrTypeElemRowLen[ArrTypeCount] := ArrTypeHi[fAi] - ArrTypeLo[fAi] + 1;
            ArrTypeElemRowLo[ArrTypeCount]  := ArrTypeLo[fAi];
            if ArrTypeNDims[fAi] >= 2 then ArrTypeElemRowAi[ArrTypeCount] := fAi + 1;
            if rowNamed then Next;               { consume the named array type }
          end
          else
          begin
            aElemTk := ParseTypeKind;
            aElemEnumId := LastTypeSemId;
            aElemStrCap := LastTypeStrCap;
          end;
          ArrTypeName[ArrTypeCount] := tname;
          ArrTypeElemTk[ArrTypeCount] := Ord(aElemTk);
          ArrTypeElemEnumId[ArrTypeCount] := aElemEnumId;
          if (aElemTk = tyFixedString) or (aElemTk = tyShortString) then
            ArrTypeElemStrCap[ArrTypeCount] := aElemStrCap
          else
            ArrTypeElemStrCap[ArrTypeCount] := 0;
          if aElemTk = tyAnsiString then
            ArrTypeStrElemTk[ArrTypeCount] := Ord(LastTypeStrElemTk)
          else
            ArrTypeStrElemTk[ArrTypeCount] := 0;
          ArrTypeElemRec[ArrTypeCount] := LastTypeRecId;
          StorePointeeToArrType(ArrTypeCount);
          ArrTypeElemWrap[ArrTypeCount] := rowElemRec;
          ArrTypeNDims[ArrTypeCount] := 0;
          ArrTypeIsDyn[ArrTypeCount] := True;
          ArrTypeElemDynDepth[ArrTypeCount] := 0;
          ArrTypeDynDepth[ArrTypeCount] := tdCnt;
          ArrTypeAliasOf[ArrTypeCount] := -1;   { a real row, not a `TB = TA` indirection }
          ArrTypeUnitIdx[ArrTypeCount] := CurrentUnitIdx; ArrTypeDeclImpl[ArrTypeCount] := DeclInImplNow; ArrTypeOwnerProc[ArrTypeCount] := NoteLocalType(ArrTypeName[ArrTypeCount]); ArrTypeOwnerCi[ArrTypeCount] := ParsingClassBodyCi; Inc(ArrTypeCount);
        end;
      end
      else if (CurTok.Kind = tkProcedure) or (CurTok.Kind = tkFunction) then
      begin
        { Procedural type: `T = procedure(...)` / `function(...): R [of object]`.
          The signature is parsed into a body-less Procs[] entry; the alias keeps
          its index (AliasProcSig) so an indirect call `v(args)` through a var of
          this type marshals args/return via the same machinery as a direct call. }
        mpi := ParseProcTypeSignature;
        if (CurTok.Kind = tkOf) or IsNestedTypeTail then
        begin
          { `of object` — a method pointer: a 16-byte {Code,Data} value. The
            signature drives arg marshalling; Self (Data) is injected at the call. }
          Next;
          if CurTok.Kind = tkIdent then Next;   { consume `object` }
          RegisterMethodPtrTypeAlias(tnOff, tnLen, mpi, EnsureMethodPtrRec);
        end
        else
          RegisterProcTypeAlias(tnOff, tnLen, mpi);
        EatProcTypeCallConv(mpi);
      end
      { A NAMED SUBRANGE TYPE (`T = 1..10`, `T = 'a'..'z'`, `T = sat..sun`) HAS NO
        ARM OF ITS OWN ANY MORE. It reaches the general alias branch below,
        whose ParseTypeKind handles every subrange spelling, and
        RegisterGeneralAlias carries the bounds out of LastTypeIsSub the same
        way it already carries a string capacity and a file element width.

        The arm deleted here was a third copy of "parse lo..hi" -- one in
        ParseTypeKind, one in ParseSetElemSpec, one here, plus the array-index
        parser -- and both it and ParseTypeKind's carried a comment instructing
        the reader to keep the other in step. They had already drifted: this one
        was guarded on a literal token, so `T = sat..sun` fell past it into the
        general branch, which did not retain bounds, and Low/High of a named
        enum subrange answered INT_MIN/INT_MAX while `T = 1..10` beside it
        answered 1 and 10. Removing the copy is what makes the instruction
        unnecessary rather than merely obeyed. }
      else if (CurTok.Kind = tkIdent) and IsClassType(CurTok.SVal) and
              TokAfterHintsIsSemicolon(TokPos) then
      begin
        { Class-name alias: `TOptionList = TList;` (blcksock). Registered in
          the UClass alias table so FindUClass resolves the new name to the
          SAME class row — var decls, X.Create, casts and is/as all see it. }
        ci := FindUClass(CurTok.SVal);
        RegisterUClassAlias(tnOff, tnLen, ci);
        Next;
      end
      else if QualClassAliasCi >= 0 then
      begin
        { Unit-QUALIFIED class alias: `TThread = palthreadobj.TThread;` — the
          re-export a unit writes so its own importers can name a class it got
          from elsewhere, which pxx's non-transitive `uses` makes mandatory
          rather than a convenience. Same UClass alias row as the unqualified
          form above; only the lookahead differs. See QualClassAliasCi. }
        ci := QualClassAliasCi;
        RegisterUClassAlias(tnOff, tnLen, ci);
        Next;                        { the unit name }
        while CurTok.Kind = tkDot do
        begin
          Next;                      { '.' }
          Next;                      { the next name component }
        end;
      end
      else if (CurTok.Kind = tkIdent) and (FindArrayType(CurTok.SVal) >= 0) then
      begin
        { `TB = TA`, TA a named ARRAY type. Without this the fallthrough below
          files TB as a SCALAR: named array types live in the ArrType rows and
          not in the scalar alias table, so ParseTypeKind answers its
          unknown-name default and RegisterGeneralAlias records TB as the
          ELEMENT kind. SizeOf(y) was 4 rather than 8 -- y was an Integer that
          had lost its array-ness, silently, while the four indexing errors
          were only the loud symptom. One level works because `var x: TA`
          consults FindArrayType; the second level never got the chance.
          Every array shape was affected, not just dynamic ones -- a static
          `array[0..3] of Integer` failed identically, as did array-of-array
          and a third level. Strings and pointers were unaffected because they
          already have their own alias carriers (AliasStrElemTk, AliasElemTk);
          arrays had none, which names what this ADDS rather than repairs.

          A ROW OF INDIRECTION, NOT A COPY. Cloning would mean enumerating the
          other 22 ArrType* columns at a third site, and a field list at a
          third site is exactly the shape that produced
          bug-a-an-external-routines-pointer-param-pointee-is-never-recorded-so-a-class-argument-is-accepted:
          three registration paths each hand-copying an overlapping subset of
          ~20 columns, one of them forgetting a column, and the sentinel
          failing OPEN so nothing said so. It is not a style preference -- it
          is that defect a third time. The alias row carries a NAME and a
          VISIBILITY; FindArrayType returns the source row, so all 22 columns
          are TA's real ones, a 23rd column added tomorrow needs no change
          here, and TC = TB chains for free.
          Note the alias row keeps its OWN ArrTypeUnitIdx, which is more
          correct than a copy would be: TB's visibility is where TB was
          declared, not where TA was.
          bug-p-an-alias-to-a-named-dynamic-array-type-cannot-be-indexed }
        ArrTypeName[ArrTypeCount] := GetTokenStrFromRaw(tnOff, tnLen);
        ArrTypeAliasOf[ArrTypeCount] := FindArrayType(CurTok.SVal);
        ArrTypeUnitIdx[ArrTypeCount] := CurrentUnitIdx; ArrTypeDeclImpl[ArrTypeCount] := DeclInImplNow; ArrTypeOwnerProc[ArrTypeCount] := NoteLocalType(ArrTypeName[ArrTypeCount]); ArrTypeOwnerCi[ArrTypeCount] := ParsingClassBodyCi;
        Inc(ArrTypeCount);
        Next;                       { consume the source type name }
      end
      else
      begin
        { Named simple type alias: PFoo = BaseType }
        isPtr := CurTok.Kind = tkCaret;
        LastTypeProcSig := -1;
        fTk := ParseTypeKind;
        { another name for a procedural type keeps its signature }
        if isPtr or (LastTypeProcSig < 0) then
          RegisterGeneralAlias(tnOff, tnLen, Ord(fTk), LastTypeRecId)
        else if fTk = tyRecord then
          RegisterMethodPtrTypeAlias(tnOff, tnLen, LastTypeProcSig, LastTypeRecId)
        else
          RegisterProcTypeAlias(tnOff, tnLen, LastTypeProcSig);
      end;
      SkipHintDirectives;   { type T = BaseType deprecated; }
      Eat(tkSemicolon);
    end;
  end;
  ParsingClassBodyCi := secBodyCi;
  { Materialise deferred class-specialization methods after the section. The
    loop exited with the terminating token already loaded into CurTok (TokPos
    points past it); un-read it so the streamed methods are inserted before it,
    then reload CurTok from the first streamed token (or the terminator again if
    nothing was streamed). }
  { NOT from a nested class-local type section: flushing there would splice
    the pending method impls into the middle of the enclosing class body. }
  { Late nested-specialization declarations, BEFORE the pending flush: in mode
    Delphi a template mentioned inside another template's method body may not
    have been declared yet when that class was specialized, so its prerequisite
    was invisible then and is discoverable only now. Emitted here, they are
    parsed before the parser reaches the method impls that need them.
    bug-p-a-generic-specialized-before-its-declaration-is-unresolvable }
  if TypeSectionDepth = 0 then
  begin
    Dec(TokPos);
    EmitLateNestedSpecDecls;
    Next;
  end;
  if (PendingSpecCount > 0) and (TypeSectionDepth = 0) then
  begin
    Dec(TokPos);
    FlushPendingClassSpecializations;
    Next;
  end;
  if (DelegTokCount > 0) and (TypeSectionDepth = 0) then
  begin
    { the getters of `implements`, where a specialization's methods go }
    Dec(TokPos);   { the token that ended the section may be `implementation` }
    i := TokPos;
    if InInterface then i := UnitImplAnchor;
    if i < 0 then Error('implements: the unit has no implementation section');
    InsertTokens(i, DelegToks, DelegTokCount);
    Next;
    DelegTokCount := 0;
  end;
  { Deferred generic-constraint checks, at the one point where every type in the
    section exists. UNCONDITIONAL on purpose: the neighbour above is guarded by
    `PendingSpecCount > 0`, and a guard like that is exactly how a drain becomes
    unreachable for the common case. An empty list is one comparison.
    bug-p-generic-constraints-are-checked-before-the-type-section-closes }
  if TypeSectionDepth = 0 then
    DrainPendingConstraints;
  ResolvePendingPointerAliases;
  { a pointee of a routine's own section is out of sight at the unit's end, so
    what is declared by now is settled here
    bug-p-a-pointer-to-a-later-array-type-of-a-routine-is-refused }
  if PasSourceNow then
    for i := 0 to PendPtrCount - 1 do
      if (PendPtrNLen[i] > 0) and PendingPtrTargetResolved(i) then PendPtrNLen[i] := 0;
end;

{ ===== Nested routines (Approach B: lambda-lifting) =====

  A procedure/function declared inside another routine's declaration section is
  NOT emitted in place (single-pass emission would drop its body into the middle
  of the enclosing routine's code). Instead, at the declaration point we:
    1. stash the nested routine's full token stream (PendNestTok), and
    2. rewrite the in-place copy into a FORWARD declaration so the enclosing
       body's calls to it resolve via the existing forward-completion path.
  When the enclosing routine finishes (end of ParseSubroutine),
  FlushPendingNestedProcs re-injects the stashed tokens after it, where the
  top-level driver parses them as ordinary sibling routines that complete the
  forward decl. This reuses the by-ref param ABI and forward machinery already
  byte-identical on all targets — no new per-target codegen.

  Slice 1: flatten only (own params/locals + globals).
  Slice 2a (this code): Self/field CAPTURE for a routine nested in a method. The
  lifted proc gains a trailing by-value param `__nestself: <EnclosingClass>`;
  implicit field/method references (and explicit `Self`) in the body are
  rewritten to go through it (`Rooms` -> `__nestself.Rooms`); call sites in the
  enclosing body get `Self` appended as the extra actual. Capture of an
  enclosing local/parameter is detected and rejected with a diagnostic (Slice 2b).

  PERFORMANCE: lifted nested routines are not speed-optimized — a captured field
  goes through the passed Self pointer rather than the enclosing frame's direct
  access. Correct and fully functional, just one extra indirection. }

{ Append s to TokChars and return its start offset (a fresh slice usable as a
  token's SOffset; SLen = Length(s)). }
function NestStrOff(const s: AnsiString): Integer;
var j: Integer;
begin
  Result := TokCharLen;
  if not TokCharFits(TokCharLen + Length(s)) then Error('token char pool overflow');
  for j := 1 to Length(s) do
  begin
    TokChars[TokCharLen] := s[j];
    Inc(TokCharLen);
  end;
end;

{ Decimal of a non-negative integer (no IntToStr in the compiler's own RTL). }
function MangleSuffix(n: Integer): AnsiString;
var d: array[0..15] of Char; c, m: Integer; s: AnsiString;
begin
  if n <= 0 then begin Result := '0'; Exit; end;
  c := 0; m := n;
  while m > 0 do begin d[c] := Chr(Ord('0') + (m mod 10)); Inc(c); m := m div 10; end;
  s := '';
  while c > 0 do begin Dec(c); AppendChar(s, d[c]); end;
  Result := s;
end;

{ Lambda-lift descriptor lookup by (mangled, unique) routine name. }
function NestAddrTaken(fromTok, toTok: Integer; const nm: AnsiString): Boolean;
{ Is there an `@nm` among these tokens? }
var i: Integer;
begin
  NestAddrTaken := False;
  for i := fromTok + 1 to toTok - 1 do
    if (Tokens[i - 1].Kind = tkAt) and IsMemberNameKind(Tokens[i].Kind) and
       CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), nm) then
    begin
      NestAddrTaken := True;
      Exit;
    end;
end;

function FindLiftDescAt(const nm: AnsiString; sOff: Integer): Integer;
{ FindLiftDesc for the routine header whose name token has its text at sOff }
var i: Integer;
begin
  FindLiftDescAt := FindLiftDesc(nm);
  for i := 0 to LiftCount - 1 do
    if (LiftNameOff[i] = sOff) and StrEqual(LiftName[i], nm) then
    begin
      FindLiftDescAt := i;
      Exit;
    end;
end;

function NestNamesOwnResult(fromTok, at: Integer; const nm: AnsiString): Boolean;
{ Is the name at token `at` the result variable of a sibling function called so,
  rather than a call? The rule of the routine's own body: see the splice there }
var i, e: Integer;
begin
  NestNamesOwnResult := False;
  if Tokens[at + 1].Kind = tkLParen then Exit;
  i := fromTok;
  while i < at do
    if NestIsRoutineDecl(i) then
    begin
      e := NestRoutineEndAt(i);
      if at < e then
      begin
        { nm, or not renamed yet: the walk goes backwards }
        NestNamesOwnResult := (Tokens[i].Kind = tkFunction) and
          ((Tokens[at + 1].Kind = tkAssign) or not DelphiMode) and
          (Pos(GetTokenStrFromRaw(Tokens[i + 1].SOffset, Tokens[i + 1].SLen) + '$', nm + '$') = 1);
        Exit;
      end;
      i := e;
    end
    else Inc(i);
end;

function NestHasOverload(fromTok: Integer; const nm: AnsiString): Boolean;
{ Does a routine of this name follow in the same declaration part? }
var i: Integer;
begin
  NestHasOverload := False;
  i := fromTok;
  while (i < TokCount) and (Tokens[i].Kind <> tkBegin) do
    if NestIsRoutineDecl(i) then
    begin
      if CaseEqual(GetTokenStrFromRaw(Tokens[i + 1].SOffset, Tokens[i + 1].SLen), nm) then
      begin
        NestHasOverload := True;
        Exit;
      end;
      i := NestRoutineEndAt(i);
    end
    else Inc(i);
end;

function NestParentEnd(fromTok: Integer; var beginTok: Integer): Integer;
{ The end of the routine whose declarations go on at fromTok, and its `begin` }
var i, depth: Integer;
begin
  beginTok := -1;
  i := fromTok;
  while (i < TokCount) and (beginTok < 0) do
    if NestIsRoutineDecl(i) then i := NestRoutineEndAt(i)
    else if Tokens[i].Kind = tkBegin then beginTok := i
    else Inc(i);
  if beginTok >= 0 then
  begin
    depth := 1;
    i := beginTok + 1;
    while (i < TokCount) and (depth > 0) do
    begin
      if Tokens[i].Kind in [tkBegin, tkCase, tkTry, tkAsm] then Inc(depth)
      else if Tokens[i].Kind = tkEnd then Dec(depth);
      Inc(i);
    end;
  end;
  NestParentEnd := i;
end;

procedure NestTok(var buf: array of TRawToken; var n: Integer; k: TTokenKind; const nm: AnsiString; v: Int64; ln: Integer);
begin
  buf[n].Kind := k;
  buf[n].IVal := v;
  buf[n].Line := ln;
  buf[n].SOffset := 0;
  buf[n].SLen := 0;
  if nm <> '' then
  begin
    buf[n].SOffset := NestStrOff(nm);
    buf[n].SLen := Length(nm);
  end;
  Inc(n);
end;

function FindLiftDesc(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to LiftCount - 1 do
    if StrEqual(LiftName[i], nm) then begin Result := i; Exit; end;
end;

{ Re-scan a nested routine's header ';' (paren-depth 0), its 'begin', and its end
  starting at nestedStart, after token edits may have shifted positions. (Kept a
  top-level helper, not a nested routine, so the compiler can self-host without
  needing nested-routine capture for its own source.) }
{ Index-driven mirrors of PreScanSkipRoutineBody (which walks CurTok/Next). The
  nested-routine lifter rewrites Tokens[] directly, so it must locate a routine's
  OWN `begin` and its end without being fooled by an INNER routine's begin..end.
  Taking the first `begin` after the header is what mis-spanned every doubly
  nested routine — the lifter then cut the enclosing routine in half at the inner
  one's `end;` (bug-a-two-level-nested-routine-cannot-capture-anything). }

function NestIsRoutineDecl(idx: Integer): Boolean;
{ True for a routine DECLARATION at idx. A procedural TYPE (`= procedure(x: T)`,
  `: procedure of object`) never has an identifier straight after the keyword,
  which is exactly what separates the two here. }
{ IsMemberNameKind rather than tkIdent, because the question this asks is
  "is there a NAME here", and Read/Write/Readln/Writeln are names -- they merely
  lex to their own kinds. With the bare tkIdent test a nested `function Write`
  was not recognised as a routine declaration at all, so NestBodyBeginAt walked
  INTO its body instead of over it and the ENCLOSING routine lost its own scope:
  `function f(k: LongInt)` with a nested `Write` reported `undefined variable
  (Result)` and `undefined variable (k)` about f's own body. The nested routine
  still got lifted -- the decl-part loop that finds it does not go through this
  predicate -- which is what made the damage land on the parent. }
begin
  NestIsRoutineDecl := (idx + 1 < TokCount) and
                       ((Tokens[idx].Kind = tkProcedure) or (Tokens[idx].Kind = tkFunction)) and
                       IsMemberNameKind(Tokens[idx + 1].Kind);
end;


function NestBodyBeginAt(hdrEnd: Integer): Integer;
{ hdrEnd = index of the `;` closing a routine header. Returns the index of that
  routine's own `begin`/`asm`, stepping OVER any inner routine declaration in the
  declaration part. Returns the `forward` token for a bodyless declaration. }
var cur: Integer;
begin
  cur := hdrEnd;
  while cur < TokCount do
  begin
    if (Tokens[cur].Kind = tkBegin) or (Tokens[cur].Kind = tkAsm) or
       (Tokens[cur].Kind = tkForward) then Break;
    if NestIsRoutineDecl(cur) then cur := NestRoutineEndAt(cur) else Inc(cur);
  end;
  NestBodyBeginAt := cur;
end;

function NestRoutineEndAt(startIdx: Integer): Integer;
{ startIdx = a routine declaration's `procedure`/`function` keyword. Returns the
  index just past its terminating `;`. Recurses through inner routines. }
var cur, depth, bb: Integer;
begin
  depth := 0; cur := startIdx;
  while cur < TokCount do
  begin
    if Tokens[cur].Kind = tkLParen then Inc(depth)
    else if Tokens[cur].Kind = tkRParen then Dec(depth)
    else if (Tokens[cur].Kind = tkSemicolon) and (depth = 0) then Break;
    Inc(cur);
  end;
  bb := NestBodyBeginAt(cur);
  if bb >= TokCount then begin NestRoutineEndAt := TokCount; Exit; end;
  if Tokens[bb].Kind = tkForward then
  begin
    cur := bb;
    while (cur < TokCount) and (Tokens[cur].Kind <> tkSemicolon) do Inc(cur);
    if cur < TokCount then Inc(cur);
    NestRoutineEndAt := cur;
    Exit;
  end;
  depth := 1; cur := bb + 1;
  while (cur < TokCount) and (depth > 0) do
  begin
    if (Tokens[cur].Kind = tkBegin) or (Tokens[cur].Kind = tkCase) or
       (Tokens[cur].Kind = tkTry) or (Tokens[cur].Kind = tkAsm) then Inc(depth)
    else if Tokens[cur].Kind = tkEnd then Dec(depth);
    Inc(cur);
  end;
  if (cur < TokCount) and (Tokens[cur].Kind = tkSemicolon) then Inc(cur);
  NestRoutineEndAt := cur;
end;

function NestRoutineDeclares(startIdx: Integer; const nm: AnsiString): Boolean;
{ Does the routine declared at startIdx have a param, local, const or type of
  its own named `nm`? Used to exempt a SIBLING routine from the call-site rename
  below: inside a routine that declares `helper`, the name means its own
  declaration, not a sibling routine of that name.
  bug-p-a-const-named-like-its-nested-routine-binds-the-routine }
var cur, depth, hdrE, bodyB: Integer; beforeColon: Boolean;
begin
  Result := False;
  depth := 0; cur := startIdx;
  while cur < TokCount do
  begin
    if Tokens[cur].Kind = tkLParen then Inc(depth)
    else if Tokens[cur].Kind = tkRParen then Dec(depth)
    else if (Tokens[cur].Kind = tkSemicolon) and (depth = 0) then Break;
    Inc(cur);
  end;
  hdrE := cur;
  if (startIdx + 2 < TokCount) and (Tokens[startIdx + 2].Kind = tkLParen) then
  begin
    beforeColon := True;
    for cur := startIdx + 3 to hdrE - 1 do
    begin
      if Tokens[cur].Kind = tkColon then beforeColon := False
      else if Tokens[cur].Kind = tkSemicolon then beforeColon := True
      else if (Tokens[cur].Kind = tkIdent) and beforeColon and
              CaseEqual(GetTokenStrFromRaw(Tokens[cur].SOffset, Tokens[cur].SLen), nm) then
      begin Result := True; Exit; end;
    end;
  end;
  bodyB := NestBodyBeginAt(hdrE);
  beforeColon := True; cur := hdrE + 1;
  while cur < bodyB do
  begin
    if NestIsRoutineDecl(cur) then begin cur := NestRoutineEndAt(cur); beforeColon := True; Continue; end;
    if (Tokens[cur].Kind = tkColon) or (Tokens[cur].Kind = tkEq) then beforeColon := False
    else if Tokens[cur].Kind = tkSemicolon then beforeColon := True
    else if (Tokens[cur].Kind = tkVar) or (Tokens[cur].Kind = tkConst) or (Tokens[cur].Kind = tkType) then beforeColon := True
    else if (Tokens[cur].Kind = tkIdent) and beforeColon and
            CaseEqual(GetTokenStrFromRaw(Tokens[cur].SOffset, Tokens[cur].SLen), nm) then
    begin Result := True; Exit; end;
    Inc(cur);
  end;
end;

{ A captured variable reaches a lifted routine as a hidden argument, spelled by
  name at each call. Where a routine around the call (from token `from` on)
  declares that name itself, or is a function and the name is Result, the name
  would mean ITS variable; so the argument is spelled `k$up<tag>` there, which
  the free-variable scan captures from the enclosing `k`
  (NestUpBase). Rewrites the n argument tokens in toks for a call at `at`.
  bug-p-a-nested-routine-that-shadows-a-captured-variable-passes-its-own }
procedure NestShadowedActuals(from, at, n: Integer; const tag: AnsiString; var toks: array of TRawToken);
var j, e, t, off: Integer; nm: AnsiString;
begin
  j := from;
  while j < at do
  begin
    if NestIsRoutineDecl(j) then
    begin
      e := NestRoutineEndAt(j);
      if e <= at then begin j := e; Continue; end;
      for t := 0 to n - 1 do
        if toks[t].Kind = tkIdent then
        begin
          nm := GetTokenStrFromRaw(toks[t].SOffset, toks[t].SLen);
          if (Pos('$up', nm) = 0) and
             (NestRoutineDeclares(j, nm) or ((Tokens[j].Kind = tkFunction) and CaseEqual(nm, 'Result'))) then
          begin
            if PxxDbgWants('p.shadow', '*') then
              WriteLn('PXXDBG p.shadow ', nm, ' in ', GetTokenStrFromRaw(Tokens[j + 1].SOffset, Tokens[j + 1].SLen),
                      ' line ', Tokens[at].Line);
            nm := nm + '$up' + tag;
            off := NestStrOff(nm);
            toks[t].SOffset := off; toks[t].SLen := Length(nm);
          end;
        end;
    end;
    Inc(j);
  end;
end;

{ the variable a `k$up<tag>` argument stands for, or nm itself }
function NestUpBase(const nm: AnsiString): AnsiString;
var p: Integer;
begin
  p := Pos('$up', nm);
  if p > 1 then NestUpBase := Copy(nm, 1, p - 1) else NestUpBase := nm;
end;

procedure NestScanSpans(nestedStart: Integer; var hdrEnd, bodyBegin, finalCur: Integer);
var cur, depth: Integer;
begin
  depth := 0; cur := nestedStart;
  while cur < TokCount do
  begin
    if Tokens[cur].Kind = tkLParen then Inc(depth)
    else if Tokens[cur].Kind = tkRParen then Dec(depth)
    else if (Tokens[cur].Kind = tkSemicolon) and (depth = 0) then Break;
    Inc(cur);
  end;
  if cur >= TokCount then Error('nested routine: malformed header');
  hdrEnd := cur;
  cur := NestBodyBeginAt(hdrEnd);
  if (cur >= TokCount) or (Tokens[cur].Kind = tkForward) then
    Error('nested routine: expected begin');
  bodyBegin := cur;
  depth := 1; Inc(cur);
  while (cur < TokCount) and (depth > 0) do
  begin
    if (Tokens[cur].Kind = tkBegin) or (Tokens[cur].Kind = tkCase) or
       (Tokens[cur].Kind = tkTry) or (Tokens[cur].Kind = tkAsm) then Inc(depth)
    else if Tokens[cur].Kind = tkEnd then Dec(depth);
    Inc(cur);
  end;
  if (cur < TokCount) and (Tokens[cur].Kind = tkSemicolon) then Inc(cur);
  finalCur := cur;
end;

function UnqualifiedRoutineName(const n: AnsiString): AnsiString;
{ `TPascalScanner.ReadNonPascalTillEndToken` -> `ReadNonPascalTillEndToken`.
  Procs[].Name carries a method's OWNER prefix and the source that writes the
  function's own name never does, so the two cannot be compared as they stand.
  Returns n unchanged when there is no dot. }
var k, cut: Integer;
begin
  cut := 0;
  for k := 1 to Length(n) do
    if n[k] = '.' then cut := k;
  if cut = 0 then Result := n
  else Result := Copy(n, cut + 1, Length(n) - cut);
end;

{ `const nm = ...;` for constant sidx of the routine being parsed, appended to
  buf: its own right-hand side, or its value when that names something else
  local to the routine (which the nested routine may not see, or see otherwise).
  False when it can be written neither way. }
function NestConstDecl(sidx: Integer; const nm: AnsiString; before: Integer;
                       var buf: array of TRawToken; var n: Integer): Boolean;
var p, e, q, k, start: Integer; local: Boolean;

  procedure Put(kd: TTokenKind; const txt: AnsiString; v: Int64);
  begin
    if n > High(buf) then Error('nested routine: a constant of the enclosing routine is too long');
    buf[n].Kind := kd; buf[n].IVal := v; buf[n].Line := Tokens[before].Line;
    buf[n].SOffset := 0; buf[n].SLen := 0;
    if txt <> '' then
    begin
      buf[n].SOffset := NestStrOff(txt);
      buf[n].SLen := Length(txt);
    end;
    Inc(n);
  end;

begin
  NestConstDecl := False;
  start := n;
  Put(tkConst, '', 0);
  Put(tkIdent, nm, 0);
  Put(tkEq, '', 0);
  { the nearest `nm =` above }
  p := before - 1;
  while (p > 0) and not ((Tokens[p].Kind = tkIdent) and (Tokens[p+1].Kind = tkEq) and
        ((Tokens[p-1].Kind = tkConst) or (Tokens[p-1].Kind = tkSemicolon)) and
        TokenCaseEqual(p, nm)) do Dec(p);
  local := p <= 0;
  e := p + 2;
  if not local then
    while (e < before) and (Tokens[e].Kind <> tkSemicolon) do
    begin
      if Tokens[e].Kind = tkIdent then
      begin
        k := FindSym(GetTokenStrFromRaw(Tokens[e].SOffset, Tokens[e].SLen));
        if (k >= Procs[CurProc].ScopeBase) and (Tokens[e-1].Kind <> tkDot) then local := True;
      end;
      Inc(e);
    end;
  if not local then
  begin
    for q := p + 2 to e - 1 do
    begin
      Put(Tokens[q].Kind, '', 0);
      buf[n-1] := Tokens[q];
    end;
  end
  else if Syms[sidx].TypeKind = tyChar then
    Put(tkString, Chr(Syms[sidx].ConstVal and 255), 0)
  else if Syms[sidx].TypeKind = tyBoolean then
  begin
    if Syms[sidx].ConstVal <> 0 then Put(tkTrue, 'True', 0) else Put(tkFalse, 'False', 0);
  end
  else if TypeIsMachineInt(Syms[sidx].TypeKind) and (Syms[sidx].ConstVal <> Low(Int64)) then
  begin
    if Syms[sidx].ConstVal < 0 then Put(tkMinus, '', 0);
    Put(tkInteger, AIntToStr(Abs(Syms[sidx].ConstVal)), Abs(Syms[sidx].ConstVal));
  end
  else
  begin
    n := start;
    Exit;
  end;
  Put(tkSemicolon, '', 0);
  NestConstDecl := True;
end;

function NestIsForward(at: Integer; var hdrEnd, declEnd: Integer): Boolean;
{ Is the nested routine declared at `at` a `forward`? Its header's `;` and the
  first token after the declaration. }
var depth: Integer;
begin
  hdrEnd := at; depth := 0;
  while (hdrEnd < TokCount) and ((Tokens[hdrEnd].Kind <> tkSemicolon) or (depth > 0)) do
  begin
    if Tokens[hdrEnd].Kind = tkLParen then Inc(depth)
    else if Tokens[hdrEnd].Kind = tkRParen then Dec(depth);
    Inc(hdrEnd);
  end;
  declEnd := NestBodyBeginAt(hdrEnd);
  NestIsForward := False;
  if declEnd >= TokCount then Exit;
  if Tokens[declEnd].Kind <> tkForward then Exit;
  declEnd := NestRoutineEndAt(at);
  NestIsForward := True;
end;

procedure NestCompleteHeader(at, hdrEnd, from: Integer; const nm: AnsiString);
{ The body of a forward routine may leave out the parameters and the result:
  write them there. }
var i, k, n: Integer; hdr: array of TRawToken;
begin
  i := from;
  while (i < TokCount) and (Tokens[i].Kind <> tkBegin) do
    if NestIsRoutineDecl(i) then
    begin
      if CaseEqual(GetTokenStrFromRaw(Tokens[i + 1].SOffset, Tokens[i + 1].SLen), nm) then
      begin
        n := hdrEnd - at - 2;
        if (n > 0) and (Tokens[i + 2].Kind = tkSemicolon) then
        begin
          SetLength(hdr, n);
          for k := 0 to n - 1 do hdr[k] := Tokens[at + 2 + k];
          InsertTokens(i + 2, hdr, n);
        end;
        Exit;
      end;
      i := NestRoutineEndAt(i);
    end
    else Inc(i);
  Error('nested routine: ' + nm + ' is forward and has no body');
end;

procedure SaveCapShape(s, row: Integer);
begin
  with LiftCapShape[row] do
  begin
    StrCap := SymStrCap[s]; StrElemTk := SymStrElemTk[s]; ElemDyn := SymElemDynDepth[s];
    RowLen := SymDynElemRowLen[s]; RowLo := SymDynElemRowLo[s]; RowAi := SymDynElemRowAi[s];
    ArrAi := SymArrAi[s]; IdxTk := SymArrIdxTk[s]; IdxEnum := SymArrIdxEnumId[s];
    ElemSig := SymElemProcSig[s]; SetEnum := SymSetEnumId[s]; SetElemTk := SymSetElemTk[s];
    SetLo := SymSetElemLo[s]; SetHi := SymSetElemHi[s]; Sem := SymSemId[s];
    ElemEnum := SymElemEnumId[s]; Alias := SymAliasIdx[s]; FileRec := SymFileRecSize[s];
    FileTk := SymFileElemTk[s]; PtrStrTk := SymPtrElemStrTk[s]; PtrStrCap := SymPtrElemStrCap[s];
    PtrArrTk := SymPtrArrElemPteTk[s]; ElemTk := Syms[s].ElemType;
  end;
end;

procedure LoadCapShape(s, row: Integer);
begin
  with LiftCapShape[row] do
  begin
    SymStrCap[s] := StrCap; SymStrElemTk[s] := StrElemTk; SymElemDynDepth[s] := ElemDyn;
    SymDynElemRowLen[s] := RowLen; SymDynElemRowLo[s] := RowLo; SymDynElemRowAi[s] := RowAi;
    SymArrAi[s] := ArrAi; SymArrIdxTk[s] := IdxTk; SymArrIdxEnumId[s] := IdxEnum;
    SymElemProcSig[s] := ElemSig; SymSetEnumId[s] := SetEnum; SymSetElemTk[s] := SetElemTk;
    SymSetElemLo[s] := SetLo; SymSetElemHi[s] := SetHi; SymSemId[s] := Sem;
    SymElemEnumId[s] := ElemEnum; SymAliasIdx[s] := Alias; SymFileRecSize[s] := FileRec;
    SymFileElemTk[s] := FileTk; SymPtrElemStrTk[s] := PtrStrTk; SymPtrElemStrCap[s] := PtrStrCap;
    SymPtrArrElemPteTk[s] := PtrArrTk;
    if (Syms[s].TypeKind = tyAnsiString) and not Syms[s].IsArray then Syms[s].ElemType := ElemTk;
  end;
end;

procedure ParseNestedRoutine;
const MAX_NEST_REFS = 4096; MAX_NEST_CAPS = 64; MAX_NEST_DEPTH = 32;
      MAX_NEST_SKIPS = 64;
var
  nestedStart, nameTokIdx, hdrEnd, bodyBegin, finalCur, cur, depth, i, j, remCount: Integer;
  parenOpen, parenClose: Integer;
  ci, descIdx: Integer;
  needSelf, beforeColon, isOwnName, found, bareRead: Boolean;
  nsOff, nsLen, selfOff, mOff, mLen: Integer;
  ownN: array[0..127] of AnsiString;
  ownCount: Integer;
  fieldPos: array[0..MAX_NEST_REFS-1] of Integer;  { implicit field/method refs to prefix with __nestself. }
  fieldCnt: Integer;
  selfPos: array[0..MAX_NEST_REFS-1] of Integer;   { explicit `Self` tokens to rename to __nestself }
  selfCnt: Integer;
  namePos: array[0..MAX_NEST_REFS-1] of Integer;   { body refs to the routine's own name (result-var / recursion) -> mangled }
  nameCnt: Integer;
  nm, nestedName, mangled: AnsiString;
  sidx: Integer;
  ins: array[0..7] of TRawToken;
  parentBegin, parentEnd: Integer;
  k: Integer;
  shift, tmpPos: Integer;
  { captured enclosing locals/params (snapshot at the capture site) }
  capNm: array[0..MAX_NEST_CAPS-1] of AnsiString;
  { THE NAME SPLICED AT THE CALL SITE, which is the same as the lifted param's
    name for every capture but one. A captured local is spelled identically in
    both places -- that is what the comment at capActOff says -- and the
    ENCLOSING FUNCTION'S RESULT cannot be: at the call site it is `Result`, and
    inside a nested FUNCTION that spelling already names something else. Two
    columns, because one name genuinely cannot serve both positions.
    bug-p-the-enclosing-functions-name-inside-a-nested-function-writes-the-nested-results }
  capActNm: array[0..MAX_NEST_CAPS-1] of AnsiString;
  capTk: array[0..MAX_NEST_CAPS-1] of TTypeKind;
  capRec, capDyn, capPtrRec, capProcSig, capSym: array[0..MAX_NEST_CAPS-1] of Integer;
  capPtrDepth, capPtrBaseTk, capPtrBaseRec: array[0..MAX_NEST_CAPS-1] of Integer;
  capPtrArr, capPtrLink, capNDims: array[0..MAX_NEST_CAPS-1] of Integer;
  capIsSub: array[0..MAX_NEST_CAPS-1] of Boolean;
  capSubLo, capSubHi: array[0..MAX_NEST_CAPS-1] of Int64;
  capDimLo, capDimSpan: array[0..MAX_NEST_CAPS * MAX_ARR_DIMS - 1] of Integer;
  capD: Integer;
  capPtrTk: array[0..MAX_NEST_CAPS-1] of TTypeKind;
  capArr: array[0..MAX_NEST_CAPS-1] of Boolean;
  capFixedLen: array[0..MAX_NEST_CAPS-1] of Integer;
  capFixedLo: array[0..MAX_NEST_CAPS-1] of Integer;
  capActOff: array[0..MAX_NEST_CAPS-1] of Integer;
  capCount: Integer;
  core: array[0..2*MAX_NEST_CAPS+3] of TRawToken;
  coreCount, nact, emitted: Integer;
  coreSelf: array[0..2*MAX_NEST_CAPS+3] of TRawToken;
  coreSelfCount: Integer;
  nestSelfOff, nestSelfLen: Integer;
  ins2: array[0..2*MAX_NEST_CAPS+7] of TRawToken;
  ins2Count, rp: Integer;
  { shadow stack for the transitive free-variable scan: while inside an inner
    nested routine's span, its own names are appended to ownN and ownCount is
    rolled back to shOwn[] when the scan leaves at shEnd[] }
  shEnd: array[0..MAX_NEST_DEPTH-1] of Integer;
  shOwn: array[0..MAX_NEST_DEPTH-1] of Integer;
  shTop, ihdrEnd, ibodyBegin: Integer;
  { spans in the parent's range where a sibling routine declares this routine's
    name of its own, so the call-site rename must not touch them }
  skipLo, skipHi: array[0..MAX_NEST_SKIPS-1] of Integer;
  skipCount, sk: Integer;
  skipped: Boolean;
  { constants of the enclosing routine the body reads: declared again in it }
  cstSym: array[0..MAX_NEST_CAPS-1] of Integer;
  cstCount, cstToks: Integer;
  cstBuf: array[0..1023] of TRawToken;
  frm: array[0..8*MAX_NEST_CAPS+15] of TRawToken;
  frmCnt: Integer;
  frameNm: AnsiString;
  grp: Integer;   { the lift of this routine's first overload, -1 for that one }
  isFwd: Boolean;
begin
  cstCount := 0;
  nestedStart := TokPos - 1;   { the 'procedure'/'function' token (= CurTok) }
  nameTokIdx := nestedStart + 1;
  { Same widening as the top-level header in pasparser_proc.inc: a NESTED
    `function write(...)` is legal in FPC too, and the name is already read out
    of the token pool below, so it needs no second convention. }
  if not IsMemberNameTokAt(nameTokIdx) then Error('nested routine: expected name');
  nestedName := GetTokenStrFromRaw(Tokens[nameTokIdx].SOffset, Tokens[nameTokIdx].SLen);

  { `procedure B; forward;` is an overload group without a first member: it gives
    B its name, its frame and the form of its calls, and then it goes. What B
    captures is known at its body; a routine between the two that calls B
    captures the frame. bug-p-a-nested-routine-cannot-be-forward }
  isFwd := PasSourceNow and NestIsForward(nestedStart, hdrEnd, finalCur);
  if isFwd then
  begin
    bodyBegin := finalCur;
    NestCompleteHeader(nestedStart, hdrEnd, finalCur, nestedName);
  end
  else
    NestScanSpans(nestedStart, hdrEnd, bodyBegin, finalCur);

  { Param-list parens (if any). }
  parenOpen := -1; parenClose := -1;
  if Tokens[nameTokIdx + 1].Kind = tkLParen then
  begin
    parenOpen := nameTokIdx + 1;
    depth := 0; cur := parenOpen;
    while cur < hdrEnd do
    begin
      if Tokens[cur].Kind = tkLParen then Inc(depth)
      else if Tokens[cur].Kind = tkRParen then
      begin Dec(depth); if depth = 0 then begin parenClose := cur; Break; end; end;
      Inc(cur);
    end;
  end;

  ci := -1;
  if CurSelfClass >= REC_UCLASS_BASE then ci := CurSelfClass - REC_UCLASS_BASE;

  { Own names: the routine's own param names (idents before ':' inside the param
    parens) and decl-section local names (idents before ':'/'=' between the
    header and 'begin'). These shadow enclosing scope and must never be captured. }
  ownCount := 0;
  if parenOpen >= 0 then
  begin
    beforeColon := True;
    for i := parenOpen + 1 to parenClose - 1 do
    begin
      if Tokens[i].Kind = tkColon then beforeColon := False
      else if Tokens[i].Kind = tkSemicolon then beforeColon := True
      else if (Tokens[i].Kind = tkIdent) and beforeColon and (ownCount < 128) then
      begin ownN[ownCount] := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen); Inc(ownCount); end;
    end;
  end;
  beforeColon := True;
  i := hdrEnd + 1;
  while i < bodyBegin do
  begin
    { An inner routine's own params/locals are NOT ours — stepping over its whole
      declaration is what keeps `procedure C(k: Integer)` from making `k` look
      like a local of ours and silently suppressing our capture of an enclosing
      `k`. Its own free variables are collected by the scan below instead. }
    if NestIsRoutineDecl(i) then begin i := NestRoutineEndAt(i); beforeColon := True; Continue; end;
    if (Tokens[i].Kind = tkColon) or (Tokens[i].Kind = tkEq) then beforeColon := False
    else if Tokens[i].Kind = tkSemicolon then beforeColon := True
    else if (Tokens[i].Kind = tkVar) or (Tokens[i].Kind = tkConst) or (Tokens[i].Kind = tkType) then beforeColon := True
    else if (Tokens[i].Kind = tkIdent) and beforeColon and (ownCount < 128) then
    begin ownN[ownCount] := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen); Inc(ownCount); end;
    Inc(i);
  end;

  { Free-variable analysis over the body. Classify each non-selector ident:
    own (skip) / explicit Self (rename) / enclosing local-or-param (capture by
    ref) / implicit Self field-or-method (capture Self) / global-or-other (skip).

    The scan is TRANSITIVE: an inner nested routine is walked, not skipped, and
    its free variables become OUR captures too. Nothing else can thread an
    enclosing frame down to it — when the inner routine is itself lifted (during
    our own top-level re-parse) the only scope it can reach is ours, so a
    variable two levels up has to arrive as a parameter of ours first. Skipping
    inner routines is what made capture at depth 2 impossible in every direction
    (bug-a-two-level-nested-routine-cannot-capture-anything). Depth 3+ then falls
    out by construction: each level threads through what the levels below need.

    An inner routine's own name, params and locals shadow ours for the length of
    its span, pushed on shOwn/shEnd and popped when the scan leaves it. }
  needSelf := False; fieldCnt := 0; selfCnt := 0; capCount := 0; nameCnt := 0;
  shTop := 0;
  i := hdrEnd;
  while i < finalCur do
  begin
    while (shTop > 0) and (i >= shEnd[shTop - 1]) do
    begin Dec(shTop); ownCount := shOwn[shTop]; end;
    if NestIsRoutineDecl(i) then
    begin
      if shTop >= MAX_NEST_DEPTH then Error('nested routine: nesting too deep');
      shEnd[shTop] := NestRoutineEndAt(i); shOwn[shTop] := ownCount; Inc(shTop);
      { the inner routine's own name (its result var inside its own body), then
        its params, then its declaration-part locals }
      if ownCount < 128 then
      begin ownN[ownCount] := GetTokenStrFromRaw(Tokens[i+1].SOffset, Tokens[i+1].SLen); Inc(ownCount); end;
      depth := 0; ihdrEnd := i;
      while ihdrEnd < TokCount do
      begin
        if Tokens[ihdrEnd].Kind = tkLParen then Inc(depth)
        else if Tokens[ihdrEnd].Kind = tkRParen then Dec(depth)
        else if (Tokens[ihdrEnd].Kind = tkSemicolon) and (depth = 0) then Break;
        Inc(ihdrEnd);
      end;
      if Tokens[i + 2].Kind = tkLParen then
      begin
        beforeColon := True;
        for j := i + 3 to ihdrEnd - 1 do
        begin
          if Tokens[j].Kind = tkColon then beforeColon := False
          else if Tokens[j].Kind = tkSemicolon then beforeColon := True
          else if (Tokens[j].Kind = tkIdent) and beforeColon and (ownCount < 128) then
          begin ownN[ownCount] := GetTokenStrFromRaw(Tokens[j].SOffset, Tokens[j].SLen); Inc(ownCount); end;
        end;
      end;
      ibodyBegin := NestBodyBeginAt(ihdrEnd);
      beforeColon := True; j := ihdrEnd + 1;
      while j < ibodyBegin do
      begin
        if NestIsRoutineDecl(j) then begin j := NestRoutineEndAt(j); beforeColon := True; Continue; end;
        if (Tokens[j].Kind = tkColon) or (Tokens[j].Kind = tkEq) then beforeColon := False
        else if Tokens[j].Kind = tkSemicolon then beforeColon := True
        else if (Tokens[j].Kind = tkVar) or (Tokens[j].Kind = tkConst) or (Tokens[j].Kind = tkType) then beforeColon := True
        else if (Tokens[j].Kind = tkIdent) and beforeColon and (ownCount < 128) then
        begin ownN[ownCount] := GetTokenStrFromRaw(Tokens[j].SOffset, Tokens[j].SLen); Inc(ownCount); end;
        Inc(j);
      end;
      Inc(i); Continue;
    end;
    { our own declaration part carries no references to classify — only the
      inner routines inside it (handled above) and our body do }
    if (i < bodyBegin) and (shTop = 0) then begin Inc(i); Continue; end;
    { A token spelled Read/Write/Readln/Writeln carries its own kind, not
      tkIdent, so this scan walked straight past a nested routine's own name
      when the routine was called one of those -- the result-var write and the
      self-recursive call never got mangled, and the routine was declared and
      then unreachable.

      DELIBERATELY NARROWER THAN THE tkIdent ARM: an intrinsic-kinded token is
      only ever interesting here as the routine's OWN name. Letting it fall into
      the classification below would put a plain console `Write(...)` inside a
      nested routine through the field/method probe, and in a method of a class
      that HAS a `Write` member (lib/rtl/configparser.pas is written that way)
      that probe answers yes and prefixes `Self.` -- turning a console write
      into a method call. So: own name, or nothing. }
    { an outer variable or parameter named Default }
    if (Tokens[i].Kind = tkDefault) and (Tokens[i + 1].Kind <> tkLParen) and
       (FindSym(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen)) >= 0) then
      Tokens[i].Kind := tkIdent;
    if IsMemberNameKind(Tokens[i].Kind) and (Tokens[i].Kind <> tkIdent) then
    begin
      if ((i = 0) or (Tokens[i-1].Kind <> tkDot)) and
         CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), nestedName) then
        if nameCnt < MAX_NEST_REFS then begin namePos[nameCnt] := i; Inc(nameCnt); end;
      Inc(i); Continue;
    end;
    if Tokens[i].Kind = tkIdent then
    begin
      if (i > 0) and (Tokens[i-1].Kind = tkDot) then begin Inc(i); Continue; end;
      nm := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
      { Own params/locals/consts FIRST: a declaration inside the routine shadows
        the routine's own name, so `procedure Inner; const inner: integer = 0;`
        means the const in the body, not the routine. This test used to run
        AFTER the own-name test below, which rewrote every such reference to the
        mangled routine name and failed with `undefined variable (Inner$13)` —
        for a const, a var and a parameter alike, and only in a NESTED routine,
        because the mangle is the one thing the non-nested path does not do.
        bug-p-a-const-named-like-its-nested-routine-binds-the-routine }
      isOwnName := False;
      for j := 0 to ownCount - 1 do
        if CaseEqual(ownN[j], nm) then begin isOwnName := True; Break; end;
      if isOwnName then begin Inc(i); Continue; end;
      { the routine's own name in its body = the function-result variable
        (FuncName := expr) or a recursive self-call; both must follow the mangle.
        A function's result variable is NOT in ownN — it is the routine name
        itself — so reordering above cannot swallow it. }
      if CaseEqual(nm, nestedName) then
      begin
        if nameCnt < MAX_NEST_REFS then begin namePos[nameCnt] := i; Inc(nameCnt); end;
        Inc(i); Continue;
      end;
      { The ENCLOSING function's name on the left of `:=` is that function's
        RESULT VARIABLE, and Pascal lets a nested routine write it:

          function ReadNonPascalTillEndToken(...): TToken;
            function DoEndOfLine: boolean;
            begin ReadNonPascalTillEndToken := tkLineEnding; ...

        which fcl-passrc's pscanner.pp:3075 and :3082 both do. The scan had no
        arm for it, so the name reached FindSym and answered `undefined
        variable` for a free function -- and for a METHOD it resolved to the
        METHOD and produced two diagnostics about a CALL (`wrong number of
        parameters`, then `cannot assign to the result of a function call`),
        neither of which mentions a result variable.

        Rewritten to `Result`, which the capture path below already handles
        correctly -- `Result := Result + 10` from a nested routine has always
        worked, so this is a spelling that never reached a working mechanism
        rather than a missing mechanism.

        NARROW ON PURPOSE: only where the very next token is `:=`. Inside a
        function the bare name is also a RECURSIVE CALL, and the two readings
        are told apart by exactly this test -- the same discriminator the
        own-name splice below already uses ("a genuine recursive CALL, not a
        result-var write, detected by NOT being followed by :="). Widening it
        would rewrite a recursion into a result read.
        bug-p-a-nested-routine-cannot-assign-the-enclosing-functions-result }
      { ...AND A SELECTOR IS THE OTHER SPELLING OF THE SAME THING. `Outer.FV :=
        33` from a nested routine answers NO to the `:=` test above -- the next
        token is a `.` -- so it fell through to the ordinary identifier path and
        was emitted as a recursive CALL to Outer. No diagnostic, unbounded
        recursion, SIGSEGV, and the crash frame names Outer and nothing about the
        nested routine.

        A SELECTOR IS ENOUGH ON ITS OWN, AND I FIRST WROTE THIS THE CAUTIOUS WAY
        AND MEASURED IT WRONG. The careful-looking rule is "walk the selector
        chain and rewrite only if it ends at `:=`", on the reasoning that a
        qualified name on the RIGHT must be a call. fpc 3.2.2 says otherwise, in
        two rows: `Outer.FV := Outer.FV + 6` from 60 gives 66, not an unbounded
        recursion, and a nested `gRead := Outer.FV` guarded by a depth counter
        reads the CURRENT result rather than re-entering Outer. So under fpc the
        function's name carrying a selector is the RESULT VARIABLE in either
        position, and only a BARE name has the two readings the `:=` test exists
        to separate. `(` is not in the set, so `Outer(x).F` stays a call.

        NESTED PROCEDURE ONLY, AND THAT LIMIT IS NOT CAUTION -- IT IS THE OTHER
        TICKET. The rewrite's target is the token `Result`, which inside a nested
        FUNCTION names THAT function's result and not the enclosing one. Widening
        this to a nested function would swap an unbounded recursion for a SILENT
        write to the wrong variable, which is strictly worse. The enclosing
        result needs a distinct spelling first:
        bug-p-the-enclosing-functions-name-inside-a-nested-function-writes-the-nested-results
        A nested function keeps today's behaviour, deliberately and visibly.
        bug-p-a-qualified-enclosing-function-name-in-a-nested-routine-recurses }
      { A BARE READ IS THE THIRD SPELLING, AND IT IS THE ONE THAT DEPENDS ON THE
        MODE -- which is how both paragraphs above can be right about `:=` being
        the discriminator and still leave this hole open.

        Measured 2026-09-08 against fpc 3.2.2 in BOTH modes, with a CALL COUNTER
        rather than a returned value, because the two readings produce the same
        number at most depths:

          Inner := F      bare read, nested    objfpc: result var  delphi: CALL
          Outer.FV := 33  qualified            objfpc: result var  delphi: result var
          F;              bare, statement      objfpc: ILLEGAL     delphi: ILLEGAL

        So "widening it would rewrite a recursion into a result read", directly
        above, is TRUE IN DELPHI MODE ONLY. In objfpc there is no competing
        recursive-call reading to protect: fpc rejects a bare `F;` outright
        (`Illegal expression`) in both modes, so no legal program spells a
        recursive call that way from a nested routine. pxx keeps accepting it --
        accepting what fpc rejects is not a defect -- and nothing has to be given
        up to close this.

        THE DIALECT DECISION WAS ALREADY MADE, IN THE SIBLING PATH. The own-body
        read in ParseFactorCore has keyed on `not DelphiMode` since the paramless
        flip and reproduces BOTH fpc cells exactly, warning under
        --warn-self-result. This site never consulted the mode at all, so it took
        the Delphi reading in objfpc too: one concept, two paths, and the second
        path stayed broken. The ticket read that as an open dialect question and
        it is not one -- it is the sibling's answer, not applied here.
        bug-p-a-bare-enclosing-function-name-read-in-a-nested-routine-recurses

        NO EXCLUSIONS, AND I WROTE TWO BEFORE MEASURING EITHER. Both are worth
        recording because both looked like prudence:

        `@F` -- "obviously" wants the ROUTINE's address, so rewriting under it
        would take the address of the result variable instead. fpc 3.2.2 says
        the opposite and says it unambiguously: inside a nested routine
        `p := @G; PLongInt(p)^ := 99` makes G return 99. `@` of a bare
        enclosing name IS the address of the result variable there, because the
        name is the result variable in EVERY position but a call's `(`. The
        exception would have been a divergence dressed as caution.

        `r.F := 7` with a field named like the enclosing function -- already
        impossible here: the tkIdent arm at the top of this scan skips any
        identifier following a dot before `nm` is read. Measured too (both
        compilers: r.F=7, calls=1). It would have been a condition that can
        never be false.

        So the rule is uniform and stays uniform: in objfpc, not followed by
        `(`, it is the result variable. One test, no special cases. }
      bareRead := (not DelphiMode) and (i + 1 < TokCount) and
                  (Tokens[i + 1].Kind <> tkLParen);
      if (CurProc >= 0) and (i + 1 < TokCount) and
         ((Tokens[i + 1].Kind in [tkAssign, tkDot, tkLBrack, tkCaret]) or bareRead) and
         CaseEqual(nm, UnqualifiedRoutineName(Procs[CurProc].Name)) and
         (FindSym('Result') >= 0) then
      begin
        { INSIDE A NESTED **FUNCTION** THE TOKEN `Result` IS ALREADY TAKEN, so
          the enclosing result gets its own spelling and is captured under it.
          `Outer := 99` written in a nested function used to be rewritten to
          `Result` like any other, and that token names the NESTED function's
          result -- loud when the two result types differ (`cannot assign
          Integer to AnsiString`) and SILENT when they agree, writing the wrong
          variable and returning the enclosing result unchanged.

          Two names for one capture is the whole mechanism: `__outerres` is the
          lifted by-ref PARAMETER, and `Result` is the ACTUAL spliced at the call
          site, where it still resolves to the enclosing function's result. Every
          other capture uses one name in both positions, which is why capActNm
          exists and why it defaults to capNm.

          NOT TAKEN FOR AN ARRAY-VALUED enclosing result: a captured array needs
          its shape carried (capArr/capDyn/capFixedLen/capFixedLo, three arms at
          the sibling site) and the result sym is not the place I measured that
          from. Such a function keeps today's behaviour rather than getting an
          untested one.

          The residual is the one the design already has for every capture: an
          actual is spliced AS A NAME and resolved in the CALL SITE's scope, so a
          call from a SIBLING nested function passes that sibling's `Result`.
          Pre-existing and not introduced here -- a nested PROCEDURE capturing
          `Result` has the same hole -- and it is what
          bug-p-a-sibling-call-to-a-capturing-nested-function-gets-the-wrong-capture-actuals
          is about.
          bug-p-the-enclosing-functions-name-inside-a-nested-function-writes-the-nested-results }
        if Tokens[nestedStart].Kind = tkFunction then
        begin
          sidx := FindSym('Result');
          if (sidx >= 0) and (not Syms[sidx].IsArray) then
          begin
            Tokens[i].SOffset := NestStrOff('__outerres');
            Tokens[i].SLen := 10;
            TokSrcOff[i] := 0; TokSrcLen[i] := 0;   { synthesized spelling; see ShiftTokParallel }
            nm := '__outerres';
            found := False;
            for j := 0 to capCount - 1 do
              if CaseEqual(capNm[j], nm) then begin found := True; Break; end;
            if not found then
            begin
              if capCount >= MAX_NEST_CAPS then Error('nested routine: too many captured variables');
              capNm[capCount]     := nm;
              capActNm[capCount]  := 'Result';
              capTk[capCount]     := Syms[sidx].TypeKind;
              capRec[capCount]    := Syms[sidx].RecName;
              capArr[capCount]    := False;
              capDyn[capCount]    := 0;
              capFixedLen[capCount] := 0;
              capFixedLo[capCount]  := 0;
              capPtrTk[capCount]  := Syms[sidx].PtrElemTk;
              capPtrRec[capCount] := Syms[sidx].PtrElemRec;
              capPtrDepth[capCount]   := SymPtrDepth[sidx];
              capPtrBaseTk[capCount]  := SymPtrBaseTk[sidx];
              capPtrBaseRec[capCount] := SymPtrBaseRec[sidx];
              capIsSub[capCount] := SymIsSub[sidx]; capSubLo[capCount] := SymSubLo[sidx]; capSubHi[capCount] := SymSubHi[sidx];
              capPtrArr[capCount] := SymPtrElemArrAi[sidx]; capPtrLink[capCount] := SymPtrElemAlias[sidx]; capNDims[capCount] := 0;
              capProcSig[capCount]    := SymProcSig[sidx]; capSym[capCount] := sidx;
              Inc(capCount);
            end;
            Inc(i); Continue;
          end;
          { array-valued enclosing result: leave the token alone entirely, so
            this is neither rewritten to the wrong `Result` nor half-handled. }
          Inc(i); Continue;
        end;
        Tokens[i].SOffset := NestStrOff('Result');
        Tokens[i].SLen := 6;
        TokSrcOff[i] := 0; TokSrcLen[i] := 0;   { synthesized spelling; see ShiftTokParallel }
        nm := 'Result';
      end;
      { A NESTED **FUNCTION**'S `Result` IS ITS OWN, AND CAPTURING IT NAMES THE
        WRONG VARIABLE AT EVERY SIBLING CALL SITE.

        A nested PROCEDURE has no result, so its `Result` really is the
        enclosing function's and must still be captured -- measured against fpc
        3.2.2: a nested procedure's `Result := 42` is still there when the
        enclosing function returns. A nested FUNCTION is the opposite case and
        was treated the same.

        WHAT IT COST. The capture is snapshotted with the ENCLOSING result's
        type, so fcl-passrc's `PeekOper: TToken`, nested in
        `DoParseExpression: TPasExpr`, was lifted as
        `PeekOper$62727(OpStackTop: Integer, Result: CLASS, OpStack: array)`.
        Actuals are spliced at each call site AS NAMES and resolved in THAT
        scope, so the sibling call `Result := PeekOper` inside `PopOper` passed
        PopOper's own TToken -- `(Integer, Integer, record)` against
        `(Integer, class, array of record)`, and the unit would not compile.

        AND THE PARAMETER WAS DEAD ANYWAY: inside the lifted body the function's
        own result shadows a parameter of the same name, so nothing ever read
        it. Measured -- a nested function's `Result := 7` leaves the enclosing
        result untouched, both before and after this change. That is why
        dropping the capture is a removal and not a behaviour swap.

        UNCHANGED, DELIBERATELY: the enclosing function's NAME written inside a
        nested FUNCTION (`Outer := 99`) is rewritten to the token `Result` a few
        lines above and therefore binds to that function's own result. It did
        before this line existed too -- the capture param was already shadowed --
        so this is neither fixed nor made worse here. Filed separately as
        bug-p-the-enclosing-functions-name-inside-a-nested-function-writes-the-nested-results.
        Fixing it means giving the enclosing result its own spelling, which is a
        different change from this one.
        bug-p-a-sibling-call-to-a-capturing-nested-function-gets-the-wrong-capture-actuals }
      if (Tokens[nestedStart].Kind = tkFunction) and CaseEqual(nm, 'Result') then
      begin
        Inc(i); Continue;
      end;
      { in a class method Self is the class: captured like any parameter, for the
        name itself and for a class method called bare
        bug-p-a-routine-nested-in-a-class-method-sees-no-class-member }
      if PasSourceNow and (ci < 0) and (CurProc >= 0) and (CurMethClass >= REC_UCLASS_BASE) then
        if not ProcNoSelf[CurProc] then
        begin
          sidx := FindSym(nm);
          if (sidx < 0) or ((Procs[CurProc].ScopeBase > 0) and (sidx < Procs[CurProc].ScopeBase)) then
          begin
            j := FindUMeth(BareClassMethCi(nm), nm);
            if j >= 0 then
              if UMthIsStatic[j] and (FindSym('Self') >= 0) and ClassBodyTakesName(nm) then nm := 'Self';
          end;
        end;
      if CaseEqual(nm, 'Self') and ((ci >= 0) or (CurMethClass < REC_UCLASS_BASE)) then
      begin
        needSelf := True;
        if selfCnt < MAX_NEST_REFS then begin selfPos[selfCnt] := i; Inc(selfCnt); end;
      end
      else
      begin
        sidx := NamedSym(nm);   { a member hides a global here as well }
        if (sidx < 0) and (Pos('$up', nm) > 0) then sidx := FindSym(NestUpBase(nm));
        { ...skGlobal within the routine's scope is its typed constant }
        if (sidx >= 0) and ((Syms[sidx].Kind = skLocal) or (Syms[sidx].Kind = skParam) or
           ((Syms[sidx].Kind = skGlobal) and (CurProc >= 0) and (sidx >= Procs[CurProc].ScopeBase))) then
        begin
          { Capture an enclosing local/param by reference. Snapshot its type now —
            the enclosing Syms slot is recycled before the lifted body is parsed.
            The lifted param keeps the same name so body refs resolve to it. }
          found := False;
          for j := 0 to capCount - 1 do
            if CaseEqual(capNm[j], nm) then begin found := True; Break; end;
          if not found then
          begin
            if capCount >= MAX_NEST_CAPS then Error('nested routine: too many captured variables');
            capNm[capCount] := Syms[sidx].Name;
            if Pos('$up', nm) > 0 then capNm[capCount] := nm;   { NestShadowedActuals }
            capActNm[capCount] := Syms[sidx].Name;   { same spelling both ends -- see capActNm }
            if Syms[sidx].IsArray and (SymDynDepth[sidx] > 0) then
            begin
              capTk[capCount] := Syms[sidx].ElemType;
              capRec[capCount] := Syms[sidx].ElemRecName;
              capArr[capCount] := True;
              capDyn[capCount] := SymDynDepth[sidx];
              capFixedLen[capCount] := 0;
              capFixedLo[capCount] := 0;
            end
            else if Syms[sidx].IsArray then
            begin
              { Fixed-size array: lift it exactly as a named-fixed-array `var`
                param, which already works (ParseSubroutine's pFixedLen/pFixedLo
                arm). Only the SHAPE has to travel -- the enclosing symbol is
                recycled before the lifted body is parsed, so reading it later
                is not an option. }
              capTk[capCount] := Syms[sidx].ElemType;
              capRec[capCount] := Syms[sidx].ElemRecName;
              capArr[capCount] := True;
              capDyn[capCount] := 0;
              capFixedLen[capCount] := Syms[sidx].ArrLen;
              capFixedLo[capCount] := Syms[sidx].ConstVal;
              { an open array has no length of its own to pass: its slot holds the
                array, and High asks that.
                bug-p-high-of-an-outer-routines-open-array-is-999 }
              if PasSourceNow and (Syms[sidx].Kind = skParam) and (Syms[sidx].ArrLen = 1000) and
                 not SymFixedArrParam[sidx] then
              begin
                capFixedLen[capCount] := 0;
                capFixedLo[capCount] := 0;
              end;
            end
            else
            begin
              capTk[capCount] := Syms[sidx].TypeKind;
              capRec[capCount] := Syms[sidx].RecName;
              capArr[capCount] := False;
              capDyn[capCount] := 0;
              capFixedLen[capCount] := 0;
              capFixedLo[capCount] := 0;
            end;
            capPtrTk[capCount] := Syms[sidx].PtrElemTk;
            capPtrRec[capCount] := Syms[sidx].PtrElemRec;
            capPtrDepth[capCount] := SymPtrDepth[sidx];
            capPtrBaseTk[capCount] := SymPtrBaseTk[sidx];
            capPtrBaseRec[capCount] := SymPtrBaseRec[sidx];
            capIsSub[capCount] := SymIsSub[sidx]; capSubLo[capCount] := SymSubLo[sidx]; capSubHi[capCount] := SymSubHi[sidx];
              capPtrArr[capCount] := SymPtrElemArrAi[sidx]; capPtrLink[capCount] := SymPtrElemAlias[sidx];
            capNDims[capCount] := 0;
            if Syms[sidx].IsArray and (SymDynDepth[sidx] = 0) and (SymArrNDims[sidx] >= 2) then
            begin
              capNDims[capCount] := SymArrNDims[sidx];
              for capD := 0 to SymArrNDims[sidx] - 1 do
              begin
                capDimLo[capCount * MAX_ARR_DIMS + capD] := SymArrDimLo[sidx * MAX_ARR_DIMS + capD];
                capDimSpan[capCount * MAX_ARR_DIMS + capD] := SymArrDimSpan[sidx * MAX_ARR_DIMS + capD];
              end;
            end;
            capProcSig[capCount] := SymProcSig[sidx]; capSym[capCount] := sidx;
            Inc(capCount);
          end;
        end
        else if (sidx >= 0) and (Syms[sidx].Kind = skConst) and (CurProc >= 0) and
                (sidx >= Procs[CurProc].ScopeBase) then
        begin
          found := False;
          for j := 0 to cstCount - 1 do
            if cstSym[j] = sidx then found := True;
          if (not found) and (cstCount < MAX_NEST_CAPS) then
          begin
            cstSym[cstCount] := sidx;
            Inc(cstCount);
          end;
        end
        { a member is nearer than a global of the name, and one this unit cannot
          see is not there
          bug-p-a-global-hides-a-class-member-in-a-nested-routine }
        else if (ci >= 0) and
                ((sidx < 0) or (PasSourceNow and (CurProc >= 0) and (Procs[CurProc].ScopeBase > 0) and
                                (sidx < Procs[CurProc].ScopeBase) and not WithMemberHidden(ci, nm))) and
                ((FindUField(ci, nm) >= 0) or (FindUMeth(ci, nm) >= 0) or
                 (FindUProp(ci, nm) >= 0) or (FindClassVar(ci, nm) >= 0) or
                 (FindClassConst(ci, nm) >= 0)) then
        begin
          { FIVE member kinds, and it recognised TWO. A bare name in a method
            body reaches its class through implicit Self whatever KIND of
            member it is, but this scan asked only about fields and methods,
            so a nested routine reading a PROPERTY or a CLASS VAR of its
            enclosing class got `undefined variable` -- while the field one
            line above it worked. fcl-passrc pscanner.pp's HandleMode.SetMode
            reads AllowedModeSwitches, OnModeChanged, CurrentModeSwitches,
            ReadOnlyModeSwitches, CurrentBoolSwitches and AllowedBoolSwitches,
            all properties, and every one was a wall.

            Enumerated from the CONCEPT rather than from the failing report:
            the question is "what can a bare identifier in a method body bind
            to on its own class". Probed as one program rather than read off
            the class parser, because the two kinds that WERE present agreed
            with each other perfectly and nothing in a diff pointed at the
            three that were absent.
            [[a-caller-census-cannot-find-an-absent-copy]]

            THE FIFTH KIND, a class CONST, arrived SECOND, and the gap was
            measured rather than overlooked. The desugar here is a
            `__nestself.` prefix, and `<instance>.K` for a class const was
            refused across the member-dispatch paths generally -- `TC.K` worked
            and `c.K` did not, with no nested routine anywhere in sight -- so
            adding the kind then would have turned `undefined variable (K)`
            into `"K": no such member`: a different wrong answer, not a fix.
            ClassConstThroughReceiver closed that, and this line went in the
            same day, with the `classconst=5` row in the fixture below. An
            absence that names its own blocker is the one kind of absence that
            gets removed on time.
            bug-p-a-class-const-is-unreachable-through-an-instance-receiver
            bug-p-a-nested-routine-sees-only-two-of-its-classs-five-member-kinds }
          needSelf := True;
          if fieldCnt < MAX_NEST_REFS then begin fieldPos[fieldCnt] := i; Inc(fieldCnt); end;
        end;
      end;
    end;
    Inc(i);
  end;

  { The constants, in front of everything the routine declares itself (an inner
    routine reads them too), past the header's directives. }
  if cstCount > 0 then
  begin
    cstToks := 0;
    for j := 0 to cstCount - 1 do
      NestConstDecl(cstSym[j], Syms[cstSym[j]].Name, nestedStart, cstBuf, cstToks);
    i := hdrEnd + 1;
    while (i < bodyBegin) and (Tokens[i].Kind = tkIdent) and not TokenCaseEqual(i, 'label') do
    begin
      while (i < bodyBegin) and (Tokens[i].Kind <> tkSemicolon) do Inc(i);
      Inc(i);
    end;
    if cstToks > 0 then
    begin
      InsertTokens(i, cstBuf, cstToks);
      for j := 0 to fieldCnt - 1 do if fieldPos[j] >= i then fieldPos[j] := fieldPos[j] + cstToks;
      for j := 0 to selfCnt - 1 do if selfPos[j] >= i then selfPos[j] := selfPos[j] + cstToks;
      for j := 0 to nameCnt - 1 do if namePos[j] >= i then namePos[j] := namePos[j] + cstToks;
      NestScanSpans(nestedStart, hdrEnd, bodyBegin, finalCur);
    end;
  end;

  if needSelf and (ci < 0) then
    Error('nested routine: Self/field used but enclosing routine is not a method');

  { Mangle the routine to a unique name so the lift descriptor and forward-
    completion can't collide with another routine (the in-place forward decl and
    the stashed definition share this single rewritten name token). }
  mangled := nestedName;
  grp := -1;
  if PasSourceNow and (Pos('$', nestedName) > 0) then grp := FindLiftDesc(nestedName);
  if (grp >= 0) and not LiftIsGroup[grp] then grp := -1;
  if grp >= 0 then
    nameCnt := 0     { the first overload gave the name and its calls their form }
  else
  begin
    AppendChar(mangled, '$');
    mangled := mangled + MangleSuffix(nestedStart);
  end;
  mOff := NestStrOff(mangled); mLen := Length(mangled);
  Tokens[nameTokIdx].SOffset := mOff;
  Tokens[nameTokIdx].SLen := mLen;
  { AND ITS KIND. A nested `function write(...)` arrives here as tkwrite, and
    the rename only moves SOffset/SLen -- so without this the token still says
    "I am the write intrinsic" while spelling `write$13`, and every later reader
    dispatches on the kind, not on the text. `write$13` is not an intrinsic
    spelling by construction, so tkIdent is not a widening here, it is the
    truth. Same at the two body/call rename sites below, which is why all three
    say it. }
  Tokens[nameTokIdx].Kind := tkIdent;
  { Body refs to the own name (result var / recursion) are handled below,
    AFTER the field-prefix inserts (needSelf block) -- a self-referencing
    call may need the same extra actuals (Self/captures) a sibling call
    gets, which requires knowing whether the field-prefix pass shifted this
    occurrence's token position first (bug-nested-proc-sibling-call-
    unresolved symptom 2: a capturing nested routine's self-recursive call
    was missing its hidden captured-frame argument). }

  { Record the lift descriptor consumed by ParseSubroutine to inject the captured
    params (Self + by-ref enclosing vars). }
  if LiftCount >= MAX_LIFTS then Error('too many lifted nested routines');
  if LiftCapTot + capCount >= MAX_LIFT_CAPS then Error('too many nested captures');
  descIdx := LiftCount;
  LiftName[descIdx] := mangled;
  LiftNeedSelf[descIdx] := needSelf;
  { whose private and protected members its body may name }
  LiftOwnerCls[descIdx] := AccessorClass;
  LiftUnit[descIdx] := CurrentUnitIdx;
  LiftHost[descIdx] := SpecBodyHostUnitIdx;
  LiftSelfCi[descIdx] := ci;
  LiftCapStart[descIdx] := LiftCapTot;
  i := NestParentEnd(finalCur, parentBegin);
  LiftMethCls[descIdx] := REC_NONE;
  if PasSourceNow and (CurSelfClass < REC_UCLASS_BASE) then LiftMethCls[descIdx] := CurMethClass;
  LiftEsc[descIdx] := PasSourceNow and ((capCount > 0) or needSelf or NestedTypeSeen) and
                      NestAddrTaken(nestedStart, i, nestedName);
  frameNm := '';
  LiftNameOff[descIdx] := mOff;
  LiftFrameBase[descIdx] := 0;
  LiftIsGroup[descIdx] := (grp >= 0) or isFwd or (PasSourceNow and NestHasOverload(finalCur, nestedName));
  if grp >= 0 then
  begin
    LiftEsc[descIdx] := True;
    frameNm := LiftFrameNm[grp];
    LiftFrameBase[descIdx] := LiftFrameNext[grp];
    LiftFrameNext[grp] := LiftFrameNext[grp] + capCount + 1;
    if LiftFrameNext[grp] > LiftFrameCap[grp] then
      Error('nested routine: too many captured variables in overloads of one name');
  end
  else if LiftIsGroup[descIdx] then
  begin
    LiftEsc[descIdx] := True;
    frameNm := '__frame$' + MangleSuffix(nestedStart);
    { a forward goes, and leaves its place to the next }
    if isFwd then frameNm := frameNm + 'f' + MangleSuffix(descIdx);
    LiftFrameNext[descIdx] := capCount + 1;
    LiftFrameCap[descIdx] := capCount + 33;
    AllocArray(frameNm, tyPointer, 0, LiftFrameCap[descIdx] - 1);
  end
  else if LiftEsc[descIdx] then
  begin
    { the frame: Self's slot (a record's address), then each variable's address }
    frameNm := '__frame$' + MangleSuffix(nestedStart);
    AllocArray(frameNm, tyPointer, 0, capCount);
  end;
  LiftFrameNm[descIdx] := frameNm;
  LiftCapCount[descIdx] := capCount;
  { PXXDBG p.lift -- the lift descriptor as RECORDED, which is the half of
    bug-p-a-sibling-call-to-a-capturing-nested-function-gets-the-wrong-capture-actuals
    that no reduction reproduced. Prints the routine, whether it takes Self, and
    every captured name with its kind, so the DECLARED hidden parameter list can
    be compared against the actuals a sibling call passes. }
  if PxxDbgWants('p.lift', '*') then
  begin
    Write('PXXDBG p.lift ', mangled, ' self=', needSelf, ' caps=', capCount, ' :');
    for k := 0 to capCount - 1 do
      Write(' ', capNm[k], '(', Ord(capTk[k]), ')');
    WriteLn;
  end;
  for k := 0 to capCount - 1 do
  begin
    LiftCapName[LiftCapTot]   := capNm[k];
    LiftCapTk[LiftCapTot]     := capTk[k];
    LiftCapRec[LiftCapTot]    := capRec[k];
    LiftCapArr[LiftCapTot]    := capArr[k];
    LiftCapDyn[LiftCapTot]    := capDyn[k];
    LiftCapFixedLen[LiftCapTot] := capFixedLen[k];
    LiftCapFixedLo[LiftCapTot]  := capFixedLo[k];
    LiftCapPtrTk[LiftCapTot]  := capPtrTk[k];
    LiftCapPtrRec[LiftCapTot] := capPtrRec[k];
    LiftCapPtrDepth[LiftCapTot]   := capPtrDepth[k];
    LiftCapPtrBaseTk[LiftCapTot]  := capPtrBaseTk[k];
    LiftCapPtrBaseRec[LiftCapTot] := capPtrBaseRec[k];
    LiftCapPtrArr[LiftCapTot] := capPtrArr[k];
    LiftCapIsSub[LiftCapTot] := capIsSub[k]; LiftCapSubLo[LiftCapTot] := capSubLo[k]; LiftCapSubHi[LiftCapTot] := capSubHi[k];
    LiftCapPtrLink[LiftCapTot] := capPtrLink[k];
    LiftCapNDims[LiftCapTot] := capNDims[k];
    for capD := 0 to capNDims[k] - 1 do
    begin
      LiftCapDimLo[LiftCapTot * MAX_ARR_DIMS + capD] := capDimLo[k * MAX_ARR_DIMS + capD];
      LiftCapDimSpan[LiftCapTot * MAX_ARR_DIMS + capD] := capDimSpan[k * MAX_ARR_DIMS + capD];
    end;
    LiftCapProcSig[LiftCapTot]:= capProcSig[k];
    SaveCapShape(capSym[k], LiftCapTot);
    Inc(LiftCapTot);
  end;
  Inc(LiftCount);

  { Build the comma-separated actual list `Self, cap0, cap1, ...` (no outer
    parens) for external call sites (enclosing body / sibling routines,
    below). A self-recursive call site needs the same captured-var actuals
    but CANNOT use the literal `Self` -- that identifier isn't in scope
    inside the now-lifted, top-level routine body; the routine's own hidden
    parameter is named `__nestself` instead, and a captured variable's is
    capNm, which differs from the actual capActNm for the enclosing Result
    and for a `k$up` capture. `coreSelf` mirrors `core` with that
    one substitution, built alongside it so both are ready before the
    needSelf block runs. Moved earlier than the original single use site so
    both this and the self-splice below can share them. }
  selfOff := NestStrOff('Self');
  nestSelfOff := NestStrOff('__nestself'); nestSelfLen := 10;
  for k := 0 to capCount - 1 do
    capActOff[k] := NestStrOff(capActNm[k]);
  coreCount := 0; emitted := 0;
  if needSelf then
  begin
    core[coreCount].Kind := tkIdent; core[coreCount].IVal := 0; core[coreCount].Line := 0;
    core[coreCount].SOffset := selfOff; core[coreCount].SLen := 4; Inc(coreCount); Inc(emitted);
  end;
  for k := 0 to capCount - 1 do
  begin
    if emitted > 0 then
    begin
      core[coreCount].Kind := tkComma; core[coreCount].IVal := 0; core[coreCount].Line := 0;
      core[coreCount].SOffset := 0; core[coreCount].SLen := 0; Inc(coreCount);
    end;
    core[coreCount].Kind := tkIdent; core[coreCount].IVal := 0; core[coreCount].Line := 0;
    core[coreCount].SOffset := capActOff[k]; core[coreCount].SLen := Length(capActNm[k]); Inc(coreCount); Inc(emitted);
  end;
  nact := emitted;
  if LiftEsc[descIdx] then
  begin
    { @frame[0]; inside the routine itself the pointer it was given }
    coreCount := 0;
    NestTok(core, coreCount, tkAt, '', 0, 0);
    NestTok(core, coreCount, tkIdent, frameNm, 0, 0);
    NestTok(core, coreCount, tkLBrack, '', 0, 0);
    NestTok(core, coreCount, tkInteger, '', 0, 0);
    NestTok(core, coreCount, tkRBrack, '', 0, 0);
    nact := 1;
  end;

  coreSelfCount := 0; emitted := 0;
  if LiftEsc[descIdx] then NestTok(coreSelf, coreSelfCount, tkIdent, '__up', 0, 0)
  else
  if needSelf then
  begin
    coreSelf[coreSelfCount].Kind := tkIdent; coreSelf[coreSelfCount].IVal := 0; coreSelf[coreSelfCount].Line := 0;
    coreSelf[coreSelfCount].SOffset := nestSelfOff; coreSelf[coreSelfCount].SLen := nestSelfLen; Inc(coreSelfCount); Inc(emitted);
  end;
  if not LiftEsc[descIdx] then
  for k := 0 to capCount - 1 do
  begin
    if emitted > 0 then
    begin
      coreSelf[coreSelfCount].Kind := tkComma; coreSelf[coreSelfCount].IVal := 0; coreSelf[coreSelfCount].Line := 0;
      coreSelf[coreSelfCount].SOffset := 0; coreSelf[coreSelfCount].SLen := 0; Inc(coreSelfCount);
    end;
    coreSelf[coreSelfCount].Kind := tkIdent; coreSelf[coreSelfCount].IVal := 0; coreSelf[coreSelfCount].Line := 0;
    coreSelf[coreSelfCount].SOffset := NestStrOff(capNm[k]); coreSelf[coreSelfCount].SLen := Length(capNm[k]); Inc(coreSelfCount); Inc(emitted);
  end;

  { Body rewrites for Self capture: rename explicit `Self`, prefix `__nestself .`
    on each implicit field/method ref. Captured locals need no body rewrite — the
    injected by-ref param shares their name. }
  if needSelf then
  begin
    nsOff := NestStrOff('__nestself'); nsLen := 10;
    for k := 0 to selfCnt - 1 do
    begin
      Tokens[selfPos[k]].SOffset := nsOff;
      Tokens[selfPos[k]].SLen := nsLen;
    end;
    for k := fieldCnt - 1 downto 0 do
    begin
      ins[0].Kind := tkIdent; ins[0].IVal := 0; ins[0].Line := Tokens[fieldPos[k]].Line;
      ins[0].SOffset := nsOff; ins[0].SLen := nsLen;
      ins[1].Kind := tkDot; ins[1].IVal := NEST_SELF_DOT; ins[1].Line := Tokens[fieldPos[k]].Line;
      ins[1].SOffset := 0; ins[1].SLen := 0;
      InsertTokens(fieldPos[k], ins, 2);
    end;
    NestScanSpans(nestedStart, hdrEnd, bodyBegin, finalCur);   { field prefixes shifted positions }
  end;

  { Body refs to the own name (result-var write, or a self-recursive call):
    rename to the mangled name; a genuine recursive CALL (not a result-var
    write, detected by NOT being followed by `:=`) also needs the same extra
    actuals (Self/captures) spliced in when this routine captures anything
    (nact > 0) -- the lifted routine's own by-ref capture params share the
    captured var's original name, so re-passing e.g. `acc` from inside a
    recursive call correctly forwards the same by-ref binding transitively.
    Without this, a capturing routine's self-call kept the OLD (pre-lift)
    arity, one hidden arg short (bug-nested-proc-sibling-call-unresolved
    symptom 2).

    namePos[] positions were captured during the free-variable scan, in the
    SAME pass as fieldPos[] -- and the needSelf block above may have already
    inserted 2 tokens at each fieldPos[] location. Any namePos[k] whose
    ORIGINAL position was past a given fieldPos[] entry has silently shifted
    by +2 for it (insertions preserve relative order, so the total shift for
    a stationary point is exactly 2 * count(fieldPos[j] < namePos[k]),
    independent of processing order). Correct for that, then splice in
    descending corrected-position order (mirroring fieldPos[]'s own pattern)
    so each insertion doesn't invalidate a not-yet-processed lower position. }
  for k := 0 to nameCnt - 1 do
  begin
    shift := 0;
    for j := 0 to fieldCnt - 1 do
      if fieldPos[j] < namePos[k] then Inc(shift, 2);
    namePos[k] := namePos[k] + shift;
  end;
  for k := 1 to nameCnt - 1 do
  begin
    tmpPos := namePos[k]; j := k - 1;
    while (j >= 0) and (namePos[j] < tmpPos) do
    begin
      namePos[j + 1] := namePos[j]; Dec(j);
    end;
    namePos[j + 1] := tmpPos;
  end;
  for k := 0 to nameCnt - 1 do
  begin
    Tokens[namePos[k]].SOffset := mOff;
    Tokens[namePos[k]].SLen := mLen;
    Tokens[namePos[k]].Kind := tkIdent;   { see the header rename above }
    { A BARE OWN NAME HAS THREE READINGS, NOT TWO, AND THIS SITE HAD TWO.
      `not followed by :=` was read as "therefore a recursive call", so the
      third reading -- a bare own-name VALUE READ, which in objfpc/default is
      the result var (`if F >= 0`, `q := F`, `F.Row`, `F[i]`) -- took the call
      arm and had the captures spliced onto it. The routine's OWN parameters
      are absent at a bare read by construction, so what came out was
      `F$21(Top)` against `F$21(Top; out R)`:

        no overload of F$21 matches these arguments
          argument types: (Integer)
          candidates:  F$21(Integer, record)

      and the accused name is the one the programmer never wrote. THE LOUD
      FACE IS THE LUCKY ONE. When the nested function is PARAMLESS the spliced
      call is well-formed -- `F(Top)` matches `F(Top)` exactly -- so it
      compiles clean and recurses forever; measured 2026-09-06, a 10-line
      program where fpc prints 6 and we segfault with no diagnostic at all.
      Arity is what made the other face visible, and arity is an accident of
      the repro.

      Only a FUNCTION has the third reading. For a nested PROCEDURE a bare own
      name is unambiguously a recursive call (`P;`), and in {$mode delphi} a
      bare own-name read is a reference to the routine rather than to the
      result -- pasparser_expr.inc's own-name branch is guarded `not
      DelphiMode` for exactly that reason and this guard mirrors it. Both keep
      the splice.

      What this narrows: inside a CAPTURING nested function, statement-position
      `F;` no longer self-recurses -- write `F()`. That is not a new rule, it is
      the existing one reaching here: the paramless flip (bug-bare-function-
      name-call-vs-resultvar) already made `F()` the spelling for self-
      recursion everywhere else, and a nested routine was silently exempt.
      fpc refuses that spelling outright (`Illegal expression`, measured), so
      no fpc-compatible source is losing anything.
      bug-p-a-nested-functions-bare-own-name-read-is-compiled-as-a-recursive-call }
    if (nact > 0) and (Tokens[namePos[k] + 1].Kind <> tkAssign) and
       ((Tokens[namePos[k] + 1].Kind = tkLParen) or
        (Tokens[nestedStart].Kind <> tkFunction) or DelphiMode) then
    begin
      if Tokens[namePos[k] + 1].Kind = tkLParen then
      begin
        depth := 0; rp := namePos[k] + 1;
        while rp < TokCount do
        begin
          if Tokens[rp].Kind = tkLParen then Inc(depth)
          else if Tokens[rp].Kind = tkRParen then begin Dec(depth); if depth = 0 then Break; end;
          Inc(rp);
        end;
        { HEAD, not tail: the lifted routine carries its captures as its FIRST
          parameters, so an omitted DEFAULT still falls on the tail where the
          ordinary default filling puts it. rp is still computed because the
          empty-list test below reads the token after '('. }
        ins2Count := 0;
        for j := 0 to coreSelfCount - 1 do begin ins2[ins2Count] := coreSelf[j]; ins2[ins2Count].Line := Tokens[namePos[k]].Line; Inc(ins2Count); end;
        NestShadowedActuals(nestedStart + 1, namePos[k], ins2Count, 's' + MangleSuffix(nestedStart), ins2);
        if Tokens[namePos[k] + 2].Kind <> tkRParen then
        begin
          ins2[ins2Count].Kind := tkComma; ins2[ins2Count].IVal := 0; ins2[ins2Count].Line := Tokens[namePos[k]].Line; ins2[ins2Count].SOffset := 0; ins2[ins2Count].SLen := 0;
          Inc(ins2Count);
        end;
        if rp >= TokCount then Error('nested routine: unterminated call argument list');
        InsertTokens(namePos[k] + 2, ins2, ins2Count);
      end
      else
      begin
        { bare self-call `name;` -> `name( __nestself, ... )` }
        ins2[0].Kind := tkLParen; ins2[0].IVal := 0; ins2[0].Line := Tokens[namePos[k]].Line; ins2[0].SOffset := 0; ins2[0].SLen := 0;
        ins2Count := 1;
        for j := 0 to coreSelfCount - 1 do begin ins2[ins2Count] := coreSelf[j]; ins2[ins2Count].Line := Tokens[namePos[k]].Line; Inc(ins2Count); end;
        NestShadowedActuals(nestedStart + 1, namePos[k], ins2Count, 's' + MangleSuffix(nestedStart), ins2);
        ins2[ins2Count].Kind := tkRParen; ins2[ins2Count].IVal := 0; ins2[ins2Count].Line := Tokens[namePos[k]].Line; ins2[ins2Count].SOffset := 0; ins2[ins2Count].SLen := 0; Inc(ins2Count);
        InsertTokens(namePos[k] + 1, ins2, ins2Count);
      end;
    end;
  end;
  if (nact > 0) and (nameCnt > 0) then
    NestScanSpans(nestedStart, hdrEnd, bodyBegin, finalCur);   { self-call splices may have shifted positions }

  i := finalCur; parentBegin := -1;
  if grp < 0 then
  while i < TokCount do
  begin
    if NestIsRoutineDecl(i) then i := NestRoutineEndAt(i)
    else if Tokens[i].Kind = tkBegin then begin parentBegin := i; Break; end
    else Inc(i);
  end;
  if parentBegin >= 0 then
  begin
    depth := 1; i := parentBegin + 1;
    while (i < TokCount) and (depth > 0) do
    begin
      if (Tokens[i].Kind = tkBegin) or (Tokens[i].Kind = tkCase) or
         (Tokens[i].Kind = tkTry) or (Tokens[i].Kind = tkAsm) then Inc(depth)
      else if Tokens[i].Kind = tkEnd then Dec(depth);
      Inc(i);
    end;
    parentEnd := i;
    { Lower bound is finalCur (not parentBegin): also rewrite call sites inside
      not-yet-lifted SIBLING nested routines declared between this routine and
      the enclosing 'begin' (skipped above only to locate parentBegin, not to
      exempt them) -- otherwise a sibling calling this routine (e.g. `b` calling
      `a`, both nested in the same `outer`) keeps the unmangled name and fails
      to resolve once this routine's own declaration is rewritten to `forward`
      (bug-nested-proc-sibling-call-unresolved). }
    { …but a sibling that declares a param/local/const of this routine's name
      means ITS OWN declaration by that name, not this routine. Renaming there
      produced `var Helper$357: Integer` — a parse error naming a routine the
      program never wrote. Collect those spans first (walking token by token
      also reaches routines nested inside a sibling), then skip them below. Same
      rule as the own-name test in the free-variable scan, at the one site that
      rewrites OTHER routines' bodies.
      bug-p-a-const-named-like-its-nested-routine-binds-the-routine }
    skipCount := 0;
    i := finalCur;
    while i < parentEnd do
    begin
      if NestIsRoutineDecl(i) and NestRoutineDeclares(i, nestedName) then
      begin
        j := NestRoutineEndAt(i);
        if skipCount < MAX_NEST_SKIPS then
        begin skipLo[skipCount] := i; skipHi[skipCount] := j; Inc(skipCount); end;
        i := j;                { anything nested inside it is shadowed too }
      end
      else
        Inc(i);
    end;

    for i := parentEnd - 1 downto finalCur do
    begin
      skipped := False;
      for sk := 0 to skipCount - 1 do
        if (i >= skipLo[sk]) and (i < skipHi[sk]) then begin skipped := True; Break; end;
      { IsMemberNameKind, not tkIdent: a nested routine may be NAMED Read /
        Write / Readln / Writeln, and the call to it in the parent's body then
        carries that intrinsic kind. The CaseEqual against nestedName is what
        keeps this narrow -- a console `Writeln` in the parent is only touched
        when the nested routine is itself called Writeln, which is exactly when
        FPC says the name means the routine. }
      if (not skipped) and IsMemberNameKind(Tokens[i].Kind) and
         CaseEqual(GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen), nestedName) and
         ((i = 0) or (Tokens[i-1].Kind <> tkDot)) then
      begin
        Tokens[i].SOffset := mOff; Tokens[i].SLen := mLen;   { rename call -> mangled }
        Tokens[i].Kind := tkIdent;                           { see the header rename above }
        { an overload's own header, and its result variable }
        if (nact > 0) and not (LiftIsGroup[descIdx] and
           ((Tokens[i-1].Kind = tkProcedure) or (Tokens[i-1].Kind = tkFunction) or
            NestNamesOwnResult(finalCur, i, mangled))) then
        begin
          if Tokens[i+1].Kind = tkLParen then
          begin
            depth := 0; rp := i + 1;
            while rp < TokCount do
            begin
              if Tokens[rp].Kind = tkLParen then Inc(depth)
              else if Tokens[rp].Kind = tkRParen then begin Dec(depth); if depth = 0 then Break; end;
              Inc(rp);
            end;
            { HEAD, not tail -- see the twin splice above. }
            ins2Count := 0;
            for k := 0 to coreCount - 1 do begin ins2[ins2Count] := core[k]; ins2[ins2Count].Line := Tokens[i].Line; Inc(ins2Count); end;
            NestShadowedActuals(finalCur, i, ins2Count, MangleSuffix(CurProc), ins2);
            if Tokens[i+2].Kind <> tkRParen then   { non-empty arg list: append a comma }
            begin
              ins2[ins2Count].Kind := tkComma; ins2[ins2Count].IVal := 0; ins2[ins2Count].Line := Tokens[i].Line; ins2[ins2Count].SOffset := 0; ins2[ins2Count].SLen := 0;
              Inc(ins2Count);
            end;
            if rp >= TokCount then Error('nested routine: unterminated call argument list');
            InsertTokens(i + 2, ins2, ins2Count);
          end
          else
          begin
            { bare call `name;` -> `name( Self, ... )` }
            ins2[0].Kind := tkLParen; ins2[0].IVal := 0; ins2[0].Line := Tokens[i].Line; ins2[0].SOffset := 0; ins2[0].SLen := 0;
            ins2Count := 1;
            for k := 0 to coreCount - 1 do begin ins2[ins2Count] := core[k]; ins2[ins2Count].Line := Tokens[i].Line; Inc(ins2Count); end;
            NestShadowedActuals(finalCur, i, ins2Count, MangleSuffix(CurProc), ins2);
            ins2[ins2Count].Kind := tkRParen; ins2[ins2Count].IVal := 0; ins2[ins2Count].Line := Tokens[i].Line; ins2[ins2Count].SOffset := 0; ins2[ins2Count].SLen := 0; Inc(ins2Count);
            InsertTokens(i + 1, ins2, ins2Count);
          end;
        end;
      end;
    end;
  end;

  if isFwd then
  begin
    RemoveTokens(nestedStart, finalCur - nestedStart);
    TokPos := nestedStart;
    Next;
    Exit;
  end;
  if LiftEsc[descIdx] then
  begin
    { the parent fills the frame first thing }
    i := NestParentEnd(finalCur, parentBegin);
    if parentBegin >= 0 then
    begin
      frmCnt := 0;
      for k := -1 to capCount - 1 do
        if (k >= 0) or needSelf then
        begin
          j := Tokens[parentBegin].Line;
          NestTok(frm, frmCnt, tkIdent, frameNm, 0, j);
          NestTok(frm, frmCnt, tkLBrack, '', 0, j);
          NestTok(frm, frmCnt, tkInteger, '', LiftFrameBase[descIdx] + k + 1, j);
          NestTok(frm, frmCnt, tkRBrack, '', 0, j);
          NestTok(frm, frmCnt, tkAssign, '', 0, j);
          NestTok(frm, frmCnt, tkAt, '', 0, j);
          if k < 0 then NestTok(frm, frmCnt, tkIdent, 'Self', 0, j)
          else NestTok(frm, frmCnt, tkIdent, capActNm[k], 0, j);
          NestTok(frm, frmCnt, tkSemicolon, '', 0, j);
        end;
      if frmCnt > 0 then InsertTokens(parentBegin + 1, frm, frmCnt);
    end;
  end;

  { Stash the (possibly rewritten) full routine [nestedStart, finalCur) for
    top-level re-parse. Token SOffsets index TokChars (never shifted). Record this
    routine's start offset within the buffer so the flush emits one DeclItem span
    per routine (a body may stash several back to back). }
  if PendNestCount + (finalCur - nestedStart) >= MAX_NESTED_TOKENS then
    Error('nested routine token buffer overflow');
  if PendNestRtnCount >= MAX_LIFTS then Error('too many nested routines in one body');
  PendNestRtnStart[PendNestRtnCount] := PendNestCount;
  { …and the scope the header was WRITTEN in, which the re-parse cannot recover
    from the tokens. See PendNestRtnParent. }
  PendNestRtnParent[PendNestRtnCount] := CurProc;
  PendNestRtnCi[PendNestRtnCount] := MethImplOwnerCi;
  PendNestRtnSrcId[PendNestRtnCount] := PasSrcIdOfTok(nestedStart);
  PendNestRtnDbgFile[PendNestRtnCount] := DbgFileOfTok(nestedStart);
  Inc(PendNestRtnCount);
  for i := nestedStart to finalCur - 1 do
  begin
    PendNestTok[PendNestCount] := Tokens[i];
    { …and the thirteen channels beside it. The TRawToken alone was carried, so
      the appended copy inherited whatever sat at the destination indices: the
      wrong source spelling for every later diagnostic, and the wrong {$R+}/{$Q+}
      state for the body itself. See StashTokParallel. }
    StashTokParallel(PendNestCount, i);
    Inc(PendNestCount);
  end;

  { Rewrite the in-place copy to `<header>; forward;` by replacing the body range
    (hdrEnd+1 .. finalCur-1) with the two tokens `forward ;`. }
  Tokens[hdrEnd + 1].Kind := tkForward;
  Tokens[hdrEnd + 1].IVal := 0; Tokens[hdrEnd + 1].Line := Tokens[nestedStart].Line;
  Tokens[hdrEnd + 1].SOffset := 0; Tokens[hdrEnd + 1].SLen := 0;
  Tokens[hdrEnd + 2].Kind := tkSemicolon;
  Tokens[hdrEnd + 2].IVal := 0; Tokens[hdrEnd + 2].Line := Tokens[nestedStart].Line;
  Tokens[hdrEnd + 2].SOffset := 0; Tokens[hdrEnd + 2].SLen := 0;
  { …and the two synthesized tokens own no source range. Their TRawToken spans
    are cleared above; the PARALLEL channels at those indices still held the
    body tokens they displaced, which is the same defect one array over. }
  TokSrcOff[hdrEnd + 1] := 0; TokSrcLen[hdrEnd + 1] := 0;
  TokSrcOff[hdrEnd + 2] := 0; TokSrcLen[hdrEnd + 2] := 0;
  remCount := finalCur - (hdrEnd + 3);
  if remCount > 0 then
  begin
    { THE THIRTEEN PARALLEL ARRAYS MOVE WITH Tokens[], and this loop moved only
      Tokens[]. It is a hand-written remove rather than a RemoveTokens call --
      which is where ShiftTokParallel would have come from for free -- so every
      token after a lifted nested routine read its SPELLING from the slot the
      deleted body used to occupy. That is why a later syntax error in the file
      named a token remCount positions early and drew its `near:` window there:
      `if q 2 then` was reported as `expected 'then' before 'q'` over a window
      from a routine three declarations up.
      Called before the move with the OLD TokCount in place, which is
      ShiftTokParallel's stated contract.
      bug-p-after-a-nested-routine-is-lifted-a-later-syntax-error-names-the-wrong-token }
    ShiftTokParallel(hdrEnd + 3, -remCount);
    for i := finalCur to TokCount - 1 do
      Tokens[i - remCount] := Tokens[i];
    TokCount := TokCount - remCount;
    { The removed inner body shifts every later token down by remCount — keep the
      body pass's still-pending DeclItem spans and body-begin marker in sync…
      …and the token->file map, which is the same invariant and was missed here:
      every source boundary above the edit went on naming the file for tokens
      that had moved out from under it, so a later diagnostic reported the right
      LINE in the wrong FILE.
      bug-a-a-diagnostic-in-a-used-unit-names-the-wrong-source-file }
    AdjustPass2Spans(finalCur, -remCount);
    AdjustSrcRanges(finalCur, -remCount);
  end;

  { CurTok is still the 'procedure'/'function' token; parse the forward decl now
    (registers the signature, then Exits without emitting a body). }
  ParseSubroutine;
end;

{ Re-inject any nested routines stashed during this routine's body so they parse
  as top-level siblings that complete the forward decls left in place by
  ParseNestedRoutine. APPENDED at end-of-stream (not spliced mid-stream): the
  body pass replays fixed DeclItem spans, so a mid-stream insert would shift the
  remaining spans + the body-begin marker out from under it. Each stashed routine
  becomes its own DeclItem span; the body-pass driver loops `while i < DeclItemCount`
  so these appended items are parsed in turn (and may themselves append deeper
  nested routines). Outside the body pass (single-pass legacy path) the same append
  works: the driver there also consumes trailing DeclItems. }
procedure FlushPendingNestedProcs;
var appendStart, i, r, rtnStart, rtnEnd: Integer;
begin
  if PendNestCount = 0 then Exit;
  appendStart := TokCount;
  for i := 0 to PendNestCount - 1 do
  begin
    EnsureTokCapacity(TokCount + 1);
    Tokens[TokCount] := PendNestTok[i];
    UnstashTokParallel(TokCount, i);   { the thirteen channels; see StashTokParallel }
    Inc(TokCount); EnsureTokCapacity(TokCount+1);
  end;
  { One DeclItem span per stashed routine (boundaries recorded at stash time), so
    the body-pass driver parses each as its own sibling. }
  for r := 0 to PendNestRtnCount - 1 do
  begin
    if DeclItemCount >= MAX_DECL_ITEMS then Error('too many declarations (nested routine flush)');
    rtnStart := appendStart + PendNestRtnStart[r];
    if r + 1 < PendNestRtnCount then
      rtnEnd := appendStart + PendNestRtnStart[r + 1]
    else
      rtnEnd := TokCount;
    DeclItemStart[DeclItemCount] := rtnStart;
    DeclItemEnd[DeclItemCount]   := rtnEnd;
    DeclItemOwnerProc[DeclItemCount] := PendNestRtnParent[r];
    DeclItemOwnerCi[DeclItemCount] := PendNestRtnCi[r];
    DeclItemProc[DeclItemCount] := -1;
    Inc(DeclItemCount);
    { the routine's own file, not whichever file was lexed last (see
      PendNestRtnSrcId) }
    if PendNestRtnSrcId[r] >= 0 then
      PasMarkTokFile(rtnStart, KeyStrs[PendNestRtnSrcId[r]]);
    DbgMarkTokFile(rtnStart, PendNestRtnDbgFile[r]);
  end;
  PendNestCount := 0;
  PendNestRtnCount := 0;
end;

{ `label a, b;` — a declaration section like var/const/type, and reachable from
  two places (a program/unit's decl block and a routine's). It was written out
  twice; the routine copy sat AFTER the var/const/type loop, so the canonical
  ISO order (label first) parsed the labels and then met `var` where the caller
  expected `begin`. One body, called from both.
  bug-a-a-label-section-must-come-last-in-a-routine }
procedure ParseLabelSection;
{ `label a, b;` and `label 1, 2;` alike. NUMERIC labels are the traditional
  Pascal spelling and were refused outright -- the loop below only accepted
  tkIdent, so `label 1;` died with "Expected: begin". LabelSpanOfTok gives a
  numeric token the same kind of span an identifier already has. }
begin
  Next;                             { 'label' }
  while (CurTok.Kind = tkIdent) or (CurTok.Kind = tkInteger) do
  begin
    if GotoLabelCount >= MAX_GOTO_LABELS then Error('too many labels');
    LabelSpanOfTok(TokPos-1, GotoLabelNOff[GotoLabelCount], GotoLabelNLen[GotoLabelCount]);
    GotoLabelCodePos[GotoLabelCount] := -1;
    Inc(GotoLabelCount);
    Next;
    if not Eat(tkComma) then Break;
  end;
  Eat(tkSemicolon);
end;
