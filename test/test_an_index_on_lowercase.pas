program test_an_index_on_lowercase;
var s: ansistring; c: char; w: string[10];
begin s := 'ABcdEF'; w := 'XYz'; c := UpCase(s[3]); writeln(c, lowercase(s)[2], upcase(s)[4], lowercase(w)[2], lowercase(s + 'Q')[7]);
  case lowercase(s)[1] of 'a': writeln('a'); else writeln('?'); end;
  if lowercase(s)[6] = 'f' then writeln('f'); writeln(length(lowercase(s)), ' ', ord(lowercase(s)[3]) + 1); end.
