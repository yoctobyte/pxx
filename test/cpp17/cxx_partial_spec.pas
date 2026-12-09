{ Class template specialization choice (compiler/cxx_template.inc) against
  g++: the template-ids of cxx_partial_spec_oracle.cpp, each instantiated
  by CxtInstantiateClass and printed as the symbol of its `id` member
  through the ABI bridge. Every specialization declares its own `id`, so
  the symbol shows which one was chosen. Lines starting `refused` are
  template-ids g++ rejects. The row compares the others, sorted, with the
  oracle's nm. }
program cxx_partial_spec;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi_bridge.inc}
{$include ../../compiler/cxx_template.inc}

var
  i32, ch, i64, vd, tmS, tmP, tmV, tmA2, tmFn, tmCb: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function TA(t: Integer): Integer; begin Result := CtArg(1, t, -1, -1, 0); end;
function VA(t: Integer; v: Int64): Integer; begin Result := CtArg(2, t, -1, -1, v); end;
function PackA(const ts: array of Integer): Integer;
var i: Integer; l: Integer;
begin
  l := CtList(Length(ts));
  for i := 0 to High(ts) do CtListSet(l, i, TA(ts[i]));
  Result := CtArg(4, l, -1, -1, 0);
end;

var CurSc: Integer;   { the template scope being declared }

{ a template parameter of the current template scope }
function TPar(const name: AnsiString; idx: Integer; pack: Boolean): Integer;
var p: Integer;
begin
  p := CtDecl(cdkTTypeParm, CurSc, name, 0);
  CtDIndex[p] := idx;
  if pack then CtDFlags[p] := cdfPack;
  Result := p;
end;

function NP(const name: AnsiString; idx, t: Integer): Integer;
begin
  Result := CtDecl(cdkTValueParm, CurSc, name, 0);
  CtDIndex[Result] := idx; CtDType[Result] := t;
end;

function TT(p: Integer): Integer; begin Result := CtTyTParam(p); end;

{ static void id(ps...) in class c }
procedure Id(c: Integer; const ps: array of Integer);
var f: Integer;
begin
  f := CtDeclScoped(cdkFunc, CtDInner[c], 'id', 0, cskFunc);
  CtDType[f] := CtTyFunc(vd, L(ps), 0, 0, 0);
  CtDFlags[f] := CtDFlags[f] or cdfStatic;
end;

{ template <...> struct name: the primary; its parameters come from TP after }
function Primary(const name: AnsiString): Integer;
begin
  Result := CtDeclScoped(cdkTemplate, CtGlobal, name, 0, cskTemplate);
  CurSc := CtDInner[Result];
end;

function PrimaryClass(tmpl: Integer): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtDInner[tmpl], CtDName[tmpl], 0, cskClass);
  CtDPattern[tmpl] := Result;
end;

{ template <params> struct name<args>: a partial (or, params empty, explicit) specialization }
procedure OpenSpec;
begin
  CurSc := CtScope(cskTemplate, CtGlobal, -1);
end;

function Spec(tmpl, params, args: Integer): Integer;
begin
  Result := CtDeclScoped(cdkClass, CurSc, '', 0, cskClass);
  CtDName[Result] := CtDName[tmpl];
  CtDPattern[Result] := tmpl; CtDTArgs[Result] := args; CtDTParams[Result] := params;
  CtDSpecNext[Result] := CtDSpecFirst[tmpl]; CtDSpecFirst[tmpl] := Result;
end;

procedure Show(const what: AnsiString; tmpl, args: Integer);
var c, m: Integer; s: AnsiString;
begin
  CxtWhy := '';
  c := CxtInstantiateClass(tmpl, args);
  if c < 0 then begin WriteLn('refused ', what, ': ', CxtWhy); Exit; end;
  m := CtSFirst[CtDInner[c]];
  while (m >= 0) and (CtDName[m] <> 'id') do m := CtDNextInScope[m];
  if m < 0 then begin WriteLn('refused ', what, ': no id'); Exit; end;
  s := CxbSymbol(m, '');
  if CxbErr <> '' then WriteLn('refused ', what, ': mangling: ', CxbErr) else WriteLn(s);
end;

var T, U, H, Tss, N: Integer;
begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; ch := CtTBuiltin[ctbChar]; i64 := CtTBuiltin[ctbLong]; vd := CtTBuiltin[ctbVoid];

  { template <class T, class U> struct S { static void id(T, U); }; }
  tmS := Primary('S'); T := TPar('T', 0, False); U := TPar('U', 1, False);
  Id(PrimaryClass(tmS), [TT(T), TT(U)]);
  { template <class T> struct S<T, T> { static void id(T); }; }
  OpenSpec; T := TPar('T', 0, False);
  Id(Spec(tmS, L([T]), L([TA(TT(T)), TA(TT(T))])), [TT(T)]);
  { template <class T, class U> struct S<T *, U> { static void id(T, U, int); }; }
  OpenSpec; T := TPar('T', 0, False); U := TPar('U', 1, False);
  Id(Spec(tmS, L([T, U]), L([TA(CtTyPtr(TT(T))), TA(TT(U))])), [TT(T), TT(U), i32]);
  { template <class T> struct S<T *, T *> { static void id(T, char); }; }
  OpenSpec; T := TPar('T', 0, False);
  Id(Spec(tmS, L([T]), L([TA(CtTyPtr(TT(T))), TA(CtTyPtr(TT(T)))])), [TT(T), ch]);
  { template <> struct S<int, char> { static void id(); }; }
  OpenSpec;
  Id(Spec(tmS, L([]), L([TA(i32), TA(ch)])), []);

  { template <class... Tss> struct P { static void id(int, int); }; }
  tmP := Primary('P'); Tss := TPar('Tss', 0, True);
  Id(PrimaryClass(tmP), [i32, i32]);
  { template <class H, class... Tss> struct P<H, Tss...> { static void id(H); }; }
  OpenSpec; H := TPar('H', 0, False); Tss := TPar('Tss', 1, True);
  Id(Spec(tmP, L([H, Tss]), L([TA(TT(H)), TA(CtTyPack(TT(Tss)))])), [TT(H)]);
  { template <class H> struct P<H, H> { static void id(H, H, H); }; }
  OpenSpec; H := TPar('H', 0, False);
  Id(Spec(tmP, L([H]), L([TA(TT(H)), TA(TT(H))])), [TT(H), TT(H), TT(H)]);

  { template <int N, class T> struct V { static void id(T); }; }
  tmV := Primary('V'); N := NP('N', 0, i32); T := TPar('T', 1, False);
  Id(PrimaryClass(tmV), [TT(T)]);
  { template <class T> struct V<0, T> { static void id(T, T); }; }
  OpenSpec; T := TPar('T', 0, False);
  Id(Spec(tmV, L([T]), L([VA(i32, 0), TA(TT(T))])), [TT(T), TT(T)]);

  { template <class Sg> struct Fn { static void id(); };
    template <class R, class... A> struct Fn<R(A...)> { static void id(R, int); };
    std::function's shape: a pack of function parameters }
  tmFn := Primary('Fn'); T := TPar('Sg', 0, False);
  Id(PrimaryClass(tmFn), []);
  OpenSpec; T := TPar('R', 0, False); Tss := TPar('A', 1, True);
  Id(Spec(tmFn, L([T, Tss]), L([TA(CtTyFunc(TT(T), L([CtTyPack(TT(Tss))]), 0, 0, 0))])), [TT(T), i32]);

  { template <bool B> struct Cb { static void id(int); };
    template <> struct Cb<true> { static void id(); };
    the explicit specialization's `true` as the parser leaves it: a literal
    node, CtAVal not set (std::__conditional's cond<true>) }
  tmCb := Primary('Cb'); N := NP('B', 0, CtTBuiltin[ctbBool]);
  Id(PrimaryClass(tmCb), [i32]);
  OpenSpec;
  H := CtNode(cnkBoolLit, 0); CtNIVal[H] := 1; CtNType[H] := CtTBuiltin[ctbBool];
  Id(Spec(tmCb, L([]), L([CtArg(2, CtTBuiltin[ctbBool], H, -1, 0)])), []);

  { template <class T, class U> struct A2 {}; A2<T, int>; A2<int, T> }
  tmA2 := Primary('A2'); T := TPar('T', 0, False); U := TPar('U', 1, False);
  Id(PrimaryClass(tmA2), []);
  OpenSpec; T := TPar('T', 0, False);
  Id(Spec(tmA2, L([T]), L([TA(TT(T)), TA(i32)])), [i32]);
  OpenSpec; T := TPar('T', 0, False);
  Id(Spec(tmA2, L([T]), L([TA(i32), TA(TT(T))])), [ch]);

  Show('S<long, char>', tmS, L([TA(i64), TA(ch)]));
  Show('S<long, long>', tmS, L([TA(i64), TA(i64)]));
  Show('S<int*, char>', tmS, L([TA(CtTyPtr(i32)), TA(ch)]));
  Show('S<int*, int*>', tmS, L([TA(CtTyPtr(i32)), TA(CtTyPtr(i32))]));
  Show('S<int, char>', tmS, L([TA(i32), TA(ch)]));
  Show('S<int*, long*>', tmS, L([TA(CtTyPtr(i32)), TA(CtTyPtr(i64))]));
  Show('P<>', tmP, L([PackA([])]));
  Show('P<int, char, long>', tmP, L([PackA([i32, ch, i64])]));
  Show('P<char, char>', tmP, L([PackA([ch, ch])]));
  Show('V<0, char>', tmV, L([VA(i32, 0), TA(ch)]));
  Show('V<3, char>', tmV, L([VA(i32, 3), TA(ch)]));
  Show('Fn<int(int, char)>', tmFn, L([TA(CtTyFunc(i32, L([i32, ch]), 0, 0, 0))]));
  Show('Fn<int()>', tmFn, L([TA(CtTyFunc(i32, L([]), 0, 0, 0))]));
  Show('Cb<true>', tmCb, L([VA(CtTBuiltin[ctbBool], 1)]));
  Show('Cb<false>', tmCb, L([VA(CtTBuiltin[ctbBool], 0)]));
  { g++: ambiguous partial specializations }
  Show('A2<int, int>', tmA2, L([TA(i32), TA(i32)]));
end.
