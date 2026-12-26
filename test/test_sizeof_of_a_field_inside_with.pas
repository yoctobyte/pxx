{ SizeOf(Field) in a with block. }
{$mode objfpc}{$H+}
type TE = record Key: array[0..3] of Char; V: Word; R: record q: Int64; end; S: string[9]; D: array of Integer; P: Pointer; end; PE = ^TE; TEs = array[0..9] of TE; PEs = ^TEs; TH = record E: PEs; C: Integer; end; PH = ^TH; TC = class F: array[0..4] of Word; Fx: TE; procedure M; end;
var h: TH; p: PH; e: TE; es: TEs; V: Int64; o: TC;
procedure TC.M; begin WriteLn(SizeOf(F), SizeOf(Fx), SizeOf(F[1])); with Fx do WriteLn(SizeOf(S), SizeOf(Key), SizeOf(F)); end;
begin New(h.E); p := @h; h.C := 1; with e do WriteLn(SizeOf(Key), SizeOf(V), SizeOf(R), SizeOf(R.q), SizeOf(S), SizeOf(D), SizeOf(P), SizeOf(e), SizeOf(TE), SizeOf(Integer)); with es[2] do WriteLn(SizeOf(Key)); with h.E^[1] do WriteLn(SizeOf(Key), High(Key), Length(Key)); with p^, E^[C] do WriteLn(SizeOf(Key), SizeOf(E^), SizeOf(E), SizeOf(Key[1])); with p^ do WriteLn(SizeOf(E^[1].Key), SizeOf(C)); WriteLn(SizeOf(V)); o := TC.Create; o.M; with o do WriteLn(SizeOf(F), SizeOf(Fx.R)); end.
