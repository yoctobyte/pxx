{ TEncoding: bytes, preambles, conversion, code points outside the BMP. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
procedure Hx(const b: TBytes); var i: Integer; begin for i := 0 to High(b) do Write(IntToHex(b[i], 2)); Write(' '); end;
var b: TBytes; e: TEncoding; s: string;
begin
  Hx(TEncoding.UTF8.GetAnsiBytes('abc')); Hx(TEncoding.Unicode.GetAnsiBytes('Az1')); Hx(TEncoding.BigEndianUnicode.GetAnsiBytes('Az1')); Hx(TEncoding.ASCII.GetAnsiBytes('q!')); WriteLn;
  b := TEncoding.Unicode.GetAnsiBytes('hello'); s := TEncoding.Unicode.GetAnsiString(b); WriteLn(s, Length(b)); s := TEncoding.UTF8.GetAnsiString(BytesOf('xyz')); WriteLn(s);
  Hx(TEncoding.UTF8.GetPreamble); Hx(TEncoding.Unicode.GetPreamble); Hx(TEncoding.BigEndianUnicode.GetPreamble); WriteLn(Length(TEncoding.ASCII.GetPreamble));
  WriteLn(TEncoding.UTF8.CodePage, ' ', TEncoding.Unicode.CodePage, ' ', TEncoding.BigEndianUnicode.CodePage, ' ', TEncoding.ASCII.CodePage, ' ', TEncoding.ASCII.IsSingleByte, TEncoding.UTF8.IsSingleByte, ' ', TEncoding.UTF8 = TEncoding.UTF8, TEncoding.IsStandardEncoding(TEncoding.Unicode));
  b := TEncoding.Convert(TEncoding.UTF8, TEncoding.Unicode, BytesOf('ok')); Hx(b); b := TEncoding.Convert(TEncoding.Unicode, TEncoding.ASCII, b); Hx(b); WriteLn;
  e := nil; b := TEncoding.UTF8.GetPreamble; SetLength(b, 5); WriteLn(TEncoding.GetBufferEncoding(b, e), e = TEncoding.UTF8); e := nil; b := BytesOf('zz'); WriteLn(TEncoding.GetBufferEncoding(b, e), e = TEncoding.Default); WriteLn(TEncoding.UTF8.GetCharCount(BytesOf('abcd')), TEncoding.Unicode.GetMaxByteCount(4) >= 8);
  e := TEncoding.GetEncoding(65001); WriteLn(e.CodePage, TEncoding.IsStandardEncoding(e)); e.Free;
  b := TEncoding.Unicode.GetBytes(UTF8Decode(#$C3#$A9#$E2#$82#$AC#$F0#$9F#$98#$80)); Hx(b); WriteLn(UTF8Encode(TEncoding.Unicode.GetString(b)) = #$C3#$A9#$E2#$82#$AC#$F0#$9F#$98#$80, TEncoding.Unicode.GetCharCount(b)); WriteLn(TEncoding.ASCII.GetString(BytesOf('a')), TEncoding.UTF8.GetString(BytesOf('hello'), 1, 3));
end.
