{ rounded when stored or written, not in between }
uses Math;
var m, r: Currency; x, d: Double; 
procedure T(v: Double); begin WriteLn(v:0:9); end;
begin m := 1; x := 1.23456789;
  d := m / 3; WriteLn(d:0:9); d := m * x; WriteLn(d:0:9); d := m + x; WriteLn(d:0:9); T(m / 3); d := m / 3 * 3; WriteLn(d:0:9);
  WriteLn(m / 3 = 0.3333, m / 3 > 0.3333); r := m / 3 * 3; WriteLn(r:0:6); r := m / 7 + m / 7 + m / 7; WriteLn(r:0:6); WriteLn(Trunc(m / 3 * 1000000), ' ', Round(m * x * 1000000), ' ', Trunc(m / 3 * x * 1000000)); WriteLn(Sqrt(m / 3):0:9); d := -(m / 3); WriteLn(d:0:9); d := Abs(m / 3); WriteLn(d:0:9);
  d := m * m / 3; WriteLn(d:0:9); d := m * 0.33333; WriteLn(d:0:9); d := x * 2 * m; WriteLn(d:0:9);
end.
