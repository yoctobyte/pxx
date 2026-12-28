{ constants of a generic of another unit, beside those of the user }
{$mode objfpc}{$H+}
uses ugenconsts, ugenconstsuser;
type
  TBX = specialize TVec<Integer>;
var n: TBX;
begin
  n := TBX.Create; n.Add(4); WriteLn(n.Back);
  Go; WriteLn(n.Back);
end.
