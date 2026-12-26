{ System.ExitCode and its kin in every position }
{$mode objfpc}
uses SysUtils; var i: Integer; p: Pointer; procedure T(RandSeed, Length: Integer); begin WriteLn(System.RandSeed, RandSeed, System.Length('abc')); System.RandSeed := 5; WriteLn(System.RandSeed); end;
begin ExitCode := 3; i := System.ExitCode; System.ExitCode := 0; RandSeed := 7; T(1, 2); WriteLn(i, System.ExitCode, System.DirectorySeparator, System.MaxLongint, System.LineEnding = #10, System.sLineBreak = #10); p := @System.ExitCode; WriteLn(PLongInt(p)^); WriteLn(System.Output, 'x', i);; System.Writeln(System.Pi:0:2); end.
