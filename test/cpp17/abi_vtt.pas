{ Vtables, VTTs and construction vtables of classes with virtual bases
  (compiler/cxx_abi.inc) against g++: the lines abi_vtt_oracle.cpp prints
  (`nm -S abi_vtt_gxx | abi_vtt_gxx`), each table's entries in order. The
  row compares both after a stable sort on the symbol. }
program abi_vtt;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}

var
  VV, VA, VB2, VD, NE, VP2, X, Y, Z, NE2, W, U, B3, DD, P, Q2, M, N: Integer;
  R1, R2, RD, RV, CA, CB, C0, CC, CE: Integer;

function Cls(const id: AnsiString): Integer;
begin
  Result := CxaClsNew(CxaName(-1, cxnClass, id), False);
end;

procedure Fld(c, size, align: Integer);
begin
  CxaClsField(c, size, align, -1, -1);
end;

procedure Virt(c: Integer; const id: AnsiString);
begin
  CxaClsVirt(c, CxaName(CxaCName[c], cxnFunc, id), CxaList(0), 0, 0, 0);
end;

{ a virtual function returning a pointer to class r }
procedure VirtR(c: Integer; const id: AnsiString; r: Integer);
begin
  CxaVirtReturns(CxaClsVirt(c, CxaName(CxaCName[c], cxnFunc, id), CxaList(0), 0, 0, 0), r);
end;

procedure Dtor(c: Integer);
begin
  CxaClsVirt(c, CxaName(CxaCName[c], cxnRaw, 'D1'), CxaList(0), 0, 0, cxvDtor);
end;

procedure Base(c, b: Integer; virt: Boolean);
begin
  CxaClsBase(c, b, virt);
end;

procedure Group(const sym: AnsiString);
var i: Integer;
begin
  for i := 0 to CxaVtN - 1 do WriteLn(sym, ' ', i, ' ', CxaVt[i]);
end;

{ class c's vtable group, its VTT and the construction vtables it uses }
procedure Show(c: Integer);
var i, n: Integer; tt: array of AnsiString; cc, co: array of Integer;
begin
  if not CxaVtable(c) then begin WriteLn('refused ', CxaCErr[c]); Exit; end;
  Group(CxaMangleSpecial('TV', CxaTyNamed(CxaCName[c])));
  if not CxaVTT(c) then begin WriteLn('refused VTT ', CxaCErr[c]); Exit; end;
  n := CxaTTN;
  SetLength(tt, n + 1);
  for i := 0 to n - 1 do tt[i] := CxaTT[i];
  for i := 0 to n - 1 do WriteLn(CxaMangleSpecial('TT', CxaTyNamed(CxaCName[c])), ' ', i, ' ', tt[i]);
  n := CxaTTCN;
  SetLength(cc, n + 1); SetLength(co, n + 1);
  for i := 0 to n - 1 do begin cc[i] := CxaTTCCls[i]; co[i] := CxaTTCOff[i]; end;
  for i := 0 to n - 1 do
    if CxaCtorVtable(c, cc[i], co[i]) then Group(CxaMangleCtorVtable(c, co[i], cc[i]));
end;

begin
  CxaRTTI := False;
  VV := Cls('VV'); Virt(VV, 'f'); Virt(VV, 'k'); Fld(VV, 4, 4);
  VA := Cls('VA'); Base(VA, VV, True); Fld(VA, 4, 4); Virt(VA, 'f'); Virt(VA, 'ga');
  VB2 := Cls('VB2'); Base(VB2, VV, True); Fld(VB2, 1, 1); Virt(VB2, 'k');
  VD := Cls('VD'); Base(VD, VA, False); Base(VD, VB2, False); Fld(VD, 4, 4); Virt(VD, 'f');
  NE := Cls('NE'); Virt(NE, 'g');
  VP2 := Cls('VP2'); Base(VP2, NE, True); Fld(VP2, 4, 4); Virt(VP2, 'g');
  X := Cls('X'); Base(X, NE, True); Fld(X, 4, 4); Virt(X, 'xf');
  Y := Cls('Y'); Base(Y, X, False); Fld(Y, 4, 4); Virt(Y, 'g');
  Z := Cls('Z'); Base(Z, X, True); Base(Z, NE, True); Fld(Z, 4, 4); Virt(Z, 'zf');
  NE2 := Cls('NE2'); Virt(NE2, 'h');
  W := Cls('W'); Base(W, NE, True); Base(W, NE2, True); Fld(W, 4, 4); Virt(W, 'h');
  U := Cls('U'); Base(U, W, True); Base(U, NE2, True); Virt(U, 'uf');
  B3 := Cls('B3'); Dtor(B3); Fld(B3, 4, 4);
  DD := Cls('DD'); Base(DD, B3, True); Dtor(DD);
  P := Cls('P'); Virt(P, 'p'); Fld(P, 4, 4);
  Q2 := Cls('Q2'); Virt(Q2, 'q'); Fld(Q2, 4, 4);
  M := Cls('M'); Base(M, P, False); Base(M, Q2, False); Fld(M, 4, 4);
  N := Cls('N'); Base(N, M, True); Virt(N, 'q'); Virt(N, 'p');
  { covariant returns }
  R1 := Cls('R1'); Dtor(R1); Fld(R1, 4, 4);
  R2 := Cls('R2'); Virt(R2, 'z'); Fld(R2, 4, 4);
  RD := Cls('RD'); Base(RD, R1, False); Base(RD, R2, False); Fld(RD, 4, 4); Dtor(RD);
  RV := Cls('RV'); Base(RV, R2, True); Fld(RV, 4, 4);
  CA := Cls('CA'); VirtR(CA, 'get', R2); VirtR(CA, 'vget', R2);
  CB := Cls('CB'); Base(CB, CA, False); VirtR(CB, 'get', RD); VirtR(CB, 'vget', RV);
  C0 := Cls('C0'); Virt(C0, 'c0'); Fld(C0, 8, 8);
  CC := Cls('CC'); Base(CC, C0, False); Base(CC, CA, False); VirtR(CC, 'get', RD);
  CE := Cls('CE'); Base(CE, CB, False); VirtR(CE, 'get', RD);
  Show(R1); Show(R2); Show(RD); Show(RV); Show(CA); Show(CB); Show(C0); Show(CC); Show(CE);
  Show(VV); Show(VA); Show(VB2); Show(VD); Show(NE); Show(VP2); Show(X); Show(Y); Show(Z);
  Show(NE2); Show(W); Show(U); Show(B3); Show(DD); Show(P); Show(Q2); Show(M); Show(N);
end.
