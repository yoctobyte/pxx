{ more shapes }
type PR = ^TR; TR = record A: array[0..3] of Pointer; end;
var One: TR; x: Pointer;
function P: PR; begin P := @One; end;
begin One.A[1] := @One; writeln(P^.A[1] = @One); x := P^.A[1]; writeln(x = @One); end.
