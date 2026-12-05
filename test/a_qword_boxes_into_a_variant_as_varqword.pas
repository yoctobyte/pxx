{ A QWord source -- literal in [2^63, 2^64) or variable -- boxes into a Variant
  as varQWord (21), as FPC boxes it, so writing it, converting it to a string,
  a QWord or a Double, and VarType all read it unsigned. Output is fpc 3.2.2's.
  bug-a-a-wide-unsigned-literal-boxed-into-a-variant-stores-the-wrapped-value }
program vq;
{$mode objfpc}
uses variants;
var v: Variant; q, q2: qword; d: double; s: string; i: int64;
begin
  v := 18446744073709551615; writeln(v);
  v := 9223372036854775808;  writeln(v);
  v := 9223372036854775807;  writeln(v);
  q := 18446744073709551615; v := q; writeln(v, ' ', VarType(v));
  q2 := v; writeln(q2);
  s := v; writeln(s);
  d := v; writeln(d / 1e19:0:6);
  q := 5; v := q; writeln(v, ' ', VarType(v), ' ', VarIsNumeric(v));
  i := v; writeln(i);
  v := v + 1; writeln(v);
  writeln(v = 6);
end.
