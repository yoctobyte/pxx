{ What R+ must refuse: string index, element and pointee of a subrange, Succ and Pred. }
{$mode objfpc}{$H+}{$R+}
uses SysUtils;
type TSmall = 1..10; TD = (a, b, c);
var p: ^TSmall; s: string; d: TD; x: array[0..2] of TSmall; k: Integer; st: string[5];
procedure Try1(n: Integer);
begin
  try
    case n of 1: p^ := k; 2: s[k] := 'x'; 3: d := Succ(d); 4: x[1] := k; 5: st[k] := 'y'; 6: WriteLn(s[k]); 7: d := Pred(d); end;
    Write(n, '+ ');
  except on E: ERangeError do Write(n, '- '); end;
end;
var n: Integer;
begin
  New(p); p^ := 3; s := 'abc'; d := c; k := 11; for n := 1 to 6 do Try1(n); d := a; Try1(7); WriteLn;
  d := a; k := 2; for n := 1 to 5 do Try1(n); Try1(7); WriteLn(p^, s, Ord(d), x[1], st[2]); Dispose(p);
end.
