{ High(u.TArr), SizeOf(u.TArr), u.TArr(p^) }
{$mode objfpc}{$H+}
uses qualarr_types_a;
var x: qualarr_types_a.TF; p: Pointer; i: Integer;
begin for i := Low(qualarr_types_a.TF) to High(qualarr_types_a.TF) do x[i] := i * 3; p := @x; WriteLn(SizeOf(qualarr_types_a.TF), qualarr_types_a.PB(nil) = nil, qualarr_types_a.TF(p^)[2]); end.
