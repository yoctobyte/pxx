program test_last_unit_in_uses_has_the_name_2;
{$mode objfpc}{$H+}
uses uses_order_a_unit, uses_order_c_unit, uses_order_b_unit;
var pr: procedure(x: Integer); q0: procedure;
begin P(1); Q; Q(); Fn(1); if Fn(2) = 2 then; write(G, G()); pr := @P; pr(1); q0 := @Q; q0; uses_order_a_unit.P(1); uses_order_b_unit.Q; uses_order_c_unit.Q; write(uses_order_a_unit.G); writeln; end.
