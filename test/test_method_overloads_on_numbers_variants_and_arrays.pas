{ Fields, rows, p^, results. }
{$mode delphi}{$H+}
type TI = TArray<Integer>; TR = record N: TI; F: array[0..2] of Integer; D: array of array of Integer; P: ^TI; end;
TC = class procedure P(i: Integer); overload; procedure P(const s: array of Integer); overload; procedure Q(const v: Variant); overload; procedure Q(i: Integer); overload; procedure Q(const a: TI); overload; function G: TI; virtual; end;
procedure TC.P(i: Integer); begin WriteLn('i', i); end; procedure TC.P(const s: array of Integer); begin WriteLn('a', Length(s)); end;
procedure TC.Q(const v: Variant); begin WriteLn('v'); end; procedure TC.Q(i: Integer); begin WriteLn('i', i); end; procedure TC.Q(const a: TI); begin WriteLn('q', Length(a)); end; function TC.G: TI; begin SetLength(Result, 5); end;
var c: TC; r: TR; a: TI; k: array[0..1] of TI;
begin
  c := TC.Create; SetLength(r.N, 3); SetLength(r.D, 2, 4); r.P := @r.N; SetLength(k[1], 2); a := r.N;
  c.P(a); c.P(r.N); c.P(r.F); c.P(r.D[1]); c.P(r.P^); c.P(k[1]); c.P(c.G); c.P(r.N[0]); c.P(r.D[1][2]); c.P(r.P^[1]); c.P(r.F[1]); c.P(Copy(a, 1, 1));
  c.Q(a); c.Q(r.N); c.Q(r.D[1]); c.Q(r.P^); c.Q(k[1]); c.Q(c.G); c.Q(r.N[0]); c.Q(Copy(a, 1, 1)); c.Q(k[1][0]);
end.
