{ baked array constants }
const KA: array[0..1] of Currency = (1.11111, 2.22222); KB: array[0..1] of Currency = (1.11111, 2);
var x: Double = 1.11111;
begin KA[1] := x; WriteLn(KA[0]:0:6, KA[1]:0:6, KB[0]:0:6); end.
