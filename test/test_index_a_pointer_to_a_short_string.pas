{$mode objfpc}{$H+}
type S8 = string[8]; P8 = ^S8; PSS = ^ShortString; PA = ^AnsiString;
var a: array[0..2] of ShortString; b: array[0..2] of S8; c: array[0..2] of AnsiString; q: PSS; r: P8; t: PA; i: Integer; s: string;
begin
  for i := 0 to 2 do begin a[i] := 'aa' + Chr(48 + i); b[i] := 'bb' + Chr(48 + i); c[i] := 'cc' + Chr(48 + i); end;
  q := @a[0]; r := @b[0]; t := @c[0];
  WriteLn(t[1]); WriteLn(r[1]); WriteLn(q[1]);
  s := q[2]; WriteLn(s); s := r[2]; WriteLn(s); WriteLn(q[1][3], r[1][3], t[1][3]);
  q[1] := 'new'; r[1] := 'neu'; t[1] := 'nieuw'; WriteLn(a[1], b[1], c[1]); WriteLn((q + 1)^, (r + 2)^, (t + 1)^);
  WriteLn(PSS(@a)[1]); WriteLn(P8(@b)[1], Length(q[1]), Length(r[2])); if q[1] = 'new' then WriteLn('eq');
end.
