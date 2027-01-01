program test_formatfloat_exponent_ties;
{$mode objfpc}
uses sysutils;
const V: array[0..9] of Double = (12345, 1125, 0.5, 1.25, 2.675, 99995, 12355, -12345, 0.0625, 1.005);
var i: Integer;
begin
  for i := 0 to 9 do writeln(FormatFloat('0.###E+00', V[i]), ' ', FormatFloat('0.#E-0', V[i]), ' ', FormatFloat('00.00e+0', V[i]), ' ', FormatFloat('0.00', V[i]), ' ', FormatFloat('0.###', V[i]), ' ', FloatToStrF(V[i], ffExponent, 4, 2), ' ', FloatToStrF(V[i], ffGeneral, 4, 2), ' ', Format('%.3e %.4g', [V[i], V[i]]));
end.
