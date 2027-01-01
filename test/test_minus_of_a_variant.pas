program test_minus_of_a_variant;
{$mode objfpc}
uses variants;
var v, w: Variant; b: Boolean; i: Integer;
begin v := Low(Int64); w := -v; writeln(string(w), ' ', VarType(w)); w := v * -1; writeln(string(w)); w := 0 - v; writeln(string(w)); v := 5; writeln(string(-v)); v := True; writeln(string(-v), ' ', string(v * 2), ' ', string(v + 1)); v := 2.5; writeln(string(-v)); v := '7'; writeln(string(-v)); i := 3; v := i; writeln(string(-v * 2)); end.
