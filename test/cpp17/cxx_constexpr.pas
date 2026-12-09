{ Constant evaluation (compiler/cxx_constexpr.inc) against g++: the
  expressions of cxx_constexpr_oracle.cpp, built as sema leaves them (typed,
  with the usual arithmetic conversions as implicit casts), and their
  values. Lines starting `refused` are not constant expressions (g++
  rejects them in a constexpr initializer); the row compares the others
  with the oracle's output. }
program cxx_constexpr;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}
{$include ../../compiler/cxx_constexpr.inc}

var
  i32, u32, uch, bl, ld, dbl, lastK: Integer;

function Typed(n, t, cat: Integer): Integer;
begin
  CtNType[n] := t; CtNCat[n] := cat; Result := n;
end;

function IntLit(v: Int64; t: Integer): Integer;
begin
  Result := Typed(CtNode(cnkIntLit, 0), t, ccPrvalue); CtNIVal[Result] := v;
end;

function Bin(const op: AnsiString; a, b, t: Integer): Integer;
begin
  Result := Typed(CtNode(cnkBinary, 0), t, ccPrvalue);
  CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b;
end;

function Un(const op: AnsiString; a, t: Integer; postfix: Boolean): Integer;
begin
  Result := Typed(CtNode(cnkUnary, 0), t, ccPrvalue);
  CtNOp[Result] := op; CtNA[Result] := a;
  if postfix then CtNIVal[Result] := 1;
end;

function Cast(t, a: Integer): Integer;
begin
  Result := Typed(CtNode(cnkCast, 0), t, ccPrvalue); CtNA[Result] := a; CtNIVal[Result] := 6;
end;

function Name(d: Integer): Integer;
begin
  Result := Typed(CtNode(cnkName, 0), CtDType[d], ccLvalue);
  CtNDecl[Result] := d; CtNStr[Result] := CtDName[d];
end;

function Cond(c, a, b, t: Integer): Integer;
begin
  Result := Typed(CtNode(cnkCond, 0), t, ccPrvalue);
  CtNA[Result] := c; CtNB[Result] := a; CtNC[Result] := b;
end;

function Asg(const op: AnsiString; a, b: Integer): Integer;
begin
  Result := Typed(CtNode(cnkAssign, 0), CtNType[a], ccLvalue);
  CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b;
end;

function Stmt(kind, a: Integer): Integer;
begin
  Result := CtNode(kind, 0); CtNA[Result] := a;
end;

{ a block of statements }
function Block(const ss: array of Integer): Integer;
var i, last: Integer;
begin
  Result := CtNode(cnkCompound, 0);
  last := -1;
  for i := 0 to High(ss) do CtAddKid(Result, ss[i], last);
end;

{ `T name = init;` in scope sc: the declaration statement and (via d) its decl }
function VarDecl(sc: Integer; const nm: AnsiString; t, init: Integer; var d: Integer): Integer;
var vd, last: Integer;
begin
  d := CtDecl(cdkVar, sc, nm, 0); CtDType[d] := t;
  vd := CtNode(cnkVarDecl, 0); CtNDecl[vd] := d; CtNA[vd] := init;
  Result := CtNode(cnkDeclStmt, 0);
  last := -1; CtAddKid(Result, vd, last);
end;

function Call(f: Integer; const args: array of Integer): Integer;
var i, last: Integer;
begin
  Result := Typed(CtNode(cnkCall, 0), CtTSub[CtDType[f]], ccPrvalue);
  CtNDecl[Result] := f;
  last := -1;
  for i := 0 to High(args) do CtAddKid(Result, args[i], last);
end;

{ constexpr ret name(t param) }
function CFunc(const nm: AnsiString; ret, pt: Integer; var param: Integer): Integer;
var l: Integer;
begin
  l := CtList(1); CtListSet(l, 0, pt);
  Result := CtDeclScoped(cdkFunc, CtGlobal, nm, 0, cskFunc);
  CtDType[Result] := CtTyFunc(ret, l, 0, 0, 0);
  CtDFlags[Result] := cdfConstexpr;
  param := CtDecl(cdkParam, CtDInner[Result], 'n', 0); CtDType[param] := pt;
end;

procedure Show(const what: AnsiString; n: Integer);
var v: Int64;
begin
  CxeWhy := '';
  if CxeEval(n, v) then WriteLn(what, ' ', v) else WriteLn('refused ', what, ': ', CxeWhy);
end;

var
  f, n, s, i, a, b, t, sc, forN, last, eE, eA, eB, eC, tmplK, pN, vK: Integer;
begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; u32 := CtTBuiltin[ctbUInt]; uch := CtTBuiltin[ctbUChar];
  bl := CtTBuiltin[ctbBool]; ld := CtTBuiltin[ctbLDouble]; dbl := CtTBuiltin[ctbDouble];

  Show('div', Bin('/', Un('-', IntLit(7, i32), i32, False), IntLit(2, i32), i32));
  Show('mod', Bin('%', Un('-', IntLit(7, i32), i32, False), IntLit(2, i32), i32));
  Show('uwrap', Bin('-', IntLit(1, u32), Cast(u32, IntLit(2, i32)), u32));
  Show('uchar', Cast(uch, IntLit(300, i32)));
  Show('sar', Bin('>>', Un('-', IntLit(1, i32), i32, False), IntLit(1, i32), i32));
  n := Typed(CtNode(cnkSizeof, 0), CtTBuiltin[ctbULong], ccPrvalue); CtNType2[n] := ld;
  Show('sizeof_ld', n);
  n := Typed(CtNode(cnkAlignof, 0), CtTBuiltin[ctbULong], ccPrvalue); CtNType2[n] := dbl;
  Show('alignof_d', n);
  Show('logic', Bin('&&', Bin('>', IntLit(5, i32), IntLit(3, i32), bl), Bin('<', IntLit(2, i32), IntLit(1, i32), bl), bl));
  Show('xor', Bin('^', IntLit(7, i32), IntLit(3, i32), i32));
  Show('cond', Cond(Bin('>', IntLit(3, i32), IntLit(2, i32), bl), IntLit(10, i32), IntLit(20, i32), i32));
  { enum E { EA = 5, EB, EC = EA * 3 }: sema folds the enumerator values into CtDIVal }
  eE := CtDeclScoped(cdkEnum, CtGlobal, 'E', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtGlobal, 'EA', 0); CtDType[eA] := CtTyEnum(eE); CtDIVal[eA] := 5;
  eB := CtDecl(cdkEnumerator, CtGlobal, 'EB', 0); CtDType[eB] := CtTyEnum(eE); CtDIVal[eB] := 6;
  eC := CtDecl(cdkEnumerator, CtGlobal, 'EC', 0); CtDType[eC] := CtTyEnum(eE);
  CtDIVal[eC] := 15;
  Show('enum', Bin('+', Cast(i32, Name(eC)), Cast(i32, Name(eB)), i32));
  { sizeof an enum: enum class ES : short {}, and enum EL { ELBIG = 1L << 40 } }
  eE := CtDeclScoped(cdkEnum, CtGlobal, 'ES', 0, cskEnum);
  CtDFlags[eE] := cdfScopedEnum; CtDTarget[eE] := CtTBuiltin[ctbShort];
  n := Typed(CtNode(cnkSizeof, 0), CtTBuiltin[ctbULong], ccPrvalue); CtNType2[n] := CtTyEnum(eE);
  Show('sizeof_es', n);
  eE := CtDeclScoped(cdkEnum, CtGlobal, 'EL', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtGlobal, 'ELBIG', 0); CtDType[eA] := CtTyEnum(eE); CtDIVal[eA] := Int64(1) shl 40;
  CtDTarget[eA] := eE; CtDTarget[CtDecl(cdkUsing, CtDInner[eE], 'ELBIG', 0)] := eA;
  n := Typed(CtNode(cnkSizeof, 0), CtTBuiltin[ctbULong], ccPrvalue); CtNType2[n] := CtTyEnum(eE);
  Show('sizeof_el', n);
  Show('cmpu', Bin('<', Cast(u32, Un('-', IntLit(1, i32), i32, False)), IntLit(0, u32), bl));

  { constexpr int fact(int n) { return n <= 1 ? 1 : n * fact(n - 1); } }
  f := CFunc('fact', i32, i32, n);
  CtDBody[f] := Block([Stmt(cnkReturn, Cond(Bin('<=', Name(n), IntLit(1, i32), bl), IntLit(1, i32),
    Bin('*', Name(n), Call(f, [Bin('-', Name(n), IntLit(1, i32), i32)]), i32), i32))]);
  Show('fact', Call(f, [IntLit(10, i32)]));

  { constexpr int sumto(int n) { int s = 0; for (int i = 1; i <= n; ++i) s += i; return s; } }
  f := CFunc('sumto', i32, i32, n);
  sc := CtScope(cskBlock, CtDInner[f], -1);
  a := VarDecl(sc, 's', i32, IntLit(0, i32), s);
  forN := CtNode(cnkFor, 0);
  last := -1; CtAddKid(forN, VarDecl(sc, 'i', i32, IntLit(1, i32), i), last);
  CtNA[forN] := Bin('<=', Name(i), Name(n), bl);
  CtNC[forN] := Un('++', Name(i), i32, False);
  CtNB[forN] := Stmt(cnkExprStmt, Asg('+=', Name(s), Name(i)));
  CtDBody[f] := Block([a, forN, Stmt(cnkReturn, Name(s))]);
  Show('sumto', Call(f, [IntLit(100, i32)]));

  { constexpr unsigned fib(unsigned n) { unsigned a = 0, b = 1; while (n--) { unsigned t = a + b; a = b; b = t; } return a; } }
  f := CFunc('fib', u32, u32, n);
  sc := CtScope(cskBlock, CtDInner[f], -1);
  i := VarDecl(sc, 'a', u32, IntLit(0, u32), a);
  forN := VarDecl(sc, 'b', u32, IntLit(1, u32), b);
  s := CtNode(cnkWhile, 0);
  CtNA[s] := Un('--', Name(n), u32, True);
  lastK := VarDecl(sc, 't', u32, Bin('+', Name(a), Name(b), u32), t);
  CtNB[s] := Block([lastK, Stmt(cnkExprStmt, Asg('=', Name(a), Name(b))),
                    Stmt(cnkExprStmt, Asg('=', Name(b), Name(t)))]);
  CtDBody[f] := Block([i, forN, s, Stmt(cnkReturn, Name(a))]);
  Show('fib', Call(f, [IntLit(40, u32)]));

  { template <int N> struct K { static constexpr int v = N * 2 + 1; }; K<7>::v }
  tmplK := CtDeclScoped(cdkTemplate, CtGlobal, 'K', 0, cskTemplate);
  pN := CtDecl(cdkTValueParm, CtDInner[tmplK], 'N', 0); CtDType[pN] := i32;
  vK := CtDecl(cdkVar, CtDInner[tmplK], 'v', 0); CtDType[vK] := CtTyCv(i32, CtCvConst);
  CtDFlags[vK] := cdfConstexpr or cdfStatic;
  CtDBody[vK] := Bin('+', Bin('*', Name(pN), IntLit(2, i32), i32), IntLit(1, i32), i32);
  CxtPushCtx(CxtParams(tmplK), CtListFrom([CtArg(2, i32, -1, -1, 7)], 1));
  Show('tparam', Name(vK));
  CxtPopCtx;
  { template <int N> struct Wn { enum { width = N * 2, next }; };
    Wn<5>::width + 100 * Wn<5>::next: an instance's enumerators have no
    body; their values come from the pattern's under the arguments }
  tmplK := CtDeclScoped(cdkTemplate, CtGlobal, 'Wn', 0, cskTemplate);
  pN := CtDecl(cdkTValueParm, CtDInner[tmplK], 'N', 0); CtDType[pN] := i32;
  sc := CtDeclScoped(cdkClass, CtDInner[tmplK], 'Wn', 0, cskClass); CtDPattern[tmplK] := sc;
  eE := CtDeclScoped(cdkEnum, CtDInner[sc], '', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtDInner[sc], 'width', 0); CtDType[eA] := CtTyEnum(eE); CtDTarget[eA] := eE;
  CtDBody[eA] := Bin('*', Name(pN), IntLit(2, i32), i32);
  eB := CtDecl(cdkEnumerator, CtDInner[sc], 'next', 0); CtDType[eB] := CtTyEnum(eE); CtDTarget[eB] := eE;
  f := CxtInstantiateClass(tmplK, CtListFrom([CtArg(2, i32, -1, -1, 5)], 1));
  Show('tenum', Bin('+', Cast(i32, Name(CtLookupHere(CtDInner[f], 'width'))),
    Bin('*', IntLit(100, i32), Cast(i32, Name(CtLookupHere(CtDInner[f], 'next'))), i32), i32));
  { template <class T> struct Bv { enum { value = 3 }; };
    template <class T> struct Dv : Bv<T> { using Bv<T>::value; enum { width = value + 1 }; };
    Dv<int>::width: the using-declaration of the dependent base's member }
  tmplK := CtDeclScoped(cdkTemplate, CtGlobal, 'Bv', 0, cskTemplate);
  pN := CtDecl(cdkTTypeParm, CtDInner[tmplK], 'T', 0);
  sc := CtDeclScoped(cdkClass, CtDInner[tmplK], 'Bv', 0, cskClass); CtDPattern[tmplK] := sc;
  eE := CtDeclScoped(cdkEnum, CtDInner[sc], '', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtDInner[sc], 'value', 0); CtDType[eA] := CtTyEnum(eE); CtDTarget[eA] := eE;
  CtDBody[eA] := IntLit(3, i32);
  vK := tmplK;
  tmplK := CtDeclScoped(cdkTemplate, CtGlobal, 'Dv', 0, cskTemplate);
  pN := CtDecl(cdkTTypeParm, CtDInner[tmplK], 'T', 0);
  sc := CtDeclScoped(cdkClass, CtDInner[tmplK], 'Dv', 0, cskClass); CtDPattern[tmplK] := sc;
  CtDBases[sc] := CtListFrom([CtBase(CtTySpecial(vK, CtListFrom([CtArg(1, CtTyTParam(pN), -1, -1, 0)], 1)), ctaPublic, False)], 1);
  a := CtDecl(cdkUsing, CtDInner[sc], 'value', 0);
  CtDTarget[a] := -1;
  CtDType[a] := CtTyDependent(CtTySpecial(vK, CtListFrom([CtArg(1, CtTyTParam(pN), -1, -1, 0)], 1)), 'value', -1);
  eE := CtDeclScoped(cdkEnum, CtDInner[sc], '', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtDInner[sc], 'width', 0); CtDType[eA] := CtTyEnum(eE); CtDTarget[eA] := eE;
  b := Typed(CtNode(cnkName, 0), -1, ccLvalue); CtNStr[b] := 'value';
  CtDBody[eA] := Bin('+', b, IntLit(1, i32), i32);
  f := CxtInstantiateClass(tmplK, CtListFrom([CtArg(1, i32, -1, -1, 0)], 1));
  Show('tusing', Cast(i32, Name(CtLookupHere(CtDInner[f], 'width'))));
  { template <class T> struct Ws { enum { width = sizeof(T) * 8, sgn = (T)(-1) < 0 }; }:
    sizeof and a cast of the parameter, substituted at evaluation }
  tmplK := CtDeclScoped(cdkTemplate, CtGlobal, 'Ws', 0, cskTemplate);
  pN := CtDecl(cdkTTypeParm, CtDInner[tmplK], 'T', 0);
  sc := CtDeclScoped(cdkClass, CtDInner[tmplK], 'Ws', 0, cskClass); CtDPattern[tmplK] := sc;
  eE := CtDeclScoped(cdkEnum, CtDInner[sc], '', 0, cskEnum);
  eA := CtDecl(cdkEnumerator, CtDInner[sc], 'width', 0); CtDType[eA] := CtTyEnum(eE); CtDTarget[eA] := eE;
  b := Typed(CtNode(cnkSizeof, 0), CtTBuiltin[ctbULong], ccPrvalue); CtNType2[b] := CtTyTParam(pN);
  CtDBody[eA] := Bin('*', b, IntLit(8, CtTBuiltin[ctbULong]), CtTBuiltin[ctbULong]);
  eB := CtDecl(cdkEnumerator, CtDInner[sc], 'sgn', 0); CtDType[eB] := CtTyEnum(eE); CtDTarget[eB] := eE;
  CtDBody[eB] := Bin('<', Cast(CtTyTParam(pN), Un('-', IntLit(1, i32), i32, False)), IntLit(0, i32), bl);
  { sema does not analyse a pattern's initializer: its nodes carry no type
    (the cast's type is the parser's) }
  CtNType[CtDBody[eA]] := -1; CtNType[CtNA[CtDBody[eA]]] := -1; CtNType[CtNB[CtDBody[eA]]] := -1;
  CtNType[CtDBody[eB]] := -1; CtNType[CtNA[CtNA[CtDBody[eB]]]] := -1; CtNType[CtNA[CtNA[CtNA[CtDBody[eB]]]]] := -1;
  CtNType[CtNB[CtDBody[eB]]] := -1;
  f := CxtInstantiateClass(tmplK, CtListFrom([CtArg(1, CtTBuiltin[ctbLong], -1, -1, 0)], 1));
  a := CxtInstantiateClass(tmplK, CtListFrom([CtArg(1, u32, -1, -1, 0)], 1));
  t := CxtInstantiateClass(tmplK, CtListFrom([CtArg(1, CtTBuiltin[ctbShort], -1, -1, 0)], 1));
  Show('tsizeof', Bin('+', Cast(i32, Name(CtLookupHere(CtDInner[f], 'width'))),
    Bin('+', Bin('*', IntLit(1000, i32), Cast(i32, Name(CtLookupHere(CtDInner[a], 'sgn'))), i32),
             Bin('*', IntLit(10000, i32), Cast(i32, Name(CtLookupHere(CtDInner[t], 'sgn'))), i32), i32), i32));

  { not constants: g++ rejects these in a constexpr initializer }
  Show('overflow', Bin('+', IntLit(2147483647, i32), IntLit(1, i32), i32));
  Show('divzero', Bin('/', IntLit(1, i32), IntLit(0, i32), i32));
  Show('shift', Bin('<<', IntLit(1, i32), IntLit(32, i32), i32));
end.
