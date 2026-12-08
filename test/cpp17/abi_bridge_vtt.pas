{ VTTs and construction vtables through compiler/cxx_abi_bridge.inc: the
  virtual-base classes VD, U and DD of abi_vtt_oracle.cpp (with the classes
  they derive from), declared as the parser leaves them. It prints their
  vtables, VTTs and construction vtable groups as abi_vtt does. Every such
  line must be one that abi_vtt.expected holds; the abi_vtt row checks
  those against g++. It also prints where each sub-VTT starts and which
  entries hold the class's own vptrs: `sub D B@off idx` and
  `ptr D B@off idx`, the VTT entry at idx shown after `=`. }
program abi_bridge_vtt;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_abi_bridge.inc}

var
  i32, i8, vd: Integer;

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

procedure Fn(c: Integer; const name: AnsiString; flags: Integer);
var f: Integer;
begin
  f := CtDecl(cdkFunc, CtDInner[c], name, 0);
  CtDType[f] := CtTyFunc(vd, L([]), 0, 0, 0);
  CtDFlags[f] := flags; CtDAccess[f] := ctaPublic;
end;

procedure Bases(c: Integer; const bs: array of Integer; const virt: array of Boolean);
var i, l: Integer;
begin
  l := CtList(Length(bs));
  for i := 0 to High(bs) do CtListSet(l, i, CtBase(CtTyClass(bs[i]), ctaNone, virt[i]));
  CtDBases[c] := l;
end;

procedure Group(const sym: AnsiString);
var i: Integer;
begin
  for i := 0 to CxbVtN - 1 do WriteLn(sym, ' ', i, ' ', CxbVt[i]);
end;

procedure Dump(c: Integer);
var i, n: Integer; sym: AnsiString; cc, co: array of Integer;
begin
  if CxbVtable(c) then Group(CxbVtableSymbol(c)) else WriteLn('refused ', CxbErr);
  if not CxbVTT(c) then begin WriteLn('refused VTT ', CxbErr); Exit; end;
  sym := CxbVTTSymbol(c);
  for i := 0 to CxbTTN - 1 do WriteLn(sym, ' ', i, ' ', CxbTT[i]);
  for i := 0 to CxbTTSubN - 1 do
    WriteLn('sub ', CtDName[c], ' ', CtDName[CxbTTSubCls[i]], '@', CxbTTSubOff[i], ' ', CxbTTSubIdx[i], ' = ', CxbTT[CxbTTSubIdx[i]]);
  for i := 0 to CxbTTPtrN - 1 do
    WriteLn('ptr ', CtDName[c], ' ', CtDName[CxbTTPtrCls[i]], '@', CxbTTPtrOff[i], ' ', CxbTTPtrIdx[i], ' = ', CxbTT[CxbTTPtrIdx[i]]);
  n := CxbTTCN;
  SetLength(cc, n); SetLength(co, n);
  for i := 0 to n - 1 do begin cc[i] := CxbTTCCls[i]; co[i] := CxbTTCOff[i]; end;
  for i := 0 to n - 1 do
    if CxbCtorVtable(c, cc[i], co[i]) then Group(CxbCtorVtableSymbol(c, co[i], cc[i]))
    else WriteLn('refused ctor vtable ', CxbErr);
end;

var
  dVV, dVA, dVB2, dVD, dNE, dNE2, dW, dU, dB3, dDD: Integer;

begin
  CtReset;
  CxaRTTI := False;   { the oracle is built with -fno-rtti }
  i32 := CtTBuiltin[ctbInt]; i8 := CtTBuiltin[ctbChar]; vd := CtTBuiltin[ctbVoid];
  dVV := Cls('VV'); Fn(dVV, 'f', cdfVirtual); Fn(dVV, 'k', cdfVirtual); Field(dVV, 'v', i32);
  dVA := Cls('VA'); Bases(dVA, [dVV], [True]); Field(dVA, 'a', i32); Fn(dVA, 'f', cdfOverride); Fn(dVA, 'ga', cdfVirtual);
  dVB2 := Cls('VB2'); Bases(dVB2, [dVV], [True]); Field(dVB2, 'b', i8); Fn(dVB2, 'k', cdfOverride);
  dVD := Cls('VD'); Bases(dVD, [dVA, dVB2], [False, False]); Field(dVD, 'd', i32); Fn(dVD, 'f', cdfOverride);
  dNE := Cls('NE'); Fn(dNE, 'g', cdfVirtual);
  dNE2 := Cls('NE2'); Fn(dNE2, 'h', cdfVirtual);
  dW := Cls('W'); Bases(dW, [dNE, dNE2], [True, True]); Field(dW, 'w', i32); Fn(dW, 'h', cdfOverride);
  dU := Cls('U'); Bases(dU, [dW, dNE2], [True, True]); Fn(dU, 'uf', cdfVirtual);
  dB3 := Cls('B3'); Fn(dB3, '~B3', cdfVirtual or cdfDtor); Field(dB3, 'z', i32);
  dDD := Cls('DD'); Bases(dDD, [dB3], [True]); Fn(dDD, '~DD', cdfDtor);
  Dump(dVD); Dump(dU); Dump(dDD);
end.
