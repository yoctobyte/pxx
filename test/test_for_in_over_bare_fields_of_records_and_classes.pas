{ for x in Field in a record or class method: every element kind. }
{$mode delphi}
type TP = record X: Integer; S: string; end; TE = (a, b, c);
 TR = record A: array[2..4] of Integer; P: TArray<TP>; S: string; E: set of TE; M: array[0..1] of TP; procedure G; end; TC = class A: array[2..4] of Integer; P: TArray<TP>; S: string; E: set of TE; procedure G; end;
procedure TR.G; var i: Integer; q: TP; ch: Char; z: TE; begin for i in A do Write(i, ' '); for q in P do Write(q.X, q.S, ' '); for ch in S do Write(ch, '.'); for z in E do Write(Ord(z)); for q in M do Write(q.S); WriteLn; end;
procedure TC.G; var i: Integer; q: TP; ch: Char; z: TE; begin for i in A do Write(i, ' '); for q in P do Write(q.X, q.S, ' '); for ch in S do Write(ch, '.'); for z in E do Write(Ord(z)); WriteLn; end;
var r: TR; o: TC; i: Integer; begin o := TC.Create; SetLength(r.P, 2); r.P[1].X := 4; r.P[1].S := 'pp'; r.P[0].X := 1; for i := 2 to 4 do begin r.A[i] := i; o.A[i] := i * 2; end; r.S := 'str'; r.E := [a, c]; r.M[1].S := 'm1'; o.P := r.P; o.S := 'cls'; o.E := [b]; r.G; o.G; end.
