{ Reads and writes. }
{$mode delphi}{$H+}
type TA = array[0..2] of Integer; PA = ^TA; TS = array[1..2] of string; PSA = ^TS; TR = record A: Integer; end; TRA = array[0..2] of TR; PRA = ^TRA; TC = class P: PA; S: PSA; R: PRA; end; TCA = array[0..1] of TC; PCA = ^TCA;
var a: TA; p: PA; s: TS; ps: PSA; r: TRA; pr: PRA; c: TC; ca: TCA; pc: PCA;
begin a[2] := 5; p := @a; s[2] := 'hey'; ps := @s; r[1].A := 7; pr := @r; c := TC.Create; c.P := p; c.S := ps; c.R := pr; ca[1] := c; pc := @ca;
WriteLn(p[2], ps[2], pr[1].A, c.P[2], c.S[2], c.R[1].A, pc[1].P[2], ps[2][1], Length(ps[2])); p[1] := 3; Inc(p[1]); ps[1] := 'q'; pr[2].A := 4; c.R[0].A := 8; WriteLn(a[1], s[1], r[2].A, r[0].A);
end.
