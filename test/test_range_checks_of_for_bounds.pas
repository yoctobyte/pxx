{ R+: both bounds of a for loop have to fit the counter }
{$mode objfpc}{$H+}{$R+}
uses SysUtils;
type TS = 1..10; TE = (ea, eb, ec); TSE = ea..eb; TCh = 'a'..'f';
var i, n: Integer; q: Int64; e: TE; ch: TCh; s: TS; b1: Byte; se: TSE; u: LongWord; w: Word; k: Integer; c: Integer; qw: QWord;
procedure T(n: Integer); begin c := 0; case n of 0: for s := 1 to i do Inc(c); 1: for s := i to 3 do Inc(c); 2: for b1 := 0 to i do Inc(c); 3: for b1 := i downto 0 do Inc(c); 4: for u := 0 to i do Inc(c); 5: for u := i to 0 do Inc(c); 6: for s := 5 to i - 20 do Inc(c); 7: for s := i downto 5 do Inc(c); 8: for ch := 'c' to Chr(i + 95) do Inc(c); 9: for se := ea to TE(i and 3) do Inc(c); 10: for w := q to 5 do Inc(c); 11: for i := q to 5 do Inc(c); 12: for i := 0 to q do begin Inc(c); if c > 3 then Break; end; 13: for s := i downto i - 1 do Inc(c); 14: for b1 := 250 to 250 + i do Inc(c); 15: for qw := i to 3 do begin Inc(c); if c > 3 then Break; end; 16: for s in [1, 3] do Inc(c); end; end;
const v: array[0..6] of Integer = (-1, 0, 1, 3, 11, 12, 300);
begin for k := 0 to 16 do for n := 0 to 6 do begin i := v[n]; q := Int64(i) * 100000000; s := 1; try T(k); WriteLn(k, ' ', v[n], ' ok ', c); except on x: Exception do WriteLn(k, ' ', v[n], ' ', x.ClassName, c); end; end; end.
