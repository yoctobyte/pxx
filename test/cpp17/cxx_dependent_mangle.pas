{ Mangling of dependent signatures (compiler/cxx_abi.inc expressions,
  cxx_abi_bridge.inc CxbExpr) against g++: the function templates of
  cxx_dependent_mangle_oracle.cpp, built as the parser leaves them (names
  in decltype unresolved, value arguments as expression nodes),
  specialized and printed as symbols. Each must be one g++ emits. }
program cxx_dependent_mangle;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi_bridge.inc}
{$include ../../compiler/cxx_template.inc}

var
  i32, i64, dbl, ch, bl, vd, CurT, CurF: Integer;
  tmEI, tmIsInt, tmArr, ht: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function TA(t: Integer): Integer; begin Result := CtArg(1, t, -1, -1, 0); end;

function N(kind: Integer): Integer; begin Result := CtNode(kind, 0); end;
function Name(const s: AnsiString): Integer; begin Result := N(cnkName); CtNStr[Result] := s; end;
function Lit(v: Int64): Integer; begin Result := N(cnkIntLit); CtNIVal[Result] := v; CtNType[Result] := i32; end;
function Un(const op: AnsiString; a: Integer): Integer;
begin Result := N(cnkUnary); CtNOp[Result] := op; CtNA[Result] := a; end;
function Bin(const op: AnsiString; a, b: Integer): Integer;
begin Result := N(cnkBinary); CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b; end;
function DT(e: Integer): Integer; begin Result := CtTyDecltype(e); end;

function Tmpl(const name: AnsiString): Integer;
begin
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, name, 0, cskTemplate);
  Result := CurT;
end;

function TP(const name: AnsiString; idx: Integer): Integer;
var p: Integer;
begin
  p := CtDecl(cdkTTypeParm, CtDInner[CurT], name, 0); CtDIndex[p] := idx;
  Result := CtTyTParam(p);
end;

{ a type parameter pack }
function TPack(const name: AnsiString; idx: Integer): Integer;
var p: Integer;
begin
  p := CtDecl(cdkTTypeParm, CtDInner[CurT], name, 0); CtDIndex[p] := idx;
  CtDFlags[p] := cdfPack;
  Result := CtTyTParam(p);
end;

function Call1(fn: Integer; const args: array of Integer): Integer;
var i, last: Integer;
begin
  Result := N(cnkCall); CtNA[Result] := fn; last := -1;
  for i := 0 to High(args) do CtAddKid(Result, args[i], last);
end;

function Mem(a: Integer; const name: AnsiString; arrow: Boolean): Integer;
begin
  Result := N(cnkMember); CtNA[Result] := a; CtNStr[Result] := name; CtNIVal[Result] := Ord(arrow);
end;

function PackA(const ts: array of Integer): Integer;
var i, l: Integer;
begin
  l := CtList(Length(ts));
  for i := 0 to High(ts) do CtListSet(l, i, TA(ts[i]));
  Result := CtArg(4, l, -1, -1, 0);
end;

{ the function: its parameters are declared by Param before Sig sets the type }
procedure Fn;
begin
  CurF := CtDeclScoped(cdkFunc, CtDInner[CurT], CtDName[CurT], 0, cskFunc);
  CtDPattern[CurT] := CurF;
end;

procedure Param(const name: AnsiString; t: Integer);
var p: Integer;
begin
  p := CtDecl(cdkParam, CtDInner[CurF], name, 0); CtDType[p] := t;
end;

procedure Sig(ret: Integer; const ps: array of Integer);
begin
  CtDType[CurF] := CtTyFunc(ret, L(ps), 0, 0, 0);
end;

procedure Show(tmpl, targs: Integer);
var d: Integer; s: AnsiString;
begin
  d := CxtSpecialize(tmpl, targs);
  s := CxbSymbol(d, '');
  if CxbErr <> '' then WriteLn('refused ', CtDName[tmpl], ': ', CxbErr) else WriteLn(s);
end;

{ typename enable_if<e, int>::type }
function EnableInt(e: Integer): Integer;
begin
  Result := CtTyDependent(CtTySpecial(tmEI, L([CtArg(2, -1, e, -1, 0), TA(i32)])), 'type', -1);
end;

function IsIntValue(T: Integer): Integer;
begin
  Result := Name('value'); CtNQual[Result] := -2; CtNType2[Result] := CtTySpecial(tmIsInt, L([TA(T)]));
end;

var T, U, c, e, stdNs, tmL, st, sp: Integer; f: array[1..14] of Integer; g: array[1..10] of Integer;
  k: array[1..20] of Integer;

function Fold(const op: AnsiString; a, b, left: Integer): Integer;
begin
  Result := N(cnkFold); CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b; CtNIVal[Result] := left;
end;

{ ( e ): the parser's parenthesized marker }
function Paren(e: Integer): Integer;
begin
  Result := N(cnkComma); CtNA[Result] := -1; CtNB[Result] := e;
end;

function Kid1(kind, a: Integer): Integer;
begin
  Result := N(kind); CtNA[Result] := a;
end;

function WithKids(n: Integer; const ks: array of Integer): Integer;
var i, last: Integer;
begin
  last := -1;
  for i := 0 to High(ks) do CtAddKid(n, ks[i], last);
  Result := n;
end;

{ template <class T> auto name(T t) -> decltype(body) }
procedure OneT(i: Integer; const name: AnsiString);
begin
  k[i] := Tmpl(name); T := TP('T', 0); Fn; Param('t', T);
end;

{ template <class... Ts> auto name(Ts... a) -> decltype(fold) }
procedure PackFn(i: Integer; const name: AnsiString);
begin
  k[i] := Tmpl(name); T := TPack('Ts', 0); Fn; Param('a', CtTyPack(T));
end;
begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; i64 := CtTBuiltin[ctbLong]; dbl := CtTBuiltin[ctbDouble];
  ch := CtTBuiltin[ctbChar]; bl := CtTBuiltin[ctbBool]; vd := CtTBuiltin[ctbVoid];

  tmEI := Tmpl('enable_if');
  c := CtDecl(cdkTValueParm, CtDInner[tmEI], 'B', 0); CtDIndex[c] := 0; CtDType[c] := bl;
  TP('T', 1);
  CtDPattern[tmEI] := CtDeclScoped(cdkClass, CtDInner[tmEI], 'enable_if', 0, cskClass);
  tmIsInt := Tmpl('is_int'); TP('T', 0);
  CtDPattern[tmIsInt] := CtDeclScoped(cdkClass, CtDInner[tmIsInt], 'is_int', 0, cskClass);
  tmArr := Tmpl('Arr');
  c := CtDecl(cdkTValueParm, CtDInner[tmArr], 'N', 0); CtDIndex[c] := 0; CtDType[c] := i32;
  CtDPattern[tmArr] := CtDeclScoped(cdkClass, CtDInner[tmArr], 'Arr', 0, cskClass);
  ht := CtDeclScoped(cdkClass, CtGlobal, 'HT', 0, cskClass);

  { auto f1(T t) -> decltype(t + 1) }
  f[1] := Tmpl('f1'); T := TP('T', 0); Fn; Param('t', T); Sig(DT(Bin('+', Name('t'), Lit(1))), [T]);
  { auto f2(T t) -> decltype(t) }
  f[2] := Tmpl('f2'); T := TP('T', 0); Fn; Param('t', T); Sig(DT(Name('t')), [T]);
  { auto f3(T t, U u) -> decltype(t * u) }
  f[3] := Tmpl('f3'); T := TP('T', 0); U := TP('U', 1); Fn; Param('t', T); Param('u', U);
  Sig(DT(Bin('*', Name('t'), Name('u'))), [T, U]);
  { typename T::type f4(T) }
  f[4] := Tmpl('f4'); T := TP('T', 0); Fn; Param('', T); Sig(CtTyDependent(T, 'type', -1), [T]);
  { typename enable_if<is_int<T>::value, int>::type f5(T) }
  f[5] := Tmpl('f5'); T := TP('T', 0); Fn; Param('', T); Sig(EnableInt(IsIntValue(T)), [T]);
  { auto f6(T t) -> decltype(g(t)) }
  f[6] := Tmpl('f6'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkCall); CtNA[e] := Name('g'); CtNKid[e] := Name('t');
  Sig(DT(e), [T]);
  { typename enable_if<sizeof(T) == 4, int>::type f7(T) }
  f[7] := Tmpl('f7'); T := TP('T', 0); Fn; Param('', T);
  e := N(cnkSizeof); CtNType2[e] := T;
  Sig(EnableInt(Bin('==', e, Lit(4))), [T]);
  { auto f8(T t) -> decltype(t.x) }
  f[8] := Tmpl('f8'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkMember); CtNA[e] := Name('t'); CtNStr[e] := 'x';
  Sig(DT(e), [T]);
  { typename enable_if<!is_int<T>::value, int>::type f9(T) }
  f[9] := Tmpl('f9'); T := TP('T', 0); Fn; Param('', T); Sig(EnableInt(Un('!', IsIntValue(T))), [T]);
  { template <int N> void f10(Arr<N + 1>) }
  f[10] := Tmpl('f10');
  c := CtDecl(cdkTValueParm, CtDInner[f[10]], 'N', 0); CtDIndex[c] := 0; CtDType[c] := i32;
  Fn; Param('', CtTySpecial(tmArr, L([CtArg(2, -1, Bin('+', Name('N'), Lit(1)), -1, 0)])));
  Sig(vd, [CtTySpecial(tmArr, L([CtArg(2, -1, Bin('+', Name('N'), Lit(1)), -1, 0)]))]);
  { auto f11(T t) -> decltype(-t) }
  f[11] := Tmpl('f11'); T := TP('T', 0); Fn; Param('t', T); Sig(DT(Un('-', Name('t'))), [T]);
  { auto f12(T *p) -> decltype(*p) }
  f[12] := Tmpl('f12'); T := TP('T', 0); Fn; Param('p', CtTyPtr(T)); Sig(DT(Un('*', Name('p'))), [CtTyPtr(T)]);
  { auto f13(T t) -> decltype(T(t)) }
  f[13] := Tmpl('f13'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkCast); CtNIVal[e] := 5; CtNType[e] := T; CtNA[e] := Name('t');
  Sig(DT(e), [T]);
  { auto f14(T t, T u) -> decltype(t < u) }
  f[14] := Tmpl('f14'); T := TP('T', 0); Fn; Param('t', T); Param('u', T);
  Sig(DT(Bin('<', Name('t'), Name('u'))), [T, T]);

  stdNs := CtDeclScoped(cdkNamespace, CtGlobal, 'std', 0, cskNamespace);
  tmL := Tmpl('L'); TPack('Ts', 0);
  CtDPattern[tmL] := CtDeclScoped(cdkClass, CtDInner[tmL], 'L', 0, cskClass);
  st := CtDeclScoped(cdkClass, CtGlobal, 'S', 0, cskClass);

  { auto g1(T t) -> decltype(std::declval<T>() + 1) }
  g[1] := Tmpl('g1'); T := TP('T', 0); Fn; Param('t', T);
  e := Name('declval'); CtNQual[e] := CtDInner[stdNs]; CtNTArgs[e] := L([TA(T)]);
  Sig(DT(Bin('+', Call1(e, []), Lit(1))), [T]);
  { auto g2(T t) -> decltype(h(t)) }
  g[2] := Tmpl('g2'); T := TP('T', 0); Fn; Param('t', T); Sig(DT(Call1(Name('h'), [Name('t')])), [T]);
  { template <class... Ts> void g3(L<Ts *...>) }
  g[3] := Tmpl('g3'); T := TPack('Ts', 0); Fn;
  Param('', CtTySpecial(tmL, L([TA(CtTyPack(CtTyPtr(T)))])));
  Sig(vd, [CtTySpecial(tmL, L([TA(CtTyPack(CtTyPtr(T)))]))]);
  { auto g4(Ts... a) -> decltype(sizeof...(Ts)) }
  g[4] := Tmpl('g4'); T := TPack('Ts', 0); Fn; Param('a', CtTyPack(T));
  e := N(cnkSizeofPack); CtNStr[e] := 'Ts';
  Sig(DT(e), [CtTyPack(T)]);
  { auto g5(Ts... a) -> decltype(h(a...)) }
  g[5] := Tmpl('g5'); T := TPack('Ts', 0); Fn; Param('a', CtTyPack(T));
  e := N(cnkPackExpand); CtNA[e] := Name('a');
  Sig(DT(Call1(Name('h'), [e])), [CtTyPack(T)]);
  { auto g6(T t) -> decltype(t.f()) }
  g[6] := Tmpl('g6'); T := TP('T', 0); Fn; Param('t', T); Sig(DT(Call1(Mem(Name('t'), 'f', False), [])), [T]);
  { auto g7(T *p) -> decltype(p->x) }
  g[7] := Tmpl('g7'); T := TP('T', 0); Fn; Param('p', CtTyPtr(T)); Sig(DT(Mem(Name('p'), 'x', True)), [CtTyPtr(T)]);
  { auto g8(T t) -> decltype(static_cast<long>(t)) }
  g[8] := Tmpl('g8'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkCast); CtNIVal[e] := 1; CtNType[e] := i64; CtNA[e] := Name('t');
  Sig(DT(e), [T]);
  { auto g9(T t) -> decltype(t ? 1 : 2) }
  g[9] := Tmpl('g9'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkCond); CtNA[e] := Name('t'); CtNB[e] := Lit(1); CtNC[e] := Lit(2);
  Sig(DT(e), [T]);
  { auto g10(T t) -> decltype(t[0]) }
  g[10] := Tmpl('g10'); T := TP('T', 0); Fn; Param('t', T);
  e := N(cnkIndex); CtNA[e] := Name('t'); CtNB[e] := Lit(0);
  Sig(DT(e), [T]);

  sp := CtDeclScoped(cdkClass, CtGlobal, 'P', 0, cskClass);
  PackFn(1, 'k1'); Sig(DT(Fold('+', Name('a'), -1, 0)), [CtTyPack(T)]);
  PackFn(2, 'k2'); Sig(DT(Fold('+', Name('a'), -1, 1)), [CtTyPack(T)]);
  PackFn(3, 'k3'); Sig(DT(Fold('+', Name('a'), Lit(0), 0)), [CtTyPack(T)]);
  PackFn(4, 'k4'); Sig(DT(Fold('+', Lit(0), Name('a'), 0)), [CtTyPack(T)]);
  { new T(t) }
  OneT(5, 'k5'); e := WithKids(N(cnkNew), [Name('t')]); CtNType2[e] := T; CtNIVal[e] := 1;
  Sig(DT(e), [T]);
  { delete p }
  k[6] := Tmpl('k6'); T := TP('T', 0); Fn; Param('p', CtTyPtr(T));
  Sig(DT(Kid1(cnkDelete, Name('p'))), [CtTyPtr(T)]);
  OneT(7, 'k7'); Sig(DT(Kid1(cnkThrow, Name('t'))), [T]);
  { T{t} and P{t, t}: a functional cast whose one kid is the braced list }
  OneT(8, 'k8'); e := WithKids(N(cnkCast), [WithKids(N(cnkInitList), [Name('t')])]); CtNIVal[e] := 5; CtNType[e] := T;
  Sig(DT(e), [T]);
  OneT(9, 'k9'); e := WithKids(N(cnkCast), [WithKids(N(cnkInitList), [Name('t'), Name('t')])]); CtNIVal[e] := 5;
  CtNType[e] := CtTyClass(sp);
  Sig(DT(e), [T]);
  { new T[3] }
  OneT(10, 'k10'); e := N(cnkNew); CtNType2[e] := T; CtNA[e] := Lit(3); Sig(DT(e), [T]);
  OneT(11, 'k11'); e := N(cnkAssign); CtNOp[e] := '='; CtNA[e] := Name('t'); CtNB[e] := Name('t'); Sig(DT(e), [T]);
  OneT(12, 'k12'); e := Un('++', Name('t')); CtNIVal[e] := 1; Sig(DT(e), [T]);
  OneT(13, 'k13'); Sig(DT(Un('++', Name('t'))), [T]);
  { decltype((t, 1)) }
  OneT(14, 'k14'); e := N(cnkComma); CtNA[e] := Name('t'); CtNB[e] := Lit(1); Sig(DT(Paren(e)), [T]);
  OneT(15, 'k15'); Sig(DT(Kid1(cnkSizeof, Name('t'))), [T]);
  OneT(16, 'k16'); e := N(cnkAlignof); CtNType2[e] := T; Sig(DT(e), [T]);
  OneT(17, 'k17'); Sig(DT(Kid1(cnkNoexcept, Name('t'))), [T]);
  { decltype((t)) }
  OneT(18, 'k18'); Sig(DT(Paren(Name('t'))), [T]);
  OneT(19, 'k19'); e := N(cnkFloatLit); CtNFVal[e] := 1.5; CtNType[e] := dbl; Sig(DT(Bin('+', Name('t'), e)), [T]);
  OneT(20, 'k20'); e := N(cnkBoolLit); CtNIVal[e] := 1; Sig(DT(Bin('+', Name('t'), e)), [T]);

  Show(k[1], L([PackA([i32, i32])])); Show(k[2], L([PackA([i32, i32])]));
  Show(k[3], L([PackA([i32, i32])])); Show(k[4], L([PackA([i32, i32])]));
  for c := 5 to 20 do Show(k[c], L([TA(i32)]));

  Show(g[1], L([TA(i32)])); Show(g[2], L([TA(i32)])); Show(g[3], L([PackA([i32, ch])]));
  Show(g[4], L([PackA([i32, i32])])); Show(g[5], L([PackA([i32])])); Show(g[6], L([TA(CtTyClass(st))]));
  Show(g[7], L([TA(CtTyClass(st))])); Show(g[8], L([TA(i32)])); Show(g[9], L([TA(i32)]));
  Show(g[10], L([TA(CtTyPtr(i32))]));

  Show(f[1], L([TA(i32)])); Show(f[2], L([TA(i32)])); Show(f[3], L([TA(i32), TA(dbl)]));
  Show(f[4], L([TA(CtTyClass(ht))])); Show(f[5], L([TA(i32)])); Show(f[6], L([TA(i32)]));
  Show(f[7], L([TA(i32)])); Show(f[8], L([TA(CtTyClass(ht))])); Show(f[9], L([TA(ch)]));
  Show(f[10], L([CtArg(2, i32, -1, -1, 2)]));
  Show(f[11], L([TA(i32)])); Show(f[12], L([TA(i32)])); Show(f[13], L([TA(i32)]));
  Show(f[14], L([TA(i32)]));
end.
