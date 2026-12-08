{ gcc's __is_constructible, __is_assignable and their trivially_ and
  nothrow_ forms (compiler/cxx_traits.inc) against g++: the classes of
  cxx_constructible_oracle.cpp, declared as the parser leaves them (no
  implicit special members), each trait evaluated through CxeEval on the
  cnkTypeTrait node the parser builds, as `trait type(args) value`. The
  row compares this output with the oracle's. }
program cxx_constructible;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}
{$include ../../compiler/cxx_constexpr.inc}

var
  i32, i64, vd, dbl, flt: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function Cls(const name: AnsiString): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtGlobal, name, 0, cskClass);
  CtDFlags[Result] := CtDFlags[Result] or cdfStruct;
end;

procedure Field(c: Integer; const name: AnsiString; t: Integer);
var f: Integer;
begin
  f := CtDecl(cdkField, CtDInner[c], name, 0);
  CtDType[f] := t; CtDAccess[f] := ctaPublic;
end;

procedure Fn(c: Integer; const name: AnsiString; ret: Integer; const ps: array of Integer; flags, access: Integer);
var f: Integer;
begin
  f := CtDecl(cdkFunc, CtDInner[c], name, 0);
  CtDType[f] := CtTyFunc(ret, L(ps), 0, 0, 0);
  CtDFlags[f] := flags; CtDAccess[f] := access;
end;

procedure Ctor(c: Integer; const ps: array of Integer; flags: Integer);
begin
  Fn(c, CtDName[c], vd, ps, cdfCtor or flags, ctaPublic);
end;

function CRef(c: Integer): Integer;
begin
  Result := CtTyLRef(CtTyCv(CtTyClass(c), CtCvConst));
end;

procedure Tr(const tr, n: AnsiString; const ts: array of Integer);
var nd, k, last, i: Integer; v: Int64;
begin
  nd := CtNode(cnkTypeTrait, 0); CtNStr[nd] := tr;
  last := -1;
  for i := 0 to High(ts) do begin
    k := CtNode(cnkTypeExpr, 0); CtNType2[k] := ts[i]; CtAddKid(nd, k, last);
  end;
  CxeWhy := '';
  if CxeEval(nd, v) then WriteLn(tr, ' ', n, ' ', v) else WriteLn('refused ', tr, ' ', n, ': ', CxeWhy);
end;

procedure C(t: Integer; const n: AnsiString);
var cr, rr, lr: Integer;
begin
  cr := CtTyLRef(CtTyCv(t, CtCvConst)); rr := CtTyRRef(t); lr := CtTyLRef(t);
  Tr('__is_constructible', n + '()', [t]);
  Tr('__is_constructible', n + '(const&)', [t, cr]);
  Tr('__is_constructible', n + '(&&)', [t, rr]);
  Tr('__is_constructible', n + '(&)', [t, lr]);
  Tr('__is_constructible', n + '(int)', [t, i32]);
  Tr('__is_constructible', n + '(int,double)', [t, i32, dbl]);
  Tr('__is_trivially_constructible', n + '()', [t]);
  Tr('__is_trivially_constructible', n + '(const&)', [t, cr]);
  Tr('__is_trivially_constructible', n + '(&&)', [t, rr]);
  Tr('__is_nothrow_constructible', n + '()', [t]);
  Tr('__is_nothrow_constructible', n + '(int)', [t, i32]);
  Tr('__is_assignable', n + '&=const&', [lr, cr]);
  Tr('__is_assignable', n + '&=&&', [lr, rr]);
  Tr('__is_assignable', n + '=&&', [t, rr]);
  Tr('__is_assignable', n + '&=int', [lr, i32]);
  Tr('__is_trivially_assignable', n + '&=const&', [lr, cr]);
  Tr('__is_nothrow_assignable', n + '&=const&', [lr, cr]);
end;

var
  dS, dE, dEC, dAgg, dPoly, dAbs, dExpl, dFromInt, dMoveOnly, dPrivCtor, dNoDef, dUserCopy, dDelCopy,
  dCopyAssign, dDelAssign, dRefMem, dConstMem, dNoexceptCtor, dTwoArg, dHasMem, e: Integer;
  tE, tEC: Integer;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; i64 := CtTBuiltin[ctbLong]; vd := CtTBuiltin[ctbVoid];
  dbl := CtTBuiltin[ctbDouble]; flt := CtTBuiltin[ctbFloat];

  dE := CtDeclScoped(cdkEnum, CtGlobal, 'E', 0, cskEnum); tE := CtTyEnum(dE);
  e := CtDecl(cdkEnumerator, CtGlobal, 'e1', 0); CtDType[e] := tE; CtDTarget[e] := dE;
  dEC := CtDeclScoped(cdkEnum, CtGlobal, 'EC', 0, cskEnum); tEC := CtTyEnum(dEC);
  CtDFlags[dEC] := cdfScopedEnum;
  e := CtDecl(cdkEnumerator, CtDInner[dEC], 'a', 0); CtDType[e] := tEC;
  dAgg := Cls('Agg'); Field(dAgg, 'a', i32); Field(dAgg, 'b', dbl);
  dPoly := Cls('Poly'); Fn(dPoly, 'f', vd, [], cdfVirtual, ctaPublic);
  dAbs := Cls('Abs'); Fn(dAbs, 'f', vd, [], cdfVirtual or cdfPure, ctaPublic);
  dExpl := Cls('Expl'); Ctor(dExpl, [i32], cdfExplicit);
  dFromInt := Cls('FromInt'); Ctor(dFromInt, [i32], 0);
  dMoveOnly := Cls('MoveOnly'); Ctor(dMoveOnly, [CtTyRRef(CtTyClass(dMoveOnly))], 0);
  dPrivCtor := Cls('PrivCtor'); Fn(dPrivCtor, 'PrivCtor', vd, [], cdfCtor, ctaPrivate);
  dNoDef := Cls('NoDef'); Ctor(dNoDef, [i32], 0);
  dUserCopy := Cls('UserCopy'); Ctor(dUserCopy, [CRef(dUserCopy)], 0);
  dDelCopy := Cls('DelCopy'); Ctor(dDelCopy, [CRef(dDelCopy)], cdfDeleted);
  dCopyAssign := Cls('CopyAssign');
  Fn(dCopyAssign, 'operator=', CtTyLRef(CtTyClass(dCopyAssign)), [CRef(dCopyAssign)], cdfOperator, ctaPublic);
  dDelAssign := Cls('DelAssign');
  Fn(dDelAssign, 'operator=', CtTyLRef(CtTyClass(dDelAssign)), [CRef(dDelAssign)], cdfOperator or cdfDeleted, ctaPublic);
  dRefMem := Cls('RefMem'); Field(dRefMem, 'r', CtTyLRef(i32));
  dConstMem := Cls('ConstMem'); Field(dConstMem, 'c', CtTyCv(i32, CtCvConst));
  dNoexceptCtor := Cls('NoexceptCtor'); Ctor(dNoexceptCtor, [], cdfNoexcept); Ctor(dNoexceptCtor, [i32], 0);
  dTwoArg := Cls('TwoArg'); Ctor(dTwoArg, [i32, dbl], 0);
  dHasMem := Cls('HasMem'); Field(dHasMem, 'm', CtTyClass(dFromInt));

  C(i32, 'int'); C(i64, 'long'); C(CtTyPtr(i32), 'int_ptr'); C(tE, 'E'); C(tEC, 'EC');
  C(CtTyClass(dAgg), 'Agg'); C(CtTyClass(dPoly), 'Poly'); C(CtTyClass(dExpl), 'Expl');
  C(CtTyClass(dFromInt), 'FromInt'); C(CtTyClass(dMoveOnly), 'MoveOnly'); C(CtTyClass(dPrivCtor), 'PrivCtor');
  C(CtTyClass(dNoDef), 'NoDef'); C(CtTyClass(dUserCopy), 'UserCopy'); C(CtTyClass(dDelCopy), 'DelCopy');
  C(CtTyClass(dCopyAssign), 'CopyAssign'); C(CtTyClass(dDelAssign), 'DelAssign'); C(CtTyClass(dRefMem), 'RefMem');
  C(CtTyClass(dConstMem), 'ConstMem'); C(CtTyClass(dNoexceptCtor), 'NoexceptCtor'); C(CtTyClass(dTwoArg), 'TwoArg');
  C(CtTyClass(dHasMem), 'HasMem');
  Tr('__is_constructible', 'Abs()', [CtTyClass(dAbs)]);
  Tr('__is_constructible', 'int&(int&)', [CtTyLRef(i32), CtTyLRef(i32)]);
  Tr('__is_constructible', 'int&(int)', [CtTyLRef(i32), i32]);
  Tr('__is_constructible', 'const_int&(int)', [CtTyLRef(CtTyCv(i32, CtCvConst)), i32]);
  Tr('__is_constructible', 'int&&(int)', [CtTyRRef(i32), i32]);
  Tr('__is_constructible', 'int[3]()', [CtTyArray(i32, 3)]);
  Tr('__is_constructible', 'void()', [vd]);
  Tr('__is_assignable', 'int=int', [i32, i32]);
  Tr('__is_assignable', 'int&=long', [CtTyLRef(i32), i64]);
  Tr('__is_assignable', 'const_int&=int', [CtTyLRef(CtTyCv(i32, CtCvConst)), i32]);
  Tr('__is_assignable', 'int&=E', [CtTyLRef(i32), tE]);
  Tr('__is_assignable', 'int&=EC', [CtTyLRef(i32), tEC]);
  Tr('__is_assignable', 'E&=int', [CtTyLRef(tE), i32]);
  Tr('__is_assignable', 'int_ptr&=int', [CtTyLRef(CtTyPtr(i32)), i32]);
end.
