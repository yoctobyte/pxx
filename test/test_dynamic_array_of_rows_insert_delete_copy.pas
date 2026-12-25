{$mode objfpc}{$H+}
type TSR = array[1..2] of string; TDS = array of TSR;
var s, t: TDS; r: TSR;
begin r[1] := 'a'; r[2] := 'b'; WriteLn(1); Insert(r, s, 0); WriteLn(Length(s)); r[1] := 'c'; Insert(r, s, 0); WriteLn(Length(s), s[0][1], s[1][1]);
t := Copy(s, 1, 1); WriteLn(Length(t), t[0][1]); Delete(s, 0, 1); WriteLn(Length(s), s[0][1]);  end.
