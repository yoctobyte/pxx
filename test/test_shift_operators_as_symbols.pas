{ << and >> }
{$mode objfpc}{$H+}
var a, b: Integer; c: Int64;
const K = 1 << 4; L = 256 >> 2;
begin a := 5; b := 2; WriteLn(a << b, ' ', 40 >> b, ' ', 1 << 3 + 1, ' ', K, L, ' ', (a << 1) or 1); c := 1; WriteLn(c << 40 >> 38); if a<b then WriteLn('lt'); if a >b then WriteLn('gt'); end.
