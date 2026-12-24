{$mode objfpc}
program test_integer_operator_result_types;
{ the type of an integer operator's result; compared with fpc 3.2.2 }
type T1 = 1..10; T2 = -5..5; T3 = 0..100000; T4 = 0..255; R = record f: T1; g: Byte; end;
var q: QWord; a: T1; b: T2; c: T3; d: T4; i, j: LongInt; l: Int64; w: LongWord; r1: R; s: ShortInt; m: SmallInt;
procedure P(v: LongInt); overload; begin Write('L '); end;
procedure P(v: Int64); overload; begin Write('I '); end;
procedure P(v: QWord); overload; begin Write('Q '); end;
begin
  q := High(QWord); a := 3; b := 5; c := 7; d := 9; i := -7; j := 3; l := -5; w := 4294967295; r1.f := 3; r1.g := 8; s := -3; m := -300;
  { a subrange that is never negative is unsigned beside a QWord }
  WriteLn(q div a, ' ', q div b, ' ', q div c, ' ', q div d, ' ', q div i, ' ', q div r1.f);
  WriteLn(q mod a, ' ', q mod b, ' ', q mod c, ' ', q mod d, ' ', a div q, ' ', a mod q, ' ', q > a, ' ', a < q);
  { 4294967295 is a LongWord }
  WriteLn(q * 4294967295, ' ', w * 4294967295, ' ', w + 4294967295, ' ', i * 4294967295);
  P(i and j); P(i or j); P(i xor s); P(q and l); P(l and q); P(l and i); P(i and 1); P(m or s); P(i or 255); P(i or 100); WriteLn;
  WriteLn(i and j, ' ', i or j, ' ', i xor s, ' ', q and l, ' ', l and i, ' ', (i or j) * 1000000000, ' ', (q and l) div 3);
  WriteLn(SizeOf(i and j), SizeOf(i xor j), SizeOf(q and l), SizeOf(i or l), SizeOf(r1.g), ' ', SizeOf(l shr 1), SizeOf(q shr j));
end.
