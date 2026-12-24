{$mode objfpc}{$H+}
uses SysUtils, Classes;
const w: array[0..11] of string = ('', '_', 'a', 'A', 'Zz', 'zz', 'zZa', 'b_', 'bA', '[x', '~', 'aé');
var i, j: Integer; l: TStringList; s: string;
function Sg(k: Integer): Integer; begin if k < 0 then Sg := -1 else if k > 0 then Sg := 1 else Sg := 0; end;
begin for i := 0 to 11 do begin for j := 0 to 11 do Write(Sg(CompareText(w[i], w[j])), Sg(CompareStr(w[i], w[j])), Ord(SameText(w[i], w[j])), Ord(SameStr(w[i], w[j])), ' '); WriteLn; end;
WriteLn(CompareText('a', 'c'), CompareText('abc', 'ab'), CompareStr('abc', 'a'), CompareStr('a', 'd'));
l := TStringList.Create; for i := 0 to 11 do l.Add(w[i]); l.Sort; for s in l do Write(s, ','); WriteLn; end.
