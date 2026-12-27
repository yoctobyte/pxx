program test_an_exit_through_a_finally_with_a_try;
{$mode objfpc}
uses sysutils;
var log: string;
function F(a: Integer): Integer;
begin
  Result := 0;
  try
    if a = 1 then Exit(1);
    if a = 2 then Exit(2);
  finally
    try log := log + 'a' finally log := log + 'b' end;
  end;
end;
function G(a: Integer): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 1 to 3 do
    try
      if i = a then Continue;
      if i = a + 1 then Break;
      Inc(Result, i);
    finally
      try
        try StrToInt('x') except on E: EConvertError do log := log + 'c' end;
      finally log := log + 'd' end;
    end;
end;
begin
  log := ''; WriteLn(F(1), log); log := ''; WriteLn(F(2), log); log := ''; WriteLn(F(3), log);
  log := ''; WriteLn(G(1), log); log := ''; WriteLn(G(2), log); log := ''; WriteLn(G(3), log);
end.
