{ F: Dbl for F: @Dbl in constants, arrays, records and variables. }
program dr1;
{$mode delphi}
type TF = function(x: Integer): Integer; TP = procedure; TE = record N: string; F: TF; P: TP; end;
function Dbl(x: Integer): Integer; begin Result := x * 2; end; function Sq(x: Integer): Integer; begin Result := x * x; end; procedure Hi; begin WriteLn('hi'); end; function K: Integer; begin Result := 3; end;
const T: array[0..1] of TE = ((N: 'dbl'; F: Dbl; P: Hi), (N: 'sq'; F: @Sq; P: nil)); One: TF = Sq; Arr: array[1..3] of TF = (Dbl, Sq, nil); Pr: TP = Hi;
var V: TF = Dbl; i: Integer;
procedure L; const C: TF = Sq; begin WriteLn(C(9)); end;
begin for i := 0 to 1 do begin WriteLn(T[i].N, T[i].F(7)); if Assigned(T[i].P) then T[i].P; end; WriteLn(One(5), Arr[1](5), Arr[2](6), Assigned(Arr[3]), V(4)); Pr; L; end.
