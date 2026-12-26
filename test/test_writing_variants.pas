{ WriteLn of Variants, with a width too. }
{$mode objfpc}{$H+}
uses Variants, SysUtils;
var v: Variant; a: array[0..1] of Variant; s: string;
begin v := 20.0; WriteLn(v); WriteLn(v:8, '|'); WriteLn(v:0, '|', v:5, 'x'); v := 2.5; WriteLn(v, '|', v); v := 1e20; WriteLn(v); v := True; WriteLn(v); WriteLn(v:6); v := -0.125; WriteLn(string(v), ' ', v); v := 7; WriteLn(v, v:3); v := 1/3; WriteLn(v); v := 'txt'; WriteLn(v, v:5); v := 'c'; Write(v); WriteLn; a[1] := 1.0; WriteLn(a[1]); a[0] := 3; WriteLn(a[0] * a[1], ' ', a[0] / 2); v := Int64(1) shl 40; WriteLn(v); v := QWord(18446744073709551615); WriteLn(v); v := 1e-5; WriteLn(v); WriteLn(Output, a[0], ' ', a[1], a[1]:6); end.
