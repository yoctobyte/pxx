{ records }
{$mode objfpc}{$H+}
type PR = ^TR; TC = class n: Integer; end; TE = (ea, eb); PI = ^Integer;
  TR = record A: array[0..3] of Pointer; C: array[0..2] of TC; I: array[1..2] of PI; D: array of Pointer; M: array[0..1, 0..1] of Pointer; end;
var One: TR; x: Pointer; k: Integer = 1; c: TC; pp: PI;
function P: PR; begin P := @One; end;
type TK = class function G: PR; property R: PR read G; end;
function TK.G: PR; begin Result := @One; end;
var o: TK;
begin
  One.A[1] := @One; One.C[1] := TC.Create; One.C[1].n := 7; One.I[2] := @k; SetLength(One.D, 2); One.D[1] := @k; One.M[1, 0] := @k;
  WriteLn(P^.A[1] = @One); x := P^.A[1]; WriteLn(x = @One); WriteLn(P()^.A[k] = nil);
  WriteLn(P^.C[1].n); c := P^.C[1]; WriteLn(c.n); WriteLn(P^.I[2]^); pp := P^.I[2]; WriteLn(pp^);
  WriteLn(P^.D[1] = @k); x := P^.D[1]; WriteLn(x = @k); WriteLn(P^.M[1, 0] = @k); x := P^.M[1][0]; WriteLn(x = @k);
  P^.A[2] := @k; WriteLn(One.A[2] = @k); o := TK.Create; WriteLn(o.G^.A[1] = @One); WriteLn(o.R^.A[1] = @One); x := o.G^.A[2]; WriteLn(x = @k); x := o.R^.A[2]; WriteLn(PI(P^.A[2])^);
  o.Free; One.C[1].Free; end.
