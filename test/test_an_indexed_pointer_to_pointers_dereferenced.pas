{ d[1]^, e[1]^^. }
{$H+}
type PS = ^string; PI = ^Integer; PPI = ^PI; PPPI = ^PPI; T = record K: Integer; N: PS; end; PT = ^T; PPT = ^PT; PPC = ^PChar;
var i: array[0..2] of Integer = (5, 6, 7); a: array[0..1] of PI; d: PPI; b: array[0..1] of PPI; e: PPPI; c: array[0..1] of PChar = ('ab', 'cd'); q: PPC; t1: T; g: array[0..1] of PT; h: PPT; s: string; da: array of PI; k: Integer;
begin a[0] := @i[0]; a[1] := @i[2]; d := @a[0]; b[0] := @a[0]; b[1] := @a[1]; e := @b[0]; q := @c[0]; k := 1; s := 'str'; t1.K := 3; t1.N := @s; g[1] := @t1; h := @g[0]; SetLength(da, 2); da[1] := @i[1];
WriteLn(d[1]^, ' ', d[k]^ + 1, ' ', a[1]^, ' ', e[1]^^, ' ', da[1]^); WriteLn(q[1], q[1]^); WriteLn(h[1]^.K, h[k]^.N^, Length(h[1]^.N^), h[1]^.N^[2]); d[1]^ := 70; Inc(d[0]^); WriteLn(i[0], ' ', i[2]); h[1]^.N^ := 'new'; WriteLn(s); with h[1]^ do WriteLn(K); end.
