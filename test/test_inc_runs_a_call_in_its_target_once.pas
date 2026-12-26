{ Enumerations, characters, pointers, 64-bit and 16-bit elements. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TE = (A1, B1, C1, D1); TC = class E: array[0..3] of TE; C: array[0..3] of Char; P: array[0..3] of PInteger; Q: array[0..3] of Int64; W: array[0..3] of Word; B: array[0..3] of Byte; Fl: array[0..1] of Double; procedure Go; function Me: TC; end;
var n: Integer; c: TC; d: array[0..5] of Integer; i: Integer; function Nx: Integer; begin Inc(n); Nx := n; end; function TC.Me: TC; begin Inc(n); Me := Self; end;
procedure TC.Go; begin Inc(Me.W[1]); Dec(Me.Me.W[2], 7); Inc(Self.Me.B[1], 250); Inc(Me().B[1], 10); end;
begin c := TC.Create; Inc(c.E[Nx], 2); Inc(c.E[Nx]); WriteLn(Ord(c.E[1]), Ord(c.E[2])); c.C[3] := 'a'; Inc(c.C[Nx], 3); WriteLn(c.C[3], n); for i := 0 to 5 do d[i] := i * 11; for i := 0 to 3 do c.P[i] := @d[i]; n := 0; Inc(c.P[Nx]); Inc(c.P[Nx], 3); Dec(c.P[Nx], 2); WriteLn(c.P[1]^, ' ', c.P[2]^, ' ', c.P[3]^, n); Inc(c.P[Nx - 4]^, 100); WriteLn(d[0]); n := 0; c.Q[1] := $FFFFFFFF; Inc(c.Q[Nx]); Dec(c.Q[Nx]); WriteLn(c.Q[1], ' ', c.Q[2]); c.Go; WriteLn(c.W[1], ' ', c.W[2], ' ', c.B[1], ' ', n); n := 0; c.W[2] := 65535; Inc(c.W[Nx + 1]); WriteLn(c.W[2]); end.
