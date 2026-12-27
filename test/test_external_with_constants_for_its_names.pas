{ library and symbol from constants }
{$mode objfpc}{$H+}
const CL = 'c'; SY = 'strlen'; Pre = 'lab';
function MyLen(s: PChar): NativeInt; cdecl; external CL name SY;
function labs(x: NativeInt): NativeInt; cdecl; external CL;
function Ab(x: NativeInt): NativeInt; cdecl; external CL name Pre + 's';
begin WriteLn(MyLen('hallo'), labs(-3), Ab(-4)); end.
