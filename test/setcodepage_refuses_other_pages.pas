{ SetCodePage refuses a code page this RTL cannot represent, naming it,
  instead of reporting a page the string does not carry (owner 2026-12-10).
  No uses clause: SetCodePage is a system-unit name.
  feature-p-setcodepage-and-stringcodepage }
program setcodepage_refuses_other_pages;
var r: RawByteString;
begin
  r := 'q'; SetCodePage(r, 65001, False); writeln(StringCodePage(r), ' ', r);
  SetCodePage(r, 1252, False);
  writeln('not reached');
end.
