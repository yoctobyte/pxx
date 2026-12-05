{ Write of a real renders at the width of the EXPRESSION's Pascal type, as
  FPC does: the widest real operand wins and `/` over two integers is
  Double. x86-64, i386, aarch64, arm32 and wasm32 printed `s1 + s2` and
  `i * s1` at Double width (they compute Single in double); riscv32 and
  xtensa printed `i / 2` at Single width (they compute it in Single). fpc
  3.2.2 is the oracle.
  bug-a-write-picks-a-different-float-width-per-target-and-both-disagree-with-fpc }
program write_real_width_follows_the_expression;
var s1, s2: Single; d: Double; i: Integer;
begin
  s1 := 2.0; s2 := 1.5; d := 0.25; i := 3;
  writeln(s1 + s2);
  writeln(s1 - s2, ' ', s1 * s2);
  writeln(s1 / s2);
  writeln(-s1);
  writeln(i * s1);
  writeln(s1 + i);
  writeln(i / 2);
  writeln(i / i);
  writeln(s1 + d);
  writeln(s1 * s2 + d);
  writeln((s1 + s2) * 2);
  writeln(s1);
  writeln(d);
  writeln(s1 + s2:12);
  writeln(s1 + s2:0:3);
end.
