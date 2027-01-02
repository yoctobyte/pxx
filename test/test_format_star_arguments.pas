program test_format_star_arguments;
{$mode objfpc}{$H+}
uses sysutils;
procedure T(const f: string; const a: array of const);
begin
  try writeln(f, ' -> [', Format(f, a), ']'); except on e: Exception do writeln(' !! ', e.ClassName, ' ', e.Message); end;
end;
begin
  T('%*d', ['b', 5]); T('%*d', [True, 5]); T('%*d', [3.0, 5]); T('%.*d', ['x', 5]);
  T('%*.*d|', [6, 3, 7]); T('%*d|', [-6, 7]); T('%.*f', [Int64(1), 2.5]);
end.
