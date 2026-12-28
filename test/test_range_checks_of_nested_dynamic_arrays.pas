{ R+: every index of a nested array is checked }
{$mode objfpc}{$R+}
uses SysUtils;
type TR = record k: array of Integer; s: string; end;
var a: array of array of Integer; b: array of TR; c: array of array of array of string; i: Integer; f: array[0..2] of array of Integer; s: array of string; q: array of array[0..1] of Integer;
begin
  SetLength(a, 2, 2); SetLength(b, 1); SetLength(c, 1, 1, 1); i := 5; SetLength(s, 1); SetLength(q, 1);
  try WriteLn(a[1][i]); except on e: Exception do WriteLn('1', e.ClassName); end;
  try WriteLn(a[i][0]); except on e: Exception do WriteLn('2', e.ClassName); end;
  try WriteLn(a[i, 0]); except on e: Exception do WriteLn('3', e.ClassName); end;
  try a[i][0] := 3; except on e: Exception do WriteLn('4', e.ClassName); end;
  try a[i, 0] := 3; except on e: Exception do WriteLn('5', e.ClassName); end;
  try WriteLn(b[i].k[0]); except on e: Exception do WriteLn('6', e.ClassName); end;
  try WriteLn(b[0].k[0]); except on e: Exception do WriteLn('7', e.ClassName); end;
  try WriteLn(c[0][i][0]); except on e: Exception do WriteLn('8', e.ClassName); end;
  try WriteLn(c[i][0][0]); except on e: Exception do WriteLn('9', e.ClassName); end;
  try c[0][0][i] := 'x'; except on e: Exception do WriteLn('10', e.ClassName); end;
  try WriteLn(f[1][0]); except on e: Exception do WriteLn('11', e.ClassName); end;
  try i := 3; WriteLn(f[i][0]); except on e: Exception do WriteLn('12', e.ClassName); end;
  try WriteLn(Length(a[i])); except on e: Exception do WriteLn('13', e.ClassName); end;
  try SetLength(a[i], 3); except on e: Exception do WriteLn('14', e.ClassName); end;
  try Inc(a[i][0]); except on e: Exception do WriteLn('15', e.ClassName); end;
  try a[0][i] += 2; except on e: Exception do WriteLn('16', e.ClassName); end;
  try s[i] := 'a'; except on e: Exception do WriteLn('17', e.ClassName); end;
  try s[i][1] := 'a'; except on e: Exception do WriteLn('18', e.ClassName); end;
  try q[i][0] := 1; except on e: Exception do WriteLn('19', e.ClassName); end;
  try q[0][i] := 1; except on e: Exception do WriteLn('20', e.ClassName); end;
  try b[i].s := 'x'; except on e: Exception do WriteLn('21', e.ClassName); end;
end.
