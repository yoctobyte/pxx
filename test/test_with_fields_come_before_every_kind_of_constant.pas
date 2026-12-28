{ ...string, set, real, nil, typed constants, enumeration members }
{$mode objfpc}{$H+}
const A = 'long'; B = 2.5; C = [1, 2]; D = 'q'; E = True; F = nil; G: Integer = 4; H = High(Int64);
type TR = record a, b, c, d, e, f, g, h: Integer; end; TEn = (ea, eb); TS = record ea: Integer; eb: string; end;
var r: TR; s: TS;
begin with r do begin a := 1; b := 2; c := 3; d := 4; e := 5; f := 6; g := 7; h := 8; WriteLn(a, b, c, d, e, f, g, h, a + b * c, -b, Abs(a), a in [c, d]); if e > f then WriteLn('x'); Inc(b, a); case a of 1: WriteLn('one', b); end; end; with s do begin ea := 3; eb := 'kk'; WriteLn(ea, eb, Length(eb), eb[1]); end; WriteLn(A, B: 0: 1, 1 in C, D, E, F = nil, G, H, r.a, Ord(eb)); end.
