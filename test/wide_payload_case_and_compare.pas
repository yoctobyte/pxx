{$define PXX_WIDE_PAYLOAD}
{ Under PXX_WIDE_PAYLOAD a WideString/UnicodeString holds UTF-16, and a
  comparison with a narrow string literal -- `ws = 'abc'`, and every label
  test of `case ws of 'abc':` -- compared the two widths byte-wise and never
  matched (fpc-testsuite tcase0/12/13/28/29). The narrow side is widened
  now. fpc 3.2.2 is the oracle (it ignores the define).
  bug-a-a-case-of-string-on-a-widestring-matches-nothing-under-pxx-wide-payload }
program wide_payload_case_and_compare;
var ws, w2: widestring; us: unicodestring; s: ansistring; i: integer;
begin
  ws := 'abc'; i := 0;
  case ws of 'xyz': i := 2; 'abc': i := 1; end;
  writeln('ws case=', i);
  us := 'abc'; i := 0;
  case us of 'abc': i := 1; end;
  writeln('us case=', i);
  writeln('eq=', ws = 'abc', ' neq=', ws <> 'abd', ' lit-left=', 'abc' = ws);
  s := 'abc';
  writeln('ansi eq=', ws = s, ' ', s = ws);
  ws := 'café'; i := 0;
  case ws of 'cafe': i := 2; 'café': i := 1; end;
  writeln('nonascii case=', i);
  ws := 'kiwi'; i := 0;
  case ws of 'a'..'h': i := 1; 'i'..'m': i := 2; else i := 3; end;
  writeln('range=', i);
  writeln('gt=', ws > 'apple', ' lt=', 'zebra' < ws, ' le=', ws <= 'kiwi', ' ge=', ws >= 'kiwz');
  w2 := 'kiwi';
  writeln('wide-wide=', ws = w2);
end.
