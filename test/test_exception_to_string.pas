{ EFoo: message. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type EMy = class(Exception) end; EOwn = class(Exception) function ToString: string; override; end;
function EOwn.ToString: string; begin Result := '{' + inherited ToString + '}'; end;
var o: TObject; e: Exception;
begin try raise EMy.CreateFmt('a%d', [1]); except on x: Exception do WriteLn(x.ToString); end;
try StrToInt('q'); except on x: EConvertError do WriteLn(x.ToString); end;
o := EOwn.Create('m'); WriteLn(o.ToString); o.Free; o := TObject.Create; WriteLn(o.ToString); o.Free; e := Exception.Create(''); WriteLn(e.ToString, '|'); e.Free; end.
