{ `[r, q]` for `array of TRec` is not an array of const. }
{$mode objfpc}{$H+}
type TI = array[0..2] of Integer; TRec = record n: Integer; s: string; end; TF = array[1..2] of string[7]; TO1 = class procedure M(const a: array of TRec; k: Integer); procedure F(const a: array of TF); end;
procedure N(const a: array of TI); var i: Integer; begin Write(High(a), ':'); for i := 0 to High(a) do Write(a[i][0], a[i][2], ' '); WriteLn; end;
procedure NV(var a: array of TI); begin a[0][1] := 77; end;
procedure TO1.M(const a: array of TRec; k: Integer); var i: Integer; begin Write(k, ':'); for i := 0 to High(a) do Write(a[i].n, a[i].s, ' '); WriteLn; end;
procedure TO1.F(const a: array of TF); begin WriteLn(High(a), a[High(a)][2]); end;
procedure L(const a: array of const); begin WriteLn(High(a)); end;
procedure X(const a: array of TRec); overload; begin WriteLn('recs ', Length(a)); end;
procedure X(const a: TRec); overload; begin WriteLn('rec'); end;
function R(n: Integer): TRec; begin Result.n := n; Result.s := StringOfChar('r', n); end;
var m: array[1..4] of TI; i, j: Integer; o: TO1; f: array[0..1] of TF; q: TRec; w: array[5..6] of TRec;
begin
  for i := 1 to 4 do for j := 0 to 2 do m[i][j] := i * 10 + j;
  N(m); N(m[2..3]); NV(m[3..4]); WriteLn(m[3][1], ' ', m[1][1]); N([m[1], m[4]]);
  o := TO1.Create; q := R(2); o.M([q, R(3), R(1)], 9); w[5] := q; w[6] := R(4); o.M(w, 1); o.M([], 0); o.M(w[6..6], 2);
  f[1][2] := 'short'; o.F(f); o.F([f[1], f[0]]); L([1, 'a', q.n]); L([]); X(q); X([q]); X([q, q]); X(w);
  for i := 1 to 3 do o.M([R(i), q], i);
  o.Free;
end.
