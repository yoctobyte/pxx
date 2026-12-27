{ unit A uses B uses C }
{$mode objfpc}{$H+}
uses thirdunituser;
type TI = specialize TS<Integer>;
var s: TI;
begin s := TI.Create; s.Push(3); s.Push(4); WriteLn(s.Size); s.Free; end.
