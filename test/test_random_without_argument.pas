{$mode objfpc}
uses SysUtils;
var x: Double; i: Integer;
begin
  RandSeed := 5; x := Random; WriteLn((x >= 0) and (x < 1)); for i := 1 to 3 do x := x + 2 * Random - 1.0; WriteLn(x < 10); WriteLn(Random < 1); i := Random(10); x := Random(); WriteLn(x < 1);
end.
