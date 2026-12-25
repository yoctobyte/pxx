{ Insert, Delete, Trim, Now of the operand. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Math;
type
  TBase = class FV: Integer; function Abs(x: Integer): Integer; function Max(a, b: Integer): Integer; procedure Beep; virtual; procedure Sleep(ms: Integer); property Time: Integer read FV write FV; function Trim(const s: string): string; function UpperCase(const s: string): string; class function Now: string; end;
  TRec = record Date, Pi: Integer; Trim: string; end;
function TBase.Abs(x: Integer): Integer; begin Result := 1000 + x; end; function TBase.Max(a, b: Integer): Integer; begin Result := 7; end; procedure TBase.Beep; begin WriteLn('beep'); end; procedure TBase.Sleep(ms: Integer); begin WriteLn('sleep ', ms); end; function TBase.Trim(const s: string): string; begin Result := '<' + s + '>'; end; function TBase.UpperCase(const s: string): string; begin Result := 'up' + s; end; class function TBase.Now: string; begin Result := 'now'; end;
var b: TBase; r: TRec; l: TStringList; i: Integer; pr: ^TRec;
procedure Go; begin with b do begin Time := 5; WriteLn(Time, Max(1, 2), Trim(' x '), UpperCase('q'), Now); Beep; Sleep(2); WriteLn(SysUtils.Trim(' x ')); end; end;
begin b := TBase.Create; Go; with r do begin Date := 1; Pi := 2; Trim := 'ok'; WriteLn(Date, Pi, Trim); end; pr := @r; with pr^ do Inc(Date, 4); WriteLn(r.Date);
 l := TStringList.Create; with l do begin Add('b'); Insert(0, 'a'); Add('c'); Delete(1); Sort; WriteLn(Count, IndexOf('c'), CommaText); for i := 0 to Count - 1 do Write(Strings[i]); Exchange(0, 1); WriteLn(Text); Clear; end; WriteLn(l.Count); l.Free; end.
