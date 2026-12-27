{ in a routine }
{$mode objfpc}
uses Classes, SysUtils;
procedure Go;
type TList = array[0..1] of Integer; TStream = Integer; TComponent = record x, y: Byte; end;
var l: TList; s: TStream; c: TComponent;
begin l[1] := 3; s := 4; c.y := 5; WriteLn(l[1], s, c.y, SizeOf(TList), SizeOf(c), TStream('a')); end;
begin Go; end.
