{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, StrUtils, DateUtils;
type
  TStateFn = function(c: Char): Integer of object;
  TCsv = class
  private FRows: array of TArray<string>; FState: TStateFn; FCur: string; FRow: TArray<string>;
    function Plain(c: Char): Integer; function Quoted(c: Char): Integer; procedure EndField; procedure EndRow;
    function GetCell(r, c: Integer): string; function GetRowCount: Integer;
  public procedure Parse(const s: string); property Cells[r, c: Integer]: string read GetCell; default; property RowCount: Integer read GetRowCount; function Row(i: Integer): TArray<string>;
  end;
function TCsv.Plain(c: Char): Integer; begin Result := 0; case c of '"': FState := Quoted; ',': EndField; #10: EndRow; #13: ; else FCur := FCur + c; Result := 1; end; end;
function TCsv.Quoted(c: Char): Integer; begin Result := 0; if c = '"' then FState := Plain else begin FCur := FCur + c; Result := 1; end; end;
procedure TCsv.EndField; begin SetLength(FRow, Length(FRow) + 1); FRow[High(FRow)] := FCur; FCur := ''; end;
procedure TCsv.EndRow; begin EndField; SetLength(FRows, Length(FRows) + 1); FRows[High(FRows)] := FRow; FRow := nil; end;
function TCsv.GetCell(r, c: Integer): string; begin if c < Length(FRows[r]) then Result := FRows[r, c] else Result := '-'; end;
function TCsv.GetRowCount: Integer; begin Result := Length(FRows); end;
function TCsv.Row(i: Integer): TArray<string>; begin Result := Copy(FRows[i], 0, Length(FRows[i])); end;
procedure TCsv.Parse(const s: string); var c: Char; n: Integer; begin FState := Plain; n := 0; for c in s do Inc(n, FState(c)); if FCur <> '' then EndRow; WriteLn('chars ', n); end;
var t: TCsv; i: Integer; f: string; d: TDateTime;
begin
  t := TCsv.Create; t.Parse('id,name,when'#10'1,"Doe, J",2024-02-29'#10'2,Roe'#10'3,"x""y",2023-12-31');
  for i := 0 to t.RowCount - 1 do begin for f in t.Row(i) do Write('<', f, '>'); WriteLn(' ', t[i, 2]); end;
  if TryStrToDate(t[1, 2], d, 'yyyy-mm-dd', '-') then WriteLn(FormatDateTime('dd/mm/yyyy', IncYear(d)), ' ', DayOfTheYear(d), ' ', IfThen(IsLeapYear(YearOf(d)), 'leap', 'no'));
  WriteLn(string.Join('|', t.Row(1)), ' ', Length(t.Row(2)), ' ', ReverseString(t[1, 1]), ' ', DupeString('ab', 3), ' ', AnsiIndexStr('b', ['a', 'b']));
  t.Free;
end.
