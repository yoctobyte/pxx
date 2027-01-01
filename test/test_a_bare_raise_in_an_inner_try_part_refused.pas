program test_a_bare_raise_in_an_inner_try_part_refused; {$mode objfpc}
uses SysUtils;
begin
  try raise Exception.create('a');
  except on e: Exception do
    try raise; except on x: Exception do writeln(x.message); end;
  end;
  writeln('end');
end.
