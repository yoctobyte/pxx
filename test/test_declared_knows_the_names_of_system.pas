{ declared() of names no unit declares }
{$mode objfpc}
begin
  {$if declared(Pos)}write('Pos ');{$endif}{$if declared(TObject)}write('TObject ');{$endif}
  {$if declared(MaxInt)}write('MaxInt ');{$endif}{$if declared(PtrInt)}write('PtrInt ');{$endif}
  {$if declared(UnicodeString)}write('UnicodeString ');{$endif}{$if declared(ExitCode)}write('ExitCode ');{$endif}
  {$if declared(IntToStr)}write('IntToStr ');{$endif}{$if declared(TStringList)}write('TStringList ');{$endif}
  {$if declared(Foo)}write('Foo ');{$endif}
  writeln;
end.
