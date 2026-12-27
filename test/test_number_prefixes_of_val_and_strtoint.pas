{ x1F }
{$mode objfpc}{$H+}
uses SysUtils;
const T: array[0..27] of string = ('x2', 'X1f', '0x1F', '0X1f', '$1F', '%101', '&17', '-$F', '-x10', '+%11', ' 5', '5 ', '  $a', '', '-', '$', 'x', '0x', '--5', '+ 5', '1_0', '&8', '%2', '007', '-0', '0b1', '-0x10', '99999999999');
var i, v, c: Integer; q: Int64; b: Byte; w: QWord; r: Double;
begin for i := 0 to High(T) do begin Val(T[i], v, c); Write('[', T[i], '] ', c); if c = 0 then Write('=', v); Val(T[i], q, c); Write(' ', c); if c = 0 then Write('=', q); Val(T[i], b, c); Write(' ', c); if c = 0 then Write('=', b); Val(T[i], w, c); Write(' ', c); if c = 0 then Write('=', w);
 Write(' ', StrToIntDef(T[i], -99), ' ', StrToInt64Def(T[i], -99), ' ', TryStrToInt(T[i], v)); Val(T[i], r, c); Write(' ', c); WriteLn; end; end.
