{ FakeSeekForward, hash list capacity, StrToCurr with settings }
{$mode objfpc}{$H+}
uses SysUtils, Classes, contnrs;
type TOnce = class(TMemoryStream) procedure Skip(o: Int64; p: Int64); end;
procedure TOnce.Skip(o: Int64; p: Int64); begin FakeSeekForward(o, soBeginning, p); end;
var m: TOnce; b: Byte; i: Integer; h: TFPHashList; fs: TFormatSettings;
begin m := TOnce.Create; for i := 0 to 1000 do begin b := i and 255; m.Write(b, 1); end; m.Position := 0; m.Skip(700, 0); m.Read(b, 1); WriteLn(b, ' ', m.Position);
try m.Skip(5, 701); WriteLn('no'); except on e: EStreamError do WriteLn('refused'); end; m.Free;
h := TFPHashList.Create; h.Add('a', nil); Write(h.Capacity); for i := 1 to 16 do h.Add(IntToStr(i), nil); WriteLn(' ', h.Capacity); h.Free;
fs := DefaultFormatSettings; fs.DecimalSeparator := ','; WriteLn(StrToCurr('2,5', fs):0:2, ' ', CurrToStr(2.25, fs), ' ', StrToCurrDef('x', 7, fs):0:1); end.
