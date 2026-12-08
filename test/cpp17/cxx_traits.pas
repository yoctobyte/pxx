{ gcc's type-trait builtins (compiler/cxx_traits.inc, and the type ones in
  cxx_template.inc) against g++: the types of cxx_traits_oracle.cpp,
  declared as the parser leaves them, and every trait the oracle prints,
  as `trait type value`. The __underlying_type lines print the symbol
  the oracle's ut<__underlying_type(E)> has. The row compares this
  output with the oracle's. }
program cxx_traits;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}
{$include ../../compiler/cxx_constexpr.inc}

var
  i32, i16, i64, vd, ch, flt, dbl, bl: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function Cls(const name: AnsiString; isStruct: Boolean): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtGlobal, name, 0, cskClass);
  if isStruct then CtDFlags[Result] := CtDFlags[Result] or cdfStruct;
end;

procedure Field(c: Integer; const name: AnsiString; t, access: Integer);
var f: Integer;
begin
  f := CtDecl(cdkField, CtDInner[c], name, 0);
  CtDType[f] := t; CtDAccess[f] := access;
end;

function Fn(c: Integer; const name: AnsiString; ret: Integer; const ps: array of Integer; flags: Integer): Integer;
begin
  Result := CtDecl(cdkFunc, CtDInner[c], name, 0);
  CtDType[Result] := CtTyFunc(ret, L(ps), 0, 0, 0);
  CtDFlags[Result] := flags; CtDAccess[Result] := ctaPublic;
end;

procedure Base(c, b: Integer);
begin
  CtDBases[c] := L([CtBase(CtTyClass(b), ctaNone, False)]);
end;

var
  dS, dE, dEC, dUn, dEmpty, dPoly, dAbs, dFin, dBase, dDer, dNonTriv, dUserCopy, dVDtor, dAgg,
  dPriv, dMixed, dDelCopy, dDefCtor, dPubB, dMem, e: Integer;
  tS, tE, tEC: Integer;

procedure U(const tr, n: AnsiString; t: Integer);
var v: Int64;
begin
  CxrWhy := '';
  if CxrValueTrait(tr, L([t]), v) then WriteLn(tr, ' ', n, ' ', v) else WriteLn('refused ', tr, ' ', n, ': ', CxrWhy);
end;

procedure All(t: Integer; const n: AnsiString);
begin
  U('__is_enum', n, t); U('__is_union', n, t); U('__is_class', n, t); U('__is_reference', n, t);
  U('__is_pointer', n, t); U('__is_array', n, t); U('__is_function', n, t); U('__is_member_pointer', n, t);
  U('__is_member_function_pointer', n, t); U('__is_member_object_pointer', n, t); U('__is_object', n, t);
  U('__is_const', n, t); U('__is_volatile', n, t); U('__is_scoped_enum', n, t); U('__is_bounded_array', n, t);
  U('__is_unbounded_array', n, t);
end;

procedure Cl(t: Integer; const n: AnsiString);
begin
  All(t, n);
  U('__is_empty', n, t); U('__is_polymorphic', n, t); U('__is_abstract', n, t);
  U('__is_final', n, t); U('__has_virtual_destructor', n, t); U('__is_aggregate', n, t);
  U('__is_standard_layout', n, t); U('__is_trivial', n, t); U('__is_trivially_copyable', n, t); U('__is_pod', n, t);
end;

{ a binary trait through the constant evaluator: the cnkTypeTrait node the parser builds }
procedure B(const tr: AnsiString; t1, t2: Integer; const n: AnsiString);
var nd, k1, k2, last: Integer; v: Int64;
begin
  nd := CtNode(cnkTypeTrait, 0); CtNStr[nd] := tr;
  k1 := CtNode(cnkTypeExpr, 0); CtNType2[k1] := t1;
  k2 := CtNode(cnkTypeExpr, 0); CtNType2[k2] := t2;
  last := -1; CtAddKid(nd, k1, last); CtAddKid(nd, k2, last);
  CxeWhy := '';
  if CxeEval(nd, v) then WriteLn(tr, ' ', n, ' ', v) else WriteLn('refused ', tr, ' ', n, ': ', CxeWhy);
end;

function Code(t: Integer): AnsiString;
begin
  Result := '?';
  if t = CtTBuiltin[ctbInt] then Result := 'i'
  else if t = CtTBuiltin[ctbUInt] then Result := 'j'
  else if t = CtTBuiltin[ctbShort] then Result := 's'
  else if t = CtTBuiltin[ctbLong] then Result := 'l'
  else if t = CtTBuiltin[ctbULong] then Result := 'm';
end;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; i16 := CtTBuiltin[ctbShort]; i64 := CtTBuiltin[ctbLong];
  vd := CtTBuiltin[ctbVoid]; ch := CtTBuiltin[ctbChar]; flt := CtTBuiltin[ctbFloat];
  dbl := CtTBuiltin[ctbDouble]; bl := CtTBuiltin[ctbBool];

  dS := Cls('S', True); Field(dS, 'm', i32, ctaPublic); Fn(dS, 'f', vd, [], 0); tS := CtTyClass(dS);
  { enum E { e1 = 1 }: the enumerator in the enclosing scope, a using-entry in E's }
  dE := CtDeclScoped(cdkEnum, CtGlobal, 'E', 0, cskEnum); tE := CtTyEnum(dE);
  e := CtDecl(cdkEnumerator, CtGlobal, 'e1', 0); CtDType[e] := tE; CtDIVal[e] := 1; CtDTarget[e] := dE;
  CtDTarget[CtDecl(cdkUsing, CtDInner[dE], 'e1', 0)] := e;
  { enum class EC : short { a } }
  dEC := CtDeclScoped(cdkEnum, CtGlobal, 'EC', 0, cskEnum); tEC := CtTyEnum(dEC);
  CtDFlags[dEC] := cdfScopedEnum; CtDTarget[dEC] := i16;
  e := CtDecl(cdkEnumerator, CtDInner[dEC], 'a', 0); CtDType[e] := tEC; CtDIVal[e] := 0;
  dUn := CtDeclScoped(cdkUnion, CtGlobal, 'Un', 0, cskClass);
  Field(dUn, 'i', i32, ctaPublic); Field(dUn, 'f', flt, ctaPublic);
  dEmpty := Cls('Empty', True);
  dPoly := Cls('Poly', True); Fn(dPoly, 'f', vd, [], cdfVirtual);
  dAbs := Cls('Abs', True); Fn(dAbs, 'f', vd, [], cdfVirtual or cdfPure);
  dFin := Cls('Fin', True); CtDFlags[dFin] := CtDFlags[dFin] or cdfFinal;
  dBase := Cls('Base', True); Field(dBase, 'b', i32, ctaPublic);
  dDer := Cls('Der', True); Base(dDer, dBase); Field(dDer, 'x', i32, ctaPublic);
  dNonTriv := Cls('NonTriv', True); Fn(dNonTriv, 'NonTriv', vd, [], cdfCtor);
  dUserCopy := Cls('UserCopy', True);
  Fn(dUserCopy, 'UserCopy', vd, [CtTyLRef(CtTyCv(CtTyClass(dUserCopy), CtCvConst))], cdfCtor);
  dVDtor := Cls('VDtor', True); Fn(dVDtor, '~VDtor', vd, [], cdfVirtual or cdfDtor);
  dAgg := Cls('Agg', True); Field(dAgg, 'a', i32, ctaPublic); Field(dAgg, 'b', dbl, ctaPublic);
  dPriv := Cls('Priv', True); Field(dPriv, 'a', i32, ctaPrivate);
  dMixed := Cls('Mixed', True); Field(dMixed, 'a', i32, ctaPublic); Field(dMixed, 'b', i32, ctaPrivate);
  dDelCopy := Cls('DelCopy', True);
  Fn(dDelCopy, 'DelCopy', vd, [CtTyLRef(CtTyCv(CtTyClass(dDelCopy), CtCvConst))], cdfCtor or cdfDeleted);
  dDefCtor := Cls('DefCtor', True); Fn(dDefCtor, 'DefCtor', vd, [], cdfCtor or cdfDefaulted);
  Field(dDefCtor, 'x', i32, ctaPublic);
  dPubB := Cls('PubB', True); Base(dPubB, dEmpty);
  dMem := Cls('Mem', True); Field(dMem, 'b', CtTyClass(dBase), ctaPublic);

  Cl(i32, 'int'); Cl(CtTyCv(i32, CtCvConst), 'const_int'); Cl(CtTyCv(i32, CtCvVolatile), 'volatile_int');
  Cl(CtTyPtr(i32), 'int_ptr');
  All(CtTyLRef(i32), 'int_lref'); All(CtTyRRef(i32), 'int_rref'); Cl(CtTyArray(i32, 3), 'int_arr3');
  All(CtTyArray(i32, -1), 'int_arr');
  All(CtTyFunc(vd, L([i32]), 0, 0, 0), 'fn');
  Cl(CtTyMemPtr(i32, tS), 'memptr'); Cl(CtTyMemPtr(CtTyFunc(vd, L([]), 0, 0, 0), tS), 'memfnptr');
  Cl(tE, 'E'); Cl(tEC, 'EC'); Cl(CtTyClass(dUn), 'Un');
  Cl(CtTyClass(dEmpty), 'Empty'); Cl(CtTyClass(dPoly), 'Poly'); Cl(CtTyClass(dAbs), 'Abs');
  Cl(CtTyClass(dFin), 'Fin'); Cl(CtTyClass(dBase), 'Base'); Cl(CtTyClass(dDer), 'Der');
  Cl(CtTyClass(dNonTriv), 'NonTriv'); Cl(CtTyClass(dUserCopy), 'UserCopy'); Cl(CtTyClass(dVDtor), 'VDtor');
  Cl(CtTyClass(dAgg), 'Agg'); Cl(CtTyClass(dPriv), 'Priv'); Cl(CtTyClass(dMixed), 'Mixed');
  Cl(CtTyClass(dDelCopy), 'DelCopy'); Cl(CtTyClass(dDefCtor), 'DefCtor'); Cl(CtTyClass(dPubB), 'PubB');
  Cl(CtTyClass(dMem), 'Mem');
  All(vd, 'void');

  B('__is_same', i32, i32, 'int,int'); B('__is_same', i32, CtTyCv(i32, CtCvConst), 'int,const_int');
  B('__is_same', tE, i32, 'E,int');
  B('__is_base_of', CtTyClass(dBase), CtTyClass(dDer), 'Base,Der');
  B('__is_base_of', CtTyClass(dDer), CtTyClass(dBase), 'Der,Base');
  B('__is_base_of', CtTyClass(dBase), CtTyClass(dBase), 'Base,Base');
  B('__is_base_of', CtTyClass(dEmpty), CtTyClass(dPubB), 'Empty,PubB');
  B('__is_base_of', i32, i32, 'int,int');
  B('__is_convertible', i32, i64, 'int,long');
  B('__is_convertible', CtTyPtr(CtTyClass(dDer)), CtTyPtr(CtTyClass(dBase)), 'Der_ptr,Base_ptr');
  B('__is_convertible', CtTyPtr(CtTyClass(dBase)), CtTyPtr(CtTyClass(dDer)), 'Base_ptr,Der_ptr');
  B('__is_convertible', tE, i32, 'E,int'); B('__is_convertible', i32, tE, 'int,E');
  B('__is_convertible', tEC, i32, 'EC,int');
  B('__is_convertible', CtTyPtr(i32), CtTyPtr(vd), 'int_ptr,void_ptr');
  B('__is_convertible', CtTyClass(dDer), CtTyClass(dBase), 'Der,Base');
  B('__is_convertible', i32, CtTyLRef(i32), 'int,int_lref');
  B('__is_convertible', i32, CtTyLRef(CtTyCv(i32, CtCvConst)), 'int,const_int_lref');
  B('__is_convertible', CtTyPtr(CtTyCv(ch, CtCvConst)), bl, 'const_char_ptr,bool');

  { __underlying_type through substitution, as the oracle's ut<...> symbols }
  WriteLn('_Z2utI', Code(CxtSubstType(CtTyTrait('__underlying_type', L([tE])))), 'EvT_');
  WriteLn('_Z2utI', Code(CxtSubstType(CtTyTrait('__underlying_type', L([tEC])))), 'EvT_');
end.
