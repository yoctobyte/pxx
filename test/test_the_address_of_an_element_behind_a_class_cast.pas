{ @TFoo(o).List[i] }
{$mode objfpc}{$H+}
type TF = record N: Integer; S: string; end; PF = ^TF; TA = class end; TB = class(TA) F: array of TF; G: array[0..2] of TF; H: array of array of Integer; end;
var a: TA; p: PF; q: PInteger; i: Integer;
begin a := TB.Create; i := 1; with TB(a) do begin SetLength(F, 3); SetLength(H, 2, 2); end; p := @TB(a).F[i]; p^.N := 4; p := @TB(a).G[i]; p^.S := 'g'; q := @TB(a).H[1][i]; q^ := 9; q := @TB(a).F[i].N; Inc(q^); q := @(a as TB).F[2].N; q^ := 6; WriteLn(TB(a).F[1].N, TB(a).G[1].S, TB(a).H[1][1], TB(a).F[2].N, Length(TB(a).F)); end.
