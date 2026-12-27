{ of pointers to arrays; absolute }
{$mode objfpc}{$H+}
type R1 = array[1..100] of Double; P1 = ^R1; R2 = array[1..100] of ^R1; P2 = ^R2;
procedure T(n: Integer; var a1; var b1);
var a: R2 absolute a1; b: R1 absolute b1; al: P2; t: ^R1; i, j: Integer; h: Double;
  procedure D(r: Integer);
  var k: Integer;
  begin h := al^[i]^[j]; for k := 1 to r do h := h + al^[k]^[k] * t^[k] + b[k]; al^[i]^[j] := h; a[1]^[2] := h; end;
begin
  GetMem(al, n * SizeOf(Pointer)); for i := 1 to n do begin GetMem(al^[i], n * SizeOf(Double)); for j := 1 to n do al^[i]^[j] := i + j; end;
  GetMem(t, n * 8); for i := 1 to n do t^[i] := i; i := 2; j := 1; D(n); WriteLn(h:0:2, ' ', al^[2]^[1]:0:2);
end;
var q: R1; w: array[1..3] of P1; z: R1;
begin q[1] := 1; q[2] := 2; q[3] := 3; w[1] := @z; T(3, w, q); WriteLn(z[2]:0:2); end.
