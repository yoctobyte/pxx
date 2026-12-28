{ x: someunit.TB in a file with a TB of its own }
{$mode objfpc}{$H+}
uses qualarr_types_a;
type TB = array[0..1] of Char; TD = class F: qualarr_types_a.TB; function G(a: qualarr_types_a.TB): qualarr_types_a.TB; end; C = qualarr_types_a.PB; I = qualarr_types_a.TSet; E = qualarr_types_a.TF;
function TD.G(a: qualarr_types_a.TB): qualarr_types_a.TB; begin Result := a; F := a; end;
var x: qualarr_types_a.TB; d: TD; z: C; t: I; e2: qualarr_types_a.TF; e3: E; q: TB; p: ^qualarr_types_a.TB;
begin SetLength(x, 2); x[1] := 7; d := TD.Create; WriteLn(Length(d.G(x)), d.F[1]); z := @x; WriteLn(z^[1]); t := [4]; WriteLn(4 in t, SizeOf(e2), SizeOf(q), SizeOf(e3)); p := @x; WriteLn(p^[1]); end.
