{ Val into fields, p^, elements, Self and class vars. }
{$mode objfpc}{$H+}
type TR = record D: Double; S: Single; I: Integer; B: Byte; W: Word; Q: Int64; C: Cardinal; SI: ShortInt; end; PR = ^TR; PD = ^Double;
  TA = class D: Double; S: Single; R: TR; A: array[0..2] of Double; I: Integer; B: Byte; class var CD: Double; procedure T; end;
var d: Double; sg: Single; r: TR; p: PR; pd1: PD; a: array[0..2] of Double; af: array[0..2] of Single; c: Integer; o: TA; cw: Word; da: array of Double; ab: array[0..3] of Byte;
procedure TA.T; var c: Integer; begin Val('1.5', D, c); Write(D:0:2, c, ' '); Val('2.5', S, c); Write(S:0:2, ' '); Val('3.5', R.D, c); Write(R.D:0:2, ' '); Val('4.5', A[1], c); Write(A[1]:0:2, ' '); Val('5.5', Self.D, c); Write(D:0:2, ' '); Val('77', I, c); Val('200', B, c); Write(I, ' ', B, ' '); Val('6.5', CD, c); WriteLn(CD:0:2); end;
procedure V(var x: Double; out y: Single); var c: Integer; begin Val('7.25', x, c); Val('8.25', y, c); end;
begin
  Val('1.5', d, c); Write(d:0:2, ' '); Val('2.5', sg, c); Write(sg:0:2, ' '); Val('3.5', r.D, c); Write(r.D:0:2, ' '); Val('3.75', r.S, c); Write(r.S:0:2, ' '); p := @r; Val('4.5', p^.D, c); Write(r.D:0:2, ' '); pd1 := @d; Val('5.5', pd1^, c); Write(d:0:2, ' '); Val('6.5', a[2], c); Write(a[2]:0:2, ' '); Val('7.5', af[1], c); Write(af[1]:0:2, ' '); SetLength(da, 2); Val('8.5', da[1], c); WriteLn(da[1]:0:2);
  o := TA.Create; o.T; Val('9.5', o.D, c); Val('1e3', o.A[2], cw); WriteLn(o.D:0:2, ' ', o.A[2]:0:1, ' ', cw); V(d, sg); WriteLn(d:0:3, ' ', sg:0:3);
  r.I := -1; r.B := 1; r.W := 2; Val('250', r.B, c); Val('65000', r.W, c); Val('-5', r.SI, c); Val('9000000000', r.Q, c); Val('4000000000', r.C, c); WriteLn(r.B, ' ', r.W, ' ', r.SI, ' ', r.Q, ' ', r.C, ' ', r.I); ab[0] := 9; ab[2] := 9; Val('77', ab[1], c); WriteLn(ab[0], ab[1], ab[2]);
  with o do begin Val('2.125', D, c); WriteLn(D:0:3); end; Val('12x', r.I, c); WriteLn(r.I, ' ', c); Val('1.2.3', d, c); WriteLn(c); o.Free;
end.
