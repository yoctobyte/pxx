{ ===== pasparser_class.inc — Pascal frontend: class/record member support ====

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: what a class or advanced-record BODY needs — the soft keywords that
  open a member or visibility section, visibility enforcement for fields and
  methods, class variables, class constants and their mangling, nested types,
  and registering the class-like type itself.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

function IsClassMemberStartWord(const s: AnsiString): Boolean;
{ Soft keywords that open a class member or visibility section but lex as plain
  identifiers (they are not reserved words). A name list inside a class body must
  stop here instead of eating the word as another name. }
begin
  Result := CaseEqual(s, 'private') or CaseEqual(s, 'protected') or
            CaseEqual(s, 'public') or CaseEqual(s, 'published') or
            CaseEqual(s, 'constructor') or CaseEqual(s, 'destructor');
end;

{ The class/record that DECLARES the field at UFld index fIdx (its window
  contains fIdx). -1 if none — the caller then skips the visibility check. }
function FieldDeclClass(fIdx: Integer): Integer;
var c: Integer;
begin
  FieldDeclClass := -1;
  for c := 0 to UClsCount - 1 do
    if (fIdx >= UClsFBase[c]) and (fIdx < UClsFBase[c] + UClsFCount[c]) then
      begin FieldDeclClass := c; Exit; end;
end;

{ The class/record that DECLARES the method at UMth index mIdx. -1 if none. }
function MethDeclClass(mIdx: Integer): Integer;
var c: Integer;
begin
  MethDeclClass := -1;
  for c := 0 to UClsCount - 1 do
    if (mIdx >= UClsMBase[c]) and (mIdx < UClsMBase[c] + UClsMCount[c]) then
      begin MethDeclClass := c; Exit; end;
end;

{ Member-access control (feature member-visibility). No-op unless
  StrictVisibility (the PXX dialect is lax by default). Rejects an access to a
  member of visibility `vis` declared in class `declCi` from a context FPC would
  forbid. Context comes from globals: CurrentUnitIdx (accessing unit) and
  CurSelfClass (the class whose method is being compiled). FPC scoping:
  private/protected are UNIT-scoped (whole declaring unit sees them); the strict
  variants are TYPE-scoped (declaring class + — for strict protected — its
  descendants). A missing/unknown declCi fails OPEN (no rejection). }
function AccessorClass: Integer;
{ the class whose code is being compiled, -1 outside of one. A nested routine of
  a method is lifted out of its class and keeps the class's access.
  bug-p-a-nested-routine-of-a-method-may-not-name-protected-members }
var li: Integer;
begin
  AccessorClass := -1;
  if CurSelfClass >= REC_UCLASS_BASE then AccessorClass := CurSelfClass - REC_UCLASS_BASE
  else if CurMethClass >= REC_UCLASS_BASE then AccessorClass := CurMethClass - REC_UCLASS_BASE
  else if CurProc >= 0 then
  begin
    li := FindLiftDesc(Procs[CurProc].Name);
    if li >= 0 then AccessorClass := LiftOwnerCls[li];
  end;
end;

function UnitHasDescendant(declCi: Integer): Boolean;
{ `TMyAccess(x).Prot`: a class of this unit makes the protected members of its
  ancestors known here. The receiver's class is not at hand, so any will do }
var c: Integer;
begin
  UnitHasDescendant := True;
  for c := 0 to UClsCount - 1 do
    if (c <> declCi) and (UClsUnitIdx[c] = CurrentUnitIdx) and IsSubclassOf(c, declCi) then Exit;
  UnitHasDescendant := False;
end;

function MemberVisHere(declCi, vis: Integer): Boolean;
{ may the code being compiled name a member of class declCi with this section's
  visibility }
var accCi, homeD, homeA: Integer; sameUnit, inHier: Boolean;
begin
  MemberVisHere := True;
  if (declCi < 0) or (declCi >= UClsCount) or (vis = VIS_PUBLIC) then Exit;
  accCi := AccessorClass;
  sameUnit := (CurrentUnitIdx = UClsUnitIdx[declCi]);
  inHier := (accCi = declCi) or ((accCi >= 0) and IsSubclassOf(accCi, declCi));
  if not sameUnit then
  begin
    { generic code belongs to the unit of its template, wherever it is specialized
      bug-p-strict-visibility-refuses-a-generic-units-own-members }
    homeD := ClassHomeUnit(declCi);
    homeA := CurrentUnitIdx;
    if accCi >= 0 then homeA := ClassHomeUnit(accCi);
    sameUnit := homeA = homeD;
  end;
  case vis of
    VIS_PRIVATE: MemberVisHere := sameUnit or (accCi = declCi);
    VIS_PROTECTED: MemberVisHere := sameUnit or inHier or UnitHasDescendant(declCi);
    VIS_STRICT_PRIVATE: MemberVisHere := accCi = declCi;
    VIS_STRICT_PROTECTED: MemberVisHere := inHier;
  end;
end;

function WithHasClassOperand: Boolean;
var w, ci: Integer;
begin
  WithHasClassOperand := True;
  for w := WithStackDepth - 1 downto 0 do
  begin
    ci := ResolveNodeRec(WithStack[w]) - REC_UCLASS_BASE;
    if (ci >= 0) and (ci < UClsCount) and not (UClsIsRecord[ci] or UClsIsInterface[ci]) then Exit;
  end;
  WithHasClassOperand := False;
end;

function WithMemberHidden(ci: Integer; const nm: AnsiString): Boolean;
{ class ci has a member `nm` that this place may not see: a `with` on it passes
  such a name on to the scope outside, as FPC does. `with r do OnNull := @NullV`
  took r's own protected NullV.
  bug-p-a-with-binds-a-private-member-of-its-operand }
var m, d: Integer; hid: Boolean;
begin
  WithMemberHidden := False;
  if (ci < 0) or not PasSourceNow then Exit;
  if ClassHelperRecFor(REC_UCLASS_BASE + ci, nm) <> REC_UCLASS_BASE + ci then Exit;
  { one that may be seen, of any kind, is enough }
  hid := False;
  m := FindUField(ci, nm);
  if m >= 0 then begin hid := not MemberVisHere(FieldDeclClass(m), UFldVis[m]); if not hid then Exit; end;
  m := FindUProp(ci, nm);
  if m >= 0 then
  begin
    d := ci;
    while (d >= 0) and ((m < UClsPBase[d]) or (m >= UClsPBase[d] + UClsPCount[d])) do d := UClsParent[d];
    hid := not MemberVisHere(d, UPropVis[m]);
    if not hid then Exit;
  end;
  m := FindUMeth(ci, nm);
  if m >= 0 then hid := not MemberVisHere(MethDeclClass(m), UMthVis[m]);
  WithMemberHidden := hid;
end;

function ClassBodyTakesName(const nm: AnsiString): Boolean;
{ In a CLASS method (no CurSelfClass) a bare `nm` is a class method or class
  variable of its class, and so not a unit's routine of the name.
  bug-p-a-class-methods-class-variable-loses-to-a-routine }
var ci, m: Integer;
begin
  Result := False;
  if (not PasSourceNow) or (CurProc < 0) or (CurSelfClass >= REC_UCLASS_BASE) or
     (CurMethClass < REC_UCLASS_BASE) then Exit;
  ci := BareClassMethCi(nm);
  if ci < 0 then Exit;
  m := FindUMeth(ci, nm);
  Result := ((m >= 0) and UMthIsStatic[m]) or (FindClassVar(ci, nm) >= 0);
  if Result then Result := not WithMemberHidden(ci, nm);
end;

procedure EnforceMemberVis(declCi, vis: Integer; const memberName: AnsiString);
var vn: AnsiString;
begin
  if not StrictVisibility then Exit;
  if MemberVisHere(declCi, vis) then Exit;
  if vis = VIS_PRIVATE then vn := 'private'
  else if vis = VIS_PROTECTED then vn := 'protected'
  else if vis = VIS_STRICT_PRIVATE then vn := 'strict private'
  else vn := 'strict protected';
  Error('cannot access ' + vn + ' member "' + memberName + '" of ' +
        GetTokenStrFromRaw(UClsNOff[declCi], UClsNLen[declCi]) +
        ' from here (--strict-visibility)');
end;

{ Enforce access control for a field `fieldName` of class/record `recId` at a
  genuine access site. No-op unless StrictVisibility (so the lax default runs no
  FindUField and stays byte-identical). }
procedure EnforceFieldVis(recId: Integer; const fieldName: AnsiString);
var fi: Integer;
begin
  if not StrictVisibility then Exit;
  if recId < REC_UCLASS_BASE then Exit;
  fi := FindUField(recId - REC_UCLASS_BASE, fieldName);
  if fi >= 0 then EnforceMemberVis(FieldDeclClass(fi), UFldVis[fi], fieldName);
end;

{ Enforce access control for a METHOD call at a committed dispatch site (the
  resolved UMth index). No-op unless StrictVisibility. Call it only where the
  method call is actually being built, never on a speculative probe — a probe
  that would fall through to another meaning must not error. }
procedure EnforceMethVis(mIdx: Integer; const methName: AnsiString);
begin
  if not StrictVisibility then Exit;
  if mIdx < 0 then Exit;
  EnforceMemberVis(MethDeclClass(mIdx), UMthVis[mIdx], methName);
end;

function NextInClassChain(var ci: Integer; cur: Integer): Integer;
{ Up the parents; a class or record HELPER goes on in the type it extends, whose
  constants and class vars its methods name without a qualifier. ci, the start
  of the walk, is spent by that hop. }
begin
  Result := UClsParent[cur];
  if (Result >= 0) or (ci < 0) then Exit;
  if ((UClsHelperTk[ci] = Ord(tyClass)) or (UClsHelperTk[ci] = Ord(tyRecord))) and
     (UClsHelperRec[ci] >= REC_UCLASS_BASE) then
    Result := UClsHelperRec[ci] - REC_UCLASS_BASE;
  ci := -1;
end;

function FindClassVar(ci: Integer; const name: AnsiString): Integer;
{ Class-variable lookup by (class ci, name), walking up the parent chain so a
  subclass sees an inherited `class var`. Returns the backing global var sym idx,
  or -1. }
var i, cur, ci0: Integer; lo: AnsiString;
begin
  Result := -1;
  lo := ULower(name);
  cur := ci; ci0 := ci;
  while cur >= 0 do
  begin
    for i := 0 to ClassVarCount - 1 do
      if (ClassVarCi[i] = cur) and
         UMemberNameMatch(ClassVarNOff[i], ClassVarNLen[i], cur, name, lo) then
      begin if not NearerMember(ci0, cur, 4, name) then Result := ClassVarSym[i]; Exit; end;
    cur := NextInClassChain(ci, cur);
  end;
end;

function ClassVarVisibleHere(ci: Integer; const name: AnsiString): Boolean;
{ does `name` reach a class var of ci (or an ancestor) from this code }
var i, sym: Integer;
begin
  ClassVarVisibleHere := False;
  sym := FindClassVar(ci, name);
  if sym < 0 then Exit;
  for i := 0 to ClassVarCount - 1 do
    if ClassVarSym[i] = sym then
    begin
      ClassVarVisibleHere := MemberVisHere(ClassVarCi[i], ClassVarVis[i]);
      Exit;
    end;
end;

function OwnFieldBeatsSym(idx: Integer; const nm: AnsiString): Integer; forward;

function NamedSym(const name: AnsiString): Integer;
{ FindSym for a name the PROGRAM wrote: -1 where a member of the enclosing class
  hides the symbol. bug-p-a-global-hides-a-property-method-or-class-var }
begin
  NamedSym := OwnFieldBeatsSym(FindSym(name), name);
end;

function FindVarSym(const name: AnsiString): Integer;
{ FindSym, plus the bare `class var` a method body may name without a qualifier.

  FindSym only knows plain scoped symbols. A class var is reachable inside its own
  class's methods through the ClassVar registry, and ParseLValueAST does that lookup
  when it parses an lvalue — so an *expression* naming a class var has always worked.
  What did not work is the intrinsics that resolve their OPERAND themselves with a raw
  FindSym before handing it to ParseLValueAST: they saw -1 and silently took whatever
  their no-symbol arm was. For SetLength that arm classifies the target as a STRING, so
  `SetLength(G, n)` on a dynamic-array class var wrote a string header over the array
  handle and the next read segfaulted. For SizeOf it was the honest
  `SizeOf: unknown type or variable`.

  One lookup, one answer: an intrinsic that wants "the symbol this name denotes here"
  calls THIS, not FindSym. Roughly forty other operand lookups in this file still call
  FindSym directly; each is a one-word change when its own ticket arrives — do not
  grow a second class-var branch beside one
  (devdocs/dev/normalise-dont-special-case.md). }
begin
  Result := NamedSym(name);
  if (Result < 0) and (CurMethClass >= REC_UCLASS_BASE) and (CurProc >= 0) then
    Result := FindClassVar(CurMethClass - REC_UCLASS_BASE, name);
end;

function ClassConstMangle(ownerCi: Integer; const nm: AnsiString): AnsiString;
{ The mangled backing key a class const lives under in the ordinary const tables
  (Syms skConst / StrConst / SetConst). Keyed by the OWNING class's NAME (unique
  per program) so an inherited const resolves to the ancestor that declared it,
  reconstructed identically from ClassConstCi at every access path. The '$cc$'
  prefix cannot occur in a user identifier, so it never collides with a global of
  the same bare name. }
begin
  ClassConstMangle := '$cc$' + GetTokenStrFromRaw(UClsNOff[ownerCi], UClsNLen[ownerCi]) + '.' + nm;
end;

function FindNestedType(ci: Integer; const nm: AnsiString): Integer;
{ A type declared inside class `ci`'s body, by its BARE name — walking own ->
  ancestors, the same order FindClassConst uses, because a nested type is
  inherited exactly as a class const is. -1 when this class chain declares none.
  bug-a-duplicate-class-name-check-is-scope-blind }
var i, c: Integer;
begin
  Result := -1;
  c := ci;
  while c >= 0 do
  begin
    for i := 0 to NestedTypeCount - 1 do
      if (NestedTypeOwner[i] = c) and CaseEqual(NestedTypeName[i], nm) then
      begin
        Result := NestedTypeCi[i];
        Exit;
      end;
    c := UClsParent[c];
  end;
end;

function NestedTypeInScope(const nm: AnsiString): Integer;
{ The class or record `nm` declared in a class body around this place: of the
  body being read, of the class whose method this is, and of the classes those
  are nested in, each with its ancestors. The innermost wins. -1: none.
  bug-p-a-nested-routine-of-a-method-binds-another-classs-nested-type }
var c, k: Integer;
begin
  Result := -1;
  if NestedTypeCount = 0 then Exit;
  for k := 0 to 1 do
  begin
    if k = 0 then c := ParsingClassBodyCi else c := MethImplOwnerCi;
    while c >= 0 do
    begin
      Result := FindNestedType(c, nm);
      if Result >= 0 then Exit;
      c := UClsEnclosingCi[c];
    end;
  end;
end;

function FindNestedClassLikeCi(ci: Integer; const nm: AnsiString): Integer;
{ The UClass row a `TOwner.<nm>` hop denotes: a nested CLASS or RECORD (a
  registry row, walking own -> ancestors exactly as FindNestedType does) or a
  class-name ALIAS declared in a class body's `type` section.

  TWO TABLES ANSWER "WHAT MAY FOLLOW `TOwner.`" AND THE QUALIFIED WALK ONLY EVER
  ASKED ONE. `var o: TTest.TP` resolves and compiles; `TTest.TP.Create` and
  `TTest.TP.Make` walked FindNestedType alone, got -1 because a class alias is
  not a nested-type row, fell through to the class-MEMBER lookup and reported
  `class method not found (TP)` -- a message about methods, for a TYPE that
  exists two lines above. The declaration path and the construction path
  disagreed about what a hop may be, and only the declaration path had been
  taught.

  THE TABLE IS UClsAlias*, NOT Alias*, AND THAT IS THE PART READING DOES NOT
  TELL YOU. `type TP = TThing` where TThing is a class never reaches
  RegisterGeneralAlias: ParseTypeSection's IsClassType arm routes it to
  RegisterUClassAlias. The first cut of this function consulted
  AliasTk/AliasElemRec, built cleanly, and resolved nothing -- every field name
  in it was real and the FUNCTION was the wrong one. What caught it was a
  dump of the alias table showing fourteen rows, all of them builtins and none
  of them TP; nothing at the call site or in the columns says which registrar
  ran. Ask which registrar the DECLARATION reached, never which columns look
  like they would hold the answer.

  Measured 2026-09-06 against fpc 3.2.2 and against the Aug 29 pin, which
  refuses `TTest.TP.Create` identically -- a pre-existing gap, not a regression.
  An UNQUALIFIED alias to a class (`TQ = TThing; TQ.Create`) has always worked,
  and so has a nested CLASS through both spellings (`TTest.TInner.Create` and
  `.Make`), which is what pins the defect to the qualified walk over an alias
  rather than to aliases or to nesting.

  THE ALIAS LOOKUP IS OWNER-SCOPED NOW, and this paragraph used to say the
  opposite: "NOT owner-scoped, because the rows carry no owner column and the
  declaration path is not scoped either -- `var x: TOther.TP` compiles today for
  a TP declared in TTest ... scoping both is a separate change with an extra
  column in it." The column exists (UClsAliasOwnerCi), so both paths are scoped
  and they still agree, which was the claim.

  ASK THE OWNER, NOT "IS IT VISIBLE FROM HERE". A qualified walk answers FOR a
  named class, not from inside one: at `TTest.TP.Create` neither
  ParsingClassBodyCi nor QualTypeOwnerCi is TTest, so the visibility predicate
  says no -- correctly -- about the very row this needs. The unscoped fallback
  stays for a UNIT-level alias reached through a class qualifier.
  bug-p-a-qualified-nested-alias-is-invisible-to-low-high-and-a-constructor }
begin
  Result := FindNestedType(ci, nm);
  if Result >= 0 then Exit;
  Result := FindUClassAliasCiOwnedBy(ci, ULower(nm));
  if Result >= 0 then Exit;
  Result := FindUClassAliasCi(ULower(nm));
end;

function NestedOwnerCi(const nm: AnsiString): Integer;
{ The UClass row a `TOuter.TInner` qualifier names as its OUTER scope — a class
  OR a record. A record body now claims its nested types the same way a class
  body does (ParseRecordFields), so every `TOuter.` walk must accept one: the
  expression path gated on IsClassType and therefore refused
  `TRec.TNestedClass.Create` while the identical shape under a class worked.
  Class-first, so today's behaviour is unchanged wherever a class of the name
  exists (see FindUClassNonRecord's note on same-named rows). }
begin
  Result := FindUClassNonRecord(nm);
  if Result < 0 then Result := FindUClass(nm);
end;

function ClassDeclaresTypeNamed(ci: Integer; const nm: AnsiString): Boolean;
{ Does class/record `ci` -- or an ancestor -- declare a TYPE called `nm`? The
  question `TOwner.<nm>` asks when nothing has consumed the qualifier yet and
  the answer decides whether the run is a TYPE or a MEMBER.

  NOT FindNestedType, AND NOT FindNestedClassLikeCi EITHER, and that is the
  whole reason this exists rather than a call to one of them. AddNestedType
  exits when `ci < 0`, so a nested PROCEDURAL, subrange, enum, array or plain
  alias type gets NO registry row at all: FindNestedType(TPlain, 'TPFn') is -1
  for a `TPFn = function(...)` declared three lines up. FindNestedClassLikeCi
  adds the class-name alias table and still answers -1 for those, because they
  are not class-like. Both would compile here, read as careful, and reject the
  entire population this predicate is about -- a guard that cannot fire.

  The Alias* table is where those rows actually live, keyed by AliasOwnerCi
  (written from ParsingClassBodyCi at registration), and the ancestor walk is
  FindNestedType's own -- a nested type is inherited exactly as a class const
  is. Both tables are consulted because a nested CLASS or RECORD is in the
  registry and not in Alias*, so neither alone answers for all seven kinds.

  Deliberately owner-SCOPED where FindTypeAlias is not: this is a test, not a
  lookup. A global type of the same name is not a member of `ci`, and
  `TFoo.Bar(x)` for a global `Bar` must stay whatever the member walk makes of
  it rather than becoming a cast. }
var i, c: Integer; lo: AnsiString;
begin
  Result := False;
  if ci < 0 then Exit;
  if FindNestedType(ci, nm) >= 0 then begin Result := True; Exit; end;
  lo := ULower(nm);
  c := ci;
  while c >= 0 do
  begin
    for i := 0 to AliasCount - 1 do
      if (AliasOwnerCi[i] = c) and UNameMatch(AliasNOff[i], AliasNLen[i], lo) then
      begin Result := True; Exit; end;
    c := UClsParent[c];
  end;
  { TWO TABLES CARRY NO OWNER COLUMN AT ALL, so for a nested ENUM and a nested
    named ARRAY the scoped question above cannot be asked -- EnumType* and
    ArrType* are keyed by name and unit and nothing else. Measured: with the
    scoped test alone, `TPlain.TPEnum(1)` and `TPlain.TPArr(raw)[0]` stayed
    refused while the other five kinds resolved, which is exactly the
    five-of-seven shape a per-table rule produces.

    Answered UNSCOPED, and that matches what the declaration path already does:
    FindNestedClassLikeCi's header records the same decision for the class-alias
    table, on the ground that `var x: TOther.TP` compiles today for a TP declared
    in TTest, so scoping the USE and not the DECLARATION would make the two
    disagree. Adding an owner column to both tables is a separate change.

    The collision it admits is `TFoo.Bar(x)` where Bar is a global enum or array
    type AND TFoo has a member called Bar -- so the member is checked FIRST and
    wins. Pascal forbids a class declaring two things of one name, so a real
    nested type can never be shadowed by this test; only a global one can be
    kept out, which is the correct answer. }
  if (FindUMeth(ci, nm) >= 0) or (FindClassVar(ci, nm) >= 0) then Exit;
  Result := (FindEnumType(nm) >= 0) or (FindArrayType(nm) >= 0);
end;

function TryNestedTypeCastOnReceiver(recId: Integer; const fieldName: AnsiString;
                                     var outTk: TTypeKind): Integer;
{ `inst.TNested(expr)` — the INSTANCE-QUALIFIED spelling of a typecast through a
  nested type. CurTok is on `fieldName` and the caller has consumed the dot; on
  success the whole cast (and its suffixes) is parsed and the node returned, -1
  with nothing consumed otherwise.

  THE RECEIVER IS A SCOPE HERE AND NOT A VALUE, which is what makes this an arm
  rather than a member kind: `inst` contributes only the class whose types are in
  scope, and the caller's receiver node is discarded. That is FPC's reading and
  it is what makes `TOwner.TNested(x)` and `inst.TNested(x)` interchangeable in
  source. fgl spells the second (`ilist.TCompareFunc(@Cmp)`, tgeneric10.pp).

  ONE COPY BECAUSE THE MEMBER WALK HAS FOUR. ParseLValueAST and
  ParseClassRecordSelectors both take a `.name` on a class/record receiver, and
  the diagnostic this replaces (`"TCompareFunc": no such member on this
  record/class`) is reachable through either. Spelling the rule per walker is
  precisely the absent-copy shape EatQualifiedTypePrefix's header describes, one
  file over and for the same construct.

  Handing the bare name back to ParseFactor rather than casting here is the
  resolve-then-fall-through the TYPE-qualified arm in ParseFactorCore uses: every
  cast flavour, the method-pointer operand context, the array-cast address-of and
  the postfix suffix walk already live there, and a member walker has no cast
  machinery of its own to grow.

  QualTypeOwnerCi is set ACROSS the call and restored after: a nested PROCEDURAL
  alias is invisible to a bare lookup -- measured, `TPFn(@Cmp)` spelled bare from
  outside the class is `undefined variable (TPFn)`, while a nested enum and a
  nested array resolve flat because they live in tables with no owner column.
  ParseFactor's own wrapper saves and restores whatever it is handed rather than
  clearing it, so a value set here survives into the cast arms and no further.

  CALL IT BEFORE EVERY MEMBER ARM, and the ordering is the guard:
  ClassDeclaresTypeNamed declines a name the class declares as a method or class
  var, and Pascal forbids a class declaring a type and a member of one name, so
  no member spelling can be captured. }
var tncSaved: Integer;
begin
  Result := -1;
  if recId < REC_UCLASS_BASE then Exit;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkLParen) then Exit;
  if not ClassDeclaresTypeNamed(recId - REC_UCLASS_BASE, fieldName) then Exit;
  tncSaved := QualTypeOwnerCi;
  QualTypeOwnerCi := recId - REC_UCLASS_BASE;
  ParseFactor;
  QualTypeOwnerCi := tncSaved;
  outTk := LastExprTk;
  Result := CurASTNode;
end;

{ Scan — WITHOUT consuming — the `TOuter.TInner[.TDeeper…]` qualifier run that
  starts at the current token (`nm` = the outermost spelling, CurTok = that
  identifier, Tokens[TokPos] = the '.' after it). Returns the DEEPEST nested
  UClass row the registry resolves, -1 when the leading name owns no nested
  types or the run resolves none. `hops` is how many `.ident` pairs resolved and
  `lastName` the final bare spelling.

  Scanning rather than consuming is what lets a caller decide before it commits:
  a nested RECORD must be taken through the registry (scope-correctly), while a
  nested subrange/enum/array is not a UClass row at all and belongs to
  ParseTypeKind, which has its own strip. A resolver that ate the tokens first
  would have to hand a half-parsed run to that fallback.

  ONE resolver for a rule three constructs need. `var r: TTest.TRecord` had it
  (ParseTypeKind), `SizeOf(TTest.TRecord)` grew its own copy, and `Default()` —
  which also carries a hand-rolled type dispatch — never learned it at all, so
  `Default(TTest.TRecord)` fell past the aggregate arm to the integer-zero one
  and produced an Int64 where a record belonged. It compiled: tdefault8.pp is
  `%NORUN`, so the conformance suite only ever typed it, and at runtime the
  record assignment copied RecSize bytes from address 0 and SEGFAULTED.
  devdocs/dev/normalise-dont-special-case.md }
function ScanNestedTypeRun(const nm: AnsiString; var lastName: AnsiString;
                           var hops: Integer): Integer;
var scanCi, scanPos: Integer;
begin
  Result := -1;
  hops := 0;
  lastName := nm;
  scanCi := NestedOwnerCi(nm);
  if scanCi < 0 then Exit;
  scanPos := TokPos;          { the '.' following the outermost name }
  while (scanPos + 1 < TokCount) and (Tokens[scanPos].Kind = tkDot) and
        (Tokens[scanPos + 1].Kind = tkIdent) and
        (FindNestedType(scanCi, GetTokenStr(scanPos + 1)) >= 0) do
  begin
    scanCi := FindNestedType(scanCi, GetTokenStr(scanPos + 1));
    Result := scanCi;
    lastName := GetTokenStr(scanPos + 1);
    Inc(hops);
    scanPos := scanPos + 2;
  end;
end;

{ Register `nm` as a type declared inside class `ownerCi`'s body. Idempotent per
  (owner, name): a re-parse of the same body must not grow the table. }
procedure AddNestedType(ownerCi: Integer; const nm: AnsiString; ci: Integer);
var i: Integer;
begin
  if (ownerCi < 0) or (ci < 0) then Exit;
  for i := 0 to NestedTypeCount - 1 do
    if (NestedTypeOwner[i] = ownerCi) and CaseEqual(NestedTypeName[i], nm) then
    begin
      NestedTypeCi[i] := ci;
      Exit;
    end;
  if NestedTypeCount >= MAX_TYPEALIAS then Error('too many nested class types');
  NestedTypeOwner[NestedTypeCount] := ownerCi;
  NestedTypeName[NestedTypeCount]  := nm;
  NestedTypeCi[NestedTypeCount]    := ci;
  Inc(NestedTypeCount);
end;

function EatQualifiedTypePrefix(var name: AnsiString): Boolean;
{ Consume a `TOwner.` (or `TOuter.TMid.`) qualifier standing in front of a TYPE
  name, leaving CurTok on the final member and `name` holding its spelling.
  False when there is nothing to eat, and then NOTHING is consumed, so a caller
  can use it as the test as well as the strip.

  ONE COPY OF A RULE THAT HAD THREE AND WAS ABOUT TO HAVE FOUR. `var r:
  TTest.TRecord` had the strip (ParseTypeKindInner), `SizeOf(TTest.TRecord)`
  grew its own, and `Default()` never learned it at all until tdefault8
  segfaulted at runtime over it. `Low`/`High` are the fourth site and had no
  copy either -- `Low(TTest.TRange)` answered `class method not found (TRange)`,
  which is the error from the class-MEMBER walk, because a bound helper that
  never strips the qualifier hands `TTest` to a name lookup and the expression
  parser takes over from there.

  A rule spelled per call site fails by an ABSENT copy, and absent copies agree
  with each other perfectly, so reading the three that existed against one
  another could not have produced the fourth. It was found by a probe drawn
  from the GRAMMAR -- the intrinsics that take a type name -- rather than from
  any helper's call graph, which by construction only returns sites that
  already reach the helper.

  QualTypeOwnerCi IS SET HERE AND NOT RESTORED HERE, deliberately: it must
  survive into whatever lookup the caller then performs, because that is the
  channel telling FindTypeAlias which owner's rows are admissible. Callers that
  route into ParseTypeKind get the restore for free (its wrapper saves and
  restores); a caller that does its own lookup -- TryFoldHighLowType and
  TryConstHighLowValue do -- must save and restore around it, or a class's
  private alias stays visible to the next unqualified name in the file.
  bug-p-a-qualified-nested-alias-is-invisible-to-low-high-and-a-constructor }
var qtpCi, qtpHops, qtpI: Integer; qtpLast: AnsiString;
begin
  Result := False;
  if CurTok.Kind <> tkIdent then Exit;
  if NestedOwnerCi(name) < 0 then Exit;
  if not ((TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          (Tokens[TokPos + 1].Kind = tkIdent)) then Exit;
  qtpCi := ScanNestedTypeRun(name, qtpLast, qtpHops);
  { The registry resolves a nested CLASS or RECORD; a nested subrange, enum or
    array is not a UClass row and answers -1, and then the OWNER is still the
    thing the lookup needs to be told about. }
  if qtpCi >= 0 then QualTypeOwnerCi := qtpCi
  else QualTypeOwnerCi := NestedOwnerCi(name);
  if qtpHops = 0 then qtpHops := 1;   { bare-name strip, one qualifier }
  for qtpI := 1 to qtpHops do
  begin
    Next;   { past the owner name — CurTok is now '.' }
    Next;   { past '.'            — CurTok is now the nested type name }
  end;
  name := CurTok.SVal;
  Result := True;
end;

{ Does class ci, or an ancestor, declare `nm` as another name of an enumeration? }
function ClassHasEnumAlias(ci: Integer; const nm: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  while (ci >= 0) and not Result do
  begin
    for i := 0 to AliasCount - 1 do
      if (AliasOwnerCi[i] = ci) and (AliasSemId[i] > 0) and
         CaseEqual(GetTokenStrFromRaw(AliasNOff[i], AliasNLen[i]), nm) then Result := True;
    ci := UClsParent[ci];
  end;
end;

function EatQualifiedArrayTypePrefix(var name: AnsiString): Boolean;
{ EatQualifiedTypePrefix, fired ONLY when the member it would land on names a
  row in `ArrType*`.

  THE GUARD IS THE WHOLE POINT, AND IT IS NOT A NARROWING FOR SAFETY'S SAKE.
  ParseTypeKindInner carries its own copy of this strip (the CLASS-qualified
  arm), and that copy does something this routine does not: when the member is
  a nested CLASS or RECORD it REWRITES the name to the registered one, which is
  how `tother.tinner` picks tother's row rather than the first `tinner` in the
  table. A caller that strips ahead of ParseTypeKind therefore consumes the
  qualifier that arm was going to read, the arm never fires, and the bare name
  resolves to whichever class registered it first -- silently, since both are
  classes and the wrong one merely lacks the fields
  (test_nested_class_type_scoping, `b.w`: no such member).

  An ARRAY member is exactly the case where that cannot happen: `FindNestedType`
  answers -1 for it (it is not a UClass row), so ParseTypeKindInner's copy would
  strip and rewrite NOTHING, which is what this routine does. Same
  QualTypeOwnerCi, same final token. So the guard is not "strip less to be
  safe"; it is "strip exactly where the two copies agree".

  Non-consuming: it decides from the token stream and only then delegates.
  bug-p-a-nested-array-type-is-refused-in-a-qualified-declaration }
var eqaLast: AnsiString; eqaHops, eqaPos, eqaOwner: Integer;
begin
  Result := False;
  if CurTok.Kind <> tkIdent then Exit;
  if NestedOwnerCi(CurTok.SVal) < 0 then Exit;
  if not ((TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          (Tokens[TokPos + 1].Kind = tkIdent)) then Exit;
  eqaLast := CurTok.SVal;
  if ScanNestedTypeRun(CurTok.SVal, eqaLast, eqaHops) >= 0 then ;
  if eqaHops = 0 then eqaHops := 1;   { the bare-name strip EatQualifiedTypePrefix falls back to }
  { where that many `. ident` hops land: CurTok is at TokPos-1, each hop is two tokens }
  eqaPos := TokPos + 2 * eqaHops - 1;
  if (eqaPos < 0) or (eqaPos >= TokCount) then Exit;
  if FindArrayType(GetTokenStr(eqaPos)) < 0 then Exit;
  { the array table asks for no owner, and one left set gave the `TAmt` of
    `var x: TA.TArr; s: TAmt` to TA
    bug-p-a-qualified-array-type-leaves-its-class-in-scope }
  eqaOwner := QualTypeOwnerCi;
  Result := EatQualifiedTypePrefix(name);
  QualTypeOwnerCi := eqaOwner;
end;

function FindClassConst(ci: Integer; const nm: AnsiString): Integer;
{ Registry lookup by (class ci, bare name), walking the parent chain (own ->
  ancestors) so a subclass method sees an inherited class const. Returns the
  ClassConst* registry index, or -1. Newest-first within a class so a later
  redeclaration shadows an earlier one. }
var i, cur, ci0: Integer;
begin
  Result := -1;
  cur := ci; ci0 := ci;
  while cur >= 0 do
  begin
    for i := ClassConstCount - 1 downto 0 do
      if (ClassConstCi[i] = cur) and CaseEqual(ClassConstName[i], nm) then
        begin if not NearerMember(ci0, cur, 5, nm) then Result := i; Exit; end;
    cur := NextInClassChain(ci, cur);
  end;
end;

function FindClassConstSym(ci: Integer; const nm: AnsiString): Integer;
{ The backing SYMBOL of a class const that has real storage rather than a
  literal value — i.e. a TYPED one, `const X: T = ...`. -1 when this class chain
  declares no const of that name, or when it does but the const is one of the
  untyped forms (whose backing lives in the const tables and is answered by
  EmitClassConstNode instead).

  Exists so the three access paths — qualified `TFoo.X`, bare-in-method, and the
  const-expression folder — ask ONE question rather than each rebuilding the
  mangle-then-FindSym pair. Same shape as FindClassVar above, and for the same
  reason: a typed const, like a class var, is storage the caller must re-enter
  ParseLValueAST on so that suffixes (`[i]`, `.f`, `^`) parse.
  bug-p-two-classes-typed-consts-of-the-same-name-collide }
var reg: Integer;
begin
  Result := -1;
  if ci < 0 then Exit;
  reg := FindClassConst(ci, nm);
  if reg < 0 then Exit;
  Result := FindSym(ClassConstMangle(ClassConstCi[reg], nm));
end;

function EatQualifiedNestedClassRef: Integer;
{ CurTok begins a `TOuter.TInner[.TDeeper…]` run naming a nested CLASS or
  RECORD: consume the qualifier and return the row it names, leaving CurTok on
  the FINAL member. -1 with NOTHING consumed otherwise, so a caller can use it
  as the test as well as the strip -- EatQualifiedTypePrefix's own contract, one
  level up, for the callers that want a class ROW rather than a name.

  Those callers exist because a qualified nested type appears in three positions
  that do not route through ParseTypeKind: the ANCESTOR list (`class(tc.tnest)`,
  tclass13a.pp) and the right operand of `is` and `as`. Each read ONE identifier
  and handed the `.` to whatever came next, so each answered `expected ')'
  before '.'` -- the parenthesis blamed for a name that was never looked up,
  three times, in three files. Every other position already took the spelling.

  TWO THINGS EatQualifiedTypePrefix DOES NOT DO FOR THESE CALLERS, and both are
  why this wrapper is not a one-line alias.

  It reports success for a run that did NOT resolve -- a nested subrange, enum
  or array is not a UClass row, and then QualTypeOwnerCi holds the OWNER. A
  caller reading it as "the type" would silently make the OWNER the base class.
  The guard below is ScanNestedTypeRun's own condition (FindNestedType on the
  outer row), deliberately not FindNestedClassLikeCi's: that function's alias
  half is not owner-scoped, so a hit there leaves the run unconsumed and
  QualTypeOwnerCi again holding the owner.

  And it does not restore QualTypeOwnerCi -- by design, since a caller routing
  into ParseTypeKind needs it to survive. These callers do their own lookup, so
  the save/restore belongs here rather than copied into each of them; leaking it
  leaves a class's private alias visible to the next unqualified name in the
  file. bug-p-a-qualified-nested-type-cannot-be-a-base-class-or-an-is-operand }
var eqnName: AnsiString; eqnSaved, u, r: Integer;
begin
  Result := -1;
  if CurTok.Kind <> tkIdent then Exit;
  u := UnitQualifierAhead(TokPos - 1);
  if u >= 0 then
  begin
    { `Unit.TFoo`, `Unit.TFoo.TInner`: that unit's class, not the nearest one
      bug-p-a-unit-qualified-base-class-is-refused }
    eqnName := GetTokenStr(TokPos + 1);
    r := FindUClassInUnit(eqnName, u);
    if r < 0 then r := FindUClass(eqnName);      { an alias in that unit }
    if r < 0 then Exit;
    Next; Next;
    while (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          (Tokens[TokPos + 1].Kind = tkIdent) and (FindNestedType(r, GetTokenStr(TokPos + 1)) >= 0) do
    begin
      r := FindNestedType(r, GetTokenStr(TokPos + 1));
      Next; Next;
    end;
    Result := r;
    Exit;
  end;
  if not ((TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
          (Tokens[TokPos + 1].Kind = tkIdent)) then Exit;
  if NestedOwnerCi(CurTok.SVal) < 0 then Exit;
  if FindNestedType(NestedOwnerCi(CurTok.SVal), GetTokenStr(TokPos + 1)) < 0 then Exit;
  eqnSaved := QualTypeOwnerCi;
  eqnName := CurTok.SVal;
  if EatQualifiedTypePrefix(eqnName) then Result := QualTypeOwnerCi;
  QualTypeOwnerCi := eqnSaved;
end;

function FindQualifiedClassConstSym(const tname, cname: AnsiString): Integer;
{ `TFoo.K` in a CONSTANT expression: the backing symbol of an UNTYPED class or
  record const named through its owning type, or -1.

  The const-expression folder knew three ways to reach a class const and all
  three were BARE names (a sibling in the same const section, one used inside a
  method, one used as a field's array bound). The qualified spelling -- the one
  Delphi documents and the only one available from OUTSIDE the type -- reached
  none of them: `const G = TObj.Val + 10;` and `var a: array[0..TObj.Val] of
  Integer;` both answered `not a constant`, pointing at the expression for a
  defect in the LOOKUP, and inside a class body the parser desynced on the `.`
  and reported `this token is not a class member` instead. tclass13d.pp is the
  corpus row (`V2: Integer = TObj.Val`).

  UNTYPED only, and that is the language rather than a shortcut: a TYPED class
  const has storage (FindClassConstSym is the accessor for that) and is not a
  constant expression in FPC either, so the Kind test below is what keeps
  `V1: Integer = 1; V3: Integer = TObj.V1` refused exactly as fpc refuses it.
  Records reach this too -- FindUClass answers for them, and a record's `const`
  section is the same registry. }
var reg, ci: Integer;
begin
  Result := -1;
  ci := FindUClass(tname);
  if ci < 0 then Exit;
  reg := FindClassConst(ci, cname);
  if reg < 0 then Exit;
  Result := FindSym(ClassConstMangle(ClassConstCi[reg], cname));
  if (Result >= 0) and (Syms[Result].Kind <> skConst) then Result := -1;
end;

function EmitClassConstNode(const key: AnsiString; var outTk: TTypeKind): Integer;
{ Build a literal AST node for a resolved class-const backing entry (its mangled
  key). Scalar -> AN_INT_LIT/AN_FLOAT_LIT (carrying any enum identity), string ->
  AN_STR_LIT, set -> AN_SET_CONST_REF — exactly the shapes an ordinary const use
  builds. Does NOT consume the source token (the caller does). Returns the node,
  or -1 if the key has no backing (should not happen once the registry hit). }
var si, sti, seti, nd: Integer;
begin
  Result := -1; outTk := tyUnknown;
  si := FindSym(key);
  if (si >= 0) and (Syms[si].Kind = skConst) then
  begin
    if TypeIsFloat(Syms[si].TypeKind) then nd := AllocNode(AN_FLOAT_LIT)
    else nd := AllocNode(AN_INT_LIT);
    ASTIVal[nd] := Syms[si].ConstVal;
    ASTTk[nd] := Ord(Syms[si].TypeKind);
    ASTSemId[nd] := SymSemId[si];
    nd := ConstUseNode(si, nd);
    outTk := IntToTypeKind(ASTTk[nd]);
    Result := nd; Exit;
  end;
  sti := FindStrConst(key);
  if sti >= 0 then
  begin
    nd := AllocNode(AN_STR_LIT);
    ASTSOffset[nd] := StrConstSOff[sti];
    ASTSLen[nd] := StrConstSLen[sti];
    ASTTk[nd] := Ord(tyString);
    outTk := tyString;
    Result := nd; Exit;
  end;
  seti := FindSetConst(key);
  if seti >= 0 then
  begin
    nd := AllocNode(AN_SET_CONST_REF);
    ASTIVal[nd] := SetConstOff[seti];
    ASTTk[nd] := Ord(tySet);
    outTk := tySet;
    Result := nd; Exit;
  end;
end;

{ Append a string to the TokChars pool and return its offset (for synthesized
  identifier tokens — the mode-Delphi generics desugar mints alias names). }

function ClassConstThroughReceiver(ci: Integer; const nm: AnsiString;
                                   var outTk: TTypeKind; var symIdx: Integer): Integer;
{ A class CONST reached through an INSTANCE receiver -- `c.K`, not `TC.K`.

  THE SIBLING ARM OF A DOUBLE CASE, and it was missing for a year of commits.
  The class VAR half was added to both receiver arms ("a class var is reachable
  from instances too", which is FPC's rule and Delphi's), and a class const --
  which is reachable from an instance for exactly the same reason, being
  per-class rather than per-instance -- was not. So `TC.K` compiled and `c.K` on
  an instance of that class answered `"K": no such member on this record/class`,
  a diagnostic that reads as "you misspelled the member" and points at the
  user's code rather than at the missing arm. Measured against fpc 3.2.2, which
  accepts both.

  ONE FUNCTION AND NOT A THIRD COPY. The qualified path (`TFoo.X`) already had
  these six lines; copying them into the two receiver arms would have made three
  copies of a rule that has already grown a visibility check and a typed-const
  fallback since it was written. FindClassConstSym's own header gives the same
  reason for existing.

  TWO KINDS OF ANSWER, because a class const has two backings. An untyped one
  (`const K = 3`) is a VALUE and comes back as a literal node in Result. A TYPED
  one (`const X: T = ...`) is writable STORAGE and comes back as a SYMBOL in
  symIdx, which the caller must turn into an lvalue so that suffixes (`[i]`,
  `.f`, `^`) still parse. Result -1 with symIdx -1 means this class chain
  declares no const of that name.
  bug-p-a-class-const-is-unreachable-through-an-instance-receiver }
var reg: Integer; key: AnsiString;
begin
  Result := -1; symIdx := -1; outTk := tyUnknown;
  if ci < 0 then Exit;
  reg := FindClassConst(ci, nm);
  if reg < 0 then Exit;
  if StrictVisibility then
    EnforceMemberVis(ClassConstCi[reg], ClassConstVis[reg], nm);
  key := ClassConstMangle(ClassConstCi[reg], nm);
  Result := EmitClassConstNode(key, outTk);
  if Result >= 0 then Exit;
  symIdx := FindSym(key);
end;

function TokCharsAppend(const s: AnsiString): Integer;
var i: Integer;
begin
  Result := TokCharLen;
  for i := 1 to Length(s) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token character pool overflow');
    TokChars[TokCharLen] := s[i];
    Inc(TokCharLen);
  end;
end;

function AddClassLikeType(existingCi, tnOff, tnLen: Integer;
                          const tname: AnsiString): Integer;
{ Register a class/record/interface type declaration, honouring an enclosing
  class body as a SCOPE rather than as part of the flat per-unit type table.

  Inside a class body the name is not the unit's, it is that class's:
  `TOuter.TInner` and `TOther.TInner` are two legal, distinct types, and a
  generic's nested type is re-materialised once per specialization on purpose
  (tgeneric72 asserts those two are unique). So when the bare name is already
  taken in this unit, register the nested one under its QUALIFIED name — the
  first keeps the bare one, and every existing unqualified use resolves exactly
  as before — and make it reachable by (owning class, bare name) either way.
  One registry, so the qualified `TOuter.TInner` spelling and a bare `TInner`
  inside the owner's own body find the same entry.
  bug-a-duplicate-class-name-check-is-scope-blind

  ONE function, because the class branch had this and the RECORD branch did
  not: a nested record was registered flat under its bare name and was invisible
  to FindNestedType, so `function TOuter.TInner.M` parsed when TInner was a
  class and failed when it was a record — the exact sibling case
  normalise-dont-special-case is about. rtl-generics' TComparerService.TInstance
  is a nested record. }
var qualNm: AnsiString; i, p: Integer;
begin
  if (existingCi >= 0) and (ParsingClassBodyCi < 0) and (UClsEnclosingCi[existingCi] >= 0) and
     (UClsUnitIdx[existingCi] = CurrentUnitIdx) and PasSourceNow then
  begin
    { a type nested in a class has the bare name this unit now declares: it
      takes its qualified one
      bug-p-a-class-named-as-a-type-nested-in-an-earlier-class-is-a-duplicate }
    qualNm := GetTokenStrFromRaw(UClsNOff[UClsEnclosingCi[existingCi]],
                                 UClsNLen[UClsEnclosingCi[existingCi]]) + '.' + tname;
    UClsNOff[existingCi] := TokCharsAppend(qualNm);
    UClsNLen[existingCi] := Length(qualNm);
    UClsIdxDirty := True;
    { its methods too, or the bodies of the class declared now bind to them
      bug-p-a-units-class-named-as-a-nested-type-of-an-imported-generic }
    for i := UClsMBase[existingCi] to UClsMBase[existingCi] + UClsMCount[existingCi] - 1 do
    begin
      p := UMthProc_[i];
      if p >= 0 then
        if CaseEqual(Copy(Procs[p].Name, 1, Length(tname) + 1), tname + '.') then
          ProcRename(p, qualNm + Copy(Procs[p].Name, Length(tname) + 1, Length(Procs[p].Name)));
    end;
  end;
  if (existingCi >= 0) and (ParsingClassBodyCi >= 0) and
     (UClsUnitIdx[existingCi] = CurrentUnitIdx) then
  begin
    qualNm := GetTokenStrFromRaw(UClsNOff[ParsingClassBodyCi],
                                 UClsNLen[ParsingClassBodyCi]) + '.' + tname;
    Result := AddUClass(TokCharsAppend(qualNm), Length(qualNm));
  end
  else
    Result := AddUClass(tnOff, tnLen);
  if ParsingClassBodyCi >= 0 then
    AddNestedType(ParsingClassBodyCi, tname, Result);
end;
