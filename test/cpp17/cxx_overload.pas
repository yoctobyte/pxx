{ Overload resolution (compiler/cxx_overload.inc) against g++: the same
  overload sets and argument expressions as cxx_overload_oracle.cpp, each
  answered with the overload g++ picks. Lines starting `refused` are calls
  g++ rejects (ambiguous, no viable function); the row compares the other
  lines with the oracle's output. }
program cxx_overload;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_template.inc}
{$include ../../compiler/cxx_overload.inc}

var
  i32, i64, dbl, flt, ch, sh, bl, vd, cA, cB, cC, cS, cT, cM, cE: Integer;
  dA, dB, dC, dS, dT, dM, dE, d, prm: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function FnTy(ret: Integer; const ps: array of Integer; flags, cv: Integer): Integer;
begin
  Result := CtTyFunc(ret, L(ps), flags, cv, 0);
end;

function Fn(scope: Integer; const name: AnsiString; ty: Integer): Integer;
begin
  Result := CtDeclScoped(cdkFunc, scope, name, 0, cskFunc);
  CtDType[Result] := ty;
end;

function Cls(const name: AnsiString): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtGlobal, name, 0, cskClass);
end;

{ an argument expression of type t and category cat }
function Arg(kind, t, cat: Integer; v: Int64): Integer;
begin
  Result := CtNode(kind, 0);
  CtNType[Result] := t; CtNCat[Result] := cat; CtNIVal[Result] := v;
end;

function LV(t: Integer): Integer; begin Result := Arg(cnkName, t, ccLvalue, 0); end;
function PR(t: Integer): Integer; begin Result := Arg(cnkName, t, ccPrvalue, 0); end;
function Lit(t: Integer; v: Int64): Integer; begin Result := Arg(cnkIntLit, t, ccPrvalue, v); end;

procedure Call(const what: AnsiString; cands, args, obj: Integer);
var r, i: Integer;
begin
  r := CxoResolve(cands, args, obj, -1, CtGlobal);
  if r < 0 then begin WriteLn('refused ', what, ': ', CxoWhy); Exit; end;
  for i := 0 to CtListLen(cands) - 1 do
    if CtListAt(cands, i) = r then WriteLn(what, ' ', i + 1);
end;

{ the overload set f(t1) f(t2) }
function Two(const name: AnsiString; t1, t2: Integer): Integer;
begin
  Result := L([Fn(CtGlobal, name, FnTy(i32, [t1], 0, 0)), Fn(CtGlobal, name, FnTy(i32, [t2], 0, 0))]);
end;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; i64 := CtTBuiltin[ctbLong]; dbl := CtTBuiltin[ctbDouble];
  flt := CtTBuiltin[ctbFloat]; ch := CtTBuiltin[ctbChar]; sh := CtTBuiltin[ctbShort];
  bl := CtTBuiltin[ctbBool]; vd := CtTBuiltin[ctbVoid];
  dA := Cls('A'); cA := CtTyClass(dA);
  dB := Cls('B'); cB := CtTyClass(dB); CtDBases[dB] := L([CtBase(cA, ctaPublic, False)]);
  dC := Cls('C'); cC := CtTyClass(dC); CtDBases[dC] := L([CtBase(cB, ctaPublic, False)]);
  dS := Cls('S'); cS := CtTyClass(dS);
  d := Fn(CtDInner[dS], 'S', FnTy(vd, [i32], 0, 0)); CtDFlags[d] := cdfCtor;
  dT := Cls('T'); cT := CtTyClass(dT);
  d := Fn(CtDInner[dT], 'operator int', FnTy(i32, [], 0, CtCvConst)); CtDFlags[d] := cdfConv;
  dM := Cls('M'); cM := CtTyClass(dM);
  dE := CtDeclScoped(cdkEnum, CtGlobal, 'E', 0, cskEnum); cE := CtTyEnum(dE);

  Call('f int', Two('f', i32, dbl), L([Lit(i32, 1)]), -1);
  Call('f float', Two('f', i32, dbl), L([PR(flt)]), -1);
  Call('f char', Two('f', i32, dbl), L([Arg(cnkCharLit, ch, ccPrvalue, 97)]), -1);
  Call('h strlit', Two('h', CtTyPtr(CtTyCv(ch, CtCvConst)), bl),
       L([Arg(cnkStrLit, CtTyArray(CtTyCv(ch, CtCvConst), 2), ccLvalue, 0)]), -1);
  Call('p int*', Two('p', CtTyPtr(vd), bl), L([LV(CtTyPtr(i32))]), -1);
  Call('k C*', Two('k', CtTyPtr(cA), CtTyPtr(cB)), L([LV(CtTyPtr(cC))]), -1);
  Call('r lvalue', Two('r', CtTyLRef(i32), CtTyLRef(CtTyCv(i32, CtCvConst))), L([LV(i32)]), -1);
  Call('r rvalue', Two('r', CtTyLRef(i32), CtTyLRef(CtTyCv(i32, CtCvConst))), L([Lit(i32, 1)]), -1);
  Call('r2 rvalue', Two('r2', CtTyRRef(i32), CtTyLRef(CtTyCv(i32, CtCvConst))), L([Lit(i32, 1)]), -1);
  Call('r2 lvalue', Two('r2', CtTyRRef(i32), CtTyLRef(CtTyCv(i32, CtCvConst))), L([LV(i32)]), -1);
  Call('u int', L([Fn(CtGlobal, 'u', FnTy(i32, [cS], 0, 0)), Fn(CtGlobal, 'u', FnTy(i32, [], ctfVariadic, 0))]),
       L([Lit(i32, 1)]), -1);
  Call('v T', Two('v', i32, dbl), L([LV(cT)]), -1);
  Call('n 0', Two('n', CtTyPtr(i32), i32), L([Lit(i32, 0)]), -1);
  Call('n nullptr', Two('n', CtTyPtr(i32), i32), L([Arg(cnkNullptr, CtTBuiltin[ctbNullptr], ccPrvalue, 0)]), -1);
  Call('e enum', Two('e', i32, i64), L([PR(cE)]), -1);
  Call('q int*', Two('q', CtTyPtr(CtTyCv(i32, CtCvConst)), CtTyPtr(i32)), L([LV(CtTyPtr(i32))]), -1);
  d := Fn(CtGlobal, 'w', FnTy(i32, [i32, i32], 0, 0));
  CtDecl(cdkParam, CtDInner[d], 'a', 0);
  prm := CtDecl(cdkParam, CtDInner[d], 'b', 0); CtDBody[prm] := Lit(i32, 0);
  Call('w int', L([d, Fn(CtGlobal, 'w', FnTy(i32, [dbl], 0, 0))]), L([Lit(i32, 1)]), -1);
  d := L([Fn(CtDInner[dM], 'm', FnTy(i32, [], 0, 0)), Fn(CtDInner[dM], 'm', FnTy(i32, [], 0, CtCvConst))]);
  Call('m nonconst', d, L([]), LV(cM));
  Call('m const', d, L([]), LV(CtTyCv(cM, CtCvConst)));
  Call('kb C', Two('kb', CtTyLRef(cA), CtTyLRef(cB)), L([LV(cC)]), -1);
  Call('x short', Two('x', i64, i32), L([PR(sh)]), -1);
  Call('y char', Two('y', flt, i32), L([PR(ch)]), -1);
  Call('z rvalue', Two('z', CtTyLRef(CtTyCv(cA, CtCvConst)), CtTyRRef(cA)), L([PR(cA)]), -1);
  Call('z lvalue', Two('z', CtTyLRef(CtTyCv(cA, CtCvConst)), CtTyRRef(cA)), L([LV(cC)]), -1);

  { g++ refuses these: x2(long)/x2(char) with a short is ambiguous; no
    overload of k takes an int }
  Call('x2 short', Two('x2', i64, ch), L([PR(sh)]), -1);
  Call('k int', Two('k', CtTyPtr(cA), CtTyPtr(cB)), L([LV(i32)]), -1);
end.
