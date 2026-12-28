{ the units are there; Malloc of cmem }
{$mode objfpc}{$H+}
uses heaptrc, cmem, lineinfo, SysUtils;
type TFoo = class X: Integer; end;
var f: TFoo; p: PInteger; s: string;
begin
  HaltOnNotReleased := False; PrintLeakedBlock := False;
  f := TFoo.Create; f.X := 3; f.Free;
  p := Malloc(8); p^ := 5; p := ReAlloc(p, 100); WriteLn(p^); cmem.Free(p);
  p := CAlloc(4, 2); WriteLn(p^); cmem.Free(p);
  s := IntToStr(7); WriteLn(s);
end.
