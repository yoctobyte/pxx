{ The Itanium mangler (compiler/cxx_abi.inc) against g++.
  Each case builds the entity of one definition in abi_mangle_oracle.cpp
  and prints its symbol; `make` sorts the output and diffs it against
  abi_mangle.expected, and when g++ is present checks that every expected
  symbol is one g++ itself emits for the oracle. }
program abi_mangle;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}

function L0: Integer; begin Result := CxaList(0); end;
function L1(a: Integer): Integer; begin Result := CxaList(1); CxaListSet(Result, 0, a); end;
function L2(a, b: Integer): Integer; begin Result := CxaList(2); CxaListSet(Result, 0, a); CxaListSet(Result, 1, b); end;
function L3(a, b, c: Integer): Integer;
begin Result := CxaList(3); CxaListSet(Result, 0, a); CxaListSet(Result, 1, b); CxaListSet(Result, 2, c); end;
function L4(a, b, c, d: Integer): Integer;
begin Result := CxaList(4); CxaListSet(Result, 0, a); CxaListSet(Result, 1, b); CxaListSet(Result, 2, c); CxaListSet(Result, 3, d); end;

function B(const code: AnsiString): Integer; begin Result := CxaTyBuiltin(code); end;
function Cls(parent: Integer; const id: AnsiString): Integer; begin Result := CxaName(parent, cxnClass, id); end;
function Fn(parent: Integer; const id: AnsiString): Integer; begin Result := CxaName(parent, cxnFunc, id); end;
function Raw(parent: Integer; const id: AnsiString): Integer; begin Result := CxaName(parent, cxnRaw, id); end;
function T(n: Integer): Integer; begin Result := CxaTyNamed(n); end;
function KT(t0: Integer): Integer; begin Result := CxaTyCV(t0, 1); end;
function AT(t0: Integer): Integer; begin Result := CxaArgType(t0); end;
function Inst(parent: Integer; const id: AnsiString; args: Integer): Integer;
begin Result := Cls(parent, id); CxaNameArgs(Result, args); end;

procedure P(const s: AnsiString); begin WriteLn(s); end;

var
  std, cxx11, nsA, nsB, X, A, W, Wi, I5, In3, gnu: Integer;
  charTraits, allocC, str, vecI, allocI, ostr: Integer;
  n, fnT, vs, ty: Integer;

begin
  std := CxaStd;
  cxx11 := CxaName(std, cxnNamespace, '__cxx11');
  CxaNameTag(cxx11, 'cxx11');
  charTraits := Inst(std, 'char_traits', L1(AT(B('c'))));
  allocC := Inst(std, 'allocator', L1(AT(B('c'))));
  str := Inst(cxx11, 'basic_string', L3(AT(B('c')), AT(T(charTraits)), AT(T(allocC))));
  allocI := Inst(std, 'allocator', L1(AT(B('i'))));
  vecI := Inst(std, 'vector', L2(AT(B('i')), AT(T(allocI))));
  ostr := Inst(std, 'basic_ostream', L2(AT(B('c')), AT(T(charTraits))));

  P(CxaMangleFunc(Fn(-1, 'f'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'f'), L3(B('i'), CxaTyPtr(B('c')), CxaTyLRef(KT(B('c')))), B('i'), 0, 0, False));

  nsA := CxaName(-1, cxnNamespace, 'a');
  nsB := CxaName(nsA, cxnNamespace, 'b');
  X := Cls(nsB, 'X');
  P(CxaMangleFunc(Fn(nsB, 'g'), L2(T(X), CxaTyPtr(T(X))), -1, 0, 0, False));
  P(CxaMangleVar(CxaName(nsB, cxnVar, 'gv'), B('i')));

  A := Cls(-1, 'A');
  P(CxaMangleFunc(Raw(A, 'C1'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Raw(A, 'C2'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Raw(A, 'D1'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Raw(A, 'D2'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Fn(A, 'm'), L0, -1, 1, 0, False));
  P(CxaMangleVar(CxaName(A, cxnVar, 's'), B('i')));
  P(CxaMangleFunc(Raw(A, 'pl'), L1(B('i')), B('i'), 0, 0, False));
  n := CxaName(A, cxnConv, ''); CxaNTy[n] := B('i');
  P(CxaMangleFunc(n, L0, B('i'), 0, 0, False));
  P(CxaMangleFunc(Fn(A, 'v'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Fn(A, 'rq'), L0, -1, 0, 2, False));
  P(CxaMangleSpecial('TV', T(A)));
  P(CxaMangleSpecial('TI', T(A)));
  P(CxaMangleSpecial('TS', T(A)));

  { template<class T> T tf(T, T*) -- the signature as declared }
  n := Fn(-1, 'tf'); CxaNameArgs(n, L1(AT(B('i'))));
  P(CxaMangleFunc(n, L2(CxaTyTParam(0), CxaTyPtr(CxaTyTParam(0))), CxaTyTParam(0), 0, 0, False));

  P(CxaMangleFunc(Fn(-1, 's1'), L1(CxaTyLRef(KT(T(str)))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'v1'), L1(CxaTyLRef(T(vecI))), T(vecI), 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 's2'), L1(CxaTyLRef(T(ostr))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'fp'), L1(CxaTyPtr(CxaTyFunc(B('v'), L1(B('i')), False))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'mp'), L1(CxaTyMemPtr(T(A), B('i'))), -1, 0, 0, False));
  fnT := CxaTyFunc(B('v'), L0, False); CxaTCV[fnT] := 1;
  P(CxaMangleFunc(Fn(-1, 'mfp'), L1(CxaTyMemPtr(T(A), fnT)), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'arr'), L1(CxaTyLRef(CxaTyArray(4, B('i')))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'rr'), L1(CxaTyRRef(T(str))), -1, 0, 0, False));

  Wi := Inst(-1, 'W', L1(AT(B('i'))));
  P(CxaMangleFunc(Fn(Wi, 'put'), L1(CxaTyLRef(KT(B('i')))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'va'), L1(B('i')), -1, 0, 0, True));

  I5 := Inst(-1, 'I', L1(CxaArgLit(B('i'), 5)));
  In3 := Inst(-1, 'I', L1(CxaArgLit(B('i'), -3)));
  P(CxaMangleFunc(Fn(-1, 'li'), L2(T(I5), T(In3)), -1, 0, 0, False));

  vs := CxaList(14);
  CxaListSet(vs, 0, B('b')); CxaListSet(vs, 1, B('x')); CxaListSet(vs, 2, B('m'));
  CxaListSet(vs, 3, B('d')); CxaListSet(vs, 4, B('e')); CxaListSet(vs, 5, B('w'));
  CxaListSet(vs, 6, B('Ds')); CxaListSet(vs, 7, B('Di')); CxaListSet(vs, 8, B('a'));
  CxaListSet(vs, 9, B('h')); CxaListSet(vs, 10, B('s')); CxaListSet(vs, 11, B('n'));
  CxaListSet(vs, 12, B('f')); CxaListSet(vs, 13, B('Dn'));
  P(CxaMangleFunc(Fn(-1, 'bt'), vs, -1, 0, 0, False));

  P(CxaMangleFunc(Fn(-1, 'f1'), L0, T(str), 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'fv'), L0,
    T(Inst(std, 'vector', L2(AT(T(str)), AT(T(Inst(std, 'allocator', L1(AT(T(str))))))))), 0, 0, False));

  n := Fn(-1, 'vt'); CxaNameArgs(n, L1(CxaArgPackOf(L2(AT(B('i')), AT(B('c'))))));
  P(CxaMangleFunc(n, L1(CxaTyPack(CxaTyTParam(0))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'al'), L1(T(allocI)), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'same'), L2(T(str), T(str)), -1, 0, 0, False));
  W := Inst(-1, 'W', L1(AT(T(X))));
  P(CxaMangleFunc(Fn(-1, 'ws'), L4(T(X), T(X), CxaTyPtr(KT(T(X))), CxaTyLRef(T(W))), -1, 0, 0, False));

  { library instantiations g++ emits for the oracle (weak) }
  P(CxaMangleFunc(Raw(vecI, 'C1'), L1(CxaTyLRef(KT(T(vecI)))), -1, 0, 0, False));
  P(CxaMangleFunc(Raw(str, 'C2'), L0, -1, 0, 0, False));
  P(CxaMangleFunc(Fn(charTraits, 'assign'), L2(CxaTyLRef(B('c')), CxaTyLRef(KT(B('c')))), -1, 0, 0, False));
  P(CxaMangleFunc(Fn(vecI, 'size'), L0, B('m'), 1, 0, False));
  { std::__uninitialized_copy_a<_InputIterator, _Sentinel, _ForwardIterator, _Tp>
      (_InputIterator, _Sentinel, _ForwardIterator, allocator<_Tp>&) -> _ForwardIterator,
    with __normal_iterator<const int*, vector<int>> twice, int*, int }
  gnu := CxaName(-1, cxnNamespace, '__gnu_cxx');
  ty := T(Inst(gnu, '__normal_iterator', L2(AT(CxaTyPtr(KT(B('i')))), AT(T(vecI)))));
  n := Fn(std, '__uninitialized_copy_a');
  CxaNameArgs(n, L4(AT(ty), AT(ty), AT(CxaTyPtr(B('i'))), AT(B('i'))));
  P(CxaMangleFunc(n, L4(CxaTyTParam(0), CxaTyTParam(1), CxaTyTParam(2),
    CxaTyLRef(T(Inst(std, 'allocator', L1(AT(CxaTyTParam(3))))))), CxaTyTParam(2), 0, 0, False));

  { local entities }
  n := CxaLocalScope(Fn(-1, 'lc'), CxaTyFunc(CxaTyPtr(B('i')), L0, False));
  P(CxaMangleVar(CxaName(n, cxnVar, 'x'), B('i')));
  P(CxaMangleFunc(Fn(-1, 'lc'), L0, -1, 0, 0, False));
  n := CxaLocalScope(Fn(-1, 'lc2'), CxaTyFunc(CxaTyPtr(B('i')), L0, False));
  P(CxaMangleVar(CxaName(n, cxnVar, 'y'), B('i')));
  vs := CxaName(n, cxnVar, 'y'); CxaNDisc[vs] := 1;
  P(CxaMangleVar(vs, B('i')));
  n := CxaLocalScope(Fn(-1, 'lc3'), CxaTyFunc(CxaTyPtr(B('i')), L1(B('i')), False));
  P(CxaMangleVar(CxaName(n, cxnVar, 's'), T(str)));
  P(CxaMangleGuard(CxaName(n, cxnVar, 's'), T(str)));
  P(CxaMangleFunc(Fn(Cls(n, 'Foo'), 'm'), L0, B('i'), 0, 0, False));

  { operators new and delete, a member template, the anonymous namespace }
  P(CxaMangleFunc(Raw(-1, 'nw'), L1(B('m')), CxaTyPtr(B('v')), 0, 0, False));
  P(CxaMangleFunc(Raw(-1, 'dl'), L1(CxaTyPtr(B('v'))), -1, 0, 0, False));
  P(CxaMangleFunc(Raw(-1, 'da'), L2(CxaTyPtr(B('v')), B('m')), -1, 0, 0, False));
  n := Fn(Cls(-1, 'C'), 'mt'); CxaNameArgs(n, L1(AT(B('l'))));
  P(CxaMangleFunc(n, L1(CxaTyTParam(0)), -1, 0, 0, False));
  n := Fn(CxaName(-1, cxnNamespace, '_GLOBAL__N_1'), 'anon'); CxaNInternal[n] := True;
  P(CxaMangleFunc(n, L0, -1, 0, 0, False));

  { a this-adjusting thunk: D : B1, B2 overrides B2::h2; B2 sits at offset 16 }
  P(CxaMangleThunk(-16, 0, Fn(Cls(-1, 'D'), 'h2'), L0, 0, 0, False));
  { literal and address template arguments, noexcept, dependent array bounds }
  ty := T(Cls(-1, 'tree_code'));
  vs := CxaList(7);
  CxaListSet(vs, 0, T(Inst(-1, 'TC', L1(CxaArgLit(ty, 2)))));
  CxaListSet(vs, 1, T(Inst(-1, 'BB', L1(CxaArgLit(B('b'), 1)))));
  CxaListSet(vs, 2, T(Inst(-1, 'BB', L1(CxaArgLit(B('b'), 0)))));
  CxaListSet(vs, 3, T(Inst(-1, 'TE', L1(CxaArgLit(T(Cls(-1, 'EC')), 3)))));
  CxaListSet(vs, 4, T(Inst(-1, 'FP', L1(CxaArgAddrOf(Fn(-1, 'fn'), CxaTyFunc(B('v'), L0, False))))));
  CxaListSet(vs, 5, T(Inst(-1, 'IP', L1(CxaArgAddrOf(CxaName(-1, cxnVar, 'gi'), -1)))));
  CxaListSet(vs, 6, T(Inst(-1, 'IP', L1(CxaArgLit(CxaTyPtr(B('i')), 0)))));
  P(CxaMangleFunc(Fn(-1, 'u1'), vs, -1, 0, 0, False));
  P(CxaMangleFunc(Fn(-1, 'fn'), L0, -1, 0, 0, False));
  fnT := CxaTyFunc(B('v'), L0, False); CxaTNoexcept[fnT] := True;
  P(CxaMangleFunc(Fn(-1, 'nx'), L1(CxaTyPtr(fnT)), -1, 0, 0, False));
  n := Fn(-1, 'arr2'); CxaNameArgs(n, L2(AT(B('c')), CxaArgLit(B('i'), 3)));
  P(CxaMangleFunc(n, L1(CxaTyLRef(CxaTyArrayDep(CxaTyTParam(1), CxaTyTParam(0)))), -1, 0, 0, False));

  { closures: in a variable's initializer (3lamM), a member's (1S1pM), a
    function body (numbered per signature); unnamed local types (Ut_, Ut0_) }
  n := CxaName(CxaName(-1, cxnVar, 'lam'), cxnLambda, ''); CxaNTy[n] := CxaTyFunc(B('i'), L1(B('i')), False);
  P(CxaMangleFunc(Raw(n, 'cl'), L1(B('i')), B('i'), 1, 0, False));
  n := CxaName(CxaName(Cls(-1, 'S'), cxnVar, 'p'), cxnLambda, ''); CxaNTy[n] := CxaTyFunc(B('i'), L0, False);
  P(CxaMangleFunc(Raw(n, 'cl'), L0, B('i'), 1, 0, False));
  P(CxaMangleFunc(Fn(n, '_FUN'), L0, B('i'), 0, 0, False));
  vs := CxaLocalScope(Fn(-1, 'lc4'), CxaTyFunc(B('i'), L0, False));
  n := CxaName(vs, cxnLambda, ''); CxaNTy[n] := CxaTyFunc(B('i'), L0, False);
  P(CxaMangleFunc(Raw(n, 'cl'), L0, B('i'), 1, 0, False));
  n := CxaName(vs, cxnLambda, ''); CxaNTy[n] := CxaTyFunc(B('i'), L1(B('l')), False);
  P(CxaMangleFunc(Raw(n, 'cl'), L1(B('l')), B('i'), 1, 0, False));
  n := CxaName(vs, cxnLambda, ''); CxaNTy[n] := CxaTyFunc(B('i'), L0, False); CxaNDisc[n] := 1;
  P(CxaMangleFunc(Raw(n, 'cl'), L0, B('i'), 1, 0, False));
  vs := CxaLocalScope(Fn(-1, 'inst'), CxaTyFunc(B('v'), L0, False));
  n := CxaName(vs, cxnUnnamed, '');
  ty := Fn(-1, 'tu'); CxaNameArgs(ty, L1(AT(T(n))));
  P(CxaMangleFunc(ty, L1(CxaTyTParam(0)), -1, 0, 0, False));
  n := CxaName(vs, cxnUnnamed, ''); CxaNDisc[n] := 1;
  ty := Fn(-1, 'tu'); CxaNameArgs(ty, L1(AT(T(n))));
  P(CxaMangleFunc(ty, L1(CxaTyTParam(0)), -1, 0, 0, False));
end.
