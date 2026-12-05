{ Align called bare, with no user routine of the name. fpc 3.2.2's output.
  feature-b-align-in-the-system-surface }
program align_bare;
var p: PtrUInt;
begin
  p := 21;
  writeln(Align(p, 8), ' ', Align(p, 4), ' ', PtrUInt(Align(Pointer(p), 16)));
end.
