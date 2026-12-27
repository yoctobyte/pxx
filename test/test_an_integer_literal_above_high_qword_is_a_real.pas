{ in constants, comparisons and arithmetic }
{$mode objfpc}
const C = 2417851639229258349412352; H: Double = 100000000000000000000;
var d: Double;
begin d := 2417851639229258349412352; WriteLn(d / 1e24:0:6); WriteLn(d = 2417851639229258349412352, C / 1e24:0:6, H / 1e20:0:3); d := 100000000000000000000 * 2 + 1; WriteLn(d / 1e20:0:3); d := -99999999999999999999; WriteLn(d / 1e20:0:3); end.
