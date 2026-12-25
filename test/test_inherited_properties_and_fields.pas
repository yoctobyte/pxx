{ inherited P, P[i], P := x and inherited F. }
{$mode objfpc}{$H+}
type TA = class private FV: Integer; FA: array[0..3] of Integer; FO: TA; function GI(i: Integer): Integer; procedure SI(i, x: Integer); protected function GP: Integer; procedure SP(x: Integer); public F: Integer; O: TA; property V: Integer read FV write FV; property P: Integer read GP write SP; function Me(k: Integer): TA; property Items[i: Integer]: Integer read GI write SI; default; property Q: TA read FO write FO; end;
 TB = class(TA) protected function GP: Integer; procedure SP(x: Integer); public procedure T; end;
function TA.GI(i: Integer): Integer; begin Result := FA[i]; end; procedure TA.SI(i, x: Integer); begin FA[i] := x; end;
function TA.Me(k: Integer): TA; begin Result := Self; end; function TA.GP: Integer; begin Result := FV * 10; end; procedure TA.SP(x: Integer); begin FV := x + 1; end;
function TB.GP: Integer; begin Result := inherited P + 1; end; procedure TB.SP(x: Integer); begin inherited P := x * 2; end;
procedure TB.T; begin
  inherited V := 5; WriteLn(inherited V, ' ', V, ' ', P); P := 7; WriteLn(inherited V, ' ', inherited P);
  inherited Items[2] := 8; WriteLn(inherited Items[2], Items[2]); F := 3;
  inherited Q := Self;  WriteLn(inherited Q.F, inherited Q[2]); inherited Q.F := 6; Inc(F); WriteLn(F, inherited Me(1).F); if inherited Q.F = 7 then WriteLn('ok'); end;
begin with TB.Create do begin T; Free; end; end.
