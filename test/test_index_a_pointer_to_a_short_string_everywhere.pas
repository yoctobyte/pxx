{$mode objfpc}{$H+}
type S8 = string[8]; P8 = ^S8; PSS = ^ShortString;
  TR = record P: P8; Q: PSS; R: PShortString; G: array[0..1] of P8; end;
  TC = class F: P8; function M: P8; end;
var b: array[0..3] of S8; a: array[0..3] of ShortString; r: TR; c: TC; i: Integer; p: P8; q: PSS; long: string; x: array of S8;
function TC.M: P8; begin Result := F; end;
function FP: P8; begin Result := @b[0]; end;
function FQ: PShortString; begin Result := @a[0]; end;
procedure V(var s: S8); begin s := s + '+'; end;
procedure Fill; var i: Integer; begin for i := 0 to 3 do begin b[i] := 'b' + Chr(48 + i); a[i] := 'a' + Chr(48 + i); end; end;
procedure Show; var i: Integer; begin for i := 0 to 3 do Write(b[i], ' ', a[i], ' '); WriteLn; end;
begin
  long := 'abcdefghijklmnop'; Fill; r.P := @b[0]; r.Q := @a[0]; r.R := @a[0]; r.G[1] := @b[1]; c := TC.Create; c.F := @b[1]; p := @b[0]; q := @a[0];
  WriteLn(r.P[1], r.Q[2], r.R[3], c.F[1], c.M[2], FP[1], FQ[2]);
  WriteLn(r.P[1][2], r.Q[2][2], r.R[3][1], c.F[1][2], FP()[1][2], P8(@b)[3][2], q[3][1]);
  r.P[1] := long; Show; Fill; c.F[1] := long; Show; Fill; P8(@b)[1] := long; Show; Fill; (p + 2)^ := long; Show; Fill; p[0] := long; Show; Fill; r.P^ := long; Show; Fill;
  p[1][1] := 'X'; q[2][2] := 'Y'; V(p[2]); V(r.P[3]); Show;
  WriteLn((p + 1)^[1], (p + 3)^, Length(p[2]), Length(r.Q[1]), p[1] = 'X1', (p + 3) - p, SizeOf(p[1]), SizeOf(q[1]));
  Inc(p); Inc(q, 2); WriteLn(p^, q^); Dec(p); SetLength(p[1], 1); WriteLn(p[1]); Delete(p[2], 1, 1); Insert('zz', p[2], 1); WriteLn(p[2]); Str(42, p[0]); WriteLn(p[0]);
  long := p[1] + q[0] + r.P[3]; WriteLn(long); for i := 0 to 3 do Write(UpCase(p[i][1])); WriteLn; case p[0][1] of '4': WriteLn('four'); end;
  WriteLn(r.G[1]^, r.G[1][1]); SetLength(x, 3); x[2] := 'dyn'; p := @x[0]; WriteLn(p[2]);
end.
