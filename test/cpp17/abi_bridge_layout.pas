{ Class layout and vtables through compiler/cxx_abi_bridge.inc against
  g++: the classes of abi_bridge_layout_oracle.cpp, declared as the parser
  leaves them (no cdfVirtual on an overrider, no implicit destructor, a
  bit-field's width in CtDIVal and its expression in CtDTarget; sema's
  cdfPodLayout on the C++98 PODs). Prints sizeof, alignof, member and base
  offsets, the vtables, and the slot of each virtual function, as the
  oracle does; `make` sorts both and compares them. }
program abi_bridge_layout;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_ast.inc}
{$include ../../compiler/cxx_abi.inc}
{$include ../../compiler/cxx_abi_bridge.inc}

var
  i32, u32, i16, i8, f64, vd: Integer;

function L(const xs: array of Integer): Integer;
var i: Integer;
begin
  Result := CtList(Length(xs));
  for i := 0 to High(xs) do CtListSet(Result, i, xs[i]);
end;

function Cls(const name: AnsiString; pod: Boolean): Integer;
begin
  Result := CtDeclScoped(cdkClass, CtGlobal, name, 0, cskClass);
  CtDFlags[Result] := CtDFlags[Result] or cdfStruct;
  if pod then CtDFlags[Result] := CtDFlags[Result] or cdfPodLayout;
end;

function Field(c: Integer; const name: AnsiString; t: Integer): Integer;
begin
  Result := CtDecl(cdkField, CtDInner[c], name, 0);
  CtDType[Result] := t; CtDAccess[Result] := ctaPublic;
end;

{ a bit-field as the parser leaves it: the width literal in CtDTarget and CtDIVal }
procedure BitField(c: Integer; const name: AnsiString; t, w: Integer);
var f, n: Integer;
begin
  f := Field(c, name, t);
  n := CtNode(cnkIntLit, 0); CtNIVal[n] := w;
  CtDTarget[f] := n; CtDIVal[f] := w;
end;

function Fn(c: Integer; const name: AnsiString; ret: Integer; flags: Integer): Integer;
begin
  Result := CtDecl(cdkFunc, CtDInner[c], name, 0);
  CtDType[Result] := CtTyFunc(ret, L([]), 0, 0, 0);
  CtDFlags[Result] := flags; CtDAccess[Result] := ctaPublic;
end;

procedure Bases(c: Integer; const bs: array of Integer; virt: Boolean);
var i: Integer; l: Integer;
begin
  l := CtList(Length(bs));
  for i := 0 to High(bs) do CtListSet(l, i, CtBase(CtTyClass(bs[i]), ctaNone, virt));
  CtDBases[c] := l;
end;

procedure Show(c: Integer);
begin
  if not CxbLayout(c) then begin WriteLn('refused ', CtDName[c], ': ', CxbErr); Exit; end;
  WriteLn('size ', CtDName[c], ' ', CtDIVal[c]);
  WriteLn('align ', CtDName[c], ' ', CtDAlign[c]);
end;

procedure F(c: Integer; const name: AnsiString);
var m: Integer;
begin
  m := CtSFirst[CtDInner[c]];
  while (m >= 0) and (CtDName[m] <> name) do m := CtDNextInScope[m];
  WriteLn('field ', CtDName[c], '.', name, ' ', CtDIVal[m]);
end;

procedure B(c, bc: Integer);
var i, k: Integer;
begin
  for i := 0 to CtListLen(CtDBases[c]) - 1 do begin
    k := CtListAt(CtDBases[c], i);
    if CtTDecl[CtBType[k]] = bc then WriteLn('base ', CtDName[c], '.', CtDName[bc], ' ', CtBOffset[k]);
  end;
end;

procedure Vt(c: Integer);
var i: Integer; sym: AnsiString;
begin
  sym := CxbVtableSymbol(c);
  if not CxbVtable(c) then begin WriteLn('refused vtable ', CtDName[c], ': ', CxbErr); Exit; end;
  for i := 0 to CxbVtN - 1 do WriteLn(sym, ' ', i, ' ', CxbVt[i]);
end;

procedure Sl(c: Integer; f: Integer);
begin
  WriteLn('slot ', CtDName[c], '::', CtDName[f], ' ', CxbVirtSlot(f, ''));
end;

var
  dS1, dBits, dNP, dT2, dE, dEB, dE2, dUn, dHasU, dPoly, dPD, dTwo, dMI, dVB, dDt, dDtD, dAbs, dAbsD,
  dCovB2, dCovD2, dRef, dES, dHasES: Integer;
  fPolyF, fPolyG, fPDG, fPDH, fTwoT, fMIT, fAbsDP, fCovB2Get, fCovD2Get: Integer;

begin
  CtReset;
  i32 := CtTBuiltin[ctbInt]; u32 := CtTBuiltin[ctbUInt]; i16 := CtTBuiltin[ctbShort];
  i8 := CtTBuiltin[ctbChar]; f64 := CtTBuiltin[ctbDouble]; vd := CtTBuiltin[ctbVoid];

  dS1 := Cls('S1', True); Field(dS1, 'c', i8); Field(dS1, 'i', i32); Field(dS1, 's', i16);
  dBits := Cls('Bits', True);
  BitField(dBits, 'a', i32, 3); BitField(dBits, 'b', i32, 5); Field(dBits, 'c', i8);
  BitField(dBits, 'd', i32, 20); BitField(dBits, 'e', u32, 30);
  dNP := Cls('NP', False); Field(dNP, 'i', i32); Field(dNP, 'c', i8); Fn(dNP, 'NP', vd, cdfCtor);
  dT2 := Cls('T2', False); Bases(dT2, [dNP], False); Field(dT2, 'd', i8);
  dE := Cls('E', True);
  dEB := Cls('EB', False); Bases(dEB, [dE], False); Field(dEB, 'x', i32);
  dE2 := Cls('E2', True); Field(dE2, 'e', CtTyClass(dE)); Field(dE2, 'x', i32);
  dUn := CtDeclScoped(cdkUnion, CtGlobal, 'Un', 0, cskClass);
  Field(dUn, 'i', i32); Field(dUn, 'd', f64); Field(dUn, 'c', CtTyArray(i8, 3));
  dHasU := Cls('HasU', True); Field(dHasU, 'c', i8); Field(dHasU, 'u', CtTyClass(dUn));
  dPoly := Cls('Poly', False); fPolyF := Fn(dPoly, 'f', vd, cdfVirtual); fPolyG := Fn(dPoly, 'g', vd, cdfVirtual);
  Field(dPoly, 'x', i32);
  dPD := Cls('PD', False); Bases(dPD, [dPoly], False);
  fPDG := Fn(dPD, 'g', vd, 0); fPDH := Fn(dPD, 'h', vd, cdfVirtual); Field(dPD, 'c', i8);
  dTwo := Cls('Two', False); fTwoT := Fn(dTwo, 't', vd, cdfVirtual); Field(dTwo, 'y', i32);
  dMI := Cls('MI', False); Bases(dMI, [dPoly, dTwo], False); fMIT := Fn(dMI, 't', vd, cdfOverride);
  Field(dMI, 'z', i32);
  dVB := Cls('VB', False); Bases(dVB, [dPoly], True); Field(dVB, 'v', i32);
  dDt := Cls('Dt', False); Fn(dDt, '~Dt', vd, cdfVirtual or cdfDtor); Field(dDt, 'd', i32);
  dDtD := Cls('DtD', False); Bases(dDtD, [dDt], False); Field(dDtD, 'e', i32);
  dAbs := Cls('Abs', False); Fn(dAbs, 'p', vd, cdfVirtual or cdfPure); Field(dAbs, 'a', i32);
  dAbsD := Cls('AbsD', False); Bases(dAbsD, [dAbs], False); fAbsDP := Fn(dAbsD, 'p', vd, cdfOverride);
  dCovB2 := Cls('CovB2', False); fCovB2Get := Fn(dCovB2, 'get', CtTyPtr(CtTyClass(dTwo)), cdfVirtual);
  dCovD2 := Cls('CovD2', False); Bases(dCovD2, [dCovB2], False);
  fCovD2Get := Fn(dCovD2, 'get', CtTyPtr(CtTyClass(dMI)), cdfOverride);
  dRef := Cls('Ref', False); Field(dRef, 'r', CtTyLRef(i32)); Field(dRef, 'c', i8);
  dES := CtDeclScoped(cdkEnum, CtGlobal, 'ES', 0, cskEnum); CtDFlags[dES] := cdfScopedEnum; CtDTarget[dES] := i16;
  dHasES := Cls('HasES', True); Field(dHasES, 'c', i8); Field(dHasES, 'e', CtTyEnum(dES));

  Show(dS1); F(dS1, 'c'); F(dS1, 'i'); F(dS1, 's');
  Show(dBits); F(dBits, 'a'); F(dBits, 'b'); F(dBits, 'c'); F(dBits, 'd'); F(dBits, 'e');
  Show(dNP); Show(dT2); F(dT2, 'd'); B(dT2, dNP);
  Show(dE); Show(dEB); F(dEB, 'x'); B(dEB, dE); Show(dE2); F(dE2, 'x');
  Show(dUn); Show(dHasU); F(dHasU, 'u');
  Show(dPoly); F(dPoly, 'x'); Show(dPD); F(dPD, 'c'); B(dPD, dPoly);
  Show(dTwo); Show(dMI); F(dMI, 'z'); B(dMI, dPoly); B(dMI, dTwo);
  Show(dVB); F(dVB, 'v'); B(dVB, dPoly);
  Show(dDt); Show(dDtD); F(dDtD, 'e'); Show(dAbs); Show(dRef); F(dRef, 'c'); Show(dHasES); F(dHasES, 'e');
  Sl(dPoly, fPolyF); Sl(dPoly, fPolyG); Sl(dPD, fPDG); Sl(dPD, fPDH); Sl(dTwo, fTwoT); Sl(dMI, fMIT);
  Sl(dAbsD, fAbsDP); Sl(dCovB2, fCovB2Get); Sl(dCovD2, fCovD2Get);
  Vt(dDt); Vt(dMI); Vt(dPD); Vt(dVB); Vt(dAbs); Vt(dDtD); Vt(dTwo); Vt(dAbsD); Vt(dPoly); Vt(dCovB2); Vt(dCovD2);
end.
