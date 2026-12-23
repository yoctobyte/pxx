program test_an_exception_survives_one_caught_in_a_finally;
{ An exception in flight while a finally suite runs, or while a handler that
  ends in `raise;` does, is still the one that leaves, whatever was raised and
  caught in between. It was lost: "Unhandled exception". }
{$mode objfpc}
uses sysutils;
var i: integer;
procedure k;
begin
  try raise Exception.Create('b') except on e: Exception do writeln('inner ', e.message) end;
end;
procedure f;
begin
  try raise EConvertError.Create('a') finally k; end;
end;
procedure g;
begin
  try raise EConvertError.Create('c')
  except
    on e: EConvertError do begin k; raise; end;
  end;
end;
procedure h;
begin
  try f except k; raise; end;
end;
procedure nested;
begin
  try
    try raise ERangeError.Create('d') finally k; k; end;
  finally
    try f except on EConvertError do writeln('f in finally') end;
  end;
end;
begin
  try f except on e: EConvertError do writeln('got ', e.message) end;
  try g except on e: EConvertError do writeln('got ', e.message) end;
  try h except on e: EConvertError do writeln('got ', e.message) end;
  try nested except on e: ERangeError do writeln('got ', e.message) end;
  for i := 1 to 3 do
    try f except on e: Exception do writeln(i, ' ', e.classname) end;
end.
