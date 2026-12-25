{ Abs is one of System, whatever the used units declare.
  bug-p-abs-of-an-int64-is-cut-to-32-bits-when-math-is-visible }
uses math, types, classes, contnrs;
var c: Currency; e: Extended; q: QWord; b: ShortInt; w: Word; s: Single; d: Double; i: Int64;
begin c := -2.5; e := -3.25; b := -5; w := 7; s := -1.5; d := -0.5; i := Low(Int64) + 1; q := 9;
 WriteLn(Abs(c):0:2, Abs(e):0:2, Abs(s):0:2, Abs(d):0:2, ' ', Abs(i), Abs(Int64(-1) shl 40), Abs(-7), Abs(Trunc(d) - 3), Sqr(w), Sqr(s):0:2, Sqr(Int64(100000))); end.
