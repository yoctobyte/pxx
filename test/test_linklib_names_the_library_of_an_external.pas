{ two libraries, one by symbol }
{$mode objfpc}{$H+}
{$linklib c}
{$linklib m}
function labs(x: NativeInt): NativeInt; cdecl; external;
function cbrt(x: Double): Double; cdecl; external;
function mylen(s: PChar): NativeInt; cdecl; external name 'strlen';
begin WriteLn(labs(-3), ' ', cbrt(27):0:2, ' ', mylen('abcd')); end.
