{ for t in Tb, High(Tb) in methods and class methods. }
{$mode delphi}
type TT = record A, B: Integer; end; TM = class const Tb: array[0..2] of TT = ((A: 1; B: 2), (A: 3; B: 4), (A: 5; B: 6)); N: array[1..3] of string = ('x', 'y', 'z'); class var CV: array of Integer; var F: Integer; procedure P; class procedure Q; static; class procedure R; end;
procedure TM.P; var t: TT; s: string; i: Integer; begin for t in Tb do Write(t.A, t.B, ' '); for s in N do Write(s); for i in CV do Write(i); WriteLn(High(Tb), Length(N)); end;
class procedure TM.Q; var t: TT; s: string; begin for t in Tb do Write(t.A); for s in N do Write(s); WriteLn; end; class procedure TM.R; var t: TT; i: Integer; begin for t in TM.Tb do Write(t.B); for i in CV do Write(i); WriteLn; end;
var m: TM; t: TT; s: string; begin SetLength(TM.CV, 2); TM.CV[1] := 7; m := TM.Create; m.P; m.Q; m.R; for t in TM.Tb do Write(t.A); for s in m.N do Write(s); WriteLn; end.
