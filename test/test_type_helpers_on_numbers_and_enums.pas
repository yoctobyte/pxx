{$mode objfpc}{$H+}{$modeswitch typehelpers}{$ifndef FPC}{$endif}
uses SysUtils;
type
  TIH = type helper for Integer
  const Max = 99;
  class function Parse(const s: string): Integer; static;
  function Twice: Integer; overload; inline;
  function Twice(k: Integer): Integer; overload;
  procedure Bump(n: Integer);
  end;
  TBH = type helper for Boolean function Txt: string; end;
  TDH = type helper for Double function Half: Double; end;
  TEn = (ea, eb); TEH = type helper for TEn function Nm: string; end;
class function TIH.Parse(const s: string): Integer; begin Result := Length(s); end;
function TIH.Twice: Integer; begin Result := Self * 2; end;
function TIH.Twice(k: Integer): Integer; begin Result := Self * 2 * k; end;
procedure TIH.Bump(n: Integer); begin Self := Self + n; end;
function TBH.Txt: string; begin if Self then Result := 'yes' else Result := 'no'; end;
function TDH.Half: Double; begin Result := Self / 2; end;
function TEH.Nm: string; begin WriteStr(Result, Self); end;
type TR = record v: Integer; end;
function F: Integer; begin F := 21; end;
var i: Integer; a: array[0..2] of Integer; r: TR; e: TEn; d: Double; p: ^Integer;
begin
  i := 4; WriteLn(i.Twice, ' ', i.Twice(3), ' ', Integer.Parse('abc'), ' ', Integer.Max); i.Bump(5); WriteLn(i); a[1] := 7; WriteLn(a[1].Twice); a[1].Bump(1); WriteLn(a[1]); r.v := 8; r.v.Bump(1); WriteLn(r.v.Twice, F.Twice, ' ', ' ', ' ', Integer(i).Twice); WriteLn(True.Txt); d := 5; WriteLn(d.Half:0:2); e := eb; WriteLn(e.Nm, ' ', ea.Nm); p := @i; WriteLn(p^.Twice); with r do WriteLn(v.Twice); WriteLn(True.Txt);
end.
