{ Bounds, three dimensions, records, short strings, a call as the index. }
{$mode objfpc}{$H+}
type TM = array[1..2, 3..5] of Integer; T3 = array[0..1, 1..2, 0..2] of Char; TP = record X, Y: Integer; end; TR = array[0..1, 0..1] of TP; TS = array[0..1, 0..1] of string[10];
 TC = class M: TM; S: TS; function F: TM; procedure Go; end;
var m: TM; t: T3; r: TR; i, j, k: Integer; c: Char; p: TP; o: TC; s: string; row: array[0..2] of Char; pm: ^TM; n: Integer;
function Nx: Integer; begin Inc(n); Result := 1 + n mod 2; end;
function TC.F: TM; begin Result := M; Inc(n); end;
procedure TC.Go; var k: Integer; q: string; begin for k in M[2] do Write(k, ','); for q in S[1] do Write(q, ';'); WriteLn; end;
begin
  for i := 1 to 2 do for j := 3 to 5 do m[i, j] := i * 10 + j;
  for i := 0 to 1 do for j := 1 to 2 do for k := 0 to 2 do t[i, j, k] := Chr(65 + i * 6 + (j - 1) * 3 + k);
  r[1, 0].X := 4; r[1, 1].Y := 5;
  i := 1; for k in m[i] do begin i := 2; if k = 14 then Continue; Write(k, ' '); end; WriteLn;
  for k in m[Nx] do Write(k, ' '); WriteLn(n);
  for c in t[1, 2] do Write(c); for c in t[0][1] do Write(c); WriteLn;
  for p in r[1] do Write(p.X, p.Y, ' '); WriteLn;
  o := TC.Create; o.M := m; o.S[1, 0] := 'ab'; o.S[1, 1] := 'cde'; o.Go;
  for k in o.M[1] do begin if k = 15 then Break; Write(k, ' '); end; for s in o.S[1] do Write(s); WriteLn;
  pm := @m; for k in pm^[2] do Write(k, ' '); WriteLn; n := 0; for k in o.F[2] do Write(k, ' '); WriteLn(n); o.Free;
end.
