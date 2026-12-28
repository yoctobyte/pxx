{ type A = someunit.TArr and every other kind of type }
{$mode objfpc}{$H+}
uses SysUtils, qualarr_types_a;
type A = qualarr_types_a.TB; B = qualarr_types_a.TR; C = qualarr_types_a.PB; E = qualarr_types_a.TF; F = qualarr_types_a.TCh; G = qualarr_types_a.TS; H = qualarr_types_a.TP; I = qualarr_types_a.TSet; J = array of qualarr_types_a.TB;
function Mk: A; begin SetLength(Result, 3); Result[1] := 5; end;
var x: A; y: B; z: C; w: E; v: F; u: G; t: I; s: J;
begin x := Mk; WriteLn(Length(x), x[1]); y.x := 3; z := @x; WriteLn(z^[1], High(w)); w[2] := 9; v := 'c'; u := 'str'; t := [3]; SetLength(s, 1); s[0] := x; WriteLn(y.x, w[2], v, u, 3 in t, s[0][1], SizeOf(E)); end.
