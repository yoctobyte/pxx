{ Class layout and vtables (compiler/cxx_abi.inc, part 2) against g++.
  Prints the lines abi_layout_oracle.cpp prints when g++ builds it; `make`
  diffs this output against abi_layout.expected and, with g++ present,
  against the oracle's own output. }
program abi_layout;
{$mode objfpc}{$H+}
{$CASESENSITIVE ON}{$NESTEDCOMMENTS ON}  { as compiler.pas compiles it }

{$include ../../compiler/cxx_abi.inc}

var
  VV, VA, VB2, VD, VE0, VW, VNE, VP2, VV2, VQ, bVDB2: Integer;
  X1, B3, Z, fX1, bZB3: Integer;
  E, E2, P, Q, T1, T2, F, G, H, BF, B1, B2, D, PV, PVD, M, N2: Integer;
  fQd, fT2d, fFe, fGx, fHe2, fBFd, fDz, fN2n: Integer;
  bGE2, bDB2, bDE, bN2M: Integer;

function Cls(const id: AnsiString; pod: Boolean): Integer;
begin
  Result := CxaClsNew(CxaName(-1, cxnClass, id), pod);
end;

function Fld(c, size, align: Integer): Integer;
begin
  Result := CxaClsField(c, size, align, -1, -1);
end;

procedure Virt(c: Integer; const id: AnsiString; params, cvq, flags: Integer);
begin
  CxaClsVirt(c, CxaName(CxaCName[c], cxnFunc, id), params, cvq, 0, flags);
end;

procedure Dtor(c: Integer);
begin
  CxaClsVirt(c, CxaName(CxaCName[c], cxnRaw, 'D1'), CxaList(0), 0, 0, cxvDtor);
end;

procedure L(const n: AnsiString; c: Integer);
begin
  CxaLayout(c);
  WriteLn('L ', n, ' size=', CxaCSize[c], ' align=', CxaCAlign[c]);
end;

procedure OF_(const n, what: AnsiString; f: Integer);
begin
  WriteLn('O ', n, ' ', what, ' ', CxaFOff[f] div 8);
end;

procedure OB(const n, what: AnsiString; b: Integer);
begin
  WriteLn('O ', n, ' ', what, ' ', CxaBOff[b]);
end;

{ a virtual base's offset, and the vtable slot that holds it }
procedure VBO(const n: AnsiString; c, v: Integer);
begin
  WriteLn('VB ', n, ' ', CxaVBaseSlot(c, v), ' ', CxaVBaseOffset(c, v));
end;

procedure V(const n: AnsiString; c: Integer);
var i: Integer;
begin
  if not CxaVtable(c) then begin WriteLn('V ', n, ' refused: ', CxaCErr[c]); Exit; end;
  for i := 0 to CxaVtN - 1 do WriteLn('V ', n, ' ', i, ' ', CxaVt[i]);
end;

function IntList: Integer;
begin
  Result := CxaList(1); CxaListSet(Result, 0, CxaTyBuiltin('i'));
end;

begin
  CxaRTTI := False;
  E := Cls('E', True); E2 := Cls('E2', True);
  P := Cls('P', True); Fld(P, 1, 1); Fld(P, 4, 4);
  Q := Cls('Q', False); CxaClsBase(Q, P, False); fQd := Fld(Q, 1, 1);
  T1 := Cls('T1', False); Fld(T1, 4, 4); Fld(T1, 1, 1);
  T2 := Cls('T2', False); CxaClsBase(T2, T1, False); fT2d := Fld(T2, 1, 1);
  F := Cls('F', False); CxaClsBase(F, E, False); fFe := CxaClsField(F, 1, 1, E, -1);
  G := Cls('G', False); CxaClsBase(G, E, False); bGE2 := CxaClsBase(G, E2, False); fGx := Fld(G, 4, 4);
  H := Cls('H', False); CxaClsBase(H, E, False); Fld(H, 4, 4); fHe2 := CxaClsField(H, 1, 1, E, -1);
  BF := Cls('BF', True);
  CxaClsField(BF, 4, 4, -1, 3); CxaClsField(BF, 4, 4, -1, 30); CxaClsField(BF, 1, 1, -1, 2);
  CxaClsField(BF, 8, 8, -1, 0); fBFd := Fld(BF, 1, 1);

  B1 := Cls('B1', False); Virt(B1, 'h', CxaList(0), 0, 0); Dtor(B1); Fld(B1, 4, 4);
  B2 := Cls('B2', False); Virt(B2, 'h2', CxaList(0), 0, 0); Fld(B2, 4, 4);
  D := Cls('D', False);
  CxaClsBase(D, B1, False); bDB2 := CxaClsBase(D, B2, False); bDE := CxaClsBase(D, E, False);
  Virt(D, 'h2', CxaList(0), 0, 0); Virt(D, 'nd', CxaList(0), 0, 0); fDz := Fld(D, 1, 1);
  Dtor(D);   { implicit: B1's destructor is virtual }
  PV := Cls('PV', False); Virt(PV, 'p', CxaList(0), 0, cxvPure); Virt(PV, 'q', CxaList(0), 0, 0);
  PVD := Cls('PVD', False); CxaClsBase(PVD, PV, False); Virt(PVD, 'q', CxaList(0), 0, 0);
  M := Cls('M', False); Virt(M, 'm', IntList, 1, 0);
  N2 := Cls('N2', False); CxaClsBase(N2, B2, False); bN2M := CxaClsBase(N2, M, False);
  Virt(N2, 'm', IntList, 1, 0); Virt(N2, 'h2', CxaList(0), 0, 0); fN2n := Fld(N2, 8, 8);

  X1 := Cls('X1', False); CxaClsBase(X1, D, False);
  Virt(X1, 'h', CxaList(0), 0, 0); Virt(X1, 'h2', CxaList(0), 0, 0); fX1 := Fld(X1, 4, 4); Dtor(X1);
  B3 := Cls('B3', False); CxaClsBase(B3, B2, False); Virt(B3, 'k', CxaList(0), 0, 0); Fld(B3, 1, 1);
  Z := Cls('Z', False); CxaClsBase(Z, B1, False); bZB3 := CxaClsBase(Z, B3, False);
  Virt(Z, 'k', CxaList(0), 0, 0); Virt(Z, 'h2', CxaList(0), 0, 0); Dtor(Z);

  L('Q', Q); OF_('Q', 'd', fQd);
  L('T2', T2); OF_('T2', 'd', fT2d);
  L('F', F); OF_('F', 'e', fFe);
  L('G', G); OB('G', 'E2', bGE2); OF_('G', 'x', fGx);
  L('H', H); OF_('H', 'e2', fHe2);
  L('BF', BF); OF_('BF', 'd', fBFd);
  L('D', D); OB('D', 'B2', bDB2); OB('D', 'E', bDE); OF_('D', 'z', fDz);
  L('PVD', PVD);
  L('N2', N2); OB('N2', 'M', bN2M); OF_('N2', 'n', fN2n);
  V('D', D);
  V('PVD', PVD);
  V('N2', N2);
  L('X1', X1); OF_('X1', 'x1', fX1);
  V('X1', X1);
  L('Z', Z); OB('Z', 'B3', bZB3);
  V('Z', Z);

  { virtual bases: layout and the vbase-offset slots (their vtables are not built yet) }
  VV := Cls('VV', False); Virt(VV, 'f', CxaList(0), 0, 0); Fld(VV, 4, 4);
  VA := Cls('VA', False); CxaClsBase(VA, VV, True); Fld(VA, 4, 4);
  VB2 := Cls('VB2', False); CxaClsBase(VB2, VV, True); Fld(VB2, 1, 1);
  VD := Cls('VD', False); CxaClsBase(VD, VA, False); bVDB2 := CxaClsBase(VD, VB2, False); Fld(VD, 4, 4);
  VE0 := Cls('VE0', True);
  VW := Cls('VW', False); CxaClsBase(VW, VE0, True); Fld(VW, 4, 4);
  VNE := Cls('VNE', False); Virt(VNE, 'g', CxaList(0), 0, 0);
  VP2 := Cls('VP2', False); CxaClsBase(VP2, VNE, True); Fld(VP2, 4, 4);
  VV2 := Cls('VV2', True); Fld(VV2, 4, 4);
  VQ := Cls('VQ', False); CxaClsBase(VQ, VA, False); CxaClsBase(VQ, VV2, True); Fld(VQ, 8, 8);
  L('VA', VA); WriteLn('O VA VV ', CxaVBaseOffset(VA, VV)); WriteLn('VB VA -3 ', CxaVBaseOffset(VA, VV));
  L('VD', VD); OB('VD', 'VB2', bVDB2); WriteLn('O VD VV ', CxaVBaseOffset(VD, VV));
  WriteLn('VB VD ', CxaVBaseSlot(VD, VV), ' ', CxaVBaseOffset(VD, VV));
  L('VW', VW); WriteLn('O VW VE0 ', CxaVBaseOffset(VW, VE0));
  L('VP2', VP2); WriteLn('O VP2 VNE ', CxaVBaseOffset(VP2, VNE));
  L('VQ', VQ); WriteLn('O VQ VV ', CxaVBaseOffset(VQ, VV)); WriteLn('O VQ VV2 ', CxaVBaseOffset(VQ, VV2));
  VBO('VQ', VQ, VV); VBO('VQ', VQ, VV2);
end.
