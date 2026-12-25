{ High(r.B), High(p^), High(a[0]): the bounds of the type, not evaluated. }
{$mode objfpc}
type TE = (eA, eB, eC); TSub = 3..9; TR = record Q: QWord; B: Byte; E: TE; S: TSub; C: Char; F: Boolean; W: SmallInt; end; TC = class R: TR; I: Int64; P: ^TE; function G: Byte; end;
function TC.G: Byte; begin G := 1; end;
var r: TR; p: ^TR; a: array[0..1] of TE; b: array of Word; o: TC; e: TE; m: array[2..3, 5..8] of Byte; pb: PByte;
begin p := @r; o := TC.Create; SetLength(b, 2); pb := nil; WriteLn(High(r.Q), ' ', High(r.B), ' ', High(r.E), ' ', High(p^.W), ' ', High(a[0]), ' ', High(b[1]), ' ', High(o.R.B), ' ', High(o.I), ' ', High(r.F), ' ', Ord(High(r.C)), ' ', High(pb^), ' ', High(m[2, 5]));
  WriteLn(Low(r.Q), ' ', Low(r.B), ' ', Low(r.E), ' ', Low(p^.W), ' ', Low(a[0]), ' ', Low(b[1]), ' ', Low(o.I), ' ', Low(r.F), ' ', Ord(Low(r.C)), ' ', Low(pb^)); for e := Low(r.E) to High(r.E) do Write(e, ' '); WriteLn(High(r.S), Low(r.S), High(o.G)); end.
