program test_currency_open_arrays_and_exponents;
var d: Double; a: Currency;
begin d := 1.00010001; writeln(d:0:9); a := 1.0001; writeln(a:0:4); writeln(d:0:9); writeln(d = 1.0001); if a = d then writeln('same') else writeln('differ'); d := a; writeln(d:0:12); end.
