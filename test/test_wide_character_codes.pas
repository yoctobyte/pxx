{$mode objfpc}{$H+}
program test_wide_character_codes;
const K = #1234; T: WideChar = #8364;
var w: WideChar; i: Integer;
procedure P(x: WideChar); begin WriteLn(Ord(x)); end;
begin
  w := #1234; WriteLn(Ord(w)); w := K; WriteLn(Ord(w), ' ', Ord(T)); w := #$20AC; WriteLn(Ord(w));
  WriteLn(w = #$20AC, ' ', w > #1234, ' ', Ord(#1234));
  P(#1234); P(#8364); P(K); P(#65);
  for i := 1 to 3 do
  begin
    if i = 1 then w := #1234 else if i = 2 then w := 'x' else w := #8365;
    case w of #1234: WriteLn('a'); 'x': WriteLn('x'); #8364..#8366: WriteLn('r'); end;
  end;
end.
