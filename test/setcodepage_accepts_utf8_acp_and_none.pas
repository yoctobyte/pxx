{ SetCodePage / StringCodePage, narrowed (owner 2026-12-10): CP_UTF8, CP_ACP and
  CP_NONE are accepted and leave the bytes alone; StringCodePage is CP_UTF8.
  Output is fpc 3.2.2's. feature-p-setcodepage-and-stringcodepage }
{$mode objfpc}{$H+}
program setcodepage_accepts_utf8_acp_and_none;
uses sysutils;
var s: string; r: RawByteString;
begin
  s := 'abc';
  r := 'xy'; SetCodePage(r, CP_UTF8, True);
  writeln(StringCodePage(r), ' ', r);
  SetCodePage(RawByteString(s), CP_ACP, True);
  writeln(StringCodePage(s) = DefaultSystemCodePage, ' ', s);
  SetCodePage(r, CP_NONE, False);
  writeln(r);
end.
