{ Initialize and Finalize with a count on strings, records and variants. }
{$mode objfpc}{$H+}
uses {$ifndef PXX}cwstring,{$endif} SysUtils, Variants;
type PS = ^TS; TS = array[0..99] of string; PV = ^TV; TV = array[0..99] of Variant; PI = ^Integer;
var s: PS; v: PV; p: PI; i, n: Integer; t: string; w: Variant;
begin
  n := 5; GetMem(s, n * SizeOf(string)); FillChar(s^, n * SizeOf(string), 255); Initialize(s^[0], n); for i := 0 to n - 1 do s^[i] := 'str' + IntToStr(i); t := s^[2]; WriteLn(s^[4], Length(s^[3])); Finalize(s^[1], n - 2); WriteLn('[', s^[0], s^[1], s^[3], s^[4], '] ', t); Finalize(s^[0]); FreeMem(s);
  GetMem(v, n * SizeOf(Variant)); FillChar(v^, n * SizeOf(Variant), 255); Initialize(v^[0], n); for i := 0 to n - 1 do v^[i] := 'v' + IntToStr(i); w := v^[3]; WriteLn(v^[4]); Finalize(v^[0], n); WriteLn(w); FreeMem(v);
  GetMem(p, 40); p^ := 7; Initialize(p^, 10); Finalize(p^, 10); WriteLn(p^); FreeMem(p);
end.
