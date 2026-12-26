{ F()^.Field.ToString, the field a number. }
{$mode objfpc}{$H+}
uses SysUtils, TypInfo;
type TR = record M: Longint; end; PR = ^TR; TColor = (cRed, cBlue);
function G: PR; begin New(Result); Result^.M := 7; end;
var p: PR; s: string;
begin p := G; s := p^.M.ToString; WriteLn(s); WriteLn(G()^.M.ToString); s := G()^.M.ToString; WriteLn(s); s := G^.M.ToString + '!'; WriteLn(s); s := GetTypeData(TypeInfo(TColor))^.MaxValue.ToString; WriteLn(s); WriteLn(G^.M.ToString.Length); end.
