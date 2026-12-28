{ csvdocument and csvreadwrite }
{$mode objfpc}{$H+}
uses Classes, SysUtils, csvdocument, csvreadwrite;
var i: Integer; d: TCSVDocument; b: TCSVBuilder;
function V(const s: string): string; begin Result := StringReplace(StringReplace(StringReplace(s, #13, '\r', [rfReplaceAll]), #10, '\n', [rfReplaceAll]), #9, '\t', [rfReplaceAll]); end;
procedure P(const s: string; m: Integer = 0; dl: Char = ',');
var c: TCSVParser; n: Integer;
begin
  c := TCSVParser.Create; c.Delimiter := dl; c.IgnoreOuterWhitespace := m and 1 <> 0; c.QuoteOuterWhitespace := m and 2 <> 0; c.EqualColCountPerRow := m and 4 <> 0;
  c.DetectBOM := m and 8 <> 0;
  c.SetSource(s); Write('<', V(s), '> '); n := 0;
  while c.ParseNextCell and (n < 50) do begin Write(c.CurrentRow, ':', c.CurrentCol, '[', V(c.CurrentCellText), '] '); Inc(n); end;
  WriteLn(' max ', c.MaxColCount, ' row ', c.CurrentRow, ' col ', c.CurrentCol, ' bom ', Ord(c.BOM)); c.Free;
end;
procedure Show(const t: string); var r, c: Integer; begin Write(t, ' rows ', d.RowCount, ' max ', d.MaxColCount, ': '); for r := 0 to d.RowCount - 1 do begin Write('(', d.ColCount[r], ')'); for c := 0 to d.ColCount[r] - 1 do Write(V(d[c, r]), '|'); end; WriteLn; end;
begin
  P(''); P('a'); P('a,b'); P('a,'); P(','); P(#10); P('a'#10); P('a'#13#10'b'); P('a'#13'b'); P('a'#10#10'b'); P('"a,b",c'); P('"a""b"'); P('"a'#13#10'b"'#10'c'); P('"abc'); P('a"b"c'); P('"a"b,c'); P(' a , b '); P(' "a" , b'); P('""'); P('"",""'); P('a,b'#10'c', 4); P('a'#10'b,c', 4); P('a;b,c', 0, ';'); P('a'#9'b', 0, #9); P(#$EF#$BB#$BF'a,b', 8); P(#$EF#$BB#$BF'a,b'); P('a,b,'#10); P('"a" '#10'b'); P('x,"y'#10'z",w'#10); P(' ', 1); P(' , ', 1); P('a'#0'b');
  for i := 0 to 7 do begin
    b := TCSVBuilder.Create; b.IgnoreOuterWhitespace := i and 1 <> 0; b.QuoteOuterWhitespace := i and 2 <> 0; if i and 4 <> 0 then begin b.Delimiter := ';'; b.QuoteChar := ''''; b.LineEnding := #13#10; end;
    b.AppendCell('a'); b.AppendCell('b c'); b.AppendCell(' d'); b.AppendCell('e,f;g'); b.AppendCell('h"i''j'); b.AppendCell(''); b.AppendCell('k'#10'l'); b.AppendCell('m'#13); b.AppendRow; b.AppendRow; b.AppendCell('z'); b.AppendCell(#9'q'); WriteLn(V(b.DefaultOutputAsString)); b.Free;
  end;
  d := TCSVDocument.Create; Show('new'); d.CSVText := 'a,b,c'#10'1,2'#10#10'x'; Show('text'); WriteLn(V(d.CSVText));
  d[4, 1] := 'E'; Show('set'); d[1, 6] := 'far'; Show('far'); WriteLn('[', d[9, 9], ']', d.ColCount[9], d.HasRow(3), d.HasRow(-1), d.HasCell(2, 0), d.HasCell(3, 0), d.HasCell(0, 77));
  d.AddRow('ar'); d.AddRow; d.AddCell(0, 'ac'); d.AddCell(20, 'q'); Show('add'); d.InsertRow(1, 'ir'); d.InsertRow(2); d.InsertCell(1, 0, 'ic'); d.InsertCell(1, 1, 'jc'); Show('ins'); d.RemoveRow(3); d.RemoveRow(99); d.RemoveCell(0, 0); d.RemoveCell(9, 0); Show('rem');
  WriteLn(d.IndexOfCol('b', 0), d.IndexOfCol('nn', 0), d.IndexOfRow('ar', 0), d.IndexOfRow('nn', 0), d.IndexOfCol('b', 55));
  d.CloneRow(0, 2); Show('clone'); d.ExchangeRows(0, 1); Show('exch'); d.RemoveTrailingEmptyCells; Show('trail'); d.CSVText := '"a'#13#10'b","c'#10'd"'; d.LineEnding := '~'; d.UnifyEmbeddedLineEndings; Show('unify'); WriteLn(V(d.CSVText)); d.EqualColCountPerRow := True; d.CSVText := 'a'#10'b,c,d'#10'e,f'; Show('equal'); WriteLn(V(d.CSVText));
  d.SaveToFile('test_csv_tmp.csv'); d.Clear; Show('clear'); d.LoadFromFile('test_csv_tmp.csv'); Show('load'); DeleteFile('test_csv_tmp.csv');
  WriteLn(V(ChangeLineEndings('a'#13#10'b'#10'c'#13'd', '|')));
end.
