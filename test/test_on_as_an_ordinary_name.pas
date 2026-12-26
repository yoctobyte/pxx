{ A variable, a field, a method and a parameter named on, beside exception handlers. }
program on1;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils;
type TB = class private On: Boolean; class function Off(v: Boolean): Integer; end; TG = record L: Integer; class function On(x: Integer): Integer; static; end;
 EA = class(Exception) end;
class function TB.Off(v: Boolean): Integer; begin Result := Ord(not v); end; class function TG.On(x: Integer): Integer; begin Result := x + 1; end;
var on: Integer; b: TB;
procedure T(k: Integer); begin try case k of 0: raise EA.Create('a'); 1: raise EConvertError.Create('c'); 2: Abort; 3: on := on div (k - 3); end; except on E: EA do WriteLn('A', E.Message); ON SysUtils.EConvertError do begin WriteLn('conv'); end; On EAbort do; else WriteLn('other'); end; end;
begin on := 5; on := on + 1; b := TB.Create; b.On := True; WriteLn(on, b.On, TB.Off(b.On), TG.On(3)); T(0); T(1); T(2); T(3); try raise EA.Create('z'); except WriteLn('z'); end; on := 9; WriteLn(on); b.Free; end.
