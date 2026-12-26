{ Mode delphi, c.D[1].A. }
{$mode delphi}{$H+}
type PR = ^TR; TR = record A: Integer; S: string; N: PR; F: array[0..1] of PR; end; TA = array[0..2] of PR; PA = ^TA; TD = array of PR; PDY = ^TD; PP = ^PR;
 TC = class L: PA; D: TD; function Get(i: Integer): PR; property Items[i: Integer]: PR read Get; default; end;
function TC.Get(i: Integer): PR; begin Result := L[i]; end;
var a: TA; p: PA; r, r2: TR; d1: TD; pd: PDY; c: TC; q: PP; m: array[0..1, 0..1] of PR;
begin r.A := 5; r.S := 'x'; r.N := @r2; r2.A := 7; r2.S := 'yy'; r.F[1] := @r2; a[1] := @r; p := @a; c := TC.Create; c.L := p; c.D := d1; SetLength(c.D, 2); c.D[1] := @r;  m[1, 0] := @r; q := @a[1];
WriteLn(c.D[1].A); end.
