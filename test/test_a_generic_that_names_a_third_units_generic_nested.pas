{ nested }
{$mode objfpc}{$H+}
uses thirdunituser2;
type TI = specialize TS<Integer>;
var s: TI;
begin s := TI.Create; s.Push(3); s.Push(4); WriteLn(s.Size); s.Free; end.
