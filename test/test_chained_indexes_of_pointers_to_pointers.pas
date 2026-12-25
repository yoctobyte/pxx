{ Two and three levels, records, fields, stores. }
{$mode objfpc}{$H+}
type PI = ^Integer; PPI = ^PI; PPPI = ^PPI; PRec = ^TRec; TRec = record N: Integer; Q: PPI; S: string; end; PPRec = ^PRec;
  TPA = array[0..1] of PPI;
var i, j: Integer; a: array[0..1] of PI; b: array[0..1] of PPI; e: PPPI; r: TRec; pr: array[0..1] of PRec; ppr: PPRec; h: TPA;
begin
  i := 5; j := 6; a[0] := @i; a[1] := @j; b[0] := @a[0]; b[1] := @a[1]; e := @b[0];
  WriteLn(e[0][1]^, ' ', e[1][0]^, ' ', e^[1]^);
  WriteLn(e[0][1][0]);
  r.Q := @a[0]; r.N := 9; r.S := 'str'; WriteLn(r.Q[1]^, ' ', r.Q[0][0]); r.Q[1]^ := 66; r.Q[0][0] := 55; WriteLn(i, ' ', j);
  pr[0] := @r; pr[1] := @r; ppr := @pr[0]; WriteLn(ppr[1]^.N, ' ', ppr[1][0].N, ' ', ppr[0][0].S, ' ', ppr[1]^.Q[1]^);
  h[0] := @a[0]; h[1] := @a[1]; WriteLn(h[0][1]^, ' ', h[1][0]^, ' ', h[0][0][0]);
  e[0][1]^ := 77; WriteLn(j); Inc(e[0][0]^, 2); WriteLn(i);
end.
