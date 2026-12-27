{ as arguments of every kind }
{$mode objfpc}{$H+}
type PE = ^TE; TE = SmallInt; TB = array[0..3] of TE; PB = ^TB; TN = 0..(MaxInt div SizeOf(TB)) - 1; TRow = array[TN] of TB; PRow = ^TRow; TRA = array[0..2] of PRow; PRA = ^TRA;
var d: array[0..1] of TB; ra: TRA; m: PRA; k: Integer; pp: ^PB; pb0: PB; pr: PRow; b: TB;
procedure S(const x: TB; n: Integer); begin WriteLn(x[0], ' ', x[n]); end; procedure V(var x: TB); begin Inc(x[1], 50); end; procedure W(x: TB); begin WriteLn(x[1]); end;
procedure O(const x: array of TE); begin WriteLn(High(x), x[2]); end;
begin for k := 0 to 3 do begin d[0][k] := k + 1; d[1][k] := -k - 1; end; ra[1] := @d; m := @ra; S(m^[1]^[1], 3); S(m^[1]^[0], 2); V(m^[1]^[1]); W(m^[1]^[1]); O(m^[1]^[1]);
 WriteLn(m^[1]^[1][2], ' ', m^[1]^[1, 3], ' ', SizeOf(m^[1]^[0]), ' ', High(m^[1]^[0])); b := m^[1]^[0]; WriteLn(b[3]); m^[1]^[1] := b; WriteLn(d[1][3]); pb0 := @m^[1]^[1]; WriteLn(pb0^[2]);
 pp := @pb0; WriteLn(pp^^[1], ' ', pp[0]^[1], ' ', pp[0]^[3]); pp[0]^[1] := 9; WriteLn(d[1][1], ' ', d[1][2]); pr := ra[1]; S(pr^[1], 1); FillChar(m^[1]^[0], SizeOf(TB), 0); WriteLn(d[0][3], d[1][0]); end.
