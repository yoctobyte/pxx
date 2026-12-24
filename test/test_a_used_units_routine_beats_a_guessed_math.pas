{ `uses math` was guessed for the unit that calls Sqrt, and its Sum then hid the
  unit's own from the program }
{$mode objfpc} uses uown_math_names, uown_math_names2;
var f: function(const a: array of Double): Double;
begin WriteLn(Sum([1.0, 2.0]):0:1, ' ', Max(1, 2), ' ', Sqrt(4.0):0:1, ' ', Pi:0:3, ' ', Norm(3)); f := @Sum; WriteLn(f([5.0]):0:1); end.
