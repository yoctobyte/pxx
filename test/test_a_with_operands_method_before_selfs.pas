{ methods, functions, properties, class methods }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TI = class n: Integer; procedure A(x: Integer); function F(x: Integer): Integer; procedure Z; function G: Integer; property P: Integer read G; class procedure K; end;
 TC = class n: Integer; procedure A(x: Integer); function F(x: Integer): Integer; procedure Z; function G: Integer; class procedure K; procedure Go; property P: Integer read G; end; TR = record procedure A(x: Integer); function G: Integer; end;
procedure TI.A(x: Integer); begin WriteLn('I.A', x); end; function TI.F(x: Integer): Integer; begin Result := x + 100; end; procedure TI.Z; begin WriteLn('I.Z'); end; function TI.G: Integer; begin Result := 11; end; class procedure TI.K; begin WriteLn('I.K'); end;
procedure TC.A(x: Integer); begin WriteLn('C.A', x); end; function TC.F(x: Integer): Integer; begin Result := x + 200; end; procedure TC.Z; begin WriteLn('C.Z'); end; function TC.G: Integer; begin Result := 22; end; class procedure TC.K; begin WriteLn('C.K'); end;
procedure TR.A(x: Integer); begin WriteLn('R.A', x); end; function TR.G: Integer; begin Result := 33; end;
procedure TC.Go; var i: TI; r: TR; o: TC; m: procedure of object; kk: Integer;
begin i := TI.Create; i.n := 5; n := 6; with i do begin A(1); WriteLn(F(1), ' ', G, ' ', G + 1, ' ', P, ' ', n); Z; K; kk := F(G); WriteLn(kk); Self.A(2); if G = 11 then Z; WriteLn(G()); end;
 with r do begin A(3); WriteLn(G); Z; end; with i, r do begin A(4); WriteLn(G, F(1)); end; with r, i do begin A(5); WriteLn(G); end; o := TC.Create; o.n := 9; with o do begin A(n); WriteLn(n); end; with i do begin end; m := @i.Z; m(); A(7); Z; WriteLn(F(1), G); end;
begin TC.Create.Go; end.
