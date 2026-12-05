{ o2_static_literal_handle: the lit10 half. The two programs differ ONLY in
  whether the ten assignments store a string literal or a variable, so the
  difference in calls to the literal-conversion blob is the literal count:
  10 at -O0/-O1, 0 at -O2/-O3 (EmitStaticLitHandle). Every output is right
  either way; only the emission shows the pass stopped firing.
  bug-o-nothing-asserts-that-o2-actually-uses-the-static-literal-handle }
program p;
var s, t: string; n: integer;
begin
  n := 0; t := ParamStr(0);
  s := 'lit0'; n := n + Length(s);
  s := 'lit1'; n := n + Length(s);
  s := 'lit2'; n := n + Length(s);
  s := 'lit3'; n := n + Length(s);
  s := 'lit4'; n := n + Length(s);
  s := 'lit5'; n := n + Length(s);
  s := 'lit6'; n := n + Length(s);
  s := 'lit7'; n := n + Length(s);
  s := 'lit8'; n := n + Length(s);
  s := 'lit9'; n := n + Length(s);
  writeln(n > 0);
end.
