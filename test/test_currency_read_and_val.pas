program test_currency_read_and_val;
{$mode objfpc}
var e: Currency;
begin
  e := 1.00005; writeln(e:0:4); e := 1.00015; writeln(e:0:4); e := 1.00025; writeln(e:0:4); e := 1.00035; writeln(e:0:4); e := 12345.67895; writeln(e:0:4); e := 0.99995; writeln(e:0:4); e := 1234567.00045; writeln(e:0:4); e := 1e3; writeln(e:0:4); e := 1.5e-4; writeln(e:0:4); e := 1.000050001; writeln(e:0:4); e := 1.00004999; writeln(e:0:4); e := -1.00015; writeln(e:0:4); e := 922337203685477.5807; writeln(e:0:4); e := -922337203685477.5807; writeln(e:0:4); e := 123456789012345.67895; writeln(e:0:4);
end.
