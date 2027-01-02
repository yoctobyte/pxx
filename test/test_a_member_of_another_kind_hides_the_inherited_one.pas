program test_a_member_of_another_kind_hides_the_inherited_one;
{$mode delphi}
type
  TA = class F: Integer; function GP: Integer; procedure SP(v: Integer); property P: Integer read GP write SP; property P2: Integer read GP; property P3: Integer read GP; function M: Integer; function M2: Integer; class var CV: Integer; const K = 1; end;
  TB = class(TA) P: string; M2: string; function P2: Integer; function F: string; property M: Integer read GP; const P3 = 'const'; class var K: string; const CV = 'cv'; procedure T; end;
  TC = class(TB) procedure U; end;
function TA.GP: Integer; begin Result := 100 + F; end;
procedure TA.SP(v: Integer); begin F := v; end;
function TA.M: Integer; begin Result := 200; end;
function TA.M2: Integer; begin Result := 201; end;
function TB.P2: Integer; begin Result := 300; end;
function TB.F: string; begin Result := 'FF'; end;
procedure TB.T; begin P := 'inT'; M2 := 'm2T'; writeln(P, ' ', P2, ' ', P3, ' ', F, ' ', M, ' ', M2, ' ', K, ' ', CV); end;
procedure TC.U; begin writeln(P, ' ', P2, ' ', P3, ' ', F, ' ', M, ' ', M2, ' ', K, ' ', CV); P := 'inU'; end;
var c: TC; a: TA; b: TB;
begin
  TB.K := 'kk'; c := TC.Create; a := c; b := c; a.P := 5; a.CV := 3; b.P := 'bp'; b.M2 := 'bm'; c.T; c.U;
  writeln(c.P, ' ', c.P2, ' ', c.P3, ' ', c.F, ' ', c.M, ' ', c.M2, ' ', c.K, ' ', c.CV);
  writeln(a.P, ' ', a.P2, ' ', a.P3, ' ', a.F, ' ', a.M, ' ', a.M2, ' ', a.K, ' ', a.CV);
  c.P := 'cp'; writeln(b.P, ' ', a.P); with c do begin P := 'wp'; M2 := 'wm'; writeln(P, ' ', P2, ' ', P3, ' ', F, ' ', M, ' ', M2, ' ', K, ' ', CV); end;
  writeln(c.P + c.M2, ' ', Length(c.P), ' ', c.M + 1); TA(c).P := 8; writeln(TA(c).P, c.P, TB(a).P);
end.
