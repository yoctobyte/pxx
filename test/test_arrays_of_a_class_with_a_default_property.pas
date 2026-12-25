{ An array field of such a class is indexed as an array first. }
{$mode objfpc}{$modeswitch advancedrecords}
type
  TIt = class F: Integer; function G(i: Integer): Integer; procedure S(i, v: Integer); property Items[i: Integer]: Integer read G write S; default; end;
  TR = record N: Integer; function G(i: Integer): Integer; property It[i: Integer]: Integer read G; default; end;
  TA = array of TIt; TF = array[1..2] of TIt; TM = array[0..1, 0..1] of TIt;
  TBox = class A: TA; F: TF; M: TM; R: array of TR; AA: array of TA; FI: TIt; function GA: TA; property PA: TA read A; property PF: TIt read FI; property PG: TA read GA; end;
function TIt.G(i: Integer): Integer; begin Result := F * 10 + i; end;
procedure TIt.S(i, v: Integer); begin F := v + i; end;
function TR.G(i: Integer): Integer; begin Result := N * 100 + i; end;
function TBox.GA: TA; begin Result := A; end;
var b: TBox; t: TIt; p: ^TA; l: TA; bs: array of TBox;
begin
  t := TIt.Create; t.F := 7; b := TBox.Create; SetLength(b.A, 3); b.A[2] := t; b.F[1] := t; b.M[1, 0] := t; SetLength(b.R, 2); b.R[1].N := 3; SetLength(b.AA, 2, 2); b.AA[1][1] := t; b.FI := t;
  WriteLn(b.A[2].F, b.A[2][1], ' ', b.F[1].F, b.F[1][2], ' ', b.M[1, 0].F, b.M[1][0][3], ' ', b.R[1].N, b.R[1][4], ' ', b.AA[1][1].F, b.AA[1, 1][5]);
  WriteLn(b.PA[2].F, b.PA[2][1], ' ', b.PF[6], ' ', b.PG[2].F, b.PG[2][2]); b.A[2][1] := 5; WriteLn(t.F, b.FI[0]); b.FI[2] := 1; WriteLn(t.F);
  p := @b.A; WriteLn(p^[2].F, p^[2][1]); l := b.A; WriteLn(l[2][1], l[2].F); SetLength(bs, 1); bs[0] := b; WriteLn(bs[0].A[2][1], bs[0].FI[1], (b.A[2])[1], (bs[0].A[2] as TIt)[1]);
  with b do WriteLn(A[2][1], F[1].F, FI[1]);
end.
