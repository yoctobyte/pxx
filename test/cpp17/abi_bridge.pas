{ The bridge from the C++17 model (cxx_ast.inc) to the Itanium unit
  (cxx_abi.inc): decls built the way the parser builds them get the symbols
  g++ gives the same declarations. Every line printed is also a line of
  abi_mangle.expected, whose symbols the abi_mangle row checks against g++;
  `make` diffs this output against abi_bridge.expected and checks that. }
program abi_bridge;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi_bridge.inc}

var
  i32, ch, vd, lng, nsA, nsB, X, A, d, fn, tmpl, tp, inst, body, lamVar, clo, call, std, cxx11,
  ctr, alloc, bstr, strTy, f, anonNs: Integer;

function Fn1(ret: Integer; const ps: array of Integer; flags, cv: Integer): Integer;
var l, i: Integer;
begin
  l := CtList(Length(ps));
  for i := 0 to High(ps) do CtListSet(l, i, ps[i]);
  Result := CtTyFunc(ret, l, flags, cv, 0);
end;

function Func(scope: Integer; const name: AnsiString; ty: Integer): Integer;
begin
  Result := CtDeclScoped(cdkFunc, scope, name, 0, cskFunc);
  CtDType[Result] := ty;
end;

function Cls(scope: Integer; const name: AnsiString): Integer;
begin
  Result := CtDeclScoped(cdkClass, scope, name, 0, cskClass);
end;

function TypeArg(t: Integer): Integer;
begin
  Result := CtArg(1, t, -1, -1, 0);
end;

function Args1(a: Integer): Integer;
begin
  Result := CtList(1); CtListSet(Result, 0, a);
end;

procedure P(d: Integer; const variant: AnsiString);
var s: AnsiString;
begin
  s := CxbSymbol(d, variant);
  if CxbErr <> '' then WriteLn('refused: ', CxbErr) else WriteLn(s);
end;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; ch := CtTBuiltin[ctbChar]; vd := CtTBuiltin[ctbVoid];
  lng := CtTBuiltin[ctbLong];

  { int f(int, char *, const char &) }
  P(Func(CtGlobal, 'f', Fn1(i32, [i32, CtTyPtr(ch), CtTyLRef(CtTyCv(ch, CtCvConst))], 0, 0)), '');

  { namespace a { namespace b { struct X {}; void g(X, X *); int gv; } } }
  nsA := CtDeclScoped(cdkNamespace, CtGlobal, 'a', 0, cskNamespace);
  nsB := CtDeclScoped(cdkNamespace, CtDInner[nsA], 'b', 0, cskNamespace);
  X := Cls(CtDInner[nsB], 'X');
  P(Func(CtDInner[nsB], 'g', Fn1(vd, [CtTyClass(X), CtTyPtr(CtTyClass(X))], 0, 0)), '');
  d := CtDecl(cdkVar, CtDInner[nsB], 'gv', 0); CtDType[d] := i32;
  P(d, '');

  { struct A { A(); ~A(); void m() const; static int s; int operator+(int); operator int(); } }
  A := Cls(CtGlobal, 'A');
  d := Func(CtDInner[A], 'A', Fn1(vd, [], 0, 0)); CtDFlags[d] := cdfCtor;
  P(d, ''); P(d, '2');
  d := Func(CtDInner[A], '~A', Fn1(vd, [], 0, 0)); CtDFlags[d] := cdfDtor;
  P(d, '');
  P(Func(CtDInner[A], 'm', Fn1(vd, [], 0, CtCvConst)), '');
  d := CtDecl(cdkVar, CtDInner[A], 's', 0); CtDType[d] := i32; CtDFlags[d] := cdfStatic;
  P(d, '');
  d := Func(CtDInner[A], 'operator+', Fn1(i32, [i32], 0, 0)); CtDFlags[d] := cdfOperator;
  P(d, '');
  d := Func(CtDInner[A], 'operator int', Fn1(i32, [], 0, 0)); CtDFlags[d] := cdfConv;
  P(d, '');

  { template <class T> T tf(T, T *); template int tf<int>(int, int *); }
  tmpl := CtDeclScoped(cdkTemplate, CtGlobal, 'tf', 0, cskTemplate);
  tp := CtDecl(cdkTTypeParm, CtDInner[tmpl], 'T', 0); CtDIndex[tp] := 0;
  fn := Func(CtDInner[tmpl], 'tf', Fn1(CtTyTParam(tp), [CtTyTParam(tp), CtTyPtr(CtTyTParam(tp))], 0, 0));
  CtDPattern[tmpl] := fn;
  inst := Func(CtGlobal, 'tf', Fn1(i32, [i32, CtTyPtr(i32)], 0, 0));
  CtDPattern[inst] := tmpl; CtDTArgs[inst] := Args1(TypeArg(i32)); CtDFlags[inst] := cdfInstantiated;
  P(inst, '');

  { int *lc() { static int x; ... } }
  f := Func(CtGlobal, 'lc', Fn1(CtTyPtr(i32), [], 0, 0));
  body := CtScope(cskBlock, CtDInner[f], -1);
  d := CtDecl(cdkVar, body, 'x', 0); CtDType[d] := i32; CtDFlags[d] := cdfStatic;
  P(d, '');

  { auto lam = [](int x) { return x; }; -- the closure's operator() }
  lamVar := CtDecl(cdkVar, CtGlobal, 'lam', 0);
  clo := Cls(CtGlobal, ''); CtDFlags[clo] := cdfClosure; CtDSeq[clo] := 0; CtDLambdaCtx[clo] := lamVar;
  CtDType[lamVar] := CtTyClass(clo);
  call := Func(CtDInner[clo], 'operator()', Fn1(i32, [i32], 0, CtCvConst)); CtDFlags[call] := cdfOperator;
  P(call, '');

  { std::string f1(); -- std::__cxx11 carries abi_tag("cxx11") }
  std := CtDeclScoped(cdkNamespace, CtGlobal, 'std', 0, cskNamespace);
  cxx11 := CtDeclScoped(cdkNamespace, CtDInner[std], '__cxx11', 0, cskNamespace);
  CtDAbiTags[cxx11] := 'cxx11';
  ctr := Cls(CtDInner[std], 'char_traits');
  alloc := Cls(CtDInner[std], 'allocator');
  bstr := Cls(CtDInner[cxx11], 'basic_string');
  tp := CtList(3);
  CtListSet(tp, 0, TypeArg(ch));
  CtListSet(tp, 1, TypeArg(CtTySpecial(ctr, Args1(TypeArg(ch)))));
  CtListSet(tp, 2, TypeArg(CtTySpecial(alloc, Args1(TypeArg(ch)))));
  strTy := CtTySpecial(bstr, tp);
  P(Func(CtGlobal, 'f1', Fn1(strTy, [], 0, 0)), '');
  P(Func(CtGlobal, 'same', Fn1(vd, [strTy, strTy], 0, 0)), '');

  { namespace { void anon() {} } }
  anonNs := CtDeclScoped(cdkNamespace, CtGlobal, '', 0, cskNamespace);
  P(Func(CtDInner[anonNs], 'anon', Fn1(vd, [], 0, 0)), '');

  { extern "C" void cfun(long); int main(); }
  d := Func(CtGlobal, 'cfun', Fn1(vd, [lng], 0, 0)); CtDFlags[d] := cdfExternC;
  P(d, '');
  P(Func(CtGlobal, 'main', Fn1(i32, [], 0, 0)), '');

  WriteLn(CxbVtableSymbol(A));
end.
