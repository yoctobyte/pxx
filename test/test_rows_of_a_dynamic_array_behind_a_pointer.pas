{ Every row step through a pointer is a whole row. }
{$mode objfpc}{$H+}
type PD = ^TD; TR = array[0..1] of Integer; TD = array of TR; PE = ^TD; TS3 = array[1..3] of string; TDS = array of TS3; PDS = ^TDS; TG = array[1..2, 1..3] of Byte; TDG = array of TG; PDG = ^TDG; THold = record p: PDS; q: ^TDG; end;
var d: TD; p: PD; e: PE; s: TDS; ps: PDS; g: TDG; pg: PDG; h: THold; r: TR; i, j: Integer; q: ^TD;
procedure Grow(p: PD; n: Integer); begin SetLength(p^, n); p^[n - 1][1] := n; end; procedure Vs(var x: TDS); begin x[0][2] := x[0][2] + '!'; end;
begin Grow(@d, 3); d[0][0] := 5; p := @d; e := @d; q := @d; p^[1] := d[0]; p^[2][0] := 9; for i := 0 to High(p^) do begin for j := 0 to 1 do Write(p^[i][j], ' ', e^[i, j], ' '); end; WriteLn(Length(e^), q^[2][1]); r := e^[2]; WriteLn(r[0], r[1]); for r in p^ do Write(r[0], ','); WriteLn;
 SetLength(s, 2); s[1][3] := 'c'; ps := @s; ps^[0][2] := 'b'; ps^[1] := ps^[0]; Vs(ps^); h.p := ps; h.p^[1][1] := 'a'; WriteLn(s[0][2], s[1][2], s[1][1], Length(h.p^), h.p^[0, 2], s[1][3] = '');
 SetLength(g, 2); pg := @g; h.q := @g; pg^[1][2, 3] := 7; pg^[1][1][1] := 3; h.q^[0] := pg^[1]; h.q^[0][2][2] := 4; WriteLn(g[1][2][3], g[1][1, 1], g[0][2, 3], g[0][2][2], g[1][2][2], SizeOf(pg^[0]), Length(pg^[1]), High(pg^[1][2])); SetLength(pg^, 1); ps^ := nil; p^ := Copy(d, 1, 2); WriteLn(Length(g), Length(s), Length(d), d[0][0], d[1][1]); end.
