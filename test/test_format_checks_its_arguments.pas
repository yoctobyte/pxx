{ Percent p, capital letters, and an error for a missing or unusable argument. }
program fm3;
{$mode objfpc}{$H+}
uses SysUtils;
var p: Pointer; o: TObject; i: Integer;
procedure T(const f: string; const a: array of const);
begin try WriteLn(f, ' -> [', Format(f, a), ']'); except on E: Exception do WriteLn(f, ' !! ', E.ClassName, ': ', E.Message); end; end;
begin
  p := Pointer(PtrUInt($1234)); o := nil;
  T('%p', [p]); T('%20p|', [p]); T('%-20p|', [p]); T('%P', [nil]);
  T('%D %S %X %F %G %E %N %U', [1, 'a', 255, 1.5, 2.5, 3.5, 4.5, 6]); T('%M', [1.5]);
  T('%d', []); T('%s %s', ['a']); T('%5:d', [1]); T('%', []); T('abc %', [1]); T('%d%', [1]); T('%-', [1]);
  T('%f', ['x']); T('%d', [1.5]); T('%p', [1]); T('%s', [p]);
  T('%x', [p]); T('%d', [p]); T('%s', [nil]); T('%s', ['q']); T('%.3s', ['abcdef']); T('%10.3s|', ['abcdef']); T('%8.3d|', [-5]); T('%-8.3d|', [-5]); T('%x', [Int64(-1)]); T('%x', [-1]); T('%.4x', [10]); T('%1:s %0:s %s', ['a', 'b']); T('100%% %d%%', [5]); T('%*d', [5, 42]); T('%-*d|', [5, 42]); T('%.*f', [3, 1.5]);
  T('%n', [1234567.891]); T('%.0n', [1234567.891]); T('%d', [High(QWord)]); T('%u', [High(QWord)]); T('%s', [WideString('ws')]); T('%s', [PChar('pc')]); T('%s', [#65]); T('%g', [1e20]); T('%f', [Currency(1.25)]);
end.
