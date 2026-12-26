{ A Double in a Variant as a string: 20, 1E20, 0.00001. }
{$mode objfpc}{$H+}
uses Variants, SysUtils;
const A: array[0..8] of Double = (20.0, 2.5, 1e20, 1e-5, 0.333333333333333, -0.125, 1e15, 123456789.0, 1e14); var i: Integer; v: Variant; s: string; d: Double;
begin for i := 0 to 8 do begin d := A[i]; v := d; s := v; WriteLn(s, ' ', VarToStr(v), ' ', string(v), ' ', FloatToStr(d)); end; end.
