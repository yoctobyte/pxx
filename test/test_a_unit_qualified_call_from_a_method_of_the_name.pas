{ Unit.Say inside TA.Say }
{$mode objfpc}{$H+}
uses SysUtils, sameroutinename;
type TA = class procedure Say(x: Integer); function Trim(const s: string): string; end;
procedure TA.Say(x: Integer); begin sameroutinename.Say(x, 'q'); if x > 0 then Say(x - 1); end;
function TA.Trim(const s: string): string; begin Result := '<' + SysUtils.Trim(s) + '>'; end;
var a: TA;
begin a := TA.Create; a.Say(1); WriteLn(a.Trim('  x ')); end.
