{ Template argument deduction (compiler/cxx_template.inc) against g++: the
  calls of cxx_template_oracle.cpp, resolved by CxoResolve (which deduces
  and specializes), each printed as its specialization's symbol through
  the ABI bridge. Every symbol must be one g++ emits for the oracle; lines
  starting `refused` are calls g++ rejects. }
program cxx_template;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi_bridge.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}

var
  i32, ch, dbl, i64, vd, cci, tmplW, patW, instWc, instWl, dDW, d, prm: Integer;
  t1, t2, t3, t4, t5, t6, t7, t8, t9, t11, t12: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function Arg(kind, t, cat: Integer; v: Int64): Integer;
begin
  Result := CtNode(kind, 0);
  CtNType[Result] := t; CtNCat[Result] := cat; CtNIVal[Result] := v;
end;

function LV(t: Integer): Integer; begin Result := Arg(cnkName, t, ccLvalue, 0); end;
function PR(t: Integer): Integer; begin Result := Arg(cnkIntLit, t, ccPrvalue, 1); end;

var CurT: Integer;   { the template being declared }

{ template <class Names...> : opens the template, returns its type parameters' types }
function Tmpl(const name: AnsiString): Integer;
begin
  CurT := CtDeclScoped(cdkTemplate, CtGlobal, name, 0, cskTemplate);
  Result := CurT;
end;

function TP(const name: AnsiString; idx: Integer; pack: Boolean): Integer;
var p: Integer;
begin
  p := CtDecl(cdkTTypeParm, CtDInner[CurT], name, 0);
  CtDIndex[p] := idx;
  if pack then CtDFlags[p] := cdfPack;
  Result := CtTyTParam(p);
end;

{ the templated function: tmpl's pattern }
procedure Pattern(ret: Integer; const ps: array of Integer);
var f: Integer;
begin
  f := CtDeclScoped(cdkFunc, CtDInner[CurT], CtDName[CurT], 0, cskFunc);
  CtDType[f] := CtTyFunc(ret, L(ps), 0, 0, 0);
  CtDPattern[CurT] := f;
end;

{ sema's [over.over] stand-in: the template in overload set n (a list in
  CtNList) whose specialization has function type target }
function TestAddrOf(n, target: Integer): Integer;
var i, d, a: Integer;
begin
  Result := -1;
  for i := 0 to CtListLen(CtNList[n]) - 1 do begin
    d := CtListAt(CtNList[n], i);
    if CtDKind[d] = cdkTemplate then begin
      a := CxtDeduceFromType(d, -1, target);
      if a >= 0 then Result := CxtSpecialize(d, a);
    end else if CtDType[d] = target then Result := d;
  end;
end;

procedure CallSet(const what: AnsiString; cands, args, explicitArgs: Integer);
var r: Integer; s: AnsiString;
begin
  r := CxoResolve(cands, args, -1, explicitArgs, CtGlobal);
  if r < 0 then begin WriteLn('refused ', what, ': ', CxoWhy); Exit; end;
  s := CxbSymbol(r, '');
  if CxbErr <> '' then WriteLn('refused ', what, ': mangling: ', CxbErr) else WriteLn(s);
end;

procedure Call(const what: AnsiString; tmpl, args, explicitArgs: Integer);
begin
  CallSet(what, L([tmpl]), args, explicitArgs);
end;

var T, U, Ts, po1, po2, pw1, pw2, pr1, pr2, cq, sc: Integer;
begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; ch := CtTBuiltin[ctbChar]; dbl := CtTBuiltin[ctbDouble];
  i64 := CtTBuiltin[ctbLong]; vd := CtTBuiltin[ctbVoid];
  cci := CtTyCv(ch, CtCvConst);

  t1 := Tmpl('t1'); T := TP('T', 0, False); Pattern(vd, [T]);
  t2 := Tmpl('t2'); T := TP('T', 0, False); Pattern(vd, [CtTyLRef(CtTyCv(T, CtCvConst))]);
  t3 := Tmpl('t3'); T := TP('T', 0, False); Pattern(vd, [CtTyPtr(T)]);
  t4 := Tmpl('t4'); T := TP('T', 0, False); Pattern(vd, [CtTyRRef(T)]);
  t5 := Tmpl('t5'); T := TP('T', 0, False); U := TP('U', 1, False); Pattern(vd, [T, U]);
  t6 := Tmpl('t6'); Ts := TP('Ts', 0, True); Pattern(vd, [CtTyPack(Ts)]);
  { template <class T> struct W {}; W<char>; struct DW : W<long> {} }
  tmplW := Tmpl('W'); T := TP('T', 0, False);
  patW := CtDeclScoped(cdkClass, CtDInner[tmplW], 'W', 0, cskClass); CtDPattern[tmplW] := patW;
  instWc := CxtInstantiateClass(tmplW, L([CtArg(1, ch, -1, -1, 0)]));
  instWl := CxtInstantiateClass(tmplW, L([CtArg(1, i64, -1, -1, 0)]));
  dDW := CtDeclScoped(cdkClass, CtGlobal, 'DW', 0, cskClass);
  CtDBases[dDW] := L([CtBase(CtTyClass(instWl), ctaPublic, False)]);
  t7 := Tmpl('t7'); T := TP('T', 0, False); Pattern(vd, [CtTySpecial(tmplW, L([CtArg(1, T, -1, -1, 0)]))]);
  t8 := Tmpl('t8'); T := TP('T', 0, False);
  Pattern(vd, [CtTyLRef(CtTyCv(CtTySpecial(tmplW, L([CtArg(1, T, -1, -1, 0)])), CtCvConst))]);
  t9 := Tmpl('t9'); T := TP('T', 0, False); Pattern(vd, [T, T]);
  { template <class T = int> void t11(T * = nullptr) }
  t11 := Tmpl('t11'); T := TP('T', 0, False); CtDType[CtTDecl[T]] := i32;
  Pattern(vd, [CtTyPtr(T)]);
  prm := CtDecl(cdkParam, CtDInner[CtDPattern[t11]], 'p', 0);
  CtDBody[prm] := Arg(cnkNullptr, CtTBuiltin[ctbNullptr], ccPrvalue, 0);
  t12 := Tmpl('t12'); T := TP('T', 0, False); Pattern(T, [i32]);

  Call('t1(1)', t1, L([PR(i32)]), -1);
  Call('t1(ci)', t1, L([LV(CtTyCv(i32, CtCvConst))]), -1);
  Call('t1(arr)', t1, L([LV(CtTyArray(i32, 3))]), -1);
  Call('t1("s")', t1, L([Arg(cnkStrLit, CtTyArray(cci, 2), ccLvalue, 0)]), -1);
  Call('t2(ci)', t2, L([LV(CtTyCv(i32, CtCvConst))]), -1);
  Call('t2(arr)', t2, L([LV(CtTyArray(i32, 3))]), -1);
  Call('t3(&i)', t3, L([PR(CtTyPtr(i32))]), -1);
  Call('t3(&ci)', t3, L([PR(CtTyPtr(CtTyCv(i32, CtCvConst)))]), -1);
  Call('t4(i)', t4, L([LV(i32)]), -1);
  Call('t4(1)', t4, L([PR(i32)]), -1);
  Call('t5(1, c)', t5, L([PR(i32), PR(ch)]), -1);
  Call('t6(1, 2.0, c)', t6, L([PR(i32), PR(dbl), PR(ch)]), -1);
  Call('t6()', t6, L([]), -1);
  Call('t7(wc)', t7, L([LV(CtTyClass(instWc))]), -1);
  Call('t8(dw)', t8, L([LV(CtTyClass(dDW))]), -1);
  Call('t9(1, 2)', t9, L([PR(i32), PR(i32)]), -1);
  Call('t11()', t11, L([]), -1);
  Call('t12<double>(1)', t12, L([PR(i32)]), L([CtArg(1, dbl, -1, -1, 0)]));
  { partial ordering: the more specialized template wins }
  po1 := Tmpl('po'); T := TP('T', 0, False); Pattern(i32, [T]);
  po2 := Tmpl('po'); T := TP('T', 0, False); Pattern(i32, [CtTyPtr(T)]);
  CallSet('po(&i)', L([po1, po2]), L([PR(CtTyPtr(i32))]), -1);
  pw1 := Tmpl('pw'); T := TP('T', 0, False); Pattern(i32, [T]);
  pw2 := Tmpl('pw'); T := TP('T', 0, False); Pattern(i32, [CtTySpecial(tmplW, L([CtArg(1, T, -1, -1, 0)]))]);
  CallSet('pw(wc)', L([pw1, pw2]), L([LV(CtTyClass(instWc))]), -1);
  pr1 := Tmpl('pr'); T := TP('T', 0, False); Pattern(i32, [CtTyLRef(T)]);
  pr2 := Tmpl('pr'); T := TP('T', 0, False); Pattern(i32, [CtTyLRef(CtTyCv(T, CtCvConst))]);
  CallSet('pr(ci)', L([pr1, pr2]), L([LV(CtTyCv(i32, CtCvConst))]), -1);
  { const T* from int[3] (decayed) and from const int*: a qualification conversion }
  cq := Tmpl('cq'); T := TP('T', 0, False);
  Pattern(i32, [CtTyPtr(CtTyCv(T, CtCvConst)), i32, CtTyLRef(CtTyCv(T, CtCvConst))]);
  Call('cq(arr, 3, 10)', cq, L([LV(CtTyArray(i32, 3)), PR(i32), PR(i32)]), -1);
  Call('cq(&ci, 1, 2)', cq, L([PR(CtTyPtr(CtTyCv(i32, CtCvConst))), PR(i32), PR(i32)]), -1);
  { a non-type parameter's default (parser: CtDBody), and an explicit
    value argument as a template-id leaves it (no type, a literal node) }
  sc := Tmpl('scaled'); T := TP('T', 0, False);
  d := CtDecl(cdkTValueParm, CtDInner[sc], 'S', 0); CtDIndex[d] := 1; CtDType[d] := i32;
  CtDBody[d] := Arg(cnkIntLit, i32, ccPrvalue, 10);
  Pattern(T, [T]);
  Call('scaled(4)', sc, L([PR(i32)]), -1);
  Call('scaled<int, 3>(4)', sc, L([PR(i32)]), L([CtArg(1, i32, -1, -1, 0), CtArg(2, -1, Arg(cnkIntLit, i32, ccPrvalue, 3), -1, 3)]));
  { Vec<int, 8>::id, the 8 as the parser leaves it }
  sc := Tmpl('Vec'); T := TP('T', 0, False);
  d := CtDecl(cdkTValueParm, CtDInner[sc], 'N', 0); CtDIndex[d] := 1; CtDType[d] := i32;
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'Vec', 0, cskClass); CtDPattern[sc] := d;
  prm := CtDeclScoped(cdkFunc, CtDInner[d], 'id', 0, cskFunc);
  CtDType[prm] := CtTyFunc(vd, L([]), 0, 0, 0); CtDFlags[prm] := CtDFlags[prm] or cdfStatic;
  d := CxtInstantiateClass(sc, L([CtArg(1, i32, -1, -1, 0), CtArg(2, -1, Arg(cnkIntLit, i32, ccPrvalue, 8), -1, 8)]));
  prm := CtSFirst[CtDInner[d]];
  WriteLn(CxbSymbol(prm, ''));
  { a template declared, then defined with other parameter names (libstdc++'s
    bits/algorithmfwd.h): one template, the definition chosen }
  sc := Tmpl('rd'); T := TP('R', 0, False); U := TP('C', 1, False); Pattern(i32, [T, T, U]);
  d := sc;
  sc := Tmpl('rd'); T := TP('Iter', 0, False); U := TP('Cmp', 1, False); Pattern(i32, [T, T, U]);
  CtDBody[CtDPattern[sc]] := Arg(cnkCompound, -1, ccPrvalue, 0);
  CallSet('rd(arr, arr + 2, 3)', L([d, sc]), L([LV(CtTyArray(i32, 3)), PR(CtTyPtr(i32)), PR(i32)]), -1);
  prm := CxoResolve(L([d, sc]), L([LV(CtTyArray(i32, 3)), PR(CtTyPtr(i32)), PR(i32)]), -1, -1, CtGlobal);
  if (prm >= 0) and (CtDPattern[prm] <> sc) then WriteLn('refused rd: the declaration without the body was chosen');
  { auto mk(int k) { struct L { ... int get(); }; return L{k}; }: mk's deduced
    return type is its own local class, so naming L must not need mk's
    return type (it is not in mk's encoding) }
  d := CtDeclScoped(cdkFunc, CtGlobal, 'mk', 0, cskFunc);
  sc := CtScope(cskBlock, CtDInner[d], -1);
  prm := CtDeclScoped(cdkClass, sc, 'L', 0, cskClass);
  CtDType[d] := CtTyFunc(CtTyClass(prm), L([i32]), 0, 0, 0);
  prm := CtDeclScoped(cdkFunc, CtDInner[prm], 'get', 0, cskFunc);
  CtDType[prm] := CtTyFunc(i32, L([]), 0, 0, 0);
  WriteLn(CxbSymbol(prm, ''));
  { libstdc++'s __normal_iterator operator!= pair: It<I, C> has a member
    typedef tr<I>, and tr has a partial specialization. Partial ordering
    substitutes synthesized types into It, which instantiates tr<S0> and so
    picks among tr's specializations by deduction; that must not disturb
    the ordering's own deduction. The (I, C) template is more specialized. }
  sc := Tmpl('tr'); T := TP('I', 0, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'tr', 0, cskClass); CtDPattern[sc] := d;
  prm := CtDecl(cdkTypedef, CtDInner[d], 'value_type', 0); CtDType[prm] := CtTyDependent(T, 'value_type', -1);
  t1 := CtScope(cskTemplate, CtGlobal, -1);
  t2 := CtDecl(cdkTTypeParm, t1, 'I', 0); CtDIndex[t2] := 0;
  d := CtDeclScoped(cdkClass, t1, '', 0, cskClass); CtDName[d] := 'tr';
  CtDPattern[d] := sc; CtDTArgs[d] := L([CtArg(1, CtTyPtr(CtTyTParam(t2)), -1, -1, 0)]); CtDTParams[d] := L([t2]);
  CtDSpecNext[d] := CtDSpecFirst[sc]; CtDSpecFirst[sc] := d;
  prm := CtDecl(cdkTypedef, CtDInner[d], 'value_type', 0); CtDType[prm] := CtTyTParam(t2);
  t3 := sc;
  sc := Tmpl('It'); T := TP('I', 0, False); U := TP('C', 1, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'It', 0, cskClass); CtDPattern[sc] := d;
  prm := CtDecl(cdkTypedef, CtDInner[d], 'tt', 0); CtDType[prm] := CtTySpecial(t3, L([CtArg(1, T, -1, -1, 0)]));
  prm := CtDecl(cdkField, CtDInner[d], 'p', 0); CtDType[prm] := T;
  t4 := sc;
  d := CtDeclScoped(cdkClass, CtGlobal, 'Cn', 0, cskClass);
  t5 := CxtInstantiateClass(t4, L([CtArg(1, CtTyPtr(i32), -1, -1, 0), CtArg(1, CtTyClass(d), -1, -1, 0)]));
  po1 := Tmpl('ne'); T := TP('Lt', 0, False); U := TP('Rt', 1, False); Ts := TP('C', 2, False);
  Pattern(i32, [CtTyLRef(CtTyCv(CtTySpecial(t4, L([CtArg(1, T, -1, -1, 0), CtArg(1, Ts, -1, -1, 0)])), CtCvConst)),
                CtTyLRef(CtTyCv(CtTySpecial(t4, L([CtArg(1, U, -1, -1, 0), CtArg(1, Ts, -1, -1, 0)])), CtCvConst))]);
  po2 := Tmpl('ne'); T := TP('I', 0, False); U := TP('C', 1, False);
  Pattern(i32, [CtTyLRef(CtTyCv(CtTySpecial(t4, L([CtArg(1, T, -1, -1, 0), CtArg(1, U, -1, -1, 0)])), CtCvConst)),
                CtTyLRef(CtTyCv(CtTySpecial(t4, L([CtArg(1, T, -1, -1, 0), CtArg(1, U, -1, -1, 0)])), CtCvConst))]);
  CallSet('ne(ia, ib)', L([po1, po2]), L([LV(CtTyClass(t5)), LV(CtTyClass(t5))]), -1);
  { [temp.deduct.funcaddr]: W<char> &(*p)(W<char> &) = el; deduces T = char
    from the target type; a target no specialization has is refused }
  sc := Tmpl('el'); T := TP('T', 0, False);
  Pattern(CtTyLRef(CtTySpecial(tmplW, L([CtArg(1, T, -1, -1, 0)]))), [CtTyLRef(CtTySpecial(tmplW, L([CtArg(1, T, -1, -1, 0)])))]);
  prm := CxtDeduceFromType(sc, -1, CtTyFunc(CtTyLRef(CtTyClass(instWc)), L([CtTyLRef(CtTyClass(instWc))]), 0, 0, 0));
  if prm < 0 then WriteLn('refused el: ', CxtWhy) else WriteLn(CxbSymbol(CxtSpecialize(sc, prm), ''));
  prm := CxtDeduceFromType(sc, -1, CtTyFunc(CtTyLRef(CtTyClass(instWc)), L([CtTyLRef(CtTyClass(instWl))]), 0, 0, 0));
  if prm < 0 then WriteLn('refused el mixed: ', CxtWhy) else WriteLn(CxbSymbol(CxtSpecialize(sc, prm), ''));
  { sh(el): the overload set el is viable for sh's pointer-to-function
    parameter (through the [over.over] hook), not for int }
  CxoAddrOfHook := @TestAddrOf;
  t1 := CtDecl(cdkFunc, CtGlobal, 'sh', 0);
  CtDType[t1] := CtTyFunc(i32, L([CtTyPtr(CtTyFunc(CtTyLRef(CtTyClass(instWc)), L([CtTyLRef(CtTyClass(instWc))]), 0, 0, 0))]), 0, 0, 0);
  t2 := CtDecl(cdkFunc, CtGlobal, 'sh', 0); CtDType[t2] := CtTyFunc(i32, L([i32]), 0, 0, 0);
  prm := Arg(cnkName, -1, ccLvalue, 0); CtNList[prm] := L([sc]);
  CallSet('sh(el)', L([t1, t2]), L([prm]), -1);
  CxoAddrOfHook := nil;
  { twice<short>(5): T is given, so the parameter is not deduced from and
    5 converts to short ([temp.arg.explicit]/6) }
  sc := Tmpl('twice'); T := TP('T', 0, False); Pattern(T, [T]);
  Call('twice<short>(5)', sc, L([PR(i32)]), L([CtArg(1, CtTBuiltin[ctbShort], -1, -1, 0)]));
  { basic_ostream's operator<<(ostream<C,T>&, const char*) against the
    (ostream<char,T>&, const char*) overload: the second is more specialized,
    since Os<char, T> must not deduce from Os<S0, S1> (a template argument
    with nothing to deduce is compared exactly) }
  sc := Tmpl('Os'); T := TP('C', 0, False); U := TP('T', 1, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'Os', 0, cskClass); CtDPattern[sc] := d;
  t6 := sc;
  t7 := CxtInstantiateClass(t6, L([CtArg(1, ch, -1, -1, 0), CtArg(1, i32, -1, -1, 0)]));
  po1 := Tmpl('ins'); T := TP('C', 0, False); U := TP('T', 1, False);
  Pattern(i32, [CtTyLRef(CtTySpecial(t6, L([CtArg(1, T, -1, -1, 0), CtArg(1, U, -1, -1, 0)]))), CtTyPtr(CtTyCv(ch, CtCvConst))]);
  po2 := Tmpl('ins'); T := TP('T', 0, False);
  Pattern(i32, [CtTyLRef(CtTySpecial(t6, L([CtArg(1, ch, -1, -1, 0), CtArg(1, T, -1, -1, 0)]))), CtTyPtr(CtTyCv(ch, CtCvConst))]);
  CallSet('ins(os, "x")', L([po1, po2]), L([LV(CtTyClass(t7)), PR(CtTyPtr(CtTyCv(ch, CtCvConst)))]), -1);
  { ob << 42: Ob<char>'s member operator<<(int) against a free
    template <class O, class T> int operator<<(O&&, const T&) (libstdc++'s
    rvalue stream insertion): both exact, and the member of a class
    template instance is not a template specialization, so it wins }
  sc := Tmpl('Ob'); T := TP('C', 0, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'Ob', 0, cskClass); CtDPattern[sc] := d;
  prm := CtDeclScoped(cdkFunc, CtDInner[d], 'operator<<', 0, cskFunc);
  CtDType[prm] := CtTyFunc(i32, L([i32]), 0, 0, 0); CtDFlags[prm] := cdfOperator;
  t9 := CxtInstantiateClass(sc, L([CtArg(1, ch, -1, -1, 0)]));
  po1 := CtLookupHere(CtDInner[t9], 'operator<<');
  po2 := Tmpl('operator<<'); T := TP('O', 0, False); U := TP('T', 1, False);
  Pattern(i32, [CtTyRRef(T), CtTyLRef(CtTyCv(U, CtCvConst))]);
  CallSet('ob << 42', L([po1, po2]), L([LV(CtTyClass(t9)), PR(i32)]), -1);
  { om.put(5, 'c'): template <class C> struct Om { template <class V> int
    put(V, C); }. The instance's member template is a clone whose pattern
    is the member template; deduction sees put's type with C = char
    (libstdc++'s basic_ostream::_M_insert<long>) }
  sc := Tmpl('Om'); T := TP('C', 0, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'Om', 0, cskClass); CtDPattern[sc] := d;
  prm := CtDeclScoped(cdkTemplate, CtDInner[d], 'put', 0, cskTemplate);
  CurT := prm; U := TP('V', 0, False); CtDDepth[CtTDecl[U]] := 1;
  t9 := CtDeclScoped(cdkFunc, CtDInner[prm], 'put', 0, cskFunc);
  CtDType[t9] := CtTyFunc(i32, L([U, T]), 0, 0, 0); CtDPattern[prm] := t9;
  t9 := CxtInstantiateClass(sc, L([CtArg(1, ch, -1, -1, 0)]));
  po1 := CtLookupHere(CtDInner[t9], 'put');
  po2 := CxtDeduce(po1, -1, L([PR(i32), PR(ch)]));
  if po2 < 0 then WriteLn('refused om.put(5, c): ', CxtWhy)
  else WriteLn(CxbSymbol(CxtSpecialize(po1, po2), ''));
  { auto gl = [](auto y) { return y * 2; }; gl(3); gl(1.5);
    a generic lambda: operator() is a member template with an invented
    parameter; the closure is UlT_E_, the return type auto (Da) }
  d := CtDecl(cdkVar, CtGlobal, 'gl', 0);
  t8 := CtDeclScoped(cdkClass, CtGlobal, '', 0, cskClass);
  CtDFlags[t8] := cdfClosure; CtDSeq[t8] := 0; CtDLambdaCtx[t8] := d; CtDType[d] := CtTyClass(t8);
  sc := CtDeclScoped(cdkTemplate, CtDInner[t8], 'operator()', 0, cskTemplate);
  CurT := sc; T := TP('auto:1', 0, False);
  prm := CtDeclScoped(cdkFunc, CtDInner[sc], 'operator()', 0, cskFunc);
  CtDType[prm] := CtTyFunc(CtTyAuto(False), L([T]), 0, CtCvConst, 0); CtDFlags[prm] := cdfOperator;
  CtDPattern[sc] := prm;
  WriteLn(CxbSymbol(CxtSpecialize(sc, L([CtArg(1, i32, -1, -1, 0)])), ''));
  WriteLn(CxbSymbol(CxtSpecialize(sc, L([CtArg(1, dbl, -1, -1, 0)])), ''));
  { template <class C> struct Ox { struct sentry { static int id(C); };
    int put(C); }: Ox<char> has its own sentry, and inside Ox<char>'s
    members the pattern's sentry means it }
  sc := Tmpl('Ox'); T := TP('C', 0, False);
  d := CtDeclScoped(cdkClass, CtDInner[sc], 'Ox', 0, cskClass); CtDPattern[sc] := d;
  t8 := CtDeclScoped(cdkClass, CtDInner[d], 'sentry', 0, cskClass);
  prm := CtDeclScoped(cdkFunc, CtDInner[t8], 'id', 0, cskFunc);
  CtDType[prm] := CtTyFunc(i32, L([T]), 0, 0, 0); CtDFlags[prm] := cdfStatic;
  prm := CtDeclScoped(cdkFunc, CtDInner[d], 'put', 0, cskFunc);
  CtDType[prm] := CtTyFunc(i32, L([T]), 0, 0, 0);
  t9 := CxtInstantiateClass(sc, L([CtArg(1, ch, -1, -1, 0)]));
  prm := CtLookupHere(CtDInner[t9], 'sentry');
  if (prm < 0) or (prm = t8) then WriteLn('refused Ox<char>::sentry: not instantiated')
  else WriteLn(CxbSymbol(CtLookupHere(CtDInner[prm], 'id'), ''));
  CxtPushCtx(CxtParams(sc), L([CtArg(1, ch, -1, -1, 0)]));
  if CxtSubstType(CtTyClass(t8)) <> CtTyClass(prm) then WriteLn('refused sentry in Ox<char>: the pattern''s');
  CxtPopCtx;
  { g++ refuses: T deduced as both int and char }
  Call('t9(1, c)', t9, L([PR(i32), PR(ch)]), -1);
end.
