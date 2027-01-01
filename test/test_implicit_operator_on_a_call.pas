program test_implicit_operator_on_a_call; {$mode objfpc}{$H+}
uses sysutils;
type V2 = record x, y: Integer; end;
operator + (const a, b: V2): V2; begin result.x := a.x + b.x; result.y := a.y + b.y; end;
operator * (const a: V2; k: Integer): V2; begin result.x := a.x * k; result.y := a.y * k; end;
operator - (const a: V2): V2; begin result.x := -a.x; result.y := -a.y; end;
operator := (const a: V2): string; begin result := '(' + inttostr(a.x) + ',' + inttostr(a.y) + ')'; end;
operator := (const a: V2): Integer; begin result := a.x * 100 + a.y; end;
operator := (const a: V2): Double; begin result := a.x / 4; end;
var a, b: V2; s: string; i: Integer; d: Double;
function ff: V2; begin result.x := 8; result.y := 9; end;
begin
  a.x := 1; a.y := 2; b := a;
  s := a + b; writeln(s); s := -a; writeln(s); s := b + b * 2; writeln(s);
  s := ff; writeln(s); s := -ff; writeln(s); s := ff + a; writeln(s);
  i := -a; writeln(i); i := a + b; writeln(i); d := a + b; writeln(d:0:2);
end.
