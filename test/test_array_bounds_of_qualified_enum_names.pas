{ array[TOp.a..TOp.b] }
{$mode objfpc}{$H+}
type TOp = (opAdd, opSub, opMul, opDiv);
const N: array[TOp.opSub..TOp.opMul] of string = ('sub', 'mul');
var a: array[TOp.opAdd..opSub, TOp] of Byte; o: TOp;
begin
  WriteLn(N[opSub], N[opMul], Length(N), ' ', Ord(Low(N)), Ord(High(N)), ' ', SizeOf(a));
  for o := Low(N) to High(N) do Write(N[o], ' ');
  WriteLn;
end.
