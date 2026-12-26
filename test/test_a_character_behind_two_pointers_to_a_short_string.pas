{ pp^[1] and (pp^ + 1)^. }
{$mode objfpc}{$H-}
type S5 = string[5]; PS5 = ^S5; PPS5 = ^PS5;
var a: array[1..3] of S5; p: PS5; pp: PPS5;
procedure T1; begin (p + 2)^[1] := 'X'; end;
procedure T2; begin WriteLn(pp^[1]); end;
procedure T3; begin WriteLn((pp^ + 1)^); end;
procedure T4; begin p[2][2] := 'Y'; end;
procedure T5; begin WriteLn(pp^^[2], pp^^); pp^^[2] := 'Z'; end;
begin a[1] := 'one'; a[2] := 'two'; a[3] := 'three'; p := @a[1]; pp := @p; T1; T2; T3; T4; T5; WriteLn(a[1], a[2], a[3]); end.
