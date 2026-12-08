{ gcc's type-yielding trait builtins (CxtTypeTrait in compiler/
  cxx_template.inc) against g++: each case is a ctkTrait on a concrete
  operand, resolved by CxtSubstType, printed as `trait operand expected
  1|0`, 1 when the result is the expected type; then __is_const and
  __is_volatile on arrays. cxx_type_traits_oracle.cpp prints the same
  lines from g++'s own builtins. }
program cxx_type_traits;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}
{$include ../../compiler/cxx_traits.inc}

var
  i32, vd, fn, fnc, fnr, arr3, carr3: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

procedure T(const tr: AnsiString; op: Integer; const n: AnsiString; ex: Integer; const en: AnsiString);
begin
  WriteLn(tr, ' ', n, ' ', en, ' ', Ord(CxtSubstType(CtTyTrait(tr, L([op]))) = ex));
end;

procedure V(const tr: AnsiString; op: Integer; const n: AnsiString);
var v: Int64;
begin
  if CxrValueTrait(tr, L([op]), v) then WriteLn(tr, ' ', n, ' - ', v) else WriteLn('refused ', tr, ' ', n);
end;

function C(t: Integer): Integer; begin Result := CtTyCv(t, CtCvConst); end;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; vd := CtTBuiltin[ctbVoid];
  fn := CtTyFunc(vd, L([]), 0, 0, 0);
  fnc := CtTyFunc(vd, L([]), 0, CtCvConst, 0);
  fnr := CtTyFunc(vd, L([]), 0, 0, 1);
  arr3 := CtTyArray(i32, 3); carr3 := CtTyArray(C(i32), 3);
  T('__add_pointer', i32, 'int', CtTyPtr(i32), 'int_ptr');
  T('__add_pointer', CtTyLRef(i32), 'int_lref', CtTyPtr(i32), 'int_ptr');
  T('__add_pointer', CtTyRRef(i32), 'int_rref', CtTyPtr(i32), 'int_ptr');
  T('__add_pointer', vd, 'void', CtTyPtr(vd), 'void_ptr');
  T('__add_pointer', C(vd), 'const_void', CtTyPtr(C(vd)), 'const_void_ptr');
  T('__add_pointer', fn, 'fn', CtTyPtr(fn), 'fn_ptr');
  T('__add_pointer', fnc, 'fn_const', fnc, 'fn_const');
  T('__add_pointer', fnr, 'fn_lrefq', fnr, 'fn_lrefq');
  T('__add_lvalue_reference', i32, 'int', CtTyLRef(i32), 'int_lref');
  T('__add_lvalue_reference', CtTyLRef(i32), 'int_lref', CtTyLRef(i32), 'int_lref');
  T('__add_lvalue_reference', CtTyRRef(i32), 'int_rref', CtTyLRef(i32), 'int_lref');
  T('__add_lvalue_reference', vd, 'void', vd, 'void');
  T('__add_lvalue_reference', C(vd), 'const_void', C(vd), 'const_void');
  T('__add_lvalue_reference', fn, 'fn', CtTyLRef(fn), 'fn_lref');
  T('__add_lvalue_reference', fnc, 'fn_const', fnc, 'fn_const');
  T('__add_lvalue_reference', fnr, 'fn_lrefq', fnr, 'fn_lrefq');
  T('__add_rvalue_reference', i32, 'int', CtTyRRef(i32), 'int_rref');
  T('__add_rvalue_reference', CtTyLRef(i32), 'int_lref', CtTyLRef(i32), 'int_lref');
  T('__add_rvalue_reference', CtTyRRef(i32), 'int_rref', CtTyRRef(i32), 'int_rref');
  T('__add_rvalue_reference', vd, 'void', vd, 'void');
  T('__add_rvalue_reference', fn, 'fn', CtTyRRef(fn), 'fn_rref');
  T('__add_rvalue_reference', fnc, 'fn_const', fnc, 'fn_const');
  T('__remove_cv', CtTyCv(i32, CtCvConst or CtCvVolatile), 'cv_int', i32, 'int');
  T('__remove_cv', CtTyLRef(C(i32)), 'const_int_lref', CtTyLRef(C(i32)), 'const_int_lref');
  T('__remove_cv', carr3, 'const_int_arr3', arr3, 'int_arr3');
  T('__remove_reference', CtTyLRef(C(i32)), 'const_int_lref', C(i32), 'const_int');
  T('__remove_cvref', CtTyRRef(C(i32)), 'const_int_rref', i32, 'int');
  T('__remove_pointer', C(CtTyPtr(i32)), 'int_ptr_const', i32, 'int');
  T('__remove_pointer', i32, 'int', i32, 'int');
  T('__remove_extent', CtTyArray(arr3, 2), 'int_arr2_3', arr3, 'int_arr3');
  T('__remove_all_extents', CtTyArray(arr3, 2), 'int_arr2_3', i32, 'int');
  T('__remove_extent', CtTyArray(i32, -1), 'int_arr', i32, 'int');
  T('__decay', CtTyLRef(C(i32)), 'const_int_lref', i32, 'int');
  T('__decay', carr3, 'const_int_arr3', CtTyPtr(C(i32)), 'const_int_ptr');
  T('__decay', fn, 'fn', CtTyPtr(fn), 'fn_ptr');
  T('__decay', CtTyLRef(fn), 'fn_lref', CtTyPtr(fn), 'fn_ptr');
  V('__is_const', carr3, 'const_int_arr3');
  V('__is_volatile', carr3, 'const_int_arr3');
  V('__is_const', arr3, 'int_arr3');
end.
