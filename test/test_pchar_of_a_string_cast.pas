program test_pchar_of_a_string_cast; {$mode objfpc}{$H+} type S7 = string[7]; var c: Char; s: string; p: PChar; ss: S7; i: Integer;
function f7(const q: string): S7; begin result := q; end;
begin c := 'q'; s := string(PChar(string(c))); writeln(s, length(s)); writeln(PChar(string(c))); p := PChar(string(c) + 'x'); writeln(p); ss := 'short'; s := string(PChar(string(ss))); writeln(s, '|'); writeln(string(PChar(string(f7('abc')))) + '|');
  s := string(c) + string(ss) + c; writeln(s, pos('q', string(c)), length(string(c))); writeln(string(c)[1], string(ss)[2]); for i := 1 to 3 do begin c := chr(64 + i); ss := ss + c; s := s + string(c) + string(ss); end; writeln(s); writeln(upcase(string(c) + string(ss)), string(c) = 'C', string(ss) < 'shp'); end.
