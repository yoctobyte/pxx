{$define PXX_WIDE_PAYLOAD}
{ Indexing a PWideChar cast of a WideString directly, `PWideChar(w)[i]`,
  steps one UTF-16 unit, not one byte. Output is fpc 3.2.2's.
  bug-p-pwidechar-of-a-non-string-is-refused-without-the-wide-payload-define }
program pwidechar_index_steps_two_bytes;
var w: WideString;
begin
  w := 'hij';
  writeln(Ord(PWideChar(w)[0]), ' ', Ord(PWideChar(w)[1]), ' ', Ord(PWideChar(w)[2]));
end.
