{ System's ExitCode and ErrorAddr resolve in a program that names nothing
  else from the runtime, and a value written to ExitCode is the exit status.
  The row checks the status too. Output is fpc 3.2.2's.
  feature-b-erroraddr-is-missing-from-system }
program ex;
begin
  writeln(exitcode, ' ', erroraddr = nil);
  erroraddr := nil;
  exitcode := 3;
  writeln(exitcode);
end.
