unit nameorder1; {$mode objfpc}
interface uses nameorder2;
var V: Integer = 1; const Zed = 1; S = 'u1'; type TC = (cX, cB); TD = array[1..1] of Byte; TR = record a: array[1..1] of Byte; end; TK = class class function Who: string; end;
function Nm: string; procedure Ov(i: Integer); overload; 
implementation
function Nm: string; begin Result := 'u1'; end; procedure Ov(i: Integer); begin WriteLn('ov 1'); end; class function TK.Who: string; begin Result := 'k1'; end;
end.
