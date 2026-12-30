program test_a_bare_external_variable;
{ `external name 'x'` without a library takes the symbol from whatever the
  program loads: it must not ask the loader for a library with an empty name. }
var
  e: Pointer; external 'c' name 'environ';
  o: Pointer; external name 'stdout';
begin
  writeln(e <> nil, ' ', o <> nil);
end.
