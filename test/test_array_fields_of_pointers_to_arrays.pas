{ x.F[1]^[2], q^[1]^[2]. }
{$mode objfpc}{$H+}
type
  TA = array[0..99] of Byte; PA = ^TA; TPAs = array[0..2] of PA; TPDyn = array of PA; TAA = array[0..3] of PA; PAA = ^TAA;
  TX = record FA: TPAs; FD: TPDyn; FI: array[0..1] of PA; end;
  TC = class class var CV: PA; end;
var x: TX; b: TA; i: Integer; aa: TAA; q: PAA; vd: TPDyn; vi: array[0..1] of PA;
begin
  for i := 0 to 99 do b[i] := i;  TC.CV := @b; WriteLn(TC.CV^[8]);
  for i := 0 to 2 do begin x.FA[i] := @b; aa[i] := @b; end; x.FI[1] := @b; SetLength(x.FD, 2); x.FD[1] := @b; q := @aa; vd := x.FD; vi[1] := @b;
  WriteLn(x.FA[2]^[10]); WriteLn(x.FI[1]^[11]); WriteLn(x.FD[1]^[12]); WriteLn(q^[1]^[13]); WriteLn(vd[1]^[3], ' ', vi[1]^[4]);
end.
