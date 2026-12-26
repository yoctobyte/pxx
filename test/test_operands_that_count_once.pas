{ Inc, Dec, for bounds, case and short circuits. }
{$mode objfpc}{$H+}
{ operands that must count once }
type TR = record A, B: Integer; end; TA = array[0..5] of Integer; TC = class F: array[0..5] of Integer; P: Integer; function GetQ(i: Integer): Integer; procedure SetQ(i, v: Integer); property Q[i: Integer]: Integer read GetQ write SetQ; end;
var a: TA; n, i, j: Integer; s: string; c: TC; r: array[0..2] of TR; d: array of string; p: PInteger;
function Nx: Integer; begin Inc(n); Nx := n; end; function TC.GetQ(i: Integer): Integer; begin GetQ := F[i]; end; procedure TC.SetQ(i, v: Integer); begin F[i] := v; end; function GC: TC; begin Inc(n); GC := c; end;
function Lim: Integer; begin Inc(n); Lim := 3; end;
begin c := TC.Create; n := 0; Inc(a[Nx]); WriteLn(a[1], n); Inc(a[Nx], 5); WriteLn(a[2], n); Dec(GC.F[2], 3); WriteLn(c.F[2], n); GC.Q[1] := GC.Q[2] + 1; WriteLn(c.F[1], n);
n := 0; for i := Nx to Lim do Write(i, ' '); WriteLn(n); for i := Lim downto Nx do Write(i, ' '); WriteLn(n); n := 1; case Nx of 1: WriteLn('one'); 2: WriteLn('two'); 3: WriteLn('three'); end; WriteLn(n);
SetLength(d, 4); n := 0; d[Nx] := 'x'; d[Nx] := d[Nx] + 'q' + d[1]; WriteLn(d[2], n); Insert('zz', d[1], Nx - 3); WriteLn(d[1], n); Delete(d[1], 1, 1); SetLength(d[1], 5); WriteLn(Length(d[1]));
n := 0; i := 2; i := i + Nx * 10 + i; WriteLn(i); n := 0; Str(Nx, s); WriteLn(s, n); Inc(n); Val('17', a[Nx], j); WriteLn(a[3], j, n); p := @a[Nx]; p^ := 5; WriteLn(a[4], n); FillChar(a[Nx], SizeOf(Integer), 1); WriteLn(a[5], n);
i := 0; repeat Inc(i); if i = 2 then Continue; Write(i); until i >= 4; WriteLn; n := 0; while Nx < 4 do Write(n); WriteLn; if (Nx > 0) or (Nx > 0) then WriteLn(n); if (Nx > 100) and (Nx > 0) then else WriteLn(n); end.
