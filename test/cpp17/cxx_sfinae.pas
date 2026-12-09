{ SFINAE in template argument deduction (compiler/cxx_template.inc,
  cxx_constexpr.inc) against g++: the overload sets of
  cxx_sfinae_oracle.cpp, resolved by CxoResolve. Each line names the
  overload chosen (1 or 2), as the oracle prints g++'s choice. Covered:
  enable_if on a dependent static member (is_int<T>::value, negated too),
  a partial specialization picked by a folded value argument, T::type of a
  non-class or of a class, an alias template in a parameter, and a
  default template argument that fails. }
program cxx_sfinae;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}
{$include ../../compiler/cxx_constexpr.inc}

var
  i32, i64, bl, vd, CurT: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function TA(t: Integer): Integer; begin Result := CtArg(1, t, -1, -1, 0); end;

function PR(t: Integer): Integer;
begin
  Result := CtNode(cnkIntLit, 0);
  CtNType[Result] := t; CtNCat[Result] := ccPrvalue; CtNIVal[Result] := 0;
end;

function Tmpl(const name: AnsiString): Integer;
begin
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, name, 0, cskTemplate);
  Result := CurT;
end;

{ a type parameter of the current template; dflt >= 0 is its default }
function TP(const name: AnsiString; idx, dflt: Integer): Integer;
var p: Integer;
begin
  p := CtDecl(cdkTTypeParm, CtDInner[CurT], name, 0);
  CtDIndex[p] := idx; CtDType[p] := dflt;
  Result := CtTyTParam(p);
end;

procedure Pattern(ret: Integer; const ps: array of Integer);
var f: Integer;
begin
  f := CtDeclScoped(cdkFunc, CtDInner[CurT], CtDName[CurT], 0, cskFunc);
  CtDType[f] := CtTyFunc(ret, L(ps), 0, 0, 0);
  CtDPattern[CurT] := f;
end;

function PrimaryClass(tmpl: Integer): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtDInner[tmpl], CtDName[tmpl], 0, cskClass);
  CtDPattern[tmpl] := Result;
end;

{ template <...> struct tmpl<args>: CurT is the specialization's parameter scope holder }
function Spec(tmpl, args: Integer): Integer;
var params, m, n: Integer;
begin
  n := 0;
  m := CtSFirst[CtDInner[CurT]];
  while m >= 0 do begin n := n + 1; m := CtDNextInScope[m]; end;
  params := CtList(n);
  n := 0;
  m := CtSFirst[CtDInner[CurT]];
  while m >= 0 do begin CtListSet(params, n, m); n := n + 1; m := CtDNextInScope[m]; end;
  Result := CtDeclScoped(cdkClass, CtDInner[CurT], '', 0, cskClass);
  CtDName[Result] := CtDName[tmpl];
  CtDPattern[Result] := tmpl; CtDTArgs[Result] := args; CtDTParams[Result] := params;
  CtDSpecNext[Result] := CtDSpecFirst[tmpl]; CtDSpecFirst[tmpl] := Result;
end;

{ static constexpr bool value = v; in class c }
procedure Value(c: Integer; v: Boolean);
var d, e: Integer;
begin
  d := CtDecl(cdkVar, CtDInner[c], 'value', 0);
  CtDFlags[d] := CtDFlags[d] or cdfStatic or cdfConstexpr;
  CtDType[d] := CtTyCv(bl, CtCvConst);
  e := CtNode(cnkBoolLit, 0); CtNType[e] := bl; CtNIVal[e] := Ord(v);
  CtDBody[d] := e;
end;

procedure TypeMember(c, t: Integer);
var d: Integer;
begin
  d := CtDecl(cdkTypedef, CtDInner[c], 'type', 0);
  CtDType[d] := t;
end;

{ Q::value, Q dependent }
function ValueOf(q: Integer): Integer;
begin
  Result := CtNode(cnkName, 0);
  CtNStr[Result] := 'value'; CtNQual[Result] := -2; CtNType2[Result] := q; CtNDecl[Result] := -1;
end;

function NotE(e: Integer): Integer;
begin
  Result := CtNode(cnkUnary, 0); CtNOp[Result] := '!'; CtNA[Result] := e; CtNType[Result] := bl;
end;

var tmEI, tmIsInt, tmIsPtr, tmPtr, ht: Integer;

{ typename enable_if<e, int>::type }
function EnableInt(e: Integer): Integer;
begin
  Result := CtTyDependent(CtTySpecial(tmEI, L([CtArg(2, bl, e, -1, 0), TA(i32)])), 'type', -1);
end;

procedure Show(const what: AnsiString; cands, args, explicitArgs: Integer);
var r, i: Integer;
begin
  r := CxoResolve(cands, args, -1, explicitArgs, CtGlobal);
  if r < 0 then begin WriteLn('refused ', what, ': ', CxoWhy); Exit; end;
  for i := 0 to CtListLen(cands) - 1 do
    if CtDPattern[r] = CtListAt(cands, i) then begin WriteLn(what, ' ', i + 1); Exit; end;
  WriteLn('refused ', what, ': not a candidate');
end;

var T, U, f1, f2, g1, g2, k1, k2, m1, n1, n2, q1, q2, tmRq, c: Integer;
begin
  CtReset;
  CxeInstallHooks;
  i32 := CtTBuiltin[ctbInt]; i64 := CtTBuiltin[ctbLong]; bl := CtTBuiltin[ctbBool]; vd := CtTBuiltin[ctbVoid];

  { template <bool B, class T = void> struct enable_if {}; }
  tmEI := Tmpl('enable_if');
  c := CtDecl(cdkTValueParm, CtDInner[tmEI], 'B', 0); CtDIndex[c] := 0; CtDType[c] := bl;
  TP('T', 1, vd);
  PrimaryClass(tmEI);
  { template <class T> struct enable_if<true, T> { typedef T type; }; }
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, '', 0, cskTemplate);
  T := TP('T', 0, -1);
  TypeMember(Spec(tmEI, L([CtArg(2, bl, -1, -1, 1), TA(T)])), T);
  { is_int<T>: false; is_int<int>: true }
  tmIsInt := Tmpl('is_int'); TP('T', 0, -1);
  Value(PrimaryClass(tmIsInt), False);
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, '', 0, cskTemplate);
  Value(Spec(tmIsInt, L([TA(i32)])), True);
  { is_ptr<T>: false; is_ptr<T*>: true }
  tmIsPtr := Tmpl('is_ptr'); TP('T', 0, -1);
  Value(PrimaryClass(tmIsPtr), False);
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, '', 0, cskTemplate);
  T := TP('T', 0, -1);
  Value(Spec(tmIsPtr, L([TA(CtTyPtr(T))])), True);
  { struct HT { typedef long type; }; }
  ht := CtDeclScoped(cdkClass, CtGlobal, 'HT', 0, cskClass);
  TypeMember(ht, i64);
  { template <class U> using ptr = U*; }
  tmPtr := Tmpl('ptr'); U := TP('U', 0, -1);
  c := CtDecl(cdkTypedef, CtDInner[tmPtr], 'ptr', 0); CtDType[c] := CtTyPtr(U);
  CtDPattern[tmPtr] := c;
  { template <class U, class = typename U::type> using rq = int;
    (libstdc++'s __rvalue_stream_insertion_t: the SFINAE is in a default) }
  tmRq := Tmpl('rq'); U := TP('U', 0, -1); TP('', 1, CtTyDependent(U, 'type', -1));
  c := CtDecl(cdkTypedef, CtDInner[tmRq], 'rq', 0); CtDType[c] := i32;
  CtDPattern[tmRq] := c;

  f1 := Tmpl('f'); T := TP('T', 0, -1);
  Pattern(EnableInt(ValueOf(CtTySpecial(tmIsInt, L([TA(T)])))), [T]);
  f2 := Tmpl('f'); T := TP('T', 0, -1);
  Pattern(EnableInt(ValueOf(CtTySpecial(tmIsPtr, L([TA(T)])))), [T]);
  g1 := Tmpl('g'); T := TP('T', 0, -1);
  Pattern(EnableInt(ValueOf(CtTySpecial(tmIsInt, L([TA(T)])))), [T]);
  g2 := Tmpl('g'); T := TP('T', 0, -1);
  Pattern(EnableInt(NotE(ValueOf(CtTySpecial(tmIsInt, L([TA(T)]))))), [T]);
  k1 := Tmpl('k'); T := TP('T', 0, -1);
  Pattern(i32, [CtTyDependent(T, 'type', -1)]);
  k2 := Tmpl('k'); T := TP('T', 0, -1);
  Pattern(i32, [i32]);
  m1 := Tmpl('m'); T := TP('T', 0, -1);
  Pattern(i32, [CtTySpecial(tmPtr, L([TA(T)]))]);
  n1 := Tmpl('n'); T := TP('T', 0, -1); TP('', 1, CtTyDependent(T, 'type', -1));
  Pattern(i32, [T]);
  n2 := Tmpl('n'); T := TP('T', 0, -1);
  Pattern(i32, [CtTyPtr(T)]);
  q1 := Tmpl('q'); T := TP('T', 0, -1);
  Pattern(CtTySpecial(tmRq, L([TA(T)])), [T]);
  q2 := Tmpl('q'); T := TP('T', 0, -1);
  Pattern(EnableInt(ValueOf(CtTySpecial(tmIsInt, L([TA(T)])))), [T]);

  Show('f(1)', L([f1, f2]), L([PR(i32)]), -1);
  Show('f(&i)', L([f1, f2]), L([PR(CtTyPtr(i32))]), -1);
  Show('g(1)', L([g1, g2]), L([PR(i32)]), -1);
  Show('g(''c'')', L([g1, g2]), L([PR(CtTBuiltin[ctbChar])]), -1);
  Show('k<int>(0L)', L([k1, k2]), L([PR(i64)]), L([TA(i32)]));
  Show('k<HT>(0L)', L([k1, k2]), L([PR(i64)]), L([TA(CtTyClass(ht))]));
  Show('m(&i)', L([m1]), L([PR(CtTyPtr(i32))]), -1);
  Show('n(HT())', L([n1, n2]), L([PR(CtTyClass(ht))]), -1);
  Show('n(&i)', L([n1, n2]), L([PR(CtTyPtr(i32))]), -1);
  Show('q(1)', L([q1, q2]), L([PR(i32)]), -1);
  Show('q(HT())', L([q1, q2]), L([PR(CtTyClass(ht))]), -1);
end.
