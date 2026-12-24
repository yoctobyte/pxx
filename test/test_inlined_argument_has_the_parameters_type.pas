{$mode objfpc}
program test_inlined_argument_has_the_parameters_type;
type TE = (ea, eb, ec);
var s: ShortInt; b: Byte; i: LongInt; w: LongWord; bo: Boolean; lb: LongBool; q: Int64; sg: Single; d: Double; e: TE; c: Char;
function G1(x: Byte): LongInt; begin G1 := x; end;
function G2(x: ShortInt): LongInt; begin G2 := x + 1; end;
function G3(x: LongWord): Int64; begin G3 := x; end;
function G4(x: LongInt): Int64; begin G4 := x; end;
function G5(x: Word): Boolean; begin G5 := x > 100; end;
function G6(x: Single): Double; begin G6 := x; end;
function G7(x: Double): Single; begin G7 := x; end;
function G8(x: LongBool): LongInt; begin G8 := Ord(x); end;
function G9(x: LongInt): Double; begin G9 := x; end;
function GA(x: LongWord): Double; begin GA := x; end;
function GB(x: Byte): Char; begin GB := Chr(x); end;
function GC(x: LongInt): Boolean; begin GC := x <> 0; end;
function GD(x: Int64): LongInt; begin GD := x; end;
function GE(x: LongInt): LongInt; begin GE := x * 3; end;
begin s := -1; b := 200; i := 300; w := 3000000000; bo := True; lb := True; q := 5000000001; d := 0.1; sg := 0.1;
WriteLn(G1(i), ' ', G1(s), ' ', G2(b), ' ', G3(s), ' ', G3(i), ' ', G4(w), ' ', G4(q), ' ', G5(i), ' ', G5(s));
WriteLn(G6(d):0:12, ' ', G7(d):0:8, ' ', G7(d) = 0.1, ' ', G8(bo), ' ', G9(w):0:1, ' ', GA(s):0:1, ' ', Ord(GB(i)), ' ', GC(q), ' ', GD(q), ' ', GE(w), ' ', GE(1000000000));
WriteLn(G1(i) + G1(i), ' ', G1(i) = 44, ' ', G4(w) < 0, ' ', GD(q) * 2, ' ', Int64(GE(1000000000)) + 1);
end.
