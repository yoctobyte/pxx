{ @Unit.Routine, @Unit.Variable }
{$mode objfpc}{$H+}
uses addressedunit, SysUtils;
type TF = function(x: Integer): Integer;
var f: TF; g: function(const s: string): Integer; p: Pointer;
begin f := TF(@addressedunit.Dbl); WriteLn(f(4)); f := @addressedunit.Dbl; WriteLn(f(5)); p := @addressedunit.V; Inc(PInteger(p)^); WriteLn(addressedunit.V); g := @SysUtils.StrToInt; WriteLn(g('12')); end.
