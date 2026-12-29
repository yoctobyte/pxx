program test_compound_assignment_of_a_double_to_a_single; {$mode objfpc} {$COPERATORS ON}
var g: single; h: single; d: double;
begin g := 1; g += 0.25; writeln(g:0:3); h := 1; h := h + 0.25; writeln(h:0:3); h := h * 0.5; writeln(h:0:3); h := h - 0.5; writeln(h:0:3); d := 1; d += 0.25; writeln(d:0:3); g := 2; h := 0.25; g += h; writeln(g:0:3); g += 1; writeln(g:0:3); g := g / 0.5; writeln(g:0:3); end.
