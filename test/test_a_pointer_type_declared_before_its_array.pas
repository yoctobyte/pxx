{ Fields, class variables, array elements, parameters and results of type PA, PA = ^TA above TA. }
{$mode objfpc}{$H+}
type
  PA = ^TA; PR = ^TR; PD = ^TD; PS = ^TS; PAA = ^TAA;
  TA = array[0..99] of Byte; TD = Double; TS = string; TR = record X, Y: Word; end; TAA = array[0..3] of PA;
  TFn = function(p: PA): Integer; TPAs = array[0..2] of PA; TPDyn = array of PA; TPDs = array[0..2] of PD;
  TX = class F: PA; G: PD; H: PS; FA: TPAs; FD: TPDyn; FI: array[0..1] of PA; FDD: TPDs; class var CV: PA;
    function M(p: PA): Integer; function MD(p: PD): Double; function R1: PA; function RD: PD; property P: PA read F; property PP: PA read R1; end;
function TX.M(p: PA): Integer; begin Result := p^[3]; end; function TX.MD(p: PD): Double; begin Result := p^; end;
function TX.R1: PA; begin Result := F; end; function TX.RD: PD; begin Result := G; end;
function Fn(p: PA): Integer; begin Result := p^[4]; end;
var x: TX; b: TA; d: array[0..3] of Double; s: string; i: Integer; f: TFn; pz: TPAs; aa: TAA; q: PAA;
begin
  for i := 0 to 99 do b[i] := i; for i := 0 to 3 do d[i] := i + 0.5; s := 'str'; x := TX.Create; x.F := @b; x.G := @d; x.H := @s; f := @Fn; TX.CV := @b;
  WriteLn(x.F^[3], x.M(@b), f(@b), x.R1^[5], x.P^[6], x.PP^[7], TX.CV^[8]); WriteLn(x.G^:0:1, x.G[2]:0:1, x.MD(@d):0:1, x.RD^:0:1, x.RD[1]:0:1); WriteLn(x.H^, Length(x.H^));
  for i := 0 to 2 do begin pz[i] := @b; x.FA[i] := @b; aa[i] := @b; x.FDD[i] := @d[i]; end; x.FI[1] := @b; SetLength(x.FD, 2); x.FD[1] := @b; q := @aa;
  WriteLn(pz[1]^[9], ' ', x.FA[2]^[10], ' ', x.FI[1]^[11], ' ', x.FD[1]^[12], ' ', x.FDD[2]^:0:1, ' ', q^[1]^[13]);
end.
