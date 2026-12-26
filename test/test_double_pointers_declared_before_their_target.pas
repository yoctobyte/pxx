{ PPA = ^PA; PA = ^TA; TA. }
{$mode objfpc}{$H+}
type PPA = ^PA; PA = ^TA; PPR = ^PR; PR = ^TR; TX = record F: PPA; H: PPR; K: array[0..1] of PPR; end; TA = array[0..9] of Word; TR = record A, B: Byte; N: PPR; end;
var x: TX; a: TA; p: PA; r: TR; q: PR; i: Integer;
begin for i := 0 to 9 do a[i] := i; p := @a; r.A := 1; r.B := 2; q := @r; r.N := @q; x.F := @p; x.H := @q; x.K[1] := @q;
 WriteLn(x.F^^[3], x.H^^.B, x.H^^.N^^.B); WriteLn(x.K[1]^^.B); end.
