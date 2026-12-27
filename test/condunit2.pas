unit condunit2;
{$mode objfpc}
interface
procedure Shown;
implementation
type HidT = (h1, h2);
const HidC = 5;
var HidVar: Integer;
procedure Hidden; begin end;
procedure Shown; begin Hidden; HidVar := HidC; end;
end.
