program test_a_bare_raise_beside_inner_handlers; {$mode objfpc}
uses SysUtils;
procedure p(k: Integer);
begin
  try raise Exception.create('a');
  except on e: Exception do
  begin
    try
      try raise Exception.create('b'); except writeln('in'); if k = 1 then raise; end;
      writeln('after');
    except on x: Exception do writeln('x', x.message); end;
    if k < 3 then raise;
  end; end;
end;
var i: Integer;
begin for i := 1 to 3 do try p(i); writeln('none'); except on e: Exception do writeln(e.message); end; end.
