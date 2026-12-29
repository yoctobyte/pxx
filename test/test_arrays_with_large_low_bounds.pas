program test_arrays_with_large_low_bounds; {$mode objfpc}
{ low bounds past every immediate field, the element's neighbours checked too }
type TBig = record x: array[0..2499] of LongInt; t: LongInt; end;
var pre: array[0..3] of Byte; a: array[-4000..10] of Byte; post: array[0..3] of Byte;
    b: array[-600..10] of LongInt; c: array[60000..70010] of Byte; d: array[2000..2100] of Word; e: array[-70000..70000] of Word; f: array[5000..5003] of Double;
    s: array[3000..3003] of string; r: array[0..2] of TBig; i, k: LongInt; m: array[3000..3002, -2500..-2498] of Integer;
procedure loc; var l: array[4100..4110] of Byte; j: Integer; begin for j := 4100 to 4110 do l[j] := j - 4100; j := 4105; WriteLn(l[4100], l[j], l[4110]); end;
procedure par(var p: array of Byte; const q: array of LongInt); begin p[0] := 9; WriteLn(p[0], ' ', High(p), ' ', q[2]); end;
function sum: LongInt; var j: LongInt; begin Result := 0; for j := Low(a) to High(a) do Result := Result + a[j]; for j := 0 to 3 do Result := Result * 3 + pre[j] + post[j]; end;
begin
  for i := 0 to 3 do begin pre[i] := 1; post[i] := 2; end; i := -4000; a[i] := 5; a[-4000 + 1] := 6; a[10] := 7; WriteLn(a[-4000], a[i + 1], a[i + 4010]); WriteLn(sum, ' ', PtrUInt(@a[i]) = PtrUInt(@a), ' ', PtrUInt(@a[10]) - PtrUInt(@a));
  i := -600; b[i] := 100000; b[10] := 3; WriteLn(b[-600], ' ', b[i + 610], ' ', PtrUInt(@b[i + 610]) - PtrUInt(@b)); i := 60000; c[i] := 8; c[70010] := 9; WriteLn(c[60000], c[i + 10010], ' ', PtrUInt(@c[i]) = PtrUInt(@c)); i := 2100; d[i] := 40000; WriteLn(d[2100], ' ', PtrUInt(@d[i]) - PtrUInt(@d));
  e[-70000] := 3; e[70000] := 9; i := -70000; WriteLn(e[i], e[i + 140000]); i := 5003; f[i] := 2.5; WriteLn(f[5003]:0:2); i := 3000; s[i] := 'ab'; s[i + 3] := s[i] + 'c'; WriteLn(s[3000], s[3003]);
  for i := 0 to 2 do begin r[i].t := i + 1; r[i].x[2499] := 10 * i; end; i := 1; Inc(r[i].t, 5); WriteLn(r[0].t, r[1].t, r[2].t, r[i + 1].x[2499]); for i := 3000 to 3002 do for k := -2500 to -2498 do m[i, k] := (i - 3000) * 3 + k + 2500; WriteLn(m[3000, -2500], m[3001, -2499], m[3002, -2498]); loc; par(a, b); WriteLn(a[-4000]);
end.
