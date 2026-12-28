{ bufstream, streamex, nullstream }
{$mode objfpc}{$H+}
uses Classes, SysUtils, bufstream, streamex, nullstream;
var ms: TMemoryStream; wb: TWriteBufStream; rb: TReadBufStream; i, n: Integer; s, t: string; b: array[0..99] of Byte; sr: TStreamReader; st: TStringReader; ns: TNullStream; w: TWindowedStream;
procedure Try1(k: Integer);
begin
  try
    case k of
      1: rb.Seek(-5, soCurrent); 2: wb.Seek(1, soBeginning); 3: rb.Write(b, 1); 4: wb.Read(b, 1); 5: rb.Seek(0, soEnd); 6: ns.Seek(-1, soBeginning); 7: rb.Capacity := 2; 8: w.WriteBuffer(b, 50); 9: ns.ReadBuffer(b, 100); 10: ns.Seek(100, soBeginning);
    end; WriteLn(k, ' ok');
  except on e: Exception do WriteLn(k, ' ', e.ClassName, ': ', e.Message); end;
end;
begin
  ms := TMemoryStream.Create; wb := TWriteBufStream.Create(ms, 8); for i := 1 to 5 do begin s := 'ab' + IntToStr(i); wb.Write(s[1], 3); Write(ms.Size, '/', wb.BufferPos, '/', wb.Position, ' '); end; WriteLn(wb.Capacity, ' ', wb.Size); Try1(2); Try1(4); wb.Free; WriteLn(ms.Size);
  ms.Position := 0; rb := TReadBufStream.Create(ms, 4); SetLength(t, 3); while rb.Read(t[1], 3) = 3 do Write(t, ':', rb.Position, ':', ms.Position, ':', rb.BufferSize, ' '); WriteLn; Try1(3); Try1(1); Try1(5); Try1(7); WriteLn(rb.Position, ' ', rb.Size); rb.Free; ms.Position := 0; rb := TReadBufStream.Create(ms); WriteLn(rb.Capacity); rb.Seek(4, soCurrent); rb.Read(t[1], 3); WriteLn(t); rb.Seek(9, soBeginning); rb.Read(t[1], 3); WriteLn(t); rb.SourceOwner := False; rb.Free;
  st := TStringReader.Create('one'#10'two'#13#10#13#10'four'#13'five'); while not st.Eof do begin st.ReadLine(s); WriteLn('[', s, ']'); end; st.Reset; WriteLn(st.ReadLine); st.Free; st := TStringReader.Create(''); WriteLn(st.Eof); st.Free; st := TStringReader.Create('a'#10); st.ReadLine(s); WriteLn(st.Eof); st.Free;
  ms.Clear; s := StringOfChar('x', 300) + #10 + StringOfChar('y', 200) + #13#10 + 'z'; ms.WriteBuffer(s[1], Length(s)); ms.Position := 0; sr := TStreamReader.Create(ms, 128, False); while not sr.Eof do begin sr.ReadLine(s); WriteLn(Length(s), s[1]); end; WriteLn(sr.BaseStream = ms, sr.OwnsStream); sr.Free;
  ns := TNullStream.Create; ns.Write(b, 60); WriteLn(ns.Size, ' ', ns.Position); ns.Position := 10; WriteLn(ns.Read(b, 100), ' ', ns.Position); ns.Size := 30; WriteLn(ns.Position, ' ', ns.Size); Try1(6); Try1(9); Try1(10); WriteLn(ns.Position, ' ', ns.Size); ns.Free;
  ms.Clear; for i := 0 to 99 do b[i] := i; ms.WriteBuffer(b, 100); ms.Position := 20; w := TWindowedStream.Create(ms, 30, 5); WriteLn(w.Position, ' ', w.Size); n := w.Read(b, 10); WriteLn(n, ' ', b[0], ' ', b[9], ' ', w.Position, ' ', ms.Position); WriteLn(w.Read(b, 90), ' ', w.Position); w.SourceOwner := False; w.Free;
  ms.Clear; ms.WriteWordLE($1234); ms.WriteDWordBE($12345678); ms.WriteQWordLE(QWord($1122334455667788)); ms.WriteDouble(1.5); ms.WriteSingle(2.5); ms.WriteWordBE($ABCD); ms.WriteDWordLE(77); ms.WriteQWordBE(99); ms.Position := 0; for i := 1 to 8 do Write(ms.ReadByte, ' '); WriteLn; ms.Position := 0; WriteLn(ms.ReadWordLE, ' ', ms.ReadDWordBE, ' ', ms.ReadQWordLE, ' ', ms.ReadDouble:0:2, ' ', ms.ReadSingle:0:2, ' ', ms.ReadWordBE, ' ', ms.ReadDWordLE, ' ', ms.ReadQWordBE);
end.
