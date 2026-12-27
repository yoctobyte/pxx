unit nameorder2; {$mode objfpc}
interface
var V: Integer = 2; const Zed = 2; S = 'u2'; type TC = (cX, cY, cB); TD = array[1..2] of Byte; TR = record a: array[1..2] of Byte; end; TK = class class function Who: string; end;
function Nm: string; procedure Ov(i: Integer); overload; 
implementation
function Nm: string; begin Result := 'u2'; end; procedure Ov(i: Integer); begin WriteLn('ov 2'); end; class function TK.Who: string; begin Result := 'k2'; end;
end.
